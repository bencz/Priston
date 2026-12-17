#pragma once

#include "core/CpuFeatures.h"

#include <cstdint>

namespace Priston::Detail
{
// The architecture, vendor and instruction sets of the CPU running this program, read at run time; the build adds the
// file of its target architecture.
void DetectArchitecture(CpuFeatureSet &features);

// x86 only, from the toolchain's file: the CPUID leaf and the extended control register XCR0.
void CpuIdQuery(int registers[4], int function, int subFunction);
std::uint64_t ReadXcr0();
} // namespace Priston::Detail
