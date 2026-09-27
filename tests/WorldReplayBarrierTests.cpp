#include "render/backends/opengl/OpenGLMesh.h"
#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/scene/ProjectedPrimitive.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderSystem.h"
#include "NativeTestWindow.h"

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

	StageMesh MakeRightHalfTriangle(short red, short green, short blue, float depth)
	{
		std::vector<WorldVertex> vertices(3);
		const float positions[3][2] = {{0.0f, -1.0f}, {3.0f, -1.0f}, {0.0f, 3.0f}};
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
		Require(mesh.SetData(vertices, indices, batches), "right-half mesh creation failed");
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
		// the resource, before the queued depth clear and draw execute.
		redNear.Shutdown();
		renderer.ClearDepth();
		renderer.FlushWorld();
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
		renderer.FlushWorld();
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

	std::array<UiSpriteVertex, 6> MakeScreenQuad(float left, float top, float right,
		float bottom, float depth, unsigned int color)
	{
		const UiSpriteVertex tl{{left, top, depth}, {0, 0}, color};
		const UiSpriteVertex tr{{right, top, depth}, {1, 0}, color};
		const UiSpriteVertex bl{{left, bottom, depth}, {0, 1}, color};
		const UiSpriteVertex br{{right, bottom, depth}, {1, 1}, color};
		return {{tl, tr, bl, bl, tr, br}};
	}

	std::array<ProjectedPrimitiveVertex, 6> MakeProjectedQuad(float left, float top,
		float right, float bottom, float depth, unsigned int color)
	{
		std::array<ProjectedPrimitiveVertex, 6> vertices{};
		const float positions[4][2] = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
		const int corners[6] = {0, 1, 2, 2, 1, 3};
		for(unsigned int index = 0; index < vertices.size(); ++index)
		{
			vertices[index].position[0] = positions[corners[index]][0];
			vertices[index].position[1] = positions[corners[index]][1];
			vertices[index].position[2] = depth;
			vertices[index].diffuse = color;
			vertices[index].rhw = 1.0f;
		}
		return vertices;
	}

	void TestWorldEffectWorldOrdering(ModernRenderSystem &renderer, ReadPixelsProc readPixels,
		const ModernStageResources &redFar, const ModernStageResources &greenNear,
		UiDepthMode depthMode)
	{
		Begin(renderer);
		Draw(renderer, redFar);
		auto blue = MakeScreenQuad(0, 0, 32, 32, 0.5f, 0xffff0000u);
		renderer.DrawScreenTriangles(-1, blue.data(), blue.size(), UiBlendMode::Opaque,
			depthMode, UiSamplingMode::Point, UiAddressMode::Clamp,
			UiAddressMode::Clamp, 0.0f, 32, 32);
		// C4's frame timeline must snapshot caller-owned direct vertices too.
		for(UiSpriteVertex &vertex : blue)
			vertex.position[0] = 64.0f;
		Draw(renderer, greenNear);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(readPixels, 8, 16), 2,
			"screen command was lost or its caller-owned vertices were not captured");
		RequireMostly(ReadPixel(readPixels, 24, 16), 1,
			"world, screen, world submissions did not preserve depth-aware ordering");
		renderer.EndFrame(32, 32);
		RequireNoGlError("world/effect/world frame emitted GL error");
	}

	void TestScreenProjectedScissorSnapshots(ModernRenderSystem &renderer,
		ReadPixelsProc readPixels)
	{
		Begin(renderer);
		renderer.SetScissorRect(true, 0, 0, 16, 32);
		auto blue = MakeScreenQuad(0, 0, 16, 32, 0.5f, 0xffff0000u);
		renderer.DrawScreenTriangles(-1, blue.data(), blue.size(), UiBlendMode::Opaque,
			UiDepthMode::Off, UiSamplingMode::Point, UiAddressMode::Clamp,
			UiAddressMode::Clamp, 0.0f, 32, 32);
		for(UiSpriteVertex &vertex : blue)
			vertex.position[0] = 64.0f;

		auto green = MakeProjectedQuad(8, 0, 24, 32, 0.5f, 0xffffffffu);
		ProjectedPrimitiveState state{};
		state.cullMode = CullMode::None;
		state.textureStages[0].enabled = true;
		state.outline = true;
		state.outlineColor[0] = 0.0f;
		state.outlineColor[1] = 1.0f;
		state.outlineColor[2] = 0.0f;
		renderer.DrawProjectedTriangles(green.data(), green.size(), nullptr, state,
			UiBlendMode::Opaque, UiDepthMode::Off, 0.0f, 32, 32);
		for(ProjectedPrimitiveVertex &vertex : green)
		{
			vertex.diffuse = 0xff0000ffu;
			vertex.position[0] = 64.0f;
		}
		state.cullMode = CullMode::Back;
		state.outlineColor[0] = 1.0f;
		state.outlineColor[1] = 0.0f;
		renderer.SetScissorRect(false, 0, 0, 0, 0);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(readPixels, 4, 16), 2,
			"screen primitive was not captured before caller vertex mutation");
		RequireMostly(ReadPixel(readPixels, 12, 16), 1,
			"projected primitive was not captured before caller state mutation");
		const auto right = ReadPixel(readPixels, 20, 16);
		Require(right[0] < 15 && right[1] < 15 && right[2] < 15,
			"scissor state did not constrain queued screen and projected primitives");
		renderer.EndFrame(32, 32);
		RequireNoGlError("screen/projected scissor frame emitted GL error");
	}

	void TestUiTextureUpdateBarrier(ModernRenderSystem &renderer, ReadPixelsProc readPixels)
	{
		const unsigned char red[] = {255, 0, 0, 255};
		const unsigned char green[] = {0, 255, 0, 255};
		const int texture = renderer.CreateUiTexture("world-replay-update-barrier", red, 1, 1);
		Require(texture >= 0, "UI texture creation failed");
		Begin(renderer);
		const auto left = MakeScreenQuad(0, 0, 16, 32, 0.0f, 0xffffffffu);
		renderer.DrawScreenTriangles(texture, left.data(), left.size(), UiBlendMode::Opaque,
			UiDepthMode::Off, UiSamplingMode::Point, UiAddressMode::Clamp,
			UiAddressMode::Clamp, 0.0f, 32, 32);
		Require(renderer.UpdateUiTexture(texture, green, 1, 1), "UI texture update failed");
		const auto right = MakeScreenQuad(16, 0, 32, 32, 0.0f, 0xffffffffu);
		renderer.DrawScreenTriangles(texture, right.data(), right.size(), UiBlendMode::Opaque,
			UiDepthMode::Off, UiSamplingMode::Point, UiAddressMode::Clamp,
			UiAddressMode::Clamp, 0.0f, 32, 32);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(readPixels, 8, 16), 0,
			"UpdateUiTexture changed pixels submitted before its ordering barrier");
		RequireMostly(ReadPixel(readPixels, 24, 16), 1,
			"UpdateUiTexture did not affect pixels submitted after its ordering barrier");
		renderer.EndFrame(32, 32);
		RequireNoGlError("UI texture update frame emitted GL error");
	}

	void TestDepthVisibilityReplayOrdering(ModernRenderSystem &renderer,
		ReadPixelsProc readPixels, const ModernStageResources &redBlocker)
	{
		constexpr std::uint64_t kBlockedKey = 0x4001u;
		constexpr std::uint64_t kVisibleKey = 0x4002u;

		Begin(renderer);
		Draw(renderer, redBlocker);
		renderer.TestDepthVisibility(kBlockedKey, 16.0f, 16.0f, 0.9f, 32, 32);
		const auto beforeReplay = ReadPixel(readPixels, 16, 16);
		Require(beforeReplay[0] < 10 && beforeReplay[1] < 10 && beforeReplay[2] < 10,
			"TestDepthVisibility replayed queued world rendering before its explicit barrier");
		renderer.ClearDepth();
		renderer.TestDepthVisibility(kVisibleKey, 16.0f, 16.0f, 0.9f, 32, 32);
		renderer.FlushWorld();
		glFinish(); // Tests may wait for query completion; the game never blocks here.
		RequireNoGlError("depth-visibility query replay emitted GL error");
		RequireMostly(ReadPixel(readPixels, 16, 16), 0,
			"depth-visibility probes changed scene color or lost the preceding world draw");
		renderer.EndFrame(32, 32);
		RequireNoGlError("depth-visibility issue frame emitted GL error");

		Begin(renderer);
		const float blocked = renderer.TestDepthVisibility(kBlockedKey, 16.0f, 16.0f,
			0.9f, 32, 32);
		const float visible = renderer.TestDepthVisibility(kVisibleKey, 16.0f, 16.0f,
			0.9f, 32, 32);
		Require(blocked == 0.0f,
			"depth query issued before ClearDepth was not replayed against the blocking world depth");
		Require(visible > 0.0f && visible <= 1.0f,
			"depth query issued after ClearDepth was not replayed against cleared depth");
		renderer.FlushWorld();
		glFinish();
		RequireNoGlError("depth-visibility result frame emitted GL error");
		renderer.EndFrame(32, 32);
	}

	void TestEndFrameUiOrdering(ModernRenderSystem &renderer, ReadPixelsProc readPixels,
		const ModernStageResources &red)
	{
		Begin(renderer);
		// A hidden default framebuffer may not be presented at all (X11), and
		// its back buffer is undefined after a swap (WGL). Compose into an owned
		// color target; presentation itself has separate backend tests.
		GLint scene = 0;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &scene);
		GLuint target = 0, color = 0;
		glGenFramebuffers(1, &target);
		glGenTextures(1, &color);
		glBindTexture(GL_TEXTURE_2D, color);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 32, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		glBindFramebuffer(GL_FRAMEBUFFER, target);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
		Require(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE,
			"UI composition target is incomplete");
		glClear(GL_COLOR_BUFFER_BIT);
		glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(scene));
		renderer.Backend().SetPresentationFramebuffer(target);
		const UiDrawList overlay = GreenOverlay();
		renderer.SubmitUi(&overlay);
		Draw(renderer, red);
		renderer.EndFrame(32, 32);
		RequireMostly(ReadPixel(readPixels, 16, 16), 1,
			"EndFrame did not composite deferred UI over queued world rendering");
		renderer.Backend().SetPresentationFramebuffer(0);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glDeleteFramebuffers(1, &target);
		glDeleteTextures(1, &color);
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
		// Raw glReadPixels of the scene framebuffer needs single-sample storage.
		Require(renderer.Initialize(NativeTestWindow(window), 32, 32, false, 1), "render system initialization failed");
		RequireNoGlError("render system initialization emitted GL error");
		const auto readPixels = reinterpret_cast<ReadPixelsProc>(SDL_GL_GetProcAddress("glReadPixels"));
		Require(readPixels != nullptr, "glReadPixels is unavailable");

		StageMesh redNearMesh = MakeFullscreenTriangle(255, 0, 0, 0.2f);
		StageMesh blueFarMesh = MakeFullscreenTriangle(0, 0, 255, 0.8f);
		StageMesh redFarMesh = MakeFullscreenTriangle(255, 0, 0, 0.8f);
		StageMesh blueNearMesh = MakeFullscreenTriangle(0, 0, 255, 0.2f);
		StageMesh greenNearMesh = MakeRightHalfTriangle(0, 255, 0, 0.2f);
		ModernStageResources redNear;
		ModernStageResources blueFar;
		ModernStageResources redFar;
		ModernStageResources blueNear;
		ModernStageResources greenNear;
		Require(renderer.UploadStageResources(redNear, redNearMesh), "red-near upload failed");
		Require(renderer.UploadStageResources(blueFar, blueFarMesh), "blue-far upload failed");
		Require(renderer.UploadStageResources(redFar, redFarMesh), "red-far upload failed");
		Require(renderer.UploadStageResources(blueNear, blueNearMesh), "blue-near upload failed");
		Require(renderer.UploadStageResources(greenNear, greenNearMesh), "green-near upload failed");
		RequireNoGlError("world fixture upload emitted GL error");

		TestClearDepthBarrier(renderer, readPixels, redNear, blueFar);
		TestScissorBarrier(renderer, readPixels, redFar, blueNear);
		TestClearSceneBarrier(renderer, readPixels, redFar);
		TestEndFrameUiOrdering(renderer, readPixels, redFar);
		TestFlushUiBarrier(renderer, readPixels, redFar);
		// Depth-off detects reordered commands; read/write also checks depth state.
		TestWorldEffectWorldOrdering(renderer, readPixels, redFar, greenNear, UiDepthMode::Off);
		TestWorldEffectWorldOrdering(renderer, readPixels, redFar, greenNear, UiDepthMode::ReadWrite);
		TestScreenProjectedScissorSnapshots(renderer, readPixels);
		TestUiTextureUpdateBarrier(renderer, readPixels);
		TestDepthVisibilityReplayOrdering(renderer, readPixels, redFar);

		greenNear.Shutdown();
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
