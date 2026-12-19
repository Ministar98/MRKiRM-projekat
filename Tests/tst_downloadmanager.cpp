#include <QtTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QHostAddress>
#include <QCryptographicHash>

#include "downloadmanager.h"

class DownloadManagerTests : public QObject
{
    Q_OBJECT

private:

    enum class CancelPoint
    {
        Metadata,
        DownloadStarted,
        SegmentProgress,
        SegmentFinished
    };

    void verifyCancellationAndRetry(
        CancelPoint point,
        const QHostAddress& address
    );

private slots:

    void cancelDuringMetadataIPv4();
    void cancelDuringStartIPv4();
    void cancelDuringProgressIPv4();
    void cancelDuringCompletionIPv4();

    void cancelDuringMetadataIPv6();
    void cancelDuringStartIPv6();
    void cancelDuringProgressIPv6();
    void cancelDuringCompletionIPv6();

    void missingFileAndRetry();
    void invalidOutputPath();
    void assemblyFailureAndRetry();
};

void DownloadManagerTests::verifyCancellationAndRetry(
    CancelPoint point,
    const QHostAddress& address
)
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString cancelledPath =
        directory.filePath("cancelled.txt");

    const QString retryPath =
        directory.filePath("retry.txt");

    const QByteArray original("OriginalData");

    {
        QFile file(cancelledPath);

        QVERIFY(file.open(QIODevice::WriteOnly));

        QCOMPARE(
            file.write(original),
            qint64(original.size())
        );
    }

    DownloadManager manager;

    QSignalSpy failedSpy(
        &manager,
        &DownloadManager::downloadFailed
    );

    QSignalSpy completedSpy(
        &manager,
        &DownloadManager::downloadCompleted
    );

    bool cancellationTriggered = false;
    bool retryStarted = false;

    const auto cancelAndRetry = [&]()
    {
        if (cancellationTriggered)
        {
            return;
        }

        cancellationTriggered = true;

        manager.cancel();

        retryStarted = manager.startDownload(
            address,
            QByteArray("OneMiB"),
            4,
            retryPath
        );
    };

    switch (point)
    {
    case CancelPoint::Metadata:

        connect(
            &manager,
            &DownloadManager::metadataReceived,
            &manager,
            [&](quint64, const QByteArray&)
            {
                cancelAndRetry();
            }
        );

        break;

    case CancelPoint::DownloadStarted:

        connect(
            &manager,
            &DownloadManager::downloadStarted,
            &manager,
            [&](quint64, int)
            {
                cancelAndRetry();
            }
        );

        break;

    case CancelPoint::SegmentProgress:

        connect(
            &manager,
            &DownloadManager::segmentProgressChanged,
            &manager,
            [&](int, quint64, quint64)
            {
                cancelAndRetry();
            }
        );

        break;

    case CancelPoint::SegmentFinished:

        connect(
            &manager,
            &DownloadManager::segmentFinished,
            &manager,
            [&](int, quint64)
            {
                cancelAndRetry();
            }
        );

        break;
    }

    QVERIFY(
        manager.startDownload(
            address,
            QByteArray("OneMiB"),
            4,
            cancelledPath
        )
    );

    QTRY_VERIFY_WITH_TIMEOUT(
        cancellationTriggered,
        15000
    );

    QVERIFY(retryStarted);

    QTRY_VERIFY_WITH_TIMEOUT(
        completedSpy.count() > 0 ||
        failedSpy.count() > 1,
        30000
    );

    QCOMPARE(failedSpy.count(), 1);

    QCOMPARE(
        failedSpy.at(0).at(0).toString(),
        QString("Download cancelled")
    );

    QCOMPARE(completedSpy.count(), 1);

    QVERIFY(!manager.isBusy());

    QCOMPARE(
        completedSpy.at(0).at(0).toString(),
        QFileInfo(retryPath).absoluteFilePath()
    );

    QCOMPARE(
        completedSpy.at(0).at(1).toULongLong(),
        quint64(1048576)
    );

    // Original output must remain unchanged.
    {
        QFile file(cancelledPath);

        QVERIFY(file.open(QIODevice::ReadOnly));

        QCOMPARE(file.readAll(), original);
    }

    // Retried download must be complete and correct.
    {
        QFile file(retryPath);

        QVERIFY(file.open(QIODevice::ReadOnly));

        const QByteArray data = file.readAll();

        QCOMPARE(
            data.size(),
            1048576
        );

        const QByteArray actualHash =
            QCryptographicHash::hash(
                data,
                QCryptographicHash::Sha256
            ).toHex();

        const QByteArray expectedHash(
            "ae4e451946bbc03dedd8b3d324e28b6c7"
            "1971258f06db1b608a0f151cdd6d825"
        );

        QCOMPARE(actualHash, expectedHash);
    }

    // No temporary segment directories may remain.
    const QStringList temporaryDirectories =
        QDir(directory.path()).entryList(
            QStringList() << "fastdownloader-*",
            QDir::Dirs |
            QDir::Hidden |
            QDir::NoDotAndDotDot
        );

    QVERIFY(temporaryDirectories.isEmpty());

    // Allow pending events from old requests to run.
    QTest::qWait(250);

    QCOMPARE(failedSpy.count(), 1);
    QCOMPARE(completedSpy.count(), 1);

    QVERIFY(!manager.isBusy());
}

void DownloadManagerTests::cancelDuringMetadataIPv4()
{
    verifyCancellationAndRetry(
        CancelPoint::Metadata,
        QHostAddress(QHostAddress::LocalHost)
    );
}

void DownloadManagerTests::cancelDuringStartIPv4()
{
    verifyCancellationAndRetry(
        CancelPoint::DownloadStarted,
        QHostAddress(QHostAddress::LocalHost)
    );
}

void DownloadManagerTests::cancelDuringProgressIPv4()
{
    verifyCancellationAndRetry(
        CancelPoint::SegmentProgress,
        QHostAddress(QHostAddress::LocalHost)
    );
}

void DownloadManagerTests::cancelDuringCompletionIPv4()
{
    verifyCancellationAndRetry(
        CancelPoint::SegmentFinished,
        QHostAddress(QHostAddress::LocalHost)
    );
}

void DownloadManagerTests::cancelDuringMetadataIPv6()
{
    verifyCancellationAndRetry(
        CancelPoint::Metadata,
        QHostAddress(QHostAddress::LocalHostIPv6)
    );
}

void DownloadManagerTests::cancelDuringStartIPv6()
{
    verifyCancellationAndRetry(
        CancelPoint::DownloadStarted,
        QHostAddress(QHostAddress::LocalHostIPv6)
    );
}

void DownloadManagerTests::cancelDuringProgressIPv6()
{
    verifyCancellationAndRetry(
        CancelPoint::SegmentProgress,
        QHostAddress(QHostAddress::LocalHostIPv6)
    );
}

void DownloadManagerTests::cancelDuringCompletionIPv6()
{
    verifyCancellationAndRetry(
        CancelPoint::SegmentFinished,
        QHostAddress(QHostAddress::LocalHostIPv6)
    );
}

void DownloadManagerTests::missingFileAndRetry()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    DownloadManager manager;

    QSignalSpy failedSpy(
        &manager,
        &DownloadManager::downloadFailed
    );

    QSignalSpy completedSpy(
        &manager,
        &DownloadManager::downloadCompleted
    );

    const QString missingPath =
        directory.filePath("missing.txt");

    const QString retryPath =
        directory.filePath("retry.txt");

    QVERIFY(
        manager.startDownload(
            QHostAddress(QHostAddress::LocalHost),
            QByteArray("NonexistentTestFile"),
            4,
            missingPath
        )
    );

    QTRY_COMPARE_WITH_TIMEOUT(
        failedSpy.count(),
        1,
        10000
    );

    QVERIFY(!manager.isBusy());

    QVERIFY(!QFileInfo::exists(missingPath));

    QCOMPARE(completedSpy.count(), 0);

    QVERIFY(
        manager.startDownload(
            QHostAddress(QHostAddress::LocalHost),
            QByteArray("OneMiB"),
            4,
            retryPath
        )
    );

    QTRY_VERIFY_WITH_TIMEOUT(
        completedSpy.count() > 0 ||
        failedSpy.count() > 1,
        30000
    );

    QCOMPARE(completedSpy.count(), 1);
    QCOMPARE(failedSpy.count(), 1);

    QVERIFY(!manager.isBusy());

    QFile file(retryPath);

    QVERIFY(file.open(QIODevice::ReadOnly));

    const QByteArray data = file.readAll();

    QCOMPARE(data.size(), 1048576);

    QCOMPARE(
        QCryptographicHash::hash(
            data,
            QCryptographicHash::Sha256
        ).toHex(),
        QByteArray(
            "ae4e451946bbc03dedd8b3d324e28b6c7"
            "1971258f06db1b608a0f151cdd6d825"
        )
    );
}

void DownloadManagerTests::invalidOutputPath()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    DownloadManager manager;

    const QHostAddress address(
        QHostAddress::LocalHost
    );

    QVERIFY(
        !manager.startDownload(
            address,
            QByteArray("OneMiB"),
            4,
            QString()
        )
    );

    QVERIFY(
        !manager.startDownload(
            address,
            QByteArray("OneMiB"),
            4,
            directory.path()
        )
    );

    QVERIFY(
        !manager.startDownload(
            address,
            QByteArray("OneMiB"),
            4,
            directory.filePath(
                "missing/output.txt"
            )
        )
    );

    QVERIFY(!manager.isBusy());
}

void DownloadManagerTests::assemblyFailureAndRetry()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    DownloadManager manager;

    QSignalSpy failedSpy(
        &manager,
        &DownloadManager::downloadFailed
    );

    QSignalSpy completedSpy(
        &manager,
        &DownloadManager::downloadCompleted
    );

    const QHostAddress address(
        QHostAddress::LocalHost
    );

    const QString outputPath =
        directory.filePath("output.txt");

    const QString retryPath =
        directory.filePath("retry.txt");

    const QByteArray original("OriginalData");

    {
        QFile file(outputPath);

        QVERIFY(file.open(QIODevice::WriteOnly));

        QCOMPARE(
            file.write(original),
            qint64(original.size())
        );
    }

    bool segmentRemoved = false;

    connect(
        &manager,
        &DownloadManager::segmentFinished,
        &manager,
        [&](int index, quint64)
        {
            if (segmentRemoved)
            {
                return;
            }

            QDir root(directory.path());

            const QStringList temporaryDirectories =
                root.entryList(
                    QStringList() << "fastdownloader-*",
                    QDir::Dirs |
                    QDir::Hidden |
                    QDir::NoDotAndDotDot
                );

            if (temporaryDirectories.size() != 1)
            {
                return;
            }

            const QDir segmentDirectory(
                root.filePath(
                    temporaryDirectories.first()
                )
            );

            const QString segmentPath =
                segmentDirectory.filePath(
                    QString("segment_%1.part")
                        .arg(index)
                );

            segmentRemoved =
                QFile::remove(segmentPath);
        }
    );

    QVERIFY(
        manager.startDownload(
            address,
            QByteArray("OneMiB"),
            4,
            outputPath
        )
    );

    QTRY_VERIFY_WITH_TIMEOUT(
        failedSpy.count() > 0 ||
        completedSpy.count() > 0,
        30000
    );

    QVERIFY(segmentRemoved);

    QCOMPARE(failedSpy.count(), 1);
    QCOMPARE(completedSpy.count(), 0);

    QVERIFY(
        failedSpy.at(0).at(0).toString()
            .contains("Cannot open segment")
    );

    QVERIFY(!manager.isBusy());

    {
        QFile file(outputPath);

        QVERIFY(file.open(QIODevice::ReadOnly));

        QCOMPARE(file.readAll(), original);
    }

    QVERIFY(
        QDir(directory.path()).entryList(
            QStringList() << "fastdownloader-*",
            QDir::Dirs |
            QDir::Hidden |
            QDir::NoDotAndDotDot
        ).isEmpty()
    );

    QVERIFY(
        manager.startDownload(
            address,
            QByteArray("OneMiB"),
            4,
            retryPath
        )
    );

    QTRY_VERIFY_WITH_TIMEOUT(
        completedSpy.count() > 0 ||
        failedSpy.count() > 1,
        30000
    );

    QCOMPARE(failedSpy.count(), 1);
    QCOMPARE(completedSpy.count(), 1);

    QVERIFY(!manager.isBusy());

    QFile file(retryPath);

    QVERIFY(file.open(QIODevice::ReadOnly));

    const QByteArray data = file.readAll();

    QCOMPARE(data.size(), 1048576);

    QCOMPARE(
        QCryptographicHash::hash(
            data,
            QCryptographicHash::Sha256
        ).toHex(),
        QByteArray(
            "ae4e451946bbc03dedd8b3d324e28b6c7"
            "1971258f06db1b608a0f151cdd6d825"
        )
    );
}

QTEST_GUILESS_MAIN(DownloadManagerTests)

#include "tst_downloadmanager.moc"