#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>

#include "segmentwriter.h"

class SegmentWriterTests : public QObject
{
    Q_OBJECT

private slots:

    void successfulWrite();
    void invalidOutputPath();
    void writeWithoutOpen();
    void emptyBlock();
    void oversizedBlock();
    void incompleteCommit();
    void cancelledWrite();
    void preserveExistingFile();
    void reuseWriter();
    void emptyFile();
};

void SegmentWriterTests::successfulWrite()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString path =
        directory.filePath("segment.part");

    SegmentWriter writer;

    QVERIFY(writer.open(path, 8));

    QVERIFY(writer.isOpen());

    QVERIFY(writer.writeBlock("ABCD"));
    QVERIFY(writer.writeBlock("EFGH"));

    QCOMPARE(
        writer.writtenBytes(),
        quint64(8)
    );

    QVERIFY(writer.commit());

    QVERIFY(!writer.isOpen());

    QFile file(path);

    QVERIFY(file.open(QIODevice::ReadOnly));

    QCOMPARE(
        file.readAll(),
        QByteArray("ABCDEFGH")
    );
}

void SegmentWriterTests::invalidOutputPath()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    SegmentWriter writer;

    QVERIFY(!writer.open(QString(), 4));

    const QString path =
        directory.filePath(
            "missing/segment.part"
        );

    QVERIFY(!writer.open(path, 4));

    QVERIFY(!writer.isOpen());

    QVERIFY(!writer.errorString().isEmpty());
}

void SegmentWriterTests::writeWithoutOpen()
{
    SegmentWriter writer;

    QVERIFY(!writer.writeBlock("ABCD"));

    QVERIFY(!writer.commit());

    QVERIFY(!writer.errorString().isEmpty());
}

void SegmentWriterTests::emptyBlock()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString path =
        directory.filePath("segment.part");

    SegmentWriter writer;

    QVERIFY(writer.open(path, 4));

    QVERIFY(!writer.writeBlock(QByteArray()));

    QVERIFY(!writer.isOpen());

    QVERIFY(!QFileInfo::exists(path));
}

void SegmentWriterTests::oversizedBlock()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString path =
        directory.filePath("segment.part");

    SegmentWriter writer;

    QVERIFY(writer.open(path, 4));

    QVERIFY(writer.writeBlock("AB"));

    QVERIFY(!writer.writeBlock("CDE"));

    QVERIFY(!writer.isOpen());

    QVERIFY(!QFileInfo::exists(path));
}

void SegmentWriterTests::incompleteCommit()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString path =
        directory.filePath("segment.part");

    SegmentWriter writer;

    QVERIFY(writer.open(path, 8));

    QVERIFY(writer.writeBlock("ABCD"));

    QVERIFY(!writer.commit());

    QVERIFY(!writer.isOpen());

    QVERIFY(!QFileInfo::exists(path));
}

void SegmentWriterTests::cancelledWrite()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString path =
        directory.filePath("segment.part");

    SegmentWriter writer;

    QVERIFY(writer.open(path, 8));

    QVERIFY(writer.writeBlock("ABCD"));

    writer.cancel();

    QVERIFY(!writer.isOpen());

    QVERIFY(!QFileInfo::exists(path));

    // Repeated cancellation must be safe.
    writer.cancel();

    QVERIFY(!writer.isOpen());
}

void SegmentWriterTests::preserveExistingFile()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString path =
        directory.filePath("existing.txt");

    const QByteArray original("OriginalData");

    {
        QFile file(path);

        QVERIFY(file.open(QIODevice::WriteOnly));

        QCOMPARE(
            file.write(original),
            qint64(original.size())
        );
    }

    SegmentWriter writer;

    QVERIFY(writer.open(path, 8));

    QVERIFY(writer.writeBlock("ABCD"));

    QVERIFY(!writer.commit());

    QFile file(path);

    QVERIFY(file.open(QIODevice::ReadOnly));

    QCOMPARE(file.readAll(), original);
}

void SegmentWriterTests::reuseWriter()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString firstPath =
        directory.filePath("first.part");

    const QString secondPath =
        directory.filePath("second.part");

    const QString thirdPath =
        directory.filePath("third.part");

    SegmentWriter writer;

    QVERIFY(writer.open(firstPath, 8));

    QVERIFY(writer.writeBlock("ABCD"));

    writer.cancel();

    QVERIFY(!QFileInfo::exists(firstPath));

    QVERIFY(writer.open(secondPath, 4));

    QCOMPARE(
        writer.writtenBytes(),
        quint64(0)
    );

    QVERIFY(writer.writeBlock("EFGH"));

    QVERIFY(writer.commit());

    {
        QFile file(secondPath);

        QVERIFY(file.open(QIODevice::ReadOnly));

        QCOMPARE(
            file.readAll(),
            QByteArray("EFGH")
        );
    }

    QVERIFY(writer.open(thirdPath, 4));

    QVERIFY(writer.writeBlock("IJKL"));

    QVERIFY(writer.commit());

    QFile file(thirdPath);

    QVERIFY(file.open(QIODevice::ReadOnly));

    QCOMPARE(
        file.readAll(),
        QByteArray("IJKL")
    );
}

void SegmentWriterTests::emptyFile()
{
    QTemporaryDir directory;

    QVERIFY(directory.isValid());

    const QString path =
        directory.filePath("empty.part");

    SegmentWriter writer;

    QVERIFY(writer.open(path, 0));

    QVERIFY(writer.commit());

    QVERIFY(QFileInfo::exists(path));

    QCOMPARE(
        QFileInfo(path).size(),
        qint64(0)
    );
}

QTEST_GUILESS_MAIN(SegmentWriterTests)

#include "tst_segmentwriter.moc"