#ifndef RATELIMITER_H
#define RATELIMITER_H

#include "constants.h"
#include <QtGlobal>
#include <QElapsedTimer>

enum class RateLimitMode
{
    Unlimited,
    PerConnection,
    Global
};

struct RateLimitConfig
{
    RateLimitMode mode = RateLimitMode::Unlimited;

    quint64 bytesPerSecond = Constants::DEFAULT_RATE_LIMIT;
};

class RateLimiter
{
public:
    explicit RateLimiter(
        quint64 bytesPerSecond = 0,
        quint64 bucketCapacity = Constants::BLOCK_SIZE
    );

    void configure(
        quint64 bytesPerSecond,
        quint64 bucketCapacity = Constants::BLOCK_SIZE
    );

    void reset();

    bool isUnlimited() const;

    quint64 bytesPerSecond() const;

    quint64 bucketCapacity() const;

    bool tryConsume(quint64 bytes);

    qint64 millisecondsUntilAvailable(
        quint64 bytes
    );

private:
    void refill();

    QElapsedTimer m_timer;

    quint64 m_bytesPerSecond = 0;

    quint64 m_bucketCapacity = Constants::BLOCK_SIZE;

    double m_tokens = 0.0;

    qint64 m_lastRefillNs = 0;
};

#endif // RATELIMITER_H