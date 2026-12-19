QT += core network testlib
QT -= gui

CONFIG += console c++11 testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = DownloadManagerTests

include(../Common/Common.pri)

INCLUDEPATH += ../ClientCommon

HEADERS += \
    ../ClientCommon/tcpclient.h \
    ../ClientCommon/segmentwriter.h \
    ../ClientCommon/segmentplanner.h \
    ../ClientCommon/downloadmanager.h

SOURCES += \
    tst_downloadmanager.cpp \
    ../ClientCommon/tcpclient.cpp \
    ../ClientCommon/segmentwriter.cpp \
    ../ClientCommon/segmentplanner.cpp \
    ../ClientCommon/downloadmanager.cpp