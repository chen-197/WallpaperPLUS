#pragma once

#include "wallpaperconfig.h"

class ConfigStore
{
public:
    WallpaperConfig load() const;
    bool save(const WallpaperConfig &config) const;

    static QString configFilePath();
};
