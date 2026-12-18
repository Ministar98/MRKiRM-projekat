#ifndef CLIENTHANDLER_H
#define CLIENTHANDLER_H

#include <QObject>
#include <QTcpSocket>
#include <QFile>

#include "messageparser.h"
#include "protocol.h"
#include "filemanager.h"

class ClientHandler : public QObject
{
    Q_OBJECT

public:
    explicit ClientHandler(
        QTcpSocket* socket,
        const FileManager& fileManager,
        QObject* parent = nullptr
    );

    void start();

signals:
    void finished();

private slots:
    void onReadyRead();
    void onDisconnected();
    void onBytesWritten(qint64 bytes);
    void sendNextBlocks();

private:
    void processMessage(
        const Protocol::Message& message
    );

    void handleFileInfoRequest(
        const Protocol::Message& message
    );

    void handleSegmentRequest(
        const Protocol::Message& message
    );

    bool sendMessage(
        const Protocol::Message& message
    );

    void sendError(
        Protocol::ErrorCode code
    );

    void closeConnection();
    void abortConnection();
    void scheduleTransfer();

    QTcpSocket* m_socket;

    const FileManager& m_fileManager;

    MessageParser m_parser;

    QFile m_file;

    quint64 m_remainingBytes = 0;
    quint64 m_totalSegmentBytes = 0;

    bool m_requestReceived = false;
    bool m_transferActive = false;
    bool m_transferScheduled = false;
    bool m_closing = false;
    bool m_finished = false;

    static constexpr qint64 MAX_PENDING_BYTES =
        64 * 1024;

    static constexpr int MAX_BLOCKS_PER_BATCH = 16;
};

#endif // CLIENTHANDLER_H