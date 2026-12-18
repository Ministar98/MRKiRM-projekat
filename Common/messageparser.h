#ifndef MESSAGEPARSER_H
#define MESSAGEPARSER_H

#include <QByteArray>
#include <QList>

#include "protocol.h"

class MessageParser
{
public:
    bool feed(
        const QByteArray& data,
        QList<Protocol::Message>& messages);

    bool hasError() const;

    int bufferedBytes() const;

    void reset();

private:
    QByteArray m_buffer;
    bool m_error = false;
};

#endif // MESSAGEPARSER_H