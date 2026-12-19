#include "downloadmanager.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QFile>
#include <QSaveFile>
#include <utility>
#include <QDir>
#include <QFileInfo>
#include <QTimer>
#include <QStorageInfo>
#include <limits>

#include "constants.h"
#include "protocol.h"

DownloadManager::DownloadManager(
    QObject* parent
)
    : QObject(parent)
{
}

DownloadManager::~DownloadManager()
{
    m_state = State::Failed;

    cleanup();
}

bool DownloadManager::isBusy() const
{
    return m_state != State::Idle;
}

bool DownloadManager::startDownload(
    const QHostAddress& address,
    const QByteArray& fileId,
    int connectionCount,
    const QString& outputPath
)
{
    if (isBusy())
    {
        return false;
    }

    if (address.isNull())
    {
        return false;
    }

    if (!Protocol::isValidFileId(fileId))
    {
        return false;
    }

    if (connectionCount < 1 ||
        connectionCount > Constants::MAX_CONNECTIONS)
    {
        return false;
    }

    if (outputPath.isEmpty())
    {
        return false;
    }

    const QFileInfo outputInfo(outputPath);

    if (!outputInfo.dir().exists() ||
        outputInfo.isDir())
    {
        return false;
    }

    const quint64 generation = ++m_generation;

    m_address = address;
    m_fileId = fileId;
    m_outputPath = outputInfo.absoluteFilePath();
    m_requestedConnections = connectionCount;

    m_fileSize = 0;
    m_expectedHash.clear();
    m_receivedBytes = 0;
    m_completedSegments = 0;
    m_segments.clear();

    m_state = State::FetchingMetadata;

    m_metadataClient = new TcpClient(this);

    connect(
        m_metadataClient,
        &TcpClient::fileInfoReceived,
        this,
        [this, generation](
            quint64 fileSize,
            const QByteArray& sha256)
        {
            if (isCurrentGeneration(generation))
            {
                onFileInfoReceived(fileSize, sha256);
            }
        }
    );

    connect(
        m_metadataClient,
        &TcpClient::serverErrorReceived,
        this,
        [this, generation](quint8 errorCode)
        {
            if (isCurrentGeneration(generation))
            {
                failDownload(
                    QString("Metadata server error: %1")
                        .arg(errorCode)
                );
            }
        }
    );

    connect(
        m_metadataClient,
        &TcpClient::requestFailed,
        this,
        [this, generation](const QString& reason)
        {
            if (isCurrentGeneration(generation))
            {
                failDownload(
                    QString("Metadata request failed: %1")
                        .arg(reason)
                );
            }
        }
    );

    const bool started =
        m_metadataClient->requestFileInfo(
            m_address,
            m_fileId
        );

    if (!isCurrentGeneration(generation))
    {
        return true;
    }

    if (!started)
    {
        m_state = State::Failed;

        cleanup();

        m_state = State::Idle;

        return false;
    }

    return true;
}

void DownloadManager::onFileInfoReceived(
    quint64 fileSize,
    const QByteArray& sha256
)
{
    if (m_state != State::FetchingMetadata)
    {
        return;
    }

    const quint64 generation = m_generation;

    if (sha256.size() != 32)
    {
        failDownload("Invalid SHA-256 metadata");
        return;
    }

    if (fileSize >
        static_cast<quint64>(
            std::numeric_limits<qint64>::max()
        ))
    {
        failDownload("Unsupported file size");
        return;
    }

    m_fileSize = fileSize;

    m_expectedHash = sha256;

QString diskError;

if (!checkDiskSpace(diskError))
{
    failDownload(diskError);

    return;
}
    if (m_metadataClient != nullptr)
    {
        m_metadataClient->disconnect(this);

        m_metadataClient->deleteLater();

        m_metadataClient = nullptr;
    }

    if (!SegmentPlanner::createPlan(
            m_fileSize,
            m_requestedConnections,
            m_segments))
    {
        failDownload("Cannot create segment plan");
        return;
    }

    const QByteArray metadataHash = m_expectedHash;

emit metadataReceived(
    m_fileSize,
    metadataHash
);

    if (!isCurrentGeneration(generation) ||
        m_state != State::FetchingMetadata)
    {
        return;
    }

    if (m_fileSize == 0)
    {
        m_state = State::Assembling;

        scheduleAssembly();

        return;
    }

    m_state = State::Downloading;

    const bool started = startSegments();

    if (isCurrentGeneration(generation) && !started)
    {
        failDownload("Cannot start segment transfers");
    }
}

bool DownloadManager::startSegments()
{
    if (m_state != State::Downloading ||
        m_segments.isEmpty())
    {
        return false;
    }

    const quint64 generation = m_generation;
    const QFileInfo outputInfo(m_outputPath);

    const QString temporaryTemplate =
        outputInfo.dir().absoluteFilePath(
            "fastdownloader-XXXXXX"
        );

    m_temporaryDirectory.reset(
        new QTemporaryDir(temporaryTemplate)
    );

if (!m_temporaryDirectory->isValid())
{
    failDownload(
        QString("Cannot create temporary directory: %1")
            .arg(m_temporaryDirectory->errorString())
    );

    return false;
}
    m_tasks.reserve(m_segments.size());

    // Prepare all segment tasks before starting
    // any network requests.
    for (int i = 0; i < m_segments.size(); i++)
    {
        std::unique_ptr<SegmentTask> task(
            new SegmentTask
        );

        task->segment = m_segments[i];

        task->temporaryPath =
            m_temporaryDirectory->filePath(
                QString("segment_%1.part").arg(i)
            );

        task->writer.reset(
            new SegmentWriter
        );

if (!task->writer->open(
        task->temporaryPath,
        task->segment.length))
{
    const QString reason =
        task->writer->errorString();

    task.reset();

    failDownload(
        QString("Cannot open segment %1: %2")
            .arg(i + 1)
            .arg(reason)
    );

    return false;
}
        task->client = new TcpClient(this);

connect(
    task->client,
    &TcpClient::segmentDataReceived,
    this,
    [this, i, generation](const QByteArray& data)
    {
        if (isCurrentGeneration(generation))
        {
            onSegmentData(i, data);
        }
    }
);

connect(
    task->client,
    &TcpClient::segmentCompleted,
    this,
    [this, i, generation]()
    {
        if (isCurrentGeneration(generation))
        {
            onSegmentCompleted(i);
        }
    }
);

connect(
    task->client,
    &TcpClient::serverErrorReceived,
    this,
    [this, i, generation](quint8 errorCode)
    {
        if (isCurrentGeneration(generation))
        {
            failDownload(
                QString("Segment %1 server error: %2")
                    .arg(i + 1)
                    .arg(errorCode)
            );
        }
    }
);

connect(
    task->client,
    &TcpClient::requestFailed,
    this,
    [this, i, generation](const QString& reason)
    {
        if (isCurrentGeneration(generation))
        {
            failDownload(
                QString("Segment %1 failed: %2")
                    .arg(i + 1)
                    .arg(reason)
            );
        }
    }
);

        m_tasks.push_back(
            std::move(task)
        );
    }

// Start independent asynchronous TCP requests.
for (std::size_t i = 0; i < m_tasks.size(); ++i)
{
    Protocol::SegmentRequest request;

    request.fileId = m_fileId;
    request.offset = m_tasks[i]->segment.offset;
    request.length = m_tasks[i]->segment.length;

    TcpClient* client = m_tasks[i]->client;

    const bool started =
        client->requestSegment(m_address, request);

    if (!isCurrentGeneration(generation) ||
        m_state != State::Downloading)
    {
        return true;
    }

    if (!started)
    {
        return false;
    }
}

emit downloadStarted(
    m_fileSize,
    static_cast<int>(m_tasks.size())
);

if (isCurrentGeneration(generation) &&
    m_state == State::Downloading)
{
    emit progressChanged(0, m_fileSize);
}

return true;
}

void DownloadManager::onSegmentData(
    int index,
    const QByteArray& data
)
{
    if (m_state != State::Downloading)
    {
        return;
    }
    const quint64 generation = m_generation;

    if (index < 0 ||
        index >= static_cast<int>(m_tasks.size()))
    {
        failDownload("Invalid segment index");
        return;
    }

    SegmentTask& task = *m_tasks[index];

    if (task.completed)
    {
        failDownload(
            "Received data for completed segment"
        );

        return;
    }

    if (data.isEmpty())
    {
        failDownload("Received empty data block");
        return;
    }

    const quint64 blockSize =
        static_cast<quint64>(data.size());

    if (task.receivedBytes > task.segment.length ||
        blockSize >
            task.segment.length - task.receivedBytes)
    {
        failDownload(
            "Received data exceeds segment length"
        );

        return;
    }

    if (m_receivedBytes > m_fileSize ||
        blockSize > m_fileSize - m_receivedBytes)
    {
        failDownload(
            "Received data exceeds total file size"
        );

        return;
    }

    if (!task.writer->writeBlock(data))
    {
        failDownload(
            QString("Segment %1 write error: %2")
                .arg(index + 1)
                .arg(task.writer->errorString())
        );

        return;
    }

    task.receivedBytes += blockSize;

    m_receivedBytes += blockSize;

    emit segmentProgressChanged(
        index,
        task.receivedBytes,
        task.segment.length
    );

    if (!isCurrentGeneration(generation) ||
        m_state != State::Downloading)
    {
        return;
    }

    emit progressChanged(
        m_receivedBytes,
        m_fileSize
    );
}

void DownloadManager::onSegmentCompleted(
    int index
)
{
    if (m_state != State::Downloading)
    {
        return;
    }
    const quint64 generation = m_generation;

    if (index < 0 ||
        index >= static_cast<int>(m_tasks.size()))
    {
        failDownload("Invalid segment index");
        return;
    }

    SegmentTask& task = *m_tasks[index];

    if (task.completed)
    {
        failDownload(
            "Duplicate segment completion"
        );

        return;
    }

    if (task.receivedBytes != task.segment.length)
    {
        failDownload(
            QString("Segment %1 is incomplete")
                .arg(index + 1)
        );

        return;
    }

    if (!task.writer->commit())
    {
        failDownload(
            QString("Segment %1 commit error: %2")
                .arg(index + 1)
                .arg(task.writer->errorString())
        );

        return;
    }

    task.completed = true;

    m_completedSegments++;

    if (task.client != nullptr)
    {
        task.client->disconnect(this);

        task.client->deleteLater();

        task.client = nullptr;
    }

    emit segmentFinished(
        index,
        task.segment.length
    );

    if (!isCurrentGeneration(generation) ||
        m_state != State::Downloading)
    {
        return;
    }

    if (m_completedSegments ==
        static_cast<int>(m_tasks.size()))
    {
        if (m_receivedBytes != m_fileSize)
        {
            failDownload(
                "Total received size mismatch"
            );

            return;
        }

        m_state = State::Assembling;

        scheduleAssembly();
    }
}

void DownloadManager::assembleFile()
{
    if (m_state != State::Assembling)
    {
        return;
    }

    if (m_tasks.size() !=
        static_cast<std::size_t>(m_segments.size()))
    {
        failDownload("Invalid segment task count");
        return;
    }

    if (m_receivedBytes != m_fileSize)
    {
        failDownload("Total received size mismatch");
        return;
    }

    QSaveFile outputFile(m_outputPath);

    outputFile.setDirectWriteFallback(false);

    if (!outputFile.open(QIODevice::WriteOnly))
    {
        failDownload(
            QString("Cannot open output file: %1")
                .arg(outputFile.errorString())
        );

        return;
    }

    const auto assemblyFailed =
        [this, &outputFile](const QString& reason)
        {
            outputFile.cancelWriting();

            outputFile.commit();

            failDownload(reason);
        };

    constexpr qint64 ASSEMBLY_BLOCK_SIZE =
        64 * 1024;

    quint64 totalWritten = 0;

QCryptographicHash hash(
QCryptographicHash::Sha256
);

    for (std::size_t i = 0;
         i < m_tasks.size();
         i++)
    {
        const SegmentTask& task = *m_tasks[i];

        if (!task.completed)
        {
            assemblyFailed(
                "Cannot assemble incomplete segment"
            );

            return;
        }

        if (task.segment.offset != totalWritten)
        {
            assemblyFailed(
                "Invalid segment order or offset"
            );

            return;
        }

        QFile segmentFile(task.temporaryPath);

        if (!segmentFile.open(QIODevice::ReadOnly))
        {
            assemblyFailed(
                QString("Cannot open segment %1: %2")
                    .arg(static_cast<int>(i + 1))
                    .arg(segmentFile.errorString())
            );

            return;
        }

        const qint64 actualSize =
            segmentFile.size();

        if (actualSize < 0 ||
            static_cast<quint64>(actualSize) !=
                task.segment.length)
        {
            segmentFile.close();

            assemblyFailed(
                QString("Segment %1 size mismatch")
                    .arg(static_cast<int>(i + 1))
            );

            return;
        }

        quint64 segmentWritten = 0;

        while (segmentWritten < task.segment.length)
        {
            const quint64 remaining =
                task.segment.length - segmentWritten;

            const qint64 bytesToRead =
                static_cast<qint64>(
                    qMin(
                        remaining,
                        static_cast<quint64>(
                            ASSEMBLY_BLOCK_SIZE
                        )
                    )
                );

            const QByteArray block =
                segmentFile.read(bytesToRead);

            if (block.size() != bytesToRead ||
                segmentFile.error() != QFile::NoError)
            {
                segmentFile.close();

                assemblyFailed(
                    "Cannot read segment data"
                );

                return;
            }

            const quint64 blockSize =
                static_cast<quint64>(block.size());

            if (totalWritten > m_fileSize ||
                blockSize > m_fileSize - totalWritten)
            {
                segmentFile.close();

                assemblyFailed(
                    "Assembled data exceeds file size"
                );

                return;
            }

            if (outputFile.write(block) != block.size())
            {
                const QString reason =
                    outputFile.errorString();

                segmentFile.close();

                assemblyFailed(
                    QString("Output write error: %1")
                        .arg(reason)
                );

                return;
            }
	    hash.addData(block);

            segmentWritten += blockSize;

            totalWritten += blockSize;
        }

        if (segmentWritten != task.segment.length)
        {
            segmentFile.close();

            assemblyFailed(
                "Incomplete segment assembly"
            );

            return;
        }

        segmentFile.close();
    }

    if (totalWritten != m_fileSize)
    {
        assemblyFailed(
            "Assembled file size mismatch"
        );

        return;
    }

m_state = State::Verifying;

const QByteArray actualHash =
    hash.result();

qInfo().noquote()
    << "Expected SHA-256:"
    << m_expectedHash.toHex();

qInfo().noquote()
    << "Actual SHA-256:  "
    << actualHash.toHex();

if (actualHash != m_expectedHash)
{
    assemblyFailed(
        "SHA-256 verification failed"
    );

    return;
}

qInfo() << "SHA-256 verification: PASS";

if (!outputFile.commit())
{
    failDownload(
        QString("Output file commit error: %1")
            .arg(outputFile.errorString())
    );

    return;
}

finishDownload();
}

void DownloadManager::finishDownload()
{
    m_state = State::Completed;

    const QString outputPath = m_outputPath;

    const quint64 fileSize = m_fileSize;

    cleanup();

    m_state = State::Idle;

    emit downloadCompleted(
        outputPath,
        fileSize
    );
}

void DownloadManager::failDownload(
    const QString& reason
)
{
    if (m_state == State::Idle ||
        m_state == State::Failed ||
        m_state == State::Completed)
    {
        return;
    }

    m_state = State::Failed;

    cleanup();

    m_state = State::Idle;

    emit downloadFailed(reason);
}

void DownloadManager::cancel()
{
    if (isBusy())
    {
        failDownload("Download cancelled");
    }
}

void DownloadManager::cleanup()
{
    ++m_generation;

    if (m_metadataClient != nullptr)
    {
        m_metadataClient->disconnect(this);

        m_metadataClient->cancel();

        m_metadataClient->deleteLater();

        m_metadataClient = nullptr;
    }

    for (auto& task : m_tasks)
    {
        if (task->client != nullptr)
        {
            task->client->disconnect(this);

            task->client->cancel();

            task->client->deleteLater();

            task->client = nullptr;
        }

        if (task->writer)
        {
            task->writer->cancel();
        }
    }

m_tasks.clear();

if (m_temporaryDirectory &&
    m_temporaryDirectory->isValid())
{
    const QString temporaryPath =
        m_temporaryDirectory->path();

    if (!m_temporaryDirectory->remove())
    {
        qWarning().noquote()
            << "Cannot remove temporary directory:"
            << temporaryPath;
    }
}

m_temporaryDirectory.reset();

m_segments.clear();
}
bool DownloadManager::isCurrentGeneration(
    quint64 generation
) const
{
    return generation == m_generation;
}

void DownloadManager::scheduleAssembly()
{
    const quint64 generation = m_generation;

    QTimer::singleShot(
        0,
        this,
        [this, generation]()
        {
            if (isCurrentGeneration(generation) &&
                m_state == State::Assembling)
            {
                assembleFile();
            }
        }
    );
}
bool DownloadManager::checkDiskSpace(
    QString& reason
) const
{
    reason.clear();

    const QFileInfo outputInfo(m_outputPath);

    const QStorageInfo storage(
        outputInfo.dir().absolutePath()
    );

    if (!storage.isValid() || !storage.isReady())
    {
        qWarning() << "Cannot determine available disk space";

        return true;
    }

    if (storage.isReadOnly())
    {
        reason = "Output storage is read-only";

        return false;
    }

    const qint64 available = storage.bytesAvailable();

    if (available < 0)
    {
        qWarning() << "Available disk space is unknown";

        return true;
    }

    const quint64 availableBytes =
        static_cast<quint64>(available);

    if (m_fileSize > availableBytes / 2)
    {
        reason = QString(
            "Insufficient disk space. "
            "Required: %1 bytes. "
            "Available: %2 bytes."
        )
        .arg(m_fileSize * 2)
        .arg(availableBytes);

        return false;
    }

    return true;
}