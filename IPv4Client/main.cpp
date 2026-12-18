#include <QCoreApplication>
#include <QHostAddress>
#include <QDebug>

#include "common.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    Common::printStartupInfo(QStringLiteral("IPv4 Client"));

    const QHostAddress address(QHostAddress::LocalHost);

    qInfo().noquote() << "Protocol: IPv4";
    qInfo().noquote() << "Server address:" << address.toString();
    qInfo().noquote() << "Initialization successful.";

    return 0;
}