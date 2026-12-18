#include "clienthandler.h"
#include "constants.h"

#include <QHostAddress>
#include <QDebug>

ClientHandler::ClientHandler(
    QTcpSocket* socket,
    QObject* parent)
    : QObject(parent),
      m_socket(socket)
{
    Q_ASSERT(m_socket != nullptr);

    m_socket->setParent(this);

    m_socket->setReadBufferSize(64 * 1024);

    connect(
        m_socket,
        &QTcpSocket::readyRead,
        this,
        &ClientHandler::onReadyRead);

    connect(
        m_socket,
        &QTcpSocket::disconnected,
        this,
        &ClientHandler::onDisconnected);
}

void ClientHandler::start()
{
    qInfo() << "Client connected:"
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

        QList<Protocol::Message> messages;

        if (!m_parser.feed(data, messages))
        {
            qWarning() << "Invalid protocol header";

            sendError(
                Protocol::ErrorCode::InvalidMessage);

            return;
        }

        for (const Protocol::Message& message : messages)
        {
            if (m_closing)
            {
                return;
            }

            processMessage(message);
        }
    }
}

void ClientHandler::processMessage(
    const Protocol::Message& message)
{
    if (m_requestReceived)
    {
        sendError(
            Protocol::ErrorCode::InvalidMessage);

        return;
    }

    m_requestReceived = true;

    switch (message.type)
    {
    case Protocol::MessageType::FileInfoRequest:
    {
        QByteArray fileId;

        if (!Protocol::parseFileInfoRequest(
                message, fileId))
        {
            sendError(
                Protocol::ErrorCode::InvalidMessage);

            return;
        }

        qInfo() << "FILE_INFO_REQ:"
                << fileId;

        // File access will be implemented later.
        sendError(
            Protocol::ErrorCode::InternalError);

        break;
    }

    case Protocol::MessageType::SegmentRequest:
    {
        Protocol::SegmentRequest request;

        if (!Protocol::parseSegmentRequest(
                message, request))
        {
            sendError(
                Protocol::ErrorCode::InvalidMessage);

            return;
        }

        qInfo() << "SEGMENT_REQ:"
                << request.fileId;

        qInfo() << "Offset:"
                << request.offset;

        qInfo() << "Length:"
                << request.length;

        // Segment transfer will be implemented later.
        sendError(
            Protocol::ErrorCode::InternalError);

        break;
    }

    default:
        sendError(
            Protocol::ErrorCode::InvalidMessage);

        break;
    }
}

bool ClientHandler::sendMessage(
    const Protocol::Message& message)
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

    const qint64 written = m_socket->write(data);

    return written == data.size();
}

void ClientHandler::sendError(
    Protocol::ErrorCode code)
{
    if (m_closing)
    {
        return;
    }

    m_closing = true;

    Protocol::Message message;

    if (!Protocol::createError(code, message) ||
        !sendMessage(message))
    {
        m_socket->abort();
        return;
    }

    m_socket->disconnectFromHost();
}

void ClientHandler::onDisconnected()
{
    if (m_finished)
    {
        return;
    }

    m_finished = true;
    m_closing = true;

    if (m_parser.bufferedBytes() > 0)
    {
        qWarning()
            << "Connection closed with incomplete message";
    }

    qInfo() << "Client disconnected";

    emit finished();
}