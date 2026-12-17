#include "core/CpuDetect.h"

#include <cstring>

namespace Priston::Detail
{
void DetectArchitecture(CpuFeatureSet &features)
{
    features.architecture = CpuArchitecture::Unknown;
    std::strcpy(features.vendor, "unknown");
    features.preferredSimdBackend = SimdBackend::Scalar;
}
} // namespace Priston::Detail
