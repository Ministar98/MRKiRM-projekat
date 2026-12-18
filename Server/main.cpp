#include <QCoreApplication>
#include <QDir>
#include <QDebug>
#include <QStringList>

#include "common.h"
#include "connectionmanager.h"

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    Common::printStartupInfo("Server");

    const QStringList arguments = app.arguments();

    if (arguments.size() > 2)
    {
        qCritical()
            << "Usage: Server.exe [FileDirectory]";

        return 1;
    }

    QString rootDirectory;

    if (arguments.size() == 2)
    {
        rootDirectory = arguments.at(1);
    }
    else
    {
        const QDir executableDirectory(
            QCoreApplication::applicationDirPath()
        );

        rootDirectory =
            executableDirectory.absoluteFilePath(
                "../../../TestFiles"
            );
    }

    rootDirectory =
        QDir(rootDirectory).absolutePath();

    ConnectionManager manager(rootDirectory);

    if (!manager.start())
    {
        return 1;
    }

    return app.exec();
}