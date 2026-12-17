#include "render/scene/RenderSystem.h"
#include "render/settings/GraphicsSettings.h"
#include "RenderTestMain.h"
#include <smLib3d/Library.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash"); }
DWORD dwPlayTime = 0;

namespace
{
	using namespace Priston::Render;
	constexpr int kSize = 128;
	constexpr unsigned int kActors = 100, kBones = 16, kTrianglesPerBone = 4;
	// World units per clip unit of the orthographic camera.
	constexpr float kCameraScale = 128.0f;
	// Twin joints sit this far on either side of a bone in every axis. Their
	// blend is exactly the bone, while the bounds they imply reach every view.
	constexpr double kTwinReach = 16384.0;

	void Require(bool value, const char *message)
	{
		if(!value) throw std::runtime_error(message);
	}

	// The fixture counts world and cascade draws only: no camera depth pass.
	void DisableScreenSpaceEffects()
	{
		auto settings = Priston::Render::CurrentGraphicsSettings();
		settings.antiAliasing = Priston::Render::AntiAliasing::Off;
		settings.ambientOcclusion = settings.contactShadows = false;
		settings.screenReflections = settings.localProbes = settings.depthOfField = false;
		settings.cameraMotionBlur = false;
		settings.volumetric = Priston::Render::VolumetricQuality::Off;
		Priston::Render::SetGraphicsSettings(settings);
	}

	// Sixteen bones, each owning four stacked white triangles. A twin actor
	// weights every vertex half to each of two joints instead of one.
	std::shared_ptr<const smLib3d::Model> MakeActor(bool twin)
	{
		smLib3d::Asset asset;
		asset.nodes.resize(twin ? kBones * 2 : kBones);
		for(auto &node : asset.nodes) node.joint = true;
		smLib3d::Texture texture;
		texture.encodedImage = smLib3d::EncodePng(smLib3d::Image{1, 1, std::vector<std::uint8_t>(4, 255), false});
		asset.textures.push_back(std::move(texture));
		asset.materials.resize(1);
		asset.materials[0].model = smLib3d::MaterialModel::Priston;
		asset.materials[0].doubleSided = true;
		smLib3d::TextureBinding binding;
		binding.texture = 0;
		binding.semantic = smLib3d::TextureSemantic::BaseColor;
		asset.materials[0].textures.push_back(binding);
		asset.meshes.resize(1);
		auto &mesh = asset.meshes[0];
		mesh.node = 0;
		for(unsigned int bone = 0; bone < kBones; ++bone)
		{
			if(twin)
			{
				mesh.influences.push_back({bone * 2, 0.5});
				mesh.influences.push_back({bone * 2 + 1, 0.5});
			}
			else mesh.influences.push_back({bone, 1.0});
			for(unsigned int triangle = 0; triangle < kTrianglesPerBone; ++triangle)
				for(unsigned int corner = 0; corner < 3; ++corner)
				{
					mesh.indices.push_back(static_cast<smLib3d::Index>(mesh.positions.size()));
					mesh.positions.push_back({float(bone % 4) * 6.0f + (corner == 1 ? 4.5f : 0.0f),
						float(bone / 4) * 6.0f + (corner == 2 ? 4.5f : 0.0f), float(triangle) * 0.25f});
					mesh.skin.push_back(twin ? smLib3d::InfluenceRange{bone * 2, 2} : smLib3d::InfluenceRange{bone, 1});
				}
		}
		const auto vertices = mesh.positions.size();
		mesh.normals.assign(vertices, {0, 0, -1});
		mesh.colors.assign(vertices, {1, 1, 1, 1});
		mesh.uvSets.assign(1, std::vector<smLib3d::Vec2f>(vertices));
		mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), 0}};
		return std::make_shared<const smLib3d::Model>(std::move(asset));
	}

	struct Population
	{
		std::array<std::array<double, 3>, kActors> origins{};
	};

	// Twenty actors on camera, seventy beside it within the cascades and ten
	// outside every light volume; integral origins keep twin translations exact.
	Population PartialPopulation()
	{
		Population population;
		for(unsigned int actor = 0; actor < kActors; ++actor)
		{
			auto &origin = population.origins[actor];
			if(actor < 20)
				origin = {-100.0 + (actor % 5) * 48.0, -100.0 + (actor / 5) * 55.0, 0};
			else if(actor < 90)
				origin = {200.0 + (actor - 20) * 13.0, -100.0 + ((actor - 20) % 4) * 55.0, 0};
			else
				origin = {6000.0 + (actor - 90) * 32.0, 0, 0};
			origin[2] = actor * 0.5;
		}
		return population;
	}

	Population VisiblePopulation()
	{
		Population population;
		for(unsigned int actor = 0; actor < kActors; ++actor)
			population.origins[actor] = {-120.0 + (actor % 10) * 24.0, -120.0 + (actor / 10) * 24.0, actor * 0.5};
		return population;
	}

	struct Actors
	{
		std::shared_ptr<const smLib3d::Model> model;
		ActorFrameMesh mesh;
		std::unique_ptr<smLib3d::Pose> pose;
		std::vector<ModernActorResources> resources = std::vector<ModernActorResources>(kActors);
		bool twin = false;

		void Initialize(bool twinJoints)
		{
			twin = twinJoints;
			model = MakeActor(twin);
			mesh.InitializeAsset(model, {});
			pose = std::make_unique<smLib3d::Pose>(model);
		}

		// Every bone turns about the actor origin; twin joints add and subtract
		// the same reach, so the blended transform is the bone's exactly.
		void Pose(ModernRenderSystem &renderer, unsigned int actor, const std::array<double, 3> &origin,
			unsigned int frame)
		{
			for(unsigned int bone = 0; bone < kBones; ++bone)
			{
				const double angle = (frame + bone) * 0.01;
				smLib3d::Matrix matrix;
				matrix(0, 0) = matrix(1, 1) = std::cos(angle);
				matrix(1, 0) = std::sin(angle);
				matrix(0, 1) = -matrix(1, 0);
				for(unsigned int side = 0; side < (twin ? 2u : 1u); ++side)
				{
					const double reach = twin ? (side ? -kTwinReach : kTwinReach) : 0.0;
					for(unsigned int axis = 0; axis < 3; ++axis) matrix(axis, 3) = origin[axis] + reach;
					pose->SetNodeWorldTransform(twin ? bone * 2 + side : bone, matrix);
				}
			}
			const POINT3D light{0, fONE, 0};
			Require(renderer.UpdateActorResources(resources[actor], mesh, *pose, light, 1, frame) &&
				resources[actor].IsSkinned(), "actor did not take GPU skinning");
		}

		void Shutdown()
		{
			for(auto &resource : resources) resource.Shutdown();
		}
	};

	struct FrameResult
	{
		std::vector<unsigned char> camera;
		std::array<std::vector<float>, kDirectionalShadowCascadeCount> cascades;
		DrawStatistics statistics;
	};

	struct Fixture
	{
		ModernRenderSystem renderer;
		Actors actors, twins;
		StageShaderConstants constants{};

		void Initialize(Priston::Platform::NativeWindowHandle window)
		{
			DisableScreenSpaceEffects();
			Require(renderer.Initialize(window, kSize, kSize, false, 1), "renderer initialization failed");
			for(auto *set : {&actors, &twins})
			{
				set->Initialize(set == &twins);
				const auto population = PartialPopulation();
				for(unsigned int actor = 0; actor < kActors; ++actor)
					set->Pose(renderer, actor, population.origins[actor], 0);
			}
			renderer.FinishAssetTextures();
			for(auto *set : {&actors, &twins})
				for(auto &resource : set->resources)
				{
					renderer.UpdateActorTextures(resource, 0);
					Require(!resource.BatchTextures().empty() && resource.BatchTextures()[0].stages[0] != 0,
						"actor texture is not resident");
				}
			constants.worldViewProjection[0] = constants.worldViewProjection[5] = 1.0f / kCameraScale;
			constants.worldViewProjection[10] = 1.0f / 4096.0f;
			constants.worldViewProjection[14] = 0.5f;
			constants.worldViewProjection[15] = 1.0f;
		}

		// Each pose is evaluated once and reused by the camera and all three
		// cascades, as the game's frame ownership does.
		FrameResult Frame(Actors &set, const Population &population, unsigned int frame, int focusX,
			std::initializer_list<unsigned int> cascades, int onlyActor = -1)
		{
			for(unsigned int actor = 0; actor < kActors; ++actor)
				if(onlyActor < 0 || actor == static_cast<unsigned int>(onlyActor))
					set.Pose(renderer, actor, population.origins[actor], frame);
			const float black[4] = {0, 0, 0, 1};
			Require(renderer.BeginFrame(kSize, kSize, black), "frame begin failed");
			DirectionalShadowFrame sun{};
			sun.enabled = true;
			sun.strength = 0.5f;
			sun.lightDirection[0] = 0.0f;
			sun.lightDirection[1] = 0.5f;
			sun.lightDirection[2] = -1.0f;
			sun.focus = POINT3D{focusX * fONE, 0, 0};
			renderer.SetDirectionalShadowFrame(&sun);
			const FramePointLights lights{};
			for(unsigned int actor = 0; actor < kActors; ++actor)
			{
				if(onlyActor >= 0 && actor != static_cast<unsigned int>(onlyActor)) continue;
				const auto &origin = population.origins[actor];
				const float anchor[3] = {float(origin[0]), float(origin[1]), float(origin[2])};
				renderer.DrawMesh(set.resources[actor], constants, lights, anchor, frame, true);
			}
			renderer.CompleteWorld();
			FrameResult result;
			int width = 0, height = 0;
			Require(renderer.ReadSceneColor(result.camera, width, height) && width == kSize && height == kSize,
				"camera readback failed");
			for(const unsigned int cascade : cascades)
			{
				int size = 0;
				Require(renderer.ReadDirectionalShadowDepth(cascade, result.cascades[cascade], size) && size > 0,
					"cascade readback failed");
			}
			result.statistics = renderer.Statistics();
			renderer.EndFrame(kSize, kSize);
			return result;
		}

		void Shutdown()
		{
			actors.Shutdown();
			twins.Shutdown();
			renderer.Shutdown();
		}
	};

	// Focus 0: the near cascade holds the camera's actors and its neighbours.
	// Focus -1300: no actor lies inside the near or middle cascade's core, which
	// the next cascade leaves to it, so the middle and far cascades are complete.
	constexpr int kNearFocus = 0, kOuterFocus = -1300;

	void RequireSame(const FrameResult &culled, const FrameResult &reference,
		std::initializer_list<unsigned int> cascades, const char *message)
	{
		Require(culled.camera == reference.camera, message);
		for(const unsigned int cascade : cascades)
			Require(!culled.cascades[cascade].empty() && culled.cascades[cascade] == reference.cascades[cascade], message);
	}

	void Run(Priston::Platform::NativeWindowHandle window)
	{
		auto fixture = std::make_unique<Fixture>();
		fixture->Initialize(window);
		const auto partial = PartialPopulation();
		const auto reference = fixture->Frame(fixture->twins, partial, 0, kNearFocus, {0});
		const auto optimized = fixture->Frame(fixture->actors, partial, 0, kNearFocus, {0});
		const auto &before = reference.statistics, &after = optimized.statistics;
		std::printf("reference/culled world=%llu/%llu rejected=%llu/%llu shadows=%llu/%llu "
			"skinnedShadowRejected=%llu/%llu paletteUpdates=%llu/%llu paletteBytes=%llu/%llu\n",
			(unsigned long long)before.submittedDraws, (unsigned long long)after.submittedDraws,
			(unsigned long long)before.rejectedBatches, (unsigned long long)after.rejectedBatches,
			(unsigned long long)before.shadowDraws, (unsigned long long)after.shadowDraws,
			(unsigned long long)before.skinnedShadowRejected, (unsigned long long)after.skinnedShadowRejected,
			(unsigned long long)before.actorPaletteUpdates, (unsigned long long)after.actorPaletteUpdates,
			(unsigned long long)before.actorPaletteBytes, (unsigned long long)after.actorPaletteBytes);
		Require(std::any_of(optimized.camera.begin(), optimized.camera.end(), [](unsigned char value) { return value != 0; }),
			"fixture did not draw visible actors");
		Require(before.submittedDraws == kActors && before.rejectedBatches == 0,
			"the twin reference was culled");
		RequireSame(optimized, reference, {0}, "animated camera/cascade clipping changed pixels or depth");
		Require(after.submittedDraws < before.submittedDraws && after.shadowDraws < before.shadowDraws,
			"bounds failed to eliminate clipped draws");
		const auto boneCount = static_cast<std::uint64_t>(fixture->actors.resources[0].BoneCount());
		// The frame's poses upload once each, in one allocation before the passes record, whatever the passes cull.
		Require(after.actorPaletteUpdates <= kActors && before.actorPaletteUpdates <= kActors &&
			after.actorPaletteBytes <= kActors * boneCount * kSkinningPaletteFloats * sizeof(float),
			"a pose uploaded its palette more than once in a frame");
		Require(after.shadowDraws > after.submittedDraws * 3, "off-camera shadow casters disappeared");
		// Without reuse every cascade draw would upload its palette again.
		Require(after.actorPaletteUpdates < after.submittedDraws * 2 + after.shadowDraws,
			"Cascades did not reuse captured position palettes");

		const auto visible = VisiblePopulation();
		std::vector<unsigned char> firstPose;
		for(const auto *population : {&partial, &visible})
			for(unsigned int frame : {1u, 37u, 140u})
			{
				const auto culled = fixture->Frame(fixture->actors, *population, frame, kNearFocus, {0});
				RequireSame(culled, fixture->Frame(fixture->twins, *population, frame, kNearFocus, {0}), {0},
					"animation or visibility population changed camera/near cascade pixels");
				const auto outer = fixture->Frame(fixture->actors, *population, frame, kOuterFocus, {1, 2});
				RequireSame(outer, fixture->Frame(fixture->twins, *population, frame, kOuterFocus, {1, 2}), {1, 2},
					"animation or visibility population changed camera/outer cascade pixels");
				if(firstPose.empty()) firstPose = culled.camera;
				else if(population == &partial && frame == 140)
					Require(culled.camera != firstPose, "animation did not reach the camera");
			}

		// One fully clipped actor: nothing draws it in either color or light pass; its pose is among the frame's
		// palettes, uploaded once before the passes cull it.
		const auto clipped = fixture->Frame(fixture->actors, partial, 0, kNearFocus, {}, kActors - 1);
		Require(clipped.statistics.submittedDraws == 0 && clipped.statistics.shadowDraws == 0 &&
			clipped.statistics.actorPaletteUpdates <= 1, "an empty actor draw uploaded palettes of its own");
		fixture->Shutdown();
	}
}

int main()
{
	return RunRenderTest(L"Skinned visibility", kSize, kSize, Run);
}
