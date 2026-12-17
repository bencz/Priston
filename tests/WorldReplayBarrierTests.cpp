#include "render/scene/ProjectedPrimitive.h"
#include "render/scene/RenderMesh.h"
#include "render/scene/RenderSystem.h"
#include "RenderTestMain.h"

#include <array>
#include <iterator>
#include <cstdlib>
#include <algorithm>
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

	void Require(bool condition, const char *message)
	{
		if(!condition)
			throw std::runtime_error(message);
	}

	// A scene pixel as the presentation shows it. The readback replays pending
	// commands and completes the GPU's work; rows 15 and 16 are the middle in
	// either row order.
	std::array<unsigned char, 4> ReadPixel(ModernRenderSystem &renderer, int x, int y)
	{
		std::vector<unsigned char> rgba;
		int width = 0, height = 0;
		if(!renderer.ReadSceneColor(rgba, width, height) || width != 32 || height != 32)
			throw std::runtime_error("scene readback failed");
		const auto offset = (static_cast<std::size_t>(y) * 32 + x) * 4;
		return {rgba[offset], rgba[offset + 1], rgba[offset + 2], rgba[offset + 3]};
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
	}

	void TestClearDepthBarrier(ModernRenderSystem &renderer,
		ModernStageResources &redNear, const ModernStageResources &blueFar)
	{
		Begin(renderer);
		Draw(renderer, redNear);
		// The queued command must retain its own GPU lease after the caller releases
		// the resource, before the queued depth clear and draw execute.
		redNear.Shutdown();
		renderer.ClearDepth();
		renderer.FlushWorld();
		RequireMostly(ReadPixel(renderer, 16, 16), 0,
			"queued world geometry disappeared when its source was released");
		Draw(renderer, blueFar);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(renderer, 16, 16), 2,
			"ClearDepth did not separate queued depth-tested world draws");
		renderer.EndFrame(32, 32);
	}

	void TestScissorBarrier(ModernRenderSystem &renderer,
		const ModernStageResources &red, const ModernStageResources &blue)
	{
		Begin(renderer);
		Draw(renderer, red);
		renderer.SetScissorRect(true, 0, 0, 16, 32);
		Draw(renderer, blue);
		renderer.SetScissorRect(false, 0, 0, 0, 0);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(renderer, 8, 16), 2,
			"scissor-enable barrier did not restrict the following queued draw");
		RequireMostly(ReadPixel(renderer, 24, 16), 0,
			"scissor-disable barrier did not preserve the earlier full-screen draw");
		renderer.EndFrame(32, 32);
	}

	void TestClearSceneBarrier(ModernRenderSystem &renderer,
		const ModernStageResources &red)
	{
		Begin(renderer);
		Draw(renderer, red);
		const float black[4] = {0, 0, 0, 1};
		Require(renderer.ClearScene(32, 32, black), "ClearScene failed");
		renderer.FlushWorld();
		const auto pixel = ReadPixel(renderer, 16, 16);
		Require(pixel[0] < 10 && pixel[1] < 10 && pixel[2] < 10,
			"ClearScene did not clear the already queued world draw");
		renderer.EndFrame(32, 32);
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

	void TestWorldEffectWorldOrdering(ModernRenderSystem &renderer,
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
		RequireMostly(ReadPixel(renderer, 8, 16), 2,
			"screen command was lost or its caller-owned vertices were not captured");
		RequireMostly(ReadPixel(renderer, 24, 16), 1,
			"world, screen, world submissions did not preserve depth-aware ordering");
		renderer.EndFrame(32, 32);
	}

	void TestScreenProjectedScissorSnapshots(ModernRenderSystem &renderer)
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
		RequireMostly(ReadPixel(renderer, 4, 16), 2,
			"screen primitive was not captured before caller vertex mutation");
		RequireMostly(ReadPixel(renderer, 12, 16), 1,
			"projected primitive was not captured before caller state mutation");
		const auto right = ReadPixel(renderer, 20, 16);
		Require(right[0] < 15 && right[1] < 15 && right[2] < 15,
			"scissor state did not constrain queued screen and projected primitives");
		renderer.EndFrame(32, 32);
	}

	void TestUiTextureUpdateBarrier(ModernRenderSystem &renderer)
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
		RequireMostly(ReadPixel(renderer, 8, 16), 0,
			"UpdateUiTexture changed pixels submitted before its ordering barrier");
		RequireMostly(ReadPixel(renderer, 24, 16), 1,
			"UpdateUiTexture did not affect pixels submitted after its ordering barrier");
		renderer.EndFrame(32, 32);
	}

	// Six quads over the whole target alternating two textures. Adding blends draw once per texture with the image
	// the textures' own order gives; alpha blends keep their order, one draw each.
	std::array<unsigned char, 4> DrawAlternating(ModernRenderSystem &renderer, const int (&textures)[2],
		const int (&order)[6], UiBlendMode blend, unsigned int color, std::size_t expectedDraws, const char *message)
	{
		Begin(renderer);
		ProjectedPrimitiveState state{};
		state.cullMode = CullMode::None;
		state.textureStages[0].enabled = true;
		const auto quad = MakeProjectedQuad(0, 0, 32, 32, 0.5f, color);
		for(const int texture : order)
		{
			int ids[kMaxMaterialTextureStages];
			std::fill(std::begin(ids), std::end(ids), -1);
			ids[0] = textures[texture];
			renderer.DrawProjectedTriangles(quad.data(), quad.size(), ids, state, blend, UiDepthMode::Read, 0.0f, 32, 32);
		}
		const auto pixel = ReadPixel(renderer, 16, 16);
		Require(renderer.ProjectedStatistics().draws == expectedDraws, message);
		renderer.EndFrame(32, 32);
		return pixel;
	}

	void TestCommutativeProjectedGrouping(ModernRenderSystem &renderer)
	{
		const unsigned char red[] = {255, 0, 0, 255};
		const unsigned char green[] = {0, 255, 0, 255};
		const int textures[2] = {renderer.CreateUiTexture("commutative-red", red, 1, 1),
			renderer.CreateUiTexture("commutative-green", green, 1, 1)};
		Require(textures[0] >= 0 && textures[1] >= 0, "UI texture creation failed");
		const int alternating[6] = {0, 1, 0, 1, 0, 1}, grouped[6] = {0, 0, 0, 1, 1, 1};
		const auto mixed = DrawAlternating(renderer, textures, alternating, UiBlendMode::Lamp, 0x40ffffffu, 2,
			"alternating adding blends did not draw once per texture");
		const auto sorted = DrawAlternating(renderer, textures, grouped, UiBlendMode::Lamp, 0x40ffffffu, 2,
			"grouped adding blends did not draw once per texture");
		for(int channel = 0; channel < 3; ++channel)
			Require(std::abs(int(mixed[channel]) - int(sorted[channel])) <= 1,
				"grouping adding blends changed the image");
		Require(mixed[0] > 100 && mixed[1] > 100 && mixed[2] < 15, "adding blends lost a texture's light");
		const auto last = DrawAlternating(renderer, textures, alternating, UiBlendMode::Alpha, 0xffffffffu, 6,
			"alternating alpha blends were grouped");
		RequireMostly(last, 1, "alpha blends did not keep their order");
	}

	void TestDepthVisibilityReplayOrdering(ModernRenderSystem &renderer, const ModernStageResources &redBlocker)
	{
		constexpr std::uint64_t kBlockedKey = 0x4001u;
		constexpr std::uint64_t kVisibleKey = 0x4002u;

		Begin(renderer);
		Draw(renderer, redBlocker);
		renderer.TestDepthVisibility(kBlockedKey, 16.0f, 16.0f, 0.9f, 32, 32);
		Require(renderer.Statistics().submittedDraws == 0,
			"TestDepthVisibility replayed queued world rendering before its explicit barrier");
		renderer.ClearDepth();
		renderer.TestDepthVisibility(kVisibleKey, 16.0f, 16.0f, 0.9f, 32, 32);
		// The readback completes the GPU's work, so the queries' results are ready
		// next frame; the game never waits for them.
		RequireMostly(ReadPixel(renderer, 16, 16), 0,
			"depth-visibility probes changed scene color or lost the preceding world draw");
		renderer.EndFrame(32, 32);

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
		renderer.EndFrame(32, 32);
	}

	void TestEndFrameUiOrdering(ModernRenderSystem &renderer,
		const ModernStageResources &red)
	{
		Begin(renderer);
		const UiDrawList overlay = GreenOverlay();
		renderer.SubmitUi(&overlay);
		Draw(renderer, red);
		renderer.CaptureNextComposition(true);
		renderer.EndFrame(32, 32);
		std::vector<unsigned char> rgba;
		int width = 0, height = 0;
		Require(renderer.CapturedComposition(rgba, width, height) && width == 32 && height == 32,
			"presentation capture failed");
		const auto offset = (static_cast<std::size_t>(16) * 32 + 16) * 4;
		RequireMostly({rgba[offset], rgba[offset + 1], rgba[offset + 2], rgba[offset + 3]}, 1,
			"EndFrame did not composite deferred UI over queued world rendering");
	}

	void TestFlushUiBarrier(ModernRenderSystem &renderer,
		const ModernStageResources &red)
	{
		Begin(renderer);
		Draw(renderer, red);
		const UiDrawList overlay = GreenOverlay();
		renderer.SubmitUi(&overlay);
		renderer.FlushUi(32, 32);
		renderer.FlushWorld();
		RequireMostly(ReadPixel(renderer, 16, 16), 1,
			"FlushUi did not draw UI after flushing queued world rendering");
		renderer.EndFrame(32, 32);
	}

	void RunTests(Priston::Platform::NativeWindowHandle window)
	{
		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, 32, 32, false, 1), "render system initialization failed");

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

		TestClearDepthBarrier(renderer, redNear, blueFar);
		TestScissorBarrier(renderer, redFar, blueNear);
		TestClearSceneBarrier(renderer, redFar);
		TestEndFrameUiOrdering(renderer, redFar);
		TestFlushUiBarrier(renderer, redFar);
		// Depth-off detects reordered commands; read/write also checks depth state.
		TestWorldEffectWorldOrdering(renderer, redFar, greenNear, UiDepthMode::Off);
		TestWorldEffectWorldOrdering(renderer, redFar, greenNear, UiDepthMode::ReadWrite);
		TestScreenProjectedScissorSnapshots(renderer);
		TestUiTextureUpdateBarrier(renderer);
		TestCommutativeProjectedGrouping(renderer);
		TestDepthVisibilityReplayOrdering(renderer, redFar);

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
	return RunRenderTest(L"World replay barriers", 32, 32, RunTests);
}
