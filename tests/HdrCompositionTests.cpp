#include "render/shared/HdrComposition.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace
{
using namespace Priston::Render;

void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

bool Near(float left, float right, float tolerance = 1.0e-5f)
{
    return std::fabs(left - right) <= tolerance;
}

void TestLegacyPresentationIsExact()
{
    const HdrCompositionSettings legacy;
    for(float value = 0.0f; value <= 1.0f; value += 1.0f / 255.0f)
    {
        float rgb[3] = {value, value * 0.5f, 1.0f - value};
        const float source[3] = {rgb[0], rgb[1], rgb[2]};
        ToneMapColor(rgb, legacy);
        Require(rgb[0] == source[0] && rgb[1] == source[1] && rgb[2] == source[2],
            "The legacy presentation changed a color within the displayable range");
    }
    float overbright[3] = {2.0f, 1.0f, 0.5f};
    ToneMapColor(overbright, legacy);
    Require(overbright[0] == 1.0f && overbright[1] == 1.0f && overbright[2] == 0.5f,
        "An overbright legacy color did not clip per channel like the 8-bit framebuffer");
    // Additive layers accumulated unclamped present exactly as the clamped blends did.
    const float layers[3][3] = {{0.7f, 0.4f, 0.1f}, {0.6f, 0.5f, 0.2f}, {0.3f, 0.3f, 0.9f}};
    float accumulated[3] = {}, clamped[3] = {};
    for(const auto &layer : layers)
        for(unsigned int channel = 0; channel < 3; ++channel)
        {
            accumulated[channel] += layer[channel];
            clamped[channel] = std::min(clamped[channel] + layer[channel], 1.0f);
        }
    ToneMapColor(accumulated, legacy);
    Require(accumulated[0] == clamped[0] && accumulated[1] == clamped[1] && accumulated[2] == clamped[2],
        "Accumulated additive layers differ from the legacy clamped blends");
}

void TestShoulder()
{
    const auto pbr = PhysicallyBasedHdrComposition();
    float previous = 0.0f;
    for(float value = 0.0f; value <= 64.0f; value += 0.01f)
    {
        float rgb[3] = {value, value, value};
        ToneMapColor(rgb, pbr);
        Require(rgb[0] >= previous - 1.0e-6f && rgb[0] < 1.0f + 1.0e-6f, "The shoulder is not monotonic or exceeds one");
        if(value <= pbr.shoulderStart)
            Require(Near(rgb[0], value), "Colors below the shoulder changed");
        previous = rgb[0];
    }
    const float start = pbr.shoulderStart, step = 1.0e-3f;
    float below[3] = {start - step, 0, 0}, above[3] = {start + step, 0, 0};
    ToneMapColor(below, pbr);
    ToneMapColor(above, pbr);
    Require(Near((above[0] - below[0]) / (2.0f * step), 1.0f, 0.01f), "The shoulder is not continuous in slope");
    float saturated[3] = {3.0f, 0.0f, 0.0f};
    ToneMapColor(saturated, pbr);
    Require(saturated[0] > saturated[1] && saturated[1] > 0.0f, "A saturated highlight lost its hue or did not desaturate");
    float orange[3] = {2.0f, 1.0f, 0.5f};
    ToneMapColor(orange, pbr);
    Require(orange[0] < 1.0f && orange[1] > 0.49f && orange[1] < 0.6f && orange[2] > 0.25f && orange[2] < orange[1],
        "A physically based highlight was not compressed along its hue");
}

void TestBloomChain()
{
    Require(BloomLevelCount(1920, 1009) == kMaxBloomLevels, "1080p did not use the full bloom chain");
    int width = 0, height = 0;
    BloomLevelSize(1920, 1009, 0, &width, &height);
    Require(width == 960 && height == 504, "Bloom level 0 is not half the scene");
    BloomLevelSize(1920, 1009, 5, &width, &height);
    Require(width == 30 && height == 15, "Bloom levels do not halve");
    Require(BloomLevelCount(64, 40) == 2, "Small scenes allowed levels below the minimum size");
    Require(BloomLevelCount(8, 8) == 0, "A tiny scene allocated a bloom level");
}

void TestHalfConversion()
{
    Require(HalfToFloat(0x3c00) == 1.0f && HalfToFloat(0x4000) == 2.0f && HalfToFloat(0xc000) == -2.0f,
        "Normal half floats decode incorrectly");
    Require(HalfToFloat(0x0000) == 0.0f && Near(HalfToFloat(0x0001), 5.9604645e-8f, 1.0e-12f),
        "Zero or subnormal half floats decode incorrectly");
    Require(std::isinf(HalfToFloat(0x7c00)) && std::isnan(HalfToFloat(0x7e00)), "Half infinities or NaNs decode incorrectly");
    const float pixel[4] = {2.0f, 1.0f, 0.5f, 0.25f};
    unsigned char bytes[4] = {};
    DisplayByteColor(pixel, HdrCompositionSettings{}, bytes);
    Require(bytes[0] == 255 && bytes[1] == 255 && bytes[2] == 128 && bytes[3] == 64, "Legacy readback conversion is wrong");
    DisplayByteColor(pixel, PhysicallyBasedHdrComposition(), bytes);
    Require(bytes[0] < 255 && bytes[1] > 125 && bytes[1] < 155 && bytes[3] == 64, "Physically based readback conversion is wrong");
}

void TestEyeAdaptation()
{
    HdrCompositionSettings legacy;
    Require(EyeAdaptationExposure(0.0f, 5.0f, legacy) == 1.0f, "The legacy presentation adapted its exposure");
    const auto adaptive = PhysicallyBasedHdrComposition();
    Require(adaptive.eyeAdaptation && EyeAdaptationExposure(-1.0f, -1.0f, adaptive) == 1.0f,
        "A steady scene changed the adapted exposure");
    Require(EyeAdaptationExposure(0.0f, -3.0f, adaptive) == adaptive.adaptationMinimum &&
        EyeAdaptationExposure(-3.0f, 0.0f, adaptive) == adaptive.adaptationMaximum, "Adaptation left its limits");
    Require(std::abs(AdaptationBlend(0.5f, 0.5f) - (1.0f - std::exp(-1.0f))) < 1e-6f &&
        AdaptationBlend(0.0f, 0.5f) == 0.0f && AdaptationBlend(0.1f, 0.0f) == 1.0f,
        "Adaptation blend does not follow its time constant");
}
}

int main()
{
    try
    {
        TestLegacyPresentationIsExact();
        TestShoulder();
        TestBloomChain();
        TestHalfConversion();
        TestEyeAdaptation();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
