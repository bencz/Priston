#pragma once

#include <array>
#include <cstdint>

namespace Priston
{
namespace Render
{
	enum class GpuProfilePass : std::uint8_t
	{
		World,
		Shadow0,
		Shadow1,
		Shadow2,
		Post,
		Ui,
		Frame,
		PointShadows,
		AmbientOcclusion,
		Count
	};

	constexpr std::size_t kGpuProfilePassCount =
		static_cast<std::size_t>(GpuProfilePass::Count);

	struct GpuFrameProfileSample
	{
		std::uint64_t frameId = 0;
		std::array<double, kGpuProfilePassCount> milliseconds{};
		std::uint32_t validPassMask = 0;
	};

	// Timestamp spans from an older, completed frame; never CPU Present time.
	// Spans can include GPU idle time and overlap (Frame contains the passes).
	struct GpuTimingSnapshot
	{
		bool enabled = false;
		bool available = false;
		std::uint64_t ageFrames = 0;
		GpuFrameProfileSample sample{};
	};

	constexpr std::uint32_t GpuProfilePassBit(GpuProfilePass pass)
	{
		const std::size_t index = static_cast<std::size_t>(pass);
		return index < kGpuProfilePassCount ? 1u << index : 0;
	}
}
}
