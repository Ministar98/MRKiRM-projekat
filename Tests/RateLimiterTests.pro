QT += core testlib
QT -= gui

CONFIG += c++11 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = RateLimiterTests

INCLUDEPATH += ../Common ../Server

HEADERS += \
    ../Common/constants.h \
    ../Server/ratelimiter.h

SOURCES += \
    ../Server/ratelimiter.cpp \
    tst_ratelimiter.cpp