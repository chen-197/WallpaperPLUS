#pragma once

#include "shared/wallpaperconfig.h"
#include "shared/systemstatscollector.h"

#include <QObject>
#include <memory>

class WallpaperBackend;
class FullscreenMonitorBridge;
class PlasmaWallpaperController;
class QTimer;

class AppController : public QObject
{
    Q_OBJECT

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    bool start();
    void applyConfig(const WallpaperConfig &config);
    WallpaperConfig config() const;

private:
    void prepareDesktopEnvironment();
    bool tryStartPlasmaPluginMode();
    void attemptPlasmaRecovery();
    void schedulePlasmaRecovery();
    void setupKdeFullscreenMonitor();
    void applyVideoPlaybackSuspension();
    void updateSystemStatsPublishing();
    WallpaperConfig m_config;
    std::unique_ptr<FullscreenMonitorBridge> m_fullscreenMonitorBridge;
    std::unique_ptr<PlasmaWallpaperController> m_plasmaWallpaperController;
    std::unique_ptr<SystemStatsCollector> m_systemStatsCollector;
    SystemStatsSnapshot m_lastPublishedStats;
    QTimer *m_statsTimer = nullptr;
    QTimer *m_plasmaRetryTimer = nullptr;
    bool m_fullscreenApplicationActive = false;
    bool m_usesPlasmaPlugin = false;
};
