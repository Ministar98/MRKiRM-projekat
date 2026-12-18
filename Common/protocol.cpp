#include "protocol.h"
#include "constants.h"
#include "homophoniccipher.h"

#include <QtEndian>

namespace Protocol
{
    bool isValidMessageType(quint8 type)
    {
        return type >= 0x01 && type <= 0x06;
    }

    bool isValidPayloadLength(
        MessageType type,
        quint32 length)
    {
        if (length > Constants::MAX_PAYLOAD_SIZE)
        {
            return false;
        }

        switch (type)
        {
        case MessageType::FileInfoRequest:
            return length >= 1 &&
                   length <= Constants::MAX_FILE_ID_LENGTH;

        case MessageType::FileInfoResponse:
            return length == 40;

        case MessageType::SegmentRequest:
            return length >= 17 &&
                   length <= 16 + Constants::MAX_FILE_ID_LENGTH;

        case MessageType::SegmentData:
            return length >= 1 &&
                   length <= Constants::BLOCK_SIZE;

        case MessageType::SegmentEnd:
            return length == 0;

        case MessageType::Error:
            return length == 1;

        default:
            return false;
        }
    }

    bool isValidErrorCode(quint8 code)
    {
        return code >= 0x01 && code <= 0x06;
    }

    bool isValidFileId(
        const QByteArray& fileId)
    {
        return !fileId.isEmpty() &&
               fileId.size() <= Constants::MAX_FILE_ID_LENGTH &&
               HomophonicCipher::isValidPlaintext(fileId);
    }

    bool isValidSegment(
        quint64 offset,
        quint64 length,
        quint64 fileSize)
    {
        return length > 0 &&
               offset < fileSize &&
               length <= fileSize - offset;
    }

    bool serialize(
        const Message& message,
        QByteArray& output)
    {
        const quint8 type =
            static_cast<quint8>(message.type);

        const quint32 length =
            static_cast<quint32>(
                message.payload.size());

        if (!isValidMessageType(type) ||
            !isValidPayloadLength(message.type, length))
        {
            output.clear();
            return false;
        }

        QByteArray result(
            Constants::HEADER_SIZE, '\0');

        result[0] = static_cast<char>(type);

        qToBigEndian<quint32>(
            length,
            result.data() + 1);

        result.append(message.payload);

        output = result;
        return true;
    }

    bool deserializeHeader(
        const QByteArray& input,
        MessageType& type,
        quint32& payloadLength)
    {
        if (input.size() < Constants::HEADER_SIZE)
        {
            return false;
        }

        const quint8 rawType =
            static_cast<quint8>(input.at(0));

        if (!isValidMessageType(rawType))
        {
            return false;
        }

        const MessageType parsedType =
            static_cast<MessageType>(rawType);

        const quint32 length =
            qFromBigEndian<quint32>(
                input.constData() + 1);

        if (!isValidPayloadLength(parsedType, length))
        {
            return false;
        }

        type = parsedType;
        payloadLength = length;

        return true;
    }
}
namespace Protocol
{
    bool createFileInfoRequest(
        const QByteArray& fileId,
        Message& message)
    {
        if (!isValidFileId(fileId))
        {
            return false;
        }

        QByteArray encrypted;

        if (!HomophonicCipher::encrypt(
                fileId, encrypted))
        {
            return false;
        }

        message.type = MessageType::FileInfoRequest;
        message.payload = encrypted;

        return true;
    }

    bool parseFileInfoRequest(
        const Message& message,
        QByteArray& fileId)
    {
        if (message.type != MessageType::FileInfoRequest ||
            !isValidPayloadLength(
                message.type, message.payload.size()))
        {
            return false;
        }

        QByteArray decrypted;

        if (!HomophonicCipher::decrypt(
                message.payload, decrypted))
        {
            return false;
        }

        if (!isValidFileId(decrypted))
        {
            return false;
        }

        fileId = decrypted;

        return true;
    }

    bool createFileInfoResponse(
        const FileInfo& info,
        Message& message)
    {
        if (info.sha256.size() != 32)
        {
            return false;
        }

        QByteArray payload(8, '\0');

        qToBigEndian<quint64>(
            info.fileSize, payload.data());

        payload.append(info.sha256);

        message.type = MessageType::FileInfoResponse;
        message.payload = payload;

        return true;
    }

    bool parseFileInfoResponse(
        const Message& message,
        FileInfo& info)
    {
        if (message.type != MessageType::FileInfoResponse ||
            !isValidPayloadLength(
                message.type, message.payload.size()))
        {
            return false;
        }

        info.fileSize = qFromBigEndian<quint64>(
            message.payload.constData());

        info.sha256 = message.payload.mid(8, 32);

        return true;
    }
}
namespace Protocol
{
    bool createSegmentRequest(
        const SegmentRequest& request,
        Message& message)
    {
        if (!isValidFileId(request.fileId) ||
            request.length == 0)
        {
            return false;
        }

        QByteArray encrypted;

        if (!HomophonicCipher::encrypt(
                request.fileId, encrypted))
        {
            return false;
        }

        QByteArray payload(16, '\0');

        qToBigEndian<quint64>(
            request.offset, payload.data());

        qToBigEndian<quint64>(
            request.length, payload.data() + 8);

        payload.append(encrypted);

        message.type = MessageType::SegmentRequest;
        message.payload = payload;

        return true;
    }

    bool parseSegmentRequest(
        const Message& message,
        SegmentRequest& request)
    {
        if (message.type != MessageType::SegmentRequest ||
            !isValidPayloadLength(
                message.type, message.payload.size()))
        {
            return false;
        }

        SegmentRequest result;

        result.offset = qFromBigEndian<quint64>(
            message.payload.constData());

        result.length = qFromBigEndian<quint64>(
            message.payload.constData() + 8);

        if (result.length == 0)
        {
            return false;
        }

        if (!HomophonicCipher::decrypt(
                message.payload.mid(16),
                result.fileId))
        {
            return false;
        }

        if (!isValidFileId(result.fileId))
        {
            return false;
        }

        request = result;

        return true;
    }
}
namespace Protocol
{
    bool createSegmentData(
        const QByteArray& data,
        Message& message)
    {
        if (data.isEmpty() ||
            data.size() > Constants::BLOCK_SIZE)
        {
            return false;
        }

        QByteArray encrypted;

        if (!HomophonicCipher::encrypt(
                data, encrypted))
        {
            return false;
        }

        message.type = MessageType::SegmentData;
        message.payload = encrypted;

        return true;
    }

    bool parseSegmentData(
        const Message& message,
        QByteArray& data)
    {
        if (message.type != MessageType::SegmentData ||
            !isValidPayloadLength(
                message.type, message.payload.size()))
        {
            return false;
        }

        QByteArray decrypted;

        if (!HomophonicCipher::decrypt(
                message.payload, decrypted))
        {
            return false;
        }

        data = decrypted;

        return true;
    }

    Message createSegmentEnd()
    {
        Message message;

        message.type = MessageType::SegmentEnd;
        message.payload.clear();

        return message;
    }

    bool parseSegmentEnd(
        const Message& message)
    {
        return message.type == MessageType::SegmentEnd &&
               message.payload.isEmpty();
    }
}
namespace Protocol
{
    bool createError(
        ErrorCode code,
        Message& message)
    {
        const quint8 value =
            static_cast<quint8>(code);

        if (!isValidErrorCode(value))
        {
            return false;
        }

        message.type = MessageType::Error;

        message.payload = QByteArray(
            1, static_cast<char>(value));

        return true;
    }

    bool parseError(
        const Message& message,
        ErrorCode& code)
    {
        if (message.type != MessageType::Error ||
            !isValidPayloadLength(
                message.type, message.payload.size()))
        {
            return false;
        }

        const quint8 value =
            static_cast<quint8>(
                message.payload.at(0));

        if (!isValidErrorCode(value))
        {
            return false;
        }

        code = static_cast<ErrorCode>(value);

        return true;
    }
}