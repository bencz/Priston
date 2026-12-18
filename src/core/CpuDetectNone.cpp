#include "core/text/BoundedText.h"
#include <cstdio>
#include "core/CpuDetect.h"

#include <cstring>

namespace Priston::Detail
{
void DetectArchitecture(CpuFeatureSet &features)
{
    features.architecture = CpuArchitecture::Unknown;
    Priston::Text::Copy(features.vendor, "unknown");
    features.preferredSimdBackend = SimdBackend::Scalar;
}
} // namespace Priston::Detail
