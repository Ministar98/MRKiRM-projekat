QT += core network
QT -= gui

CONFIG += c++11 console
CONFIG -= app_bundle

TEMPLATE = app
TARGET = Server

include(../Common/Common.pri)

HEADERS += \
    connectionmanager.h \
    clienthandler.h \
    filemanager.h \
    ratelimiter.h \
    globalratelimiter.h

SOURCES += \
    main.cpp \
    connectionmanager.cpp \
    clienthandler.cpp \
    filemanager.cpp \
    ratelimiter.cpp \
    globalratelimiter.cpp