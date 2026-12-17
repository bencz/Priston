#include "core/CpuFeatures.h"

#include "core/CpuDetect.h"
#include "core/diagnostics/Log.h"
#include "core/simd/SimdKernels.h"

#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

namespace
{
Priston::CpuFeatureSet g_cpuFeatures = {};
std::once_flag g_cpuFeaturesOnce;
char g_cpuFeatureSummary[512] = "not initialized";

void BuildSummary()
{
    const Priston::CpuFeatureSet &cpu = g_cpuFeatures;
    std::snprintf(g_cpuFeatureSummary, sizeof(g_cpuFeatureSummary),
        "arch=%s vendor=%s logical=%u simd=%s mmx=%d sse=%d sse2=%d sse3=%d ssse3=%d sse4.1=%d sse4.2=%d avx=%d "
        "avx2=%d avx512=%d fma=%d bmi1=%d bmi2=%d aes=%d popcnt=%d neon=%d",
        Priston::CpuArchitectureName(cpu.architecture), cpu.vendor, cpu.logicalProcessorCount,
        Priston::SimdBackendName(cpu.preferredSimdBackend), cpu.mmx, cpu.sse, cpu.sse2, cpu.sse3, cpu.ssse3,
        cpu.sse41, cpu.sse42, cpu.avx, cpu.avx2, cpu.avx512, cpu.fma, cpu.bmi1, cpu.bmi2, cpu.aes, cpu.popcnt,
        cpu.neon);
}

void DetectCpuFeatures()
{
    std::memset(&g_cpuFeatures, 0, sizeof(g_cpuFeatures));
    g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Scalar;
    const unsigned int threads = std::thread::hardware_concurrency();
    g_cpuFeatures.logicalProcessorCount = threads ? threads : 1u;
    Priston::Detail::DetectArchitecture(g_cpuFeatures);
    BuildSummary();
}
} // namespace

namespace Priston
{
const char *CpuArchitectureName(CpuArchitecture architecture)
{
    switch (architecture)
    {
    case CpuArchitecture::X86: return "x86";
    case CpuArchitecture::X64: return "x64";
    case CpuArchitecture::Arm: return "arm";
    case CpuArchitecture::Arm64: return "arm64";
    default: return "unknown";
    }
}

const char *SimdBackendName(SimdBackend backend)
{
    switch (backend)
    {
    case SimdBackend::Sse: return "sse";
    case SimdBackend::Sse2: return "sse2";
    case SimdBackend::Sse41: return "sse4.1";
    case SimdBackend::Avx2: return "avx2";
    case SimdBackend::Avx512: return "avx512";
    case SimdBackend::Neon: return "neon";
    default: return "scalar";
    }
}

void InitializeCpuFeatures()
{
    std::call_once(g_cpuFeaturesOnce, DetectCpuFeatures);
    // The kernel table is chosen here, once, for every later use.
    const Simd::Kernels &kernels = Simd::Active();
    Log::getInstance()->output(LOG_DEBUG, "CPU features: %s; kernels %s", g_cpuFeatureSummary,
        SimdBackendName(kernels.backend));
}

const CpuFeatureSet &GetCpuFeatures()
{
    std::call_once(g_cpuFeaturesOnce, DetectCpuFeatures);
    return g_cpuFeatures;
}

const char *GetCpuFeatureSummary()
{
    std::call_once(g_cpuFeaturesOnce, DetectCpuFeatures);
    return g_cpuFeatureSummary;
}
} // namespace Priston
