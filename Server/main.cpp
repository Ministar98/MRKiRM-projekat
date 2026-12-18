#include <QCoreApplication>

#include "common.h"
#include "connectionmanager.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    Common::printStartupInfo("Server");

    ConnectionManager manager;

    if (!manager.start())
    {
        return 1;
    }

    return app.exec();
}