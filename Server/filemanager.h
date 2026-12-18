#ifndef FILEMANAGER_H
#define FILEMANAGER_H

#include <QString>
#include <QByteArray>
#include <QFile>
#include <QtGlobal>

#include "protocol.h"

class FileManager
{
public:
    explicit FileManager(const QString& rootDirectory);

    QString rootDirectory() const;

    bool getFileInfo(
        const QByteArray& fileId,
        Protocol::FileInfo& info,
        Protocol::ErrorCode& error
    ) const;

    bool openSegment(
        const Protocol::SegmentRequest& request,
        QFile& file,
        Protocol::ErrorCode& error
    ) const;

    bool readBlock(
        QFile& file,
        quint64 remainingBytes,
        QByteArray& data,
        Protocol::ErrorCode& error
    ) const;

private:
    bool resolveFilePath(
        const QByteArray& fileId,
        QString& filePath,
        Protocol::ErrorCode& error
    ) const;

    bool openFile(
        const QByteArray& fileId,
        QFile& file,
        Protocol::ErrorCode& error
    ) const;

    QString m_rootDirectory;
};

#endif // FILEMANAGER_H