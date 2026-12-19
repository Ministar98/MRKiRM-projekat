#include "tcpclient.h"
#include "constants.h"

TcpClient::TcpClient(QObject* parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    m_socket.setReadBufferSize(64 * 1024);

    connect(
        &m_socket,
        &QTcpSocket::connected,
        this,
        &TcpClient::onConnected);

    connect(
        &m_socket,
        &QTcpSocket::readyRead,
        this,
        &TcpClient::onReadyRead);

    connect(
        &m_socket,
        &QTcpSocket::disconnected,
        this,
        &TcpClient::onDisconnected);

    connect(
        &m_socket,
        QOverload<QAbstractSocket::SocketError>::of(
            &QTcpSocket::error),
        this,
        &TcpClient::onSocketError);

    connect(
        &m_timer,
        &QTimer::timeout,
        this,
        &TcpClient::onTimeout);
}

bool TcpClient::requestFileInfo(
    const QHostAddress& address,
    const QByteArray& fileId)
{
    Protocol::Message message;

    if (!Protocol::createFileInfoRequest(
            fileId, message))
    {
        return false;
    }

    return startRequest(address, message, 0);
}

bool TcpClient::requestSegment(
    const QHostAddress& address,
    const Protocol::SegmentRequest& request)
{
    Protocol::Message message;

    if (!Protocol::createSegmentRequest(
            request, message))
    {
        return false;
    }

    return startRequest(
        address,
        message,
        request.length);
}

bool TcpClient::isBusy() const
{
    return m_state != State::Idle;
}

bool TcpClient::startRequest(
    const QHostAddress& address,
    const Protocol::Message& message,
    quint64 expectedBytes)
{
    if (isBusy() ||
        address.isNull() ||
        m_socket.state() !=
            QAbstractSocket::UnconnectedState)
    {
        return false;
    }

    ++m_requestGeneration;
    m_parser.reset();

    m_request = message;

    m_expectedBytes = expectedBytes;
    m_receivedBytes = 0;

    m_state = State::Connecting;

    m_timer.start(
        Constants::CONNECTION_TIMEOUT_MS);

    m_socket.connectToHost(
        address,
        Constants::SERVER_PORT);

    return true;
}

void TcpClient::onConnected()
{
    if (m_state != State::Connecting)
    {
        return;
    }

    QByteArray data;

    if (!Protocol::serialize(m_request, data))
    {
        failRequest("Request serialization failed");
        return;
    }

    if (m_request.type ==
        Protocol::MessageType::FileInfoRequest)
    {
        m_state = State::WaitingForFileInfo;
    }
    else
    {
        m_state = State::ReceivingSegment;
    }

    m_timer.start(
        Constants::TRANSFER_TIMEOUT_MS);

const quint64 generation = m_requestGeneration;

const qint64 written = m_socket.write(data);

if (generation != m_requestGeneration ||
    m_state == State::Idle ||
    m_state == State::Closing)
{
    return;
}

if (written != data.size())
{
    failRequest("Request transmission failed");
    return;
}
}

void TcpClient::onReadyRead()
{
    const quint64 generation = m_requestGeneration;

    while ((m_state == State::WaitingForFileInfo ||
            m_state == State::ReceivingSegment) &&
           m_socket.bytesAvailable() > 0)
    {
        const QByteArray data =
            m_socket.read(8192);

        if (data.isEmpty())
        {
            break;
        }

        m_timer.start(
            Constants::TRANSFER_TIMEOUT_MS);

        QList<Protocol::Message> messages;

        if (!m_parser.feed(data, messages))
        {
            failRequest("Invalid protocol header");
            return;
        }

        for (int i = 0; i < messages.size(); ++i)
        {
            const Protocol::Message& message =
                messages.at(i);

            const bool terminalMessage =
                message.type ==
                    Protocol::MessageType::Error ||
                message.type ==
                    Protocol::MessageType::FileInfoResponse ||
                message.type ==
                    Protocol::MessageType::SegmentEnd;

            if (terminalMessage &&
                (i != messages.size() - 1 ||
                 m_parser.bufferedBytes() != 0 ||
                 m_socket.bytesAvailable() != 0))
            {
                failRequest(
                    "Unexpected data after terminal message");

                return;
            }

            processMessage(message);

            if (generation != m_requestGeneration ||
                m_state == State::Idle ||
                m_state == State::Closing)
            {
                return;
            }
        }
    }
}

void TcpClient::processMessage(
    const Protocol::Message& message)
{
    if (message.type ==
        Protocol::MessageType::Error)
    {
        Protocol::ErrorCode errorCode;

        if (!Protocol::parseError(
                message, errorCode))
        {
            failRequest("Invalid ERROR message");
            return;
        }

        finishRequest();

        emit serverErrorReceived(
            static_cast<quint8>(errorCode));

        return;
    }

    switch (m_state)
    {
    case State::WaitingForFileInfo:
    {
        Protocol::FileInfo info;

        if (!Protocol::parseFileInfoResponse(
                message, info))
        {
            failRequest(
                "Invalid FILE_INFO_RESP message");

            return;
        }

        finishRequest();

        emit fileInfoReceived(
            info.fileSize,
            info.sha256);

        break;
    }

    case State::ReceivingSegment:
    {
        if (message.type ==
            Protocol::MessageType::SegmentData)
        {
            QByteArray data;

            if (!Protocol::parseSegmentData(
                    message, data))
            {
                failRequest(
                    "Invalid SEGMENT_DATA message");

                return;
            }

            const quint64 blockSize =
                static_cast<quint64>(data.size());

            if (m_receivedBytes > m_expectedBytes ||
                blockSize >
                    m_expectedBytes - m_receivedBytes)
            {
                failRequest(
                    "Received more bytes than expected");

                return;
            }

            m_receivedBytes += blockSize;

            emit segmentDataReceived(data);

            return;
        }

        if (message.type ==
            Protocol::MessageType::SegmentEnd)
        {
            if (!Protocol::parseSegmentEnd(message))
            {
                failRequest(
                    "Invalid SEGMENT_END message");

                return;
            }

            if (m_receivedBytes != m_expectedBytes)
            {
                failRequest(
                    "Incomplete segment received");

                return;
            }

            finishRequest();

            emit segmentCompleted();

            return;
        }

        failRequest(
            "Unexpected message during segment transfer");

        break;
    }

    default:
        failRequest("Unexpected protocol message");
        break;
    }
}

void TcpClient::finishRequest()
{
    m_timer.stop();

    m_state = State::Closing;

    m_timer.start(
        Constants::CLIENT_CLOSING_TIMEOUT_MS
    );

    m_socket.disconnectFromHost();

    if (m_socket.state() ==
        QAbstractSocket::UnconnectedState)
    {
        m_timer.stop();

        m_state = State::Idle;
    }
}

void TcpClient::failRequest(
    const QString& reason)
{
    if (m_state == State::Idle ||
        m_state == State::Closing)
    {
        return;
    }

    m_timer.stop();

    m_state = State::Closing;

    m_socket.abort();

    m_parser.reset();

    m_state = State::Idle;

    emit requestFailed(reason);
}

void TcpClient::onDisconnected()
{
    if (m_state == State::Closing)
    {
        m_timer.stop();

        m_state = State::Idle;

        return;
    }

    if (m_state == State::Idle)
    {
        return;
    }

    const quint64 generation = m_requestGeneration;

    if (m_socket.bytesAvailable() > 0)
    {
        onReadyRead();
    }

    if (generation != m_requestGeneration)
    {
        return;
    }

    if (m_state == State::Idle ||
        m_state == State::Closing)
    {
        m_timer.stop();

        m_state = State::Idle;

        return;
    }

    if (m_parser.bufferedBytes() > 0)
    {
        failRequest(
            "Connection closed with incomplete message"
        );

        return;
    }

    failRequest(
        "Server disconnected before request completion"
    );
}

void TcpClient::onSocketError(
    QAbstractSocket::SocketError error)
{
    if (m_state == State::Idle ||
        m_state == State::Closing)
    {
        return;
    }

    if (error ==
        QAbstractSocket::RemoteHostClosedError)
    {
        // Remaining data is handled before
        // processing the disconnected signal.
        return;
    }

    failRequest(m_socket.errorString());
}

void TcpClient::onTimeout()
{
    if (m_state == State::Connecting)
    {
        failRequest("Connection timeout");
    }
    else if (
        m_state == State::WaitingForFileInfo ||
        m_state == State::ReceivingSegment)
    {
        failRequest("Transfer inactivity timeout");
    }
    else if (m_state == State::Closing)
    {
        m_socket.abort();

        m_parser.reset();

        m_state = State::Idle;
    }
}

void TcpClient::cancel()
{
    if (m_state == State::Idle)
    {
        return;
    }

    if (m_state == State::Closing)
    {
        m_timer.stop();

        m_socket.abort();

        m_parser.reset();

        m_state = State::Idle;

        return;
    }

    failRequest("Request cancelled");
}