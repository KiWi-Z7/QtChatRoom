QT += core gui widgets network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = Server
TEMPLATE = app

CONFIG += c++11

SOURCES += \
    main.cpp \
    serverwindow.cpp \
    clienttask.cpp

HEADERS += \
    serverwindow.h \
    clienttask.h

FORMS += \
    serverwindow.ui
