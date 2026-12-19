#include "clientwindow.h"

#include <QCoreApplication>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QTableWidget>
#include <QHeaderView>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QDateTime>
#include <QDir>
#include <QAbstractItemView>
#include <QTimer>
#include <QFileInfo>
#include <QMessageBox>
#include <QTableWidgetItem>

#include "protocol.h"
#include "segmentplanner.h"

#include "constants.h"

ClientWindow::ClientWindow(
    const QString& applicationName,
    const QHostAddress& defaultAddress,
    QWidget* parent
)
    : QWidget(parent),
      m_applicationName(applicationName),
      m_defaultAddress(defaultAddress)
{
    setupUi();
    setupConnections();

    m_statisticsTimer = new QTimer(this);

    m_statisticsTimer->setInterval(200);

    connect(
        m_statisticsTimer,
        &QTimer::timeout,
        this,
        &ClientWindow::updateStatistics
    );

    setBusy(false);

    appendLog("Application initialized.");
    appendLog("Ready for download.");
}

void ClientWindow::setupUi()
{
    setWindowTitle(
        "FastDownloader - " + m_applicationName
    );

    resize(760, 780);
    setMinimumSize(600, 650);

    QVBoxLayout* mainLayout =
        new QVBoxLayout(this);

    QLabel* titleLabel = new QLabel(
        "FastDownloader"
    );

    titleLabel->setStyleSheet(
        "font-size: 24px; font-weight: bold;"
    );

    mainLayout->addWidget(titleLabel);

    QLabel* subtitleLabel = new QLabel(
        m_applicationName +
        " | Encrypted parallel TCP downloader"
    );

    mainLayout->addWidget(subtitleLabel);

    // Download configuration

    QGroupBox* configGroup =
        new QGroupBox("Download configuration");

    QFormLayout* configLayout =
        new QFormLayout(configGroup);

    m_addressEdit = new QLineEdit(
        m_defaultAddress.toString()
    );

    configLayout->addRow(
        "Server address:",
        m_addressEdit
    );

    QLabel* portLabel = new QLabel(
        QString::number(Constants::SERVER_PORT)
    );

    configLayout->addRow(
        "Server port:",
        portLabel
    );

    m_fileIdEdit = new QLineEdit("OneMiB");

    m_fileIdEdit->setMaxLength(
        Constants::MAX_FILE_ID_LENGTH
    );

    configLayout->addRow(
        "File ID:",
        m_fileIdEdit
    );

    m_connectionsSpin = new QSpinBox();

    m_connectionsSpin->setRange(
        1,
        Constants::MAX_CONNECTIONS
    );

    m_connectionsSpin->setValue(4);

    configLayout->addRow(
        "Parallel connections:",
        m_connectionsSpin
    );

    // Output file selection

    QDir outputDirectory(
        QCoreApplication::applicationDirPath()
    );

    const QString outputPath =
        QDir::cleanPath(
            outputDirectory.absoluteFilePath(
                "../../../Downloads"
            )
        );

    QDir().mkpath(outputPath);

    m_outputEdit = new QLineEdit(
        QDir(outputPath).filePath(
            m_applicationName + "_GUI_OneMiB.txt"
        )
    );

    m_browseButton =
        new QPushButton("Browse...");

    QHBoxLayout* outputLayout =
        new QHBoxLayout();

    outputLayout->addWidget(m_outputEdit);
    outputLayout->addWidget(m_browseButton);

    configLayout->addRow(
        "Save as:",
        outputLayout
    );

    mainLayout->addWidget(configGroup);

    // Download controls

    QHBoxLayout* buttonLayout =
        new QHBoxLayout();

    m_downloadButton =
        new QPushButton("Download");

    m_cancelButton =
        new QPushButton("Cancel");

    m_downloadButton->setMinimumHeight(36);
    m_cancelButton->setMinimumHeight(36);

    // Enabled in F11.4 after integration.
    m_downloadButton->setEnabled(false);
    m_cancelButton->setEnabled(false);

    buttonLayout->addWidget(m_downloadButton);
    buttonLayout->addWidget(m_cancelButton);

    mainLayout->addLayout(buttonLayout);

    // Overall progress

    QGroupBox* progressGroup =
        new QGroupBox("Download progress");

    QVBoxLayout* progressLayout =
        new QVBoxLayout(progressGroup);

    m_statusLabel = new QLabel("Ready");

    m_progressBar = new QProgressBar();

    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(true);

    progressLayout->addWidget(m_statusLabel);
    progressLayout->addWidget(m_progressBar);

    QGridLayout* statisticsLayout =
        new QGridLayout();

    m_downloadedLabel = new QLabel("0 / 0 bytes");
    m_speedLabel = new QLabel("0.00 KiB/s");
    m_elapsedLabel = new QLabel("0.00 s");
    m_remainingLabel = new QLabel("-");

    statisticsLayout->addWidget(
        new QLabel("Downloaded:"), 0, 0
    );

    statisticsLayout->addWidget(
        m_downloadedLabel, 0, 1
    );

    statisticsLayout->addWidget(
        new QLabel("Average speed:"), 0, 2
    );

    statisticsLayout->addWidget(
        m_speedLabel, 0, 3
    );

    statisticsLayout->addWidget(
        new QLabel("Elapsed time:"), 1, 0
    );

    statisticsLayout->addWidget(
        m_elapsedLabel, 1, 1
    );

    statisticsLayout->addWidget(
        new QLabel("Remaining time:"), 1, 2
    );

    statisticsLayout->addWidget(
        m_remainingLabel, 1, 3
    );

    progressLayout->addLayout(
        statisticsLayout
    );

    mainLayout->addWidget(progressGroup);

    // Segment table

    QGroupBox* segmentGroup =
        new QGroupBox("TCP segment progress");

    QVBoxLayout* segmentLayout =
        new QVBoxLayout(segmentGroup);

    m_segmentTable = new QTableWidget();

    m_segmentTable->setColumnCount(5);

    m_segmentTable->setHorizontalHeaderLabels(
        QStringList()
            << "Segment"
            << "Offset"
            << "Length"
            << "Progress"
            << "Status"
    );

    m_segmentTable->horizontalHeader()
        ->setSectionResizeMode(
            QHeaderView::Stretch
        );

    m_segmentTable->verticalHeader()
        ->setVisible(false);

    m_segmentTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    m_segmentTable->setSelectionMode(
        QAbstractItemView::NoSelection
    );

    m_segmentTable->setAlternatingRowColors(true);

    segmentLayout->addWidget(m_segmentTable);

    mainLayout->addWidget(segmentGroup, 2);

    // Activity log

    QGroupBox* logGroup =
        new QGroupBox("Activity log");

    QVBoxLayout* logLayout =
        new QVBoxLayout(logGroup);

    m_logEdit = new QPlainTextEdit();

    m_logEdit->setReadOnly(true);
    m_logEdit->setMaximumBlockCount(500);

    logLayout->addWidget(m_logEdit);

    mainLayout->addWidget(logGroup, 1);

    // Connections

    connect(
        m_browseButton,
        &QPushButton::clicked,
        this,
        &ClientWindow::browseOutput
    );
}

void ClientWindow::browseOutput()
{
    const QString selectedPath =
        QFileDialog::getSaveFileName(
            this,
            "Save downloaded file",
            m_outputEdit->text(),
            "Text files (*.txt);;All files (*)"
        );

    if (!selectedPath.isEmpty())
    {
        m_outputEdit->setText(selectedPath);

        appendLog(
            "Output file selected: " +
            selectedPath
        );
    }
}

void ClientWindow::appendLog(
    const QString& message
)
{
    const QString timestamp =
        QDateTime::currentDateTime()
            .toString("HH:mm:ss");

    m_logEdit->appendPlainText(
        "[" + timestamp + "] " + message
    );
}
void ClientWindow::setupConnections()
{
    connect(
        &m_downloadManager,
        &DownloadManager::segmentProgressChanged,
        this,
        &ClientWindow::onSegmentProgressChanged
    );

    connect(
        m_downloadButton,
        &QPushButton::clicked,
        this,
        &ClientWindow::startDownload
    );

    connect(
        m_cancelButton,
        &QPushButton::clicked,
        this,
        &ClientWindow::cancelDownload
    );

    connect(
        &m_downloadManager,
        &DownloadManager::metadataReceived,
        this,
        &ClientWindow::onMetadataReceived
    );

    connect(
        &m_downloadManager,
        &DownloadManager::downloadStarted,
        this,
        &ClientWindow::onDownloadStarted
    );

    connect(
        &m_downloadManager,
        &DownloadManager::progressChanged,
        this,
        &ClientWindow::onProgressChanged
    );

    connect(
        &m_downloadManager,
        &DownloadManager::segmentFinished,
        this,
        &ClientWindow::onSegmentFinished
    );

    connect(
        &m_downloadManager,
        &DownloadManager::downloadCompleted,
        this,
        &ClientWindow::onDownloadCompleted
    );

    connect(
        &m_downloadManager,
        &DownloadManager::downloadFailed,
        this,
        &ClientWindow::onDownloadFailed
    );
}
void ClientWindow::setBusy(bool busy)
{
    m_addressEdit->setEnabled(!busy);
    m_fileIdEdit->setEnabled(!busy);
    m_outputEdit->setEnabled(!busy);
    m_connectionsSpin->setEnabled(!busy);
    m_browseButton->setEnabled(!busy);

    m_downloadButton->setEnabled(!busy);
    m_cancelButton->setEnabled(busy);
}

void ClientWindow::resetProgress()
{
    m_receivedBytes = 0;
    m_totalBytes = 0;

    m_cancelRequested = false;

    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);

    m_downloadedLabel->setText("0 / 0 bytes");
    m_speedLabel->setText("0.00 KiB/s");
    m_elapsedLabel->setText("0.00 s");
    m_remainingLabel->setText("-");

    m_segmentTable->setRowCount(0);
}
void ClientWindow::startDownload()
{
    if (m_downloadManager.isBusy())
    {
        return;
    }

    QHostAddress address;

    if (!address.setAddress(
            m_addressEdit->text().trimmed()))
    {
        QMessageBox::warning(
            this,
            "Invalid address",
            "Enter a valid IP address."
        );

        return;
    }

    if (address.protocol() !=
        m_defaultAddress.protocol())
    {
        QMessageBox::warning(
            this,
            "Invalid protocol",
            "IP address does not match "
            "the client protocol."
        );

        return;
    }

    const QByteArray fileId =
        m_fileIdEdit->text().toUtf8();

    if (!Protocol::isValidFileId(fileId))
    {
        QMessageBox::warning(
            this,
            "Invalid File ID",
            "File ID must contain 1-64 "
            "English alphabet letters."
        );

        return;
    }

    const QString outputPath =
        m_outputEdit->text().trimmed();

    if (outputPath.isEmpty())
    {
        QMessageBox::warning(
            this,
            "Invalid output",
            "Select an output file."
        );

        return;
    }

    const QFileInfo outputInfo(outputPath);

    if (outputInfo.isDir() ||
        !outputInfo.absoluteDir().exists())
    {
        QMessageBox::warning(
            this,
            "Invalid output",
            "Select a valid output file "
            "in an existing directory."
        );

        return;
    }

    if (outputInfo.exists())
    {
        const auto answer =
            QMessageBox::question(
                this,
                "Overwrite file",
                "The output file already exists.\n"
                "Replace it after a successful download?",
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No
            );

        if (answer != QMessageBox::Yes)
        {
            return;
        }
    }

    resetProgress();

    setBusy(true);

    m_statusLabel->setText(
        "Requesting file metadata..."
    );

    appendLog(
        "Server: " + address.toString()
    );

    appendLog(
        "Requested file: " +
        QString::fromLatin1(fileId)
    );

    appendLog(
        "Requested connections: " +
        QString::number(
            m_connectionsSpin->value()
        )
    );

    m_elapsedTimer.start();

    m_statisticsTimer->start();

    const bool started =
        m_downloadManager.startDownload(
            address,
            fileId,
            m_connectionsSpin->value(),
            outputInfo.absoluteFilePath()
        );

    if (!started)
    {
        onDownloadFailed(
            "Unable to start download."
        );
    }
}
void ClientWindow::cancelDownload()
{
    if (!m_downloadManager.isBusy())
    {
        return;
    }

    m_cancelRequested = true;

    m_cancelButton->setEnabled(false);

    m_statusLabel->setText("Cancelling...");

    appendLog("Cancellation requested.");

    m_downloadManager.cancel();
}
void ClientWindow::onMetadataReceived(
    quint64 fileSize,
    const QByteArray& sha256
)
{
    m_totalBytes = fileSize;

    appendLog(
        "File size: " +
        QString::number(fileSize) +
        " bytes"
    );

    appendLog(
        "Expected SHA-256: " +
        QString::fromLatin1(sha256.toHex())
    );

    updateStatistics();
}
void ClientWindow::onDownloadStarted(
    quint64 fileSize,
    int connectionCount
)
{
    m_totalBytes = fileSize;

    m_statusLabel->setText("Downloading...");

    appendLog(
        "Active segment connections: " +
        QString::number(connectionCount)
    );

    QVector<FileSegment> segments;

    if (!SegmentPlanner::createPlan(
            fileSize,
            connectionCount,
            segments))
    {
        appendLog(
            "Unable to display segment plan."
        );

        return;
    }

    m_segmentTable->setRowCount(
        segments.size()
    );

    for (int i = 0; i < segments.size(); ++i)
    {
        const FileSegment& segment =
            segments.at(i);

        m_segmentTable->setItem(
            i, 0,
            new QTableWidgetItem(
                QString::number(i + 1)
            )
        );

        m_segmentTable->setItem(
            i, 1,
            new QTableWidgetItem(
                QString::number(segment.offset)
            )
        );

        m_segmentTable->setItem(
            i, 2,
            new QTableWidgetItem(
                QString::number(segment.length)
            )
        );

        m_segmentTable->setItem(
            i, 3,
            new QTableWidgetItem("0%")
        );

        m_segmentTable->setItem(
            i, 4,
            new QTableWidgetItem("Receiving")
        );
    }
}
void ClientWindow::onProgressChanged(
    quint64 receivedBytes,
    quint64 totalBytes
)
{
    m_receivedBytes = receivedBytes;
    m_totalBytes = totalBytes;

    int percentage = 0;

    if (totalBytes > 0)
    {
        percentage = static_cast<int>(
            100.0 *
            static_cast<double>(receivedBytes) /
            static_cast<double>(totalBytes)
        );
    }

    m_progressBar->setValue(
        qBound(0, percentage, 100)
    );

    if (totalBytes > 0 &&
        receivedBytes == totalBytes)
    {
        m_statusLabel->setText(
            "Assembling and verifying..."
        );
    }
}
void ClientWindow::onSegmentFinished(
    int segmentIndex,
    quint64 segmentLength
)
{
    if (segmentIndex >= 0 &&
        segmentIndex < m_segmentTable->rowCount())
    {
        m_segmentTable->item(
            segmentIndex, 3
        )->setText("100%");

        m_segmentTable->item(
            segmentIndex, 4
        )->setText("Completed");
    }

    appendLog(
        QString("Segment %1 completed: %2 bytes")
            .arg(segmentIndex + 1)
            .arg(segmentLength)
    );
}
void ClientWindow::onDownloadCompleted(
    const QString& outputPath,
    quint64 fileSize
)
{
    m_receivedBytes = fileSize;
    m_totalBytes = fileSize;

    m_statisticsTimer->stop();

    updateStatistics();

    m_progressBar->setValue(100);

    m_statusLabel->setText(
        "Completed - SHA-256 PASS"
    );

    m_remainingLabel->setText("0.00 s");

    appendLog("SHA-256 verification: PASS");

    appendLog(
        "Download completed successfully."
    );

    appendLog(
        "Saved file: " + outputPath
    );

    setBusy(false);
}
void ClientWindow::onDownloadFailed(
    const QString& reason
)
{
    m_statisticsTimer->stop();

    updateStatistics();

    if (m_cancelRequested)
    {
        m_statusLabel->setText("Cancelled");

        appendLog("Download cancelled.");
    }
    else
    {
        m_statusLabel->setText("Download failed");

        appendLog("ERROR: " + reason);
    }

    for (int i = 0;
         i < m_segmentTable->rowCount();
         ++i)
    {
        QTableWidgetItem* status =
            m_segmentTable->item(i, 4);

        if (status &&
            status->text() != "Completed")
        {
            status->setText(
                m_cancelRequested
                    ? "Cancelled"
                    : "Failed"
            );
        }
    }

    m_remainingLabel->setText("-");

    setBusy(false);
}
void ClientWindow::updateStatistics()
{
    if (!m_elapsedTimer.isValid())
    {
        return;
    }

    const double elapsedSeconds =
        m_elapsedTimer.elapsed() / 1000.0;

    double bytesPerSecond = 0.0;

    if (elapsedSeconds > 0.0)
    {
        bytesPerSecond =
            static_cast<double>(m_receivedBytes) /
            elapsedSeconds;
    }

    m_downloadedLabel->setText(
        QString("%1 / %2 bytes")
            .arg(m_receivedBytes)
            .arg(m_totalBytes)
    );

    m_speedLabel->setText(
        QString("%1 KiB/s")
            .arg(
                bytesPerSecond / 1024.0,
                0, 'f', 2
            )
    );

    m_elapsedLabel->setText(
        QString("%1 s")
            .arg(elapsedSeconds, 0, 'f', 2)
    );

    if (bytesPerSecond > 0.0 &&
        m_totalBytes >= m_receivedBytes)
    {
        const double remainingSeconds =
            static_cast<double>(
                m_totalBytes - m_receivedBytes
            ) / bytesPerSecond;

        m_remainingLabel->setText(
            QString("%1 s")
                .arg(
                    remainingSeconds,
                    0, 'f', 2
                )
        );
    }
    else
    {
        m_remainingLabel->setText("-");
    }
}
void ClientWindow::onSegmentProgressChanged(
    int segmentIndex,
    quint64 receivedBytes,
    quint64 totalBytes
)
{
    if (segmentIndex < 0 ||
        segmentIndex >= m_segmentTable->rowCount() ||
        totalBytes == 0)
    {
        return;
    }

    QTableWidgetItem* progressItem =
        m_segmentTable->item(segmentIndex, 3);

    if (!progressItem)
    {
        return;
    }

    const int percentage = qBound(
        0,
        static_cast<int>(
            100.0 *
            static_cast<double>(receivedBytes) /
            static_cast<double>(totalBytes)
        ),
        100
    );

    progressItem->setText(
        QString::number(percentage) + "%"
    );
}