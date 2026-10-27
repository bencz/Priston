#include "render/scene/RenderSystem.h"
#include "presentation/PresentationSettings.h"
#include "render/resources/CaptureImage.h"
#include "RenderTestMain.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
	using namespace Priston::Render;
	constexpr int kSize = 64;
	// World units per clip unit of the camera.
	constexpr float kScale = 100.0f;

	void Require(bool value, const char *message)
	{
		if(!value) throw std::runtime_error(message);
	}

	// The fixture counts world and cascade draws only: no camera depth pass.
	void DisableScreenSpaceEffects()
	{
		auto settings = Priston::Presentation::CurrentGraphicsSettings();
		settings.antiAliasing = Priston::Presentation::AntiAliasing::Off;
		settings.ambientOcclusion = settings.contactShadows = false;
		settings.screenReflections = settings.localProbes = settings.depthOfField = false;
		settings.cameraMotionBlur = false;
		settings.volumetric = Priston::Presentation::VolumetricQuality::Off;
		Priston::Presentation::SetGraphicsSettings(settings);
	}

	StageShaderConstants Matrix(float translateX)
	{
		StageShaderConstants constants{};
		for(int axis = 0; axis < 3; ++axis) constants.worldViewProjection[axis * 5] = 1.0f / kScale;
		constants.worldViewProjection[15] = 1.0f;
		constants.worldViewProjection[12] = translateX;
		return constants;
	}

	// One bounded, textured, depth-writing triangle in front of the camera; the
	// stage upload derives its bounds from the vertices.
	StageMesh MakeMesh(const EffectMaterial &material)
	{
		std::vector<WorldVertex> vertices(3);
		vertices[0].x = -22; vertices[0].y = -18;
		vertices[1].x = 22; vertices[1].y = -18;
		vertices[2].x = 0; vertices[2].y = 24;
		for(WorldVertex &vertex : vertices)
		{
			vertex.z = 35; vertex.nz = 1.0f;
			vertex.light[0] = 255; vertex.light[1] = 80; vertex.light[2] = 40; vertex.light[3] = 255;
		}
		std::vector<unsigned int> indices{0, 1, 2};
		std::vector<MeshBatch> batches(1);
		MeshBatch &batch = batches[0];
		batch.materialIndex = 0; batch.firstIndex = 0; batch.indexCount = 3;
		batch.legacyMaterial = &material;
		batch.descriptor.textureCount = 1; batch.descriptor.writesDepth = true;
		batch.descriptor.cullMode = CullMode::None;
		StageMesh mesh;
		Require(mesh.SetData(vertices, indices, batches), "clip-volume mesh setup failed");
		return mesh;
	}

	bool IsBlack(const std::vector<unsigned char> &pixels)
	{
		// Row 32 lies inside the triangle in either row order.
		const std::size_t offset = (32u * kSize + 32u) * 4u;
		return pixels[offset] < 8 && pixels[offset + 1] < 8 && pixels[offset + 2] < 8;
	}

	void Run(Priston::Platform::NativeWindowHandle window)
	{
		DisableScreenSpaceEffects();
		const auto texturePath = std::filesystem::temp_directory_path() /
			("pt-clip-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000) + ".bmp");
		struct Cleanup
		{
			std::filesystem::path path;
			~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
		} cleanup{texturePath};
		Require(Capture::Save(texturePath.string(), 2, 2, std::vector<std::uint8_t>(2 * 8, 255), false),
			"white texture write failed");
		TextureReference texture{};
		std::strncpy(texture.Name, texturePath.string().c_str(), sizeof(texture.Name) - 1);
		EffectMaterial material{};
		material.TextureCounter = 1;
		material.smTexture[0] = &texture;

		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, kSize, kSize, false, 1), "renderer initialization failed");
		ModernStageResources resource;
		Require(renderer.UploadStageResources(resource, MakeMesh(material)), "clip-volume mesh upload failed");
		Require(renderer.UpdateStageTextures(resource, 0) && resource.BatchTextures()[0].stages[0] != 0,
			"white texture is not resident");
		const FramePointLights lights{};
		const float black[4] = {0, 0, 0, 1};

		const auto worldFrame = [&](float translateX)
		{
			Require(renderer.BeginFrame(kSize, kSize, black), "world frame begin failed");
			renderer.DrawMesh(resource, Matrix(translateX), lights, 0, true);
			renderer.CompleteWorld();
			std::vector<unsigned char> pixels;
			int width = 0, height = 0;
			Require(renderer.ReadSceneColor(pixels, width, height) && width == kSize && height == kSize,
				"scene pixel readback failed");
			renderer.EndFrame(kSize, kSize);
			return pixels;
		};
		Require(!IsBlack(worldFrame(0.0f)), "inside bounded world batch did not change the scene");
		Require(renderer.Statistics().submittedDraws == 1 && renderer.Statistics().rejectedBatches == 0,
			"inside bounded world batch did not submit exactly once");
		Require(IsBlack(worldFrame(3.0f)), "outside bounded world batch changed the scene");
		Require(renderer.Statistics().submittedDraws == 0 && renderer.Statistics().rejectedBatches == 1,
			"outside bounded world batch was not rejected");
		Require(!IsBlack(worldFrame(0.0f)), "matrix change back inside did not restore bounded world rendering");
		Require(renderer.Statistics().submittedDraws == 1 && renderer.Statistics().rejectedBatches == 0,
			"bounded world batch back inside was not submitted");

		// The cascades follow the shadow focus: far from it, every light volume
		// excludes the caster. The light's x axis is the world's, so the snapped
		// cascade matrices return exactly with the focus.
		struct Cascades
		{
			std::array<std::vector<float>, kDirectionalShadowCascadeCount> depth;
			std::uint64_t draws = 0;
		};
		const auto shadowFrame = [&](int focusX)
		{
			Require(renderer.BeginFrame(kSize, kSize, black), "shadow frame begin failed");
			DirectionalShadowFrame sun{};
			sun.enabled = true;
			sun.strength = 0.5f;
			sun.lightDirection[0] = 0.0f;
			sun.lightDirection[1] = 0.5f;
			sun.lightDirection[2] = -1.0f;
			sun.focus = POINT3D{focusX * fONE, 0, 0};
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(resource, Matrix(0.0f), lights, 0, true);
			renderer.CompleteWorld();
			Cascades cascades;
			cascades.draws = renderer.Statistics().shadowDraws;
			for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
			{
				int size = 0;
				Require(renderer.ReadDirectionalShadowDepth(cascade, cascades.depth[cascade], size) && size > 0,
					"shadow depth readback failed");
			}
			renderer.EndFrame(kSize, kSize);
			return cascades;
		};
		const auto nearest = [](const std::vector<float> &depth) { return *std::min_element(depth.begin(), depth.end()); };
		const auto inside = shadowFrame(0);
		std::printf("inside shadow draws=%llu nearest depth=%f/%f/%f\n", static_cast<unsigned long long>(inside.draws),
			nearest(inside.depth[0]), nearest(inside.depth[1]), nearest(inside.depth[2]));
		Require(nearest(inside.depth[0]) < 0.99f && inside.draws == 1,
			"inside bounded shadow batch did not write cascade depth");
		const auto outside = shadowFrame(20000);
		for(const auto &depth : outside.depth)
			Require(nearest(depth) > 0.999f, "shadow culling matrix did not leave the cascade depth clear");
		Require(outside.draws == 0, "outside bounded shadow batch was drawn");
		const auto restored = shadowFrame(0);
		Require(restored.depth[0] == inside.depth[0] && restored.draws == 1,
			"returning shadow matrix did not restore cascade depth");

		resource.Shutdown();
		renderer.Shutdown();
	}
}

int main()
{
	return RunRenderTest(L"Clip volume render", kSize, kSize, Run);
}
