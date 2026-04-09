#include "wallpaperconfig.h"

WallpaperConfig WallpaperConfig::fromJson(const QJsonObject &object)
{
    WallpaperConfig config;
    config.mediaSource = object.value(QStringLiteral("mediaSource")).toString();
    config.proxyMediaSource = object.value(QStringLiteral("proxyMediaSource")).toString();
    config.contentMode = object.value(QStringLiteral("contentMode")).toString(config.contentMode);
    config.fillMode = object.value(QStringLiteral("fillMode")).toString(config.fillMode);
    config.accentColor = object.value(QStringLiteral("accentColor")).toString(config.accentColor);
    config.motionIntensity = object.value(QStringLiteral("motionIntensity")).toInt(config.motionIntensity);
    config.overlayOpacity = object.value(QStringLiteral("overlayOpacity")).toInt(config.overlayOpacity);
    config.showClock = object.value(QStringLiteral("showClock")).toBool(config.showClock);
    config.showDebugOverlay = object.value(QStringLiteral("showDebugOverlay")).toBool(config.showDebugOverlay);
    config.showSystemStats = object.value(QStringLiteral("showSystemStats")).toBool(config.showSystemStats);
    config.preferVideoProxy = object.value(QStringLiteral("preferVideoProxy")).toBool(config.preferVideoProxy);
    return config;
}

QJsonObject WallpaperConfig::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("mediaSource"), mediaSource);
    object.insert(QStringLiteral("proxyMediaSource"), proxyMediaSource);
    object.insert(QStringLiteral("contentMode"), contentMode);
    object.insert(QStringLiteral("fillMode"), fillMode);
    object.insert(QStringLiteral("accentColor"), accentColor);
    object.insert(QStringLiteral("motionIntensity"), motionIntensity);
    object.insert(QStringLiteral("overlayOpacity"), overlayOpacity);
    object.insert(QStringLiteral("showClock"), showClock);
    object.insert(QStringLiteral("showDebugOverlay"), showDebugOverlay);
    object.insert(QStringLiteral("showSystemStats"), showSystemStats);
    object.insert(QStringLiteral("preferVideoProxy"), preferVideoProxy);
    return object;
}

QString WallpaperConfig::effectiveMediaSource() const
{
    if (preferVideoProxy && !proxyMediaSource.trimmed().isEmpty()) {
        return proxyMediaSource;
    }

    return mediaSource;
}

bool WallpaperConfig::operator==(const WallpaperConfig &other) const
{
    return mediaSource == other.mediaSource
        && proxyMediaSource == other.proxyMediaSource
        && contentMode == other.contentMode
        && fillMode == other.fillMode
        && accentColor == other.accentColor
        && motionIntensity == other.motionIntensity
        && overlayOpacity == other.overlayOpacity
        && showClock == other.showClock
        && showDebugOverlay == other.showDebugOverlay
        && showSystemStats == other.showSystemStats
        && preferVideoProxy == other.preferVideoProxy;
}

bool WallpaperConfig::operator!=(const WallpaperConfig &other) const
{
    return !(*this == other);
}

bool WallpaperConfig::requiresWallpaperRecreationComparedTo(const WallpaperConfig &other) const
{
    return effectiveMediaSource() != other.effectiveMediaSource();
}
