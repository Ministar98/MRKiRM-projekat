TEMPLATE = subdirs

SUBDIRS += \
    IPv4Client \
    IPv6Client \
    Server \
    CipherTests \
    ProtocolTests \
    FileManagerTests \
    SegmentPlannerTests \
    RateLimiterTests \
    GlobalRateLimiterTests \
    SegmentWriterTests \
    DownloadManagerTests

CipherTests.file = Tests/CipherTests.pro

ProtocolTests.file = Tests/ProtocolTests.pro
ProtocolTests.depends = CipherTests

FileManagerTests.file = Tests/FileManagerTests.pro
FileManagerTests.depends = ProtocolTests

SegmentPlannerTests.file = Tests/SegmentPlannerTests.pro
SegmentPlannerTests.depends = FileManagerTests

RateLimiterTests.file = Tests/RateLimiterTests.pro
RateLimiterTests.depends = SegmentPlannerTests

GlobalRateLimiterTests.file = Tests/GlobalRateLimiterTests.pro
GlobalRateLimiterTests.depends = RateLimiterTests

SegmentWriterTests.file = Tests/SegmentWriterTests.pro
SegmentWriterTests.depends = GlobalRateLimiterTests

DownloadManagerTests.file = Tests/DownloadManagerTests.pro
DownloadManagerTests.depends = SegmentWriterTests