QT += core gui widgets serialport

CONFIG += c++11
TEMPLATE = app
TARGET = QtSerialSender

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    serialworker.cpp

HEADERS += \
    mainwindow.h \
    serialworker.h

FORMS += \
    mainwindow.ui

