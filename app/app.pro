TEMPLATE = app
TARGET = harbour-reisplanner

CONFIG += sailfishapp c++11
QT += quick qml network

INCLUDEPATH += ../core
DEPENDPATH += ../core
LIBS += -L$$OUT_PWD/../core -lreisplannercore
PRE_TARGETDEPS += $$OUT_PWD/../core/libreisplannercore.a

SOURCES += src/main.cpp

DISTFILES += \
    qml/harbour-reisplanner.qml \
    qml/cover/CoverPage.qml \
    qml/pages/PlannerPage.qml \
    qml/pages/StationPickerPage.qml \
    qml/pages/StationInfoPage.qml \
    qml/pages/TripsPage.qml \
    qml/pages/TripDetailPage.qml \
    qml/pages/DeparturesPage.qml \
    qml/pages/DisruptionsPage.qml \
    qml/pages/SettingsPage.qml \
    harbour-reisplanner.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172
