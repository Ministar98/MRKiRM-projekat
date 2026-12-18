#include <QtTest>

#include "globalratelimiter.h"

class GlobalRateLimiterTests : public QObject
{
    Q_OBJECT

private slots:
    void testUnlimited();
    void testInvalidClient();
    void testZeroBytes();
    void testOversizedRequest();
    void testSharedBucket();
    void testFifoOrder();
    void testNoDuplicateClients();
    void testRemoveClient();
    void testRemoveHeadClient();
    void testRoundRobin();
};

void GlobalRateLimiterTests::testUnlimited()
{
    GlobalRateLimiter limiter(0);

    QObject clientA;
    QObject clientB;

    QVERIFY(limiter.tryConsume(&clientA, 1000000));
    QVERIFY(limiter.tryConsume(&clientB, 1000000));

    QCOMPARE(limiter.waitingClientCount(), 0);

    QCOMPARE(
        limiter.millisecondsUntilAvailable(
            &clientA, 1000000
        ),
        qint64(0)
    );
}

void GlobalRateLimiterTests::testInvalidClient()
{
    GlobalRateLimiter limiter;

    QVERIFY(!limiter.tryConsume(nullptr, 4096));

    QCOMPARE(
        limiter.millisecondsUntilAvailable(
            nullptr, 4096
        ),
        qint64(-1)
    );

    QCOMPARE(limiter.waitingClientCount(), 0);
}

void GlobalRateLimiterTests::testZeroBytes()
{
    GlobalRateLimiter limiter;

    QObject client;

    QVERIFY(limiter.tryConsume(&client, 0));

    QCOMPARE(
        limiter.millisecondsUntilAvailable(
            &client, 0
        ),
        qint64(0)
    );

    QCOMPARE(limiter.waitingClientCount(), 0);
}

void GlobalRateLimiterTests::testOversizedRequest()
{
    GlobalRateLimiter limiter;

    QObject client;

    QVERIFY(!limiter.tryConsume(&client, 4097));

    QCOMPARE(
        limiter.millisecondsUntilAvailable(
            &client, 4097
        ),
        qint64(-1)
    );

    QCOMPARE(limiter.waitingClientCount(), 0);
}

void GlobalRateLimiterTests::testSharedBucket()
{
    GlobalRateLimiter limiter(4096);

    QObject clientA;
    QObject clientB;

    QTest::qWait(1100);

    QVERIFY(limiter.tryConsume(&clientA, 4096));

    // Client A consumed all shared tokens.
    QVERIFY(!limiter.tryConsume(&clientB, 4096));

    QCOMPARE(limiter.waitingClientCount(), 1);

    QTest::qWait(1100);

    QVERIFY(limiter.tryConsume(&clientB, 4096));

    QCOMPARE(limiter.waitingClientCount(), 0);
}

void GlobalRateLimiterTests::testFifoOrder()
{
    GlobalRateLimiter limiter(4096);

    QObject clientA;
    QObject clientB;
    QObject clientC;

    QVERIFY(!limiter.tryConsume(&clientA, 4096));
    QVERIFY(!limiter.tryConsume(&clientB, 4096));
    QVERIFY(!limiter.tryConsume(&clientC, 4096));

    QCOMPARE(limiter.waitingClientCount(), 3);

    QTest::qWait(1100);

    // B and C cannot bypass A.
    QVERIFY(!limiter.tryConsume(&clientB, 4096));
    QVERIFY(!limiter.tryConsume(&clientC, 4096));

    QVERIFY(limiter.tryConsume(&clientA, 4096));

    QCOMPARE(limiter.waitingClientCount(), 2);

    QTest::qWait(1100);

    QVERIFY(!limiter.tryConsume(&clientC, 4096));
    QVERIFY(limiter.tryConsume(&clientB, 4096));

    QCOMPARE(limiter.waitingClientCount(), 1);

    QTest::qWait(1100);

    QVERIFY(limiter.tryConsume(&clientC, 4096));

    QCOMPARE(limiter.waitingClientCount(), 0);
}

void GlobalRateLimiterTests::testNoDuplicateClients()
{
    GlobalRateLimiter limiter(1);

    QObject client;

    for (int i = 0; i < 100; ++i)
    {
        QVERIFY(
            !limiter.tryConsume(&client, 4096)
        );
    }

    QCOMPARE(limiter.waitingClientCount(), 1);
}

void GlobalRateLimiterTests::testRemoveClient()
{
    GlobalRateLimiter limiter(1);

    QObject clientA;
    QObject clientB;
    QObject clientC;

    QVERIFY(!limiter.tryConsume(&clientA, 4096));
    QVERIFY(!limiter.tryConsume(&clientB, 4096));
    QVERIFY(!limiter.tryConsume(&clientC, 4096));

    QCOMPARE(limiter.waitingClientCount(), 3);

    limiter.removeClient(&clientB);

    QCOMPARE(limiter.waitingClientCount(), 2);

    limiter.removeClient(&clientB);

    QCOMPARE(limiter.waitingClientCount(), 2);

    limiter.removeClient(&clientA);
    limiter.removeClient(&clientC);

    QCOMPARE(limiter.waitingClientCount(), 0);
}

void GlobalRateLimiterTests::testRemoveHeadClient()
{
    GlobalRateLimiter limiter(4096);

    QObject clientA;
    QObject clientB;

    QVERIFY(!limiter.tryConsume(&clientA, 4096));
    QVERIFY(!limiter.tryConsume(&clientB, 4096));

    limiter.removeClient(&clientA);

    QCOMPARE(limiter.waitingClientCount(), 1);

    QTest::qWait(1100);

    QVERIFY(limiter.tryConsume(&clientB, 4096));

    QCOMPARE(limiter.waitingClientCount(), 0);
}

void GlobalRateLimiterTests::testRoundRobin()
{
    GlobalRateLimiter limiter(4096);

    QObject clientA;
    QObject clientB;
    QObject clientC;

    QVERIFY(!limiter.tryConsume(&clientA, 4096));
    QVERIFY(!limiter.tryConsume(&clientB, 4096));
    QVERIFY(!limiter.tryConsume(&clientC, 4096));

    QObject* clients[] =
    {
        &clientA,
        &clientB,
        &clientC
    };

    // Two complete rounds.
    for (int i = 0; i < 6; ++i)
    {
        QObject* current = clients[i % 3];
        QObject* next = clients[(i + 1) % 3];

        QTest::qWait(1100);

        // Next client cannot bypass current.
        QVERIFY(!limiter.tryConsume(next, 4096));

        QVERIFY(limiter.tryConsume(current, 4096));

        // Current client returns to queue tail.
        QVERIFY(!limiter.tryConsume(current, 4096));

        QCOMPARE(limiter.waitingClientCount(), 3);
    }

    limiter.removeClient(&clientA);
    limiter.removeClient(&clientB);
    limiter.removeClient(&clientC);

    QCOMPARE(limiter.waitingClientCount(), 0);
}

QTEST_APPLESS_MAIN(GlobalRateLimiterTests)

#include "tst_globalratelimiter.moc"