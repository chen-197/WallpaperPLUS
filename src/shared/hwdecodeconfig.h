#pragma once

#include <QString>

namespace HwDecodeConfig {

struct GpuTarget
{
    QString vendor;
    QString drmCard;
    QString pciAddress;
    QString driPrime;

    [[nodiscard]] bool isValid() const
    {
        return !vendor.isEmpty();
    }
};

GpuTarget detectGpuTarget();
QString detectActiveGpuVendor();
QString preferredDecodingHwDeviceTypes();
QString gpuTargetSummary();
void applyUnifiedGpuEnvironment();
void applyPreferredDecodingHwDeviceTypes();

}
