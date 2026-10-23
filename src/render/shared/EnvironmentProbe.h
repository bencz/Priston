#pragma once

#include <cstdint>
#include <vector>

namespace Priston::Render
{
// Image-based lighting from the backdrop (sky and distant scenery) the game draws:
// a capture cube, its GGX-prefiltered specular mips and a diffuse irradiance cube.
inline constexpr int kEnvironmentCubeSize = 128;
// Specular mip m holds perceptual roughness m / (count - 1); the last is 4x4.
inline constexpr unsigned kEnvironmentSpecularMips = 6;
inline constexpr int kEnvironmentIrradianceSize = 16;
inline constexpr int kEnvironmentBrdfSize = 64;
inline constexpr float kEnvironmentNearPlane = 1.0f;

// View-projection of one cube face (+X, -X, +Y, -Y, +Z, -Z) in the renderer's
// row-vector, left-handed, [0,1]-depth convention, 90 degree square frustum.
void BuildCubeFaceViewProjection(const float eye[3], unsigned face, float farPlane, float out[16]);

// Direction of a cube-face texel from its coordinates s,t in [0,1], in texture
// memory order (t = 0 is the first row).
void CubeFaceDirection(unsigned face, float s, float t, float direction[3]);

// Split-sum environment BRDF for the renderer's GGX and height-correlated Smith
// visibility: (scale, bias) applied to F0, and the directional albedo of the
// sheen lobe (Estevez and Kulla's Charlie distribution and fitted visibility,
// white sheen colour), indexed by N.V (x) and
// perceptual roughness (y) at texel centres. Row-major RGBA quadruples of IEEE
// half floats (alpha one).
std::vector<std::uint16_t> BuildEnvironmentBrdf(int size, unsigned samples = 512);
// The sheen lobe's visibility (pbr.glsl PbrSheenVisibility), bounded by one.
float SheenVisibility(float nl, float nv, float alpha);

std::uint16_t FloatToHalf(float value);
} // namespace Priston::Render
