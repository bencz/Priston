#include "render/scene/RenderSystem.h"
#include "presentation/PresentationSettings.h"
#include "RenderTestMain.h"
#include "render/resources/CaptureImage.h"
#include "RenderEvidence.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <vector>
#include <cstdio>
#include <cstring>
#include <filesystem>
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

	StageMesh MakeScene()
	{
		std::vector<WorldVertex> vertices;
		std::vector<unsigned int> indices;
		const auto quad = [&](float extent, float height)
		{
			const unsigned int first = static_cast<unsigned int>(vertices.size());
			for(const auto &position : std::array<std::array<float, 2>, 4>{{
				{{-extent, -extent}}, {{extent, -extent}}, {{-extent, extent}}, {{extent, extent}}}})
			{
				WorldVertex vertex{};
				vertex.x = position[0]; vertex.y = height; vertex.z = position[1];
				vertex.ny = 1.0f;
				for(auto &channel : vertex.light) channel = 255;
				vertices.push_back(vertex);
			}
			for(unsigned int offset : {0u, 1u, 2u, 2u, 1u, 3u}) indices.push_back(first + offset);
		};
		quad(150, 0); // Receiver floor.
		quad(25, 65); // Opaque elevated caster.
		StageMesh mesh;
		std::vector<MeshBatch> batches;
		Require(mesh.SetData(vertices, indices, batches), "receiver scene creation failed");
		return mesh;
	}

	void Run(Priston::Platform::NativeWindowHandle window)
	{
		ModernRenderSystem renderer;
		Require(renderer.Initialize(window, 64, 64, false, 1), "renderer initialization failed");
		renderer.SetDiagnosticsEnabled(true);
		const auto mesh = MakeScene();
		ModernStageResources resource;
		Require(renderer.UploadStageResources(resource, mesh), "receiver scene upload failed");
		StageShaderConstants constants{};
		constants.worldViewProjection[0] = 1.0f / 180.0f; // x -> screen x
		constants.worldViewProjection[9] = 1.0f / 180.0f; // z -> screen y
		constants.worldViewProjection[6] = -1.0f / 200.0f; // raised surface is nearer
		constants.worldViewProjection[14] = 0.7f;
		constants.worldViewProjection[15] = 1.0f;
		const FramePointLights lights{};
		const float black[4] = {0, 0, 0, 1};
		using Pixels = std::vector<unsigned char>;
		// The scene drawn so far, as the presentation shows it.
		const auto readScene = [&]
		{
			Pixels pixels;
			int width = 0, height = 0;
			Require(renderer.ReadSceneColor(pixels, width, height) && width == 64 && height == 64,
				"scene readback failed");
			return pixels;
		};
		const auto frame = [&](float sunX, bool earlyFlush, bool enabled, bool lateDraw)
		{
			Require(renderer.BeginFrame(64, 64, black), "receiver frame failed");
			DirectionalShadowFrame sun{};
			sun.enabled = enabled;
			sun.strength = 0.7f;
			sun.lightDirection[0] = sunX;
			sun.lightDirection[1] = 0.7f;
			sun.lightDirection[2] = 0.2f;
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(resource, constants, lights, 0, true);
			if(earlyFlush) renderer.FlushWorld();
			renderer.CompleteWorld();
			if(lateDraw)
			{
				// Model the UI/portrait scope after world completion. It must not
				// inherit shadow receiving just because current-frame maps exist.
				renderer.DrawMesh(resource, constants, lights, 0, true);
				renderer.FlushWorld();
			}
			const auto pixels = readScene();
			renderer.EndFrame(64, 64);
			return pixels;
		};

		const auto morning = frame(0.8f, false, true, false);
		Require(morning == frame(0.8f, false, true, false),
			"first world frame did not receive its own shadow maps/constants");
		const auto smallSunStep = frame(0.79f, false, true, false);
		Require(smallSunStep != morning, "small solar motion did not reach receiver pixels");
		Require(smallSunStep == frame(0.79f, false, true, false), "small solar motion lagged a frame");
		Require(morning == frame(0.8f, false, true, false), "returning sun did not restore receiver pixels");
		const auto fallback = frame(-0.8f, true, true, false);
		Require(fallback == morning, "early replay mixed current/previous shadow data");
		const auto afternoon = frame(-0.8f, false, true, false);
		Require(afternoon != morning, "receiver pixels did not respond to changed sun direction");
		Require(afternoon == frame(-0.8f, false, true, false), "shadow color lagged a world frame");
		const auto unshadowed = frame(-0.8f, false, false, false);
		Require(morning != unshadowed && afternoon != unshadowed, "receiver fixture did not render shadows");
		// Screen-space occlusion belongs to world draws only, so post-world draws
		// are compared with a post-world draw over an unshadowed world.
		Require(frame(-0.8f, false, false, true) == frame(-0.8f, false, true, true),
			"post-world draw inherited world shadows");
		const auto environmentFrame = [&](bool enabled, bool mutateAfterCapture, bool portrait)
		{
			Require(renderer.BeginFrame(64, 64, black), "environment frame failed");
			renderer.SetDirectionalShadowFrame(nullptr);
			EnvironmentLightingFrame lighting{};
			lighting.enabled = enabled;
			lighting.ambient[0] = 0.25f; lighting.ambient[1] = 0.5f; lighting.ambient[2] = 0.75f;
			renderer.SetEnvironmentLightingFrame(&lighting);
			renderer.DrawMesh(resource, constants, lights, 0, true);
			if(mutateAfterCapture) renderer.SetEnvironmentLightingFrame(nullptr);
			renderer.CompleteWorld();
			if(portrait)
			{
				renderer.DrawMesh(resource, constants, lights, 0, true);
				renderer.FlushWorld();
			}
			const auto pixels = readScene();
			renderer.EndFrame(64, 64);
			return pixels;
		};
		const auto untinted = environmentFrame(false, false, false);
		const auto tinted = environmentFrame(true, false, false);
		Require(tinted != untinted, "environment frame was not applied");
		Require(tinted == environmentFrame(true, true, false), "environment snapshot followed mutable caller state");
		Require(environmentFrame(false, false, true) == environmentFrame(true, false, true),
			"portrait inherited world environment lighting");
		// Actor anchors need not lie inside their geometry (large attachments,
		// deformed meshes, translated pivots). Missing bounds must fail open.
		auto actorVertices = mesh.Vertices();
		auto actorIndices = mesh.Indices();
		std::vector<MeshBatch> actorBatches;
		ActorFrameMesh actorMesh;
		Require(actorMesh.SetData(actorVertices, actorIndices, actorBatches), "actor caster fixture failed");
		ModernActorResources actor;
		Require(renderer.UpdateDeformedResources(actor, actorMesh, 0), "actor caster upload failed");
		const auto actorFrame = [&](float anchorX, bool casts) {
			Require(renderer.BeginFrame(64, 64, black), "actor shadow frame failed");
			DirectionalShadowFrame sun{};
			sun.enabled = true; sun.strength = 0.7f;
			sun.lightDirection[0] = 0.8f; sun.lightDirection[1] = 0.7f; sun.lightDirection[2] = 0.2f;
			renderer.SetDirectionalShadowFrame(&sun);
			renderer.DrawMesh(resource, constants, lights, 0, false);
			const float anchor[3] = {anchorX, 0, 0};
			if(casts) renderer.CaptureActorShadow(actor, anchor, 0, 0);
			renderer.CompleteWorld();
			const auto pixels = readScene();
			renderer.EndFrame(64, 64);
			return pixels;
		};
		const auto actorShadow = actorFrame(0, true);
		Require(actorShadow != actorFrame(0, false), "actor fixture did not cast a shadow");
		Require(actorShadow == actorFrame(10000, true),
			"off-center actor anchor discarded geometry inside the light volume");
		actor.Shutdown();

		// Nighttime must collect local casters even with the directional source disabled.
		const auto texturePath = std::filesystem::temp_directory_path() /
			("pt-caster-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000) + ".bmp");
		struct Cleanup
		{
			std::filesystem::path path;
			~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
		} cleanup{texturePath};
		Require(Priston::Render::Capture::Save(texturePath.string(), 2, 2, std::vector<std::uint8_t>(2 * 8, 255), false),
			"point caster texture write failed");
		Priston::Render::TextureReference texture{};
		std::strncpy(texture.Name, texturePath.string().c_str(), sizeof(texture.Name) - 1);
		Priston::Render::EffectMaterial material{};
		material.TextureCounter = 1;
		material.smTexture[0] = &texture;
		MeshBatch pointBatch{};
		pointBatch.legacyMaterial = &material;
		pointBatch.descriptor.textureCount = 1;
		pointBatch.indexCount = static_cast<unsigned int>(mesh.Indices().size());
		pointBatch.hasBounds = true;
		pointBatch.boundsMin[0] = pointBatch.boundsMin[2] = -150;
		pointBatch.boundsMax[0] = pointBatch.boundsMax[2] = 150;
		pointBatch.boundsMax[1] = 65;
		pointBatch.descriptor.cullMode = CullMode::None;
		StageMesh pointMesh;
		auto pointVertices = mesh.Vertices();
		for(auto& vertex : pointVertices)
		{
			vertex.uv[0][0] = vertex.x / 300.0f;
			vertex.uv[0][1] = vertex.z / 300.0f;
		}
		auto pointIndices = mesh.Indices();
		std::vector<MeshBatch> pointBatches{pointBatch};
		Require(pointMesh.SetData(pointVertices, pointIndices, pointBatches), "point fixture failed");
		ModernStageResources pointResource;
		Require(renderer.UploadStageResources(pointResource, pointMesh), "point fixture upload failed");
		Require(renderer.UpdateStageTextures(pointResource, 0), "point fixture texture upload failed");
		Require(pointResource.BatchTextures()[0].stages[0] != 0, "point fixture has no resident texture");
		const auto pointFrame = [&](bool shadows, float lightX, bool earlyFlush = false,
			bool lateDraw = false, bool authored = true, float focusX = 0) {
			Require(renderer.BeginFrame(64, 64, black), "point frame failed");
			DirectionalShadowFrame noSun{};
			renderer.SetDirectionalShadowFrame(&noSun);
			const POINT3D focus{static_cast<int>(focusX * fONE), 0, 0};
			renderer.SetPointShadowFocus(shadows ? &focus : nullptr);
			StageShaderConstants localConstants = constants;
			for(int channel = 0; channel < 3; ++channel) localConstants.colorAdjustment[channel] = -215;
			FramePointLights lamps{};
			lamps.count = 1;
			lamps.lights[0] = {{lightX, 120, 20, 500}, {180, 80, 20, 0}, authored};
			renderer.DrawMesh(pointResource, localConstants, lamps, 0, true);
			if(earlyFlush) renderer.FlushWorld();
			renderer.CompleteWorld();
			if(lateDraw)
			{
				renderer.DrawMesh(pointResource, localConstants, lamps, 0, true);
				renderer.FlushWorld();
			}
			const auto pixels = readScene();
			renderer.EndFrame(64, 64);
			return pixels;
		};
		const auto noLocalShadows = pointFrame(false, -40);
		const auto localShadows = pointFrame(true, -40);
		Require(renderer.Diagnostics().pointShadowDraws > 0 &&
			renderer.Diagnostics().pointShadowDraws == renderer.Diagnostics().shadowDraws &&
			renderer.Diagnostics().pointShadowCpuMs > 0,
			"night shadow counters did not capture the local-only pass");
		unsigned int darker = 0;
		unsigned int maximumRed = 0;
		for(std::size_t i = 0; i < localShadows.size(); i += 4)
		{
			maximumRed = std::max(maximumRed, static_cast<unsigned int>(noLocalShadows[i]));
			if(noLocalShadows[i] > localShadows[i] + 15) ++darker;
		}
		Require(maximumRed > 150, "point fixture did not illuminate the receiver");
		Require(darker > 20, "night lamp produced no geometry shadow");
		Require(localShadows == pointFrame(true, -40), "point shadow lagged its first frame");
		Require(localShadows == pointFrame(true, -40, false, false, true, 1800),
			"still-visible lamp lost its shadow when the player moved away");
		Require(localShadows != pointFrame(true, 40), "moving local light did not move its shadow");
		Require(noLocalShadows == pointFrame(false, -40), "disabled local shadows retained stale maps");
		Require(renderer.Diagnostics().pointShadowDraws == 0 && renderer.Diagnostics().pointShadowCpuMs == 0,
			"disabled point pass retained the previous frame's work counters");
		Require(pointFrame(false, -40, false, true) == pointFrame(true, -40, false, true),
			"post-world draw inherited local shadows");
		// Untyped effects retain radial lighting; authored lamps also apply normal
		// incidence indoors. Compare identical light types when testing atlas removal.
		const auto untypedLight = pointFrame(false, -40, false, false, false);
		Require(untypedLight != noLocalShadows, "authored lamp lost normal incidence");
		Require(localShadows == pointFrame(true, -40), "reenabled lamp lost its shadow");
		Require(untypedLight == pointFrame(true, -40, false, false, false),
			"empty selection retained a shadow slot");
		const auto unshadowedRight = pointFrame(false, 80);
		pointFrame(true, -40);
		Require(unshadowedRight == pointFrame(true, 80, true), "early replay sampled another emitter's shadow map");
		for(unsigned warmup = 0; warmup < 32; ++warmup) pointFrame(true, 80);
		Require(unshadowedRight != pointFrame(true, 80), "early replay never completed its pending shadow map");
		pointResource.Shutdown();
		resource.Shutdown();
		renderer.Shutdown();

		// Fixed camera/lights, moving opaque prop. More than four residents exposes
		// a stale cached self-shadow even when light selection never changes.
		Require(renderer.Initialize(window, 64, 64, false, 1), "moving prop renderer failed");
		pointVertices = pointMesh.Vertices();
		pointIndices = pointMesh.Indices();
		pointBatches = pointMesh.Batches();
		std::vector<unsigned int> floorIndices(pointIndices.begin(), pointIndices.begin() + 6);
		std::vector<unsigned int> propIndices(pointIndices.begin() + 6, pointIndices.end());
		pointBatches[0].indexCount = 6;
		StageMesh floorMesh;
		Require(floorMesh.SetData(pointVertices, floorIndices, pointBatches), "moving prop floor failed");
		Require(renderer.UploadStageResources(pointResource, floorMesh), "moving prop floor upload failed");
		ActorFrameMesh movingMesh;
		pointVertices = pointMesh.Vertices();
		pointBatches = floorMesh.Batches();
		Require(movingMesh.SetData(pointVertices, propIndices, pointBatches), "moving prop mesh failed");
		Require(renderer.UpdateDeformedResources(actor, movingMesh, 0), "moving prop upload failed");
		FramePointLights fixedLamps{};
		fixedLamps.count = 9;
		for(unsigned i = 0; i < fixedLamps.count; ++i)
			fixedLamps.lights[i] = {{80.0f + i, 120, 0, 300}, {18, 18, 18, 0}, true};
		auto localConstants = constants;
		for(int c = 0; c < 3; ++c) localConstants.colorAdjustment[c] = -220;
		const float anchor[3]{};
		const auto propFrame = [&](bool drawProp) {
			Require(renderer.BeginFrame(64, 64, black), "moving prop frame failed");
			POINT3D focus{};
			renderer.SetPointShadowFocus(&focus);
			renderer.DrawMesh(pointResource, localConstants, fixedLamps, 0, true);
			if(drawProp) renderer.DrawMesh(actor, localConstants, fixedLamps, anchor, 0, true);
			renderer.CompleteWorld();
			const auto pixels = readScene();
			renderer.EndFrame(64, 64);
			return pixels;
		};
		for(int frame = 0; frame < 8; ++frame) propFrame(true);
		pointVertices = movingMesh.Vertices();
		propIndices = movingMesh.Indices();
		pointBatches = movingMesh.Batches();
		for(auto& vertex : pointVertices) if(vertex.y > 0) vertex.y -= 3;
		Require(movingMesh.SetData(pointVertices, propIndices, pointBatches), "moving prop deformation failed");
		Require(renderer.UpdateDeformedResources(actor, movingMesh, 1), "moving prop reupload failed");
		const auto moving = propFrame(true);
		const auto movingUpdates = renderer.Diagnostics().pointShadowUpdates;
		Require(movingUpdates == fixedLamps.count, "moving prop did not refresh all intersecting resident lamps");
		for(int frame = 0; frame < 4; ++frame) propFrame(true);
		const auto settled = propFrame(true);
		Require(renderer.Diagnostics().pointShadowUpdates == 0,
			"stationary prop re-rendered cached point shadows");
		SaveRenderEvidence(std::vector<unsigned char>(moving.begin(), moving.end()), 64, 64, "prop-first-pose-frame");
		SaveRenderEvidence(std::vector<unsigned char>(settled.begin(), settled.end()), 64, 64, "prop-settled-pose-frame");
		Require(moving == settled, "moving prop received cached shadows from its previous pose");
		const auto removed = propFrame(false);
		for(int frame = 0; frame < 4; ++frame) propFrame(false);
		Require(removed == propFrame(false), "removed prop left cached ghost shadows on the floor");
		Require(removed != settled, "moving prop fixture did not draw the prop");
		std::printf("Point shadow pose test: changed=%u maps, unchanged=%u maps; fixed camera, nine lamps.\n",
			movingUpdates, renderer.Diagnostics().pointShadowUpdates);
		actor.Shutdown();
		pointResource.Shutdown();
		renderer.Shutdown();
		// Native opaque materials do not require a base image. They must still
		// invalidate every resident lamp touched by a changed or removed pose.
		for(const auto modelType : {smLib3d::MaterialModel::MetallicRoughness, smLib3d::MaterialModel::Unlit})
		for(const bool gpu : {false, true})
		{
			Require(renderer.Initialize(window, 64, 64, false, 1), "native prop renderer failed");
			Require(renderer.UploadStageResources(pointResource, floorMesh), "native prop floor upload failed");
			smLib3d::Asset asset;
			asset.nodes.resize(1);
			asset.materials.resize(1);
			asset.materials[0].model = modelType;
			asset.materials[0].alphaMode = smLib3d::AlphaMode::Opaque;
			asset.materials[0].doubleSided = true;
			asset.materials[0].baseColor = {0.25, 0.25, 0.25, 1};
			asset.meshes.resize(1);
			auto& geometry = asset.meshes[0];
			geometry.node = 0;
			geometry.positions = {{-25, 65, -25}, {25, 65, -25}, {-25, 65, 25}, {25, 65, 25}};
			geometry.normals.resize(4, {0, 1, 0});
			geometry.indices = {0, 1, 2, 2, 1, 3};
			geometry.primitives = {{0, 6, 0}};
			const auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
			ActorFrameMesh nativeMesh;
			nativeMesh.InitializeAsset(model, {});
			smLib3d::Pose pose(model);
			const POINT3D direction{0, 256, 0};
			const auto update = [&](DWORD time) {
				if(gpu)
					Require(renderer.UpdateActorResources(actor, nativeMesh, pose, direction, 1, time),
						"native prop palette upload failed");
				else
				{
					nativeMesh.UpdateAssetPose(pose, &direction);
					Require(renderer.UpdateDeformedResources(actor, nativeMesh, time), "native prop deformation failed");
				}
				Require(actor.IsSkinned() == gpu, "native prop used the wrong deformation path");
			};
			update(0);
			for(unsigned frame = 0; frame < 8; ++frame) propFrame(true);
			const auto original = propFrame(true);
			smLib3d::Matrix moved;
			moved(1, 3) = -3;
			pose.SetRootTransform(moved);
			update(1);
			const auto firstMoved = propFrame(true);
			Require(renderer.Diagnostics().pointShadowUpdates == fixedLamps.count,
				"untextured native prop did not refresh all intersecting resident lamps");
			for(unsigned frame = 0; frame < 4; ++frame) propFrame(true);
			const auto settledNative = propFrame(true);
			Require(firstMoved == settledNative && firstMoved != original,
				"untextured native prop received a stale pose shadow");
			Require(renderer.Diagnostics().pointShadowUpdates == 0,
				"stationary native prop re-rendered cached point shadows");
			const auto firstRemoved = propFrame(false);
			Require(renderer.Diagnostics().pointShadowUpdates == fixedLamps.count,
				"removed native prop did not invalidate resident shadows");
			for(unsigned frame = 0; frame < 4; ++frame) propFrame(false);
			Require(firstRemoved == propFrame(false) && firstRemoved != settledNative,
				"removed native prop left a cached silhouette");
			actor.Shutdown();
			pointResource.Shutdown();
			renderer.Shutdown();
		}

		// A stage caster moved by a surface script (wind, water) changes with the
		// surface clock alone: every frame whose clock advances recomposes the
		// faces it reaches, so its lamp shadow follows the displaced caster and
		// equals that of a renderer that only ever saw this time.
		std::vector<MeshBatch> windBatches(2, pointBatch);
		windBatches[0].indexCount = 6;
		windBatches[1].firstIndex = 6;
		windBatches[1].indexCount = static_cast<unsigned int>(mesh.Indices().size()) - 6;
		windBatches[1].descriptor.displacement = 0x200;
		StageMesh windMesh;
		pointVertices = pointMesh.Vertices();
		pointIndices = pointMesh.Indices();
		Require(windMesh.SetData(pointVertices, pointIndices, windBatches), "wind caster fixture failed");
		const auto windFrame = [&](DWORD time) {
			Require(renderer.BeginFrame(64, 64, black), "wind caster frame failed");
			POINT3D focus{};
			renderer.SetPointShadowFocus(&focus);
			renderer.DrawMesh(pointResource, localConstants, fixedLamps, time, true);
			renderer.CompleteWorld();
			const auto pixels = readScene();
			renderer.EndFrame(64, 64);
			return pixels;
		};
		const auto settledAt = [&](DWORD time) {
			Require(renderer.Initialize(window, 64, 64, false, 1), "wind caster renderer failed");
			renderer.SetDiagnosticsEnabled(true);
			Require(renderer.UploadStageResources(pointResource, windMesh) && renderer.UpdateStageTextures(pointResource, 0),
				"wind caster upload failed");
			Pixels pixels;
			for(unsigned frame = 0; frame < 8; ++frame) pixels = windFrame(time);
			pointResource.Shutdown();
			renderer.Shutdown();
			return pixels;
		};
		const auto reference = settledAt(2048);
		Require(renderer.Initialize(window, 64, 64, false, 1), "wind caster renderer failed");
		renderer.SetDiagnosticsEnabled(true);
		Require(renderer.UploadStageResources(pointResource, windMesh) && renderer.UpdateStageTextures(pointResource, 0),
			"wind caster upload failed");
		Pixels before;
		for(unsigned frame = 0; frame < 8; ++frame) before = windFrame(0);
		const auto swayed = windFrame(2048);
		const auto swayUpdates = renderer.Diagnostics().pointShadowUpdates;
		Require(swayUpdates == fixedLamps.count, "a swaying stage caster did not refresh the lamps it reaches");
		Require(swayed == reference && swayed != before, "a swaying stage caster kept the shadow of an earlier time");
		windFrame(2048);
		Require(renderer.Diagnostics().pointShadowUpdates == 0, "a still stage caster re-rendered cached point shadows");
		std::printf("Point shadow wind test: clock advanced=%u maps, clock held=%u maps.\n", swayUpdates,
			renderer.Diagnostics().pointShadowUpdates);
		pointResource.Shutdown();
		renderer.Shutdown();
	}
}

int main(int argc, char **argv)
{
	return RunRenderTest(L"Current frame shadows", 64, 64, Run);
}
