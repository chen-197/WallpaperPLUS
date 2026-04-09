#include "plasmawallpapercontroller.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(plasmaWallpaperLog, "wallpaperplus.plasma")

namespace {
constexpr auto kWallpaperPluginId = "org.wallpaperplus";
constexpr auto kKWinFullscreenMonitorScriptId = "wallpaperplusfullscreenmonitor";

QByteArray readBundledResource(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    return file.readAll();
}
}

PlasmaWallpaperController::PlasmaWallpaperController(QObject *parent)
    : QObject(parent)
{
}

bool PlasmaWallpaperController::isPlasmaShellAvailable() const
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qCWarning(plasmaWallpaperLog) << "Session D-Bus is not available.";
        return false;
    }

    return bus.interface()
        && bus.interface()->isServiceRegistered(QStringLiteral("org.kde.plasmashell")).value();
}

bool PlasmaWallpaperController::activateWallpaperPlugin()
{
    if (!isPlasmaShellAvailable()) {
        return false;
    }

    const QString dataRoot = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (dataRoot.isEmpty()) {
        qCWarning(plasmaWallpaperLog) << "Cannot resolve KDE data/config paths for WallpaperPLUS plugin mode.";
        return false;
    }

    const QString pluginId = QString::fromUtf8(kWallpaperPluginId);
    const QString pluginRoot = dataRoot + QStringLiteral("/plasma/wallpapers/") + pluginId;
    const QString uiDir = pluginRoot + QStringLiteral("/contents/ui");
    QDir().mkpath(uiDir);

    QFile metadataFile(pluginRoot + QStringLiteral("/metadata.json"));
    if (!metadataFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qCWarning(plasmaWallpaperLog) << "Failed to write WallpaperPLUS wallpaper plugin metadata.";
        return false;
    }

    static const char metadata[] = R"JSON({
    "KPackageStructure": "Plasma/Wallpaper",
    "KPlugin": {
        "Id": "org.wallpaperplus",
        "Name": "WallpaperPLUS",
        "Description": "WallpaperPLUS wallpaper host",
        "Icon": "preferences-desktop-wallpaper",
        "License": "MIT"
    },
    "X-KDE-ParentApp": "org.kde.plasmashell"
})JSON";
    metadataFile.write(metadata);
    metadataFile.close();

    QFile mainQmlFile(uiDir + QStringLiteral("/main.qml"));
    if (!mainQmlFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qCWarning(plasmaWallpaperLog) << "Failed to write WallpaperPLUS wallpaper plugin main.qml.";
        return false;
    }

    const QByteArray bundledQml = readBundledResource(QStringLiteral(":/plasma/WallpaperPlusPlasmaMain.qml"));
    if (bundledQml.isEmpty()) {
        qCWarning(plasmaWallpaperLog) << "Failed to read WallpaperPLUS Plasma QML template.";
        return false;
    }
    mainQmlFile.write(bundledQml);
    mainQmlFile.close();

    return applyWallpaperPlugin(pluginId);
}

bool PlasmaWallpaperController::applyPluginConfig(const WallpaperConfig &config, bool recreateInstance)
{
    if (!isPlasmaShellAvailable()) {
        return false;
    }

    QDBusInterface shell(QStringLiteral("org.kde.plasmashell"),
                         QStringLiteral("/PlasmaShell"),
                         QStringLiteral("org.kde.PlasmaShell"),
                         QDBusConnection::sessionBus());
    if (!shell.isValid()) {
        return false;
    }

    auto jsString = [](const QString &value) {
        QString escaped = value;
        escaped.replace("\\", "\\\\");
        escaped.replace("\"", "\\\"");
        escaped.replace("\n", "\\n");
        escaped.replace("\r", "\\r");
        return QStringLiteral("\"%1\"").arg(escaped);
    };

    const QString script = QStringLiteral(R"JS(
const allDesktops = desktops();
for (const desktop of allDesktops) {
    if (desktop.wallpaperPlugin === "org.wallpaperplus") {
        if (%13) {
            desktop.wallpaperPlugin = "org.kde.image";
            desktop.reloadConfig();
            desktop.wallpaperPlugin = "org.wallpaperplus";
        }
        desktop.currentConfigGroup = ["Wallpaper", "org.wallpaperplus", "General"];
        desktop.writeConfig("MediaSource", %1);
        desktop.writeConfig("ProxyMediaSource", %2);
        desktop.writeConfig("PreferVideoProxy", %3);
        desktop.writeConfig("ContentMode", %4);
        desktop.writeConfig("FillMode", %5);
        desktop.writeConfig("AccentColor", %6);
        desktop.writeConfig("MotionIntensity", %7);
        desktop.writeConfig("OverlayOpacity", %8);
        desktop.writeConfig("ShowClock", %9);
        desktop.writeConfig("HwDecodePref", %10);
        desktop.writeConfig("ShowDebugOverlay", %11);
        desktop.writeConfig("ShowSystemStats", %12);
        desktop.reloadConfig();
    }
}
)JS")
        .arg(jsString(config.mediaSource),
             jsString(config.proxyMediaSource),
             config.preferVideoProxy ? QStringLiteral("true") : QStringLiteral("false"),
             jsString(config.contentMode),
             jsString(config.fillMode),
             jsString(config.accentColor),
             QString::number(config.motionIntensity),
             QString::number(config.overlayOpacity),
             config.showClock ? QStringLiteral("true") : QStringLiteral("false"),
             jsString(QString::fromUtf8(qgetenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES"))),
             config.showDebugOverlay ? QStringLiteral("true") : QStringLiteral("false"),
             config.showSystemStats ? QStringLiteral("true") : QStringLiteral("false"),
             recreateInstance ? QStringLiteral("true") : QStringLiteral("false"));

    QDBusReply<void> reply = shell.call(QStringLiteral("evaluateScript"), script);
    if (!reply.isValid()) {
        qCWarning(plasmaWallpaperLog) << "Failed to apply WallpaperPLUS plugin config:" << reply.error().message();
        return false;
    }

    return true;
}

bool PlasmaWallpaperController::applyPlaybackSuspended(bool suspended)
{
    if (!isPlasmaShellAvailable()) {
        return false;
    }

    QDBusInterface shell(QStringLiteral("org.kde.plasmashell"),
                         QStringLiteral("/PlasmaShell"),
                         QStringLiteral("org.kde.PlasmaShell"),
                         QDBusConnection::sessionBus());
    if (!shell.isValid()) {
        return false;
    }

    const QString script = QStringLiteral(R"JS(
const allDesktops = desktops();
for (const desktop of allDesktops) {
    if (desktop.wallpaperPlugin === "org.wallpaperplus") {
        desktop.currentConfigGroup = ["Wallpaper", "org.wallpaperplus", "General"];
        desktop.writeConfig("SuspendVideoPlayback", %1);
        desktop.reloadConfig();
    }
}
)JS").arg(suspended ? QStringLiteral("true") : QStringLiteral("false"));

    QDBusReply<void> reply = shell.call(QStringLiteral("evaluateScript"), script);
    if (!reply.isValid()) {
        qCWarning(plasmaWallpaperLog) << "Failed to apply WallpaperPLUS playback suspension:" << reply.error().message();
        return false;
    }

    return true;
}

bool PlasmaWallpaperController::applySystemStats(const SystemStatsSnapshot &stats)
{
    if (!isPlasmaShellAvailable()) {
        return false;
    }

    QDBusInterface shell(QStringLiteral("org.kde.plasmashell"),
                         QStringLiteral("/PlasmaShell"),
                         QStringLiteral("org.kde.PlasmaShell"),
                         QDBusConnection::sessionBus());
    if (!shell.isValid()) {
        return false;
    }

    auto jsString = [](const QString &value) {
        QString escaped = value;
        escaped.replace("\\", "\\\\");
        escaped.replace("\"", "\\\"");
        escaped.replace("\n", "\\n");
        escaped.replace("\r", "\\r");
        return QStringLiteral("\"%1\"").arg(escaped);
    };

    const QString script = QStringLiteral(R"JS(
const allDesktops = desktops();
for (const desktop of allDesktops) {
    if (desktop.wallpaperPlugin === "org.wallpaperplus") {
        desktop.currentConfigGroup = ["Wallpaper", "org.wallpaperplus", "General"];
        desktop.writeConfig("CpuStat", %1);
        desktop.writeConfig("GpuStat", %2);
        desktop.writeConfig("RamStat", %3);
        desktop.writeConfig("DiskStat", %4);
        desktop.reloadConfig();
    }
}
)JS")
        .arg(jsString(stats.cpuText),
             jsString(stats.gpuText),
             jsString(stats.ramText),
             jsString(stats.diskText));

    QDBusReply<void> reply = shell.call(QStringLiteral("evaluateScript"), script);
    if (!reply.isValid()) {
        qCWarning(plasmaWallpaperLog) << "Failed to apply WallpaperPLUS system stats:" << reply.error().message();
        return false;
    }

    return true;
}

bool PlasmaWallpaperController::ensureKWinFullscreenMonitorScript()
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return false;
    }

    const QString dataRoot = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (dataRoot.isEmpty()) {
        qCWarning(plasmaWallpaperLog) << "Cannot resolve KWin script install path.";
        return false;
    }

    const QString scriptId = QString::fromUtf8(kKWinFullscreenMonitorScriptId);
    const QString scriptRoot = dataRoot + QStringLiteral("/kwin/scripts/") + scriptId;
    const QString codeDir = scriptRoot + QStringLiteral("/contents/code");
    QDir().mkpath(codeDir);

    const QString metadataTarget = scriptRoot + QStringLiteral("/metadata.json");
    const QString mainTarget = codeDir + QStringLiteral("/main.js");

    auto copyBundledResource = [](const QString &sourcePath, const QString &targetPath) {
        const QByteArray contents = readBundledResource(sourcePath);
        if (contents.isEmpty()) {
            return false;
        }

        QFile targetFile(targetPath);
        if (!targetFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return false;
        }

        targetFile.write(contents);
        return true;
    };

    if (!copyBundledResource(QStringLiteral(":/kwin/wallpaperplusfullscreenmonitor/metadata.json"),
                             metadataTarget)) {
        qCWarning(plasmaWallpaperLog) << "Failed to install WallpaperPLUS KWin fullscreen monitor script files.";
        return false;
    }

    QByteArray mainScriptBytes = readBundledResource(QStringLiteral(":/kwin/wallpaperplusfullscreenmonitor/main.js"));
    if (mainScriptBytes.isEmpty()) {
        qCWarning(plasmaWallpaperLog) << "Failed to read WallpaperPLUS KWin fullscreen monitor script template.";
        return false;
    }

    QString mainScript = QString::fromUtf8(mainScriptBytes);
    mainScript.replace(QStringLiteral("readConfig(\"IgnoredPid\", 0)"),
                       QString::number(QCoreApplication::applicationPid()));

    QFile mainTargetFile(mainTarget);
    if (!mainTargetFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qCWarning(plasmaWallpaperLog) << "Failed to write WallpaperPLUS KWin fullscreen monitor script.";
        return false;
    }
    mainTargetFile.write(mainScript.toUtf8());

    QDBusInterface plugins(QStringLiteral("org.kde.KWin"),
                           QStringLiteral("/Plugins"),
                           QStringLiteral("org.kde.KWin.Plugins"),
                           bus);
    if (!plugins.isValid()) {
        qCWarning(plasmaWallpaperLog) << "KWin plugin D-Bus interface is not valid.";
        return false;
    }

    plugins.call(QStringLiteral("UnloadPlugin"), scriptId);
    QDBusReply<bool> reply = plugins.call(QStringLiteral("LoadPlugin"), scriptId);
    if (!reply.isValid() || !reply.value()) {
        qCWarning(plasmaWallpaperLog) << "Failed to load WallpaperPLUS KWin fullscreen monitor script:"
                                      << (reply.isValid() ? QStringLiteral("LoadPlugin returned false")
                                                          : reply.error().message());
        return false;
    }

    return true;
}

bool PlasmaWallpaperController::applyWallpaperPlugin(const QString &pluginId)
{
    if (pluginId.isEmpty()) {
        return false;
    }

    QDBusInterface shell(QStringLiteral("org.kde.plasmashell"),
                         QStringLiteral("/PlasmaShell"),
                         QStringLiteral("org.kde.PlasmaShell"),
                         QDBusConnection::sessionBus());
    if (!shell.isValid()) {
        qCWarning(plasmaWallpaperLog) << "PlasmaShell D-Bus interface is not valid.";
        return false;
    }

    const QString script = QStringLiteral(R"JS(
const allDesktops = desktops();
for (const desktop of allDesktops) {
    desktop.wallpaperPlugin = "%1";
    desktop.reloadConfig();
}
)JS").arg(pluginId);

    QDBusReply<void> reply = shell.call(QStringLiteral("evaluateScript"), script);
    if (!reply.isValid()) {
        qCWarning(plasmaWallpaperLog) << "Failed to activate WallpaperPLUS wallpaper plugin:" << reply.error().message();
        return false;
    }

    return true;
}
