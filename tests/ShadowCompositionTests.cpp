#include "render/scene/RenderSystem.h"
#include "presentation/PresentationSettings.h"
#include "render/resources/CaptureImage.h"
#include "RenderTestMain.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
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
	using Pixels = std::vector<unsigned char>;
	constexpr int kSize = 64;

	void Require(bool condition, const char *message)
	{
		if(!condition) throw std::runtime_error(message);
	}

	// Screen-space effects would darken the receiver independently of its
	// directional visibility; the fixture isolates the shadow composition.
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

	void AddQuad(std::vector<WorldVertex> &vertices, std::vector<unsigned int> &indices, float extent,
		float height, short light)
	{
		const auto first = static_cast<unsigned int>(vertices.size());
		for(const auto &position : std::array<std::array<float, 2>, 4>{{
			{{-extent, -extent}}, {{extent, -extent}}, {{-extent, extent}}, {{extent, extent}}}})
		{
			WorldVertex vertex{};
			vertex.x = position[0]; vertex.y = height; vertex.z = position[1];
			vertex.ny = 1.0f;
			vertex.light[0] = vertex.light[1] = vertex.light[2] = light;
			vertex.light[3] = 255;
			vertices.push_back(vertex);
		}
		for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u}) indices.push_back(first + offset);
	}

	// Untextured and unbatched: every triangle receives and casts.
	StageMesh MakeSurface(float extent, float height, short light)
	{
		std::vector<WorldVertex> vertices;
		std::vector<unsigned int> indices;
		AddQuad(vertices, indices, extent, height, light);
		std::vector<MeshBatch> batches;
		StageMesh mesh;
		Require(mesh.SetData(vertices, indices, batches), "surface creation failed");
		return mesh;
	}

	// One white-textured material of the given blend that writes depth, as an
	// authored mask material does in the legacy color pass.
	StageMesh MakeMaterial(const EffectMaterial &material, BlendMode blend, float extent, float height, short light)
	{
		std::vector<WorldVertex> vertices;
		std::vector<unsigned int> indices;
		AddQuad(vertices, indices, extent, height, light);
		std::vector<MeshBatch> batches(1);
		batches[0].materialIndex = 0;
		batches[0].firstIndex = 0;
		batches[0].indexCount = static_cast<unsigned int>(indices.size());
		batches[0].legacyMaterial = &material;
		batches[0].descriptor.textureCount = 1;
		batches[0].descriptor.blendMode = blend;
		batches[0].descriptor.writesDepth = true;
		batches[0].descriptor.cullMode = CullMode::None;
		StageMesh mesh;
		Require(mesh.SetData(vertices, indices, batches), "material creation failed");
		return mesh;
	}

	bool Near(const Pixels &a, const Pixels &b, std::size_t pixel, int tolerance)
	{
		for(std::size_t channel = 0; channel < 3; ++channel)
			if(std::abs(int(a[pixel * 4 + channel]) - int(b[pixel * 4 + channel])) > tolerance) return false;
		return true;
	}

	int Red(const Pixels &pixels, std::size_t pixel)
	{
		return pixels[pixel * 4];
	}

	void Run(Priston::Platform::NativeWindowHandle window)
	{
		DisableScreenSpaceEffects();
		const auto texturePath = std::filesystem::temp_directory_path() /
			("pt-mask-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000) + ".bmp");
		struct Cleanup
		{
			std::filesystem::path path;
			~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
		} cleanup{texturePath};
		Require(Capture::Save(texturePath.string(), 2, 2, std::vector<std::uint8_t>(2 * 8, 255), false),
			"mask texture write failed");
		TextureReference texture{};
		std::strncpy(texture.Name, texturePath.string().c_str(), sizeof(texture.Name) - 1);
		EffectMaterial material{};
		material.TextureCounter = 1;
		material.smTexture[0] = &texture;

		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, kSize, kSize, false, 1), "renderer initialization failed");
		const auto upload = [&](ModernStageResources &resource, const StageMesh &mesh, bool textured)
		{
			Require(renderer.UploadStageResources(resource, mesh), "fixture upload failed");
			if(!textured) return;
			Require(renderer.UpdateStageTextures(resource, 0) && resource.BatchTextures()[0].stages[0] != 0,
				"fixture texture is not resident");
		};
		// A strength of 127/255 leaves a fully shadowed white receiver at the
		// display color 128/255 of the dark receiver, which no sun reaches.
		ModernStageResources floor, darkFloor, caster;
		upload(floor, MakeSurface(150, 0, 255), false);
		upload(darkFloor, MakeSurface(150, 0, 128), false);
		upload(caster, MakeSurface(25, 65, 255), false);
		StageShaderConstants constants{};
		constants.worldViewProjection[0] = 1.0f / 180.0f;
		constants.worldViewProjection[9] = 1.0f / 180.0f;
		constants.worldViewProjection[6] = -1.0f / 200.0f;
		constants.worldViewProjection[14] = 0.7f;
		constants.worldViewProjection[15] = 1.0f;
		const FramePointLights lights{};
		const float black[4] = {0, 0, 0, 1};
		const auto sunFrame = [](bool enabled)
		{
			DirectionalShadowFrame sun{};
			sun.enabled = enabled;
			sun.strength = 127.0f / 255.0f;
			sun.lightDirection[0] = 0.8f;
			sun.lightDirection[1] = 0.7f;
			sun.lightDirection[2] = 0.2f;
			return sun;
		};
		const auto frame = [&](bool shadowed, const ModernStageResources &receiver,
			const ModernStageResources *mask, int maskCount)
		{
			Require(renderer.BeginFrame(kSize, kSize, black), "composition frame failed");
			const auto sun = sunFrame(shadowed);
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(receiver, constants, lights, 0, true);
			renderer.DrawMesh(caster, constants, lights, 0, true);
			for(int count = 0; count < maskCount; ++count)
				renderer.DrawMesh(*mask, constants, lights, 0, true);
			renderer.CompleteWorld();
			Pixels pixels;
			int width = 0, height = 0;
			Require(renderer.ReadSceneColor(pixels, width, height) && width == kSize && height == kSize,
				"scene readback failed");
			renderer.EndFrame(kSize, kSize);
			return pixels;
		};

		const auto unshadowed = frame(false, floor, nullptr, 0);
		const auto shadowed = frame(true, floor, nullptr, 0);
		const auto dark = frame(false, darkFloor, nullptr, 0);
		const auto darkened = [&](int x, int y)
		{
			const auto pixel = static_cast<std::size_t>(y) * kSize + x;
			return Red(shadowed, pixel) + 40 < Red(unshadowed, pixel);
		};
		// The receiver texel deepest inside the caster's shadow, in either row order.
		std::size_t probe = 0, shadowPixels = 0;
		int bestDepth = -1;
		for(int y = 0; y < kSize; ++y)
			for(int x = 0; x < kSize; ++x)
			{
				const auto pixel = static_cast<std::size_t>(y) * kSize + x;
				if(!darkened(x, y)) continue;
				++shadowPixels;
				int depth = 0;
				while(depth < kSize)
				{
					bool inside = true;
					for(int dy = -depth - 1; dy <= depth + 1 && inside; ++dy)
						for(int dx = -depth - 1; dx <= depth + 1 && inside; ++dx)
						{
							const int nx = x + dx, ny = y + dy;
							inside = nx >= 0 && ny >= 0 && nx < kSize && ny < kSize && darkened(nx, ny);
						}
					if(!inside) break;
					++depth;
				}
				if(depth > bestDepth)
				{
					bestDepth = depth;
					probe = pixel;
				}
			}
		std::printf("shadow pixels=%zu probe=%zu depth=%d unshadowed=%d shadowed=%d dark=%d\n",
			shadowPixels, probe, bestDepth, Red(unshadowed, probe), Red(shadowed, probe), Red(dark, probe));
		Require(shadowPixels > 30 && bestDepth >= 2, "caster did not shadow the receiver");
		Require(Near(shadowed, dark, probe, 2), "receiver did not get its directional shadow");

		for(const auto &[mode, light] : {std::pair<BlendMode, short>{BlendMode::Shadow, 128},
			std::pair<BlendMode, short>{BlendMode::InverseShadow, 200}})
		{
			ModernStageResources mask;
			upload(mask, MakeMaterial(material, mode, 150, 0.5f, light), true);
			const auto once = frame(true, floor, &mask, 1);
			const auto darkOnce = frame(false, darkFloor, &mask, 1);
			const auto twice = frame(true, floor, &mask, 2);
			const auto darkTwice = frame(false, darkFloor, &mask, 2);
			std::printf("blend=%u composed=%d/%d (shadowed/unshadowed receiver), overlapped=%d/%d\n",
				static_cast<unsigned>(mode), Red(once, probe), Red(darkOnce, probe), Red(twice, probe),
				Red(darkTwice, probe));
			Require(Red(once, probe) + 10 < Red(shadowed, probe), "shadow mask did not darken the receiver");
			Require(Near(once, darkOnce, probe, 2), "shadow mask applied directional visibility a second time");
			Require(Red(twice, probe) + 10 < Red(once, probe), "authored overlapping masks were discarded");
			Require(Near(twice, darkTwice, probe, 2), "overlapping masks did not multiply");
			mask.Shutdown();
		}

		for(const auto mode : {BlendMode::Shadow, BlendMode::InverseShadow, BlendMode::Opaque, BlendMode::Alpha})
		{
			ModernStageResources surface;
			upload(surface, MakeMaterial(material, mode, 25, 65, 255), true);
			Require(renderer.BeginFrame(kSize, kSize, black), "caster frame failed");
			const auto sun = sunFrame(true);
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(surface, constants, lights, 0, true);
			renderer.CompleteWorld();
			const auto draws = renderer.Statistics().shadowDraws;
			std::vector<float> depth;
			int size = 0;
			Require(renderer.ReadDirectionalShadowDepth(0, depth, size) && size > 0, "caster depth readback failed");
			renderer.EndFrame(kSize, kSize);
			const float nearest = *std::min_element(depth.begin(), depth.end());
			const bool maskMaterial = mode == BlendMode::Shadow || mode == BlendMode::InverseShadow;
			std::printf("blend=%u casterDraws=%llu nearestDepth=%f\n", static_cast<unsigned>(mode),
				static_cast<unsigned long long>(draws), nearest);
			Require(maskMaterial ? nearest > 0.999f && draws == 0 : nearest < 0.99f && draws > 0,
				"shadow mask became an occluder or a real surface stopped casting");
			surface.Shutdown();
		}

		ModernStageResources occluder;
		upload(occluder, MakeMaterial(material, BlendMode::Opaque, 25, 65, 255), true);
		std::vector<float> cascadeDepth[2];
		for(int scissored = 0; scissored < 2; ++scissored)
		{
			Require(renderer.BeginFrame(kSize, kSize, black), "scissor caster frame failed");
			const auto sun = sunFrame(true);
			renderer.SetDirectionalShadowFrame(&sun);
			if(scissored)
				renderer.SetScissorRect(true, 3, 5, 7, 9);
			renderer.DrawMesh(occluder, constants, lights, 0, true);
			renderer.CompleteWorld();
			int size = 0;
			Require(renderer.ReadDirectionalShadowDepth(0, cascadeDepth[scissored], size) && size > 0,
				"scissor caster depth readback failed");
			renderer.SetScissorRect(false, 0, 0, 0, 0);
			renderer.EndFrame(kSize, kSize);
		}
		Require(cascadeDepth[0] == cascadeDepth[1], "scene scissor clipped the shadow cascade");
		occluder.Shutdown();
		caster.Shutdown();
		darkFloor.Shutdown();
		floor.Shutdown();
		renderer.Shutdown();
	}
}

int main()
{
	return RunRenderTest(L"Shadow composition", kSize, kSize, Run);
}
