#ifndef CONNECTIONMANAGER_H
#define CONNECTIONMANAGER_H

#include <QObject>
#include <QTcpServer>
#include <QSet>
#include <QString>

#include "clienthandler.h"
#include "filemanager.h"

class ConnectionManager : public QObject
{
    Q_OBJECT

public:
    explicit ConnectionManager(
        const QString& rootDirectory,
        QObject* parent = nullptr
    );

    ~ConnectionManager() override;

    bool start();

    int activeConnectionCount() const;

private slots:
    void onNewConnection();

private:
    FileManager m_fileManager;

    QTcpServer m_server;

    QSet<ClientHandler*> m_clients;
};

#endif // CONNECTIONMANAGER_H