#include <QtTest>
#include <QCryptographicHash>
#include <limits>

#include "protocol.h"
#include "messageparser.h"
#include "constants.h"

using namespace Protocol;

class ProtocolTests : public QObject
{
    Q_OBJECT

private slots:
    void testFileInfoRequest();
    void testFileInfoResponse();
    void testSegmentRequest();
    void testSegmentData();
    void testSegmentEnd();
    void testErrorMessage();

    void testBigEndian();
    void testPayloadLengths();
    void testInvalidHeaders();
    void testInvalidFileId();
    void testInvalidCiphertext();
    void testInvalidPayloads();
    void testSegmentBounds();

    void testCompleteMessage();
    void testFragmentedHeader();
    void testFragmentedPayload();
    void testCombinedMessages();
    void testPartialNextMessage();
    void testByteByByte();
    void testParserError();
    void testParserReset();
    void testValidThenInvalid();
};

void ProtocolTests::testFileInfoRequest()
{
    Message message;
    QByteArray fileId;

    QVERIFY(createFileInfoRequest(
        "TestFile", message));

    QVERIFY(message.type ==
            MessageType::FileInfoRequest);

    QCOMPARE(message.payload.size(), 8);

    QVERIFY(parseFileInfoRequest(
        message, fileId));

    QCOMPARE(fileId, QByteArray("TestFile"));
}

void ProtocolTests::testFileInfoResponse()
{
    FileInfo original;

    original.fileSize = Q_UINT64_C(5000000000);

    original.sha256 = QCryptographicHash::hash(
        "TestData", QCryptographicHash::Sha256);

    Message message;
    FileInfo parsed;

    QVERIFY(createFileInfoResponse(
        original, message));

    QVERIFY(message.type ==
            MessageType::FileInfoResponse);

    QCOMPARE(message.payload.size(), 40);

    QVERIFY(parseFileInfoResponse(
        message, parsed));

    QCOMPARE(parsed.fileSize, original.fileSize);
    QCOMPARE(parsed.sha256, original.sha256);
}

void ProtocolTests::testSegmentRequest()
{
    SegmentRequest original;

    original.offset = Q_UINT64_C(4294967296);
    original.length = 4096;
    original.fileId = "TestFile";

    Message message;
    SegmentRequest parsed;

    QVERIFY(createSegmentRequest(
        original, message));

    QVERIFY(message.type ==
            MessageType::SegmentRequest);

    QCOMPARE(message.payload.size(), 24);

    QVERIFY(parseSegmentRequest(
        message, parsed));

    QCOMPARE(parsed.offset, original.offset);
    QCOMPARE(parsed.length, original.length);
    QCOMPARE(parsed.fileId, original.fileId);
}

void ProtocolTests::testSegmentData()
{
    const QByteArray original(
        Constants::BLOCK_SIZE, 'A');

    Message message;
    QByteArray parsed;

    QVERIFY(createSegmentData(
        original, message));

    QVERIFY(message.type ==
            MessageType::SegmentData);

    QCOMPARE(message.payload.size(),
             Constants::BLOCK_SIZE);

    QVERIFY(parseSegmentData(
        message, parsed));

    QCOMPARE(parsed, original);
}

void ProtocolTests::testSegmentEnd()
{
    const Message message = createSegmentEnd();

    QVERIFY(message.type ==
            MessageType::SegmentEnd);

    QVERIFY(message.payload.isEmpty());
    QVERIFY(parseSegmentEnd(message));

    QByteArray serialized;

    QVERIFY(serialize(message, serialized));

    QCOMPARE(serialized,
             QByteArray::fromHex("0500000000"));
}

void ProtocolTests::testErrorMessage()
{
    for (int i = 1; i <= 6; ++i)
    {
        const ErrorCode original =
            static_cast<ErrorCode>(i);

        Message message;
        ErrorCode parsed;

        QVERIFY(createError(
            original, message));

        QVERIFY(message.type ==
                MessageType::Error);

        QCOMPARE(message.payload.size(), 1);

        QVERIFY(parseError(message, parsed));

        QVERIFY(parsed == original);
    }

    Message invalid;

    QVERIFY(!createError(
        static_cast<ErrorCode>(0), invalid));

    QVERIFY(!createError(
        static_cast<ErrorCode>(7), invalid));
}

void ProtocolTests::testBigEndian()
{
    Message message;

    message.type = MessageType::SegmentData;
    message.payload = QByteArray(256, '\x01');

    QByteArray serialized;

    QVERIFY(serialize(message, serialized));

    QCOMPARE(serialized.left(5),
             QByteArray::fromHex("0400000100"));

    MessageType type;
    quint32 length = 0;

    QVERIFY(deserializeHeader(
        serialized, type, length));

    QVERIFY(type == MessageType::SegmentData);
    QCOMPARE(length, quint32(256));

    SegmentRequest request;

    request.offset = Q_UINT64_C(0x0102030405060708);
    request.length = Q_UINT64_C(0x1112131415161718);
    request.fileId = "A";

    QVERIFY(createSegmentRequest(
        request, message));

    QCOMPARE(message.payload.left(16),
             QByteArray::fromHex(
                 "0102030405060708"
                 "1112131415161718"));
}

void ProtocolTests::testPayloadLengths()
{
    QVERIFY(isValidPayloadLength(
        MessageType::FileInfoRequest, 1));

    QVERIFY(isValidPayloadLength(
        MessageType::FileInfoRequest, 64));

    QVERIFY(!isValidPayloadLength(
        MessageType::FileInfoRequest, 0));

    QVERIFY(!isValidPayloadLength(
        MessageType::FileInfoRequest, 65));

    QVERIFY(isValidPayloadLength(
        MessageType::FileInfoResponse, 40));

    QVERIFY(!isValidPayloadLength(
        MessageType::FileInfoResponse, 39));

    QVERIFY(!isValidPayloadLength(
        MessageType::FileInfoResponse, 41));

    QVERIFY(isValidPayloadLength(
        MessageType::SegmentRequest, 17));

    QVERIFY(isValidPayloadLength(
        MessageType::SegmentRequest, 80));

    QVERIFY(!isValidPayloadLength(
        MessageType::SegmentRequest, 16));

    QVERIFY(!isValidPayloadLength(
        MessageType::SegmentRequest, 81));

    QVERIFY(isValidPayloadLength(
        MessageType::SegmentData, 1));

    QVERIFY(isValidPayloadLength(
        MessageType::SegmentData, 4096));

    QVERIFY(!isValidPayloadLength(
        MessageType::SegmentData, 0));

    QVERIFY(!isValidPayloadLength(
        MessageType::SegmentData, 4097));

    QVERIFY(isValidPayloadLength(
        MessageType::SegmentEnd, 0));

    QVERIFY(!isValidPayloadLength(
        MessageType::SegmentEnd, 1));

    QVERIFY(isValidPayloadLength(
        MessageType::Error, 1));

    QVERIFY(!isValidPayloadLength(
        MessageType::Error, 0));

    QVERIFY(!isValidPayloadLength(
        MessageType::Error, 2));
}

void ProtocolTests::testInvalidHeaders()
{
    MessageType type;
    quint32 length = 0;

    QVERIFY(!deserializeHeader(
        QByteArray::fromHex("040000"),
        type, length));

    QVERIFY(!deserializeHeader(
        QByteArray::fromHex("FF00000001"),
        type, length));

    QVERIFY(!deserializeHeader(
        QByteArray::fromHex("0400001001"),
        type, length));

    QVERIFY(!deserializeHeader(
        QByteArray::fromHex("0500000001"),
        type, length));

    QVERIFY(!deserializeHeader(
        QByteArray::fromHex("04FFFFFFFF"),
        type, length));

    Message invalid;
    invalid.type = static_cast<MessageType>(255);

    QByteArray output("PreviousData");

    QVERIFY(!serialize(invalid, output));
    QVERIFY(output.isEmpty());
}

void ProtocolTests::testInvalidFileId()
{
    Message message;

    QVERIFY(!createFileInfoRequest(
        "", message));

    QVERIFY(!createFileInfoRequest(
        "File123", message));

    QVERIFY(!createFileInfoRequest(
        "File.txt", message));

    QVERIFY(!createFileInfoRequest(
        "../File", message));

    QVERIFY(!createFileInfoRequest(
        "Test File", message));

    QVERIFY(!createFileInfoRequest(
        QByteArray(65, 'A'), message));

    QVERIFY(createFileInfoRequest(
        QByteArray(64, 'A'), message));
}

void ProtocolTests::testInvalidCiphertext()
{
    Message message;
    QByteArray output;

    message.type = MessageType::FileInfoRequest;
    message.payload = QByteArray(1, '\0');

    QVERIFY(!parseFileInfoRequest(
        message, output));

    message.type = MessageType::SegmentData;

    message.payload = QByteArray(
        1, static_cast<char>(157));

    QVERIFY(!parseSegmentData(
        message, output));

    SegmentRequest request;

    request.offset = 0;
    request.length = 100;
    request.fileId = "TestFile";

    QVERIFY(createSegmentRequest(
        request, message));

    message.payload[16] = '\0';

    QVERIFY(!parseSegmentRequest(
        message, request));
}

void ProtocolTests::testInvalidPayloads()
{
    Message message;

    QVERIFY(!createSegmentData(
        "", message));

    QVERIFY(!createSegmentData(
        "Data123", message));

    QVERIFY(!createSegmentData(
        QByteArray(4097, 'A'), message));

    FileInfo info;
    info.sha256 = QByteArray(31, 'A');

    QVERIFY(!createFileInfoResponse(
        info, message));

    SegmentRequest request;

    request.fileId = "TestFile";
    request.offset = 0;
    request.length = 0;

    QVERIFY(!createSegmentRequest(
        request, message));

    message.type = MessageType::SegmentEnd;
    message.payload = "A";

    QVERIFY(!parseSegmentEnd(message));

    message.type = MessageType::Error;
    message.payload = QByteArray(1, '\0');

    ErrorCode code;

    QVERIFY(!parseError(message, code));
}

void ProtocolTests::testSegmentBounds()
{
    QVERIFY(isValidSegment(0, 1000, 1000));
    QVERIFY(isValidSegment(500, 500, 1000));
    QVERIFY(isValidSegment(999, 1, 1000));

    QVERIFY(!isValidSegment(0, 0, 1000));
    QVERIFY(!isValidSegment(1000, 1, 1000));
    QVERIFY(!isValidSegment(500, 501, 1000));
    QVERIFY(!isValidSegment(0, 1, 0));

    const quint64 max =
        std::numeric_limits<quint64>::max();

    QVERIFY(isValidSegment(max - 1, 1, max));
    QVERIFY(!isValidSegment(max - 1, 2, max));
    QVERIFY(!isValidSegment(max, 1, max));
}

void ProtocolTests::testCompleteMessage()
{
    Message original;

    QVERIFY(createSegmentData(
        "Hello", original));

    QByteArray bytes;

    QVERIFY(serialize(original, bytes));

    MessageParser parser;
    QList<Message> messages;

    QVERIFY(parser.feed(bytes, messages));

    QCOMPARE(messages.size(), 1);
    QCOMPARE(parser.bufferedBytes(), 0);

    QVERIFY(!parser.hasError());

    QVERIFY(messages.at(0).type ==
            original.type);

    QCOMPARE(messages.at(0).payload,
             original.payload);
}

void ProtocolTests::testFragmentedHeader()
{
    Message message;

    QVERIFY(createSegmentData(
        "Hello", message));

    QByteArray bytes;

    QVERIFY(serialize(message, bytes));

    MessageParser parser;
    QList<Message> messages;

    QVERIFY(parser.feed(
        bytes.left(2), messages));

    QVERIFY(messages.isEmpty());
    QCOMPARE(parser.bufferedBytes(), 2);

    QVERIFY(parser.feed(
        bytes.mid(2), messages));

    QCOMPARE(messages.size(), 1);
    QCOMPARE(parser.bufferedBytes(), 0);
}

void ProtocolTests::testFragmentedPayload()
{
    Message message;

    QVERIFY(createSegmentData(
        "HelloWorld", message));

    QByteArray bytes;

    QVERIFY(serialize(message, bytes));

    MessageParser parser;
    QList<Message> messages;

    QVERIFY(parser.feed(
        bytes.left(5), messages));

    QVERIFY(messages.isEmpty());
    QCOMPARE(parser.bufferedBytes(), 5);

    QVERIFY(parser.feed(
        bytes.mid(5, 3), messages));

    QVERIFY(messages.isEmpty());
    QCOMPARE(parser.bufferedBytes(), 8);

    QVERIFY(parser.feed(
        bytes.mid(8), messages));

    QCOMPARE(messages.size(), 1);
    QCOMPARE(parser.bufferedBytes(), 0);

    QByteArray decoded;

    QVERIFY(parseSegmentData(
        messages.at(0), decoded));

    QCOMPARE(decoded, QByteArray("HelloWorld"));
}

void ProtocolTests::testCombinedMessages()
{
    Message first;
    Message second;

    QVERIFY(createSegmentData("Hello", first));
    QVERIFY(createSegmentData("World", second));

    QByteArray bytes1;
    QByteArray bytes2;
    QByteArray bytes3;

    QVERIFY(serialize(first, bytes1));
    QVERIFY(serialize(second, bytes2));

    QVERIFY(serialize(
        createSegmentEnd(), bytes3));

    MessageParser parser;
    QList<Message> messages;

    QVERIFY(parser.feed(
        bytes1 + bytes2 + bytes3, messages));

    QCOMPARE(messages.size(), 3);
    QCOMPARE(parser.bufferedBytes(), 0);

    QByteArray decoded1;
    QByteArray decoded2;

    QVERIFY(parseSegmentData(
        messages.at(0), decoded1));

    QVERIFY(parseSegmentData(
        messages.at(1), decoded2));

    QCOMPARE(decoded1, QByteArray("Hello"));
    QCOMPARE(decoded2, QByteArray("World"));

    QVERIFY(parseSegmentEnd(messages.at(2)));
}

void ProtocolTests::testPartialNextMessage()
{
    Message first;
    Message second;

    QVERIFY(createSegmentData("First", first));
    QVERIFY(createSegmentData("Second", second));

    QByteArray bytes1;
    QByteArray bytes2;

    QVERIFY(serialize(first, bytes1));
    QVERIFY(serialize(second, bytes2));

    MessageParser parser;
    QList<Message> messages;

    QVERIFY(parser.feed(
        bytes1 + bytes2.left(3), messages));

    QCOMPARE(messages.size(), 1);
    QCOMPARE(parser.bufferedBytes(), 3);

    QCOMPARE(messages.at(0).payload,
             first.payload);

    QVERIFY(parser.feed(
        bytes2.mid(3), messages));

    QCOMPARE(messages.size(), 1);
    QCOMPARE(parser.bufferedBytes(), 0);

    QCOMPARE(messages.at(0).payload,
             second.payload);
}

void ProtocolTests::testByteByByte()
{
    Message original;

    QVERIFY(createSegmentData(
        QByteArray(4096, 'Z'), original));

    QByteArray bytes;

    QVERIFY(serialize(original, bytes));

    MessageParser parser;
    QList<Message> messages;

    for (int i = 0; i < bytes.size(); ++i)
    {
        QVERIFY(parser.feed(
            bytes.mid(i, 1), messages));

        if (i < bytes.size() - 1)
        {
            QVERIFY(messages.isEmpty());

            QCOMPARE(parser.bufferedBytes(),
                     i + 1);
        }
        else
        {
            QCOMPARE(messages.size(), 1);
            QCOMPARE(parser.bufferedBytes(), 0);

            QCOMPARE(messages.at(0).payload,
                     original.payload);
        }
    }
}

void ProtocolTests::testParserError()
{
    MessageParser parser;
    QList<Message> messages;

    QVERIFY(!parser.feed(
        QByteArray::fromHex("FF00000000"),
        messages));

    QVERIFY(parser.hasError());
    QVERIFY(messages.isEmpty());
    QCOMPARE(parser.bufferedBytes(), 0);

    QVERIFY(!parser.feed(
        QByteArray::fromHex("0500000000"),
        messages));

    QVERIFY(parser.hasError());
}

void ProtocolTests::testParserReset()
{
    MessageParser parser;
    QList<Message> messages;

    QVERIFY(!parser.feed(
        QByteArray::fromHex("FF00000000"),
        messages));

    parser.reset();

    QVERIFY(!parser.hasError());
    QCOMPARE(parser.bufferedBytes(), 0);

    QVERIFY(parser.feed(
        QByteArray::fromHex("0500000000"),
        messages));

    QCOMPARE(messages.size(), 1);

    QVERIFY(parseSegmentEnd(messages.at(0)));

    QVERIFY(parser.feed(
        QByteArray::fromHex("0400"), messages));

    QCOMPARE(parser.bufferedBytes(), 2);

    parser.reset();

    QCOMPARE(parser.bufferedBytes(), 0);
    QVERIFY(!parser.hasError());
}

void ProtocolTests::testValidThenInvalid()
{
    MessageParser parser;
    QList<Message> messages;

    const QByteArray valid =
        QByteArray::fromHex("0500000000");

    const QByteArray invalid =
        QByteArray::fromHex("FF00000000");

    QVERIFY(!parser.feed(
        valid + invalid, messages));

    QVERIFY(parser.hasError());
    QVERIFY(messages.isEmpty());
    QCOMPARE(parser.bufferedBytes(), 0);
}

QTEST_GUILESS_MAIN(ProtocolTests)

#include "tst_protocol.moc"