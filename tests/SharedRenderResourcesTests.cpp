#include "render/shared/BatchTextures.h"
#include "render/shared/ShadowBatchTraversal.h"
#include "render/shared/TexturePixels.h"
#include "render/shared/TextureResidency.h"
#include "render/shared/VisibilityQueries.h"
#include "render/passes/LightingQuality.h"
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
    smTEXTUREHANDLE first{}, second{};
    std::strcpy(first.Name, "first.bmp");
    std::strcpy(second.Name, "second.bmp");
    smMATERIAL material{};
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
    auto load = [&](const smTEXTUREHANDLE *texture) {
        ++loads;
        return texture == &first ? 1u : 2u;
    };
    cache.Update(batches, 0, false, true, load, 4);
    Require(loads == 4 && cache.Textures()[3].stages[0] == 1 && cache.Textures()[4].stages[0] == 0,
            "Texture streaming exceeded the four-upload budget");
    cache.Update(batches, 0, false, true, load, 4);
    Require(loads == 6 && cache.Textures()[5].stages[0] == 1, "Pending textures did not finish");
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
}

void PointLights()
{
    Require(ParsePointLightingQuality(nullptr) == 1 && ParsePointLightingQuality("pixel") == 1 &&
            ParsePointLightingQuality("invalid") == 1 && ParsePointLightingQuality("vertex") == 0,
            "Local light quality policy changed");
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

void Visibility()
{
    struct Query : VisibilityQueryState
    {
        int object = 1;
    };
    std::unordered_map<std::uint64_t, Query> queries;
    auto &query = queries[16];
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
        Visibility();
        Shadows();
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Shared resource budgets, animation, lifetime, mipmaps, visibility and shadow traversal passed.\n";
}
