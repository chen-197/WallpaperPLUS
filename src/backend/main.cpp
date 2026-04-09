#include "wallpaperservice.h"
#include "../shared/hwdecodeconfig.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QDebug>

int main(int argc, char *argv[])
{
    HwDecodeConfig::applyUnifiedGpuEnvironment();
    HwDecodeConfig::applyPreferredDecodingHwDeviceTypes();
    qInfo().noquote() << "WallpaperPLUS GPU target:"
                      << HwDecodeConfig::gpuTargetSummary();
    qInfo().noquote() << "QT_FFMPEG_DECODING_HW_DEVICE_TYPES="
                      << qgetenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES");
    qInfo().noquote() << "__NV_PRIME_RENDER_OFFLOAD="
                      << qgetenv("__NV_PRIME_RENDER_OFFLOAD");
    qInfo().noquote() << "__GLX_VENDOR_LIBRARY_NAME="
                      << qgetenv("__GLX_VENDOR_LIBRARY_NAME");
    qInfo().noquote() << "DRI_PRIME="
                      << qgetenv("DRI_PRIME");

    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("wallpaperplusd"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.2.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Wallpaper PLUS wallpaper backend daemon"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption disableVideoOption(
        QStringLiteral("disable-video"),
        QStringLiteral("Disable video playback and keep only non-video scene rendering."));
    QCommandLineOption disableAnimationsOption(
        QStringLiteral("disable-animations"),
        QStringLiteral("Disable QML animations to isolate continuous scene redraw."));
    QCommandLineOption solidBackgroundOption(
        QStringLiteral("solid-background"),
        QStringLiteral("Force a solid background and bypass video/image rendering."));
    QCommandLineOption solidColorOption(
        QStringLiteral("solid-color"),
        QStringLiteral("Solid background color used with --solid-background."),
        QStringLiteral("color"),
        QStringLiteral("#09111f"));

    parser.addOption(disableVideoOption);
    parser.addOption(disableAnimationsOption);
    parser.addOption(solidBackgroundOption);
    parser.addOption(solidColorOption);
    parser.process(app);

    if (parser.isSet(disableVideoOption)) {
        qputenv("WALLPAPERPLUS_DIAG_DISABLE_VIDEO", "1");
    }

    if (parser.isSet(disableAnimationsOption)) {
        qputenv("WALLPAPERPLUS_DIAG_DISABLE_ANIMATIONS", "1");
    }

    if (parser.isSet(solidBackgroundOption)) {
        qputenv("WALLPAPERPLUS_DIAG_SOLID_BACKGROUND", "1");
    }

    qputenv("WALLPAPERPLUS_DIAG_SOLID_COLOR", parser.value(solidColorOption).toUtf8());

    qInfo().noquote() << "WallpaperPLUS diagnostics:"
                      << "disableVideo=" << (qEnvironmentVariableIntValue("WALLPAPERPLUS_DIAG_DISABLE_VIDEO") > 0)
                      << "disableAnimations=" << (qEnvironmentVariableIntValue("WALLPAPERPLUS_DIAG_DISABLE_ANIMATIONS") > 0)
                      << "solidBackground=" << (qEnvironmentVariableIntValue("WALLPAPERPLUS_DIAG_SOLID_BACKGROUND") > 0)
                      << "solidColor=" << qEnvironmentVariable("WALLPAPERPLUS_DIAG_SOLID_COLOR");

    WallpaperService service;
    if (!service.start()) {
        return 1;
    }

    return app.exec();
}
