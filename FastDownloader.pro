TEMPLATE = subdirs

SUBDIRS += \
    IPv4Client \
    IPv6Client \
    Server \
    CipherTests \
    ProtocolTests \
    FileManagerTests

CipherTests.file = Tests/CipherTests.pro

ProtocolTests.file = Tests/ProtocolTests.pro
ProtocolTests.depends = CipherTests

FileManagerTests.file = Tests/FileManagerTests.pro
FileManagerTests.depends = ProtocolTests