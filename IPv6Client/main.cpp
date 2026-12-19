#include <QApplication>
#include <QCoreApplication>
#include <QHostAddress>

#include <cstring>

#include "clientapplication.h"
#include "clientwindow.h"

int main(int argc, char* argv[])
{
    if (argc == 2 &&
        std::strcmp(argv[1], "--gui") == 0)
    {
        QApplication app(argc, argv);

        ClientWindow window(
            "IPv6Client",
            QHostAddress(QHostAddress::LocalHostIPv6)
        );

        window.show();

        return app.exec();
    }

    QCoreApplication app(argc, argv);

    return ClientApplication::run(
        app,
        "IPv6Client",
        QHostAddress(QHostAddress::LocalHostIPv6)
    );
}