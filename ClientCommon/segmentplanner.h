#ifndef SEGMENTPLANNER_H
#define SEGMENTPLANNER_H

#include <QVector>
#include <QtGlobal>

struct FileSegment
{
    quint64 offset = 0;
    quint64 length = 0;
};

class SegmentPlanner
{
public:
    static bool createPlan(
        quint64 fileSize,
        int requestedConnections,
        QVector<FileSegment>& segments
    );
};

#endif // SEGMENTPLANNER_H