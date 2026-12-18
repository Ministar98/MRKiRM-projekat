#include <QtTest>
#include <limits>

#include "segmentplanner.h"
#include "constants.h"

class SegmentPlannerTests : public QObject
{
    Q_OBJECT

private:
    void verifyPlan(
        quint64 fileSize,
        int expectedCount,
        const QVector<FileSegment>& segments
    );

private slots:
    void testSingleConnection();
    void testEqualSegments();
    void testUnequalSegments();
    void testMaximumConnections();
    void testMoreConnectionsThanBytes();
    void testEmptyFile();
    void testZeroConnections();
    void testNegativeConnections();
    void testTooManyConnections();
    void testLargeFile();
    void testMaximumFileSize();
    void testPlanReset();
    void testInvalidPlanReset();
    void testMultipleCombinations();
};

void SegmentPlannerTests::verifyPlan(
    quint64 fileSize,
    int expectedCount,
    const QVector<FileSegment>& segments
)
{
    QCOMPARE(segments.size(), expectedCount);

    if (fileSize == 0)
    {
        QVERIFY(segments.isEmpty());
        return;
    }

    QVERIFY(!segments.isEmpty());

    quint64 currentOffset = 0;

    quint64 minLength =
        std::numeric_limits<quint64>::max();

    quint64 maxLength = 0;

    for (const FileSegment& segment : segments)
    {
        // No gaps or overlapping segments.
        QCOMPARE(segment.offset, currentOffset);

        // No empty segments.
        QVERIFY(segment.length > 0);

        // No integer overflow.
        QVERIFY(currentOffset <= fileSize);

        QVERIFY(
            segment.length <=
            fileSize - currentOffset
        );

        currentOffset += segment.length;

        minLength = qMin(
            minLength,
            segment.length
        );

        maxLength = qMax(
            maxLength,
            segment.length
        );
    }

    // All file bytes must be covered.
    QCOMPARE(currentOffset, fileSize);

    // Segment sizes differ by at most one byte.
    QVERIFY(maxLength - minLength <= 1);
}

void SegmentPlannerTests::testSingleConnection()
{
    QVector<FileSegment> segments;

    QVERIFY(
        SegmentPlanner::createPlan(
            10000, 1, segments
        )
    );

    verifyPlan(10000, 1, segments);

    QCOMPARE(segments[0].offset, quint64(0));
    QCOMPARE(segments[0].length, quint64(10000));
}

void SegmentPlannerTests::testEqualSegments()
{
    QVector<FileSegment> segments;

    QVERIFY(
        SegmentPlanner::createPlan(
            10000, 4, segments
        )
    );

    verifyPlan(10000, 4, segments);

    for (int i = 0; i < segments.size(); i++)
    {
        QCOMPARE(
            segments[i].offset,
            quint64(i * 2500)
        );

        QCOMPARE(
            segments[i].length,
            quint64(2500)
        );
    }
}

void SegmentPlannerTests::testUnequalSegments()
{
    QVector<FileSegment> segments;

    QVERIFY(
        SegmentPlanner::createPlan(
            10003, 4, segments
        )
    );

    verifyPlan(10003, 4, segments);

    QCOMPARE(segments[0].offset, quint64(0));
    QCOMPARE(segments[0].length, quint64(2501));

    QCOMPARE(segments[1].offset, quint64(2501));
    QCOMPARE(segments[1].length, quint64(2501));

    QCOMPARE(segments[2].offset, quint64(5002));
    QCOMPARE(segments[2].length, quint64(2501));

    QCOMPARE(segments[3].offset, quint64(7503));
    QCOMPARE(segments[3].length, quint64(2500));
}

void SegmentPlannerTests::testMaximumConnections()
{
    QVector<FileSegment> segments;

    const quint64 fileSize =
        10ULL * 1024ULL * 1024ULL;

    QVERIFY(
        SegmentPlanner::createPlan(
            fileSize,
            Constants::MAX_CONNECTIONS,
            segments
        )
    );

    verifyPlan(fileSize, 16, segments);

    for (const FileSegment& segment : segments)
    {
        QCOMPARE(segment.length, quint64(655360));
    }
}

void SegmentPlannerTests::testMoreConnectionsThanBytes()
{
    QVector<FileSegment> segments;

    QVERIFY(
        SegmentPlanner::createPlan(
            3, 8, segments
        )
    );

    verifyPlan(3, 3, segments);

    for (int i = 0; i < segments.size(); i++)
    {
        QCOMPARE(segments[i].offset, quint64(i));
        QCOMPARE(segments[i].length, quint64(1));
    }
}

void SegmentPlannerTests::testEmptyFile()
{
    QVector<FileSegment> segments;

    QVERIFY(
        SegmentPlanner::createPlan(
            0, 4, segments
        )
    );

    verifyPlan(0, 0, segments);
}

void SegmentPlannerTests::testZeroConnections()
{
    QVector<FileSegment> segments;

    QVERIFY(
        !SegmentPlanner::createPlan(
            100, 0, segments
        )
    );

    QVERIFY(segments.isEmpty());
}

void SegmentPlannerTests::testNegativeConnections()
{
    QVector<FileSegment> segments;

    QVERIFY(
        !SegmentPlanner::createPlan(
            100, -1, segments
        )
    );

    QVERIFY(segments.isEmpty());
}

void SegmentPlannerTests::testTooManyConnections()
{
    QVector<FileSegment> segments;

    QVERIFY(
        !SegmentPlanner::createPlan(
            100,
            Constants::MAX_CONNECTIONS + 1,
            segments
        )
    );

    QVERIFY(segments.isEmpty());
}

void SegmentPlannerTests::testLargeFile()
{
    QVector<FileSegment> segments;

    const quint64 fileSize =
        10ULL * 1024ULL * 1024ULL * 1024ULL + 7ULL;

    QVERIFY(
        SegmentPlanner::createPlan(
            fileSize, 4, segments
        )
    );

    verifyPlan(fileSize, 4, segments);

    QVERIFY(
        segments[3].offset >
        std::numeric_limits<quint32>::max()
    );
}

void SegmentPlannerTests::testMaximumFileSize()
{
    QVector<FileSegment> segments;

    const quint64 fileSize =
        std::numeric_limits<quint64>::max();

    for (int count = 1;
         count <= Constants::MAX_CONNECTIONS;
         count++)
    {
        QVERIFY(
            SegmentPlanner::createPlan(
                fileSize, count, segments
            )
        );

        verifyPlan(fileSize, count, segments);
    }
}

void SegmentPlannerTests::testPlanReset()
{
    QVector<FileSegment> segments;

    QVERIFY(
        SegmentPlanner::createPlan(
            1000, 8, segments
        )
    );

    QCOMPARE(segments.size(), 8);

    QVERIFY(
        SegmentPlanner::createPlan(
            100, 2, segments
        )
    );

    verifyPlan(100, 2, segments);

    QCOMPARE(segments[0].length, quint64(50));
    QCOMPARE(segments[1].length, quint64(50));

    QVERIFY(
        SegmentPlanner::createPlan(
            0, 4, segments
        )
    );

    QVERIFY(segments.isEmpty());
}

void SegmentPlannerTests::testInvalidPlanReset()
{
    QVector<FileSegment> segments;

    QVERIFY(
        SegmentPlanner::createPlan(
            1000, 4, segments
        )
    );

    QVERIFY(!segments.isEmpty());

    QVERIFY(
        !SegmentPlanner::createPlan(
            1000, 0, segments
        )
    );

    QVERIFY(segments.isEmpty());
}

void SegmentPlannerTests::testMultipleCombinations()
{
    QVector<FileSegment> segments;

    for (quint64 fileSize = 0;
         fileSize <= 1024;
         fileSize++)
    {
        for (int count = 1;
             count <= Constants::MAX_CONNECTIONS;
             count++)
        {
            QVERIFY(
                SegmentPlanner::createPlan(
                    fileSize, count, segments
                )
            );

            const int expectedCount =
                static_cast<int>(
                    qMin(fileSize, quint64(count))
                );

            verifyPlan(
                fileSize,
                expectedCount,
                segments
            );
        }
    }
}

QTEST_APPLESS_MAIN(SegmentPlannerTests)

#include "tst_segmentplanner.moc"