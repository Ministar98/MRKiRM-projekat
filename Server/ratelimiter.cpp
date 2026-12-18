#include "ratelimiter.h"

#include <cmath>
#include <limits>

RateLimiter::RateLimiter(
    quint64 bytesPerSecond,
    quint64 bucketCapacity
)
{
    configure(bytesPerSecond, bucketCapacity);
}

void RateLimiter::configure(
    quint64 bytesPerSecond,
    quint64 bucketCapacity
)
{
    m_bytesPerSecond = bytesPerSecond;

    m_bucketCapacity = qMax(
        quint64(1),
        bucketCapacity
    );

    reset();
}

void RateLimiter::reset()
{
    m_tokens = 0.0;

    m_timer.start();

    m_lastRefillNs = 0;
}

bool RateLimiter::isUnlimited() const
{
    return m_bytesPerSecond == 0;
}

quint64 RateLimiter::bytesPerSecond() const
{
    return m_bytesPerSecond;
}

quint64 RateLimiter::bucketCapacity() const
{
    return m_bucketCapacity;
}

void RateLimiter::refill()
{
    if (isUnlimited())
    {
        return;
    }

    const qint64 nowNs =
        m_timer.nsecsElapsed();

    const qint64 elapsedNs =
        nowNs - m_lastRefillNs;

    if (elapsedNs <= 0)
    {
        return;
    }

    m_lastRefillNs = nowNs;

    const double elapsedSeconds =
        static_cast<double>(elapsedNs) /
        1000000000.0;

    const double generatedTokens =
        elapsedSeconds *
        static_cast<double>(m_bytesPerSecond);

    m_tokens = qMin(
        static_cast<double>(m_bucketCapacity),
        m_tokens + generatedTokens
    );
}

bool RateLimiter::tryConsume(quint64 bytes)
{
    if (bytes == 0 || isUnlimited())
    {
        return true;
    }

    if (bytes > m_bucketCapacity)
    {
        return false;
    }

    refill();

    const double requiredTokens =
        static_cast<double>(bytes);

    if (m_tokens < requiredTokens)
    {
        return false;
    }

    m_tokens -= requiredTokens;

    return true;
}

qint64 RateLimiter::millisecondsUntilAvailable(
    quint64 bytes
)
{
    if (bytes == 0 || isUnlimited())
    {
        return 0;
    }

    if (bytes > m_bucketCapacity)
    {
        return -1;
    }

    refill();

    const double requiredTokens =
        static_cast<double>(bytes);

    if (m_tokens >= requiredTokens)
    {
        return 0;
    }

    const double missingTokens =
        requiredTokens - m_tokens;

    const double milliseconds =
        std::ceil(
            missingTokens * 1000.0 /
            static_cast<double>(m_bytesPerSecond)
        );

    if (milliseconds >= static_cast<double>(
            std::numeric_limits<qint64>::max()))
    {
        return std::numeric_limits<qint64>::max();
    }

    return qMax(
        qint64(1),
        static_cast<qint64>(milliseconds)
    );
}