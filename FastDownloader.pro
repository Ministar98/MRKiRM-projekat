TEMPLATE = subdirs

SUBDIRS += \
    IPv4Client \
    IPv6Client \
    Server \
    CipherTests

CipherTests.file = Tests/CipherTests.pro