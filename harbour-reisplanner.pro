TEMPLATE = subdirs

# core/ always; the Silica app only in the Sailfish SDK (CONFIG+=sailfish_build),
# the Qt Test suite only on the desktop.
SUBDIRS = core

CONFIG(sailfish_build) {
    SUBDIRS += app
    app.depends = core
} else {
    SUBDIRS += tests
    tests.depends = core
}

OTHER_FILES += \
    rpm/harbour-reisplanner.spec \
    README.md
