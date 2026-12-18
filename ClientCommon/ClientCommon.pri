INCLUDEPATH += $$PWD

QT += core network

HEADERS += \
    $$PWD/tcpclient.h \
    $$PWD/clientapplication.h \
    $$PWD/segmentwriter.h \
    $$PWD/segmentplanner.h \
    $$PWD/downloadmanager.h

SOURCES += \
    $$PWD/tcpclient.cpp \
    $$PWD/clientapplication.cpp \
    $$PWD/segmentwriter.cpp \
    $$PWD/segmentplanner.cpp \
    $$PWD/downloadmanager.cpp