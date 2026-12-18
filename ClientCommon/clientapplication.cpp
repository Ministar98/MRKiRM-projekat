#include "clientapplication.h"
#include "tcpclient.h"
#include "segmentwriter.h"
#include "common.h"

#include <QCoreApplication>
#include <QDebug>
#include <QStringList>
#include <QTimer>
#include <QDir>

namespace
{

QString errorDescription(quint8 code)
{
    switch (static_cast<Protocol::ErrorCode>(code))
    {
    case Protocol::ErrorCode::FileNotFound:
        return "File not found";

    case Protocol::ErrorCode::InvalidSegment:
        return "Invalid segment";

    case Protocol::ErrorCode::InvalidMessage:
        return "Invalid message";

    case Protocol::ErrorCode::CipherError:
        return "Cipher error";

    case Protocol::ErrorCode::FileReadError:
        return "File read error";

    case Protocol::ErrorCode::InternalError:
        return "Internal server error";

    default:
        return "Unknown server error";
    }
}

void printUsage(const QString& applicationName)
{
    qInfo().noquote()
        << "Usage:";

    qInfo().noquote()
        << applicationName
        << "info <FileId>";

    qInfo().noquote()
        << applicationName
        << "segment <FileId> <Offset> <Length>";
}

bool parseUnsigned(
    const QString& text,
    quint64& value
)
{
    if (text.isEmpty())
    {
        return false;
    }

    for (const QChar character : text)
    {
        if (character < QLatin1Char('0') ||
            character > QLatin1Char('9'))
        {
            return false;
        }
    }

    bool ok = false;

    value = text.toULongLong(&ok, 10);

    return ok;
}

} // namespace

namespace ClientApplication
{

int run(
    QCoreApplication& app,
    const QString& applicationName,
    const QHostAddress& serverAddress
)
{
    Common::printStartupInfo(applicationName);

    qInfo()
        << "Server address:"
        << serverAddress.toString();

    const QStringList arguments =
        app.arguments();

    if (arguments.size() < 3)
    {
        printUsage(applicationName);
        return 1;
    }

    const QString command = arguments.at(1);

    const bool infoMode =
        command == "info" &&
        arguments.size() == 3;

    const bool segmentMode =
        command == "segment" &&
        arguments.size() == 5;

    if (!infoMode && !segmentMode)
    {
        printUsage(applicationName);
        return 1;
    }

    const QByteArray fileId =
        arguments.at(2).toUtf8();

    if (!Protocol::isValidFileId(fileId))
    {
        qCritical() << "Invalid file ID";
        return 1;
    }

    Protocol::SegmentRequest request;

    request.fileId = fileId;

    if (segmentMode)
    {
        if (!parseUnsigned(
                arguments.at(3),
                request.offset) ||
            !parseUnsigned(
                arguments.at(4),
                request.length) ||
            request.length == 0)
        {
            qCritical()
                << "Invalid offset or segment length";

            return 1;
        }
    }

    SegmentWriter writer;
    TcpClient client;

    quint64 receivedBytes = 0;

    QString outputPath;

    bool localWriteFailed = false;

    if (segmentMode)
    {
        const QDir executableDirectory(
            QCoreApplication::applicationDirPath()
        );

        const QString downloadsPath =
            QDir(
                executableDirectory.absoluteFilePath(
                    "../../../Downloads"
                )
            ).absolutePath();

        if (!QDir().mkpath(downloadsPath))
        {
            qCritical()
                << "Cannot create Downloads directory";

            return 4;
        }

        const QString outputName =
            QString("%1_%2_%3_%4.txt")
                .arg(applicationName)
                .arg(QString::fromLatin1(fileId))
                .arg(request.offset)
                .arg(request.length);

        outputPath =
            QDir(downloadsPath).filePath(outputName);

        if (!writer.open(
                outputPath,
                request.length))
        {
            qCritical()
                << "Cannot open output file:"
                << writer.errorString();

            return 4;
        }

        qInfo()
            << "Output file:"
            << outputPath;
    }

    QObject::connect(
        &client,
        &TcpClient::fileInfoReceived,
        &app,
        [&](quint64 fileSize,
            const QByteArray& sha256)
        {
            qInfo()
                << "File information received";

            qInfo()
                << "File size:"
                << fileSize;

            qInfo()
                << "SHA-256:"
                << sha256.toHex();

            app.exit(0);
        }
    );

    QObject::connect(
        &client,
        &TcpClient::segmentDataReceived,
        &app,
        [&](const QByteArray& data)
        {
            if (localWriteFailed)
            {
                return;
            }

            if (!writer.writeBlock(data))
            {
                localWriteFailed = true;

                qCritical()
                    << "Output write failed:"
                    << writer.errorString();

                writer.cancel();

                client.cancel();

                app.exit(4);

                return;
            }

            receivedBytes +=
                static_cast<quint64>(data.size());

            qInfo()
                << "Received block:"
                << data.size()
                << "bytes";
        }
    );

    QObject::connect(
        &client,
        &TcpClient::segmentCompleted,
        &app,
        [&]()
        {
            if (localWriteFailed)
            {
                return;
            }

            if (!writer.commit())
            {
                qCritical()
                    << "Cannot save output file:"
                    << writer.errorString();

                app.exit(4);

                return;
            }

            qInfo()
                << "Segment transfer completed";

            qInfo()
                << "Total received bytes:"
                << receivedBytes;

            qInfo()
                << "File saved successfully:"
                << outputPath;

            app.exit(0);
        }
    );

    QObject::connect(
        &client,
        &TcpClient::serverErrorReceived,
        &app,
        [&](quint8 errorCode)
        {
            writer.cancel();

            qCritical()
                << "Server error code:"
                << static_cast<int>(errorCode);

            qCritical().noquote()
                << errorDescription(errorCode);

            app.exit(2);
        }
    );

    QObject::connect(
        &client,
        &TcpClient::requestFailed,
        &app,
        [&](const QString& reason)
        {
            writer.cancel();

            if (localWriteFailed)
            {
                app.exit(4);
                return;
            }

            qCritical()
                << "Request failed:"
                << reason;

            app.exit(3);
        }
    );

    QTimer::singleShot(
        0,
        &app,
        [&]()
        {
            bool started = false;

            if (infoMode)
            {
                qInfo()
                    << "Sending FILE_INFO_REQ";

                qInfo()
                    << "File ID:"
                    << fileId;

                started =
                    client.requestFileInfo(
                        serverAddress,
                        fileId
                    );
            }
            else
            {
                qInfo()
                    << "Sending SEGMENT_REQ";

                qInfo()
                    << "File ID:"
                    << request.fileId;

                qInfo()
                    << "Offset:"
                    << request.offset;

                qInfo()
                    << "Length:"
                    << request.length;

                started =
                    client.requestSegment(
                        serverAddress,
                        request
                    );
            }

            if (!started)
            {
                writer.cancel();

                qCritical()
                    << "Cannot start request";

                app.exit(1);
            }
        }
    );

    return app.exec();
}

} // namespace ClientApplication