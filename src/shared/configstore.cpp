#include "configstore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStandardPaths>

WallpaperConfig ConfigStore::load() const
{
    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        return {};
    }

    return WallpaperConfig::fromJson(document.object());
}

bool ConfigStore::save(const WallpaperConfig &config) const
{
    const QString path = configFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }

    const QJsonDocument document(config.toJson());
    file.write(document.toJson(QJsonDocument::Indented));
    return file.error() == QFile::NoError;
}

QString ConfigStore::configFilePath()
{
    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return baseDir + QStringLiteral("/wallpaperplus.json");
}
