#include "common.h"
#include "constants.h"

#include <QDebug>
#include <QtGlobal>

namespace Common
{
    QString projectVersion()
    {
        return QStringLiteral("0.1.0");
    }

    void printStartupInfo(const QString& applicationName)
    {
        qInfo().noquote() << "================================";
        qInfo().noquote() << "Fast Downloader";
        qInfo().noquote() << "Application:" << applicationName;
        qInfo().noquote() << "Version:" << projectVersion();
        qInfo().noquote() << "Qt version:" << qVersion();
        qInfo().noquote() << "Server port:" << Constants::SERVER_PORT;
        qInfo().noquote() << "================================";
    }
}