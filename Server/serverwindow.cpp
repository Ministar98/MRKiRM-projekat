#include "serverwindow.h"
#include "constants.h"

#include <QCoreApplication>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QTableWidget>
#include <QHeaderView>
#include <QPlainTextEdit>
#include <QFileDialog>
#include <QDir>
#include <QTime>
#include <QMessageBox>
#include <QTableWidgetItem>
#include <algorithm>

ServerWindow::ServerWindow(QWidget* parent)
    : QWidget(parent)
{
    setupUi();

    connect(
        m_browseButton,
        &QPushButton::clicked,
        this,
        &ServerWindow::browseRootDirectory
    );

    connect(
        m_modeCombo,
        QOverload<int>::of(
            &QComboBox::currentIndexChanged
        ),
        this,
        &ServerWindow::onModeChanged
    );

    onModeChanged(m_modeCombo->currentIndex());

    connect(
    m_startButton,
    &QPushButton::clicked,
    this,
    &ServerWindow::startServer
);

connect(
    m_stopButton,
    &QPushButton::clicked,
    this,
    &ServerWindow::stopServer
);

setRunning(false);

    appendLog("Server interface initialized.");
}

void ServerWindow::setupUi()
{
    setWindowTitle(
        "FastDownloader - Dual-stack TCP Server"
    );

    resize(850, 720);
    setMinimumSize(650, 600);

    QVBoxLayout* mainLayout =
        new QVBoxLayout(this);

    // Title

    QLabel* titleLabel =
        new QLabel("FastDownloader Server");

    titleLabel->setStyleSheet(
        "font-size: 24px; font-weight: bold;"
    );

    mainLayout->addWidget(titleLabel);

    mainLayout->addWidget(
        new QLabel(
            "Dual-stack IPv4 / IPv6 TCP server"
        )
    );

    // Server configuration

    QGroupBox* configGroup =
        new QGroupBox("Server configuration");

    QFormLayout* configLayout =
        new QFormLayout(configGroup);

    const QString defaultRoot =
        QDir(
            QCoreApplication::applicationDirPath()
        ).absoluteFilePath("../../../TestFiles");

    m_rootEdit = new QLineEdit(
        QDir::toNativeSeparators(
            QDir::cleanPath(defaultRoot)
        )
    );

    m_browseButton = new QPushButton("Browse");

    QHBoxLayout* rootLayout = new QHBoxLayout;

    rootLayout->addWidget(m_rootEdit);
    rootLayout->addWidget(m_browseButton);

    configLayout->addRow(
        "Root directory:", rootLayout
    );

    configLayout->addRow(
        "TCP port:",
        new QLabel(
            QString::number(Constants::SERVER_PORT)
        )
    );

    m_modeCombo = new QComboBox;

    m_modeCombo->addItem("Unlimited");
    m_modeCombo->addItem("Per connection");
    m_modeCombo->addItem("Global");

    configLayout->addRow(
        "Rate limit mode:", m_modeCombo
    );

    m_rateSpin = new QSpinBox;

    m_rateSpin->setRange(4, 1024);

    m_rateSpin->setValue(
        Constants::DEFAULT_RATE_LIMIT / 1024
    );

    m_rateSpin->setSuffix(" KiB/s");

    configLayout->addRow(
        "Rate limit:", m_rateSpin
    );

    mainLayout->addWidget(configGroup);

    // Server controls

    QHBoxLayout* controlsLayout =
        new QHBoxLayout;

    m_startButton =
        new QPushButton("Start server");

    m_stopButton =
        new QPushButton("Stop server");

    // Enabled after ConnectionManager integration.

    m_startButton->setEnabled(false);
    m_stopButton->setEnabled(false);

    controlsLayout->addWidget(m_startButton);
    controlsLayout->addWidget(m_stopButton);

    mainLayout->addLayout(controlsLayout);

    // Server status

    QGroupBox* statusGroup =
        new QGroupBox("Server status");

    QFormLayout* statusLayout =
        new QFormLayout(statusGroup);

    m_statusLabel = new QLabel("Stopped");

    m_ipv4Label = new QLabel("0");
    m_ipv6Label = new QLabel("0");
    m_totalLabel = new QLabel("0");

    statusLayout->addRow(
        "Status:", m_statusLabel
    );

    statusLayout->addRow(
        "Active IPv4 connections:", m_ipv4Label
    );

    statusLayout->addRow(
        "Active IPv6 connections:", m_ipv6Label
    );

    statusLayout->addRow(
        "Total active connections:", m_totalLabel
    );

    mainLayout->addWidget(statusGroup);

    // Active connections

    QGroupBox* connectionsGroup =
        new QGroupBox("Active connections");

    QVBoxLayout* connectionsLayout =
        new QVBoxLayout(connectionsGroup);

    m_connectionTable = new QTableWidget;

    m_connectionTable->setColumnCount(5);

    m_connectionTable->setHorizontalHeaderLabels(
        QStringList()
            << "ID"
            << "Protocol"
            << "Address"
            << "Port"
            << "Status"
    );

    m_connectionTable->horizontalHeader()
        ->setSectionResizeMode(
            QHeaderView::Stretch
        );

    m_connectionTable->verticalHeader()->hide();

    m_connectionTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    m_connectionTable->setSelectionMode(
        QAbstractItemView::NoSelection
    );

    m_connectionTable->setAlternatingRowColors(
        true
    );

    connectionsLayout->addWidget(
        m_connectionTable
    );

    mainLayout->addWidget(connectionsGroup, 1);

    // Server log

    QGroupBox* logGroup =
        new QGroupBox("Server log");

    QVBoxLayout* logLayout =
        new QVBoxLayout(logGroup);

    m_logEdit = new QPlainTextEdit;

    m_logEdit->setReadOnly(true);
    m_logEdit->setMaximumBlockCount(500);

    logLayout->addWidget(m_logEdit);

    mainLayout->addWidget(logGroup, 1);
}

void ServerWindow::browseRootDirectory()
{
    const QString directory =
        QFileDialog::getExistingDirectory(
            this,
            "Select server root directory",
            m_rootEdit->text()
        );

    if (!directory.isEmpty())
    {
        m_rootEdit->setText(
            QDir::toNativeSeparators(directory)
        );

        appendLog(
            "Root directory: " + directory
        );
    }
}

void ServerWindow::onModeChanged(int index)
{
    m_rateSpin->setEnabled(index != 0);
}

void ServerWindow::appendLog(
    const QString& message
)
{
    const QString timestamp =
        QTime::currentTime().toString("HH:mm:ss");

    m_logEdit->appendPlainText(
        QString("[%1] %2")
            .arg(timestamp)
            .arg(message)
    );
}
ServerWindow::~ServerWindow()
{
    m_manager.reset();
}

void ServerWindow::setRunning(bool running)
{
    m_rootEdit->setEnabled(!running);
    m_browseButton->setEnabled(!running);
    m_modeCombo->setEnabled(!running);

    m_rateSpin->setEnabled(
        !running &&
        m_modeCombo->currentIndex() != 0
    );

    m_startButton->setEnabled(!running);
    m_stopButton->setEnabled(running);

    m_statusLabel->setText(
        running ? "Running" : "Stopped"
    );

    m_statusLabel->setStyleSheet(
        running
            ? "color: green; font-weight: bold;"
            : "color: red; font-weight: bold;"
    );
}

void ServerWindow::startServer()
{
    if (m_manager)
    {
        return;
    }

    const QString root =
        m_rootEdit->text().trimmed();

    if (root.isEmpty() || !QDir(root).exists())
    {
        QMessageBox::warning(
            this,
            "Invalid directory",
            "Server root directory does not exist."
        );

        return;
    }

    RateLimitConfig config;

    switch (m_modeCombo->currentIndex())
    {
    case 0:
        config.mode = RateLimitMode::Unlimited;
        break;

    case 1:
        config.mode = RateLimitMode::PerConnection;
        break;

    case 2:
        config.mode = RateLimitMode::Global;
        break;

    default:
        return;
    }

    config.bytesPerSecond =
        static_cast<quint64>(
            m_rateSpin->value()
        ) * 1024ULL;

    m_manager.reset(
        new ConnectionManager(
            QDir(root).absolutePath(),
            config
        )
    );

connect(
    m_manager.get(),
    &ConnectionManager::connectionsChanged,
    this,
    &ServerWindow::updateConnections
);

connect(
    m_manager.get(),
    &ConnectionManager::logMessage,
    this,
    &ServerWindow::appendLog
);

    if (!m_manager->start())
    {
        m_manager.reset();

        appendLog("Server startup failed.");

        QMessageBox::critical(
            this,
            "Server error",
            "Unable to start server. "
            "Check whether port 27015 is available."
        );

        return;
    }

    setRunning(true);

    appendLog(
        QString("Server started on port %1")
            .arg(Constants::SERVER_PORT)
    );

    appendLog("Dual-stack IPv4 / IPv6 enabled.");

    appendLog(
        "Root directory: " +
        QDir(root).absolutePath()
    );

    appendLog(
        "Rate limit mode: " +
        m_modeCombo->currentText()
    );

    if (config.mode != RateLimitMode::Unlimited)
    {
        appendLog(
            QString("Rate limit: %1 KiB/s")
                .arg(m_rateSpin->value())
        );
    }
}

void ServerWindow::stopServer()
{
    if (!m_manager)
    {
        return;
    }

    m_manager.reset();

    m_connectionTable->setRowCount(0);

    m_ipv4Label->setText("0");
    m_ipv6Label->setText("0");
    m_totalLabel->setText("0");

    setRunning(false);

    appendLog("Server stopped.");
}
void ServerWindow::updateConnections()
{
    if (!m_manager)
    {
        return;
    }

    QList<ConnectionInfo> connections =
        m_manager->activeConnections();

    std::sort(
        connections.begin(),
        connections.end(),
        [](const ConnectionInfo& a,
           const ConnectionInfo& b)
        {
            return a.id < b.id;
        }
    );

    int ipv4Count = 0;
    int ipv6Count = 0;

    m_connectionTable->setRowCount(
        connections.size()
    );

    for (int row = 0;
         row < connections.size();
         ++row)
    {
        const ConnectionInfo& info =
            connections.at(row);

        if (info.protocol == "IPv4")
        {
            ++ipv4Count;
        }
        else
        {
            ++ipv6Count;
        }

        m_connectionTable->setItem(
            row, 0,
            new QTableWidgetItem(
                QString::number(info.id)
            )
        );

        m_connectionTable->setItem(
            row, 1,
            new QTableWidgetItem(info.protocol)
        );

        m_connectionTable->setItem(
            row, 2,
            new QTableWidgetItem(info.address)
        );

        m_connectionTable->setItem(
            row, 3,
            new QTableWidgetItem(
                QString::number(info.port)
            )
        );

        m_connectionTable->setItem(
            row, 4,
            new QTableWidgetItem("Connected")
        );
    }

    m_ipv4Label->setText(
        QString::number(ipv4Count)
    );

    m_ipv6Label->setText(
        QString::number(ipv6Count)
    );

    m_totalLabel->setText(
        QString::number(connections.size())
    );
}