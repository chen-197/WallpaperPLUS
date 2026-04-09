#include "hwdecodeconfig.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QProcessEnvironment>
#include <QStringList>

namespace {
QString readTrimmedFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    return QString::fromUtf8(file.readAll()).trimmed();
}

QString normalizeVendorName(const QString &value)
{
    const QString lower = value.trimmed().toLower();
    if (lower.isEmpty()) {
        return {};
    }

    if (lower.contains(QStringLiteral("nvidia")) || lower == QStringLiteral("0x10de")) {
        return QStringLiteral("nvidia");
    }

    if (lower.contains(QStringLiteral("intel"))
        || lower.contains(QStringLiteral("i915"))
        || lower.contains(QStringLiteral("xe"))
        || lower == QStringLiteral("0x8086")) {
        return QStringLiteral("intel");
    }

    if (lower.contains(QStringLiteral("amd"))
        || lower.contains(QStringLiteral("amdgpu"))
        || lower.contains(QStringLiteral("radeon"))
        || lower == QStringLiteral("0x1002")
        || lower == QStringLiteral("0x1022")) {
        return QStringLiteral("amd");
    }

    return {};
}

QString pciAddressForCard(const QString &cardName)
{
    if (cardName.isEmpty()) {
        return {};
    }

    const QFileInfo deviceInfo(QStringLiteral("/sys/class/drm/%1/device").arg(cardName));
    const QString canonical = deviceInfo.canonicalFilePath();
    if (canonical.isEmpty()) {
        return {};
    }

    const QString baseName = QFileInfo(canonical).fileName();
    static const QRegularExpression pciAddressPattern(QStringLiteral("^[0-9a-fA-F]{4}:[0-9a-fA-F]{2}:[0-9a-fA-F]{2}\\.[0-9a-fA-F]$"));
    return pciAddressPattern.match(baseName).hasMatch() ? baseName.toLower() : QString();
}

QString driPrimeValueForPciAddress(const QString &pciAddress)
{
    if (pciAddress.isEmpty()) {
        return {};
    }

    QString value = pciAddress;
    value.replace(':', '_');
    value.replace('.', '_');
    return QStringLiteral("pci-%1").arg(value);
}

HwDecodeConfig::GpuTarget gpuTargetForCard(const QString &cardName)
{
    HwDecodeConfig::GpuTarget target;
    target.drmCard = cardName;
    target.vendor = normalizeVendorName(readTrimmedFile(QStringLiteral("/sys/class/drm/%1/device/vendor").arg(cardName)));
    target.pciAddress = pciAddressForCard(cardName);
    target.driPrime = driPrimeValueForPciAddress(target.pciAddress);
    return target;
}

HwDecodeConfig::GpuTarget detectGpuTargetFromDrm()
{
    QDir drmDir(QStringLiteral("/sys/class/drm"));
    const QFileInfoList entries = drmDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);

    QStringList connectedCardNames;
    for (const QFileInfo &entry : entries) {
        const QString name = entry.fileName();
        if (!name.contains('-')) {
            continue;
        }

        if (readTrimmedFile(entry.absoluteFilePath() + QStringLiteral("/status")) == QStringLiteral("connected")) {
            connectedCardNames.push_back(name.section('-', 0, 0));
        }
    }

    connectedCardNames.removeDuplicates();

    for (const QString &cardName : std::as_const(connectedCardNames)) {
        const HwDecodeConfig::GpuTarget target = gpuTargetForCard(cardName);
        if (target.isValid()) {
            return target;
        }
    }

    for (const QFileInfo &entry : entries) {
        const QString name = entry.fileName();
        if (!name.startsWith(QStringLiteral("card")) || name.contains('-')) {
            continue;
        }

        const HwDecodeConfig::GpuTarget target = gpuTargetForCard(name);
        if (target.isValid()) {
            return target;
        }
    }

    return {};
}

QString detectVendorFromEnvironment()
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QStringList candidates = {
        env.value(QStringLiteral("__GLX_VENDOR_LIBRARY_NAME")),
        env.value(QStringLiteral("KWIN_DRM_DEVICES")),
        env.value(QStringLiteral("LIBVA_DRIVER_NAME")),
        env.value(QStringLiteral("VDPAU_DRIVER")),
        env.value(QStringLiteral("MESA_LOADER_DRIVER_OVERRIDE")),
        env.value(QStringLiteral("GBM_BACKEND"))
    };

    if (env.value(QStringLiteral("__NV_PRIME_RENDER_OFFLOAD")) == QStringLiteral("1")) {
        return QStringLiteral("nvidia");
    }

    for (const QString &candidate : candidates) {
        const QString vendor = normalizeVendorName(candidate);
        if (!vendor.isEmpty()) {
            return vendor;
        }
    }

    return {};
}
}

namespace HwDecodeConfig {

GpuTarget detectGpuTarget()
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString explicitVendor = normalizeVendorName(env.value(QStringLiteral("WALLPAPERPLUS_GPU_VENDOR")));
    if (!explicitVendor.isEmpty()) {
        GpuTarget target;
        target.vendor = explicitVendor;
        target.drmCard = env.value(QStringLiteral("WALLPAPERPLUS_GPU_DRM_CARD"));
        target.pciAddress = env.value(QStringLiteral("WALLPAPERPLUS_GPU_PCI_ADDRESS"));
        target.driPrime = env.value(QStringLiteral("WALLPAPERPLUS_GPU_DRI_PRIME"));
        if (target.driPrime.isEmpty()) {
            target.driPrime = driPrimeValueForPciAddress(target.pciAddress);
        }
        return target;
    }

    const GpuTarget drmTarget = detectGpuTargetFromDrm();
    if (drmTarget.isValid()) {
        return drmTarget;
    }

    GpuTarget envTarget;
    envTarget.vendor = detectVendorFromEnvironment();
    envTarget.drmCard = env.value(QStringLiteral("KWIN_DRM_DEVICES"));
    envTarget.driPrime = env.value(QStringLiteral("DRI_PRIME"));
    return envTarget;
}

QString detectActiveGpuVendor()
{
    return detectGpuTarget().vendor;
}

QString preferredDecodingHwDeviceTypes()
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString overrideValue = env.value(QStringLiteral("WALLPAPERPLUS_HW_DEVICE_TYPES")).trimmed();
    if (!overrideValue.isEmpty()) {
        return overrideValue;
    }

    const QString vendor = detectActiveGpuVendor();
    if (vendor == QStringLiteral("nvidia")) {
        return QStringLiteral("cuda,vaapi");
    }

    if (vendor == QStringLiteral("amd") || vendor == QStringLiteral("intel")) {
        return QStringLiteral("vaapi,cuda");
    }

    return QStringLiteral("cuda,vaapi");
}

QString gpuTargetSummary()
{
    const GpuTarget target = detectGpuTarget();
    if (!target.isValid()) {
        return QStringLiteral("vendor=unknown");
    }

    QStringList fields;
    fields << QStringLiteral("vendor=%1").arg(target.vendor);
    if (!target.drmCard.isEmpty()) {
        fields << QStringLiteral("drm=%1").arg(target.drmCard);
    }
    if (!target.pciAddress.isEmpty()) {
        fields << QStringLiteral("pci=%1").arg(target.pciAddress);
    }
    if (!target.driPrime.isEmpty()) {
        fields << QStringLiteral("dri_prime=%1").arg(target.driPrime);
    }
    return fields.join(' ');
}

void applyUnifiedGpuEnvironment()
{
    const GpuTarget target = detectGpuTarget();
    if (!target.isValid()) {
        return;
    }

    qputenv("WALLPAPERPLUS_GPU_VENDOR", target.vendor.toUtf8());
    if (!target.drmCard.isEmpty()) {
        qputenv("WALLPAPERPLUS_GPU_DRM_CARD", target.drmCard.toUtf8());
    }
    if (!target.pciAddress.isEmpty()) {
        qputenv("WALLPAPERPLUS_GPU_PCI_ADDRESS", target.pciAddress.toUtf8());
    }
    if (!target.driPrime.isEmpty()) {
        qputenv("WALLPAPERPLUS_GPU_DRI_PRIME", target.driPrime.toUtf8());
    }

    if (target.vendor == QStringLiteral("nvidia")) {
        qputenv("__NV_PRIME_RENDER_OFFLOAD", QByteArrayLiteral("1"));
        qputenv("__GLX_VENDOR_LIBRARY_NAME", QByteArrayLiteral("nvidia"));
        qputenv("VDPAU_DRIVER", QByteArrayLiteral("nvidia"));
        qunsetenv("DRI_PRIME");
    } else {
        qunsetenv("__NV_PRIME_RENDER_OFFLOAD");
        qunsetenv("__GLX_VENDOR_LIBRARY_NAME");
        qunsetenv("VDPAU_DRIVER");
        if (!target.driPrime.isEmpty()) {
            qputenv("DRI_PRIME", target.driPrime.toUtf8());
        }
    }
}

void applyPreferredDecodingHwDeviceTypes()
{
    const QString preferred = preferredDecodingHwDeviceTypes();
    if (preferred.isEmpty()) {
        qunsetenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES");
        return;
    }

    qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", preferred.toUtf8());
}

}
