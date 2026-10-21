#include "render/shared/LightClusters.h"
#include "render/shared/PointLightFalloff.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Priston::Render
{
namespace
{
struct ClusterBox
{
    unsigned int light = 0;
    unsigned int column[2] = {}, row[2] = {}, slice[2] = {};
};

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

unsigned int Tile(float ndc, unsigned int tiles)
{
    const float tile = (ndc * 0.5f + 0.5f) * static_cast<float>(tiles);
    return static_cast<unsigned int>(std::clamp(tile, 0.0f, static_cast<float>(tiles - 1)));
}

// Screen tiles and distance slices covered by the light's bounding box; false
// when the light cannot reach the view.
bool Cover(const RenderPointLight &light, const float *m, const float *camera, float scale, float bias, ClusterBox &box)
{
    const float *p = light.positionRange;
    const float r = p[3];
    float lowX = 1.0f, highX = -1.0f, lowY = 1.0f, highY = -1.0f;
    bool behind = false;
    for(unsigned int corner = 0; corner < 8; ++corner)
    {
        const float x = p[0] + (corner & 1 ? r : -r);
        const float y = p[1] + (corner & 2 ? r : -r);
        const float z = p[2] + (corner & 4 ? r : -r);
        const float w = x * m[3] + y * m[7] + z * m[11] + m[15];
        if(!(w > 1e-3f))
        {
            behind = true;
            break;
        }
        const float cx = (x * m[0] + y * m[4] + z * m[8] + m[12]) / w;
        const float cy = (x * m[1] + y * m[5] + z * m[9] + m[13]) / w;
        lowX = std::min(lowX, cx); highX = std::max(highX, cx);
        lowY = std::min(lowY, cy); highY = std::max(highY, cy);
    }
    if(behind)
    {
        lowX = lowY = -1.0f;
        highX = highY = 1.0f;
    }
    else if(highX < -1.0f || lowX > 1.0f || highY < -1.0f || lowY > 1.0f)
        return false;
    const float dx = p[0] - camera[0], dy = p[1] - camera[1], dz = p[2] - camera[2];
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    if(distance - r > kLightClusterFar)
        return false;
    box.column[0] = Tile(lowX, kLightClusterColumns); box.column[1] = Tile(highX, kLightClusterColumns);
    box.row[0] = Tile(lowY, kLightClusterRows); box.row[1] = Tile(highY, kLightClusterRows);
    box.slice[0] = Slice(distance - r, scale, bias); box.slice[1] = Slice(distance + r, scale, bias);
    return true;
}
}

void BuildLightClusters(const FramePointLights &lights, const StageShaderConstants &constants,
    float width, float height, LightClusterData &out)
{
    const unsigned int count = std::min(lights.count, kMaxFramePointLights);
    out.words.assign(kLightClusterCount + kMaxFramePointLights * kLightClusterWords, 0u);
    const float scale = static_cast<float>(kLightClusterSlices) / std::log(kLightClusterFar / kLightClusterNear);
    const float bias = -std::log(kLightClusterNear) * scale;
    out.parameters[0] = width > 0.0f && height > 0.0f ? width : 0.0f;
    out.parameters[1] = height;
    out.parameters[2] = scale;
    out.parameters[3] = bias;
    if(!(out.parameters[0] > 0.0f))
        return;

    // The strongest lights claim capped clusters first.
    std::vector<unsigned int> order;
    order.reserve(count);
    for(unsigned int index = 0; index < count; ++index)
    {
        const RenderPointLight &light = lights.lights[index];
        std::uint32_t *words = out.words.data() + kLightClusterCount + index * kLightClusterWords;
        if(!UsableLight(light))
            continue;
        const float range = light.positionRange[3];
        float slot = -1.0f;
        if(light.castsShadow)
            for(unsigned int shadow = 0; shadow < kPointShadowLightCount && shadow < constants.pointShadowParameters[0]; ++shadow)
                if(std::equal(light.positionRange, light.positionRange + 4, constants.pointShadowPositionRange[shadow]))
                    slot = static_cast<float>(shadow);
        const float values[kLightClusterWords] = {light.positionRange[0], light.positionRange[1], light.positionRange[2],
            1.0f / (range * range), light.color[0], light.color[1], light.color[2], light.color[3],
            slot, light.castsShadow ? 1.0f : 0.0f, light.photometric ? 1.0f : 0.0f, light.sourceRadius};
        for(unsigned int word = 0; word < kLightClusterWords; ++word)
            words[word] = Bits(values[word]);
        order.push_back(index);
    }
    const auto strength = [&](unsigned int index) { return PointLightReferenceStrength(lights.lights[index]); };
    std::stable_sort(order.begin(), order.end(), [&](unsigned int a, unsigned int b) { return strength(a) > strength(b); });

    std::vector<ClusterBox> boxes;
    boxes.reserve(order.size());
    std::vector<std::uint32_t> counts(kLightClusterCount, 0u);
    std::size_t total = 0;
    for(const unsigned int index : order)
    {
        ClusterBox box;
        box.light = index;
        if(!Cover(lights.lights[index], constants.worldViewProjection, constants.cameraPosition, scale, bias, box))
            continue;
        for(unsigned int slice = box.slice[0]; slice <= box.slice[1]; ++slice)
            for(unsigned int row = box.row[0]; row <= box.row[1]; ++row)
                for(unsigned int column = box.column[0]; column <= box.column[1]; ++column)
                {
                    auto &cluster = counts[(slice * kLightClusterRows + row) * kLightClusterColumns + column];
                    if(cluster < kMaxClusterLights && total < kLightClusterIndexCapacity)
                    {
                        ++cluster;
                        ++total;
                    }
                }
        boxes.push_back(box);
    }
    std::vector<std::uint32_t> offsets(kLightClusterCount, 0u);
    std::uint32_t offset = 0;
    for(unsigned int cluster = 0; cluster < kLightClusterCount; ++cluster)
    {
        offsets[cluster] = offset;
        out.words[cluster] = (offset << 8) | counts[cluster];
        offset += counts[cluster];
    }
    const std::size_t listStart = out.words.size();
    out.words.resize(listStart + offset, 0u);
    std::vector<std::uint32_t> filled(kLightClusterCount, 0u);
    for(const ClusterBox &box : boxes)
        for(unsigned int slice = box.slice[0]; slice <= box.slice[1]; ++slice)
            for(unsigned int row = box.row[0]; row <= box.row[1]; ++row)
                for(unsigned int column = box.column[0]; column <= box.column[1]; ++column)
                {
                    const unsigned int cluster = (slice * kLightClusterRows + row) * kLightClusterColumns + column;
                    if(filled[cluster] < counts[cluster])
                        out.words[listStart + offsets[cluster] + filled[cluster]++] = box.light;
                }
}

LightClusterCache::Resolved LightClusterCache::Resolve(const FramePointLights &lights,
    const StageShaderConstants &constants, float width, float height)
{
    const unsigned int count = std::min(lights.count, kMaxFramePointLights);
    std::vector<float> key;
    key.reserve(24 + count * 9 + kPointShadowLightCount * 4);
    key.insert(key.end(), {width, height, constants.cameraPosition[0], constants.cameraPosition[1],
        constants.cameraPosition[2], constants.pointShadowParameters[0], static_cast<float>(count)});
    key.insert(key.end(), constants.worldViewProjection, constants.worldViewProjection + 16);
    for(unsigned int index = 0; index < count; ++index)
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
        if(entry.generation && entry.key == key)
        {
            entry.used = clock_;
            return {static_cast<unsigned int>(&entry - entries_.data()), entry.generation, &entry.data};
        }
        if(entry.used < oldest->used)
            oldest = &entry;
    }
    oldest->key = std::move(key);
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
