#include <QCoreApplication>
#include <QTcpServer>
#include <QDebug>

#include "common.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    Common::printStartupInfo(QStringLiteral("Dual-Stack TCP Server"));

    QTcpServer server;

    qInfo().noquote() << "Target protocol: IPv4 / IPv6";
    qInfo().noquote() << "TCP server object created.";
    qInfo().noquote() << "Initialization successful.";

    return 0;
}