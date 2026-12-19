#include <QCoreApplication>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QDir>
#include <QDebug>
#include <QApplication>
#include <cstring>

#include "serverwindow.h"
#include "common.h"
#include "constants.h"
#include "connectionmanager.h"
#include "ratelimiter.h"

int main(int argc, char* argv[])
{
    if (argc == 2 &&
        std::strcmp(argv[1], "--gui") == 0)
    {
        QApplication app(argc, argv);

        ServerWindow window;

        window.show();

        return app.exec();
    }

    QCoreApplication app(argc, argv);

    QCoreApplication::setApplicationName(
        "FastDownloader Server"
    );

    QCoreApplication::setApplicationVersion(
        Common::projectVersion()
    );

    QCommandLineParser parser;

    parser.setApplicationDescription(
        "FastDownloader dual-stack TCP server"
    );

    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption modeOption(
        QStringList() << "m" << "mode",
        "Rate limit mode: unlimited, "
        "per-connection or global.",
        "mode",
        "unlimited"
    );

    QCommandLineOption rateOption(
        QStringList() << "r" << "rate",
        "Rate limit in KiB/s (4-1024).",
        "rate",
        QString::number(
            Constants::DEFAULT_RATE_LIMIT / 1024
        )
    );

    QCommandLineOption rootOption(
        QStringList() << "root",
        "Directory containing downloadable files.",
        "path"
    );

    parser.addOption(modeOption);
    parser.addOption(rateOption);
    parser.addOption(rootOption);

    parser.addPositionalArgument(
        "rootDirectory",
        "Optional file directory.",
        "[rootDirectory]"
    );

    parser.process(app);

    const QStringList positional =
        parser.positionalArguments();

    if (positional.size() > 1 ||
        (parser.isSet(rootOption) &&
         !positional.isEmpty()))
    {
        qCritical()
            << "Invalid root directory arguments.";

        return 1;
    }

    RateLimitConfig rateConfig;

    const QString mode =
        parser.value(modeOption).toLower();

    QString modeName;

    if (mode == "unlimited")
    {
        rateConfig.mode =
            RateLimitMode::Unlimited;

        modeName = "Unlimited";
    }
    else if (mode == "per-connection")
    {
        rateConfig.mode =
            RateLimitMode::PerConnection;

        modeName = "Per Connection";
    }
    else if (mode == "global")
    {
        rateConfig.mode =
            RateLimitMode::Global;

        modeName = "Global";
    }
    else
    {
        qCritical()
            << "Invalid rate limit mode:"
            << mode;

        return 1;
    }

    const QString rateText =
        parser.value(rateOption);

    bool validRate = !rateText.isEmpty();

    for (const QChar character : rateText)
    {
        if (character < QLatin1Char('0') ||
            character > QLatin1Char('9'))
        {
            validRate = false;
            break;
        }
    }

    bool conversionOk = false;

    const quint64 rateKiB =
        rateText.toULongLong(&conversionOk);

    if (!validRate ||
        !conversionOk ||
        rateKiB < 4 ||
        rateKiB > 1024)
    {
        qCritical()
            << "Invalid rate. Expected 4-1024 KiB/s.";

        return 1;
    }

    rateConfig.bytesPerSecond =
        rateKiB * 1024ULL;

    QString rootDirectory;

    if (parser.isSet(rootOption))
    {
        rootDirectory = parser.value(rootOption);
    }
    else if (!positional.isEmpty())
    {
        rootDirectory = positional.first();
    }
    else
    {
        rootDirectory =
            QDir(
                QCoreApplication::applicationDirPath()
            ).absoluteFilePath(
                "../../../TestFiles"
            );
    }

    if (rootDirectory.isEmpty())
    {
        qCritical()
            << "Root directory cannot be empty.";

        return 1;
    }

    rootDirectory =
        QDir(rootDirectory).absolutePath();

    Common::printStartupInfo("Server");

    qInfo().noquote()
        << "Rate limit mode:"
        << modeName;

    if (rateConfig.mode != RateLimitMode::Unlimited)
    {
        qInfo()
            << "Rate limit (KiB/s):"
            << rateKiB;

        qInfo()
            << "Rate limit (B/s):"
            << rateConfig.bytesPerSecond;
    }
    else
    {
        qInfo()
            << "Rate limit: disabled";
    }

    ConnectionManager manager(
        rootDirectory,
        rateConfig
    );

    if (!manager.start())
    {
        return 1;
    }

    return app.exec();
}