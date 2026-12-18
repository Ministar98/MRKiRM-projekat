QT += core testlib
QT -= gui

CONFIG += c++11 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = ProtocolTests

include(../Common/Common.pri)

SOURCES += tst_protocol.cpp