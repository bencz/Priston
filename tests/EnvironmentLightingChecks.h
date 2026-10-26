#pragma once

#include <cmath>
#include <array>
#include <stdexcept>
#include <vector>
#include "render/scene/RenderMesh.h"
#include "render/shared/EnvironmentLighting.h"
#include "render/shared/HdrComposition.h"
#include "presentation/environment/EnvironmentLighting.h"
#include "RenderEvidence.h"

inline Priston::Render::StageMesh EnvironmentReceiverMesh(bool smooth)
{
    using namespace Priston::Render;
    std::vector<WorldVertex> vertices(3);
    vertices[0].x = -1; vertices[0].y = -1;
    vertices[1].x = 3; vertices[1].y = -1;
    vertices[2].x = -1; vertices[2].y = 3;
    for(auto& v : vertices)
    {
        v.z = 0.5f;
        for(auto& channel : v.light) channel = 255;
        v.uv[0][0] = (v.x + 1) * 1.3f; v.uv[0][1] = (v.y + 1) * 1.3f;
        if(smooth) { v.nx = v.x == 3 ? 0.8f : -0.8f; v.nz = -0.6f; }
    }
    MeshBatch batch{}; batch.indexCount = 3; batch.descriptor.textureCount = 1;
    batch.descriptor.cullMode = CullMode::None;
    std::vector<MeshBatch> batches{batch}; std::vector<unsigned> indices{0, 1, 2};
    StageMesh mesh;
    if(!mesh.SetData(vertices, indices, batches)) throw std::runtime_error("environment mesh failed");
    return mesh;
}

struct EnvironmentSkinnedReceiver
{
    std::array<Priston::Render::SkinnedVertex, 3> vertices{};
    std::array<unsigned, 3> indices{0, 1, 2};
    // Rotate, scale nonuniformly and mirror Z; translating Z preserves the
    // same receiver plane. An ordinary direction transform gives wrong light.
    float palette[16] = {0, 2, 0, 0, -0.5f, 0, 0, 0, 0, 0, -1, 0, 0, 0, 1, 1};
    Priston::Render::ActorNormalMatrix lighting{{{0, -2, 0, 0}, {0.5f, 0, 0, 0}, {0, 0, -1, 0}}};
    float anchor[3]{};
    EnvironmentSkinnedReceiver()
    {
        const auto mesh = EnvironmentReceiverMesh(true);
        for(unsigned i = 0; i < vertices.size(); ++i)
        {
            const auto& source = mesh.Vertices()[i];
            auto& v = vertices[i];
            v.position[0] = source.y * 0.5f;
            v.position[1] = source.x * -2.0f;
            v.position[2] = source.z;
            v.normal[1] = source.nx * -0.5f;
            v.normal[2] = -source.nz;
            v.weights[0] = 1;
            for(auto &channel : v.light) channel = 255;
            v.uv[0][0] = source.uv[0][0]; v.uv[0][1] = source.uv[0][1];
        }
    }
};

inline int DisplayByte(float linear)
{
    return static_cast<int>(std::lround(255.0f * Priston::Render::LinearToSrgb(linear)));
}

// Identical pixel assertions exercise both production fragment shaders. An
// outdoor receiver shows its linear light encoded as sRGB: the white albedo
// times sky, sun at its incidence and lamps.
template<class Fixture>
void CheckEnvironmentLighting(Fixture& fixture)
{
    const auto saved = fixture.constants;
    const auto savedBatch = fixture.batches[0];
    const auto check = [](bool value, const char* message) { if(!value) throw std::runtime_error(message); };
    // An opaque receiver: a thin two-sided cut-out takes light on either face.
    fixture.batches[0].alphaTest = false;
    fixture.Alpha(0);
    fixture.constants.shadowParameters[0] = 0;
    fixture.constants.environmentAmbient[0] = 0.2f;
    fixture.constants.environmentAmbient[1] = 0.3f;
    fixture.constants.environmentAmbient[2] = 0.4f;
    fixture.constants.environmentAmbient[3] = 1;
    fixture.constants.environmentSunlight[0] = 0.4f;
    fixture.constants.environmentSunlight[1] = 0.2f;
    fixture.constants.environmentSunlight[2] = 0.1f;
    fixture.constants.environmentToSun[2] = -1;
    // An effect light's radiance per level^1.4.
    fixture.constants.photometricLight[1] = 1.0f;
    // A ground as bright as the sky: the ambient is the same in every direction.
    fixture.constants.environmentSunlight[3] = 1;
    fixture.SmoothReceiver(true);
    fixture.Plane(0, 0, 0.8f, 0, false);
    for(bool shadows : {false, true})
    for(bool skinned : {false, true})
    {
        fixture.constants.shadowParameters[0] = shadows ? 0.65f : 0.0f;
        if(skinned) fixture.DrawSmoothSkinned(); else fixture.Draw();
        const auto pixels = fixture.Pixels();
        SaveRenderEvidence(pixels, fixture.width, fixture.height,
            std::string("environment-smooth-") + (skinned ? "skinned-" : "static-") + (shadows ? "shadow" : "sun"));
        for(int x : {fixture.width / 4, fixture.width / 2, fixture.width * 3 / 4})
        {
            const float worldX = 2.0f * (x + 0.5f) / fixture.width - 1.0f;
            const float nx = 0.4f * worldX - 0.4f;
            const float incidence = 0.6f / std::sqrt(nx * nx + 0.36f);
            const auto index = (fixture.height / 2 * fixture.width + x) * 4;
            for(int channel = 0; channel < 3; ++channel)
            {
                const int expected = DisplayByte(fixture.constants.environmentAmbient[channel] +
                    fixture.constants.environmentSunlight[channel] * incidence);
                check(std::abs(int(pixels[index + channel]) - expected) <= 2,
                    skinned ? "skinned normal transform/interpolation failed" :
                    "directional lighting ignored interpolated authored normals");
            }
        }
    }
    fixture.SmoothReceiver(false);
    fixture.constants.environmentSunlight[0] = fixture.constants.environmentSunlight[1] =
        fixture.constants.environmentSunlight[2] = 0;
    auto& batch = fixture.batches[0].geometry;
    batch.hasBounds = true;
    batch.boundsMin[0] = batch.boundsMin[1] = -1;
    batch.boundsMax[0] = batch.boundsMax[1] = 3;
    batch.boundsMin[2] = batch.boundsMax[2] = 0.5f;
    // Finite, practically uniform light lets both vertex/pixel modes share
    // an exact expectation: the effect light's level^1.4 adds to the sky's
    // light, neither tinted by it nor changing the opacity.
    fixture.frameLights.count = 1;
    fixture.frameLights.lights[0] = {{0, 0, 0.5f, 10000}, {40, 20, 10, 0}};
    const auto lampLight = [&](int channel) {
        return std::pow(fixture.frameLights.lights[0].color[channel] / 255.0f, 1.4f);
    };
    for(float quality : {0.0f, 1.0f})
    {
        fixture.constants.pointLightParameters[1] = quality;
        fixture.Draw();
        const auto colored = fixture.Pixels();
        SaveRenderEvidence(colored, fixture.width, fixture.height,
            quality > 0.5f ? "environment-night-pixel" : "environment-night-vertex");
        const auto center = (fixture.height / 2 * fixture.width + fixture.width / 2) * 4;
        for(int channel = 0; channel < 3; ++channel)
            check(std::abs(int(colored[center + channel]) -
                DisplayByte(fixture.constants.environmentAmbient[channel] + lampLight(channel))) <= 1,
                "global illumination tinted or suppressed a local light");
        check(colored[center + 3] == 255, "environment changed opacity");
    }
    fixture.constants.environmentSunlight[0] = 0.4f;
    fixture.constants.environmentSunlight[1] = 0.2f;
    fixture.constants.environmentSunlight[2] = 0.1f;
    fixture.Plane(0, 0, 0.8f, 0, true);
    fixture.constants.shadowParameters[0] = 1;
    fixture.Draw();
    const auto shadowed = fixture.Pixels();
    SaveRenderEvidence(shadowed, fixture.width, fixture.height, "environment-sun-occlusion");
    const auto left = (fixture.height / 2 * fixture.width + fixture.width / 4) * 4;
    for(int channel = 0; channel < 3; ++channel)
        check(std::abs(int(shadowed[left + channel]) -
            DisplayByte(fixture.constants.environmentAmbient[channel] + lampLight(channel))) <= 1,
            "sun occlusion incorrectly darkened sky or local lamps");
    // Opacity fades only the occlusion: half opacity lies midway, in light,
    // between the fully shadowed and the unshadowed receiver.
    fixture.constants.shadowParameters[0] = 0;
    fixture.Draw();
    const auto unshadowed = fixture.Pixels();
    fixture.constants.shadowParameters[0] = 0.5f;
    fixture.Draw();
    const auto faded = fixture.Pixels();
    for(int channel = 0; channel < 3; ++channel)
    {
        const auto light = [](unsigned char byte) { return Priston::Render::SrgbToLinear(byte / 255.0f); };
        const int expected = DisplayByte(0.5f * (light(shadowed[left + channel]) + light(unshadowed[left + channel])));
        check(unshadowed[left + channel] > shadowed[left + channel] &&
            std::abs(int(faded[left + channel]) - expected) <= 1,
            "shadow opacity did not fade only the directional occlusion");
    }
    fixture.frameLights = {};
    for(bool rain : {false, true})
    for(bool blocked : {false, true})
    {
        const auto moon = Priston::Presentation::ResolveEnvironmentLighting(0, rain ? 1.0f : 0.0f, rain ? 1.0f : 0.0f);
        Priston::Render::PopulateEnvironmentLighting(moon, fixture.constants);
        // Orient the real night palette toward this fixture's receiver plane.
        // Arc continuity is tested separately in the pure environment contract.
        fixture.constants.environmentToSun[0] = fixture.constants.environmentToSun[1] = 0;
        fixture.constants.environmentToSun[2] = -1;
        const float opacity = Priston::Presentation::DirectionalShadowOpacity(moon);
        check(opacity == (rain ? 0.0f : 1.0f), "moon shadow opacity ignored its perceptible contrast");
        fixture.constants.shadowParameters[0] = opacity;
        fixture.Plane(0, 0, 0.8f, 0, blocked);
        fixture.Draw();
        const auto pixels = fixture.Pixels();
        SaveRenderEvidence(pixels, fixture.width, fixture.height,
            std::string("environment-moon-") + (rain ? "rain-" : "clear-") + (blocked ? "shadow" : "lit"));
        for(int c = 0; c < 3; ++c)
        {
            // Rain leaves no moonlight: no occlusion. The vertical receiver sees
            // half the sky and half the ground, which reflects the sky by its
            // albedo (the light here is horizontal).
            const int expected = DisplayByte(moon.ambient[c] * 0.5f * (1.0f + moon.groundAlbedo) +
                (blocked && !rain ? 0.0f : moon.sunlight[c]));
            check(std::abs(int(pixels[left + c]) - expected) <= 1,
                "night shadow failed to remove only moonlight from the sky budget");
        }
    }
    fixture.constants = saved;
    fixture.batches[0] = savedBatch;
    fixture.frameLights = {};
}
