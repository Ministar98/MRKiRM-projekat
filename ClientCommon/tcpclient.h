#ifndef TCPCLIENT_H
#define TCPCLIENT_H

#include <QObject>
#include <QTcpSocket>
#include <QHostAddress>
#include <QTimer>
#include <QString>

#include "protocol.h"
#include "messageparser.h"

class TcpClient : public QObject
{
    Q_OBJECT

public:
    explicit TcpClient(QObject* parent = nullptr);

    bool requestFileInfo(
        const QHostAddress& address,
        const QByteArray& fileId);

    bool requestSegment(
        const QHostAddress& address,
        const Protocol::SegmentRequest& request);

    bool isBusy() const;

    void cancel();

signals:
    void fileInfoReceived(
        quint64 fileSize,
        const QByteArray& sha256);

    void segmentDataReceived(
        const QByteArray& data);

    void segmentCompleted();

    void serverErrorReceived(
        quint8 errorCode);

    void requestFailed(
        const QString& reason);

private slots:
    void onConnected();
    void onReadyRead();
    void onDisconnected();

    void onSocketError(
        QAbstractSocket::SocketError error);

    void onTimeout();

private:
    enum class State
    {
        Idle,
        Connecting,
        WaitingForFileInfo,
        ReceivingSegment,
        Closing
    };

    bool startRequest(
        const QHostAddress& address,
        const Protocol::Message& message,
        quint64 expectedBytes);

    void processMessage(
        const Protocol::Message& message);

    void finishRequest();

    void failRequest(
        const QString& reason);

    QTcpSocket m_socket;
    QTimer m_timer;

    MessageParser m_parser;

    Protocol::Message m_request;

    State m_state = State::Idle;

    quint64 m_requestGeneration = 0;
    quint64 m_expectedBytes = 0;
    quint64 m_receivedBytes = 0;
};

#endif // TCPCLIENT_H