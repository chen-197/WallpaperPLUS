QT += core gui widgets network

CONFIG += c++20
CONFIG -= app_bundle

TARGET = wallpaperplus-config
TEMPLATE = app
DESTDIR = bin
OBJECTS_DIR = build/wallpaperplus-config/obj
MOC_DIR = build/wallpaperplus-config/moc
RCC_DIR = build/wallpaperplus-config/rcc
UI_DIR = build/wallpaperplus-config/ui

SOURCES += \
    src/frontend/main.cpp \
    src/frontend/configwindow.cpp \
    src/shared/configstore.cpp \
    src/shared/hwdecodeconfig.cpp \
    src/shared/wallpaperconfig.cpp

HEADERS += \
    src/frontend/configwindow.h \
    src/shared/configstore.h \
    src/shared/hwdecodeconfig.h \
    src/shared/ipcprotocol.h \
    src/shared/wallpaperconfig.h
