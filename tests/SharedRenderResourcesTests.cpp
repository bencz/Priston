#include "render/shared/BatchTextures.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "render/shared/TexturePixels.h"
#include "render/shared/TextureResidency.h"
#include "render/shared/VisibilityQueries.h"
#include "render/shared/WorldMaterialStages.h"
#include "render/shared/WorldBatchOrder.h"
#include "render/shared/GpuQueryFrameState.h"
#include "render/shared/ProjectedMaterial.h"
#include "render/shared/StreamDrawStatistics.h"
#include "render/shared/LightClusters.h"
#include "render/shared/Photometry.h"
#include "render/shared/InstancePoseHistory.h"
#include <cmath>
#include <limits>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <unordered_map>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int)
{
    return nullptr;
}
DWORD GetSpeedSum(char *)
{
    return 0;
}
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage()
{
    return 0;
}
#endif

namespace
{
using namespace Priston::Render;
void Require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}

void BatchUploads()
{
    Priston::Render::TextureReference first{}, second{};
    std::strcpy(first.Name, "first.bmp");
    std::strcpy(second.Name, "second.bmp");
    Priston::Render::EffectMaterial material{};
    material.TextureCounter = 1;
    material.smTexture[0] = &first;
    std::vector<MeshBatch> batches(6);
    for (auto &batch : batches)
    {
        batch.legacyMaterial = &material;
        batch.descriptor.textureCount = 1;
    }
    BatchTextureResources<unsigned int> cache;
    int loads = 0;
    auto load = [&](const Priston::Render::TextureReference *texture) {
        ++loads;
        return texture == &first ? 1u : 2u;
    };
    cache.Update(batches, 0, false, true, load);
    Require(loads == 6 && cache.Textures()[5].stages[0] == 1, "The first update left texture slots pending");
    cache.Update(batches, 0, false, true, load);
    Require(loads == 6, "Static textures were reloaded");
    cache.Clear();
    cache.Update(batches, 0, false, false, load);
    cache.Update(batches, 0, false, true, load);
    Require(loads == 12, "Deferred cache initialization lost pending uploads");

    material.TextureType = SMTEX_TYPE_ANIMATION;
    material.AnimTexCounter = 2;
    material.FrameMask = 1;
    material.Shift_FrameSpeed = 6;
    material.AnimationFrame = SMTEX_AUTOANIMATION;
    material.smAnimTexture[0] = &first;
    material.smAnimTexture[1] = &second;
    batches.resize(1);
    batches[0].descriptor.animatedTexture = true;
    cache.Update(batches, 0, true, true, load);
    cache.Update(batches, 64, false, true, load);
    Require(cache.Textures()[0].stages[0] == 2 && loads == 14, "Animated texture did not advance once");
}

struct Texture
{
    unsigned int id = 0;
    int width = 4, height = 4;
    std::size_t bytes = TextureResidency<Texture, unsigned int, &Texture::id>::RgbaChainBytes(4, 4);
};
struct TestResidency : TextureResidency<Texture, unsigned int, &Texture::id>
{
    void Add(const std::shared_ptr<Texture> &resource, const void *first, const void *second)
    {
        textures_["texture"] = resource;
        pinnedTextures_[resource->id] = resource;
        owners_["texture"] = {first, second};
        residentBytesDirty_ = true;
    }
};
void Residency()
{
    int owner1, owner2;
    TestResidency cache;
    auto resource = std::make_shared<Texture>();
    resource->id = 17;
    cache.Add(resource, &owner1, &owner2);
    std::weak_ptr<Texture> weak = resource;
    resource.reset();
    auto framePin = cache.Pin(17);
    Require(cache.ResidentBytes() == 84, "Mip memory accounting differs");
    cache.ReleaseOwner(&owner1);
    Require(cache.Pin(17) && cache.ResidentBytes() == 84, "One owner evicted another owner's texture");
    cache.ReleaseOwner(&owner2);
    Require(!cache.Pin(17) && cache.ResidentBytes() == 0 && !weak.expired(), "Eviction invalidated frame pin");
    framePin.reset();
    Require(weak.expired(), "Texture generation leaked after replay");
}

void Pixels()
{
    DecodedImage color;
    color.width = color.height = 1;
    color.rgba = {7, 8, 9, 255};
    auto maskLoader = [](const char*, DecodedImage* mask) {
        mask->width = mask->height = 1;
        mask->rgba = {30, 60, 90, 255};
        return true;
    };
    auto policy = PrepareWorldTexture(color, "mask.bmp", false, maskLoader);
    Require(policy.valid && !policy.authoredMips && !policy.rejectedOpacity &&
        color.hasAlpha && color.rgba == std::vector<unsigned char>({7, 8, 9, 60}),
        "External world alpha changed color or authored-mip policy");
    policy = PrepareWorldTexture(color, "mask.bmp", false,
        [](const char*, DecodedImage*) -> bool { throw std::runtime_error("Embedded alpha reloaded mask"); });
    Require(policy.valid && !policy.authoredMips && color.rgba[3] == 60,
        "Embedded alpha did not take precedence");
    for(int invalid = 0; invalid < 3; ++invalid)
    {
        color.hasAlpha = false;
        policy = PrepareWorldTexture(color, "mask.bmp", false,
            [&](const char*, DecodedImage* mask) {
                mask->width = invalid == 1 ? 2 : 1; mask->height = 1;
                mask->rgba = invalid == 2 ? std::vector<unsigned char>{} : std::vector<unsigned char>(8, 255);
                return invalid != 0;
            });
        Require(policy.valid && policy.rejectedOpacity && !policy.authoredMips &&
            !color.hasAlpha && color.rgba[3] == 60, "Invalid external mask changed pixels or enabled authored mips");
    }
    for(const char* sentinel : {"", "\1"})
    {
        policy = PrepareWorldTexture(color, sentinel, false, maskLoader);
        Require(policy.valid && policy.authoredMips, "Frozen NameA sentinel interpreted as path");
        Require(!PrepareWorldTexture(color, sentinel, true, maskLoader).authoredMips,
            "sRGB policy admitted byte-space authored mips");
    }
    DecodedImage truncated;
    truncated.width = truncated.height = 1;
    ApplyAlphaImage(&color, truncated);
    Require(!color.hasAlpha, "Truncated mask mutated valid color");
    Require(!PrepareWorldTexture(truncated, "", false, maskLoader).valid, "Truncated color admitted for upload");

    std::vector<unsigned char> source{0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0, 255, 255, 255, 255}, output;
    int width, height;
    DownsampleRgba(source, 2, 2, &output, &width, &height);
    Require(width == 1 && height == 1 && output[0] == 127 && output[3] == 127, "Linear mip changed");
    DownsampleRgba(source, 2, 2, &output, &width, &height, true);
    Require(output[0] == 188 && output[3] == 127, "sRGB mip changed color or alpha");
    // Odd edges must contribute to the complete image footprint, not disappear.
    std::vector<unsigned char> odd(3 * 3 * 4, 0);
    std::fill(odd.end() - 4, odd.end(), 255);
    DownsampleRgba(odd, 3, 3, &output, &width, &height);
    Require(width == 1 && height == 1 && output[0] == 28 && output[3] == 28,
            "Odd corner disappeared from the mip");
    DownsampleRgba(odd, 3, 3, &output, &width, &height, true);
    Require(output[0] == 94 && output[3] == 28, "Odd sRGB mip averaged encoded colors or alpha incorrectly");
    std::vector<unsigned char> strip(5 * 4, 0);
    std::fill(strip.begin() + 8, strip.begin() + 12, 250);
    DownsampleRgba(strip, 5, 1, &output, &width, &height);
    Require(width == 2 && height == 1 && output[0] == 50 && output[4] == 50,
            "Fractional center texel was not shared between footprints");
    DownsampleRgba(strip, 1, 5, &output, &width, &height);
    Require(width == 1 && height == 2 && output[0] == 50 && output[4] == 50,
            "Vertical odd mip differs from horizontal mip");
    std::fill(strip.begin(), strip.end(), 173);
    DownsampleRgba(strip, 5, 1, &output, &width, &height);
    Require(output == std::vector<unsigned char>(8, 173), "Area filter changed a constant color");
    DownsampleRgba({}, 2, 2, &output, &width, &height);
    Require(output.empty() && width == 0 && height == 0, "Truncated RGBA input was accepted");
    std::string path;
    Require(BuildMipPath("field/stone.BMP", 3, &path) && path == "field/stone_mm3.BMP", "Authored mip path changed");
    Require(HasExtension(path.c_str(), ".bmp") && !BuildMipPath(path.c_str(), 5, &path),
            "Extension/mip limits changed");
    DecodedImage base;
    base.width = base.height = 4;
    base.rgba.assign(64, 100);
    int levels = 0, decoded = 0;
    ForEachTextureMip(
        base, "field/stone.bmp", true, false,
        [&](const char *name, DecodedImage *mip) {
            ++decoded;
            mip->width = mip->height = 2;
            mip->rgba.assign(16, 200);
            return std::strstr(name, "_mm1") != nullptr;
        },
        [&](int level, const DecodedImage &mip) {
            ++levels;
            Require(mip.width == (4 >> level) && mip.rgba[0] == (level ? 200 : 100),
                    "Authored mip or fallback used the wrong predecessor");
        });
    Require(levels == 3 && decoded == 2, "Mip chain was incomplete");
    levels = 0;
    ForEachTextureMip(base, "field/stone.bmp", true, false,
        [](const char*, DecodedImage* mip) {
            mip->width = mip->height = 2;
            mip->rgba.clear();
            return true;
        },
        [&](int, const DecodedImage& mip) {
            ++levels;
            Require(HasCompleteRgbaPixels(mip) && mip.rgba[0] == 100,
                    "Truncated authored mip was emitted instead of synthesized");
        });
    Require(levels == 3, "Invalid authored mip interrupted the fallback chain");
    base.rgba.clear();
    ForEachTextureMip(base, "", false, false, [](const char*, DecodedImage*) { return false; },
        [&](int, const DecodedImage&) { throw std::runtime_error("Invalid base mip was emitted"); });

    // Sparse leaves (one opaque texel in sixteen) average below the alpha
    // test from the second mip on; coverage preservation keeps them.
    DecodedImage leaves;
    leaves.width = leaves.height = 64;
    leaves.hasAlpha = true;
    leaves.rgba.assign(64 * 64 * 4, 0);
    for(int y = 0; y < 64; y += 4)
        for(int x = 0; x < 64; x += 4)
        {
            unsigned char *texel = &leaves.rgba[(y * 64 + x) * 4];
            texel[1] = texel[3] = 255;
        }
    const auto measured = MeasureAlphaCoverage(leaves, kClassicAlphaReference);
    Require(measured.mask && measured.coverage == 1.0f / 16.0f, "A leaf mask was not measured");
    levels = 0;
    ForEachTextureMip(leaves, "", false, false, [](const char*, DecodedImage*) { return false; },
        [&](int level, const DecodedImage &mip) {
            ++levels;
            std::size_t covered = 0;
            for(std::size_t texel = 3; texel < mip.rgba.size(); texel += 4)
                covered += mip.rgba[texel] >= kClassicAlphaReference ? 1 : 0;
            const std::size_t count = mip.rgba.size() / 4;
            Require(level == 0 || covered * 16 >= count, "A mip lost the leaves' coverage");
        });
    Require(levels == 7, "The leaf mip chain was incomplete");
    // Soft gradients (smoke) are blended, not tested: their mips are plain averages.
    DecodedImage smoke = leaves;
    for(int texel = 0; texel < 64 * 64; ++texel)
        smoke.rgba[texel * 4 + 3] = static_cast<unsigned char>(texel % 64 * 4);
    Require(!MeasureAlphaCoverage(smoke, kClassicAlphaReference).mask, "A soft gradient was taken for a mask");
    DecodedImage scaled = leaves;
    scaled.width = scaled.height = 4;
    scaled.rgba.assign(64, 16);
    PreserveAlphaCoverage(scaled, measured, kClassicAlphaReference);
    Require(scaled.rgba[3] == 61 && scaled.rgba[0] == 16, "Coverage scaled colour or missed the reference");
}

void PointLights()
{
    FramePointLights lights{};
    lights.count = 1;
    lights.lights[0] = {{5, 0, 0, 2}, {120, 60, 30, 0}};
    MeshBatch batch{};
    batch.hasBounds = true;
    batch.boundsMin[0] = 4;
    batch.boundsMax[0] = 6;
    const float anchor[3] = {};
    StageShaderConstants constants{};
    constants.pointLightParameters[1] = 1;
    Require(SelectBatchPointLights(lights, nullptr, anchor, &constants) == 0,
            "Disjoint anchor selected a light");
    Require(SelectBatchPointLights(lights, &batch, anchor, &constants) == 1 &&
            constants.pointLightPositionRange[0][3] == 0.25f && constants.pointLightParameters[1] == 1,
            "Animated batch did not override anchor or lost the shader quality mode");
    // The colour photometric receivers take, sign(c) |c / 255|^1.4 * 255, comes once per light with the batch's lights
    // and the frame's cluster table instead of per pixel.
    const auto level = [](float c) { return std::copysign(std::pow(std::fabs(c) / 255.0f, 1.4f) * 255.0f, c); };
    Require(std::fabs(constants.pointLightLevel[0][0] - level(120.0f)) < 1e-3f &&
            std::fabs(constants.pointLightLevel[0][1] - level(60.0f)) < 1e-3f &&
            std::fabs(constants.pointLightLevel[0][2] - level(30.0f)) < 1e-3f,
            "The batch's light did not carry its photometric level");
    float negative[4];
    const float darkening[4] = {-90.0f, 0.0f, 255.0f, 3.0f};
    Photometry::PointLightLevel(darkening, negative);
    Require(std::fabs(negative[0] - level(-90.0f)) < 1e-3f && negative[0] < 0.0f && negative[1] == 0.0f &&
            std::fabs(negative[2] - 255.0f) < 1e-3f && negative[3] == 0.0f, "A darkening light's level lost its sign");
    LightClusterData clusters;
    BuildLightClusters(lights, constants, 64.0f, 64.0f, clusters);
    float tabled[3];
    std::memcpy(tabled, clusters.words.data() + 12, sizeof(tabled));
    Require(std::fabs(tabled[0] - level(120.0f)) < 1e-3f && std::fabs(tabled[1] - level(60.0f)) < 1e-3f &&
            std::fabs(tabled[2] - level(30.0f)) < 1e-3f, "The cluster table did not carry the light's photometric level");
    lights.lights[0].positionRange[0] = 8;
    Require(SelectBatchPointLights(lights, &batch, anchor, &constants) == 0,
            "Zero-contribution tangent light was selected");
    for(float invalid : {0.0f, -1.0f, std::numeric_limits<float>::infinity(),
                         std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::denorm_min()})
    {
        lights.lights[0].positionRange[3] = invalid;
        Require(SelectBatchPointLights(lights, &batch, anchor, &constants) == 0,
                "Invalid range reached the shader");
    }
    lights.count = 12;
    for(unsigned i = 0; i < lights.count; ++i)
        lights.lights[i] = {{5, 0, 0, 2}, {float(i + 1), 0, 0, 0}};
    Require(SelectBatchPointLights(lights, &batch, anchor, &constants) == 8 &&
            constants.pointLightColor[0][0] == 12 && constants.pointLightColor[7][0] == 5,
            "Bounded top-eight selection changed");
    lights.lights[11].color[0] = std::numeric_limits<float>::quiet_NaN();
    Require(SelectBatchPointLights(lights, &batch, anchor, &constants) == 8 &&
            constants.pointLightColor[0][0] == 11, "Nonfinite color reached the shader");
    lights.count = 0;
    Require(SelectBatchPointLights(lights, &batch, anchor, &constants) == 0 &&
            constants.pointLightColor[0][0] == 0 && constants.pointLightPositionRange[0][3] == 0 &&
            constants.pointLightParameters[1] == 1, "Empty selection retained an old light or lost quality");
}

// The cluster cache knows a light list by its revision, and one without a revision by its lights.
void LightClusterReuse()
{
    StageShaderConstants view{};
    view.worldViewProjection[0] = view.worldViewProjection[5] = view.worldViewProjection[10] =
        view.worldViewProjection[15] = 1.0f;
    view.pointLightParameters[1] = 1.0f;
    FramePointLights lights{};
    lights.count = 1;
    lights.lights[0] = {{5, 0, 0, 20}, {120, 60, 30, 0}};
    LightClusterCache cache;
    const auto plain = cache.Resolve(lights, view, 64.0f, 64.0f);
    auto moved = lights;
    moved.lights[0].positionRange[0] = 9.0f;
    Require(cache.Resolve(lights, view, 64.0f, 64.0f).generation == plain.generation &&
        cache.Resolve(moved, view, 64.0f, 64.0f).generation != plain.generation,
        "Lights without a revision were not known by their contents");
    lights.revision = moved.revision = 7;
    const auto named = cache.Resolve(lights, view, 64.0f, 64.0f);
    Require(named.generation != plain.generation && cache.Resolve(moved, view, 64.0f, 64.0f).generation == named.generation,
        "Lights of one revision were not known by it");
    moved.revision = 8;
    auto other = view;
    other.worldViewProjection[12] = 0.5f;
    Require(cache.Resolve(moved, view, 64.0f, 64.0f).generation != named.generation &&
        cache.Resolve(lights, other, 64.0f, 64.0f).generation != named.generation,
        "Another revision or another view reused the clusters");
}

// Each instance's pose of the previous generation, once it was drawn once in each and did not jump.
void PoseHistory()
{
    InstancePoseHistory history;
    const int resource = 0, first = 0, second = 0;
    std::vector<float> pose(24, 0.0f);
    const float origin[4] = {};
    InstancePoseHistory::Previous previous;
    Require(!history.Record(&resource, &first, pose.data(), pose.size(), 1, origin, 64.0f, &previous),
        "A new instance had a previous pose");
    history.Advance();
    pose[3] = 2.0f;
    Require(history.Record(&resource, &first, pose.data(), pose.size(), 2, origin, 64.0f, &previous) &&
        previous.poseRevision == 1 && previous.palette->size() == 24 && (*previous.palette)[3] == 0.0f,
        "An instance lost its previous pose");
    Require(!history.Record(&resource, &first, pose.data(), pose.size(), 3, origin, 64.0f, &previous),
        "An instance drawn twice in a generation took a previous pose");
    history.Advance();
    Require(!history.Record(&resource, &first, pose.data(), pose.size(), 4, origin, 64.0f, &previous),
        "A pose of an instance drawn twice was taken as its previous one");
    history.Advance();
    pose[7] = 100.0f;
    Require(!history.Record(&resource, &first, pose.data(), pose.size(), 5, origin, 64.0f, &previous),
        "A jump beyond the limit kept the previous pose");
    history.Advance();
    Require(history.Record(&resource, &first, pose.data(), pose.size(), 6, origin, 64.0f, &previous) &&
        previous.poseRevision == 5, "The pose after a jump did not become the previous one");
    history.Advance();
    Require(!history.Record(&resource, &first, pose.data(), 12, 7, origin, 64.0f, &previous),
        "A changed palette size kept the previous pose");
    // An instance away for a generation has no previous pose and goes once away for two.
    history.Record(&resource, &second, pose.data(), pose.size(), 1, origin, 64.0f, &previous);
    history.Advance();
    history.Advance();
    Require(!history.Record(&resource, &second, pose.data(), pose.size(), 2, origin, 64.0f, &previous),
        "An instance away for a generation took its older pose");
    history.Advance();
    history.Advance();
    history.Advance();
    Require(history.Size() == 0, "Instances no longer drawn were kept");
}

void Visibility()
{
    struct Query : VisibilityQueryState
    {
        int object = 1;
    };
    std::unordered_map<std::uint64_t, Query> queries;
    auto &query = queries[16];
    Require(query.coverage == 0, "Unknown query flashes through an occluder");
    Require(query.Schedule(16, 0).issue && !query.Schedule(16, 0).issue, "Query scheduled twice");
    query.scheduled = false;
    query.Issued(0, 64);
    Require(!query.Schedule(16, 1).issue, "Pending query scheduled again");
    query.pending = false;
    Require(!query.Schedule(16, 2).issue && query.Schedule(16, 5).issue, "Query cadence changed");
    int releases = 0;
    AdvanceVisibilityQueries(queries, 300, [&](int) { ++releases; });
    Require(queries.size() == 1 && !query.scheduled && releases == 0, "Live query was evicted");
    AdvanceVisibilityQueries(queries, 301, [&](int) { ++releases; });
    Require(queries.empty() && releases == 1, "Unused query was not released");
    Require(ResolveVisibilityOpacity(1, 0, 0) == 0 && ResolveVisibilityOpacity(1, 0.25f, 0.001f) == 0.25f,
        "Completed occlusion result leaves a fading glow through the blocker");
    for(float fps : {30, 60, 120, 250})
    {
        float opacity = 0;
        for(int frame = 0; frame < int(fps); ++frame)
            opacity = ResolveVisibilityOpacity(opacity, 1, 1 / fps);
        Require(std::fabs(opacity - (1 - std::exp(-12.0f))) < 1e-5f,
            "Visibility reappearance depends on presentation rate");
        Require(ResolveVisibilityOpacity(opacity, 0, 1 / fps) == 0, "Occlusion disappearance is delayed");
    }
}

void Shadows()
{
    std::vector<ShadowBatchState> batches(4);
    std::vector<BatchTextureSet<unsigned int>> textures(4);
    for (unsigned int i = 0; i < batches.size(); ++i)
    {
        batches[i].geometry.firstIndex = i * 3;
        batches[i].geometry.indexCount = 3;
        batches[i].geometry.descriptor.writesDepth = true;
        batches[i].hasBaseTexture = true;
        textures[i].stages[0] = 1;
    }
    batches[2].alphaTest = true;
    batches[2].uvOffset[0] = 0.25f;
    batches[3].uvOffset[0] = 0.75f; // Unused opaque UVs must not dirty the constant cache.
    StageShaderConstants constants{};
    for (int i = 0; i < 16; i += 5)
        constants.worldViewProjection[i] = 1.0f;
    DrawStatistics statistics{};
    int prepares = 0, draws = 0;
    Require(ReplayShadowBatches(
                batches, &textures, constants, statistics, true,
                [&] {
                    ++prepares;
                    return true;
                },
                [&](unsigned int first, unsigned int count, const StageShaderConstants &state, unsigned int texture) {
                    if (draws == 0)
                        Require(first == 0 && count == 6 && state.alphaRef == 0, "Opaque ranges did not merge");
                    if (draws == 1)
                        Require(first == 6 && count == 3 && texture == 1 && state.alphaRef == kShadowAlphaReference &&
                                    state.textureStages[0][0] == 0.25f,
                                "Alpha shadow lost state/order");
                    if (draws == 2)
                        Require(state.alphaRef == 0 && state.textureStages[0][0] == 0,
                            "Opaque shadow inherited unused animated/cutout UV state");
                    ++draws;
                    return true;
                }),
            "Shadow replay failed");
    Require(prepares == 1 && draws == 3 && statistics.shadowTriangles == 4 && statistics.skinnedShadowTested == 4,
            "Shadow batching or statistics changed");
    Require(!ReplayShadowBatches(
                batches, &textures, constants, statistics, false, [] { return true; },
                [](auto, auto, const auto &, auto) { return false; }),
            "GPU failure was swallowed");

    // Opaque terrain often has cutout material codes. Spatial partitions with
    // the same alpha image/UV transform may share a depth draw, not color state.
    for (auto &batch : batches)
    {
        batch.alphaTest = true;
        batch.uvOffset[0] = 0.25f;
    }
    auto countDraws = [&] {
        DrawStatistics counts{};
        Require(ReplayShadowBatches(batches, &textures, constants, counts, false, [] { return true; },
            [](auto, auto, const auto &, auto) { return true; }), "Cutout traversal failed");
        return counts;
    };
    Require(countDraws().shadowDraws == 1 && countDraws().shadowTriangles == 4,
        "Contiguous identical cutouts did not merge");
    batches[2].uvOffset[0] = 0.5f;
    Require(countDraws().shadowDraws == 3, "Different cutout UVs merged");
    batches[2].uvOffset[0] = 0.25f;
    textures[2].stages[0] = 2;
    Require(countDraws().shadowDraws == 3, "Different cutout images merged");
    textures[2].stages[0] = 1;
    batches[2].geometry.indexCount = 0;
    Require(countDraws().shadowDraws == 2 && countDraws().shadowTriangles == 3,
        "Cutout batching crossed a skipped index range");
}

void MaterialStages()
{
    WorldBatchState batch{};
    batch.baseTextureCount = 3;
    batch.texturePresent[0] = batch.texturePresent[1] = batch.texturePresent[2] = true;
    batch.uvOffset[0][0] = 0.25f;
    batch.uvOffset[2][1] = 0.75f;
    batch.geometry.descriptor.textureOperation[0] = TextureOperation::Add;
    batch.geometry.descriptor.textureOperation[2] = TextureOperation::Subtract;
    BatchTextureSet<unsigned int> textures{};
    textures.stages[0] = 10;
    textures.stages[2] = 12;
    StageShaderConstants constants{};
    unsigned int handles[kMaxMaterialTextureStages]{};
    Require(ConfigureTextureStages(batch, &textures, &constants, handles), "Base stage rejected");
    Require(handles[0] == 10 && handles[1] == 0 && handles[2] == 0 &&
            constants.textureStages[0][0] == 0.25f && constants.textureStages[0][3] == 5,
            "Base stages crossed a missing stage or lost offsets/operation");
    batch.geometry.asset = std::make_shared<const smLib3d::Model>(smLib3d::Asset{});
    Require(ConfigureTextureStages(batch, &textures, &constants, handles) &&
        handles[0] == 10 && handles[1] == 0 && handles[2] == 0,
        "Native Priston material changed the missing-secondary-stage policy");
    batch.texturePresent[0] = false;
    Require(!ConfigureTextureStages(batch, &textures, &constants, handles),
        "Native Priston placeholder base was treated as an untextured PBR material");
    batch.texturePresent[0] = true;
    batch.geometry.asset.reset();
    Require(ConfigureTextureStages(batch, &textures, &constants, handles, 2) &&
            handles[0] == 0 && handles[2] == 12 && constants.textureStages[0][0] == 0 &&
            constants.textureStages[2][1] == 0.75f && constants.textureStages[2][3] == 0,
            "Opacity did not isolate its stage and force modulation");
    Require(!ConfigureTextureStages(batch, &textures, &constants, handles, 1) &&
            !ConfigureTextureStages(batch, &textures, &constants, handles, 8),
            "Missing/out-of-range opacity stage was accepted");
    textures.stages[0] = 0;
    Require(!ConfigureTextureStages(batch, &textures, &constants, handles), "Missing base accepted");
    for(unsigned int stage = 0; stage < kMaxMaterialTextureStages; ++stage)
    { textures.stages[stage] = stage + 1; batch.texturePresent[stage] = true; }
    batch.baseTextureCount = 100;
    Require(ConfigureTextureStages(batch, &textures, &constants, handles) && handles[7] == 8,
            "Oversized base count was not clamped to the shader contract");
    const float scroll[2]{0.5f, 0.125f};
    ConfigureEquipmentOverlay(batch, scroll, true);
    Require(batch.opacityStage == -1 && batch.alphaTest && batch.baseTextureCount == 2 &&
        ConfigureTextureStages(batch, &textures, &constants, handles) &&
        handles[0] == 1 && handles[1] == 2 && handles[2] == 0 &&
        constants.textureStages[0][0] == 0.25f && constants.textureStages[1][0] == 0.5f &&
        constants.textureStages[0][3] == 0 && constants.textureStages[1][3] == 5 &&
        constants.actorMaterialParameters[0] == 1,
        "Equipment material lost additive layer, base scroll, alpha or UV fallback");
    batch.geometry.hasSecondaryUv = true;
    Require(ConfigureTextureStages(batch, &textures, &constants, handles) &&
        constants.actorMaterialParameters[0] == 0, "Equipment overrode authored secondary UVs");
    batch.geometry.hasSecondaryUv = false;
    constants.actorOutlineOffset[3] = 1;
    Require(ConfigureTextureStages(batch, &textures, &constants, handles) && handles[1] == 0 &&
        constants.actorMaterialParameters[0] == 0, "Equipment contaminated selection underlay");
}

// The core physically based program serves a draw only when the whole one would shade it the same.
void PbrCorePrograms()
{
    StageShaderConstants lit{};
    lit.materialParameters[0] = 1;
    lit.materialEmissiveRoughness[3] = 0.5f;
    Require(PbrCoreShadingSuffices(lit), "a plain lit material took the whole program");
    auto variant = lit;
    variant.materialHeight[0] = 0.05f;
    Require(PbrCoreShadingSuffices(variant), "a height scale without its map took the whole program");
    variant.textureStages[6][2] = 1;
    Require(!PbrCoreShadingSuffices(variant), "parallax took the core program");
    variant.materialLayerStages[1][3] = 1 << 6;
    Require(PbrCoreShadingSuffices(variant), "a layer map in the height stage was taken for parallax");
    for(float *field : {&variant.materialCoat[0], &variant.materialSheen[0], &variant.materialSheen[2],
        &variant.materialSheen[3]})
    {
        variant = lit;
        *field = 0.25f;
        Require(!PbrCoreShadingSuffices(variant), "a clearcoat, sheen or diffuse transmission took the core program");
    }
    variant = lit;
    variant.screenReflection[0] = 1;
    variant.screenReflection[3] = 0.6f;
    Require(!PbrCoreShadingSuffices(variant), "a surface the screen reflections reach took the core program");
    variant.screenReflection[3] = 0.5f;
    Require(PbrCoreShadingSuffices(variant), "a surface the screen reflections end above took the whole program");
    variant.materialEmissiveRoughness[3] = 0.01f;
    variant.screenReflection[3] = 0.04f;
    Require(PbrCoreShadingSuffices(variant), "the roughness floor was not applied");
    variant.materialEmissiveRoughness[3] = 0.5f;
    variant.screenReflection[3] = 0.5f;
    variant.textureStages[2][2] = 1;
    Require(!PbrCoreShadingSuffices(variant), "a roughness map that may lower the roughness took the core program");
    auto baked = variant;
    baked.materialParameters[0] = 2;
    baked.materialCoat[0] = 1;
    Require(PbrCoreShadingSuffices(baked), "a baked material took the whole program");
    baked.materialHeight[0] = 0.05f;
    baked.textureStages[6][2] = 1;
    Require(!PbrCoreShadingSuffices(baked), "a baked material with parallax took the core program");
}

void ActorUvBatches()
{
    smLib3d::Asset asset;
    asset.meshes.resize(3);
    for(unsigned face = 0; face < asset.meshes.size(); ++face)
    {
        auto &mesh = asset.meshes[face];
        mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
        mesh.indices = {0, 1, 2};
        mesh.primitives = {{0, 3, smLib3d::NoIndex}};
        mesh.uvSets.resize(face == 1 ? 2 : 1, {{0, 0}, {1, 0}, {0, 1}});
    }
    auto model = std::make_shared<const smLib3d::Model>(std::move(asset));
    ActorFrameMesh deformed;
    deformed.InitializeAsset(model, {});
    const auto verify = [](const std::vector<MeshBatch>& batches) {
        Require(batches.size() == 3, "Mixed secondary UVs were merged into one draw");
        for(unsigned i = 0; i < 3; ++i)
            Require(batches[i].hasSecondaryUv == (i == 1) && batches[i].firstIndex == i * 3 &&
                batches[i].indexCount == 3, "Secondary UV batch lost geometry or face order");
    };
    std::vector<SkinnedVertex> vertices;
    std::vector<SkinningNode> nodes;
    Require(deformed.BuildSkinningSource(vertices, nodes),
        "Mixed UV skinned source failed");
    verify(deformed.Batches());
    smLib3d::Pose pose(model);
    const POINT3D light{0, fONE, 0};
    deformed.UpdateAssetPose(pose, &light);
    verify(deformed.Batches());
}

void MaterialOrder()
{
    std::vector<WorldBatchState> batches(9);
    for(std::size_t i = 0; i < batches.size(); ++i)
    {
        batches[i].geometry.indexCount = 3;
        batches[i].geometry.descriptor.latePass = i % 2 != 0;
        batches[i].geometry.descriptor.renderLatter = i >= 4;
    }
    batches[8].geometry.indexCount = 0;
    std::vector<std::size_t> order;
    for(auto index : WorldBatchOrder(batches)) order.push_back(index);
    Require(order == std::vector<std::size_t>{0, 2, 3, 1, 4, 6, 7, 5},
            "Authored forward/reverse/latter material order changed");
    batches.clear();
    for(auto index : WorldBatchOrder(batches)) { (void)index; Require(false, "Empty order produced a batch"); }

    // With a camera, ordinary opaque native batches lead, nearest first; classic
    // and blended batches keep their authored order after them.
    std::vector<WorldBatchState> mixed(4);
    for(auto &batch : mixed) batch.geometry.indexCount = 3;
    for(std::size_t i = 1; i < mixed.size(); ++i)
    {
        auto &geometry = mixed[i].geometry;
        geometry.descriptor.shadingModel = ShadingModel::MetallicRoughness;
        geometry.hasBounds = true;
        const float x = i == 1 ? 100.0f : 10.0f;
        geometry.boundsMin[0] = geometry.boundsMax[0] = x;
    }
    mixed[3].geometry.descriptor.blendMode = BlendMode::Alpha;
    const float camera[3] = {};
    order.clear();
    for(auto index : WorldBatchOrder(mixed, camera)) order.push_back(index);
    Require(order == std::vector<std::size_t>{2, 1, 0, 3}, "Opaque native batches are not drawn nearest first");
}

void GpuQueryState()
{
    GpuQueryFrameState frame;
    Require(frame.Acquire(11) && !frame.End(GpuProfilePass::World), "Unbegun scope ended");
    Require(!frame.Begin(GpuProfilePass::Count) && !frame.End(GpuProfilePass::Count),
            "Invalid scope changed GPU query state");
    Require(frame.Begin(GpuProfilePass::World) && !frame.Begin(GpuProfilePass::World) &&
            frame.End(GpuProfilePass::World) && !frame.End(GpuProfilePass::World),
            "GPU scope timestamps were duplicated");
    frame.Submit();
    Require(frame.pending && !frame.Acquire(27) && frame.frameId == 11,
            "Pending GPU slot was overwritten");
    frame.pending = false;
    Require(frame.Acquire(27) && !frame.activePassMask && !frame.endedPassMask,
            "Consumed query slot retained previous scopes");
    frame.Submit();
    Require(!frame.pending, "Empty query frame became pending");
    GpuFrameProfileSample sample{};
    StoreGpuTimestamp(sample, 0, 100, 250100, 1000000000);
    Require(sample.milliseconds[0] == 0.25 && sample.validPassMask == 1,
            "Timestamp frequency conversion changed");
    StoreGpuTimestamp(sample, 1, 10, 0, 1000);
    StoreGpuTimestamp(sample, 1, 0, 10, 0);
    StoreGpuTimestamp(sample, kGpuProfilePassCount, 0, 10, 1000);
    Require(sample.validPassMask == 1, "Invalid timestamps acquired a valid bit");
}

void ProjectedMaterials()
{
    ProjectedPrimitiveState state;
    state.outline = true;
    state.outlineColor[0] = .25f;
    state.textureStages[0].enabled = true;
    state.textureStages[0].colorOperation = TextureOperation::Add;
    bool textures[kMaxMaterialTextureStages] = {true};
    const auto constants = BuildProjectedMaterialConstants(state, textures, 2.0f);
    state.outlineColor[0] = 1;
    Require(constants.outline == 1 && constants.outlineColor[0] == .25f && constants.alphaRef == 1,
        "projected material snapshot or alpha bound");
    Require(constants.layers[0][0] == float(TextureOperation::Add) &&
        constants.layers[0][1] == 1 && constants.layers[0][2] == 1 && constants.layers[0][3] == 0,
        "projected native layer packing");
    for(unsigned i = 1; i < kMaxMaterialTextureStages; ++i)
        Require(constants.layers[i][1] == 0 && constants.layers[i][2] == 0,
            "disabled projected layer acquired texture or enablement");
    StreamDrawStatistics statistics;
    statistics.Upload(6, 32);
    statistics.Draw(3);
    statistics.Draw(3);
    Require(statistics.draws == 2 && statistics.triangles == 2 && statistics.vertexBytes == 192,
        "stream counts must describe issued events and uploaded payload");
}
} // namespace

int main()
{
    try
    {
        BatchUploads();
        Residency();
        Pixels();
        PointLights();
        LightClusterReuse();
        PoseHistory();
        Visibility();
        Shadows();
        MaterialStages();
        PbrCorePrograms();
        ActorUvBatches();
        MaterialOrder();
        GpuQueryState();
        ProjectedMaterials();
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Shared resource budgets, animation, lifetime, mipmaps, visibility and shadow traversal passed.\n";
}
