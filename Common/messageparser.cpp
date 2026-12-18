#include "messageparser.h"
#include "constants.h"

bool MessageParser::feed(
    const QByteArray& data,
    QList<Protocol::Message>& messages)
{
    messages.clear();

    if (m_error)
    {
        return false;
    }

    m_buffer.append(data);

    int consumed = 0;

    while (m_buffer.size() - consumed >=
           Constants::HEADER_SIZE)
    {
        Protocol::MessageType type;
        quint32 payloadLength = 0;

        const QByteArray header = m_buffer.mid(
            consumed, Constants::HEADER_SIZE);

        if (!Protocol::deserializeHeader(
                header, type, payloadLength))
        {
            m_error = true;
            m_buffer.clear();
            messages.clear();

            return false;
        }

        const int messageSize =
            Constants::HEADER_SIZE +
            static_cast<int>(payloadLength);

        if (m_buffer.size() - consumed < messageSize)
        {
            break;
        }

        Protocol::Message message;

        message.type = type;

        message.payload = m_buffer.mid(
            consumed + Constants::HEADER_SIZE,
            static_cast<int>(payloadLength));

        messages.append(message);

        consumed += messageSize;
    }

    if (consumed > 0)
    {
        m_buffer.remove(0, consumed);
    }

    return true;
}

bool MessageParser::hasError() const
{
    return m_error;
}

int MessageParser::bufferedBytes() const
{
    return m_buffer.size();
}

void MessageParser::reset()
{
    m_buffer.clear();
    m_error = false;
}