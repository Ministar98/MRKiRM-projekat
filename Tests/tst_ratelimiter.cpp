#include <QtTest>
#include <QElapsedTimer>

#include <limits>

#include "ratelimiter.h"

class RateLimiterTests : public QObject
{
    Q_OBJECT

private slots:
    void testUnlimited();
    void testConfiguration();
    void testZeroCapacity();
    void testZeroBytes();
    void testOversizedRequest();
    void testTokenRefill();
    void testTokenConsumption();
    void testBucketCapacity();
    void testWaitingTime();
    void testReset();
    void testReconfigure();
    void testSustainedRate();
};

void RateLimiterTests::testUnlimited()
{
    RateLimiter limiter;

    QVERIFY(limiter.isUnlimited());

    QCOMPARE(
        limiter.bytesPerSecond(),
        quint64(0)
    );

    QVERIFY(limiter.tryConsume(4096));

    QVERIFY(limiter.tryConsume(
        std::numeric_limits<quint64>::max()
    ));

    QCOMPARE(
        limiter.millisecondsUntilAvailable(1000000),
        qint64(0)
    );
}

void RateLimiterTests::testConfiguration()
{
    RateLimiter limiter(102400, 4096);

    QVERIFY(!limiter.isUnlimited());

    QCOMPARE(
        limiter.bytesPerSecond(),
        quint64(102400)
    );

    QCOMPARE(
        limiter.bucketCapacity(),
        quint64(4096)
    );
}

void RateLimiterTests::testZeroCapacity()
{
    RateLimiter limiter(1000, 0);

    QCOMPARE(
        limiter.bucketCapacity(),
        quint64(1)
    );

    QVERIFY(!limiter.tryConsume(2));

    QCOMPARE(
        limiter.millisecondsUntilAvailable(2),
        qint64(-1)
    );
}

void RateLimiterTests::testZeroBytes()
{
    RateLimiter limiter(102400, 4096);

    QVERIFY(limiter.tryConsume(0));

    QCOMPARE(
        limiter.millisecondsUntilAvailable(0),
        qint64(0)
    );
}

void RateLimiterTests::testOversizedRequest()
{
    RateLimiter limiter(102400, 4096);

    QVERIFY(!limiter.tryConsume(4097));

    QCOMPARE(
        limiter.millisecondsUntilAvailable(4097),
        qint64(-1)
    );
}

void RateLimiterTests::testTokenRefill()
{
    RateLimiter limiter(102400, 4096);

    QTest::qWait(80);

    QCOMPARE(
        limiter.millisecondsUntilAvailable(4096),
        qint64(0)
    );

    QVERIFY(limiter.tryConsume(4096));
}

void RateLimiterTests::testTokenConsumption()
{
    RateLimiter limiter(4096, 4096);

    QTest::qWait(1100);

    QVERIFY(limiter.tryConsume(2048));
    QVERIFY(limiter.tryConsume(2048));

    QVERIFY(!limiter.tryConsume(4096));

    QVERIFY(
        limiter.millisecondsUntilAvailable(4096) > 0
    );
}

void RateLimiterTests::testBucketCapacity()
{
    RateLimiter limiter(102400, 4096);

    QTest::qWait(200);

    QVERIFY(limiter.tryConsume(4096));

    // Waiting longer must not accumulate
    // more tokens than the bucket capacity.
    QVERIFY(!limiter.tryConsume(4096));
}

void RateLimiterTests::testWaitingTime()
{
    RateLimiter limiter(4096, 4096);

    const qint64 waitingTime =
        limiter.millisecondsUntilAvailable(4096);

    QVERIFY(waitingTime > 0);
    QVERIFY(waitingTime <= 1000);

    QTest::qWait(
        static_cast<int>(waitingTime + 50)
    );

    QCOMPARE(
        limiter.millisecondsUntilAvailable(4096),
        qint64(0)
    );

    QVERIFY(limiter.tryConsume(4096));
}

void RateLimiterTests::testReset()
{
    RateLimiter limiter(4096, 4096);

    QTest::qWait(1100);

    QCOMPARE(
        limiter.millisecondsUntilAvailable(4096),
        qint64(0)
    );

    limiter.reset();

    QVERIFY(!limiter.tryConsume(4096));

    QVERIFY(
        limiter.millisecondsUntilAvailable(4096) > 0
    );
}

void RateLimiterTests::testReconfigure()
{
    RateLimiter limiter;

    QVERIFY(limiter.isUnlimited());

    limiter.configure(2048, 1024);

    QVERIFY(!limiter.isUnlimited());

    QCOMPARE(
        limiter.bytesPerSecond(),
        quint64(2048)
    );

    QCOMPARE(
        limiter.bucketCapacity(),
        quint64(1024)
    );

    QVERIFY(!limiter.tryConsume(1025));

    limiter.configure(0, 4096);

    QVERIFY(limiter.isUnlimited());
    QVERIFY(limiter.tryConsume(1000000));
}

void RateLimiterTests::testSustainedRate()
{
    constexpr quint64 RATE = 100 * 1024;
    constexpr quint64 BLOCK_SIZE = 4096;
    constexpr int BLOCK_COUNT = 25;

    RateLimiter limiter(RATE, BLOCK_SIZE);

    QElapsedTimer timer;
    timer.start();

    quint64 transferredBytes = 0;

    for (int i = 0; i < BLOCK_COUNT; ++i)
    {
        while (!limiter.tryConsume(BLOCK_SIZE))
        {
            QVERIFY2(
                timer.elapsed() < 10000,
                "Rate limiter test timed out"
            );

            const qint64 waitingTime =
                limiter.millisecondsUntilAvailable(
                    BLOCK_SIZE
                );

            QVERIFY(waitingTime >= 0);

            QTest::qWait(
                static_cast<int>(
                    qMax(qint64(1), waitingTime)
                )
            );
        }

        transferredBytes += BLOCK_SIZE;
    }

    const qint64 elapsedMs = timer.elapsed();

    QCOMPARE(
        transferredBytes,
        quint64(102400)
    );

    // 100 KiB at 100 KiB/s requires
    // approximately one second.
    QVERIFY(elapsedMs >= 990);
    QVERIFY(elapsedMs < 5000);

    const double throughput =
        static_cast<double>(transferredBytes) *
        1000.0 /
        static_cast<double>(elapsedMs) /
        1024.0;

    qInfo()
        << "Transferred bytes:"
        << transferredBytes;

    qInfo()
        << "Elapsed milliseconds:"
        << elapsedMs;

    qInfo()
        << "Measured throughput (KiB/s):"
        << throughput;
}

QTEST_APPLESS_MAIN(RateLimiterTests)

#include "tst_ratelimiter.moc"