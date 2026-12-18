#ifndef CLIENTHANDLER_H
#define CLIENTHANDLER_H

#include <QObject>
#include <QTcpSocket>

#include "messageparser.h"
#include "protocol.h"

class ClientHandler : public QObject
{
    Q_OBJECT

public:
    explicit ClientHandler(
        QTcpSocket* socket,
        QObject* parent = nullptr);

    void start();

signals:
    void finished();

private slots:
    void onReadyRead();
    void onDisconnected();

private:
    void processMessage(
        const Protocol::Message& message);

    bool sendMessage(
        const Protocol::Message& message);

    void sendError(
        Protocol::ErrorCode code);

    QTcpSocket* m_socket;
    MessageParser m_parser;

    bool m_requestReceived = false;
    bool m_closing = false;
    bool m_finished = false;
};

#endif // CLIENTHANDLER_H