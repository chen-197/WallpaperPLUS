#include "appcontroller.h"

#include "platform/fullscreenmonitorbridge.h"
#include "platform/plasmawallpapercontroller.h"
#include "shared/systemstatscollector.h"

#include <QLoggingCategory>
#include <QTimer>

Q_LOGGING_CATEGORY(appLog, "wallpaperplus")

namespace {
bool isKdeSession()
{
    const QString currentDesktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    const QString desktopSession = qEnvironmentVariable("DESKTOP_SESSION").toLower();
    const bool kdeFullSession = qEnvironmentVariableIntValue("KDE_FULL_SESSION") > 0;

    return kdeFullSession
        || currentDesktop.contains(QStringLiteral("kde"))
        || currentDesktop.contains(QStringLiteral("plasma"))
        || desktopSession.contains(QStringLiteral("kde"))
        || desktopSession.contains(QStringLiteral("plasma"));
}
}

AppController::AppController(QObject *parent)
    : QObject(parent)
{
}

AppController::~AppController() = default;

bool AppController::start()
{
    prepareDesktopEnvironment();

    if (!isKdeSession()) {
        qCritical(appLog) << "Wallpaper PLUS currently supports KDE Plasma only.";
        return false;
    }

    if (!m_plasmaRetryTimer) {
        m_plasmaRetryTimer = new QTimer(this);
        m_plasmaRetryTimer->setInterval(2000);
        connect(m_plasmaRetryTimer, &QTimer::timeout, this, &AppController::attemptPlasmaRecovery);
    }

    attemptPlasmaRecovery();
    return true;
}

void AppController::applyConfig(const WallpaperConfig &config)
{
    const WallpaperConfig previousConfig = m_config;
    m_config = config;

    if (m_usesPlasmaPlugin && m_plasmaWallpaperController) {
        m_plasmaWallpaperController->applyPluginConfig(
            m_config,
            m_config.requiresWallpaperRecreationComparedTo(previousConfig));
        updateSystemStatsPublishing();
    } else {
        attemptPlasmaRecovery();
    }

    applyVideoPlaybackSuspension();
}

WallpaperConfig AppController::config() const
{
    return m_config;
}

void AppController::prepareDesktopEnvironment()
{
    if (!isKdeSession()) {
        return;
    }

    if (qEnvironmentVariableIntValue("WALLPAPERPLUS_DISABLE_PLASMA_SUPPRESSION") > 0) {
        qInfo(appLog) << "Skipping Plasma wallpaper suppression due to WALLPAPERPLUS_DISABLE_PLASMA_SUPPRESSION.";
        return;
    }

    if (!m_plasmaWallpaperController) {
        m_plasmaWallpaperController = std::make_unique<PlasmaWallpaperController>();
    }
}

bool AppController::tryStartPlasmaPluginMode()
{
    if (!isKdeSession()) {
        return false;
    }

    if (!m_plasmaWallpaperController) {
        m_plasmaWallpaperController = std::make_unique<PlasmaWallpaperController>();
    }

    return m_plasmaWallpaperController->activateWallpaperPlugin();
}

void AppController::attemptPlasmaRecovery()
{
    if (!isKdeSession()) {
        return;
    }

    if (!m_plasmaWallpaperController) {
        m_plasmaWallpaperController = std::make_unique<PlasmaWallpaperController>();
    }

    if (!tryStartPlasmaPluginMode()) {
        schedulePlasmaRecovery();
        return;
    }

    m_usesPlasmaPlugin = true;
    setupKdeFullscreenMonitor();
    m_plasmaWallpaperController->applyPluginConfig(m_config);
    m_plasmaWallpaperController->applyPlaybackSuspended(m_fullscreenApplicationActive);
    updateSystemStatsPublishing();

    if (m_plasmaRetryTimer && m_plasmaRetryTimer->isActive()) {
        m_plasmaRetryTimer->stop();
    }

    qInfo(appLog) << "Wallpaper PLUS is active in Plasma wallpaper-plugin mode.";
}

void AppController::schedulePlasmaRecovery()
{
    if (!m_plasmaRetryTimer) {
        return;
    }

    if (!m_plasmaRetryTimer->isActive()) {
        qCWarning(appLog) << "Plasma wallpaper plugin is not ready yet; will retry activation.";
        m_plasmaRetryTimer->start();
    }
}

void AppController::setupKdeFullscreenMonitor()
{
    if (!isKdeSession()) {
        return;
    }

    if (!m_plasmaWallpaperController) {
        m_plasmaWallpaperController = std::make_unique<PlasmaWallpaperController>();
    }

    if (!m_fullscreenMonitorBridge) {
        m_fullscreenMonitorBridge = std::make_unique<FullscreenMonitorBridge>();
        connect(m_fullscreenMonitorBridge.get(),
                &FullscreenMonitorBridge::fullscreenActiveChanged,
                this,
                [this](bool active) {
                    if (m_fullscreenApplicationActive == active) {
                        return;
                    }

                    m_fullscreenApplicationActive = active;
                    applyVideoPlaybackSuspension();
                });
    }

    if (!m_fullscreenMonitorBridge->registerOnSessionBus()) {
        qCWarning(appLog) << "Failed to register WallpaperPLUS fullscreen monitor D-Bus service.";
        return;
    }

    if (!m_plasmaWallpaperController->ensureKWinFullscreenMonitorScript()) {
        qCWarning(appLog) << "Failed to install or load KWin fullscreen monitor script.";
    }
}

void AppController::applyVideoPlaybackSuspension()
{
    if (m_usesPlasmaPlugin && m_plasmaWallpaperController) {
        m_plasmaWallpaperController->applyPlaybackSuspended(m_fullscreenApplicationActive);
    }
}

void AppController::updateSystemStatsPublishing()
{
    if (!m_usesPlasmaPlugin || !m_plasmaWallpaperController) {
        return;
    }

    if (!m_statsTimer) {
        m_statsTimer = new QTimer(this);
        m_statsTimer->setInterval(5000);
        connect(m_statsTimer, &QTimer::timeout, this, [this]() {
            if (!m_systemStatsCollector || !m_plasmaWallpaperController || !m_config.showSystemStats) {
                return;
            }

            const SystemStatsSnapshot snapshot = m_systemStatsCollector->sample();
            if (snapshot == m_lastPublishedStats) {
                return;
            }

            m_lastPublishedStats = snapshot;
            m_plasmaWallpaperController->applySystemStats(snapshot);
        });
    }

    if (m_config.showSystemStats) {
        if (!m_systemStatsCollector) {
            m_systemStatsCollector = std::make_unique<SystemStatsCollector>();
        }
        const SystemStatsSnapshot snapshot = m_systemStatsCollector->sample();
        m_lastPublishedStats = snapshot;
        m_plasmaWallpaperController->applySystemStats(snapshot);
        if (!m_statsTimer->isActive()) {
            m_statsTimer->start();
        }
        return;
    }

    if (m_statsTimer->isActive()) {
        m_statsTimer->stop();
    }
    m_lastPublishedStats = {};
}
