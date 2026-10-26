#include "render/shared/VolumetricLighting.h"
#include "render/shared/AmbientOcclusion.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace
{
using namespace Priston::Render;

void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
}

void Transform(const float matrix[16], const float point[4], float result[4])
{
    for(int row = 0; row < 4; ++row)
        result[row] = matrix[row] * point[0] + matrix[4 + row] * point[1] + matrix[8 + row] * point[2] +
            matrix[12 + row] * point[3];
}

// Direct3D perspective camera at `camera` looking along +z.
void Camera(float matrix[16], const float camera[3])
{
    const float yScale = 2.4f, xScale = yScale * 1009.0f / 1920.0f, nearPlane = 20.0f, farPlane = 16384.0f;
    const float q = farPlane / (farPlane - nearPlane);
    const float values[16] = {xScale, 0, 0, 0, 0, yScale, 0, 0, 0, 0, q, 1,
        -xScale * camera[0], -yScale * camera[1], -q * camera[2] - q * nearPlane, -camera[2]};
    for(int i = 0; i < 16; ++i) matrix[i] = values[i];
}

void TestConstants()
{
    const float camera[3] = {52000.0f, 900.0f, -31000.0f};
    float viewProjection[16];
    Camera(viewProjection, camera);
    float lights[3][16] = {};
    for(int cascade = 0; cascade < 3; ++cascade)
        for(int i = 0; i < 16; ++i) lights[cascade][i] = static_cast<float>(cascade * 16 + i);
    const float coverage[3] = {0.9f, 0.93f, 0.97f};
    const float toSun[3] = {0.0f, 3.0f, 4.0f};
    const float sunlight[3] = {0.5f, -0.25f, 0.3f};
    VolumetricShaderConstants constants;
    Require(BuildVolumetricConstants(viewProjection, camera, nullptr, nullptr, lights, coverage, toSun, sunlight, 880.0f,
        11, 1920, 1009, kVolumetricSlices, &constants), "Constants were rejected");

    // A pixel's depth reconstructs its point relative to the camera.
    const float world[4] = {camera[0] + 120.0f, camera[1] - 40.0f, camera[2] + 600.0f, 1.0f};
    float clip[4];
    Transform(viewProjection, world, clip);
    const float ndc[4] = {clip[0] / clip[3], clip[1] / clip[3], clip[2] / clip[3], 1.0f};
    float relative[4];
    Transform(constants.inverseViewProjection, ndc, relative);
    Require(std::fabs(relative[0] / relative[3] - 120.0f) < 0.05f && std::fabs(relative[1] / relative[3] + 40.0f) < 0.05f &&
        std::fabs(relative[2] / relative[3] - 600.0f) < 0.05f, "The inverse camera does not reconstruct positions");

    Require(std::fabs(constants.toSun[0]) < 1e-6f && std::fabs(constants.toSun[1] - 0.6f) < 1e-6f &&
        std::fabs(constants.toSun[2] - 0.8f) < 1e-6f && constants.toSun[3] == kVolumetricAnisotropy,
        "The sun direction is not normalized");
    Require(constants.sunlight[0] == 0.5f * kVolumetricIntensity && constants.sunlight[1] == 0.0f &&
        constants.sunlight[2] == 0.3f * kVolumetricIntensity && constants.sunlight[3] == kVolumetricDensity,
        "Sunlight is not scaled and clamped");
    Require(constants.fog[0] == kVolumetricHeightFalloff && constants.fog[1] == 880.0f &&
        constants.fog[2] == kVolumetricDistance && constants.fog[3] == kVolumetricFar, "Fog parameters are wrong");
    // Sixteen-pixel tiles at this height, the slices from the near to the far distance.
    Require(constants.grid[0] == 120.0f && constants.grid[1] == 64.0f &&
        constants.grid[2] == static_cast<float>(kVolumetricSlices) &&
        std::fabs(constants.grid[3] - std::log(kVolumetricFar / kVolumetricNear)) < 1e-5f &&
        constants.froxel[0] == kVolumetricNear && constants.froxel[1] == kVolumetricCurrentWeight,
        "The froxel grid is wrong");
    Require(constants.previous[3] == 0.0f, "A history without a previous camera continues the view");
    Require(constants.cascadeCoverage[0] == 0.9f && constants.cascadeCoverage[2] == 0.97f &&
        constants.cascadeCoverage[3] == 3.0f, "Coverage or noise phase is wrong");
    Require(constants.lightViewProjection[2][5] == 37.0f && constants.camera[0] == camera[0] &&
        constants.camera[2] == camera[2], "Cascade matrices or camera were not copied");
    Require(constants.depthSize[0] == 1920.0f && constants.depthSize[1] == 1009.0f &&
        constants.depthSize[3] == 1.0f / 1009.0f, "Target size is wrong");
    Require(BuildVolumetricConstants(viewProjection, camera, nullptr, nullptr, lights, coverage, toSun, sunlight, 880.0f,
        11, 1920, 1009, kVolumetricLowSlices, &constants) &&
        constants.grid[2] == static_cast<float>(kVolumetricLowSlices), "The low quality's slices were not used");
    unsigned int columns = 0, rows = 0;
    VolumetricGrid(3840, 2160, &columns, &rows);
    Require(columns == 113 && rows == 64, "A 4K grid does not keep about 64 rows");
    VolumetricGrid(96, 96, &columns, &rows);
    Require(columns == 12 && rows == 12, "A small grid does not keep eight-pixel tiles");

    // The previous camera maps this frame's camera-relative points to its clip.
    const float previousCamera[3] = {camera[0] - 30.0f, camera[1] + 5.0f, camera[2] - 80.0f};
    float previousViewProjection[16];
    Camera(previousViewProjection, previousCamera);
    Require(BuildVolumetricConstants(viewProjection, camera, previousViewProjection, previousCamera, lights, coverage,
        toSun, sunlight, 880.0f, 11, 1920, 1009, kVolumetricSlices, &constants) && constants.previous[3] == 1.0f &&
        constants.previous[0] == -30.0f && constants.previous[1] == 5.0f && constants.previous[2] == -80.0f,
        "The previous camera was not kept");
    const float offset[4] = {world[0] - camera[0], world[1] - camera[1], world[2] - camera[2], 1.0f};
    float expected[4], previousClip[4];
    Transform(previousViewProjection, world, expected);
    Transform(constants.previousViewProjection, offset, previousClip);
    Require(std::fabs(previousClip[0] / previousClip[3] - expected[0] / expected[3]) < 1e-3f &&
        std::fabs(previousClip[1] / previousClip[3] - expected[1] / expected[3]) < 1e-3f &&
        std::fabs(previousClip[3] - expected[3]) < 0.05f, "The previous camera does not reproject points");

    const float noSun[3] = {};
    Require(!BuildVolumetricConstants(viewProjection, camera, nullptr, nullptr, lights, coverage, noSun, sunlight, 0.0f, 0,
        1920, 1009, kVolumetricSlices, &constants), "A zero sun direction was accepted");
    Require(!BuildVolumetricConstants(viewProjection, camera, nullptr, nullptr, lights, coverage, toSun, sunlight, 0.0f, 0, 0,
        1009, kVolumetricSlices, &constants), "An empty target was accepted");
    Require(!BuildVolumetricConstants(viewProjection, camera, nullptr, nullptr, lights, coverage, toSun, sunlight, 0.0f, 0,
        1920, 1009, 0, &constants), "A grid without slices was accepted");
    const float singular[16] = {};
    Require(!BuildVolumetricConstants(singular, camera, nullptr, nullptr, lights, coverage, toSun, sunlight, 0.0f, 0, 1920,
        1009, kVolumetricSlices, &constants), "A singular camera was accepted");

    // Without cascades no sunlight scatters; lamps keep the fog.
    Require(BuildVolumetricConstants(viewProjection, camera, nullptr, nullptr, nullptr, coverage, noSun, sunlight, 880.0f, 2,
        1920, 1009, kVolumetricSlices, &constants), "A lamp-only pass was rejected");
    Require(constants.sunlight[0] == 0.0f && constants.sunlight[2] == 0.0f &&
        constants.sunlight[3] == kVolumetricDensity && constants.fog[1] == 880.0f && constants.toSun[1] == 1.0f,
        "A lamp-only pass marches sunlight or lost its fog");
}

RenderPointLight Lamp(float x, float y, float z, float range, float red, bool authored = true)
{
    RenderPointLight light;
    light.positionRange[0] = x;
    light.positionRange[1] = y;
    light.positionRange[2] = z;
    light.positionRange[3] = range;
    light.color[0] = red;
    light.color[1] = light.color[2] = red * 0.5f;
    light.castsShadow = authored;
    return light;
}

void TestLampSelection()
{
    const float camera[3] = {1000.0f, 50.0f, 2000.0f};
    float viewProjection[16];
    Camera(viewProjection, camera);
    VolumetricShaderConstants constants;
    Require(BuildVolumetricConstants(viewProjection, camera, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 0.0f, 0,
        640, 480, kVolumetricSlices, &constants), "Constants were rejected");
    FramePointLights lights;
    lights.lights[lights.count++] = Lamp(1000.0f, 50.0f, 2900.0f, 200.0f, 255.0f);
    lights.lights[lights.count++] = Lamp(1000.0f, 50.0f, 2300.0f, 200.0f, 255.0f);
    lights.lights[lights.count++] = Lamp(1000.0f, 50.0f, 2300.0f, 200.0f, 255.0f, false);
    lights.lights[lights.count++] = Lamp(1000.0f, 50.0f, 1500.0f, 200.0f, 255.0f);
    lights.lights[lights.count++] = Lamp(1000.0f, 50.0f, 1900.0f, 200.0f, 255.0f);
    lights.lights[lights.count++] = Lamp(1000.0f, 50.0f, 2200.0f, 200.0f, -255.0f);
    lights.lights[lights.count] = Lamp(1050.0f, 50.0f, 2500.0f, 300.0f, 255.0f * 400.0f);
    lights.lights[lights.count].photometric = true;
    lights.lights[lights.count++].sourceRadius = 0.25f;
    Require(SelectVolumetricLamps(lights, viewProjection, camera, 0.0f, &constants) == 4 && constants.lamps[0] == 4.0f,
        "Effect lights, negative lamps or lamps behind the camera were selected");
    // The lamp around the camera first, then by strength over distance (the
    // photometric bulb is weak at a quarter of its range).
    Require(constants.lampPositionRange[0][2] == 1900.0f && constants.lampPositionRange[1][2] == 2300.0f &&
        constants.lampPositionRange[2][2] == 2900.0f, "Lamps are not ordered nearest first");
    Require(std::fabs(constants.lampColor[1][0] - 0.25f * kVolumetricLampIntensity) < 1e-6f &&
        std::fabs(constants.lampColor[1][1] - 0.125f * kVolumetricLampIntensity) < 1e-6f &&
        constants.lampColor[1][3] == -kVolumetricLampCore * 200.0f,
        "A classic lamp's scattering is not its colour over four with its core distance");
    Require(constants.lampPositionRange[3][0] == 1050.0f && constants.lampColor[3][3] == 1.0f,
        "A photometric lamp's nearest distance is not at least one unit");
    FramePointLights crowd;
    for(unsigned int i = 0; i < 40; ++i)
        crowd.lights[crowd.count++] = Lamp(1000.0f, 50.0f, 2100.0f + 50.0f * i, 100.0f, 255.0f);
    Require(SelectVolumetricLamps(crowd, viewProjection, camera, 0.0f, &constants) == kMaxVolumetricLamps &&
        constants.lampPositionRange[kMaxVolumetricLamps - 1][2] == 2100.0f + 50.0f * (kMaxVolumetricLamps - 1),
        "More lamps than the pass holds, or not the nearest");
    Require(SelectVolumetricLamps(FramePointLights{}, viewProjection, camera, 0.0f, &constants) == 0 &&
        constants.lamps[0] == 0.0f && constants.lampColor[0][0] == 0.0f, "Stale lamps survived an empty frame");
}
}

int main()
{
    try
    {
        TestConstants();
        TestLampSelection();
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
