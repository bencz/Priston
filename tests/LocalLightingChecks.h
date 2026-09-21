#pragma once

#include <cmath>
#include <stdexcept>

// Shared pixel assertions for the real D3D11 and OpenGL world programs.
// Fixture coordinates cover the viewport with ONE deliberately coarse triangle.
template<class Fixture>
void CheckLocalLighting(Fixture& fixture)
{
    const auto saved = fixture.constants;
    const auto savedBatch = fixture.batches[0];
    const auto check = [](bool result, const char* message) {
        if(!result) throw std::runtime_error(message);
    };
    fixture.Alpha(0);
    fixture.constants.shadowParameters[0] = 0;
    fixture.constants.colorAdjustment[0] = fixture.constants.colorAdjustment[1] =
        fixture.constants.colorAdjustment[2] = -200;
    auto& batch = fixture.batches[0].geometry;
    batch.hasBounds = true;
    batch.boundsMin[0] = batch.boundsMin[1] = -1;
    batch.boundsMax[0] = batch.boundsMax[1] = 3;
    batch.boundsMin[2] = batch.boundsMax[2] = 0.5f;
    const auto center = static_cast<std::size_t>(fixture.height / 2 * fixture.width + fixture.width / 2) * 4;
    fixture.constants.pointLightParameters[1] = 0;
    fixture.Draw();
    const auto noLights = fixture.Pixels();
    fixture.constants.pointLightParameters[1] = 1;
    fixture.Draw();
    check(noLights == fixture.Pixels(), "Pixel lighting changed a batch without local lights");
    fixture.frameLights.count = 1;
    fixture.frameLights.lights[0] = {{0, 0, 0.5f, 0.5f}, {180, 0, 0, 0}};
    fixture.constants.pointLightParameters[1] = 0;
    fixture.Draw();
    const auto vertex = fixture.Pixels();
    check(std::abs(int(vertex[center]) - 55) <= 1, "Vertex fixture unexpectedly sees the interior light");
    fixture.constants.pointLightParameters[1] = 1;
    fixture.Draw();
    const auto pixel = fixture.Pixels();
    check(pixel[center] > 230 && std::abs(int(pixel[center + 1]) - 55) <= 1,
          "Local light disappeared inside a coarse triangle or changed an unlit channel");
    check(std::abs(int(pixel[(fixture.width + 1) * 4]) - 55) <= 1,
          "Local light leaked beyond its finite radius");
    fixture.frameLights.lights[0].color[0] = -40;
    fixture.Draw();
    check(std::abs(int(fixture.Pixels()[center]) - 15) <= 1, "Signed subtractive light was lost");
    fixture.frameLights.lights[0].color[3] = -255;
    fixture.Draw();
    check(fixture.Pixels()[center] == 0, "Per-pixel light alpha bypassed material alpha test");
    fixture.frameLights = {};
    fixture.batches[0].alphaTest = false;
    fixture.constants.colorAdjustment[0] = fixture.constants.colorAdjustment[1] =
        fixture.constants.colorAdjustment[2] = 0;
    fixture.constants.colorClipParameters[0] = 1;
    fixture.constants.colorClipParameters[1] = 0;
    fixture.constants.colorClipParameters[2] = 512;
    fixture.Draw();
    check(fixture.Pixels()[center] == 1,
          "Distance color clipping did not retain the legacy 255/256 limit");
    fixture.constants = saved;
    fixture.batches[0] = savedBatch;
}

template<class Fixture>
void CheckBackFacingCoverage(Fixture& fixture)
{
    const auto saved = fixture.constants;
    fixture.Alpha(0);
    fixture.Plane(0, 0, 0.8f, 0, false);
    for(auto& matrix : fixture.constants.lightViewProjection)
    {
        for(auto& component : matrix) component = 0;
        matrix[10] = -1;
        matrix[12] = 2; // Near/middle outside their coverage.
        matrix[14] = matrix[15] = 1;
    }
    const auto center = static_cast<std::size_t>(fixture.height / 2 * fixture.width + fixture.width / 2) * 4;
    for(float x : {0.81f, 0.84f, 0.86f, 0.88f, 0.90f, 1.0f})
    {
        fixture.constants.lightViewProjection[2][12] = x;
        fixture.Draw();
        const float t = std::min(1.0f, std::max(0.0f, (x - 0.82f) / 0.08f));
        const float blend = t * t * (3 - 2 * t);
        const int expected = int(std::lround(255 * (0.35f + 0.65f * blend)));
        if(std::abs(int(fixture.Pixels()[center]) - expected) > 1)
            throw std::runtime_error("Back-facing shadow early-out lost far fade/outside coverage");
    }
    fixture.constants = saved;
}
