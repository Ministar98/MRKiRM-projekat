#include <QtTest>
#include <QTemporaryDir>
#include <QCryptographicHash>
#include <QFile>
#include <QDir>

#include "filemanager.h"
#include "constants.h"

class FileManagerTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void testFileInfo();
    void testEmptyFile();
    void testMissingFile();
    void testInvalidFileId();
    void testInvalidFileContent();

    void testOpenSegment();
    void testZeroLength();
    void testOffsetOutsideFile();
    void testSegmentOutsideFile();
    void testEmptyFileSegment();

    void testReadBlock();
    void testMultipleBlocks();
    void testInvalidBlock();
    void testReadClosedFile();
    void testReadBeyondEnd();
    void testIndependentFilePositions();

private:
    QTemporaryDir m_directory;
    QByteArray m_content;

    bool createFile(
        const QString& name,
        const QByteArray& content
    );
};

bool FileManagerTests::createFile(
    const QString& name,
    const QByteArray& content
)
{
    QFile file(
        QDir(m_directory.path()).filePath(name)
    );

    if (!file.open(QIODevice::WriteOnly))
    {
        return false;
    }

    return file.write(content) == content.size();
}

void FileManagerTests::initTestCase()
{
    QVERIFY(m_directory.isValid());

    const QByteArray alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz";

    m_content = alphabet.repeated(400).left(16384);

    QVERIFY(createFile("TestFile.txt", m_content));
    QVERIFY(createFile("Empty.txt", QByteArray()));
    QVERIFY(createFile("Invalid.txt", "ABC123XYZ"));
}

void FileManagerTests::testFileInfo()
{
    FileManager manager(m_directory.path());

    Protocol::FileInfo info;
    Protocol::ErrorCode error;

    QVERIFY(manager.getFileInfo(
        "TestFile", info, error
    ));

    QCOMPARE(
        info.fileSize,
        static_cast<quint64>(m_content.size())
    );

    QCOMPARE(
        info.sha256,
        QCryptographicHash::hash(
            m_content,
            QCryptographicHash::Sha256
        )
    );
}

void FileManagerTests::testEmptyFile()
{
    FileManager manager(m_directory.path());

    Protocol::FileInfo info;
    Protocol::ErrorCode error;

    QVERIFY(manager.getFileInfo(
        "Empty", info, error
    ));

    QCOMPARE(info.fileSize, quint64(0));

    QCOMPARE(
        info.sha256,
        QCryptographicHash::hash(
            QByteArray(),
            QCryptographicHash::Sha256
        )
    );
}

void FileManagerTests::testMissingFile()
{
    FileManager manager(m_directory.path());

    Protocol::FileInfo info;
    Protocol::ErrorCode error;

    QVERIFY(!manager.getFileInfo(
        "Missing", info, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::FileNotFound
    );
}

void FileManagerTests::testInvalidFileId()
{
    FileManager manager(m_directory.path());

    Protocol::FileInfo info;
    Protocol::ErrorCode error;

    QVERIFY(!manager.getFileInfo(
        "../TestFile", info, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::InvalidMessage
    );
}

void FileManagerTests::testInvalidFileContent()
{
    FileManager manager(m_directory.path());

    Protocol::FileInfo info;
    Protocol::ErrorCode error;

    QVERIFY(!manager.getFileInfo(
        "Invalid", info, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::CipherError
    );
}

void FileManagerTests::testOpenSegment()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "TestFile";
    request.offset = 4096;
    request.length = 8192;

    QFile file;
    Protocol::ErrorCode error;

    QVERIFY(manager.openSegment(
        request, file, error
    ));

    QVERIFY(file.isOpen());
    QCOMPARE(file.pos(), qint64(4096));
}

void FileManagerTests::testZeroLength()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "TestFile";
    request.offset = 0;
    request.length = 0;

    QFile file;
    Protocol::ErrorCode error;

    QVERIFY(!manager.openSegment(
        request, file, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::InvalidSegment
    );

    QVERIFY(!file.isOpen());
}

void FileManagerTests::testOffsetOutsideFile()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "TestFile";
    request.offset = 16384;
    request.length = 1;

    QFile file;
    Protocol::ErrorCode error;

    QVERIFY(!manager.openSegment(
        request, file, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::InvalidSegment
    );
}

void FileManagerTests::testSegmentOutsideFile()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "TestFile";
    request.offset = 16000;
    request.length = 1000;

    QFile file;
    Protocol::ErrorCode error;

    QVERIFY(!manager.openSegment(
        request, file, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::InvalidSegment
    );
}

void FileManagerTests::testEmptyFileSegment()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "Empty";
    request.offset = 0;
    request.length = 1;

    QFile file;
    Protocol::ErrorCode error;

    QVERIFY(!manager.openSegment(
        request, file, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::InvalidSegment
    );
}

void FileManagerTests::testReadBlock()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "TestFile";
    request.offset = 100;
    request.length = 4096;

    QFile file;
    Protocol::ErrorCode error;
    QByteArray data;

    QVERIFY(manager.openSegment(
        request, file, error
    ));

    QVERIFY(manager.readBlock(
        file, request.length, data, error
    ));

    QCOMPARE(data.size(), Constants::BLOCK_SIZE);
    QCOMPARE(data, m_content.mid(100, 4096));
    QCOMPARE(file.pos(), qint64(4196));
}

void FileManagerTests::testMultipleBlocks()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "TestFile";
    request.offset = 4096;
    request.length = 10000;

    QFile file;
    Protocol::ErrorCode error;

    QVERIFY(manager.openSegment(
        request, file, error
    ));

    quint64 remaining = request.length;

    QByteArray result;
    QByteArray block;

    QList<int> blockSizes;

    while (remaining > 0)
    {
        QVERIFY(manager.readBlock(
            file, remaining, block, error
        ));

        QVERIFY(!block.isEmpty());

        blockSizes.append(block.size());
        result.append(block);

        remaining -=
            static_cast<quint64>(block.size());
    }

    QCOMPARE(blockSizes.size(), 3);
    QCOMPARE(blockSizes.at(0), 4096);
    QCOMPARE(blockSizes.at(1), 4096);
    QCOMPARE(blockSizes.at(2), 1808);

    QCOMPARE(result.size(), 10000);
    QCOMPARE(result, m_content.mid(4096, 10000));

    QVERIFY(manager.readBlock(
        file, 0, block, error
    ));

    QVERIFY(block.isEmpty());
}

void FileManagerTests::testInvalidBlock()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "Invalid";
    request.offset = 0;
    request.length = 9;

    QFile file;
    Protocol::ErrorCode error;
    QByteArray data;

    QVERIFY(manager.openSegment(
        request, file, error
    ));

    QVERIFY(!manager.readBlock(
        file, request.length, data, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::CipherError
    );

    QVERIFY(data.isEmpty());
}

void FileManagerTests::testReadClosedFile()
{
    FileManager manager(m_directory.path());

    QFile file;
    Protocol::ErrorCode error;
    QByteArray data;

    QVERIFY(!manager.readBlock(
        file, 100, data, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::FileReadError
    );
}

void FileManagerTests::testReadBeyondEnd()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest request;
    request.fileId = "TestFile";
    request.offset = 16380;
    request.length = 4;

    QFile file;
    Protocol::ErrorCode error;
    QByteArray data;

    QVERIFY(manager.openSegment(
        request, file, error
    ));

    QVERIFY(!manager.readBlock(
        file, 10, data, error
    ));

    QVERIFY(
        error == Protocol::ErrorCode::FileReadError
    );

    QVERIFY(data.isEmpty());
}

void FileManagerTests::testIndependentFilePositions()
{
    FileManager manager(m_directory.path());

    Protocol::SegmentRequest firstRequest;
    firstRequest.fileId = "TestFile";
    firstRequest.offset = 100;
    firstRequest.length = 100;

    Protocol::SegmentRequest secondRequest;
    secondRequest.fileId = "TestFile";
    secondRequest.offset = 1000;
    secondRequest.length = 100;

    QFile firstFile;
    QFile secondFile;

    Protocol::ErrorCode error;

    QVERIFY(manager.openSegment(
        firstRequest, firstFile, error
    ));

    QVERIFY(manager.openSegment(
        secondRequest, secondFile, error
    ));

    QByteArray firstData;
    QByteArray secondData;

    QVERIFY(manager.readBlock(
        firstFile, 100, firstData, error
    ));

    QCOMPARE(secondFile.pos(), qint64(1000));

    QVERIFY(manager.readBlock(
        secondFile, 100, secondData, error
    ));

    QCOMPARE(firstData, m_content.mid(100, 100));
    QCOMPARE(secondData, m_content.mid(1000, 100));

    QCOMPARE(firstFile.pos(), qint64(200));
    QCOMPARE(secondFile.pos(), qint64(1100));
}

QTEST_GUILESS_MAIN(FileManagerTests)

#include "tst_filemanager.moc"