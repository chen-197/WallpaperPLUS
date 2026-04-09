#pragma once

#include <QJsonObject>
#include <QString>

class WallpaperConfig
{
public:
    QString mediaSource;
    QString proxyMediaSource;
    QString contentMode = QStringLiteral("hybrid");
    QString fillMode = QStringLiteral("crop");
    QString accentColor = QStringLiteral("#38bdf8");
    int motionIntensity = 60;
    int overlayOpacity = 35;
    bool showClock = true;
    bool showDebugOverlay = false;
    bool showSystemStats = false;
    bool preferVideoProxy = true;

    static WallpaperConfig fromJson(const QJsonObject &object);
    QJsonObject toJson() const;
    QString effectiveMediaSource() const;
    bool operator==(const WallpaperConfig &other) const;
    bool operator!=(const WallpaperConfig &other) const;
    bool requiresWallpaperRecreationComparedTo(const WallpaperConfig &other) const;
};
