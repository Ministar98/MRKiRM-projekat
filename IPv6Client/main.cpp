#include <QCoreApplication>
#include <QHostAddress>
#include <QDebug>

#include "common.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    Common::printStartupInfo(QStringLiteral("IPv6 Client"));

    const QHostAddress address(QHostAddress::LocalHostIPv6);

    qInfo().noquote() << "Protocol: IPv6";
    qInfo().noquote() << "Server address:" << address.toString();
    qInfo().noquote() << "Initialization successful.";

    return 0;
}