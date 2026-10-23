#include "render/shared/EnvironmentProbe.h"
#include "render/shared/HdrComposition.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace
{
using namespace Priston::Render;

void Require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

// Projects a world direction through a face and returns its texel coordinates in
// memory order, as the rasterizer stores it (row 0 is the top of the target).
bool ProjectToFace(unsigned face, const float direction[3], float *s, float *t)
{
    const float eye[3] = {10.0f, -4.0f, 3.0f};
    float matrix[16];
    BuildCubeFaceViewProjection(eye, face, 10000.0f, matrix);
    const float point[4] = {eye[0] + direction[0] * 100.0f, eye[1] + direction[1] * 100.0f, eye[2] + direction[2] * 100.0f, 1.0f};
    float clip[4] = {};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            clip[column] += point[row] * matrix[row * 4 + column];
    if (clip[3] <= 0.0f) return false;
    const float x = clip[0] / clip[3], y = clip[1] / clip[3], z = clip[2] / clip[3];
    if (std::fabs(x) > 1.0f || std::fabs(y) > 1.0f || z < 0.0f || z > 1.0f) return false;
    *s = 0.5f * (x + 1.0f);
    *t = 0.5f * (1.0f - y);
    return true;
}

void TestFaceOrientation()
{
    for (unsigned face = 0; face < 6; ++face)
        for (float s : {0.1f, 0.35f, 0.5f, 0.8f})
            for (float t : {0.15f, 0.5f, 0.9f})
            {
                float direction[3];
                CubeFaceDirection(face, s, t, direction);
                float projectedS = 0.0f, projectedT = 0.0f;
                Require(ProjectToFace(face, direction, &projectedS, &projectedT),
                    "A face direction was outside its own frustum");
                Require(std::fabs(projectedS - s) < 1e-4f && std::fabs(projectedT - t) < 1e-4f,
                    "Cube face rendering and sampling orientations disagree");
            }
    float up[3];
    CubeFaceDirection(2, 0.5f, 0.5f, up);
    Require(up[1] > 0.999f, "The +Y face does not look up");
    float right[3];
    CubeFaceDirection(0, 1.0f, 0.5f, right);
    Require(right[2] < -0.7f, "The +X face's right edge is not towards -Z");
}

void TestHalf()
{
    for (float value : {0.0f, 1.0f, -2.5f, 0.333f, 65504.0f, 6.1035156e-05f, 3.0e-7f})
    {
        const float roundTrip = HalfToFloat(FloatToHalf(value));
        Require(std::fabs(roundTrip - value) <= std::fabs(value) * 1e-3f + 6e-8f, "Half conversion lost precision");
    }
    Require(std::isinf(HalfToFloat(FloatToHalf(1.0e6f))), "Half overflow did not saturate to infinity");
}

void TestBrdf()
{
    const int size = 32;
    const auto table = BuildEnvironmentBrdf(size, 256);
    const auto at = [&](int column, int row, int channel) {
        return HalfToFloat(table[(static_cast<std::size_t>(row) * size + column) * 4 + channel]);
    };
    Require(at(size - 1, 0, 0) > 0.95f && at(size - 1, 0, 1) < 0.02f,
        "A smooth surface seen head-on does not reflect F0 exactly");
    for (int row = 0; row < size; ++row)
        for (int column = 0; column < size; ++column)
        {
            const float scale = at(column, row, 0), bias = at(column, row, 1);
            Require(scale >= 0.0f && bias >= 0.0f && scale + bias <= 1.02f,
                "The environment BRDF creates energy");
        }
    Require(at(size - 1, size - 1, 0) < at(size - 1, 0, 0), "Rough reflection does not lose energy");
    Require(at(0, 0, 1) > at(size - 1, 0, 1), "Grazing reflection does not gain Fresnel bias");
    // The sheen lobe reflects at most what reaches it, more at grazing view
    // than head-on, and keeps a share at every roughness.
    for (int row = 0; row < size; ++row)
        for (int column = 0; column < size; ++column)
            Require(at(column, row, 2) >= 0.0f && at(column, row, 2) <= 1.02f && at(column, row, 3) == 1.0f,
                "The sheen albedo creates energy");
    Require(at(0, size / 2, 2) > at(size - 1, size / 2, 2), "Sheen does not grow toward grazing view");
    Require(at(size / 2, size - 1, 2) > 0.05f, "Rough sheen reflects nothing");
}
} // namespace

int main()
{
    try
    {
        TestFaceOrientation();
        TestHalf();
        TestBrdf();
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
