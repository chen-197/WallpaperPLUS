TEMPLATE = subdirs

SUBDIRS += \
    wallpaperplusd \
    wallpaperplus-config

wallpaperplusd.file = wallpaperplusd.pro
wallpaperplus-config.file = wallpaperplus-config.pro
wallpaperplus-config.depends = wallpaperplusd
