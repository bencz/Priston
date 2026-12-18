#include "core/text/BoundedText.h"
#include <cstdio>
#include "core/CpuDetect.h"

#include <cstring>

namespace Priston::Detail
{
void DetectArchitecture(CpuFeatureSet &features)
{
    // Advanced SIMD is part of every ARMv8-A processor.
    features.architecture = CpuArchitecture::Arm64;
    Priston::Text::Copy(features.vendor, "arm64");
    features.neon = true;
    features.preferredSimdBackend = SimdBackend::Neon;
}
} // namespace Priston::Detail
