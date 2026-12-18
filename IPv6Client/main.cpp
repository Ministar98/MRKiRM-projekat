#include <QCoreApplication>
#include <QHostAddress>

#include "clientapplication.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    return ClientApplication::run(
        app,
        "IPv6Client",
        QHostAddress(QHostAddress::LocalHostIPv6));
}