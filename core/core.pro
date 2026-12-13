TEMPLATE = lib
TARGET = reisplannercore
CONFIG += staticlib c++11
QT = core network

DEFINES += QT_DEPRECATED_WARNINGS QT_NO_CAST_FROM_ASCII

HEADERS += \
    nstypes.h \
    icswriter.h \
    nsparser.h \
    nsclient.h \
    nsmodels.h \
    planner.h

SOURCES += \
    icswriter.cpp \
    nsparser.cpp \
    nsclient.cpp \
    nsmodels.cpp \
    planner.cpp
