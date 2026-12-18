#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QtGlobal>

namespace Protocol
{
    enum class MessageType : quint8
    {
        FileInfoRequest  = 0x01,
        FileInfoResponse = 0x02,
        SegmentRequest   = 0x03,
        SegmentData      = 0x04,
        SegmentEnd       = 0x05,
        Error            = 0x06
    };

    enum class ErrorCode : quint8
    {
        FileNotFound        = 0x01,
        InvalidSegment      = 0x02,
        InvalidMessage      = 0x03,
        CipherError         = 0x04,
        FileReadError       = 0x05,
        InternalError       = 0x06
    };

    struct Message
    {
        MessageType type = MessageType::Error;
        QByteArray payload;
    };

    struct FileInfo
    {
        quint64 fileSize = 0;
        QByteArray sha256;
    };

    struct SegmentRequest
    {
        quint64 offset = 0;
        quint64 length = 0;
        QByteArray fileId;
    };

    bool isValidMessageType(quint8 type);

    bool isValidPayloadLength(
        MessageType type,
        quint32 length);

    bool isValidErrorCode(quint8 code);

    bool isValidFileId(
        const QByteArray& fileId);

    bool isValidSegment(
        quint64 offset,
        quint64 length,
        quint64 fileSize);

    bool serialize(
        const Message& message,
        QByteArray& output);

    bool deserializeHeader(
        const QByteArray& input,
        MessageType& type,
        quint32& payloadLength);

    bool createFileInfoRequest(
        const QByteArray& fileId,
        Message& message);

    bool parseFileInfoRequest(
        const Message& message,
        QByteArray& fileId);

    bool createFileInfoResponse(
        const FileInfo& info,
        Message& message);

    bool parseFileInfoResponse(
        const Message& message,
        FileInfo& info);

    bool createSegmentRequest(
        const SegmentRequest& request,
        Message& message);

    bool parseSegmentRequest(
        const Message& message,
        SegmentRequest& request);

    bool createSegmentData(
        const QByteArray& data,
        Message& message);

    bool parseSegmentData(
        const Message& message,
        QByteArray& data);

    Message createSegmentEnd();

    bool parseSegmentEnd(
        const Message& message);

    bool createError(
        ErrorCode code,
        Message& message);

    bool parseError(
        const Message& message,
        ErrorCode& code);
}

#endif // PROTOCOL_H