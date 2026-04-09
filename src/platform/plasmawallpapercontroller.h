#pragma once

#include "../shared/systemstatscollector.h"
#include "../shared/wallpaperconfig.h"

#include <QObject>
#include <QString>

class PlasmaWallpaperController : public QObject
{
    Q_OBJECT

public:
    explicit PlasmaWallpaperController(QObject *parent = nullptr);

    bool activateWallpaperPlugin();
    bool applyPluginConfig(const WallpaperConfig &config, bool recreateInstance = false);
    bool applyPlaybackSuspended(bool suspended);
    bool applySystemStats(const SystemStatsSnapshot &stats);
    bool ensureKWinFullscreenMonitorScript();

private:
    bool applyWallpaperPlugin(const QString &pluginId);
    bool isPlasmaShellAvailable() const;
};
