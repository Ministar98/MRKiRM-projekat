#include "clienthandler.h"
#include "constants.h"

#include <QHostAddress>
#include <QDebug>
#include <QTimer>

ClientHandler::ClientHandler(
    QTcpSocket* socket,
    const FileManager& fileManager,
    const RateLimitConfig& rateConfig,
    GlobalRateLimiter* globalRateLimiter,
    QObject* parent
)
    : QObject(parent),
      m_socket(socket),
      m_fileManager(fileManager),
      m_rateConfig(rateConfig),
      m_rateLimiter(
          rateConfig.mode == RateLimitMode::PerConnection
              ? rateConfig.bytesPerSecond
              : quint64(0),
          Constants::BLOCK_SIZE
      ),
       m_globalRateLimiter(globalRateLimiter)
{
    m_transferTimer.setSingleShot(true);

    m_transferTimer.setTimerType(
        Qt::PreciseTimer
    );

    connect(
        &m_transferTimer,
        &QTimer::timeout,
        this,
        &ClientHandler::sendNextBlocks
    );

m_requestTimer.setSingleShot(true);

m_requestTimer.setTimerType(Qt::PreciseTimer);

connect(
    &m_requestTimer,
    &QTimer::timeout,
    this,
    &ClientHandler::onRequestTimeout
);

m_transferWatchdog.setSingleShot(true);
m_transferWatchdog.setTimerType(Qt::PreciseTimer);

connect(
    &m_transferWatchdog,
    &QTimer::timeout,
    this,
    &ClientHandler::onTransferTimeout
);

m_closingTimer.setSingleShot(true);
m_closingTimer.setTimerType(Qt::PreciseTimer);

connect(
    &m_closingTimer,
    &QTimer::timeout,
    this,
    &ClientHandler::onClosingTimeout
);

    Q_ASSERT(m_socket != nullptr);

    m_socket->setParent(this);
    m_socket->setReadBufferSize(64 * 1024);

    connect(
        m_socket,
        &QTcpSocket::readyRead,
        this,
        &ClientHandler::onReadyRead
    );

    connect(
        m_socket,
        &QTcpSocket::disconnected,
        this,
        &ClientHandler::onDisconnected
    );

    connect(
        m_socket,
        &QTcpSocket::bytesWritten,
        this,
        &ClientHandler::onBytesWritten
    );

    connect(
    m_socket,
    QOverload<QAbstractSocket::SocketError>::of(
        &QAbstractSocket::error
    ),
    this,
    &ClientHandler::onSocketError,
    Qt::QueuedConnection
    );
}

void ClientHandler::start()
{
    qInfo()
        << "Client connected:"
        << m_socket->peerAddress().toString()
        << m_socket->peerPort();

    if (m_socket->state() ==
        QAbstractSocket::UnconnectedState)
    {
        onDisconnected();
        return;
    }

m_requestTimer.start(
    Constants::SERVER_REQUEST_TIMEOUT_MS
);

    if (m_socket->bytesAvailable() > 0)
    {
        onReadyRead();
    }
}

void ClientHandler::onReadyRead()
{
    while (!m_closing &&
           m_socket->bytesAvailable() > 0)
    {
        const QByteArray data =
            m_socket->read(8192);

        if (data.isEmpty())
        {
            break;
        }

        if (m_requestReceived)
        {
            sendError(
                Protocol::ErrorCode::InvalidMessage
            );

            return;
        }

        QList<Protocol::Message> messages;

        if (!m_parser.feed(data, messages))
        {
            qWarning() << "Invalid protocol header";

            sendError(
                Protocol::ErrorCode::InvalidMessage
            );

            return;
        }

        if (messages.isEmpty())
        {
            continue;
        }

        if (messages.size() != 1 ||
            m_parser.bufferedBytes() != 0 ||
            m_socket->bytesAvailable() != 0)
        {
            sendError(
                Protocol::ErrorCode::InvalidMessage
            );

            return;
        }

        processMessage(messages.first());
    }
}

void ClientHandler::processMessage(
    const Protocol::Message& message
)
{
    if (m_requestReceived)
    {
        sendError(
            Protocol::ErrorCode::InvalidMessage
        );

        return;
    }

    m_requestReceived = true;
    m_requestTimer.stop();

    switch (message.type)
    {
    case Protocol::MessageType::FileInfoRequest:

        handleFileInfoRequest(message);
        break;

    case Protocol::MessageType::SegmentRequest:

        handleSegmentRequest(message);
        break;

    default:

        sendError(
            Protocol::ErrorCode::InvalidMessage
        );

        break;
    }
}

void ClientHandler::handleFileInfoRequest(
    const Protocol::Message& message
)
{
    QByteArray fileId;

    if (!Protocol::parseFileInfoRequest(
            message, fileId))
    {
        sendError(
            Protocol::ErrorCode::InvalidMessage
        );

        return;
    }

    qInfo() << "FILE_INFO_REQ:" << fileId;

    Protocol::FileInfo info;

    Protocol::ErrorCode error =
        Protocol::ErrorCode::InternalError;

    if (!m_fileManager.getFileInfo(
            fileId, info, error))
    {
        sendError(error);
        return;
    }

    Protocol::Message response;

    if (!Protocol::createFileInfoResponse(
            info, response))
    {
        sendError(
            Protocol::ErrorCode::InternalError
        );

        return;
    }

    if (!sendMessage(response))
    {
        abortConnection();
        return;
    }

    qInfo() << "FILE_INFO_RESP queued";
    qInfo() << "File size:" << info.fileSize;
    qInfo() << "SHA-256:" << info.sha256.toHex();

    closeConnection();
}

void ClientHandler::handleSegmentRequest(
    const Protocol::Message& message
)
{
    Protocol::SegmentRequest request;

    if (!Protocol::parseSegmentRequest(
            message, request))
    {
        sendError(
            Protocol::ErrorCode::InvalidMessage
        );

        return;
    }

    qInfo() << "SEGMENT_REQ:" << request.fileId;
    qInfo() << "Offset:" << request.offset;
    qInfo() << "Length:" << request.length;

    Protocol::ErrorCode error =
        Protocol::ErrorCode::InternalError;

    if (!m_fileManager.openSegment(
            request, m_file, error))
    {
        sendError(error);
        return;
    }

    m_remainingBytes = request.length;
    m_totalSegmentBytes = request.length;
    m_transferActive = true;
    m_rateLimiter.reset();

    qInfo() << "Segment transfer started";

    scheduleTransfer();
}

void ClientHandler::scheduleTransfer(int delayMs)
{
    if (m_closing ||
        !m_transferActive ||
        m_transferScheduled)
    {
        return;
    }

    m_transferScheduled = true;

    m_transferTimer.start(
        qMax(0, delayMs)
    );
}

void ClientHandler::onBytesWritten(qint64 bytes)
{
    if (m_transferActive && !m_closing)
    {
        if (m_socket->bytesToWrite() == 0)
        {
            m_transferWatchdog.stop();
        }
        else if (bytes > 0)
        {
            m_transferWatchdog.start(
                Constants::SERVER_TRANSFER_TIMEOUT_MS
            );
        }

        scheduleTransfer();
    }
}

void ClientHandler::sendNextBlocks()
{
    m_transferScheduled = false;

    if (m_closing || !m_transferActive)
    {
        return;
    }

    if (m_socket->state() !=
        QAbstractSocket::ConnectedState)
    {
        abortConnection();
        return;
    }

    int blocksSent = 0;

    while (m_remainingBytes > 0 &&
           blocksSent < MAX_BLOCKS_PER_BATCH)
    {
        const quint64 nextBlockSize =
            qMin(
                m_remainingBytes,
                static_cast<quint64>(
                    Constants::BLOCK_SIZE
                )
            );

        const qint64 frameSize =
            static_cast<qint64>(nextBlockSize) +
            Constants::HEADER_SIZE;

        if (m_socket->bytesToWrite() + frameSize >
            MAX_PENDING_BYTES)
        {
            // Wait for bytesWritten().
            return;
        }

if (!tryConsumeTokens(nextBlockSize))
{
    const qint64 waitingTime =
        tokenWaitingTime(nextBlockSize);

    if (waitingTime < 0)
    {
        sendError(
            Protocol::ErrorCode::InternalError
        );

        return;
    }

    const int delayMs =
        static_cast<int>(
            qMin(
                qMax(qint64(1), waitingTime),
                qint64(1000)
            )
        );

    scheduleTransfer(delayMs);

    return;
}

        QByteArray block;

        Protocol::ErrorCode error =
            Protocol::ErrorCode::InternalError;

        if (!m_fileManager.readBlock(
                m_file,
                m_remainingBytes,
                block,
                error))
        {
            sendError(error);
            return;
        }

        if (block.isEmpty() ||
            static_cast<quint64>(block.size()) !=
                nextBlockSize)
        {
            sendError(
                Protocol::ErrorCode::FileReadError
            );

            return;
        }

        Protocol::Message response;

        if (!Protocol::createSegmentData(
                block, response))
        {
            sendError(
                Protocol::ErrorCode::CipherError
            );

            return;
        }

        if (!sendMessage(response))
        {
            abortConnection();
            return;
        }

        m_remainingBytes -=
            static_cast<quint64>(block.size());

        ++blocksSent;
    }

    if (m_remainingBytes == 0)
    {
        if (m_socket->bytesToWrite() +
                Constants::HEADER_SIZE >
            MAX_PENDING_BYTES)
        {
            // Wait until SEGMENT_END fits.
            return;
        }

        const Protocol::Message endMessage =
            Protocol::createSegmentEnd();

        if (!sendMessage(endMessage))
        {
            abortConnection();
            return;
        }

        qInfo()
            << "Segment queued successfully:"
            << m_totalSegmentBytes
            << "bytes";

        qInfo() << "SEGMENT_END queued";

        closeConnection();
        return;
    }

    // Continue through the Qt event loop.
    scheduleTransfer();
}

bool ClientHandler::sendMessage(
    const Protocol::Message& message
)
{
    QByteArray data;

    if (!Protocol::serialize(message, data))
    {
        return false;
    }

    if (m_socket->state() !=
        QAbstractSocket::ConnectedState)
    {
        return false;
    }

    if (m_socket->bytesToWrite() + data.size() >
        MAX_PENDING_BYTES)
    {
        return false;
    }

    const qint64 written =
        m_socket->write(data);

    if (written != data.size())
    {
       return false;
    }

    if (m_transferActive && !m_closing &&
       m_socket->bytesToWrite() > 0 &&
       !m_transferWatchdog.isActive())
    {
    m_transferWatchdog.start(
        Constants::SERVER_TRANSFER_TIMEOUT_MS
    );
    }

    return true;
}

void ClientHandler::sendError(
    Protocol::ErrorCode code
)
{
    if (m_closing)
    {
        return;
    }

    m_transferActive = false;

    qWarning()
        << "Sending ERROR:"
        << static_cast<int>(code);

    Protocol::Message message;

    if (!Protocol::createError(code, message) ||
        !sendMessage(message))
    {
        abortConnection();
        return;
    }

    closeConnection();
}

void ClientHandler::closeConnection()
{
    if (m_finished || m_closing)
    {
        return;
    }

    m_closing = true;

    cleanupResources();

    if (m_socket->state() ==
        QAbstractSocket::UnconnectedState)
    {
        onDisconnected();
        return;
    }

    m_closingTimer.start(
        Constants::SERVER_CLOSING_TIMEOUT_MS
    );

    m_socket->disconnectFromHost();
}

void ClientHandler::abortConnection()
{
    if (m_finished)
    {
        return;
    }

    m_closing = true;

    cleanupResources();

    qWarning() << "Connection aborted";

    m_socket->abort();

    if (!m_finished &&
        m_socket->state() ==
            QAbstractSocket::UnconnectedState)
    {
        onDisconnected();
    }
}

void ClientHandler::onDisconnected()
{
    if (m_finished)
    {
        return;
    }

    m_finished = true;
    m_closing = true;

    cleanupResources();

    if (m_remainingBytes > 0)
    {
        qWarning()
            << "Segment transfer interrupted."
            << "Remaining unqueued bytes:"
            << m_remainingBytes;
    }

    if (m_parser.bufferedBytes() > 0)
    {
        qWarning()
            << "Connection closed with incomplete message";
    }

    qInfo() << "Client disconnected";

    emit finished();
}

ClientHandler::~ClientHandler()
{
    cleanupResources();
}

bool ClientHandler::tryConsumeTokens(quint64 bytes)
{
    switch (m_rateConfig.mode)
    {
    case RateLimitMode::Unlimited:

        return true;

    case RateLimitMode::PerConnection:

        return m_rateLimiter.tryConsume(bytes);

    case RateLimitMode::Global:

        return m_globalRateLimiter != nullptr &&
               m_globalRateLimiter->tryConsume(
                   this, bytes
               );
    }

    return false;
}

qint64 ClientHandler::tokenWaitingTime(quint64 bytes)
{
    switch (m_rateConfig.mode)
    {
    case RateLimitMode::Unlimited:

        return 0;

    case RateLimitMode::PerConnection:

        return m_rateLimiter
            .millisecondsUntilAvailable(bytes);

    case RateLimitMode::Global:

        if (m_globalRateLimiter == nullptr)
        {
            return -1;
        }

        return m_globalRateLimiter
            ->millisecondsUntilAvailable(
                this, bytes
            );
    }

    return -1;
}

void ClientHandler::releaseRateLimiter()
{
    if (m_rateConfig.mode == RateLimitMode::Global &&
        m_globalRateLimiter != nullptr)
    {
        m_globalRateLimiter->removeClient(this);
    }
}
void ClientHandler::onRequestTimeout()
{
    if (m_finished ||
        m_closing ||
        m_requestReceived)
    {
        return;
    }

    qWarning()
        << "Request timeout:"
        << m_socket->peerAddress().toString()
        << m_socket->peerPort();

    abortConnection();
}
void ClientHandler::onTransferTimeout()
{
    if (m_finished ||
        m_closing ||
        !m_transferActive ||
        m_socket->bytesToWrite() == 0)
    {
        return;
    }

    qWarning()
        << "Transfer timeout:"
        << m_socket->peerAddress().toString()
        << m_socket->peerPort()
        << "Remaining unqueued bytes:"
        << m_remainingBytes
        << "Pending bytes:"
        << m_socket->bytesToWrite();

    abortConnection();
}

void ClientHandler::onClosingTimeout()
{
    if (m_finished || !m_closing)
    {
        return;
    }

    qWarning()
        << "Closing timeout:"
        << m_socket->peerAddress().toString()
        << m_socket->peerPort();

    abortConnection();
}
void ClientHandler::cleanupResources()
{
    m_transferActive = false;
    m_transferScheduled = false;

    m_transferTimer.stop();
    m_requestTimer.stop();
    m_transferWatchdog.stop();
    m_closingTimer.stop();

    releaseRateLimiter();

    if (m_file.isOpen())
    {
        m_file.close();
    }
}
void ClientHandler::onSocketError(
    QAbstractSocket::SocketError error)
{
    if (m_finished)
    {
        return;
    }

    if (error ==
        QAbstractSocket::RemoteHostClosedError)
    {
        if (m_socket->state() ==
            QAbstractSocket::UnconnectedState)
        {
            onDisconnected();
        }

        return;
    }

    qWarning()
        << "Socket error:"
        << static_cast<int>(error)
        << m_socket->errorString();

    abortConnection();
}