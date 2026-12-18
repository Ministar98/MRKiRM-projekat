QT += core network
QT -= gui

CONFIG += c++11 console
CONFIG -= app_bundle

TEMPLATE = app
TARGET = IPv4Client

include(../Common/Common.pri)

SOURCES += main.cpp