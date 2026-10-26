#include "render/shared/ColorGrading.h"
#include "render/shared/HdrComposition.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>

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

void TestSrgbTransfer()
{
    Require(Near(SrgbToLinear(0.5f), 0.214041f, 1.0e-5f) && Near(LinearToSrgb(0.214041f), 0.5f, 1.0e-5f),
        "sRGB transfer does not match the standard curve");
    Require(SrgbToLinear(-1.0f) == 0.0f && LinearToSrgb(-1.0f) == 0.0f, "Negative input was not treated as zero");
    for(float value = 0.0f; value <= 4.0f; value += 1.0f / 64.0f)
        Require(Near(LinearToSrgb(SrgbToLinear(value)), value, 2.0e-5f * std::max(1.0f, value)),
            "sRGB transfer does not round trip, including above one");
    const float display[4] = {1.0f, 0.5f, 0.0f, 0.25f};
    float scene[4] = {};
    DisplayToScene(display, scene);
    Require(scene[0] == 1.0f && Near(scene[1], 0.214041f) && scene[2] == 0.0f && scene[3] == 0.25f,
        "A display-referred clear color was not linearized");
}

// Classic worlds: the operator leaves every linear value below the compression
// start untouched, so their authored colors round trip through the scene.
void TestClassicPresentation()
{
    const HdrCompositionSettings classic;
    Require(!classic.neutralToe && !classic.autoExposure, "The classic preset enabled the toe or adaptation");
    for(int byte = 0; byte <= 255; ++byte)
    {
        const float display = static_cast<float>(byte) / 255.0f;
        const float linear = SrgbToLinear(display);
        const float pixel[4] = {linear, linear * 0.5f, 0.0f, 1.0f};
        unsigned char bytes[4] = {};
        DisplayByteColor(pixel, classic, bytes);
        if(linear < kToneCompressionStart)
            Require(bytes[0] == byte, "A classic color below the compression start changed");
        else
            Require(bytes[0] <= byte && bytes[0] >= byte - 16, "Classic highlights were not gently compressed");
    }
    float overbright[3] = {4.0f, 1.0f, 0.25f};
    ToneMapColor(overbright, classic);
    Require(overbright[0] < 1.0f && overbright[0] > overbright[1] && overbright[1] > overbright[2],
        "An overbright color clipped or lost its hue");
}

void TestNeutralOperator()
{
    const auto pbr = PhysicallyBasedHdrComposition();
    Require(pbr.neutralToe && !pbr.autoExposure, "The physically based preset lacks the toe");
    float previous = -1.0f;
    for(float value = 0.0f; value <= 64.0f; value += 0.01f)
    {
        float rgb[3] = {value, value, value};
        ToneMapColor(rgb, pbr);
        Require(rgb[0] >= previous - 1.0e-6f && rgb[0] < 1.0f, "The operator is not monotonic or reaches one");
        previous = rgb[0];
    }
    // The toe removes the 4% reflectance: x - 6.25 x^2 below 0.08, 0.04 above.
    float dark[3] = {0.04f, 0.04f, 0.04f}, mid[3] = {0.5f, 0.3f, 0.2f};
    ToneMapColor(dark, pbr);
    ToneMapColor(mid, pbr);
    Require(Near(dark[0], 0.04f - (0.04f - 6.25f * 0.04f * 0.04f)) && Near(mid[0], 0.46f) && Near(mid[2], 0.16f),
        "The toe does not follow Khronos PBR Neutral");
    const float start = kToneCompressionStart + 0.04f, step = 1.0e-3f;
    float below[3] = {start - step, 0.5f, 0.5f}, above[3] = {start + step, 0.5f, 0.5f};
    ToneMapColor(below, pbr);
    ToneMapColor(above, pbr);
    Require(Near((above[0] - below[0]) / (2.0f * step), 1.0f, 0.02f), "Compression is not continuous in slope");
    float saturated[3] = {3.0f, 0.0f, 0.0f};
    ToneMapColor(saturated, pbr);
    Require(saturated[0] > saturated[1] && saturated[1] > 0.0f && saturated[1] == saturated[2],
        "A saturated highlight lost its hue or did not desaturate toward white");
}

void TestReadback()
{
    Require(HalfToFloat(0x3c00) == 1.0f && HalfToFloat(0x4000) == 2.0f && HalfToFloat(0xc000) == -2.0f,
        "Normal half floats decode incorrectly");
    Require(HalfToFloat(0x0000) == 0.0f && Near(HalfToFloat(0x0001), 5.9604645e-8f, 1.0e-12f),
        "Zero or subnormal half floats decode incorrectly");
    Require(std::isinf(HalfToFloat(0x7c00)) && std::isnan(HalfToFloat(0x7e00)), "Half infinities or NaNs decode incorrectly");
    const float display[4] = {0.5f, 0.25f, 1.5f, 0.25f};
    unsigned char bytes[4] = {};
    PresentedSceneByteColor(display, false, HdrCompositionSettings{}, ColorGradingTable{}, bytes);
    Require(bytes[0] == 128 && bytes[1] == 64 && bytes[2] == 255 && bytes[3] == 64,
        "A scene drawn without composition was not read as display color");
    const float linear[4] = {SrgbToLinear(0.5f), SrgbToLinear(0.25f), 0.0f, 0.25f};
    PresentedSceneByteColor(linear, true, HdrCompositionSettings{}, ColorGradingTable{}, bytes);
    Require(bytes[0] == 128 && bytes[1] == 64 && bytes[2] == 0 && bytes[3] == 64,
        "A linear scene was not tone mapped and encoded back to its display color");
}

std::vector<std::uint8_t> Strip(int size, bool invertRed)
{
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(size) * size * size * 4u);
    for(int blue = 0; blue < size; ++blue)
        for(int green = 0; green < size; ++green)
            for(int red = 0; red < size; ++red)
            {
                auto *pixel = rgba.data() + (static_cast<std::size_t>(green) * size * size + blue * size + red) * 4u;
                const auto value = [size](int index) {
                    return static_cast<std::uint8_t>(std::lround(255.0 * index / (size - 1)));
                };
                pixel[0] = value(invertRed ? size - 1 - red : red);
                pixel[1] = value(green);
                pixel[2] = value(blue);
                pixel[3] = 255;
            }
    return rgba;
}

void TestColorGrading()
{
    ColorGradingTable table;
    const auto identity = Strip(32, false);
    Require(!ColorGradingFromStrip(identity.data(), 32 * 32, 31, &table) && !table.Valid(),
        "A strip whose width is not its height squared was accepted");
    Require(ColorGradingFromStrip(identity.data(), 32 * 32, 32, &table) && table.Valid() && table.size == 32,
        "A 32-texel strip was rejected");
    for(float value = 0.0f; value <= 1.0f; value += 0.05f)
    {
        float rgb[3] = {value, 1.0f - value, value * 0.5f};
        const float source[3] = {rgb[0], rgb[1], rgb[2]};
        ApplyColorGrading(rgb, table);
        for(int channel = 0; channel < 3; ++channel)
            Require(Near(rgb[channel], source[channel], 1.0f / 255.0f), "The identity table changed a color");
    }
    const auto inverted = Strip(32, true);
    Require(ColorGradingFromStrip(inverted.data(), 32 * 32, 32, &table), "The inverted strip was rejected");
    float rgb[3] = {0.25f, 0.5f, 0.75f};
    ApplyColorGrading(rgb, table);
    Require(Near(rgb[0], 0.75f, 1.0f / 255.0f) && Near(rgb[1], 0.5f, 1.0f / 255.0f) && Near(rgb[2], 0.75f, 1.0f / 255.0f),
        "The table was not applied per channel");
    table.strength = 0.5f;
    float half[3] = {0.25f, 0.5f, 0.75f};
    ApplyColorGrading(half, table);
    Require(Near(half[0], 0.5f, 1.0f / 255.0f), "Grading strength does not blend with the encoded image");
}

// The built-in look: black stays black, mid grey holds, the S-curve spreads
// the tones around it and colours gain saturation. Its table reproduces it and
// stands in for a missing strip; the composition grades only when asked.
void TestBuiltInColorGrade()
{
    float black[3] = {0.0f, 0.0f, 0.0f};
    BuiltInGradeColor(black);
    Require(black[0] == 0.0f && black[1] == 0.0f && black[2] == 0.0f, "The built-in grade lifted black");
    float grey[3] = {0.5f, 0.5f, 0.5f}, dark[3] = {0.25f, 0.25f, 0.25f}, light[3] = {0.75f, 0.75f, 0.75f};
    BuiltInGradeColor(grey);
    BuiltInGradeColor(dark);
    BuiltInGradeColor(light);
    Require(Near(grey[1], 0.5f, 2.0f / 255.0f) && dark[1] < 0.25f - 2.0f / 255.0f && light[1] > 0.75f + 2.0f / 255.0f,
        "The built-in grade adds no contrast around mid grey");
    float colour[3] = {0.6f, 0.4f, 0.3f};
    BuiltInGradeColor(colour);
    Require(colour[0] - colour[2] > 0.3f, "The built-in grade does not saturate colour");
    const auto table = BuiltInColorGrading();
    Require(table.Valid() && table.size == kBuiltInGradeSize, "The built-in table is not a valid grading table");
    for(float value = 0.0f; value <= 1.0f; value += 0.05f)
    {
        float viaTable[3] = {value, 1.0f - value, value * 0.5f};
        float exact[3] = {viaTable[0], viaTable[1], viaTable[2]};
        ApplyColorGrading(viaTable, table);
        BuiltInGradeColor(exact);
        for(int channel = 0; channel < 3; ++channel)
            Require(Near(viaTable[channel], exact[channel], 2.0f / 255.0f), "The built-in table differs from its look");
    }
    const auto missing = LoadColorGradingStrip("image/MissingColorGrading.png");
    Require(missing.Valid() && missing.rgba == table.rgba, "A missing strip did not select the built-in look");
    const float quarter = SrgbToLinear(0.25f);
    const float linear[4] = {quarter, quarter, quarter, 1.0f};
    HdrCompositionSettings settings;
    unsigned char plain[4], graded[4];
    PresentedSceneByteColor(linear, true, settings, table, plain);
    settings.colorGrading = true;
    PresentedSceneByteColor(linear, true, settings, table, graded);
    Require(plain[1] == 64 && graded[1] < plain[1], "The readback ignores whether the composition grades");
}

void TestAutoExposure()
{
    // The incident reading weighs 0.6 by day and nothing below EV100 4.
    Require(IncidentMeterWeight(16.0f) == kDayIncidentWeight && IncidentMeterWeight(2.0f) == 0.0f &&
        std::abs(IncidentMeterWeight(6.0f) - 0.5f * kDayIncidentWeight) < 1e-6f, "The incident weight is wrong");
    HdrCompositionSettings settings;
    settings.autoExposure = true;
    settings.sceneExposure = 0.25f;
    settings.incidentEv100 = 10.0f;
    // The natural-log luminance whose reflected reading is the incident one.
    const auto meteredAt = [&](float ev100) {
        return (ev100 - std::log2(100.0f / kReflectedCalibration) + std::log2(settings.sceneExposure)) * std::log(2.0f);
    };
    const auto first = AdvanceAutoExposure({}, meteredAt(10.0f), settings, 0.0f);
    Require(first.valid && std::abs(first.ev100 - 10.0f) < 1e-4f && std::abs(first.multiplier - 1.0f) < 1e-4f,
        "An image metered at the incident reading changed the exposure");
    // A dusk falling a stop moves the exposure at once.
    settings.incidentEv100 = 9.0f;
    const auto fallen = AdvanceAutoExposure(first, meteredAt(9.0f), settings, 1.0f / 60.0f);
    Require(std::abs(fallen.ev100 - 9.0f) < 1e-4f && std::abs(fallen.multiplier - 1.0f) < 1e-4f,
        "The light model's own change was adapted slowly");
    // At night the image alone meters: two stops of lamp light darken it.
    settings.incidentEv100 = 1.0f;
    const auto night = AdvanceAutoExposure({}, meteredAt(3.0f), settings, 0.0f);
    Require(std::abs(night.ev100 - 3.0f) < 1e-4f && std::abs(std::log2(night.multiplier) -
        (Priston::Presentation::Photometry::CompensationStops(3.0f) -
        Priston::Presentation::Photometry::CompensationStops(1.0f) - 2.0f)) < 1e-4f,
        "The night is not metered by its image");
    // Toward more light with kAdaptBrighterSeconds, toward less slower.
    const auto brighter = AdvanceAutoExposure(night, meteredAt(5.0f), settings, 0.3f);
    const auto darker = AdvanceAutoExposure(night, meteredAt(1.0f), settings, 0.3f);
    Require(std::abs(brighter.ev100 - (3.0f + 2.0f * (1.0f - std::exp(-0.3f / kAdaptBrighterSeconds)))) < 1e-4f &&
        std::abs(darker.ev100 - (3.0f - 2.0f * (1.0f - std::exp(-0.3f / kAdaptDarkerSeconds)))) < 1e-4f,
        "Adaptation does not follow its time constants");
    // By day the incident reading holds 0.6 of the target.
    settings.incidentEv100 = 14.0f;
    const auto day = AdvanceAutoExposure({}, meteredAt(16.0f), settings, 0.0f);
    Require(std::abs(day.ev100 - (16.0f - 2.0f * kDayIncidentWeight)) < 1e-4f, "The day ignores the light model");

    // The trimmed mean of bin centres: 4% highlights do not move a uniform
    // scene; weighted samples count by their weight.
    const float width = (kAdaptationHistogramMaxLog - kAdaptationHistogramMinLog) / kAdaptationHistogramBins;
    const float centre = kAdaptationHistogramMinLog + (AdaptationHistogramBin(-0.37f) + 0.5f) * width;
    std::vector<float> samples(1000, -0.37f), weights(1000, 1.0f);
    Require(std::abs(TrimmedMeanLog(samples.data(), weights.data(), 1000, kMeterLowPercentile, kMeterHighPercentile) -
        centre) < 1e-5f, "A uniform scene does not meter its bin");
    for(int i = 0; i < 40; ++i) samples[static_cast<std::size_t>(i)] = 3.5f;
    Require(std::abs(TrimmedMeanLog(samples.data(), weights.data(), 1000, kMeterLowPercentile, kMeterHighPercentile) -
        centre) < 1e-5f, "Highlights moved the metered level");
    Require(std::abs(TrimmedMeanLog(samples.data(), weights.data(), 1000, 0.0f, 1.0f) - centre) > 0.1f,
        "The untrimmed mean ignored the highlights");
    std::fill(weights.begin(), weights.begin() + 40, 30.0f);
    Require(TrimmedMeanLog(samples.data(), weights.data(), 1000, kMeterLowPercentile, kMeterHighPercentile) > 1.0f,
        "A heavily weighted centre did not drive the metering");
    Require(AdaptationHistogramBin(-100.0f) == 0 && AdaptationHistogramBin(100.0f) == kAdaptationHistogramBins - 1,
        "Out-of-range luminance left the histogram");
    constexpr auto levels = sizeof(kAdaptationLevelChain) / sizeof(kAdaptationLevelChain[0]);
    Require(kAdaptationLevelChain[levels - 2].width == kAdaptationHistogramBins &&
        kAdaptationLevelChain[levels - 2].height == 1 && kAdaptationLevelChain[levels - 1].width == 1,
        "The adaptation chain does not end in the histogram and its mean");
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

// AgX: middle grey stays near middle grey, highlights roll off below one
// without clipping, the curve is monotonic and saturated light desaturates.
void TestAgx()
{
    HdrCompositionSettings agx;
    agx.toneMapper = ToneMapper::AgX;
    float grey[3] = {0.18f, 0.18f, 0.18f};
    ToneMapColor(grey, agx);
    Require(grey[0] > 0.18f && grey[0] < 0.26f && Near(grey[0], grey[1], 1e-3f) && Near(grey[1], grey[2], 1e-3f),
        "AgX moved middle grey or tinted it");
    float previous = 0.0f;
    for(float value = 0.001f; value < 200.0f; value *= 1.25f)
    {
        float rgb[3] = {value, value, value};
        ToneMapColor(rgb, agx);
        Require(rgb[0] >= previous - 1e-5f && rgb[0] <= 1.0f, "AgX is not monotonic or exceeds one");
        previous = rgb[0];
    }
    float white[3] = {1.0f, 1.0f, 1.0f};
    ToneMapColor(white, agx);
    Require(white[0] > 0.5f && white[0] < 0.95f, "AgX does not leave headroom above display white");
    float red[3] = {8.0f, 0.0f, 0.0f};
    ToneMapColor(red, agx);
    Require(red[0] > red[1] && red[1] > 0.05f && red[2] > 0.05f, "A saturated highlight did not desaturate");
}

// The composition's output constants: the lens scatter leaves the scene only
// where the bloom chain returns it, the prefilter feeds it per unit of bloom
// intensity, and only the composition dithers.
void TestOutputParameters()
{
    HdrCompositionSettings settings;
    settings.toneMapper = ToneMapper::PbrNeutral;
    float output[4];
    PopulateOutputParameters(settings, 6, true, kMaxBloomLevels, output);
    Require(output[0] == 0.0f && output[1] == settings.outputDither && output[2] == settings.lensScatter &&
        output[3] == 0.0f, "The composition does not remove the scattered share or dither");
    PopulateOutputParameters(settings, 3, false, kMaxBloomLevels, output);
    Require(output[1] == 0.0f && output[2] == 0.0f && Near(output[3], settings.lensScatter / settings.bloomIntensity),
        "The bloom prefilter does not take the scattered share");
    PopulateOutputParameters(settings, 6, true, 0, output);
    Require(output[2] == 0.0f, "Light was scattered away without a bloom chain to return it");
    settings.bloomIntensity = 0.0f;
    PopulateOutputParameters(settings, 3, false, kMaxBloomLevels, output);
    Require(output[3] == 0.0f, "A disabled bloom took the scattered share");
    settings.toneMapper = ToneMapper::AgX;
    PopulateOutputParameters(settings, 6, false, kMaxBloomLevels, output);
    Require(output[0] == 1.0f && output[2] == 0.0f, "AgX was not selected or scatter left without bloom");
}

void TestMesopicVision()
{
    // D65 white's scotopic luminance is normalised to its photopic one.
    float white[3] = {1.0f, 1.0f, 1.0f};
    MesopicColor(white, 1.0e-6f);
    const float whiteLuminance = 0.2126f * white[0] + 0.7152f * white[1] + 0.0722f * white[2];
    Require(Near(whiteLuminance, 1.0f, 2.0e-3f), "Scotopic white is not normalised");
    float unchanged[3] = {0.4f, 0.2f, 0.1f};
    MesopicColor(unchanged, 0.0f);
    Require(unchanged[0] == 0.4f && unchanged[1] == 0.2f && unchanged[2] == 0.1f, "Disabled mesopic vision changed a colour");
    // By day (EV 14.8) the cones see every pixel; at night (EV 4) a dark red
    // turns toward the rods' blue grey.
    float day[3] = {0.4f, 0.2f, 0.1f};
    MesopicColor(day, 1.2f * std::exp2(14.8f));
    Require(Near(day[0], 0.4f, 1.0e-4f) && Near(day[2], 0.1f, 1.0e-4f), "Daylight lost its colour");
    float night[3] = {0.002f, 0.001f, 0.0005f};
    MesopicColor(night, 1.2f * 16.0f);
    Require(night[2] > night[0] * 0.6f && night[0] < 0.002f, "A dark night colour kept its hue");
    float parameters[4];
    HdrCompositionSettings settings;
    settings.mesopicLuminance = 19.2f;
    PopulateMesopicParameters(settings, 6, parameters);
    Require(parameters[3] == 19.2f && parameters[2] > parameters[0], "The composition took no mesopic vision");
    PopulateMesopicParameters(settings, 3, parameters);
    Require(parameters[3] == 0.0f, "A bloom pass took mesopic vision");
}

void TestLensEffects()
{
    HdrCompositionSettings settings;
    float parameters[4];
    PopulateLensParameters(settings, 6, parameters);
    Require(parameters[0] == 0.0f && parameters[1] == 0.0f && parameters[2] == 0.0f,
        "Lens effects are on without the world view");
    ApplyLensEffects(settings, 130);
    PopulateLensParameters(settings, 6, parameters);
    Require(parameters[0] == kLensVignette && parameters[1] == kLensChromaticAberration && parameters[2] == kLensGrain &&
        parameters[3] == 2.0f, "The composition did not take the lens");
    PopulateLensParameters(settings, 4, parameters);
    Require(parameters[0] == 0.0f && parameters[2] == 0.0f, "A bloom pass took the lens");
}
}

int main()
{
    try
    {
        TestSrgbTransfer();
        TestClassicPresentation();
        TestNeutralOperator();
        TestReadback();
        TestColorGrading();
        TestBuiltInColorGrade();
        TestAutoExposure();
        TestBloomChain();
        TestAgx();
        TestOutputParameters();
        TestMesopicVision();
        TestLensEffects();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
