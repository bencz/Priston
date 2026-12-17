#include "render/shared/TemporalAntialiasing.h"
#include "render/shared/AmbientOcclusion.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <stdexcept>
#include <utility>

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

// Direct3D perspective camera at camera[3] turned by yaw around +y.
void Camera(float matrix[16], const float camera[3], float yaw)
{
    const float yScale = 2.4f, xScale = yScale * 1009.0f / 1920.0f, nearPlane = 20.0f, farPlane = 16384.0f;
    const float c = std::cos(yaw), s = std::sin(yaw);
    const float view[16] = {c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, 0, 0, 0, 1};
    float translated[16];
    for(int i = 0; i < 16; ++i) translated[i] = view[i];
    for(int row = 0; row < 3; ++row)
        translated[12 + row] = -(view[row] * camera[0] + view[4 + row] * camera[1] + view[8 + row] * camera[2]);
    const float q = farPlane / (farPlane - nearPlane);
    const float projection[16] = {xScale, 0, 0, 0, 0, yScale, 0, 0, 0, 0, q, 1, 0, 0, -q * nearPlane, 0};
    for(int column = 0; column < 4; ++column)
        for(int row = 0; row < 4; ++row)
        {
            float sum = 0.0f;
            for(int k = 0; k < 4; ++k) sum += projection[k * 4 + row] * translated[column * 4 + k];
            matrix[column * 4 + row] = sum;
        }
}

void TestJitter()
{
    std::set<std::pair<float, float>> phases;
    for(unsigned int phase = 0; phase < kTemporalJitterPhases; ++phase)
    {
        float jitter[2];
        TemporalJitter(phase, 1920, 1009, jitter);
        Require(std::fabs(jitter[0]) < 1.0f / 1920.0f && std::fabs(jitter[1]) < 1.0f / 1009.0f,
            "Jitter left the pixel");
        phases.insert({jitter[0], jitter[1]});
        float repeated[2];
        TemporalJitter(phase + kTemporalJitterPhases, 1920, 1009, repeated);
        Require(repeated[0] == jitter[0] && repeated[1] == jitter[1], "The jitter cycle does not repeat");
    }
    Require(phases.size() == kTemporalJitterPhases, "Jitter phases repeat within the cycle");
}

// The far point of a pixel lands where the previous camera saw that direction.
void TestReprojection()
{
    const float camera[3] = {52000.0f, 900.0f, -31000.0f};
    float current[16], previous[16];
    Camera(current, camera, 0.30f);
    TemporalShaderConstants constants;
    Require(BuildTemporalConstants(current, current, camera, 1920, 1009, true, &constants), "Constants were rejected");
    const float ndc[4] = {0.25f, -0.4f, 1.0f, 1.0f};
    float reprojected[4];
    Transform(constants.reprojection, ndc, reprojected);
    Require(std::fabs(reprojected[0] / reprojected[3] - ndc[0]) < 1e-4f &&
        std::fabs(reprojected[1] / reprojected[3] - ndc[1]) < 1e-4f, "A still camera moved its pixels");

    Camera(previous, camera, 0.32f);
    Require(BuildTemporalConstants(current, previous, camera, 1920, 1009, true, &constants), "Constants were rejected");
    Transform(constants.reprojection, ndc, reprojected);
    // The same world direction through the previous camera, computed directly.
    float relative[16], inverse[16], point[4], world[4], expected[4];
    CameraRelativeMatrix(current, camera, relative);
    Require(InvertMatrix4(relative, inverse), "The camera is singular");
    Transform(inverse, ndc, point);
    for(int axis = 0; axis < 3; ++axis) world[axis] = point[axis] / point[3] + camera[axis];
    world[3] = 1.0f;
    Transform(previous, world, expected);
    Require(std::fabs(reprojected[0] / reprojected[3] - expected[0] / expected[3]) < 2e-3f &&
        std::fabs(reprojected[1] / reprojected[3] - expected[1] / expected[3]) < 2e-3f,
        "Reprojection disagrees with the previous camera");
    Require(constants.temporalParameters[0] == 1.0f && constants.temporalParameters[1] == kTemporalCurrentWeight &&
        constants.targetSize[0] == 1920.0f && constants.targetSize[3] == 1.0f / 1009.0f, "Parameters are wrong");
    // The current frame's weight stays at rest below half a pixel a frame and reaches 0.35 at three.
    Require(constants.temporalParameters[2] == 0.35f && constants.temporalParameters[3] == 3.0f &&
        constants.jitter[2] == 0.5f, "The current frame's weight does not ramp from half a pixel to three");
    Require(BuildTemporalConstants(current, previous, camera, 1920, 1009, false, &constants) &&
        constants.temporalParameters[0] == 0.0f, "An invalid history was marked valid");
    Require(constants.jitter[0] == 0.0f && constants.jitter[1] == 0.0f, "A frame without jitter shifted its samples");
}

// The jitter's shift in pixels of the jittered frame, which may be smaller
// than the target it is resolved into.
void TestJitterShift()
{
    const float camera[3] = {52000.0f, 900.0f, -31000.0f};
    float current[16];
    Camera(current, camera, 0.30f);
    float jitter[2];
    TemporalJitter(3, 1478, 777, jitter);
    TemporalShaderConstants constants;
    Require(BuildTemporalConstants(current, current, camera, 1920, 1009, true, &constants, jitter, 1478, 777),
        "Constants were rejected");
    Require(std::fabs(constants.jitter[0] - jitter[0] * 0.5f * 1478.0f) < 1e-5f &&
        std::fabs(constants.jitter[1] + jitter[1] * 0.5f * 777.0f) < 1e-5f, "The jitter shift is wrong");
    Require(std::fabs(constants.jitter[0]) < 0.5f && std::fabs(constants.jitter[1]) < 0.5f,
        "The jitter shift left the source pixel");
    Require(constants.targetSize[0] == 1920.0f && constants.targetSize[1] == 1009.0f,
        "The target took the source's size");
}
}

int main()
{
    try
    {
        TestJitter();
        TestReprojection();
        TestJitterShift();
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
