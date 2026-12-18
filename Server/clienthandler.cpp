#include "clienthandler.h"
#include "constants.h"

#include <QHostAddress>
#include <QDebug>
#include <QTimer>

ClientHandler::ClientHandler(
    QTcpSocket* socket,
    const FileManager& fileManager,
    QObject* parent
)
    : QObject(parent),
      m_socket(socket),
      m_fileManager(fileManager)
{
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

    qInfo() << "Segment transfer started";

    scheduleTransfer();
}

void ClientHandler::scheduleTransfer()
{
    if (m_closing ||
        !m_transferActive ||
        m_transferScheduled)
    {
        return;
    }

    m_transferScheduled = true;

    QTimer::singleShot(
        0,
        this,
        &ClientHandler::sendNextBlocks
    );
}

void ClientHandler::onBytesWritten(qint64 bytes)
{
    Q_UNUSED(bytes);

    if (m_transferActive && !m_closing)
    {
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

    return written == data.size();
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
    if (m_closing)
    {
        return;
    }

    m_closing = true;
    m_transferActive = false;
    m_transferScheduled = false;

    if (m_file.isOpen())
    {
        m_file.close();
    }

    if (m_socket->state() ==
        QAbstractSocket::UnconnectedState)
    {
        onDisconnected();
        return;
    }

    m_socket->disconnectFromHost();
}

void ClientHandler::abortConnection()
{
    if (m_finished)
    {
        return;
    }

    m_closing = true;
    m_transferActive = false;
    m_transferScheduled = false;

    if (m_file.isOpen())
    {
        m_file.close();
    }

    qWarning() << "Connection aborted";

    if (m_socket->state() ==
        QAbstractSocket::UnconnectedState)
    {
        onDisconnected();
        return;
    }

    m_socket->abort();
}

void ClientHandler::onDisconnected()
{
    if (m_finished)
    {
        return;
    }

    m_finished = true;
    m_closing = true;
    m_transferActive = false;
    m_transferScheduled = false;

    if (m_file.isOpen())
    {
        m_file.close();
    }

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