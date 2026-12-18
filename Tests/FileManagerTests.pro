QT += core testlib
QT -= gui

CONFIG += c++11 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = FileManagerTests

include(../Common/Common.pri)

INCLUDEPATH += ../Server

HEADERS += \
    ../Server/filemanager.h

SOURCES += \
    ../Server/filemanager.cpp \
    tst_filemanager.cpp