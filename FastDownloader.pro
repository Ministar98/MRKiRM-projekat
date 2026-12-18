TEMPLATE = subdirs

SUBDIRS += \
    IPv4Client \
    IPv6Client \
    Server \
    CipherTests \
    ProtocolTests

CipherTests.file = Tests/CipherTests.pro

ProtocolTests.file = Tests/ProtocolTests.pro

ProtocolTests.depends = CipherTests