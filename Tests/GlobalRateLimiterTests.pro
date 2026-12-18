QT += core testlib
QT -= gui

CONFIG += c++11 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = GlobalRateLimiterTests

INCLUDEPATH += ../Common ../Server

HEADERS += \
    ../Common/constants.h \
    ../Server/ratelimiter.h \
    ../Server/globalratelimiter.h

SOURCES += \
    ../Server/ratelimiter.cpp \
    ../Server/globalratelimiter.cpp \
    tst_globalratelimiter.cpp