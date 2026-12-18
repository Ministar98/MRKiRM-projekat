#include "segmentplanner.h"
#include "constants.h"

bool SegmentPlanner::createPlan(
    quint64 fileSize,
    int requestedConnections,
    QVector<FileSegment>& segments
)
{
    segments.clear();

    if (requestedConnections < 1 ||
        requestedConnections > Constants::MAX_CONNECTIONS)
    {
        return false;
    }

    if (fileSize == 0)
    {
        return true;
    }

    const int connectionCount =
        static_cast<int>(
            qMin(
                fileSize,
                static_cast<quint64>(
                    requestedConnections
                )
            )
        );

    const quint64 baseLength =
        fileSize / connectionCount;

    const quint64 remainder =
        fileSize % connectionCount;

    quint64 currentOffset = 0;

    segments.reserve(connectionCount);

    for (int i = 0; i < connectionCount; i++)
    {
        FileSegment segment;

        segment.offset = currentOffset;

        segment.length =
            baseLength +
            (static_cast<quint64>(i) < remainder
                ? 1ULL
                : 0ULL);

        segments.append(segment);

        currentOffset += segment.length;
    }

    return true;
}