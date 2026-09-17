#pragma once

#include <array>
#include <cstdint>

#include <d3d11.h>

#include "Render/profiling/GpuFrameProfiler.h"

namespace Priston
{
namespace Render
{
	class D3D11GpuFrameProfiler
	{
	public:
		bool Initialize(ID3D11Device* device);
		void Shutdown();
		void BeginFrame(ID3D11DeviceContext* context, std::uint64_t frameId);
		void Begin(ID3D11DeviceContext* context, GpuProfilePass pass);
		void End(ID3D11DeviceContext* context, GpuProfilePass pass);
		void EndFrame(ID3D11DeviceContext* context);
		bool Poll(ID3D11DeviceContext* context, GpuFrameProfileSample* sample);
		bool Ready() const { return ready_; }

	private:
		static constexpr std::size_t kFrameRingSize = 16;

		struct FrameQueries
		{
			std::array<ID3D11Query*, kGpuProfilePassCount> begin{};
			std::array<ID3D11Query*, kGpuProfilePassCount> end{};
			ID3D11Query* disjoint = nullptr;
			std::uint64_t frameId = 0;
			std::uint32_t activePassMask = 0;
			std::uint32_t endedPassMask = 0;
			bool pending = false;
		};

		std::array<FrameQueries, kFrameRingSize> frames_{};
		FrameQueries* current_ = nullptr;
		bool ready_ = false;
	};
}
}
