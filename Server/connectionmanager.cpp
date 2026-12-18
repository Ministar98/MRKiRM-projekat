#include "connectionmanager.h"
#include "constants.h"

#include <QHostAddress>
#include <QDebug>

ConnectionManager::ConnectionManager(
    QObject* parent)
    : QObject(parent)
{
    connect(
        &m_server,
        &QTcpServer::newConnection,
        this,
        &ConnectionManager::onNewConnection);
}

bool ConnectionManager::start()
{
    m_server.setMaxPendingConnections(64);

    if (!m_server.listen(
            QHostAddress::Any,
            Constants::SERVER_PORT))
    {
        qCritical() << "Server listen failed:"
                    << m_server.errorString();

        return false;
    }

    qInfo() << "Dual-stack TCP server started";

    qInfo() << "Listening address:"
            << m_server.serverAddress().toString();

    qInfo() << "Listening port:"
            << m_server.serverPort();

    return true;
}

int ConnectionManager::activeConnectionCount() const
{
    return m_clients.size();
}

void ConnectionManager::onNewConnection()
{
    while (m_server.hasPendingConnections())
    {
        QTcpSocket* socket =
            m_server.nextPendingConnection();

        if (socket == nullptr)
        {
            continue;
        }

        ClientHandler* handler =
            new ClientHandler(socket, this);

        m_clients.insert(handler);

        connect(
            handler,
            &ClientHandler::finished,
            this,
            [this, handler]()
            {
                m_clients.remove(handler);

                qInfo() << "Active connections:"
                        << activeConnectionCount();

                handler->deleteLater();
            });

        qInfo() << "Active connections:"
                << activeConnectionCount();

        handler->start();
    }
}