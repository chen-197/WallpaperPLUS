#include "systemstatscollector.h"

#include "hwdecodeconfig.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStorageInfo>
#include <QStringList>

#include <sys/sysinfo.h>

namespace {
QString readTrimmedFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    return QString::fromUtf8(file.readAll()).trimmed();
}

QString humanGiB(qulonglong bytes)
{
    const double gib = static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
    return QString::number(gib, 'f', gib >= 10.0 ? 0 : 1) + QStringLiteral(" GiB");
}

QString activeDrmCard()
{
    QDir drmDir(QStringLiteral("/sys/class/drm"));
    const QFileInfoList entries = drmDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &entry : entries) {
        const QString name = entry.fileName();
        if (!name.contains('-')) {
            continue;
        }

        if (readTrimmedFile(entry.absoluteFilePath() + QStringLiteral("/status")) == QStringLiteral("connected")) {
            return name.section('-', 0, 0);
        }
    }

    for (const QFileInfo &entry : entries) {
        const QString name = entry.fileName();
        if (name.startsWith(QStringLiteral("card")) && !name.contains('-')) {
            return name;
        }
    }

    return {};
}

QString detectDrmVendor(const QString &cardName)
{
    if (cardName.isEmpty()) {
        return {};
    }

    const QString vendorId = readTrimmedFile(QStringLiteral("/sys/class/drm/%1/device/vendor").arg(cardName));
    if (vendorId == QStringLiteral("0x10de")) {
        return QStringLiteral("NVIDIA");
    }
    if (vendorId == QStringLiteral("0x1002") || vendorId == QStringLiteral("0x1022")) {
        return QStringLiteral("AMD");
    }
    if (vendorId == QStringLiteral("0x8086")) {
        return QStringLiteral("INTEL");
    }

    return {};
}
}

SystemStatsSnapshot SystemStatsCollector::sample()
{
    SystemStatsSnapshot stats;
    stats.cpuText = sampleCpu();
    stats.gpuText = sampleGpu();
    stats.ramText = sampleRam();
    stats.diskText = sampleDisk();
    return stats;
}

QString SystemStatsCollector::sampleCpu()
{
    QFile file(QStringLiteral("/proc/stat"));
    if (!file.open(QIODevice::ReadOnly)) {
        return QStringLiteral("CPU N/A");
    }

    const QString firstLine = QString::fromUtf8(file.readLine()).trimmed();
    const QStringList parts = firstLine.simplified().split(' ');
    if (parts.size() < 5 || parts.first() != QStringLiteral("cpu")) {
        return QStringLiteral("CPU N/A");
    }

    qulonglong total = 0;
    for (int i = 1; i < parts.size(); ++i) {
        total += parts.at(i).toULongLong();
    }

    const qulonglong idle = parts.value(4).toULongLong() + parts.value(5).toULongLong();
    if (!m_hasCpuBaseline) {
        m_prevCpuTotal = total;
        m_prevCpuIdle = idle;
        m_hasCpuBaseline = true;
        return QStringLiteral("CPU --");
    }

    const qulonglong totalDelta = total - m_prevCpuTotal;
    const qulonglong idleDelta = idle - m_prevCpuIdle;
    m_prevCpuTotal = total;
    m_prevCpuIdle = idle;

    if (totalDelta == 0) {
        return QStringLiteral("CPU --");
    }

    const double usage = 100.0 * (1.0 - (static_cast<double>(idleDelta) / static_cast<double>(totalDelta)));
    return QStringLiteral("CPU %1%").arg(QString::number(qBound(0.0, usage, 100.0), 'f', 0));
}

QString SystemStatsCollector::sampleGpu()
{
    if (m_gpuSampleTimer.isValid() && m_gpuSampleTimer.elapsed() < 10000 && !m_cachedGpuText.isEmpty()) {
        return m_cachedGpuText;
    }

    QProcess process;
    process.start(QStringLiteral("nvidia-smi"), {
        QStringLiteral("--query-gpu=name,utilization.gpu,memory.used,memory.total"),
        QStringLiteral("--format=csv,noheader,nounits")
    });

    if (process.waitForFinished(700) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0) {
        const QString line = QString::fromUtf8(process.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts).value(0);
        const QStringList parts = line.split(',');
        if (parts.size() >= 4) {
            const QString name = parts.at(0).trimmed();
            const QString usage = parts.at(1).trimmed();
            const QString used = parts.at(2).trimmed();
            const QString total = parts.at(3).trimmed();
            m_cachedGpuText = QStringLiteral("%1 %2% %3/%4 MiB").arg(name, usage, used, total);
            m_gpuSampleTimer.restart();
            return m_cachedGpuText;
        }
    }

    const QString cardName = activeDrmCard();
    const QString drmVendor = detectDrmVendor(cardName);
    if (!drmVendor.isEmpty()) {
        m_cachedGpuText = QStringLiteral("Display GPU %1").arg(drmVendor);
        m_gpuSampleTimer.restart();
        return m_cachedGpuText;
    }

    const QString vendor = HwDecodeConfig::detectActiveGpuVendor();
    if (!vendor.isEmpty()) {
        m_cachedGpuText = QStringLiteral("GPU %1").arg(vendor.toUpper());
        m_gpuSampleTimer.restart();
        return m_cachedGpuText;
    }

    m_cachedGpuText = QStringLiteral("GPU N/A");
    m_gpuSampleTimer.restart();
    return m_cachedGpuText;
}

QString SystemStatsCollector::sampleRam() const
{
    struct sysinfo info {
    };
    if (sysinfo(&info) != 0 || info.totalram == 0) {
        return QStringLiteral("RAM N/A");
    }

    const qulonglong unit = info.mem_unit ? info.mem_unit : 1;
    const qulonglong total = static_cast<qulonglong>(info.totalram) * unit;
    const qulonglong free = static_cast<qulonglong>(info.freeram) * unit;
    const qulonglong buffer = static_cast<qulonglong>(info.bufferram) * unit;
    const qulonglong available = free + buffer;
    const qulonglong used = total > available ? total - available : 0;
    const int percent = total == 0 ? 0 : static_cast<int>((used * 100) / total);
    return QStringLiteral("RAM %1% %2/%3")
        .arg(percent)
        .arg(humanGiB(used))
        .arg(humanGiB(total));
}

QString SystemStatsCollector::sampleDisk() const
{
    const QStorageInfo storage(QDir::homePath());
    if (!storage.isValid() || !storage.isReady()) {
        return QStringLiteral("Disk N/A");
    }

    const qulonglong total = storage.bytesTotal();
    const qulonglong available = storage.bytesAvailable();
    if (total == 0) {
        return QStringLiteral("Disk N/A");
    }

    const qulonglong used = total - available;
    const int percent = static_cast<int>((used * 100) / total);
    return QStringLiteral("Disk %1% %2/%3")
        .arg(percent)
        .arg(humanGiB(used))
        .arg(humanGiB(total));
}
