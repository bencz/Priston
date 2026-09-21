#pragma once

#include <array>
#include <cstdint>

#include "render/profiling/GpuFrameProfiler.h"
#include "render/shared/GpuQueryFrameState.h"
#include "render/backends/opengl/OpenGLHeaders.h"

namespace Priston
{
namespace Render
{
	class OpenGLRenderBackend;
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
		// Backend-neutral facade; GL uses the render thread's current context.
		bool Initialize(OpenGLRenderBackend*) { return Initialize(); }
		void BeginFrame(OpenGLRenderBackend*, std::uint64_t frameId) { BeginFrame(frameId); }
		void Begin(OpenGLRenderBackend*, GpuProfilePass pass) { Begin(pass); }
		void End(OpenGLRenderBackend*, GpuProfilePass pass) { End(pass); }
		void EndFrame(OpenGLRenderBackend*) { EndFrame(); }
		bool Poll(OpenGLRenderBackend*, GpuFrameProfileSample* sample) { return Poll(sample); }

	private:
		struct FrameQueries : GpuQueryFrameState
		{
			std::array<GLuint, kGpuProfilePassCount> begin{};
			std::array<GLuint, kGpuProfilePassCount> end{};
		};

		std::array<FrameQueries, kGpuQueryFrameRingSize> frames_{};
		FrameQueries* current_ = nullptr;
		bool ready_ = false;
	};
}
}
