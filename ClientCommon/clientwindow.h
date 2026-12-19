#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QWidget>
#include <QHostAddress>
#include <QString>
#include <QElapsedTimer>

#include "downloadmanager.h"

class QLineEdit;
class QSpinBox;
class QPushButton;
class QProgressBar;
class QLabel;
class QTableWidget;
class QPlainTextEdit;
class QTimer;

class ClientWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ClientWindow(
        const QString& applicationName,
        const QHostAddress& defaultAddress,
        QWidget* parent = nullptr
    );

private slots:
    void browseOutput();
    void startDownload();
    void cancelDownload();

    void onSegmentProgressChanged(
        int segmentIndex,
        quint64 receivedBytes,
        quint64 totalBytes
    );

    void onMetadataReceived(
        quint64 fileSize,
        const QByteArray& sha256
    );

    void onDownloadStarted(
        quint64 fileSize,
        int connectionCount
    );

    void onProgressChanged(
        quint64 receivedBytes,
        quint64 totalBytes
    );

    void onSegmentFinished(
        int segmentIndex,
        quint64 segmentLength
    );

    void onDownloadCompleted(
        const QString& outputPath,
        quint64 fileSize
    );

    void onDownloadFailed(
        const QString& reason
    );

    void updateStatistics();

private:
    void setupUi();
    void setupConnections();
    void appendLog(const QString& message);
    void setBusy(bool busy);
    void resetProgress();

    QString m_applicationName;
    QHostAddress m_defaultAddress;

    DownloadManager m_downloadManager;

    QElapsedTimer m_elapsedTimer;

    QTimer* m_statisticsTimer = nullptr;

    quint64 m_receivedBytes = 0;
    quint64 m_totalBytes = 0;

    bool m_cancelRequested = false;

    QLineEdit* m_addressEdit = nullptr;
    QLineEdit* m_fileIdEdit = nullptr;
    QLineEdit* m_outputEdit = nullptr;

    QSpinBox* m_connectionsSpin = nullptr;

    QPushButton* m_browseButton = nullptr;
    QPushButton* m_downloadButton = nullptr;
    QPushButton* m_cancelButton = nullptr;

    QProgressBar* m_progressBar = nullptr;

    QLabel* m_statusLabel = nullptr;
    QLabel* m_downloadedLabel = nullptr;
    QLabel* m_speedLabel = nullptr;
    QLabel* m_elapsedLabel = nullptr;
    QLabel* m_remainingLabel = nullptr;

    QTableWidget* m_segmentTable = nullptr;

    QPlainTextEdit* m_logEdit = nullptr;
};

#endif // CLIENTWINDOW_H
