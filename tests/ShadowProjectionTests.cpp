#include "render/scene/RenderMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message)
{
    if(!value) throw std::runtime_error(message);
}

std::array<double, 2> ProjectTexels(const float* matrix, const POINT3D& point, int resolution)
{
    std::array<double, 2> result{};
    for(int axis = 0; axis < 2; ++axis)
        result[axis] = (double(matrix[axis]) * point.x / fONE +
            double(matrix[4 + axis]) * point.y / fONE +
            double(matrix[8 + axis]) * point.z / fONE + matrix[12 + axis]) * resolution / 2;
    return result;
}

void StationaryFocusMovingSun()
{
    constexpr int resolution = 3072;
    const POINT3D origin{-3592 * fONE, 327 * fONE, -18566 * fONE};
    const POINT3D focus{-2592 * fONE, 327 * fONE, -18566 * fONE};
    for(float radius : {384.0f, 1344.0f, 5376.0f})
    {
        DirectionalShadowSnapState state{};
        const float initialSun[3] = {std::cos(0.5f), std::sin(0.5f), 0.35f};
        float initialMatrix[16]{};
        BuildDirectionalLightViewProjection(initialMatrix, initialSun, origin, radius, 4000,
            resolution, &state);
        BuildDirectionalLightViewProjection(initialMatrix, initialSun, focus, radius, 4000,
            resolution, &state);
        std::array<double, 2> previous{};
        double maximumStep = 0;
        for(int frame = 0; frame < 6000; ++frame)
        {
            const float arc = 0.5f + frame * 0.000001f;
            const float sun[3] = {std::cos(arc), std::sin(arc), 0.35f};
            float matrix[16]{};
            BuildDirectionalLightViewProjection(matrix, sun, focus, radius, 4000,
                resolution, &state);
            const auto position = ProjectTexels(matrix, focus, resolution);
            if(frame) for(int axis = 0; axis < 2; ++axis)
                maximumStep = std::max(maximumStep, std::abs(position[axis] - previous[axis]));
            previous = position;
        }
        std::printf("stationary focus radius=%.0f max projection step=%.6f texels\n", radius, maximumStep);
        Require(maximumStep < 0.05, "moving sun snapped stationary focus to a different texel");
    }
}

void MovingFocusFixedSun()
{
    constexpr int resolution = 3072;
    const POINT3D origin{-2592 * fONE, 327 * fONE, -18566 * fONE};
    const float sun[3] = {0.7f, 0.6f, 0.35f};
    for(float radius : {384.0f, 1344.0f, 5376.0f})
    {
        DirectionalShadowSnapState state{};
        float matrix[16]{};
        BuildDirectionalLightViewProjection(matrix, sun, origin, radius, 4000, resolution, &state);
        const auto start = ProjectTexels(matrix, origin, resolution);
        // A fixed light must keep the grid locked while focus moves, including
        // negative steps, returning to the origin and travel beyond the old rebase radius.
        for(int frame = 1; frame <= 4000; ++frame)
        {
            const int offset = frame <= 2000 ? frame : 4000 - frame;
            POINT3D focus = origin;
            focus.x += offset * 3 * fONE + offset / 3;
            focus.z -= offset * fONE;
            BuildDirectionalLightViewProjection(matrix, sun, focus, radius, 4000, resolution, &state);
            const auto position = ProjectTexels(matrix, origin, resolution);
            for(int axis = 0; axis < 2; ++axis)
            {
                const double shift = position[axis] - start[axis];
                Require(std::abs(shift - std::round(shift)) < 0.05,
                    "moving focus slid the fixed-sun grid by a fractional texel");
                Require(std::abs(state.residualTexels[axis]) <= 0.5,
                    "translation residual grew without bound");
            }
            float repeat[16]{};
            BuildDirectionalLightViewProjection(repeat, sun, focus, radius, 4000, resolution, &state);
            Require(std::equal(matrix, matrix + 16, repeat), "unchanged input changed shadow projection");
        }
        const auto end = ProjectTexels(matrix, origin, resolution);
        for(int axis = 0; axis < 2; ++axis)
            Require(std::abs(end[axis] - start[axis]) < 0.05, "round trip drifted shadow grid");
    }
}

void ResetAndTeleport()
{
    DirectionalShadowSnapState state{};
    const float sun[3] = {0.7f, 0.6f, 0.35f};
    float matrix[16]{};
    POINT3D focus{};
    BuildDirectionalLightViewProjection(matrix, sun, focus, 384, 1800, 3072, &state);
    focus = {321, -654, 987};
    BuildDirectionalLightViewProjection(matrix, sun, focus, 384, 1800, 3072, &state);
    // Resource fallback/reinitialization must not reuse a phase from a different grid.
    BuildDirectionalLightViewProjection(matrix, sun, focus, 384, 1800, 2048, &state);
    DirectionalShadowSnapState fresh{};
    float expected[16]{};
    BuildDirectionalLightViewProjection(expected, sun, focus, 384, 1800, 2048, &fresh);
    Require(std::equal(matrix, matrix + 16, expected), "resolution change retained stale snap phase");
    for(int coordinate : {std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), 0})
    {
        focus = {coordinate, coordinate, coordinate};
        BuildDirectionalLightViewProjection(matrix, sun, focus, 384, 1800, 2048, &state);
        for(float value : matrix) Require(std::isfinite(value), "teleport produced nonfinite projection");
        for(double residual : state.residualTexels)
            Require(std::abs(residual) <= 0.5, "teleport overflowed snap phase");
    }
}
}

int main()
{
    try { StationaryFocusMovingSun(); MovingFocusFixedSun(); ResetAndTeleport(); }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
