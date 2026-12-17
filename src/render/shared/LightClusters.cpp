#include "render/shared/LightClusters.h"
#include "render/shared/Photometry.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Priston::Render
{
namespace
{
// Unit planes of the view's tile boundaries, positive toward higher NDC: the
// plane ndc = a of an axis is that axis' row of the world-view-projection minus
// a times its w row, so every boundary passes through the eye and a tile's two
// planes bound a wedge in front of it only. depth is the w row (ahead of the eye).
struct TilePlanes
{
    float columns[kLightClusterColumns + 1][4];
    float rows[kLightClusterRows + 1][4];
    float depth[4];
};

void UnitPlane(const float *m, unsigned int axis, float ndc, float (&plane)[4])
{
    for(unsigned int component = 0; component < 4; ++component)
        plane[component] = m[component * 4 + axis] - ndc * m[component * 4 + 3];
    const float length = std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
    if(length > 0.0f)
        for(float &component : plane)
            component /= length;
}

float PlaneDistance(const float (&plane)[4], const float *p)
{
    return plane[0] * p[0] + plane[1] * p[1] + plane[2] * p[2] + plane[3];
}

// Bit t set when the sphere reaches the wedge between boundaries t and t + 1.
std::uint32_t TileMask(const float (*planes)[4], unsigned int tiles, const float *p, float r)
{
    std::uint32_t mask = 0;
    for(unsigned int tile = 0; tile < tiles; ++tile)
        if(PlaneDistance(planes[tile], p) >= -r && PlaneDistance(planes[tile + 1], p) <= r)
            mask |= 1u << tile;
    return mask;
}

std::uint32_t Bits(float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

bool UsableLight(const RenderPointLight &light)
{
    const float range = light.positionRange[3];
    if(!(range > 0.0f) || !std::isfinite(1.0f / (range * range)))
        return false;
    for(int component = 0; component < 4; ++component)
        if(!std::isfinite(light.positionRange[component]) || !std::isfinite(light.color[component]))
            return false;
    return true;
}

unsigned int Slice(float distance, float scale, float bias)
{
    const float slice = std::log(std::max(distance, kLightClusterNear)) * scale + bias;
    return static_cast<unsigned int>(std::clamp(slice, 0.0f, static_cast<float>(kLightClusterSlices - 1)));
}
}

void BuildLightClusters(const FramePointLights &lights, const StageShaderConstants &constants,
    float width, float height, LightClusterData &out)
{
    const unsigned int count = std::min(lights.count, kMaxFramePointLights);
    out.words.assign(kLightClusterBufferWords, 0u);
    const float scale = static_cast<float>(kLightClusterSlices) / std::log(kLightClusterFar / kLightClusterNear);
    const float bias = -std::log(kLightClusterNear) * scale;
    out.parameters[0] = width > 0.0f && height > 0.0f ? width : 0.0f;
    out.parameters[1] = height;
    out.parameters[2] = scale;
    out.parameters[3] = bias;
    if(!(out.parameters[0] > 0.0f))
        return;

    const float *m = constants.worldViewProjection;
    TilePlanes planes;
    for(unsigned int column = 0; column <= kLightClusterColumns; ++column)
        UnitPlane(m, 0, -1.0f + 2.0f * static_cast<float>(column) / kLightClusterColumns, planes.columns[column]);
    for(unsigned int row = 0; row <= kLightClusterRows; ++row)
        UnitPlane(m, 1, -1.0f + 2.0f * static_cast<float>(row) / kLightClusterRows, planes.rows[row]);
    UnitPlane(m, 3, 0.0f, planes.depth);

    std::uint32_t *masks = out.words.data() + kLightClusterTableWords;
    bool covered = false;
    for(unsigned int index = 0; index < count; ++index)
    {
        const RenderPointLight &light = lights.lights[index];
        if(!UsableLight(light))
            continue;
        const float range = light.positionRange[3];
        float slot = -1.0f;
        if(light.castsShadow)
            for(unsigned int shadow = 0; shadow < kPointShadowLightCount && shadow < constants.pointShadowParameters[0]; ++shadow)
                if(std::equal(light.positionRange, light.positionRange + 4, constants.pointShadowPositionRange[shadow]))
                    slot = static_cast<float>(shadow);
        float level[4];
        Photometry::PointLightLevel(light.color, level);
        const float values[kLightClusterWords] = {light.positionRange[0], light.positionRange[1], light.positionRange[2],
            1.0f / (range * range), light.color[0], light.color[1], light.color[2], light.color[3],
            slot, light.castsShadow ? 1.0f : 0.0f, light.photometric ? 1.0f : 0.0f, light.sourceRadius,
            level[0], level[1], level[2], level[3]};
        std::uint32_t *words = out.words.data() + index * kLightClusterWords;
        for(unsigned int word = 0; word < kLightClusterWords; ++word)
            words[word] = Bits(values[word]);

        // Each axis' wedges the sphere reaches, and the distance slices of its
        // shell around the camera (the shader's slices are camera distances).
        const float *p = light.positionRange;
        const float dx = p[0] - constants.cameraPosition[0], dy = p[1] - constants.cameraPosition[1],
            dz = p[2] - constants.cameraPosition[2];
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if(PlaneDistance(planes.depth, p) <= -range || distance - range > kLightClusterFar)
            continue;
        const std::uint32_t columns = TileMask(planes.columns, kLightClusterColumns, p, range);
        const std::uint32_t rows = TileMask(planes.rows, kLightClusterRows, p, range);
        if(!columns || !rows)
            continue;
        covered = true;
        const std::uint32_t bit = 1u << (index % 32);
        const unsigned int lastSlice = Slice(distance + range, scale, bias);
        for(unsigned int slice = Slice(distance - range, scale, bias); slice <= lastSlice; ++slice)
            for(unsigned int row = 0; row < kLightClusterRows; ++row)
                for(unsigned int column = 0; column < kLightClusterColumns; ++column)
                    if((rows >> row & 1u) && (columns >> column & 1u))
                        masks[((slice * kLightClusterRows + row) * kLightClusterColumns + column) *
                            kLightClusterMaskWords + index / 32] |= bit;
    }
    // No light reaches the view: the draws skip their lamps altogether.
    if(!covered)
        out.parameters[0] = 0.0f;
}

LightClusterCache::Resolved LightClusterCache::Resolve(const FramePointLights &lights,
    const StageShaderConstants &constants, float width, float height)
{
    const unsigned int count = std::min(lights.count, kMaxFramePointLights);
    // The key's storage stays with the thread between draws.
    thread_local std::vector<float> key;
    key.clear();
    key.insert(key.end(), {width, height, constants.cameraPosition[0], constants.cameraPosition[1],
        constants.cameraPosition[2], constants.pointShadowParameters[0], static_cast<float>(count)});
    key.insert(key.end(), constants.worldViewProjection, constants.worldViewProjection + 16);
    // A list with a revision is known by it; one without, by its lights.
    for(unsigned int index = 0; index < (lights.revision ? 0u : count); ++index)
    {
        const auto &light = lights.lights[index];
        key.insert(key.end(), light.positionRange, light.positionRange + 4);
        key.insert(key.end(), light.color, light.color + 4);
        key.push_back(light.castsShadow ? 1.0f : 0.0f);
        key.push_back(light.photometric ? 1.0f : 0.0f);
        key.push_back(light.sourceRadius);
    }
    for(unsigned int shadow = 0; shadow < kPointShadowLightCount && shadow < constants.pointShadowParameters[0]; ++shadow)
        key.insert(key.end(), constants.pointShadowPositionRange[shadow], constants.pointShadowPositionRange[shadow] + 4);

    ++clock_;
    Entry *oldest = &entries_[0];
    for(Entry &entry : entries_)
    {
        if(entry.generation && entry.revision == lights.revision && entry.key == key)
        {
            entry.used = clock_;
            return {static_cast<unsigned int>(&entry - entries_.data()), entry.generation, &entry.data};
        }
        if(entry.used < oldest->used)
            oldest = &entry;
    }
    oldest->key = key;
    oldest->revision = lights.revision;
    BuildLightClusters(lights, constants, width, height, oldest->data);
    oldest->generation = ++generation_;
    oldest->used = clock_;
    return {static_cast<unsigned int>(oldest - entries_.data()), oldest->generation, &oldest->data};
}

void LightClusterCache::Clear()
{
    for(Entry &entry : entries_)
        entry = {};
    clock_ = 0;
}
}
