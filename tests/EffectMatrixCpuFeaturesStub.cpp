#include "core/CpuFeatures.h"

// Only the isolated CPU-fallback test links this detector. No production
// feature flags or global state are overridden in the client/server.
int effectMatrixCpuQueries = 0;

namespace Priston
{
const CpuFeatureSet& GetCpuFeatures()
{
    ++effectMatrixCpuQueries;
    static const CpuFeatureSet unavailable{};
    return unavailable;
}
}
