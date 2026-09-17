#pragma once

namespace Priston
{
	enum class CpuArchitecture
	{
		Unknown,
		X86,
		X64,
		Arm,
		Arm64
	};

	enum class SimdBackend
	{
		Scalar,
		Sse,
		Sse2,
		Sse41,
		Neon
	};

	struct CpuFeatureSet
	{
		char vendor[13];
		CpuArchitecture architecture;
		SimdBackend preferredSimdBackend;
		unsigned int logicalProcessorCount;
		bool mmx;
		bool sse;
		bool sse2;
		bool sse3;
		bool ssse3;
		bool sse41;
		bool sse42;
		bool avx;
		bool avx2;
		bool fma;
		bool bmi1;
		bool bmi2;
		bool aes;
		bool popcnt;
		bool neon;
	};

	void InitializeCpuFeatures();
	const CpuFeatureSet &GetCpuFeatures();
	const char *GetCpuFeatureSummary();
	const char *CpuArchitectureName(CpuArchitecture architecture);
	const char *SimdBackendName(SimdBackend backend);
}
