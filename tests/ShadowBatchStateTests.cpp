#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "render/scene/ShadowBatchState.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "render/scene/RenderMath.h"
#include "render/scene/PointShadow.h"
#include "core/CpuFeatures.h"
#include "LegacyModelFixtures.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <chrono>
#include <string>

// Link-only game hooks from the legacy mesh translation unit.
class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
// The asset cache also compares full names, so a colliding hash preserves image
// identity in this isolated fixture; loading is outside the timed traversal.
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;

namespace
{
	void Require(bool condition, const char *message)
	{
		if(!condition)
			throw std::runtime_error(message);
	}

	bool SameFloat(float left, float right)
	{
		return std::fabs(left - right) < 0.00001f;
	}

	Priston::Render::MeshBatch MakeBatch(Priston::Render::EffectMaterial *material, unsigned int textureCount)
	{
		Priston::Render::MeshBatch batch = {};
		batch.boundsMin[0] = -4.0f;
		batch.boundsMax[2] = 8.0f;
		batch.hasBounds = true;
		batch.materialIndex = 11;
		batch.firstIndex = 12;
		batch.indexCount = 18;
		batch.legacyMaterial = material;
		batch.descriptor.textureCount = textureCount;
		batch.descriptor.writesDepth = true;
		return batch;
	}

	void VerifySnapshot(const Priston::Render::ShadowBatchState &state,
		const Priston::Render::MeshBatch &source, bool hasBaseTexture,
		bool alphaTest, unsigned int alphaStage, float expectedU, float expectedV)
	{
		Require(state.geometry.legacyMaterial == nullptr,
			"shadow snapshot retained a legacy material pointer");
		Require(state.geometry.firstIndex == source.firstIndex &&
			state.geometry.indexCount == source.indexCount &&
			state.geometry.materialIndex == source.materialIndex &&
			state.geometry.hasBounds == source.hasBounds,
			"shadow snapshot did not preserve draw geometry");
		Require(state.hasBaseTexture == hasBaseTexture && state.alphaTest == alphaTest &&
			state.alphaStage == alphaStage, "shadow snapshot material state differs from capture");
		Require(SameFloat(state.uvOffset[0], expectedU) && SameFloat(state.uvOffset[1], expectedV),
			"shadow snapshot UV offset differs from capture");
	}

	void TestAutomaticAnimationSurvivesSourceDestruction()
	{
		std::unique_ptr<Priston::Render::EffectMaterial> material(new Priston::Render::EffectMaterial{});
		std::unique_ptr<Priston::Render::TextureReference> first(new Priston::Render::TextureReference{});
		std::unique_ptr<Priston::Render::TextureReference> second(new Priston::Render::TextureReference{});
		std::strcpy(first->Name, "frame0.bmp");
		std::strcpy(second->Name, "frame1.tga");
		material->TextureType = SMTEX_TYPE_ANIMATION;
		material->AnimTexCounter = 2;
		material->FrameMask = 1;
		material->Shift_FrameSpeed = 6;
		material->AnimationFrame = SMTEX_AUTOANIMATION;
		material->smAnimTexture[0] = first.get();
		material->smAnimTexture[1] = second.get();
		Priston::Render::MeshBatch batch = MakeBatch(material.get(), 1);
		batch.descriptor.textureFormState[0] = smTEXSTATE_FS_SCROLL;

		const DWORD renderTime = 64;
		const Priston::Render::TextureReference *base = Priston::Render::ResolveBatchTexture(batch, renderTime, 0);
		const bool alpha = Priston::Render::BatchUsesAlphaTest(batch, base);
		float expectedU = 0.0f;
		float expectedV = 0.0f;
		Priston::Render::BatchTextureOffset(batch, 0, renderTime, &expectedU, &expectedV);
		const Priston::Render::ShadowBatchState snapshot =
			Priston::Render::CaptureShadowBatchState(batch, renderTime);
		VerifySnapshot(snapshot, batch, base != nullptr, alpha, 0, expectedU, expectedV);

		material->TextureType = SMTEX_TYPE_MULTIMIX;
		material->smAnimTexture[1] = nullptr;
		second->MapOpacity = 0;
		std::strcpy(second->Name, "mutated.bmp");
		VerifySnapshot(snapshot, batch, true, true, 0, expectedU, expectedV);
		material.reset();
		first.reset();
		second.reset();
		VerifySnapshot(snapshot, batch, true, true, 0, expectedU, expectedV);
	}

	void TestCaptureUsesCurrentAnimationFrameAndTime()
	{
		Priston::Render::EffectMaterial material = {};
		Priston::Render::TextureReference opaque = {};
		Priston::Render::TextureReference cutout = {};
		std::strcpy(opaque.Name, "opaque.bmp");
		std::strcpy(cutout.Name, "cutout.bmp");
		cutout.MapOpacity = 1;
		material.TextureType = SMTEX_TYPE_ANIMATION;
		material.AnimTexCounter = 2;
		material.FrameMask = 1;
		material.Shift_FrameSpeed = 6;
		material.AnimationFrame = SMTEX_AUTOANIMATION;
		material.smAnimTexture[0] = &opaque;
		material.smAnimTexture[1] = &cutout;
		Priston::Render::MeshBatch batch = MakeBatch(&material, 1);
		batch.descriptor.textureFormState[0] = smTEXSTATE_FS_SCROLL;

		const DWORD opaqueTime = 0;
		const DWORD cutoutTime = 64;
		const Priston::Render::TextureReference *opaqueBase = Priston::Render::ResolveBatchTexture(batch, opaqueTime, 0);
		const Priston::Render::TextureReference *cutoutBase = Priston::Render::ResolveBatchTexture(batch, cutoutTime, 0);
		float opaqueU = 0.0f;
		float opaqueV = 0.0f;
		float cutoutU = 0.0f;
		float cutoutV = 0.0f;
		Priston::Render::BatchTextureOffset(batch, 0, opaqueTime, &opaqueU, &opaqueV);
		Priston::Render::BatchTextureOffset(batch, 0, cutoutTime, &cutoutU, &cutoutV);
		const Priston::Render::ShadowBatchState opaqueSnapshot =
			Priston::Render::CaptureShadowBatchState(batch, opaqueTime);
		const Priston::Render::ShadowBatchState cutoutSnapshot =
			Priston::Render::CaptureShadowBatchState(batch, cutoutTime);
		VerifySnapshot(opaqueSnapshot, batch, opaqueBase != nullptr,
			Priston::Render::BatchUsesAlphaTest(batch, opaqueBase), 0, 0.0f, 0.0f);
		VerifySnapshot(cutoutSnapshot, batch, cutoutBase != nullptr,
			Priston::Render::BatchUsesAlphaTest(batch, cutoutBase), 0, cutoutU, cutoutV);
		Require(!opaqueSnapshot.alphaTest && cutoutSnapshot.alphaTest &&
			!SameFloat(opaqueU, cutoutU),
			"automatic animation frame or capture-time UV state was not frozen");
	}

	void TestSecondaryOpacityAndMissingBase()
	{
		Priston::Render::EffectMaterial material = {};
		Priston::Render::TextureReference base = {};
		Priston::Render::TextureReference opacity = {};
		std::strcpy(base.Name, "base.bmp");
		std::strcpy(opacity.Name, "mask.bmp");
		opacity.MapOpacity = 1;
		material.smTexture[0] = &base;
		material.smTexture[1] = &opacity;
		Priston::Render::MeshBatch batch = MakeBatch(&material, 2);
		batch.descriptor.mapOpacity = true;
		batch.descriptor.textureFormState[1] = smTEXSTATE_FS_SCROLL2;
		const DWORD renderTime = 128;
		float expectedU = 0.0f;
		float expectedV = 0.0f;
		Priston::Render::BatchTextureOffset(batch, 1, renderTime, &expectedU, &expectedV);
		const Priston::Render::ShadowBatchState secondary =
			Priston::Render::CaptureShadowBatchState(batch, renderTime);
		VerifySnapshot(secondary, batch, true, true, 1, expectedU, expectedV);

		material.smTexture[0] = nullptr;
		const Priston::Render::ShadowBatchState missing =
			Priston::Render::CaptureShadowBatchState(batch, renderTime);
		Require(!missing.hasBaseTexture && !missing.alphaTest && missing.alphaStage == 0 &&
			SameFloat(missing.uvOffset[0], 0.0f) && SameFloat(missing.uvOffset[1], 0.0f),
			"missing base texture was not captured as absent");
		Require(missing.geometry.legacyMaterial == nullptr,
			"missing-base snapshot retained legacy material pointer");
	}
}

// Optional real-asset submission benchmark. CPU traversal only: texture handles
// stand in for already resident GPU images. It neither simulates gameplay nor
// reports a GPU/FPS result. Run from bin/Client with an unchanged SMD.
void BenchmarkStage(const char* file)
{
    using namespace Priston::Render;
    Priston::InitializeCpuFeatures();
    initSinCos();
    smLib3d::LoadOptions options;
    options.role = smLib3d::ImportRole::Stage;
    options.migration = smLib3d::MigrationPolicy::ReadOnly;
    options.migrateTextures = false;
    options.missingTextures = smLib3d::MissingTexturePolicy::PreserveReference;
    auto model = std::make_shared<const smLib3d::Model>(smLib3d::Load(file, options).asset);
    Priston::World::Stage stage(model, std::filesystem::path(file).parent_path());
    StageMesh mesh;
    Require(mesh.BuildFromAsset(model, stage.Directory()), "Stage benchmark mesh failed");
    std::vector<ShadowBatchState> batches;
    std::vector<BatchTextureSet<const smLib3d::Texture*>> textures;
    auto boundedBatches = mesh.Batches();
    // GPU resource metadata performs this same step on upload.
    UpdateBatchBounds(boundedBatches, mesh.Vertices(), mesh.Indices());
    for (const auto& batch : boundedBatches)
    {
        batches.push_back(CaptureShadowBatchState(batch, 0));
        BatchTextureSet<const smLib3d::Texture*> set{};
        for (unsigned s = 0; s < kMaxMaterialTextureStages; ++s)
            set.stages[s] = ResolveAssetBatchTexture(batch, 0, s);
        textures.push_back(set);
    }
    Require(!mesh.Vertices().empty(), "Empty stage benchmark");
    const auto &first = mesh.Vertices().front();
    POINT3D focus{Priston::WorldToFixed(first.x), Priston::WorldToFixed(first.y), Priston::WorldToFixed(first.z)};
    const smLib3d::Light* lamp = nullptr;
    unsigned dynamicLights = 0, objectLights = 0;
    for (const auto &light : model->Data().lights)
    {
        if (!(light.flags & smLib3d::LightDynamic)) continue;
        ++dynamicLights;
        if (light.flags & smLib3d::LightObject) ++objectLights;
        if (!lamp) lamp = &light;
    }
    if (lamp)
    {
        const auto position = lamp->position + model->Data().origin;
        focus = {Priston::WorldToFixed(position.x), Priston::WorldToFixed(position.y), Priston::WorldToFixed(position.z)};
    }
    std::printf("asset=%s vertices=%zu faces=%zu batches=%zu lights=%zu dynamic=%u objectOnly=%u focus=(%d,%d,%d)\n",
        file, mesh.Vertices().size(), mesh.Indices().size()/3, batches.size(), model->Data().lights.size(),
        dynamicLights, objectLights, focus.x, focus.y, focus.z);
    if (lamp)
    {
        std::printf("firstLamp type=%x position=(%.3f,%.3f,%.3f) radius=%.3f RGB=(%d,%d,%d)\n",
            lamp->flags, float(focus.x)/fONE, float(focus.y)/fONE, float(focus.z)/fONE,
            float(lamp->range*256), int(std::lround(lamp->color.x*255)), int(std::lround(lamp->color.y*255)), int(std::lround(lamp->color.z*255)));
        for (int offset : {16, 32, 64, 96})
            std::printf("lampGround xOffset=%d height=%.3f verticalDistance=%.3f\n", offset,
                float(stage.GetHeight(focus.x + offset*fONE, focus.z))/fONE,
                float(focus.y-stage.GetHeight(focus.x + offset*fONE, focus.z))/fONE);
    }
    const float direction[3]{0.5f, 0.8f, 0.3f};
    const float radii[3]{384, 1344, 5376}, depths[3]{1800, 3200, 7000};
    for (unsigned view = 0; view < (lamp ? 9u : 3u); ++view)
    {
        StageShaderConstants constants{};
        if (view < 3)
            BuildDirectionalLightViewProjection(constants.worldViewProjection, direction, focus,
                radii[view], depths[view], 3072);
        else
        {
            const float light[4]{float(focus.x)/fONE, float(focus.y)/fONE,
                float(focus.z)/fONE, float(lamp->range*256)};
            Require(BuildPointShadowMatrix(constants.worldViewProjection, light, view-3), "Lamp matrix failed");
        }
        DrawStatistics counts{};
        std::uint64_t separateCutoutDraws = 0;
        Require(ReplayShadowBatches(batches, &textures, constants, counts, false, [] { return true; },
            [&](unsigned first, unsigned count, const auto& state, auto) {
                if (state.alphaRef <= 0) ++separateCutoutDraws;
                else for (const auto& batch : batches)
                    if (batch.geometry.indexCount && batch.geometry.firstIndex >= first &&
                        batch.geometry.firstIndex < first + count) ++separateCutoutDraws;
                return true;
            }), "Baseline draw count failed");
        std::uint64_t rangeHash = 0;
        const auto start = std::chrono::steady_clock::now();
        constexpr int repeats = 1000;
        for (int repeat = 0; repeat < repeats; ++repeat)
        {
            counts = {};
            Require(ReplayShadowBatches(batches, &textures, constants, counts, false, [] { return true; },
                [&](unsigned first, unsigned count, const auto&, auto) {
                    rangeHash += first + count;
                    return true;
                }), "Benchmark traversal failed");
        }
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now()-start).count()/repeats;
        std::printf("view=%u separateCutoutDraws=%llu draws=%llu triangles=%llu traversalUs=%.3f rangeHash=%llu\n", view,
            static_cast<unsigned long long>(separateCutoutDraws),
            static_cast<unsigned long long>(counts.shadowDraws),
            static_cast<unsigned long long>(counts.shadowTriangles), us,
            static_cast<unsigned long long>(rangeHash));
    }
}

int main(int argc, char** argv)
{
	try
	{
		if (argc == 3 && std::string(argv[1]) == "--benchmark-stage")
		{
			BenchmarkStage(argv[2]);
			return 0;
		}
		TestAutomaticAnimationSurvivesSourceDestruction();
		TestCaptureUsesCurrentAnimationFrameAndTime();
		TestSecondaryOpacityAndMissingBase();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
	return 0;
}
