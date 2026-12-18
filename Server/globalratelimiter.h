#ifndef GLOBALRATELIMITER_H
#define GLOBALRATELIMITER_H

#include <QObject>
#include <QQueue>

#include "ratelimiter.h"

class GlobalRateLimiter
{
public:
    explicit GlobalRateLimiter(
        quint64 bytesPerSecond =
            Constants::DEFAULT_RATE_LIMIT
    );

    bool tryConsume(
        const QObject* client,
        quint64 bytes
    );

    qint64 millisecondsUntilAvailable(
        const QObject* client,
        quint64 bytes
    );

    void removeClient(
        const QObject* client
    );

    int waitingClientCount() const;

private:
    RateLimiter m_limiter;

    QQueue<const QObject*> m_waitingClients;
};

#endif // GLOBALRATELIMITER_H