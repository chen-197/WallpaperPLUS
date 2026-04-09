#pragma once

#include <QElapsedTimer>
#include <QString>

struct SystemStatsSnapshot
{
    QString cpuText;
    QString gpuText;
    QString ramText;
    QString diskText;

    [[nodiscard]] bool operator==(const SystemStatsSnapshot &other) const
    {
        return cpuText == other.cpuText
            && gpuText == other.gpuText
            && ramText == other.ramText
            && diskText == other.diskText;
    }

    [[nodiscard]] bool operator!=(const SystemStatsSnapshot &other) const
    {
        return !(*this == other);
    }
};

class SystemStatsCollector
{
public:
    SystemStatsSnapshot sample();

private:
    QString sampleCpu();
    QString sampleGpu();
    QString sampleRam() const;
    QString sampleDisk() const;

    qulonglong m_prevCpuTotal = 0;
    qulonglong m_prevCpuIdle = 0;
    bool m_hasCpuBaseline = false;
    QString m_cachedGpuText;
    QElapsedTimer m_gpuSampleTimer;
};
