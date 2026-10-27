#include "render/shared/DepthOfField.h"
#include "render/shared/TemporalAntialiasing.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <stdexcept>

namespace
{
using namespace Priston::Render;

void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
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

void TestRadius()
{
    constexpr int height = 1000;
    constexpr float focus = 600.0f;
    for(float depth : {focus * kDepthOfFieldNearStart, focus * 0.8f, focus, focus * kDepthOfFieldFarStart,
        kDepthOfFieldFarMinimum})
        Require(std::fabs(DepthOfFieldRadius(depth, focus, height)) < 1e-3f, "The sharp range is blurred");
    // A distant player moves the end of the sharp range beyond the minimum.
    Require(DepthOfFieldRadius(kDepthOfFieldFarMinimum * 1.2f, kDepthOfFieldFarMinimum, height) == 0.0f,
        "The sharp range does not follow a distant focus");
    float previous = 0.0f;
    for(float depth = kDepthOfFieldFarMinimum * 1.1f; depth < 16384.0f; depth *= 1.5f)
    {
        const float radius = DepthOfFieldRadius(depth, focus, height);
        Require(radius > previous && radius < kDepthOfFieldFarRadius * height, "The background blur does not grow");
        previous = radius;
    }
    Require(std::fabs(DepthOfFieldRadius(1e9f, focus, height) - kDepthOfFieldFarRadius * height) < 1e-2f,
        "The background blur does not approach its limit");
    Require(DepthOfFieldRadius(focus * 0.4f, focus, height) < 0.0f, "The foreground is not negative");
    Require(std::fabs(DepthOfFieldRadius(focus * kDepthOfFieldNearStart * 0.5f, focus, height) +
        kDepthOfFieldNearRadius * height) < 1e-3f, "The foreground does not reach its limit");
    Require(DepthOfFieldRadius(1.0f, focus, height) == -kDepthOfFieldNearRadius * height,
        "The foreground blur is not limited");
    Require(DepthOfFieldTileSize(1009) == static_cast<int>(std::ceil(kDepthOfFieldNearRadius * 1009 * 0.5f)) &&
        DepthOfFieldTileSize(64) == 4, "Tile size is wrong");
}

void TestConstants()
{
    const float camera[3] = {52000.0f, 900.0f, -31000.0f};
    float viewProjection[16];
    Camera(viewProjection, camera);
    const float focus[3] = {camera[0] + 40.0f, camera[1] - 300.0f, camera[2] + 700.0f};
    DepthOfFieldShaderConstants constants;
    Require(BuildDepthOfFieldConstants(viewProjection, focus, 1920, 1009, 3, false, &constants), "Constants were rejected");
    Require(std::fabs(constants.depthParameters[3] - 700.0f) < 1e-2f, "The focus depth is not its view depth");
    Require(constants.depthParameters[2] == 1.0f && constants.cocParameters[0] == kDepthOfFieldFarRadius * 1009.0f &&
        constants.cocParameters[1] == kDepthOfFieldNearRadius * 1009.0f &&
        constants.cocParameters[2] == kDepthOfFieldNearStart && constants.cocParameters[3] == kDepthOfFieldFarMinimum,
        "Radius parameters are wrong");
    Require(constants.passParameters[0] == static_cast<float>(DepthOfFieldTileSize(1009)) &&
        constants.passParameters[1] == 0.0f, "A still frame rotated its spiral");
    Require(constants.targetSize[0] == 1920.0f && constants.targetSize[3] == 1.0f / 1009.0f, "Target size is wrong");
    Require(constants.bokehParameters[0] == static_cast<float>(kDepthOfFieldBlades) &&
        constants.bokehParameters[1] == kDepthOfFieldRoundness && constants.bokehParameters[2] == kDepthOfFieldCatsEye &&
        constants.bokehParameters[3] == kDepthOfFieldBladeRotation, "The aperture parameters are missing");
    // The aperture reaches the circle at its vertices and its rounded blades
    // fall short between them, the same along every blade.
    const float sector = 6.28318531f / kDepthOfFieldBlades;
    const float edge = std::cos(0.5f * sector) + (1.0f - std::cos(0.5f * sector)) * kDepthOfFieldRoundness;
    for(int blade = 0; blade < kDepthOfFieldBlades; ++blade)
    {
        const float vertex = kDepthOfFieldBladeRotation + blade * sector;
        Require(std::fabs(DepthOfFieldAperture(vertex) - 1.0f) < 1e-4f &&
            std::fabs(DepthOfFieldAperture(vertex + 0.5f * sector) - edge) < 1e-4f &&
            std::fabs(DepthOfFieldAperture(vertex - 6.28318531f) - 1.0f) < 1e-4f,
            "The aperture is not a rounded regular polygon");
        for(float step = 0.0f; step < sector; step += sector / 16.0f)
            Require(DepthOfFieldAperture(vertex + step) >= edge - 1e-4f && DepthOfFieldAperture(vertex + step) <= 1.0001f,
                "The aperture leaves the blur's circle");
    }
    std::set<float> rotations;
    for(unsigned int phase = 0; phase < kTemporalJitterPhases; ++phase)
    {
        Require(BuildDepthOfFieldConstants(viewProjection, focus, 1920, 1009, phase, true, &constants),
            "Constants were rejected");
        rotations.insert(constants.passParameters[1]);
    }
    Require(rotations.size() == kTemporalJitterPhases, "The spiral rotations repeat within the cycle");

    const float behind[3] = {camera[0], camera[1], camera[2] - 100.0f};
    Require(!BuildDepthOfFieldConstants(viewProjection, behind, 1920, 1009, 0, false, &constants),
        "A focus behind the camera was accepted");
    float orthographic[16] = {0.01f, 0, 0, 0, 0, 0.01f, 0, 0, 0, 0, 0.001f, 0, 0, 0, 0.5f, 1};
    Require(!BuildDepthOfFieldConstants(orthographic, focus, 1920, 1009, 0, false, &constants),
        "A camera without perspective was accepted");
    Require(!BuildDepthOfFieldConstants(viewProjection, focus, 0, 1009, 0, false, &constants),
        "An empty target was accepted");
}

// Each row holds every count's spiral at its rotation: sample i of n at the
// golden angle times i plus the row's rotation, its distance sqrt((i + 0.5) / n)
// stretched to the aperture's extent along that angle.
void TestSpiral()
{
    const std::vector<float> spiral = BuildDepthOfFieldSpiral();
    Require(kDepthOfFieldSpiralEntries == 500 &&
        spiral.size() == std::size_t(kDepthOfFieldSpiralEntries) * kTemporalJitterPhases * 4, "The spiral's size changed");
    for(unsigned int row = 0; row < kTemporalJitterPhases; ++row)
        for(int count : {kDepthOfFieldMinSamples, 17, kDepthOfFieldMaxSamples})
        {
            const int start = (count * (count - 1) - kDepthOfFieldMinSamples * (kDepthOfFieldMinSamples - 1)) / 2;
            Require(start + count <= kDepthOfFieldSpiralEntries, "A count's samples leave the row");
            for(int index = 0; index < count; ++index)
            {
                const float *texel = &spiral[(std::size_t(row) * kDepthOfFieldSpiralEntries + start + index) * 4];
                const float angle = index * 2.39996323f + row * (6.28318531f / kTemporalJitterPhases);
                const float distance = std::sqrt((index + 0.5f) / count);
                const float extent = DepthOfFieldAperture(angle) * distance;
                Require(std::fabs(texel[2] - distance) < 1e-6f &&
                    std::fabs(texel[0] - extent * std::cos(angle)) < 1e-5f &&
                    std::fabs(texel[1] - extent * std::sin(angle)) < 1e-5f, "A spiral sample is misplaced");
            }
        }
}
}

int main()
{
    try
    {
        TestRadius();
        TestConstants();
        TestSpiral();
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
