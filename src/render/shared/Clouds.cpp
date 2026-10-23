#include "render/shared/Clouds.h"

#include "core/jobs/JobSystem.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace Priston::Render
{
namespace
{
std::uint32_t Hash(std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t seed)
{
    std::uint32_t h = x * 0x8da6b343u ^ y * 0xd8163841u ^ z * 0xcb1ab31fu ^ seed * 0x165667b1u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h;
}

float Unit(std::uint32_t h)
{
    return static_cast<float>(h & 0xffffffu) / 16777216.0f;
}

int Wrap(int i, int period)
{
    const int r = i % period;
    return r < 0 ? r + period : r;
}

float Fade(float t)
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

// Gradient noise on a lattice of period cells per unit, about -1..1.
float Perlin(float x, float y, float z, int period)
{
    x *= period;
    y *= period;
    z *= period;
    const int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y)),
        zi = static_cast<int>(std::floor(z));
    const float fx = x - xi, fy = y - yi, fz = z - zi;
    float corners[8];
    for(int corner = 0; corner < 8; ++corner)
    {
        const int dx = corner & 1, dy = (corner >> 1) & 1, dz = corner >> 2;
        const std::uint32_t h = Hash(Wrap(xi + dx, period), Wrap(yi + dy, period), Wrap(zi + dz, period), 7u);
        // Twelve edge directions of a cube.
        static constexpr float kGradients[12][3] = {{1, 1, 0}, {-1, 1, 0}, {1, -1, 0}, {-1, -1, 0}, {1, 0, 1},
            {-1, 0, 1}, {1, 0, -1}, {-1, 0, -1}, {0, 1, 1}, {0, -1, 1}, {0, 1, -1}, {0, -1, -1}};
        const float *g = kGradients[h % 12];
        corners[corner] = g[0] * (fx - dx) + g[1] * (fy - dy) + g[2] * (fz - dz);
    }
    const float u = Fade(fx), v = Fade(fy), w = Fade(fz);
    const auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const float x0 = lerp(lerp(corners[0], corners[1], u), lerp(corners[2], corners[3], u), v);
    const float x1 = lerp(lerp(corners[4], corners[5], u), lerp(corners[6], corners[7], u), v);
    return lerp(x0, x1, w);
}

// One minus the distance to the nearest of one random point per cell, cells
// per unit wrapping: bright cell cores, dark borders.
float Worley(float x, float y, float z, int cells)
{
    x *= cells;
    y *= cells;
    z *= cells;
    const int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y)),
        zi = static_cast<int>(std::floor(z));
    float nearest = 1e9f;
    for(int dz = -1; dz <= 1; ++dz)
        for(int dy = -1; dy <= 1; ++dy)
            for(int dx = -1; dx <= 1; ++dx)
            {
                const int cx = xi + dx, cy = yi + dy, cz = zi + dz;
                const std::uint32_t h = Hash(Wrap(cx, cells), Wrap(cy, cells), Wrap(cz, cells), 13u);
                const float px = cx + Unit(h), py = cy + Unit(Hash(h, 1u, 2u, 3u)), pz = cz + Unit(Hash(h, 4u, 5u, 6u));
                const float distance = (px - x) * (px - x) + (py - y) * (py - y) + (pz - z) * (pz - z);
                nearest = std::min(nearest, distance);
            }
    return std::clamp(1.0f - std::sqrt(nearest), 0.0f, 1.0f);
}

float Remap(float value, float low, float high, float newLow, float newHigh)
{
    return newLow + (value - low) * (newHigh - newLow) / std::max(high - low, 1e-6f);
}
} // namespace

float CloudCoverageForSky(float skyShare)
{
    // Covered share of the visible sky (uniform in solid angle, optical depth
    // above one half) for the coverage parameter in steps of 0.05, measured
    // over the noise volume (atmosphere test's CloudField).
    static constexpr float kSky[] = {0.0f, 0.004f, 0.017f, 0.045f, 0.102f, 0.187f, 0.358f, 0.539f, 0.679f,
        0.780f, 0.870f, 0.939f, 0.976f, 0.990f, 0.997f, 1.0f};
    skyShare = std::clamp(skyShare, 0.0f, 1.0f);
    for(int i = 1; i < static_cast<int>(std::size(kSky)); ++i)
        if(skyShare <= kSky[i])
            return 0.05f * ((i - 1) + (skyShare - kSky[i - 1]) / (kSky[i] - kSky[i - 1]));
    return 0.05f * (std::size(kSky) - 1);
}

float CloudCoverage(float fairWeather, float cloud, float rain)
{
    fairWeather = std::clamp(fairWeather, 0.0f, 1.0f);
    cloud = std::clamp(cloud, 0.0f, 1.0f);
    rain = std::clamp(rain, 0.0f, 1.0f);
    const float sky = fairWeather + std::max(kOvercastCloudCover - fairWeather, 0.0f) * cloud;
    const float coverage = CloudCoverageForSky(sky);
    // Rain closes the sky: past 0.7 the density lays its stratus deck.
    return coverage + (1.0f - coverage) * rain;
}

float CloudDensity(float rain)
{
    return 1.0f + 1.5f * std::clamp(rain, 0.0f, 1.0f);
}

void CloudNoise(float x, float y, float z, float rgba[4])
{
    float worley[5];
    for(int octave = 0; octave < 5; ++octave)
        worley[octave] = Worley(x, y, z, 4 << octave);
    float perlin = 0.0f, amplitude = 1.0f, total = 0.0f;
    for(int octave = 0; octave < 4; ++octave)
    {
        perlin += Perlin(x, y, z, 4 << octave) * amplitude;
        total += amplitude;
        amplitude *= 0.5f;
    }
    perlin = std::clamp(0.5f + 0.7f * perlin / total, 0.0f, 1.0f);
    const auto fbm = [&](int first) {
        return worley[first] * 0.625f + worley[first + 1] * 0.25f + worley[first + 2] * 0.125f;
    };
    rgba[0] = std::clamp(Remap(perlin, fbm(0) - 1.0f, 1.0f, 0.0f, 1.0f), 0.0f, 1.0f);
    rgba[1] = fbm(0);
    rgba[2] = fbm(1);
    rgba[3] = fbm(2);
}

std::vector<std::uint8_t> GenerateCloudNoise(unsigned size)
{
    std::vector<std::uint8_t> texels(std::size_t(size) * size * size * 4);
    const auto slice = [&](std::size_t z) {
        for(unsigned y = 0; y < size; ++y)
            for(unsigned x = 0; x < size; ++x)
            {
                float rgba[4];
                CloudNoise((x + 0.5f) / size, (y + 0.5f) / size, (z + 0.5f) / size, rgba);
                std::uint8_t *texel = &texels[((z * size + y) * size + x) * 4];
                for(int c = 0; c < 4; ++c)
                    texel[c] = static_cast<std::uint8_t>(std::lround(rgba[c] * 255.0f));
            }
    };
    Jobs::JobSystem::Instance().ParallelFor(size, slice);
    // Each channel spans the full range, so the coverage threshold carves
    // clear sky between the clouds; the stretch keeps the tiling.
    for(int c = 0; c < 4; ++c)
    {
        int least = 255, most = 0;
        for(std::size_t i = c; i < texels.size(); i += 4)
        {
            least = std::min<int>(least, texels[i]);
            most = std::max<int>(most, texels[i]);
        }
        for(std::size_t i = c; i < texels.size(); i += 4)
            texels[i] = static_cast<std::uint8_t>((texels[i] - least) * 255 / std::max(most - least, 1));
    }
    return texels;
}
} // namespace Priston::Render
