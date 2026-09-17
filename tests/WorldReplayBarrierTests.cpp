#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderSystem.h"

#include <array>
#include <cstdio>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
	using namespace Priston::Render;

	using ReadPixelsProc = void (APIENTRYP)(GLint, GLint, GLsizei, GLsizei,
		GLenum, GLenum, void *);

	void Require(bool condition, const char *message)
	{
		if(!condition)
			throw std::runtime_error(message);
	}

	void RequireNoGlError(const char *operation)
	{
		if(glGetError() != GL_NO_ERROR)
			throw std::runtime_error(operation);
	}

	std::array<unsigned char, 4> ReadPixel(ReadPixelsProc readPixels, int x, int y)
	{
		std::array<unsigned char, 4> pixel{};
		readPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
		RequireNoGlError("glReadPixels emitted GL error");
		return pixel;
	}

	void RequireMostly(const std::array<unsigned char, 4> &pixel, int channel,
		const char *message)
	{
		for(int component = 0; component < 3; ++component)
		{
			if(component == channel)
				Require(pixel[component] > 200, message);
			else
				Require(pixel[component] < 45, message);
		}
	}

	StageShaderConstants IdentityConstants()
	{
		StageShaderConstants constants{};
		for(int axis = 0; axis < 4; ++axis)
			constants.worldViewProjection[axis * 5] = 1.0f;
		return constants;
	}

	StageMesh MakeFullscreenTriangle(short red, short green, short blue, float depth)
	{
		std::vector<WorldVertex> vertices(3);
		const float positions[3][2] = {{-1.0f, -1.0f}, {3.0f, -1.0f}, {-1.0f, 3.0f}};
		for(int index = 0; index < 3; ++index)
		{
			vertices[index].x = positions[index][0];
			vertices[index].y = positions[index][1];
			vertices[index].z = depth;
			vertices[index].nz = 1.0f;
			vertices[index].light[0] = red;
			vertices[index].light[1] = green;
			vertices[index].light[2] = blue;
			vertices[index].light[3] = 255;
		}
		std::vector<unsigned int> indices{0, 1, 2};
		std::vector<MeshBatch> batches;
		StageMesh mesh;
		Require(mesh.SetData(vertices, indices, batches), "fullscreen mesh creation failed");
		return mesh;
	}

	void Draw(ModernRenderSystem &renderer, const ModernStageResources &resource)
	{
		const StageShaderConstants constants = IdentityConstants();
		const FramePointLights lights{};
		renderer.DrawMesh(resource, constants, lights, 0, true);
	}

	void Begin(ModernRenderSystem &renderer)
	{
		const float black[4] = {0, 0, 0, 1};
		Require(renderer.BeginFrame(32, 32, black), "BeginFrame failed");
		RequireNoGlError("BeginFrame emitted GL error");
	}

	void TestClearDepthBarrier(ModernRenderSystem &renderer, ReadPixelsProc readPixels,
		ModernStageResources &redNear, const ModernStageResources &blueFar)
	{
		Begin(renderer);
		Draw(renderer, redNear);
		// The queued command must retain its own GPU lease after the caller releases
		// the resource, before ClearDepth forces replay.
		redNear.Shutdown();
		renderer.ClearDepth();
		RequireMostly(ReadPixel(readPixels, 16, 16), 0,
			"queued world geometry disappeared when its source was released");
		Draw(renderer, blueFar);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(readPixels, 16, 16), 2,
			"ClearDepth did not separate queued depth-tested world draws");
		renderer.EndFrame(32, 32);
		RequireNoGlError("ClearDepth frame emitted GL error");
	}

	void TestScissorBarrier(ModernRenderSystem &renderer, ReadPixelsProc readPixels,
		const ModernStageResources &red, const ModernStageResources &blue)
	{
		Begin(renderer);
		Draw(renderer, red);
		renderer.SetScissorRect(true, 0, 0, 16, 32);
		Draw(renderer, blue);
		renderer.SetScissorRect(false, 0, 0, 0, 0);
		RequireMostly(ReadPixel(readPixels, 8, 16), 2,
			"scissor-enable barrier did not restrict the following queued draw");
		RequireMostly(ReadPixel(readPixels, 24, 16), 0,
			"scissor-disable barrier did not preserve the earlier full-screen draw");
		renderer.EndFrame(32, 32);
		RequireNoGlError("scissor frame emitted GL error");
	}

	void TestClearSceneBarrier(ModernRenderSystem &renderer, ReadPixelsProc readPixels,
		const ModernStageResources &red)
	{
		Begin(renderer);
		Draw(renderer, red);
		const float black[4] = {0, 0, 0, 1};
		Require(renderer.ClearScene(32, 32, black), "ClearScene failed");
		renderer.FlushWorld();
		const auto pixel = ReadPixel(readPixels, 16, 16);
		Require(pixel[0] < 10 && pixel[1] < 10 && pixel[2] < 10,
			"ClearScene did not clear the already queued world draw");
		renderer.EndFrame(32, 32);
		RequireNoGlError("ClearScene frame emitted GL error");
	}

	UiDrawList GreenOverlay()
	{
		UiDrawList list;
		list.AddRect(-1, UiRect{0, 0, 32, 32}, 0xff00ff00u);
		return list;
	}

	void TestEndFrameUiOrdering(ModernRenderSystem &renderer, ReadPixelsProc readPixels,
		const ModernStageResources &red)
	{
		Begin(renderer);
		const UiDrawList overlay = GreenOverlay();
		renderer.SubmitUi(&overlay);
		Draw(renderer, red);
		renderer.EndFrame(32, 32);
		RequireMostly(ReadPixel(readPixels, 16, 16), 1,
			"EndFrame did not composite deferred UI over queued world rendering");
		RequireNoGlError("EndFrame UI frame emitted GL error");
	}

	void TestFlushUiBarrier(ModernRenderSystem &renderer, ReadPixelsProc readPixels,
		const ModernStageResources &red)
	{
		Begin(renderer);
		Draw(renderer, red);
		const UiDrawList overlay = GreenOverlay();
		renderer.SubmitUi(&overlay);
		renderer.FlushUi(32, 32);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(readPixels, 16, 16), 1,
			"FlushUi did not draw UI after flushing queued world rendering");
		renderer.EndFrame(32, 32);
		RequireNoGlError("FlushUi frame emitted GL error");
	}

	void RunTests(SDL_Window *window)
	{
		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, 32, 32, false), "render system initialization failed");
		RequireNoGlError("render system initialization emitted GL error");
		const auto readPixels = reinterpret_cast<ReadPixelsProc>(SDL_GL_GetProcAddress("glReadPixels"));
		Require(readPixels != nullptr, "glReadPixels is unavailable");

		StageMesh redNearMesh = MakeFullscreenTriangle(255, 0, 0, 0.2f);
		StageMesh blueFarMesh = MakeFullscreenTriangle(0, 0, 255, 0.8f);
		StageMesh redFarMesh = MakeFullscreenTriangle(255, 0, 0, 0.8f);
		StageMesh blueNearMesh = MakeFullscreenTriangle(0, 0, 255, 0.2f);
		ModernStageResources redNear;
		ModernStageResources blueFar;
		ModernStageResources redFar;
		ModernStageResources blueNear;
		Require(renderer.UploadStageResources(redNear, redNearMesh), "red-near upload failed");
		Require(renderer.UploadStageResources(blueFar, blueFarMesh), "blue-far upload failed");
		Require(renderer.UploadStageResources(redFar, redFarMesh), "red-far upload failed");
		Require(renderer.UploadStageResources(blueNear, blueNearMesh), "blue-near upload failed");
		RequireNoGlError("world fixture upload emitted GL error");

		TestClearDepthBarrier(renderer, readPixels, redNear, blueFar);
		TestScissorBarrier(renderer, readPixels, redFar, blueNear);
		TestClearSceneBarrier(renderer, readPixels, redFar);
		TestEndFrameUiOrdering(renderer, readPixels, redFar);
		TestFlushUiBarrier(renderer, readPixels, redFar);

		blueNear.Shutdown();
		redFar.Shutdown();
		blueFar.Shutdown();
		redNear.Shutdown();
		renderer.Shutdown();
	}
}

int main()
{
	SDL_SetMainReady();
	if(SDL_Init(SDL_INIT_VIDEO) != 0)
		return 77;
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_Window *window = SDL_CreateWindow("World replay barriers", 0, 0, 32, 32,
		SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
	if(!context)
	{
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 77;
	}

	int result = 0;
	try
	{
		RunTests(window);
	}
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
