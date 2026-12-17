#include "render/shared/Clouds.h"

#include "core/jobs/JobSystem.h"
#include "render/shared/EnvironmentProbe.h"
#include "render/shared/HdrComposition.h"
#include "render/shared/Photometry.h"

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
    // Beyond the march's eroding detail (30 km) thin clouds of the broad pattern
    // show at the horizon even at none: a share below them is a clear sky.
    static constexpr float kSky[] = {0.025f, 0.062f, 0.107f, 0.145f, 0.185f, 0.254f, 0.384f, 0.545f, 0.673f,
        0.770f, 0.859f, 0.933f, 0.971f, 0.988f, 0.996f, 1.0f};
    skyShare = std::clamp(skyShare, 0.0f, 1.0f);
    if(skyShare <= kSky[0])
        return 0.0f;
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

float SunThroughClouds(float cloud, float sunBreak)
{
    const float clear = 1.0f - std::clamp(cloud, 0.0f, 1.0f);
    return std::max(clear * clear, Photometry::kSunBreakLight * std::clamp(sunBreak, 0.0f, 1.0f));
}

float NightShare(float sunSine)
{
    constexpr float kDegrees = 57.2957795f;
    const float depression = -std::asin(std::clamp(sunSine, -1.0f, 1.0f)) * kDegrees;
    return std::clamp((depression - 2.0f) / 10.0f, 0.0f, 1.0f);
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

std::vector<std::uint16_t> GenerateCloudNoise(unsigned size)
{
    std::vector<float> values(std::size_t(size) * size * size * 4);
    const auto slice = [&](std::size_t z) {
        for(unsigned y = 0; y < size; ++y)
            for(unsigned x = 0; x < size; ++x)
                CloudNoise((x + 0.5f) / size, (y + 0.5f) / size, (z + 0.5f) / size,
                    &values[((z * size + y) * size + x) * 4]);
    };
    Jobs::JobSystem::Instance().ParallelFor(size, slice);
    // Each channel spans the full range, so the coverage threshold carves
    // clear sky between the clouds; the stretch keeps the tiling.
    std::vector<std::uint16_t> texels(values.size());
    for(std::size_t c = 0; c < 4; ++c)
    {
        float least = 1.0f, most = 0.0f;
        for(std::size_t i = c; i < values.size(); i += 4)
        {
            least = std::min(least, values[i]);
            most = std::max(most, values[i]);
        }
        const float scale = 1.0f / std::max(most - least, 1e-6f);
        for(std::size_t i = c; i < values.size(); i += 4)
            texels[i] = FloatToHalf((values[i] - least) * scale);
    }
    return texels;
}

std::vector<std::uint16_t> CloudCoverageSlice(const std::vector<std::uint16_t>& noise, unsigned size)
{
    // SmoothCloudNoise at that height: the layers below and at its cell, by the eased fraction.
    const float position = kCloudCoverageSlice * static_cast<float>(size) + 0.5f;
    const float cell = std::floor(position), fraction = position - cell;
    const float weight = fraction * fraction * (3.0f - 2.0f * fraction);
    const unsigned upper = static_cast<unsigned>(cell) % size, lower = (upper + size - 1) % size;
    std::vector<std::uint16_t> slice(std::size_t(size) * size);
    for(unsigned z = 0; z < size; ++z)
        for(unsigned x = 0; x < size; ++x)
        {
            const auto shape = [&](unsigned y) { return HalfToFloat(noise[((std::size_t(z) * size + y) * size + x) * 4]); };
            slice[std::size_t(z) * size + x] = FloatToHalf(shape(lower) + (shape(upper) - shape(lower)) * weight);
        }
    return slice;
}

CloudImageExtent CloudImageSize(CloudQuality quality)
{
    switch(quality)
    {
    case CloudQuality::High: return {1536, 384};
    case CloudQuality::Medium: return {1024, 256};
    case CloudQuality::Low: return {768, 192};
    default: return {8, 2};
    }
}
} // namespace Priston::Render
