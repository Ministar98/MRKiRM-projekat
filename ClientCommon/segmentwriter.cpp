#include "segmentwriter.h"

SegmentWriter::SegmentWriter()
{
    m_file.setDirectWriteFallback(false);
}

SegmentWriter::~SegmentWriter()
{
    cancel();
}

bool SegmentWriter::open(
    const QString& filePath,
    quint64 expectedBytes
)
{
    if (m_file.isOpen())
    {
        m_error = "Output file is already open";
        return false;
    }

    m_error.clear();
    m_writtenBytes = 0;
    m_expectedBytes = 0;

    if (filePath.isEmpty())
    {
        m_error = "Invalid output file path";
        return false;
    }

    m_file.setFileName(filePath);

    if (!m_file.open(QIODevice::WriteOnly))
    {
        m_error = m_file.errorString();
        return false;
    }

    m_expectedBytes = expectedBytes;

    return true;
}

bool SegmentWriter::writeBlock(
    const QByteArray& data
)
{
    if (!m_file.isOpen())
    {
        m_error = "Output file is not open";
        return false;
    }

    if (data.isEmpty())
    {
        m_error = "Empty data block";
        cancel();
        return false;
    }

    const quint64 blockSize =
        static_cast<quint64>(data.size());

    if (m_writtenBytes > m_expectedBytes ||
        blockSize >
            m_expectedBytes - m_writtenBytes)
    {
        m_error =
            "Received data exceeds expected size";

        cancel();
        return false;
    }

    const qint64 written =
        m_file.write(data);

if (written != data.size() ||
    m_file.error() != QFileDevice::NoError)
{
    m_error = QString("File write failed: %1")
        .arg(m_file.errorString());

    cancel();
    return false;
}
    m_writtenBytes += blockSize;

    return true;
}

bool SegmentWriter::commit()
{
    if (!m_file.isOpen())
    {
        m_error = "Output file is not open";
        return false;
    }

    if (m_writtenBytes != m_expectedBytes)
    {
        m_error =
            "Written size does not match expected size";

        cancel();
        return false;
    }

    if (!m_file.commit())
    {
        m_error = m_file.errorString();
        return false;
    }

    return true;
}

void SegmentWriter::cancel()
{
    if (m_file.isOpen())
    {
        m_file.cancelWriting();

        // Discard the temporary file.
        m_file.commit();
    }
}

bool SegmentWriter::isOpen() const
{
    return m_file.isOpen();
}

quint64 SegmentWriter::writtenBytes() const
{
    return m_writtenBytes;
}

QString SegmentWriter::errorString() const
{
    return m_error;
}