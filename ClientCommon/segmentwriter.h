#ifndef SEGMENTWRITER_H
#define SEGMENTWRITER_H

#include <QSaveFile>
#include <QByteArray>
#include <QString>
#include <QtGlobal>

class SegmentWriter
{
public:
    SegmentWriter();

    ~SegmentWriter();

    bool open(
        const QString& filePath,
        quint64 expectedBytes
    );

    bool writeBlock(
        const QByteArray& data
    );

    bool commit();

    void cancel();

    bool isOpen() const;

    quint64 writtenBytes() const;

    QString errorString() const;

private:
    QSaveFile m_file;

    quint64 m_expectedBytes = 0;
    quint64 m_writtenBytes = 0;

    QString m_error;
};

#endif // SEGMENTWRITER_H