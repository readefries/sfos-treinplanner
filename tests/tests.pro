TEMPLATE = app
TARGET = tst_reisplanner
CONFIG += testcase c++11 console
CONFIG -= app_bundle
QT = core network testlib

INCLUDEPATH += ../core
LIBS += -L$$OUT_PWD/../core -lreisplannercore
PRE_TARGETDEPS += $$OUT_PWD/../core/libreisplannercore.a

DEFINES += SAMPLE_DATA_DIR=\\\"$$PWD/../sample_data\\\"

HEADERS += fakeserver.h
SOURCES += fakeserver.cpp tst_reisplanner.cpp
