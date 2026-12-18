#include "clientapplication.h"
#include "tcpclient.h"
#include "common.h"

#include <QDebug>
#include <QStringList>
#include <QTimer>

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
        quint64& value)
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
}

int ClientApplication::run(
    QCoreApplication& app,
    const QString& applicationName,
    const QHostAddress& serverAddress)
{
    Common::printStartupInfo(applicationName);

    qInfo() << "Server address:"
            << serverAddress.toString();

    const QStringList args = app.arguments();

    if (args.size() < 2)
    {
        printUsage(applicationName);
        return 1;
    }

    const QString command = args.at(1);

    const bool infoRequest =
        command == "info" &&
        args.size() == 3;

    const bool segmentRequest =
        command == "segment" &&
        args.size() == 5;

    if (!infoRequest && !segmentRequest)
    {
        printUsage(applicationName);
        return 1;
    }

    const QByteArray fileId =
        args.at(2).toUtf8();

    if (!Protocol::isValidFileId(fileId))
    {
        qCritical() << "Invalid file identifier";
        return 1;
    }

    Protocol::SegmentRequest segment;

    if (segmentRequest)
    {
        segment.fileId = fileId;

        if (!parseUnsigned(
                args.at(3), segment.offset) ||
            !parseUnsigned(
                args.at(4), segment.length) ||
            segment.length == 0)
        {
            qCritical()
                << "Invalid offset or segment length";

            return 1;
        }
    }

    TcpClient client;

    quint64 receivedBytes = 0;

    QObject::connect(
        &client,
        &TcpClient::fileInfoReceived,
        &app,
        [&](quint64 fileSize,
            const QByteArray& sha256)
        {
            qInfo() << "File information received";
            qInfo() << "File size:" << fileSize;
            qInfo() << "SHA-256:" << sha256.toHex();

            app.exit(0);
        });

    QObject::connect(
        &client,
        &TcpClient::segmentDataReceived,
        &app,
        [&](const QByteArray& data)
        {
            receivedBytes +=
                static_cast<quint64>(data.size());

            qInfo() << "Received block:"
                    << data.size()
                    << "bytes";
        });

    QObject::connect(
        &client,
        &TcpClient::segmentCompleted,
        &app,
        [&]()
        {
            qInfo() << "Segment transfer completed";

            qInfo() << "Total received bytes:"
                    << receivedBytes;

            app.exit(0);
        });

    QObject::connect(
        &client,
        &TcpClient::serverErrorReceived,
        &app,
        [&](quint8 errorCode)
        {
            qWarning() << "Server error code:"
                       << static_cast<int>(errorCode);

            qWarning().noquote()
                << errorDescription(errorCode);

            app.exit(2);
        });

    QObject::connect(
        &client,
        &TcpClient::requestFailed,
        &app,
        [&](const QString& reason)
        {
            qCritical().noquote()
                << "Request failed:" << reason;

            app.exit(3);
        });

    QTimer::singleShot(
        0,
        &app,
        [&]()
        {
            bool started = false;

            if (infoRequest)
            {
                qInfo() << "Sending FILE_INFO_REQ";
                qInfo() << "File ID:" << fileId;

                started = client.requestFileInfo(
                    serverAddress,
                    fileId);
            }
            else
            {
                qInfo() << "Sending SEGMENT_REQ";
                qInfo() << "File ID:" << fileId;
                qInfo() << "Offset:" << segment.offset;
                qInfo() << "Length:" << segment.length;

                started = client.requestSegment(
                    serverAddress,
                    segment);
            }

            if (!started)
            {
                qCritical()
                    << "Unable to start request";

                app.exit(1);
            }
        });

    return app.exec();
}