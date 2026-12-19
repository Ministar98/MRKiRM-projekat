QT += core network gui widgets

CONFIG += c++11 console
CONFIG -= app_bundle

TEMPLATE = app
TARGET = IPv6Client

include(../Common/Common.pri)
include(../ClientCommon/ClientCommon.pri)

SOURCES += main.cpp