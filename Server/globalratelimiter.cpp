#include "globalratelimiter.h"

GlobalRateLimiter::GlobalRateLimiter(
    quint64 bytesPerSecond
)
    : m_limiter(
          bytesPerSecond,
          Constants::BLOCK_SIZE
      )
{
}

bool GlobalRateLimiter::tryConsume(
    const QObject* client,
    quint64 bytes
)
{
    if (client == nullptr)
    {
        return false;
    }

    if (bytes == 0)
    {
        return true;
    }

    if (m_limiter.isUnlimited())
    {
        return true;
    }

    if (bytes > m_limiter.bucketCapacity())
    {
        return false;
    }

    if (!m_waitingClients.contains(client))
    {
        m_waitingClients.enqueue(client);
    }

    if (m_waitingClients.head() != client)
    {
        return false;
    }

    if (!m_limiter.tryConsume(bytes))
    {
        return false;
    }

    m_waitingClients.dequeue();

    return true;
}

qint64 GlobalRateLimiter::millisecondsUntilAvailable(
    const QObject* client,
    quint64 bytes
)
{
    if (client == nullptr)
    {
        return -1;
    }

    if (bytes == 0 || m_limiter.isUnlimited())
    {
        return 0;
    }

    if (bytes > m_limiter.bucketCapacity())
    {
        return -1;
    }

    if (!m_waitingClients.isEmpty() &&
        m_waitingClients.head() != client)
    {
        return 5;
    }

    return m_limiter.millisecondsUntilAvailable(
        bytes
    );
}

void GlobalRateLimiter::removeClient(
    const QObject* client
)
{
    m_waitingClients.removeAll(client);
}

int GlobalRateLimiter::waitingClientCount() const
{
    return m_waitingClients.size();
}