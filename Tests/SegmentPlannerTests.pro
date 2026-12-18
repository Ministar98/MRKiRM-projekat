QT += core testlib
QT -= gui

CONFIG += c++11 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = SegmentPlannerTests

INCLUDEPATH += ../Common
INCLUDEPATH += ../ClientCommon

HEADERS += \
    ../Common/constants.h \
    ../ClientCommon/segmentplanner.h

SOURCES += \
    ../ClientCommon/segmentplanner.cpp \
    tst_segmentplanner.cpp