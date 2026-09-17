#include "core/CpuFeatures.h"

#include <mutex>
#include <stdio.h>
#include <string.h>

#include "core/diagnostics/Log.h"
#include "platform/Platform.h"

#ifndef PRISTON_CPU_X86_FAMILY
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
#define PRISTON_CPU_X86_FAMILY 1
#else
#define PRISTON_CPU_X86_FAMILY 0
#endif
#endif

#ifdef _WIN32
#if PRISTON_CPU_X86_FAMILY
#include <intrin.h>
#endif
#else
#if PRISTON_CPU_X86_FAMILY
#include <cpuid.h>
#endif
#include <unistd.h>
#endif

namespace
{
    Priston::CpuFeatureSet g_cpuFeatures = {};
    std::once_flag g_cpuFeaturesOnce;
    char g_cpuFeatureSummary[512] = "not initialized";

    Priston::CpuArchitecture CompileTimeArchitecture()
    {
#if defined(_M_X64) || defined(__x86_64__)
        return Priston::CpuArchitecture::X64;
#elif defined(_M_IX86) || defined(__i386__)
        return Priston::CpuArchitecture::X86;
#elif defined(_M_ARM64) || defined(__aarch64__)
        return Priston::CpuArchitecture::Arm64;
#elif defined(_M_ARM) || defined(__arm__)
        return Priston::CpuArchitecture::Arm;
#else
        return Priston::CpuArchitecture::Unknown;
#endif
    }

    void DetectArmFeatures()
    {
#if defined(_M_ARM64) || defined(__aarch64__) || defined(__ARM_NEON) || defined(__ARM_NEON__)
        g_cpuFeatures.neon = true;
        g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Neon;
#else
        g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Scalar;
#endif
        strcpy(g_cpuFeatures.vendor, Priston::CpuArchitectureName(g_cpuFeatures.architecture));
    }

    void SelectX86SimdBackend()
    {
        if (g_cpuFeatures.sse41)
            g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Sse41;
        else if (g_cpuFeatures.sse2)
            g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Sse2;
        else if (g_cpuFeatures.sse)
            g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Sse;
        else
            g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Scalar;
    }

    void CpuId(int registers[4], int functionId, int subFunctionId)
    {
#if PRISTON_CPU_X86_FAMILY && defined(_WIN32)
        __cpuidex(registers, functionId, subFunctionId);
#elif PRISTON_CPU_X86_FAMILY
        unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
        __cpuid_count((unsigned int)functionId, (unsigned int)subFunctionId, eax, ebx, ecx, edx);
        registers[0] = (int)eax;
        registers[1] = (int)ebx;
        registers[2] = (int)ecx;
        registers[3] = (int)edx;
#else
        (void)functionId;
        (void)subFunctionId;
        registers[0] = registers[1] = registers[2] = registers[3] = 0;
#endif
    }

    bool HasBit(int value, int bit)
    {
        return (value & (1 << bit)) != 0;
    }

    void BuildSummary()
    {
        snprintf(
            g_cpuFeatureSummary,
            sizeof(g_cpuFeatureSummary),
            "arch=%s vendor=%s logical=%u simd=%s mmx=%d sse=%d sse2=%d sse3=%d ssse3=%d sse4.1=%d sse4.2=%d avx=%d avx2=%d fma=%d bmi1=%d bmi2=%d aes=%d popcnt=%d neon=%d",
            Priston::CpuArchitectureName(g_cpuFeatures.architecture),
            g_cpuFeatures.vendor,
            g_cpuFeatures.logicalProcessorCount,
            Priston::SimdBackendName(g_cpuFeatures.preferredSimdBackend),
            g_cpuFeatures.mmx ? 1 : 0,
            g_cpuFeatures.sse ? 1 : 0,
            g_cpuFeatures.sse2 ? 1 : 0,
            g_cpuFeatures.sse3 ? 1 : 0,
            g_cpuFeatures.ssse3 ? 1 : 0,
            g_cpuFeatures.sse41 ? 1 : 0,
            g_cpuFeatures.sse42 ? 1 : 0,
            g_cpuFeatures.avx ? 1 : 0,
            g_cpuFeatures.avx2 ? 1 : 0,
            g_cpuFeatures.fma ? 1 : 0,
            g_cpuFeatures.bmi1 ? 1 : 0,
            g_cpuFeatures.bmi2 ? 1 : 0,
            g_cpuFeatures.aes ? 1 : 0,
            g_cpuFeatures.popcnt ? 1 : 0,
            g_cpuFeatures.neon ? 1 : 0);
    }

    void DetectCpuFeatures()
    {
        memset(&g_cpuFeatures, 0, sizeof(g_cpuFeatures));
        g_cpuFeatures.architecture = CompileTimeArchitecture();
        g_cpuFeatures.preferredSimdBackend = Priston::SimdBackend::Scalar;

#ifdef _WIN32
        SYSTEM_INFO systemInfo = {};
        GetNativeSystemInfo(&systemInfo);
        g_cpuFeatures.logicalProcessorCount = systemInfo.dwNumberOfProcessors;
#else
        long processorCount = sysconf(_SC_NPROCESSORS_ONLN);
        g_cpuFeatures.logicalProcessorCount = processorCount > 0 ? (unsigned int)processorCount : 1u;
#endif

#if !PRISTON_CPU_X86_FAMILY
        DetectArmFeatures();
        BuildSummary();
        return;
#else
        int registers[4] = {};
        CpuId(registers, 0, 0);
        int maxFunction = registers[0];
        memcpy(g_cpuFeatures.vendor + 0, &registers[1], 4);
        memcpy(g_cpuFeatures.vendor + 4, &registers[3], 4);
        memcpy(g_cpuFeatures.vendor + 8, &registers[2], 4);
        g_cpuFeatures.vendor[12] = 0;

        if (maxFunction >= 1)
        {
            CpuId(registers, 1, 0);
            int ecx = registers[2];
            int edx = registers[3];
            g_cpuFeatures.mmx = HasBit(edx, 23);
            g_cpuFeatures.sse = HasBit(edx, 25);
            g_cpuFeatures.sse2 = HasBit(edx, 26);
            g_cpuFeatures.sse3 = HasBit(ecx, 0);
            g_cpuFeatures.ssse3 = HasBit(ecx, 9);
            g_cpuFeatures.sse41 = HasBit(ecx, 19);
            g_cpuFeatures.sse42 = HasBit(ecx, 20);
            g_cpuFeatures.aes = HasBit(ecx, 25);
            g_cpuFeatures.popcnt = HasBit(ecx, 23);

            bool osXsave = HasBit(ecx, 27);
            bool cpuAvx = HasBit(ecx, 28);
            bool cpuFma = HasBit(ecx, 12);
            bool osAvx = false;
            if (osXsave)
            {
#if defined(_WIN32)
                unsigned __int64 xcr0 = _xgetbv(0);
#else
                unsigned int eax = 0;
                unsigned int edx = 0;
                __asm__ volatile (".byte 0x0f, 0x01, 0xd0" : "=a"(eax), "=d"(edx) : "c"(0));
                unsigned long long xcr0 = ((unsigned long long)edx << 32) | eax;
#endif
                osAvx = (xcr0 & 0x6) == 0x6;
            }

            g_cpuFeatures.avx = cpuAvx && osAvx;
            g_cpuFeatures.fma = cpuFma && g_cpuFeatures.avx;
        }

        if (maxFunction >= 7)
        {
            CpuId(registers, 7, 0);
            int ebx = registers[1];
            g_cpuFeatures.avx2 = g_cpuFeatures.avx && HasBit(ebx, 5);
            g_cpuFeatures.bmi1 = HasBit(ebx, 3);
            g_cpuFeatures.bmi2 = HasBit(ebx, 8);
        }

        SelectX86SimdBackend();
        BuildSummary();
#endif
    }
}

namespace Priston
{
    const char* CpuArchitectureName(CpuArchitecture architecture)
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

    const char* SimdBackendName(SimdBackend backend)
    {
        switch (backend)
        {
        case SimdBackend::Sse: return "sse";
        case SimdBackend::Sse2: return "sse2";
        case SimdBackend::Sse41: return "sse4.1";
        case SimdBackend::Neon: return "neon";
        default: return "scalar";
        }
    }

    void InitializeCpuFeatures()
    {
        std::call_once(g_cpuFeaturesOnce, DetectCpuFeatures);
        Log::getInstance()->output(LOG_DEBUG, "CPU features: %s", g_cpuFeatureSummary);
    }

    const CpuFeatureSet& GetCpuFeatures()
    {
        std::call_once(g_cpuFeaturesOnce, DetectCpuFeatures);
        return g_cpuFeatures;
    }

    const char* GetCpuFeatureSummary()
    {
        std::call_once(g_cpuFeaturesOnce, DetectCpuFeatures);
        return g_cpuFeatureSummary;
    }
}
