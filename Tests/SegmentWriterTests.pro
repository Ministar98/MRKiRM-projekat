QT += core testlib
QT -= gui

CONFIG += console c++11 testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = SegmentWriterTests

INCLUDEPATH += ../ClientCommon

HEADERS += \
    ../ClientCommon/segmentwriter.h

SOURCES += \
    tst_segmentwriter.cpp \
    ../ClientCommon/segmentwriter.cpp