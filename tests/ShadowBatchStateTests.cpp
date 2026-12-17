#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "render/scene/ShadowBatchState.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "render/scene/RenderMath.h"
#include "render/scene/PointShadow.h"
#include "core/CpuFeatures.h"
#include "LegacyModelFixtures.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <chrono>
#include <string>
#include <limits>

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

    // A sun caster is drawn only when its box, swept away from the sun, reaches the camera's view widened by the
    // filter reach: a box beside the view under a high sun shades nothing visible, a box above the view or behind
    // the camera with the sun behind it shades the ground in view.
    void TestSunReceiverView()
    {
        using namespace Priston::Render;
        float camera[16]{};
        BuildWorldViewProjection(camera, POINT3D{0, 0, 0}, POINT3D{0, 0, 1000 * 256}, 800, 600, 0.8f, 16.0f, 40000.0f);
        const auto excludes = [&](const float toSun[3], float x, float y, float z, float size, float reach = 0.0f) {
            SunReceiverView view;
            view.Build(camera, toSun, reach);
            const float minimum[3]{x - size, y - size, z - size}, maximum[3]{x + size, y + size, z + size};
            ShadowCascadeReplay replay;
            replay.receivers = &view;
            return replay.Excludes(minimum, maximum);
        };
        const float overhead[3]{0.0f, 1.0f, 0.0f}, behind[3]{0.0f, 0.2f, -1.0f}, ahead[3]{0.0f, 0.2f, 1.0f};
        Require(!excludes(overhead, 0, 0, 500, 10), "a caster in view was dropped");
        Require(excludes(overhead, 5000, 0, 500, 10), "a caster beside the view under a high sun was drawn");
        Require(!excludes(overhead, 0, 3000, 500, 10), "a caster above the view, shading the ground in it, was dropped");
        Require(!excludes(behind, 0, 200, -800, 10), "a caster behind the camera with the sun behind it was dropped");
        Require(excludes(ahead, 0, 200, -800, 10), "a caster behind the camera with the sun ahead was drawn");
        Require(!excludes(overhead, 380, 0, 500, 10, 200.0f) && excludes(overhead, 380, 0, 500, 10),
            "the filter reach did not widen the view");
        const float empty[3]{1, 1, 1}, inverted[3]{0, 0, 0};
        SunReceiverView view;
        view.Build(camera, overhead, 0.0f);
        ShadowCascadeReplay replay;
        replay.receivers = &view;
        Require(!replay.Excludes(empty, inverted), "an unbounded caster was dropped");
    }

    void TestCascadeExclusion()
    {
        using namespace Priston::Render;
        float cascade[16]{};
        const float sun[]{0.3f, 0.8f, -0.5f};
        BuildDirectionalLightViewProjection(cascade, sun, POINT3D{0, 0, 0}, 1344.0f, 3200.0f);
        const ShadowCascadeReplay exclusion{cascade, 0.4f};
        const float nearMin[]{-10, -10, -10}, nearMax[]{10, 10, 10};
        const float wideMin[]{-1000, -10, -1000}, wideMax[]{1000, 10, 1000};
        const float farMin[]{2000, -10, 2000}, farMax[]{2010, 10, 2010};
        Require(exclusion.Excludes(nearMin, nearMax), "Caster inside the inner core was not excluded");
        Require(!exclusion.Excludes(wideMin, wideMax), "Caster reaching past the inner core was excluded");
        Require(!exclusion.Excludes(farMin, farMax), "Caster outside the inner core was excluded");
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float infinite = std::numeric_limits<float>::infinity();
        const float nanMin[]{-10, nan, -10}, infiniteMax[]{10, 10, infinite}, invertedMax[]{-20, 10, 10};
        Require(!exclusion.Excludes(nanMin, nearMax) && !exclusion.Excludes(nearMin, infiniteMax) &&
            !exclusion.Excludes(nearMin, invertedMax), "Malformed caster bounds did not fail open");
        MeshBatch unbounded{};
        std::copy_n(nearMin, 3, unbounded.boundsMin);
        std::copy_n(nearMax, 3, unbounded.boundsMax);
        Require(!exclusion.Excludes(unbounded), "Caster without bounds was excluded");
        unbounded.hasBounds = true;
        Require(exclusion.Excludes(unbounded), "Bounded batch inside the inner core was not excluded");
        Require(!ShadowCascadeReplay{}.Excludes(nearMin, nearMax) &&
            !ShadowCascadeReplay{cascade, 0.0f}.Excludes(nearMin, nearMax),
            "An inactive exclusion rejected a caster");
    }

    void TestGroupedTraversal()
    {
        using namespace Priston::Render;
        float cascade[16]{};
        const float sun[]{0.3f, 0.8f, -0.5f};
        BuildDirectionalLightViewProjection(cascade, sun, POINT3D{0, 0, 0}, 1344.0f, 3200.0f);
        const ShadowCascadeReplay inner{cascade, 0.4f};
        struct Draw
        {
            unsigned first, count, texture;
            StageShaderConstants state;
        };
        const auto native = std::make_shared<const smLib3d::Model>(smLib3d::Asset{});
        // Exercise partial groups, index gaps, masks, native/untextured ranges,
        // zero counts and unknown/malformed bounds without a graphics device.
        for(unsigned size : {0u, 1u, 15u, 16u, 17u, 127u, 129u})
        for(unsigned malformed = 0; malformed < 5; ++malformed)
        {
            std::vector<ShadowBatchState> batches(size);
            std::vector<BatchTextureSet<unsigned>> textures(size);
            std::vector<ShadowBatchGroup> groups((size + kShadowBatchGroupSize - 1) / kShadowBatchGroupSize);
            for(unsigned i = 0; i < size; ++i)
            {
                auto& state = batches[i];
                auto& batch = state.geometry;
                batch.firstIndex = i * 6; batch.indexCount = i % 11 ? 6 : 0;
                batch.descriptor.writesDepth = i % 13 != 0;
                batch.hasBounds = true;
                for(unsigned axis = 0; axis < 3; ++axis)
                {
                    batch.boundsMin[axis] = float(int(i / 16) * 250 - 1000 + int(axis) * 10);
                    batch.boundsMax[axis] = batch.boundsMin[axis] + (i % 5 == 0 ? 2000 : 1);
                }
                if(i % 16 == 3 && malformed)
                {
                    if(malformed == 1) batch.hasBounds = false;
                    if(malformed == 2) batch.boundsMin[1] = std::numeric_limits<float>::quiet_NaN();
                    if(malformed == 3) batch.boundsMax[2] = std::numeric_limits<float>::infinity();
                    if(malformed == 4) batch.boundsMax[0] = batch.boundsMin[0] - 1;
                }
                state.hasBaseTexture = i % 7 != 0;
                state.alphaTest = i % 3 == 0;
                state.alphaStage = i % 2;
                state.uvOffset[0] = float(i % 3) / 4;
                textures[i].stages[0] = i % 9 ? 1 : 0;
                textures[i].stages[1] = 2;
                if(i % 17 == 0)
                {
                    batch.asset = native;
                    batch.descriptor.shadingModel = ShadingModel::MetallicRoughness;
                    batch.descriptor.alphaMode = static_cast<unsigned>(i % 2 ?
                        smLib3d::AlphaMode::Mask : smLib3d::AlphaMode::Opaque);
                }
                groups[i / kShadowBatchGroupSize].Include(batch);
            }
            for(const ShadowCascadeReplay* exclusion : {static_cast<const ShadowCascadeReplay*>(nullptr), &inner})
            for(bool skinned : {false, true})
            for(unsigned view = 0; view < 24; ++view)
            {
                StageShaderConstants constants{};
                const float lamp[]{float(int(view) * 80 - 800), -1000.f, -1000.f, 600.f};
                Require(BuildPointShadowMatrix(constants.worldViewProjection, lamp, view % 6), "Group test view failed");
                std::vector<Draw> expected, actual;
                std::vector<unsigned> bindings[2];
                int prepares[2]{};
                DrawStatistics counts[2]{};
                for(unsigned mode = 0; mode < 2; ++mode)
                {
                    auto& output = mode ? actual : expected;
                    Require(ReplayShadowBatches(batches, &textures, constants, counts[mode], skinned,
                        [&] { ++prepares[mode]; return true; },
                        [&](unsigned first, unsigned count, const StageShaderConstants& state, unsigned texture) {
                            output.push_back({first, count, texture, state}); return true;
                        }, [&](const MaterialDescriptor& material, const auto*) {
                            bindings[mode].push_back(material.alphaMode); return true;
                        }, mode ? &groups : nullptr, ShadowBatchFilter::All, exclusion), "Group test replay failed");
                }
                for(const auto& draw : actual)
                for(const auto& state : batches)
                    Require(!exclusion || !state.geometry.indexCount || !exclusion->Excludes(state.geometry) ||
                        state.geometry.firstIndex + state.geometry.indexCount <= draw.first ||
                        state.geometry.firstIndex >= draw.first + draw.count,
                        "An excluded caster was replayed");
                Require(prepares[0] == prepares[1] && bindings[0] == bindings[1] && actual.size() == expected.size() &&
                    counts[0].shadowDraws == counts[1].shadowDraws && counts[0].shadowTriangles == counts[1].shadowTriangles,
                    "Grouped culling changed preparation, native bindings or draw counts");
                for(std::size_t i = 0; i < actual.size(); ++i)
                    Require(actual[i].first == expected[i].first && actual[i].count == expected[i].count &&
                        actual[i].texture == expected[i].texture &&
                        std::memcmp(&actual[i].state, &expected[i].state, sizeof(StageShaderConstants)) == 0,
                        "Grouped culling changed range order, material constants or texture identity");
            }
        }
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
    std::vector<ShadowBatchGroup> groups((batches.size() + kShadowBatchGroupSize - 1) / kShadowBatchGroupSize);
    for(std::size_t i = 0; i < batches.size(); ++i) groups[i / kShadowBatchGroupSize].Include(batches[i].geometry);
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
        for(unsigned variant = 0; variant < 2; ++variant)
        {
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
                    }, nullptr, variant ? &groups : nullptr), "Benchmark traversal failed");
            }
            const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now()-start).count()/repeats;
            std::printf("view=%u grouped=%u separateCutoutDraws=%llu draws=%llu triangles=%llu traversalUs=%.3f rangeHash=%llu\n", view, variant,
                static_cast<unsigned long long>(separateCutoutDraws),
                static_cast<unsigned long long>(counts.shadowDraws),
                static_cast<unsigned long long>(counts.shadowTriangles), us,
                static_cast<unsigned long long>(rangeHash));
        }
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
        TestCascadeExclusion();
        TestSunReceiverView();
        TestGroupedTraversal();
	}
	catch(const std::exception &error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
	return 0;
}
