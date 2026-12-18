QT += core testlib
QT -= gui

CONFIG += c++11 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = CipherTests

include(../Common/Common.pri)

SOURCES += tst_homophoniccipher.cpp