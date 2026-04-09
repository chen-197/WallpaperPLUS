QT += core gui quick qml multimedia network dbus

CONFIG += c++20 console
CONFIG -= app_bundle
CONFIG += link_pkgconfig

TARGET = wallpaperplusd
TEMPLATE = app
DESTDIR = bin
OBJECTS_DIR = build/wallpaperplusd/obj
MOC_DIR = build/wallpaperplusd/moc
RCC_DIR = build/wallpaperplusd/rcc
UI_DIR = build/wallpaperplusd/ui

SOURCES += \
    src/backend/main.cpp \
    src/backend/wallpaperservice.cpp \
    src/appcontroller.cpp \
    src/shared/configstore.cpp \
    src/shared/hwdecodeconfig.cpp \
    src/shared/systemstatscollector.cpp \
    src/shared/wallpaperconfig.cpp \
    src/platform/plasmawallpapercontroller.cpp

HEADERS += \
    src/backend/wallpaperservice.h \
    src/appcontroller.h \
    src/shared/configstore.h \
    src/shared/hwdecodeconfig.h \
    src/shared/ipcprotocol.h \
    src/shared/systemstatscollector.h \
    src/shared/wallpaperconfig.h \
    src/platform/fullscreenmonitorbridge.h \
    src/platform/plasmawallpapercontroller.h

RESOURCES += resources/resources.qrc
PKGCONFIG += KF6WindowSystem
