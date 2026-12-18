#include "connectionmanager.h"
#include "constants.h"

#include <QHostAddress>
#include <QDebug>
#include <QDir>

ConnectionManager::ConnectionManager(
    const QString& rootDirectory,
    const RateLimitConfig& rateConfig,
    QObject* parent
)
    : QObject(parent),
      m_fileManager(rootDirectory),
      m_rateConfig(rateConfig),
      m_globalRateLimiter(
          rateConfig.bytesPerSecond
      )
{
    connect(
        &m_server,
        &QTcpServer::newConnection,
        this,
        &ConnectionManager::onNewConnection
    );
}

ConnectionManager::~ConnectionManager()
{
    m_server.close();

    const auto handlers =
        findChildren<ClientHandler*>(
            QString(),
            Qt::FindDirectChildrenOnly
        );

    for (ClientHandler* handler : handlers)
    {
        disconnect(handler, nullptr, this, nullptr);
        delete handler;
    }

    m_clients.clear();
}

bool ConnectionManager::start()
{
    if (!QDir(m_fileManager.rootDirectory()).exists())
    {
        qCritical()
            << "File directory does not exist:"
            << m_fileManager.rootDirectory();

        return false;
    }

    m_server.setMaxPendingConnections(64);

    if (!m_server.listen(
            QHostAddress::Any,
            Constants::SERVER_PORT))
    {
        qCritical()
            << "Server listen failed:"
            << m_server.errorString();

        return false;
    }

    qInfo() << "Dual-stack TCP server started";

    qInfo()
        << "Listening address:"
        << m_server.serverAddress().toString();

    qInfo()
        << "Listening port:"
        << m_server.serverPort();

    qInfo()
        << "File directory:"
        << m_fileManager.rootDirectory();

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
            new ClientHandler(
            socket,
            m_fileManager,
            m_rateConfig,
            &m_globalRateLimiter,
            this
        );

        m_clients.insert(handler);

        connect(
            handler,
            &ClientHandler::finished,
            this,
            [this, handler]()
            {
                m_clients.remove(handler);

                qInfo()
                    << "Active connections:"
                    << activeConnectionCount();

                handler->deleteLater();
            }
        );

        qInfo()
            << "Active connections:"
            << activeConnectionCount();

        handler->start();
    }
}