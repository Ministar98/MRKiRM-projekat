#ifndef CONNECTIONMANAGER_H
#define CONNECTIONMANAGER_H

#include <QObject>
#include <QTcpServer>
#include <QSet>

#include "clienthandler.h"

class ConnectionManager : public QObject
{
    Q_OBJECT

public:
    explicit ConnectionManager(
        QObject* parent = nullptr);

    bool start();

    int activeConnectionCount() const;

private slots:
    void onNewConnection();

private:
    QTcpServer m_server;
    QSet<ClientHandler*> m_clients;
};

#endif // CONNECTIONMANAGER_H