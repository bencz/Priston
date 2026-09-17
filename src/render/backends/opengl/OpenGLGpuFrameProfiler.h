#pragma once

#include <array>
#include <cstdint>

#include "render/profiling/GpuFrameProfiler.h"
#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLGpuFrameProfiler
	{
	public:
		bool Initialize();
		void Shutdown();
		void BeginFrame(std::uint64_t frameId);
		void Begin(GpuProfilePass pass);
		void End(GpuProfilePass pass);
		void EndFrame();
		bool Poll(GpuFrameProfileSample* sample);
		bool Ready() const { return ready_; }

	private:
		static constexpr std::size_t kFrameRingSize = 16;

		struct FrameQueries
		{
			std::array<GLuint, kGpuProfilePassCount> begin{};
			std::array<GLuint, kGpuProfilePassCount> end{};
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
