#pragma once
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>
#include "EnvironmentLightingChecks.h"
#include "render/scene/PointShadow.h"

// Rotate the receiver and inverse camera together. Every atlas face is tested
// with a lamp incident on the camera-facing surface, not a back-lit plane.
inline Priston::Render::StageMesh PointShadowReceiverMesh(const float forward[3],
    Priston::Render::StageShaderConstants& constants)
{
    using namespace Priston::Render;
    const auto source = EnvironmentReceiverMesh(false);
    auto vertices = source.Vertices();
    auto indices = source.Indices();
    auto batches = source.Batches();
    const float right[3] = {forward[1] != 0 ? 1.0f : forward[2], 0, -forward[0]};
    const float up[3] = {forward[1] * right[2] - forward[2] * right[1],
        forward[2] * right[0] - forward[0] * right[2],
        forward[0] * right[1] - forward[1] * right[0]};
    std::fill_n(constants.worldViewProjection, 16, 0.0f);
    constants.worldViewProjection[15] = 1;
    for(unsigned axis = 0; axis < 3; ++axis)
    {
        constants.worldViewProjection[axis * 4] = right[axis];
        constants.worldViewProjection[axis * 4 + 1] = up[axis];
        constants.worldViewProjection[axis * 4 + 2] = forward[axis];
    }
    auto& batch = batches[0];
    batch.hasBounds = true;
    for(unsigned i = 0; i < vertices.size(); ++i)
    {
        auto& vertex = vertices[i];
        float position[3];
        for(unsigned axis = 0; axis < 3; ++axis)
        {
            position[axis] = vertex.x * right[axis] + vertex.y * up[axis] + vertex.z * forward[axis];
            batch.boundsMin[axis] = i ? std::min(batch.boundsMin[axis], position[axis]) : position[axis];
            batch.boundsMax[axis] = i ? std::max(batch.boundsMax[axis], position[axis]) : position[axis];
        }
        vertex.x = position[0]; vertex.y = position[1]; vertex.z = position[2];
    }
    StageMesh mesh;
    if(!mesh.SetData(vertices, indices, batches)) throw std::runtime_error("point receiver mesh failed");
    return mesh;
}

// Outdoor cloth must not be lit through its back, even for an emitter without
// atlas residency. Two incident emitters must keep independent visibility.
template<class Fixture>
void CheckOutdoorLampReceivers(Fixture& fixture, bool outdoor = true)
{
    using namespace Priston::Render;
    const auto saved = fixture.constants;
    const auto savedLights = fixture.frameLights;
    const auto savedBatch = fixture.batches[0];
    const auto check = [](bool value, const char* message) { if(!value) throw std::runtime_error(message); };
    fixture.SmoothReceiver(false);
    // An opaque thin wall: a lamp behind it does not light its visible face
    // (thin two-sided cut-outs, foliage, take light on either face).
    fixture.batches[0].alphaTest = false;
    fixture.Alpha(0);
    fixture.constants.shadowParameters[0] = 0;
    fixture.constants.pointLightParameters[1] = 1;
    fixture.constants.environmentAmbient[3] = outdoor ? 1.0f : 0.0f;
    // Outdoors the lamps' levels become light and the sky shows encoded.
    fixture.constants.photometricLight[0] = fixture.constants.photometricLight[1] = outdoor ? 1.0f : 0.0f;
    const int sky = outdoor ? DisplayByte(40.0f / 255) : 40;
    for(int c = 0; c < 3; ++c)
    {
        fixture.constants.environmentAmbient[c] = 40.0f / 255;
        fixture.constants.environmentSunlight[c] = 0;
        fixture.constants.colorAdjustment[c] = outdoor ? 0.0f : -215.0f;
    }
    // A ground as bright as the sky: the ambient is the same in every direction.
    fixture.constants.environmentSunlight[3] = 1;
    auto& batch = fixture.batches[0].geometry;
    batch.hasBounds = true;
    batch.boundsMin[0] = batch.boundsMin[1] = -1;
    batch.boundsMax[0] = batch.boundsMax[1] = 3;
    batch.boundsMin[2] = batch.boundsMax[2] = 0.5f;
    const auto center = (fixture.height / 2 * fixture.width + fixture.width / 2) * 4;
    fixture.frameLights = {};
    fixture.frameLights.count = 2;
    fixture.frameLights.lights[0] = {{0, 0, -99.5f, 500}, {100, 0, 0, 0}, true};
    fixture.frameLights.lights[1] = {{0, 0, 100.5f, 500}, {0, 100, 0, 0}, true};
    fixture.constants.pointShadowParameters[0] = 0;
    fixture.Draw();
    auto pixels = fixture.Pixels();
    check(pixels[center] > 130 && std::abs(int(pixels[center + 1]) - sky) <= 1,
        "outdoor lamp illuminates the inside/back of a thin surface");
    fixture.frameLights.lights[1].castsShadow = false;
    fixture.Draw();
    check(fixture.Pixels()[center + 1] > 130, "effect/fill lost its compatibility lighting");

    fixture.frameLights.lights[1] = {{20, 0, -99.5f, 500}, {0, 0, 100, 0}, true};
    fixture.constants.pointShadowParameters[1] = 1.0f / 8;
    fixture.constants.pointShadowParameters[2] = 4;
    std::fill_n(fixture.constants.pointShadowStrength, kPointShadowLightCount, 1.0f);
    for(auto& position : fixture.constants.pointShadowPositionRange) std::fill_n(position, 4, 0.0f);
    std::copy_n(fixture.frameLights.lights[0].positionRange, 4, fixture.constants.pointShadowPositionRange[0]);
    std::copy_n(fixture.frameLights.lights[1].positionRange, 4,
        fixture.constants.pointShadowPositionRange[kPointShadowLightCount - 1]);
    for(unsigned blocked = 0; blocked < 4; ++blocked)
    {
        constexpr unsigned resolution = 8, face = 4;
        std::vector<float> depth(resolution * resolution * kPointShadowLightCount * kPointShadowFaceCount, 1.0f);
        for(unsigned emitter = 0; emitter < 2; ++emitter)
            if(blocked & (1u << emitter))
                std::fill_n(depth.begin() + PointShadowFaceSlice(emitter ? kPointShadowLightCount - 1 : 0, face) *
                    resolution * resolution, resolution * resolution, 0.1f);
        fixture.PointAtlasData(resolution, depth);
        fixture.constants.pointShadowParameters[0] = kPointShadowLightCount;
        fixture.Draw();
        pixels = fixture.Pixels();
        SaveRenderEvidence(pixels, fixture.width, fixture.height,
            std::string(outdoor ? "lamps-outdoor-" : "lamps-indoor-") + std::to_string(blocked));
        check((blocked & 1) ? std::abs(int(pixels[center]) - sky) <= 1 : pixels[center] > 130,
            "first overlapping lamp has incorrect visibility");
        check((blocked & 2) ? std::abs(int(pixels[center + 2]) - sky) <= 1 : pixels[center + 2] > 130,
            "second overlapping lamp has incorrect visibility");
        check(std::abs(int(pixels[center + 1]) - sky) <= 1, "local occlusion darkened ambient sky");
    }
    fixture.constants = saved;
    fixture.frameLights = savedLights;
    fixture.batches[0] = savedBatch;
    if(outdoor) CheckOutdoorLampReceivers(fixture, false);
}

// All six atlas directions must occlude only the matching emitter's dynamic
// light, preserving the receiver's authored base color.
template<class Fixture>
void CheckPointShadowReceivers(Fixture& fixture)
{
    const auto saved = fixture.constants;
    const auto savedBatch = fixture.batches[0];
    const auto savedLights = fixture.frameLights;
    const auto check = [](bool value, const char* message) {
        if(!value) throw std::runtime_error(message);
    };
    fixture.Alpha(0);
    fixture.constants.shadowParameters[0] = 0;
    fixture.constants.pointLightParameters[1] = 1;
    fixture.constants.pointShadowParameters[1] = 1.0f / 8;
    fixture.constants.pointShadowParameters[2] = 4;
    std::fill_n(fixture.constants.pointShadowStrength, Priston::Render::kPointShadowLightCount, 1.0f);
    for(int c = 0; c < 3; ++c) fixture.constants.colorAdjustment[c] = -215;
    auto& batch = fixture.batches[0].geometry;
    batch.hasBounds = true;
    batch.boundsMin[0] = batch.boundsMin[1] = -1;
    batch.boundsMax[0] = batch.boundsMax[1] = 3;
    batch.boundsMin[2] = batch.boundsMax[2] = 0.5f;
    const auto center = static_cast<std::size_t>(fixture.height / 2 * fixture.width + fixture.width / 2) * 4;
    const float directions[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    for(unsigned slot = 0; slot < Priston::Render::kPointShadowLightCount; ++slot)
        for(unsigned face = 0; face < 6; ++face)
        {
            fixture.PointReceiver(directions[face]);
            fixture.frameLights = {};
            fixture.frameLights.count = 1;
            auto& light = fixture.frameLights.lights[0];
            for(int axis = 0; axis < 3; ++axis) light.positionRange[axis] = -99.5f * directions[face][axis];
            light.positionRange[3] = 500;
            light.color[0] = light.color[1] = light.color[2] = 100;
            light.castsShadow = true;
            for(auto& position : fixture.constants.pointShadowPositionRange) std::fill_n(position, 4, 0.0f);
            std::copy_n(light.positionRange, 4, fixture.constants.pointShadowPositionRange[slot]);
            fixture.PointAtlas(slot, face);
            fixture.constants.pointShadowParameters[0] = 0;
            fixture.Draw();
            const auto unshadowed = fixture.Pixels();
            check(std::abs(int(unshadowed[center]) - 136) <= 1,
                "incident map lamp has incorrect unoccluded intensity");
            fixture.constants.pointShadowParameters[0] = static_cast<float>(slot + 1);
            fixture.Draw();
            const auto shadowed = fixture.Pixels();
            for(unsigned c = 0; c < 3; ++c)
                check(std::abs(int(shadowed[center + c]) - 40) <= 1,
                    "point shadow addressed wrong face/slot or darkened ambient");
            fixture.PointAtlas(slot, (face + 1) % 6);
            fixture.Draw();
            check(fixture.Pixels() == unshadowed, "neighboring atlas face leaked into a lit receiver");
            fixture.PointAtlas(slot, face);
            light.castsShadow = false;
            fixture.Draw();
            check(fixture.Pixels() == unshadowed, "effect inherited an authored emitter's shadow");
        }
    fixture.constants = saved;
    fixture.SmoothReceiver(false);
    fixture.batches[0] = savedBatch;
    fixture.frameLights = savedLights;
}

// Perspective depth of the receiver itself, not a constant-depth fake blocker.
// A grazing point light exposes per-texel self-shadow bands and excessive bias.
template<class Fixture>
void CheckPointShadowReceiverPlane(Fixture& fixture)
{
    const auto saved = fixture.constants;
    const auto savedLights = fixture.frameLights;
    const auto savedBatch = fixture.batches[0];
    fixture.Alpha(0);
    fixture.constants.shadowParameters[0] = 0;
    fixture.constants.pointLightParameters[1] = 1;
    fixture.constants.pointShadowParameters[1] = 1.0f / 512;
    fixture.constants.pointShadowParameters[2] = 4;
    std::fill_n(fixture.constants.pointShadowStrength, Priston::Render::kPointShadowLightCount, 1.0f);
    for(int c = 0; c < 3; ++c) fixture.constants.colorAdjustment[c] = -215;
    auto& batch = fixture.batches[0].geometry;
    batch.hasBounds = true;
    batch.boundsMin[0] = batch.boundsMin[1] = -1;
    batch.boundsMax[0] = batch.boundsMax[1] = 3;
    batch.boundsMin[2] = batch.boundsMax[2] = 0.5f;
    fixture.frameLights = {};
    fixture.frameLights.count = 1;
    auto& light = fixture.frameLights.lights[0];
    // Strong incident light keeps the grazing cosine measurable without
    // saturating the receiver. Its position is in front of the surface.
    light = {{-400, 0, -19.5f, 1200}, {4000, 3200, 2400, 0}, true};
    constexpr float rightZ[6] = {-1,1,0,0,0,0};
    constexpr float upZ[6] = {0,0,-1,1,0,0};
    constexpr float forwardZ[6] = {0,0,0,0,1,-1};
    constexpr unsigned resolution = 512;
    for(float sourceX : {-400.0f, -400.3f, -650.0f})
    {
        light.positionRange[0] = sourceX;
        std::copy_n(light.positionRange, 4, fixture.constants.pointShadowPositionRange[0]);
        fixture.constants.pointShadowParameters[0] = 0;
        fixture.Draw();
        const auto lit = fixture.Pixels();
        if(lit[(fixture.height / 2 * fixture.width + fixture.width / 2) * 4] < 100)
            throw std::runtime_error("grazing point-light fixture has no incident light");
        for(float separation : {0.0f, 0.25f})
        {
            std::vector<float> pixels(resolution * resolution * Priston::Render::kPointShadowLightCount *
                Priston::Render::kPointShadowFaceCount, 1.0f);
            for(unsigned face = 0; face < 6; ++face)
                for(unsigned y = 0; y < resolution; ++y)
                    for(unsigned x = 0; x < resolution; ++x)
                    {
                        const float sx = 2 * (x + 0.5f) / resolution - 1;
                        const float sy = fixture.PointAtlasYSign() * (2 * (y + 0.5f) / resolution - 1);
                        const float rayZ = sx * rightZ[face] + sy * upZ[face] + forwardZ[face];
                        const float depth = rayZ != 0 ? (20 - separation) / rayZ : -1;
                        if(depth > 4 && depth < 1200)
                            pixels[(face * resolution + y) * resolution + x] =
                                1200.0f / 1196.0f * (1 - 4 / depth);
                    }
            fixture.PointAtlasData(resolution, pixels);
            fixture.constants.pointShadowParameters[0] = 1;
            fixture.Draw();
            const auto received = fixture.Pixels();
            unsigned darkened = 0;
            for(std::size_t i = 0; i < received.size(); i += 4)
            {
                if(lit[i] > received[i] + 10) ++darkened;
                if(separation == 0 && std::abs(int(lit[i]) - int(received[i])) > 2)
                    throw std::runtime_error("grazing point-light receiver self-shadowed");
            }
            if(separation > 0 && darkened < received.size() / 8)
                throw std::runtime_error("point receiver bias erased a nearby blocker");
        }
    }
    fixture.constants = saved;
    fixture.frameLights = savedLights;
    fixture.batches[0] = savedBatch;
}
