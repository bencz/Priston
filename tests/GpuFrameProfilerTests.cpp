#include "render/backends/opengl/OpenGLGpuFrameProfiler.h"

#include <SDL.h>

#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
	if(!condition)
		throw std::runtime_error(message);
}
}

int main()
{
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0)
	{
		std::cerr << "SDL video unavailable: " << SDL_GetError() << '\n';
		return 77;
	}
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window* window = SDL_CreateWindow("GPU timestamp test", 0, 0, 64, 64,
		SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context)
	{
		std::cerr << "GL context unavailable: " << SDL_GetError() << '\n';
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 77;
	}

	int status = 0;
	try
	{
		using namespace Priston::Render;
		Require(InitializeOpenGLFunctions(), "OpenGL function loader failed");

		// A profiler that was never enabled has no GL query side effects and reports
		// no sample. The production path keeps it in this state unless opted in.
		OpenGLGpuFrameProfiler disabled;
		GpuFrameProfileSample sample{};
		disabled.BeginFrame(1);
		disabled.Begin(GpuProfilePass::World);
		disabled.End(GpuProfilePass::World);
		disabled.EndFrame();
		Require(!disabled.Poll(&sample), "disabled profiler emitted a sample");

		OpenGLGpuFrameProfiler profiler;
		Require(profiler.Initialize(), "timestamp profiler unavailable");
		// End without Begin and duplicate markers are ignored. Only the matched
		// world pair may appear in the completed sample.
		profiler.BeginFrame(100);
		profiler.End(GpuProfilePass::Post);
		profiler.Begin(GpuProfilePass::Post);
		profiler.Begin(GpuProfilePass::World);
		profiler.Begin(GpuProfilePass::World);
		profiler.End(GpuProfilePass::World);
		profiler.End(GpuProfilePass::World);
		profiler.EndFrame();
		using Finish = void (APIENTRYP)(void);
		const Finish finish = reinterpret_cast<Finish>(SDL_GL_GetProcAddress("glFinish"));
		Require(finish != nullptr, "glFinish unavailable for query test synchronization");
		finish();
		Require(profiler.Poll(&sample) && sample.frameId == 100 &&
			sample.validPassMask == GpuProfilePassBit(GpuProfilePass::World),
			"unmatched or repeated timestamp marker was recorded");

		for(std::uint64_t frame = 0; frame < 16; ++frame)
		{
			profiler.BeginFrame(frame);
			profiler.Begin(GpuProfilePass::World);
			profiler.End(GpuProfilePass::World);
			profiler.EndFrame();
		}
		// Frame 16 aliases frame 0 in the fixed ring and must be skipped while the
		// earlier result is still pending.
		profiler.BeginFrame(16);
		profiler.Begin(GpuProfilePass::World);
		profiler.End(GpuProfilePass::World);
		profiler.EndFrame();

		finish();
		std::uint32_t completedMask = 0;
		while(profiler.Poll(&sample))
		{
			Require(sample.frameId < 16, "full profiler ring overwrote an in-flight frame");
			Require(sample.validPassMask == GpuProfilePassBit(GpuProfilePass::World),
				"world timestamp pass marker was lost");
			completedMask |= 1u << static_cast<std::uint32_t>(sample.frameId);
		}
		Require(completedMask == 0xffffu, "not every fixed-ring frame completed");

		profiler.BeginFrame(16);
		profiler.Begin(GpuProfilePass::Ui);
		profiler.End(GpuProfilePass::Ui);
		profiler.Begin(GpuProfilePass::PointShadows);
		profiler.End(GpuProfilePass::PointShadows);
		profiler.EndFrame();
		finish();
		Require(profiler.Poll(&sample) && sample.frameId == 16 &&
			sample.validPassMask == (GpuProfilePassBit(GpuProfilePass::Ui) |
				GpuProfilePassBit(GpuProfilePass::PointShadows)),
			"profiler ring did not recover after polling");
		profiler.Shutdown();
	}
	catch(const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		status = 1;
	}
	SDL_GL_DeleteContext(context);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return status;
}
