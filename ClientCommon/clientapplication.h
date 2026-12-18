#ifndef CLIENTAPPLICATION_H
#define CLIENTAPPLICATION_H

#include <QCoreApplication>
#include <QHostAddress>
#include <QString>

namespace ClientApplication
{
    int run(
        QCoreApplication& app,
        const QString& applicationName,
        const QHostAddress& serverAddress);
}

#endif // CLIENTAPPLICATION_H