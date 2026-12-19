#ifndef CONNECTIONMANAGER_H
#define CONNECTIONMANAGER_H

#include <QObject>
#include <QTcpServer>
#include <QSet>
#include <QString>
#include <QHash>
#include <QList>

#include "globalratelimiter.h"
#include "clienthandler.h"
#include "filemanager.h"
#include "ratelimiter.h"

struct ConnectionInfo
{
    quint64 id = 0;
    QString protocol;
    QString address;
    quint16 port = 0;
};

class ConnectionManager : public QObject
{
    Q_OBJECT

public:
    explicit ConnectionManager(
        const QString& rootDirectory,
        const RateLimitConfig& rateConfig = RateLimitConfig(),
        QObject* parent = nullptr
    );

    ~ConnectionManager() override;

    bool start();

    int activeConnectionCount() const;

    QList<ConnectionInfo> activeConnections() const;

signals:
    void connectionsChanged();
    void logMessage(const QString& message);

private slots:
    void onNewConnection();

private:
    FileManager m_fileManager;

    RateLimitConfig m_rateConfig;

    GlobalRateLimiter m_globalRateLimiter;

    QTcpServer m_server;

    QSet<ClientHandler*> m_clients;

    QHash<ClientHandler*, ConnectionInfo> m_connectionInfo;

    quint64 m_nextConnectionId = 1;
};

#endif // CONNECTIONMANAGER_H