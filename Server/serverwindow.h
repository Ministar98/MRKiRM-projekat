#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QWidget>
#include <memory>
#include "connectionmanager.h"

class QLineEdit;
class QComboBox;
class QSpinBox;
class QPushButton;
class QLabel;
class QTableWidget;
class QPlainTextEdit;

class ServerWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ServerWindow(
        QWidget* parent = nullptr
    );

    ~ServerWindow() override;

private slots:
    void updateConnections();
    void browseRootDirectory();
    void onModeChanged(int index);
    void startServer();
    void stopServer();

private:
    void setupUi();
    void appendLog(const QString& message);
    void setRunning(bool running);

    std::unique_ptr<ConnectionManager> m_manager;

    QLineEdit* m_rootEdit = nullptr;
    QComboBox* m_modeCombo = nullptr;
    QSpinBox* m_rateSpin = nullptr;

    QPushButton* m_browseButton = nullptr;
    QPushButton* m_startButton = nullptr;
    QPushButton* m_stopButton = nullptr;

    QLabel* m_statusLabel = nullptr;
    QLabel* m_ipv4Label = nullptr;
    QLabel* m_ipv6Label = nullptr;
    QLabel* m_totalLabel = nullptr;

    QTableWidget* m_connectionTable = nullptr;
    QPlainTextEdit* m_logEdit = nullptr;
};

#endif // SERVERWINDOW_H