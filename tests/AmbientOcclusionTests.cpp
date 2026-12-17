#include "render/shared/AmbientOcclusion.h"

#include <algorithm>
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

// A Direct3D perspective view of the scene's scale, far from the origin,
// looking along +z with a downward tilt.
void Camera(float matrix[16], float camera[3], float tilt = 0.5236f)
{
    camera[0] = 52000.0f; camera[1] = 900.0f; camera[2] = -31000.0f;
    const float yScale = 2.4f, xScale = yScale * 1009.0f / 1920.0f, nearPlane = 20.0f, farPlane = 16384.0f;
    const float c = std::cos(tilt), s = std::sin(tilt);
    const float view[16] = {1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1};
    float viewTranslated[16];
    for(int i = 0; i < 16; ++i) viewTranslated[i] = view[i];
    for(int row = 0; row < 3; ++row)
        viewTranslated[12 + row] = -(view[row] * camera[0] + view[4 + row] * camera[1] + view[8 + row] * camera[2]);
    const float q = farPlane / (farPlane - nearPlane);
    const float projection[16] = {xScale, 0, 0, 0, 0, yScale, 0, 0, 0, 0, q, 1, 0, 0, -q * nearPlane, 0};
    for(int column = 0; column < 4; ++column)
        for(int row = 0; row < 4; ++row)
        {
            float sum = 0.0f;
            for(int k = 0; k < 4; ++k) sum += projection[k * 4 + row] * viewTranslated[column * 4 + k];
            matrix[column * 4 + row] = sum;
        }
}

void TestInverse()
{
    float matrix[16], camera[3], inverse[16];
    Camera(matrix, camera);
    Require(InvertMatrix4(matrix, inverse), "An invertible projection was rejected");
    for(int column = 0; column < 4; ++column)
        for(int row = 0; row < 4; ++row)
        {
            double sum = 0.0;
            for(int k = 0; k < 4; ++k) sum += double(matrix[k * 4 + row]) * inverse[column * 4 + k];
            Require(std::fabs(sum - (row == column ? 1.0 : 0.0)) < 1e-3, "The inverse does not invert the matrix");
        }
    const float singular[16] = {1, 2, 3, 4, 2, 4, 6, 8, 0, 0, 1, 0, 0, 0, 0, 1};
    Require(!InvertMatrix4(singular, inverse), "A singular matrix was inverted");
}

// The pass works in camera-relative positions: projecting a relative point
// must match the world matrix, and unprojecting its depth must recover it.
void TestCameraRelativeConstants()
{
    float matrix[16], camera[3];
    Camera(matrix, camera);
    const float toSun[3] = {0.0f, 3.0f, 4.0f};
    AmbientOcclusionShaderConstants constants;
    Require(BuildAmbientOcclusionConstants(matrix, camera, 1920, 1009, toSun, &constants), "Constants were rejected");
    const float world[4] = {camera[0] + 35.0f, camera[1] - 120.0f, camera[2] + 400.0f, 1.0f};
    const float relative[4] = {world[0] - camera[0], world[1] - camera[1], world[2] - camera[2], 1.0f};
    float worldClip[4], relativeClip[4], recovered[4];
    Transform(matrix, world, worldClip);
    Transform(constants.viewProjection, relative, relativeClip);
    for(int axis = 0; axis < 3; ++axis)
        Require(std::fabs(worldClip[axis] / worldClip[3] - relativeClip[axis] / relativeClip[3]) < 1e-3f,
            "The camera-relative projection moved the point");
    const float ndc[4] = {relativeClip[0] / relativeClip[3], relativeClip[1] / relativeClip[3],
        relativeClip[2] / relativeClip[3], 1.0f};
    Transform(constants.inverseViewProjection, ndc, recovered);
    for(int axis = 0; axis < 3; ++axis)
        Require(std::fabs(recovered[axis] / recovered[3] - relative[axis]) < 0.05f,
            "Unprojecting the depth did not recover the camera-relative position");
    // The reconstruction without the perspective's zero terms unprojects as closely as the whole inverse matrix,
    // against the projection inverted in double precision, from the near plane to past the occlusion's reach.
    double exact[4][8] = {};
    for(int row = 0; row < 4; ++row)
        for(int column = 0; column < 4; ++column)
        {
            exact[row][column] = constants.viewProjection[column * 4 + row];
            exact[row][4 + column] = row == column ? 1.0 : 0.0;
        }
    for(int pivot = 0; pivot < 4; ++pivot)
    {
        int best = pivot;
        for(int row = pivot + 1; row < 4; ++row)
            if(std::fabs(exact[row][pivot]) > std::fabs(exact[best][pivot])) best = row;
        std::swap(exact[pivot], exact[best]);
        const double divisor = exact[pivot][pivot];
        for(double &value : exact[pivot]) value /= divisor;
        for(int row = 0; row < 4; ++row)
            if(row != pivot)
            {
                const double factor = exact[row][pivot];
                for(int column = 0; column < 8; ++column) exact[row][column] -= factor * exact[pivot][column];
            }
    }
    for(const float depth : {0.05f, ndc[2], 0.99f, 0.995f})
        for(const float x : {-0.8f, 0.3f})
        {
            const float y = -0.4f;
            const float point[4] = {x, y, depth, 1.0f};
            double truth[4] = {};
            for(int row = 0; row < 4; ++row)
                for(int column = 0; column < 4; ++column) truth[row] += exact[row][4 + column] * point[column];
            float inverse[4];
            Transform(constants.inverseViewProjection, point, inverse);
            const float scale = depth * constants.reconstruction[0][3] + constants.reconstruction[1][3];
            const auto &r = constants.reconstruction;
            double length = 0.0, valueError = 0.0, inverseError = 0.0;
            for(int axis = 0; axis < 3; ++axis)
            {
                const double reference = truth[axis] / truth[3];
                const double value = (r[0][axis] + x * r[1][axis] + y * r[2][axis] + depth * r[3][axis]) / scale;
                length += reference * reference;
                valueError += (value - reference) * (value - reference);
                inverseError += (inverse[axis] / inverse[3] - reference) * (inverse[axis] / inverse[3] - reference);
            }
            valueError = std::sqrt(valueError / length);
            inverseError = std::sqrt(inverseError / length);
            std::printf("Reconstruction at depth %g, x %g: multiply-add %.1e, inverse matrix %.1e\n", depth, x,
                valueError, inverseError);
            Require(valueError < 1e-5 && valueError <= 2.0 * inverseError + 1e-7,
                "The multiply-add reconstruction does not unproject the device coordinates");
        }
    Require(constants.depthSize[0] == 1920.0f && constants.depthSize[1] == 1009.0f &&
        std::fabs(constants.depthSize[2] * 1920.0f - 1.0f) < 1e-6f, "The depth size is wrong");
    Require(constants.occlusionParameters[0] == kAmbientOcclusionRadius &&
        std::fabs(constants.occlusionParameters[1] - kAmbientOcclusionMaxScreenRadius * 1009.0f) < 1e-3f,
        "The radius parameters are wrong");
    Require(std::fabs(constants.contactParameters[1] - 0.6f) < 1e-6f &&
        std::fabs(constants.contactParameters[2] - 0.8f) < 1e-6f &&
        constants.contactParameters[3] == kContactShadowLength, "The sun direction was not normalized");
    Require(BuildAmbientOcclusionConstants(matrix, camera, 64, 64, nullptr, &constants) &&
        constants.contactParameters[3] == 0.0f, "Contact shadows were enabled without a sun");
    Require(!BuildAmbientOcclusionConstants(matrix, camera, 0, 64, nullptr, &constants),
        "An empty target was accepted");
}

// The stage and actors build the same camera through different fixed-point
// paths; a portrait or zoom view is another camera.
void TestSameCameraView()
{
    float matrix[16], camera[3], rounded[16], shifted[16];
    Camera(matrix, camera);
    // Q8 angle rounding: a 1/1024 turn of difference at most.
    Camera(rounded, camera, 0.5236f + 0.0005f);
    std::copy(matrix, matrix + 16, shifted);
    Require(SameCameraView(matrix, rounded, camera), "Rounding of the same camera was rejected");
    for(int column = 0; column < 4; ++column)
        shifted[column * 4] += 0.2f * matrix[column * 4 + 3];
    Require(!SameCameraView(matrix, shifted, camera), "A moved projection centre was accepted");
    float other[16], otherCamera[3];
    Camera(other, otherCamera);
    other[0] *= 1.3f; other[5] *= 1.3f;
    Require(!SameCameraView(matrix, other, camera), "A zoomed view was accepted");
}

}

int main()
{
    try
    {
        TestInverse();
        TestCameraRelativeConstants();
        TestSameCameraView();
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
