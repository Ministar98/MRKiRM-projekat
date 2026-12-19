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
    m_connectionInfo.clear();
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

    qInfo()
        << "Maximum active connections:"
        << Constants::MAX_ACTIVE_CONNECTIONS;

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

if (activeConnectionCount() >=
    Constants::MAX_ACTIVE_CONNECTIONS)
{
    qWarning()
        << "Connection rejected:"
        << "Maximum active connections reached"
        << activeConnectionCount();

    emit logMessage(
        QString(
            "Connection rejected: "
            "maximum active connections (%1) reached"
        ).arg(Constants::MAX_ACTIVE_CONNECTIONS)
    );

    socket->abort();
    socket->deleteLater();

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

ConnectionInfo info;

info.id = m_nextConnectionId++;

const QHostAddress peerAddress =
    socket->peerAddress();

const QString address =
    peerAddress.toString();

if (peerAddress.protocol() ==
        QAbstractSocket::IPv4Protocol ||
    address.startsWith(
        "::ffff:",
        Qt::CaseInsensitive
    ))
{
    info.protocol = "IPv4";

    info.address = QHostAddress(
        peerAddress.toIPv4Address()
    ).toString();
}
else
{
    info.protocol = "IPv6";
    info.address = address;
}

info.port = socket->peerPort();

m_connectionInfo.insert(handler, info);

        connect(
            handler,
            &ClientHandler::finished,
            this,
            [this, handler]()
            {
            m_clients.remove(handler);

const ConnectionInfo info =
    m_connectionInfo.take(handler);

emit logMessage(
    QString("Connection #%1 disconnected (%2)")
        .arg(info.id)
        .arg(info.protocol)
);

emit connectionsChanged();

                qInfo()
                    << "Active connections:"
                    << activeConnectionCount();

                handler->deleteLater();
            }
        );

        qInfo()
            << "Active connections:"
            << activeConnectionCount();

emit logMessage(
    QString("Connection #%1: %2 [%3]:%4")
        .arg(info.id)
        .arg(info.protocol)
        .arg(info.address)
        .arg(info.port)
);

emit connectionsChanged();

        handler->start();
    }
}
QList<ConnectionInfo>
ConnectionManager::activeConnections() const
{
    return m_connectionInfo.values();
}