#include "filemanager.h"
#include "constants.h"
#include "homophoniccipher.h"

#include <QDir>
#include <QFileInfo>
#include <QCryptographicHash>

FileManager::FileManager(const QString& rootDirectory)
    : m_rootDirectory(QDir(rootDirectory).absolutePath())
{
}

QString FileManager::rootDirectory() const
{
    return m_rootDirectory;
}

bool FileManager::resolveFilePath(
    const QByteArray& fileId,
    QString& filePath,
    Protocol::ErrorCode& error
) const
{
    filePath.clear();

    if (!Protocol::isValidFileId(fileId))
    {
        error = Protocol::ErrorCode::InvalidMessage;
        return false;
    }

    const QString fileName =
        QString::fromLatin1(fileId) + ".txt";

    const QDir directory(m_rootDirectory);

    const QFileInfo fileInfo(
        directory.filePath(fileName)
    );

    if (!fileInfo.exists() ||
        !fileInfo.isFile() ||
        fileInfo.isSymLink())
    {
        error = Protocol::ErrorCode::FileNotFound;
        return false;
    }

    filePath = fileInfo.absoluteFilePath();

    return true;
}

bool FileManager::openFile(
    const QByteArray& fileId,
    QFile& file,
    Protocol::ErrorCode& error
) const
{
    if (file.isOpen())
    {
        file.close();
    }

    QString filePath;

    if (!resolveFilePath(fileId, filePath, error))
    {
        return false;
    }

    file.setFileName(filePath);

    if (!file.open(QIODevice::ReadOnly))
    {
        error = Protocol::ErrorCode::FileReadError;
        return false;
    }

    return true;
}

bool FileManager::getFileInfo(
    const QByteArray& fileId,
    Protocol::FileInfo& info,
    Protocol::ErrorCode& error
) const
{
    info = Protocol::FileInfo();

    QFile file;

    if (!openFile(fileId, file, error))
    {
        return false;
    }

    const qint64 fileSize = file.size();

    if (fileSize < 0)
    {
        error = Protocol::ErrorCode::FileReadError;
        return false;
    }

    QCryptographicHash hash(
        QCryptographicHash::Sha256
    );

    quint64 processedBytes = 0;

    while (!file.atEnd())
    {
        const QByteArray data = file.read(64 * 1024);

        if (data.isEmpty())
        {
            error = Protocol::ErrorCode::FileReadError;
            return false;
        }

        if (!HomophonicCipher::isValidPlaintext(data))
        {
            error = Protocol::ErrorCode::CipherError;
            return false;
        }

        hash.addData(data);

        processedBytes +=
            static_cast<quint64>(data.size());
    }

    if (file.error() != QFileDevice::NoError ||
        processedBytes != static_cast<quint64>(fileSize))
    {
        error = Protocol::ErrorCode::FileReadError;
        return false;
    }

    info.fileSize = static_cast<quint64>(fileSize);
    info.sha256 = hash.result();

    return true;
}

bool FileManager::openSegment(
    const Protocol::SegmentRequest& request,
    QFile& file,
    Protocol::ErrorCode& error
) const
{
    if (!openFile(request.fileId, file, error))
    {
        return false;
    }

    const qint64 fileSize = file.size();

    if (fileSize < 0)
    {
        error = Protocol::ErrorCode::FileReadError;
        file.close();
        return false;
    }

    if (!Protocol::isValidSegment(
            request.offset,
            request.length,
            static_cast<quint64>(fileSize)))
    {
        error = Protocol::ErrorCode::InvalidSegment;
        file.close();
        return false;
    }

    if (!file.seek(static_cast<qint64>(request.offset)))
    {
        error = Protocol::ErrorCode::FileReadError;
        file.close();
        return false;
    }

    return true;
}

bool FileManager::readBlock(
    QFile& file,
    quint64 remainingBytes,
    QByteArray& data,
    Protocol::ErrorCode& error
) const
{
    data.clear();

    if (!file.isOpen() || !file.isReadable())
    {
        error = Protocol::ErrorCode::FileReadError;
        return false;
    }

    if (remainingBytes == 0)
    {
        return true;
    }

    const qint64 bytesToRead = static_cast<qint64>(
        qMin(
            remainingBytes,
            static_cast<quint64>(Constants::BLOCK_SIZE)
        )
    );

    const QByteArray block = file.read(bytesToRead);

    if (block.size() != bytesToRead ||
        file.error() != QFileDevice::NoError)
    {
        error = Protocol::ErrorCode::FileReadError;
        return false;
    }

    if (!HomophonicCipher::isValidPlaintext(block))
    {
        error = Protocol::ErrorCode::CipherError;
        return false;
    }

    data = block;

    return true;
}