#ifndef DOWNLOADMANAGER_H
#define DOWNLOADMANAGER_H

#include <QObject>
#include <QHostAddress>
#include <QByteArray>
#include <QString>
#include <QVector>
#include <QTemporaryDir>

#include <memory>
#include <vector>

#include "tcpclient.h"
#include "segmentplanner.h"
#include "segmentwriter.h"

class DownloadManager : public QObject
{
    Q_OBJECT

public:
    explicit DownloadManager(
        QObject* parent = nullptr
    );

    ~DownloadManager() override;

    bool startDownload(
        const QHostAddress& address,
        const QByteArray& fileId,
        int connectionCount,
        const QString& outputPath
    );

    bool isBusy() const;

    void cancel();

signals:
    void metadataReceived(
        quint64 fileSize,
        const QByteArray& sha256
    );

    void downloadStarted(
        quint64 fileSize,
        int connectionCount
    );

    void progressChanged(
        quint64 receivedBytes,
        quint64 totalBytes
    );

    void segmentFinished(
        int segmentIndex,
        quint64 segmentLength
    );

    void downloadCompleted(
        const QString& outputPath,
        quint64 fileSize
    );

    void downloadFailed(
        const QString& reason
    );

    void segmentProgressChanged(
        int segmentIndex,
        quint64 receivedBytes,
        quint64 totalBytes
    );

private:
    enum class State
    {
        Idle,
        FetchingMetadata,
        Downloading,
        Assembling,
        Verifying,
        Completed,
        Failed
    };
    bool checkDiskSpace(QString& reason) const;

    struct SegmentTask
    {
        FileSegment segment;

        TcpClient* client = nullptr;

        std::unique_ptr<SegmentWriter> writer;

        QString temporaryPath;

        quint64 receivedBytes = 0;

        bool completed = false;
    };

    void onFileInfoReceived(
        quint64 fileSize,
        const QByteArray& sha256
    );

    bool startSegments();

    void onSegmentData(
        int index,
        const QByteArray& data
    );

    void onSegmentCompleted(int index);

    void assembleFile();

    void scheduleAssembly();

    bool isCurrentGeneration(quint64 generation) const;

    void finishDownload();

    void failDownload(
        const QString& reason
    );

    void cleanup();

    State m_state = State::Idle;

    quint64 m_generation = 0;

    QHostAddress m_address;

    QByteArray m_fileId;

    QString m_outputPath;

    int m_requestedConnections = 0;

    quint64 m_fileSize = 0;

    QByteArray m_expectedHash;

    quint64 m_receivedBytes = 0;

    int m_completedSegments = 0;

    TcpClient* m_metadataClient = nullptr;

    QVector<FileSegment> m_segments;

    std::vector<
        std::unique_ptr<SegmentTask>
    > m_tasks;

    std::unique_ptr<QTemporaryDir>
        m_temporaryDirectory;
};

#endif // DOWNLOADMANAGER_H