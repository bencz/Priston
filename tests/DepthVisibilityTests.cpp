#include "render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
	using namespace Priston::Render;
	void Require(bool condition, const char *message)
	{
		if(!condition) throw std::runtime_error(message);
	}

	void Run(SDL_Window *window)
	{
		OpenGLRenderBackend backend;
		Require(backend.Initialize(window, 32, 32, false), "backend initialization failed");
		OpenGLProjectedPrimitiveRenderer renderer;
		Require(renderer.Initialize(&backend), "projected renderer initialization failed");
		Require(backend.BeginFrame(), "backend frame initialization failed");
		backend.Clear(0.25f, 0.5f, 0.75f, 1.0f);
		DepthVisibilityProbe probe{16, 16, 16, 0.9f, 32, 32,
			64.0f * static_cast<float>(backend.SampleCount())};

		renderer.BeginFrame(1);
		Require(renderer.PrepareDepthVisibility(&backend, probe.key).issue, "initial query not reserved");
		Require(!renderer.PrepareDepthVisibility(&backend, probe.key).issue, "duplicate query reserved");
		Require(renderer.IssuedVisibilityQueries() == 0, "prepare issued GPU work");
		// Discarding a captured segment must not leave its query reserved forever.
		renderer.BeginFrame(2);
		Require(renderer.PrepareDepthVisibility(&backend, probe.key).issue, "discarded query not released");
		renderer.IssueDepthVisibility(&backend, probe);
		renderer.IssueDepthVisibility(&backend, probe);
		Require(renderer.IssuedVisibilityQueries() == 1, "query issued more than once");
		glFinish(); // Test synchronization only; production polls without waiting.
		float visibleDepth = 0.0f;
		glReadPixels(16, 16, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &visibleDepth);
		Require(visibleDepth == 1.0f, "visible probe wrote to the scene depth buffer");
		Require(!renderer.PrepareDepthVisibility(&backend, probe.key).issue, "same-frame query reissued");

		renderer.BeginFrame(3);
		const auto visible = renderer.PrepareDepthVisibility(&backend, probe.key);
		Require(!visible.issue && visible.coverage == 1.0f, "visible result/cadence incorrect");
		renderer.BeginFrame(5); // key 16 is assigned to slot 1 of the four-frame cadence.
		Require(renderer.PrepareDepthVisibility(&backend, probe.key).issue, "scheduled cadence skipped");
		glClearDepth(0.2);
		backend.ClearDepth();
		glClearDepth(1.0);
		renderer.IssueDepthVisibility(&backend, probe);
		glFinish();
		const auto sameFrame = renderer.PrepareDepthVisibility(&backend, probe.key);
		Require(!sameFrame.issue && sameFrame.coverage == 1.0f, "result consumed in issuing frame");

		unsigned char color[4]{};
		float depth = 0.0f;
		glReadPixels(16, 16, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, color);
		glReadPixels(16, 16, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);
		Require(std::abs(int(color[0]) - 64) <= 1 && std::abs(int(color[1]) - 128) <= 1 &&
			std::abs(int(color[2]) - 191) <= 1, "occlusion query changed scene color");
		Require(std::abs(depth - 0.2f) < 0.0001f, "occlusion query changed scene depth");
		renderer.BeginFrame(6);
		const auto blocked = renderer.PrepareDepthVisibility(&backend, probe.key);
		Require(!blocked.issue && blocked.coverage == 0.0f, "blocked query result/cadence incorrect");

		renderer.BeginFrame(9);
		Require(renderer.PrepareDepthVisibility(&backend, probe.key).issue, "next cadence not reserved");
		backend.ClearDepth();
		const float normalSamples = probe.expectedSamples;
		probe.expectedSamples *= 2.0f;
		renderer.IssueDepthVisibility(&backend, probe);
		probe.expectedSamples = normalSamples;
		glFinish();
		renderer.BeginFrame(10);
		const auto normalized = renderer.PrepareDepthVisibility(&backend, probe.key);
		Require(!normalized.issue && std::abs(normalized.coverage - 0.5f) < 0.001f,
			"result did not retain the normalization used by its issued probe");

		renderer.BeginFrame(311); // Unused query lifetime is still 300 frames.
		const auto expired = renderer.PrepareDepthVisibility(&backend, probe.key);
		Require(expired.issue && expired.coverage == 1.0f, "expired query state survived eviction");
		probe.width = 0;
		renderer.IssueDepthVisibility(&backend, probe);
		Require(renderer.IssuedVisibilityQueries() == 0, "invalid probe issued GPU work");
		Require(renderer.PrepareDepthVisibility(&backend, probe.key).issue, "invalid probe kept its reservation");
		Require(glGetError() == GL_NO_ERROR, "visibility fixture emitted OpenGL error");
		renderer.Shutdown();
		backend.Shutdown();
	}
}

int main()
{
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("Depth visibility", 0, 0, 32, 32,
		SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context)
	{
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 77;
	}
	int result = 0;
	try { Run(window); }
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		result = 1;
	}
	SDL_GL_DeleteContext(context);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return result;
}
