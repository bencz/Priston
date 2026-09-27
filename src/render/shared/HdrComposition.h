#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace Priston::Render
{
// Display-referred HDR. The scene target stores legacy byte-space colors and the
// PBR shader's sRGB-encoded output unclamped in half floats; additive effects and
// PBR highlights may exceed one. Composition adds bloom from the energy above
// bloomThreshold, then maps the result to the display. The defaults are the legacy
// presentation: with shoulderStart at one each channel clips at one exactly like
// the 8-bit framebuffer the classic content was authored against (additive stacks
// keep their white-hot cores), so only the bloom is new.
struct HdrCompositionSettings
{
    float exposure = 1.0f;
    float shoulderStart = 1.0f;
    float bloomThreshold = 1.0f;
    float bloomKnee = 0.0f;
    float bloomIntensity = 0.6f;
    // Eye adaptation compensates sudden changes of the mean log luminance: a
    // short average follows the scene, a long one the time of day, and the
    // exposure factor exp(long - short) is limited to [minimum, maximum]. A
    // steady scene, day or night, keeps factor one.
    bool eyeAdaptation = false;
    float adaptationMinimum = 0.8f;
    float adaptationMaximum = 1.25f;
    float adaptationShortSeconds = 0.5f;
    float adaptationLongSeconds = 20.0f;
};

// Worlds whose stage materials are physically based (the HD remasters) roll
// highlights off with a hue-preserving shoulder from 0.8 and soften the bloom
// threshold.
inline HdrCompositionSettings PhysicallyBasedHdrComposition()
{
    HdrCompositionSettings settings;
    settings.shoulderStart = 0.8f;
    settings.bloomKnee = 0.2f;
    settings.eyeAdaptation = true;
    return settings;
}

// Share of the way an average of time constant seconds moves toward the current
// value over one frame; one resets it.
inline float AdaptationBlend(float frameSeconds, float timeConstant)
{
    if(!(timeConstant > 0.0f)) return 1.0f;
    return 1.0f - std::exp(-std::clamp(frameSeconds, 0.0f, 1.0f) / timeConstant);
}

// CPU mirror of AdaptationExposure in the filter shaders.
inline float EyeAdaptationExposure(float shortLog, float longLog, const HdrCompositionSettings &settings)
{
    if(!settings.eyeAdaptation) return 1.0f;
    return std::clamp(std::exp(longLog - shortLog), settings.adaptationMinimum, settings.adaptationMaximum);
}

// Luminance reduction chain of eye adaptation, from the scene to one texel.
inline constexpr int kAdaptationLevelSizes[] = {256, 64, 16, 4, 1};

inline constexpr unsigned int kMaxBloomLevels = 6;
// Smallest side of the coarsest bloom level.
inline constexpr int kMinBloomLevelSize = 8;
// Highlights desaturate toward white in proportion to the compressed excess.
inline constexpr float kToneDesaturation = 0.15f;

// Level 0 is half the scene size; each further level halves it again.
inline void BloomLevelSize(int width, int height, unsigned int level, int *levelWidth, int *levelHeight)
{
    *levelWidth = std::max(1, width >> (level + 1));
    *levelHeight = std::max(1, height >> (level + 1));
}

inline unsigned int BloomLevelCount(int width, int height)
{
    unsigned int count = 0;
    int levelWidth = 0, levelHeight = 0;
    while(count < kMaxBloomLevels)
    {
        BloomLevelSize(width, height, count, &levelWidth, &levelHeight);
        if(std::min(levelWidth, levelHeight) < kMinBloomLevelSize)
            break;
        ++count;
    }
    return count;
}

// CPU mirror of ToneMap in the filter shaders: exposure, then either a per-channel
// clip (shoulderStart >= 1) or a hue-preserving rational shoulder on the largest
// channel, continuous in value and slope at shoulderStart and approaching one;
// compressed peaks desaturate toward white.
inline void ToneMapColor(float rgb[3], const HdrCompositionSettings &settings)
{
    for(unsigned int channel = 0; channel < 3; ++channel)
        rgb[channel] = std::isfinite(rgb[channel]) ? std::max(rgb[channel] * settings.exposure, 0.0f) : 0.0f;
    const float peak = std::max(rgb[0], std::max(rgb[1], rgb[2]));
    const float start = std::clamp(settings.shoulderStart, 0.0f, 1.0f);
    if(peak <= start)
        return;
    if(start >= 1.0f)
    {
        for(unsigned int channel = 0; channel < 3; ++channel)
            rgb[channel] = std::min(rgb[channel], 1.0f);
        return;
    }
    const float range = 1.0f - start;
    const float excess = peak - start;
    const float compressed = range > 0.0f ? start + range * excess / (excess + range) : 1.0f;
    const float blend = 1.0f - 1.0f / (kToneDesaturation * (peak - compressed) + 1.0f);
    for(unsigned int channel = 0; channel < 3; ++channel)
    {
        const float scaled = rgb[channel] * compressed / peak;
        rgb[channel] = scaled + (compressed - scaled) * blend;
    }
}

inline float HalfToFloat(std::uint16_t value)
{
    const std::uint32_t sign = static_cast<std::uint32_t>(value & 0x8000u) << 16;
    std::uint32_t exponent = (value >> 10) & 0x1fu;
    std::uint32_t mantissa = value & 0x3ffu;
    std::uint32_t bits = 0;
    if(exponent == 0)
    {
        if(mantissa != 0)
        {
            exponent = 127 - 15 + 1;
            while((mantissa & 0x400u) == 0)
            {
                mantissa <<= 1;
                --exponent;
            }
            mantissa &= 0x3ffu;
            bits = sign | (exponent << 23) | (mantissa << 13);
        }
        else
            bits = sign;
    }
    else if(exponent == 31)
        bits = sign | 0x7f800000u | (mantissa << 13);
    else
        bits = sign | ((exponent + 127 - 15) << 23) | (mantissa << 13);
    float result = 0.0f;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

// Presented 8-bit color of one scene pixel (bloom excluded).
inline void DisplayByteColor(const float source[4], const HdrCompositionSettings &settings, unsigned char output[4])
{
    float rgb[3] = {source[0], source[1], source[2]};
    ToneMapColor(rgb, settings);
    for(unsigned int channel = 0; channel < 3; ++channel)
        output[channel] = static_cast<unsigned char>(std::lround(std::clamp(rgb[channel], 0.0f, 1.0f) * 255.0f));
    const float alpha = std::isfinite(source[3]) ? std::clamp(source[3], 0.0f, 1.0f) : 0.0f;
    output[3] = static_cast<unsigned char>(std::lround(alpha * 255.0f));
}
}
