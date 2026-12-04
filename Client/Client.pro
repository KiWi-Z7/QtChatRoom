QT += core gui widgets

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = Client
TEMPLATE = app

CONFIG += c++11

SOURCES += \
    clientwindow.cpp \
    main.cpp

HEADERS += \
    clientwindow.h

FORMS += \
    clientwindow.ui
