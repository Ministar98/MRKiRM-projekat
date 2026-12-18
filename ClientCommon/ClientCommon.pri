INCLUDEPATH += $$PWD

QT += core network

HEADERS += \
    $$PWD/tcpclient.h \
    $$PWD/clientapplication.h \
    $$PWD/segmentwriter.h

SOURCES += \
    $$PWD/tcpclient.cpp \
    $$PWD/clientapplication.cpp \
    $$PWD/segmentwriter.cpp