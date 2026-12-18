#ifndef COMMON_H
#define COMMON_H

#include <QString>

namespace Common
{
    QString projectVersion();
    void printStartupInfo(const QString& applicationName);
}

#endif // COMMON_H