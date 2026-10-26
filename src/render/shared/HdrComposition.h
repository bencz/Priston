#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "render/shared/ColorGrading.h"
#include "presentation/PresentationSettings.h"
#include "presentation/environment/PhotometricDaylight.h"

namespace Priston::Render
{
// Scene-linear HDR. Every draw computes display-referred color (the classic
// authored light, fog and blend inputs) and the half-float scene target stores it
// as linear light, so blending, bloom and exposure act on light; additive effects
// and PBR highlights exceed one. Composition adds bloom from the energy above
// bloomThreshold, maps the result with the Khronos PBR Neutral operator, encodes
// it as sRGB and applies the optional colour-grading table.
// Display transform of the composition: the Khronos PBR Neutral operator
// (default), or AgX (Sobotka), which compresses highlights and their colour
// like film; the ToneMapper graphics setting selects it.
enum class ToneMapper
{
    PbrNeutral = 0,
    AgX = 1
};
inline ToneMapper ConfiguredToneMapper()
{
    return Presentation::CurrentGraphicsSettings().toneMapping == Presentation::ToneMapping::AgX ?
        ToneMapper::AgX : ToneMapper::PbrNeutral;
}

struct HdrCompositionSettings
{
    float exposure = 1.0f;
    ToneMapper toneMapper = ConfiguredToneMapper();
    // Physical bloom: a lens scatters a small share of all light around it,
    // not only the energy above the threshold. That share leaves the image and
    // returns blurred through the bloom chain (energy is conserved).
    float lensScatter = 0.04f;
    // Triangular dither of the 8-bit output, in steps: smooth gradients such as
    // the sky and fog keep no bands.
    float outputDither = 1.0f;
    // The Khronos PBR Neutral toe removes the 4% dielectric reflectance that the
    // BRDF adds to every lit material. Classic worlds have no such reflection, so
    // only physically based worlds enable it.
    bool neutralToe = false;
    float bloomThreshold = 1.0f;
    float bloomKnee = 0.0f;
    float bloomIntensity = 0.6f;
    // Automatic exposure of an outdoor world view (AdvanceAutoExposure): the
    // scene arrives exposed for the light model's incident reading
    // (incidentEv100, sceneExposure scene light per cd/m^2) and the
    // composition meters its own image against it.
    bool autoExposure = false;
    float incidentEv100 = 0.0f;
    float sceneExposure = 0.0f;
    // Mesopic vision: absolute luminance in cd/m^2 of one unit of scene light
    // (1.2 * 2^EV100, the photometric exposure); zero disables it.
    float mesopicLuminance = 0.0f;
    // Lens imperfections of the world view (LensEffects): vignetting share lost
    // at the corners (cos^4 falloff), lateral chromatic aberration as the share
    // of the radius red and blue separate at the corners, and film grain in
    // 8-bit display steps at mid grey; the grain pattern changes with the phase.
    float vignette = 0.0f;
    float chromaticAberration = 0.0f;
    float grain = 0.0f;
    float grainPhase = 0.0f;
    // The colour grading table applies to the encoded image (the world view
    // with the ColorGrading setting on).
    bool colorGrading = false;
};

// The world view's lens: a corner keeps 1 - 0.4 * (1 - cos^4) of its light,
// red and blue part by 0.15% of the half-diagonal there, grain of 1.5 steps.
inline constexpr float kLensVignette = 0.4f;
inline constexpr float kLensChromaticAberration = 0.0015f;
inline constexpr float kLensGrain = 1.5f;
inline void ApplyLensEffects(HdrCompositionSettings &settings, std::uint64_t frame)
{
    settings.vignette = kLensVignette;
    settings.chromaticAberration = kLensChromaticAberration;
    settings.grain = kLensGrain;
    settings.grainPhase = static_cast<float>(frame % 64);
}

// FilterShaderConstants::lensParameters of a filter pass: the composition's
// vignette, chromatic aberration, grain and grain phase.
inline void PopulateLensParameters(const HdrCompositionSettings &settings, int mode, float output[4])
{
    const bool composition = mode == 6;
    output[0] = composition ? settings.vignette : 0.0f;
    output[1] = composition ? settings.chromaticAberration : 0.0f;
    output[2] = composition ? settings.grain : 0.0f;
    output[3] = composition ? settings.grainPhase : 0.0f;
}

// Hue of the rods' grey: the moonlight of EnvironmentLighting (0.65, 0.78, 1.0)
// at unit luminance.
inline constexpr float kScotopicTint[3] = {0.65f / 0.76784f, 0.78f / 0.76784f, 1.0f / 0.76784f};
inline constexpr float kScotopicWhite = 2.5731f;
inline constexpr float kMesopicHalfLuminance = 0.04f;

// CPU mirror of MesopicVision in filter.frag. Below a few cd/m^2 the rods take
// over: they see no colour and favour blue (the Purkinje shift). The colour
// blends toward its scotopic luminance (Larson, Rushmeier and Piatko 1997,
// normalised to one for D65 white) in the rods' grey by 0.04 / (0.04 + Y) of
// its absolute luminance Y (Krawczyk, Myszkowski and Seidel 2005; Etervale's
// PostFinal).
inline void MesopicColor(float rgb[3], float luminancePerUnit)
{
    if(!(luminancePerUnit > 0.0f)) return;
    const float x = 0.4124f * rgb[0] + 0.3576f * rgb[1] + 0.1805f * rgb[2];
    const float y = 0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2];
    const float z = 0.0193f * rgb[0] + 0.1192f * rgb[1] + 0.9505f * rgb[2];
    const float scotopic = std::max(y * (1.33f * (1.0f + (y + z) / std::max(x, 1.0e-6f)) - 1.68f), 0.0f) /
        kScotopicWhite;
    const float rods = kMesopicHalfLuminance / (kMesopicHalfLuminance + std::max(y, 0.0f) * luminancePerUnit);
    for(int channel = 0; channel < 3; ++channel)
        rgb[channel] += (kScotopicTint[channel] * scotopic - rgb[channel]) * rods;
}

// FilterShaderConstants::mesopicParameters of a filter pass: xyz the rods'
// tint, w the luminance per unit, for the composition only.
inline void PopulateMesopicParameters(const HdrCompositionSettings &settings, int mode, float output[4])
{
    const bool enabled = mode == 6 && settings.mesopicLuminance > 0.0f;
    for(int channel = 0; channel < 3; ++channel)
        output[channel] = enabled ? kScotopicTint[channel] : 0.0f;
    output[3] = enabled ? settings.mesopicLuminance : 0.0f;
}

// Worlds whose stage materials are physically based (the HD remasters) use the
// full Khronos PBR Neutral operator with its toe, soften the bloom threshold and
// adapt to sudden brightness changes.
inline HdrCompositionSettings PhysicallyBasedHdrComposition()
{
    HdrCompositionSettings settings;
    settings.neutralToe = true;
    settings.bloomKnee = 0.2f;
    return settings;
}

// FilterShaderConstants::outputParameters of a filter pass (mode 3 the bloom
// prefilter, 6 the composition, whose bloom texture may be bound): the tone
// mapper, the output dither, and the lens scatter, which the composition
// removes from the scene only when the bloom chain returns it.
inline void PopulateOutputParameters(const HdrCompositionSettings &settings, int mode, bool bloomBound,
    unsigned int bloomLevels, float output[4])
{
    const bool scatter = bloomLevels > 0 && settings.bloomIntensity > 0.0f && settings.lensScatter > 0.0f;
    output[0] = settings.toneMapper == ToneMapper::AgX ? 1.0f : 0.0f;
    output[1] = mode == 6 ? settings.outputDither : 0.0f;
    output[2] = mode == 6 && bloomBound && scatter ? settings.lensScatter : 0.0f;
    output[3] = mode == 3 && scatter ? settings.lensScatter / settings.bloomIntensity : 0.0f;
}

// Automatic exposure (Etervale's PristonAutoExposure and PostExposure.fx). The
// image is metered by its centre-weighted log luminance between
// kMeterLowPercentile and kMeterHighPercentile of its histogram (the darkest
// corners and the lamps and sky highlights do not drive it), a reflected
// reading with calibration K = kReflectedCalibration. The target blends it
// with the light model's incident reading by IncidentMeterWeight; the adapted
// EV100 moves toward the target, toward more light in kAdaptBrighterSeconds
// and toward less in kAdaptDarkerSeconds, while the incident reading's own
// change (a dusk falling several stops a minute) applies at once. The
// composition scales the scene by the exposure change and the compensation of
// the adapted reading against the incident one.
inline constexpr float kMeterLowPercentile = 0.45f;
inline constexpr float kMeterHighPercentile = 0.95f;
// Standard deviation of the centre weight in units of the image height.
inline constexpr float kMeterCentreSigma = 0.35f;
inline constexpr float kReflectedCalibration = 12.5f;
inline constexpr float kAdaptBrighterSeconds = 0.6f;
inline constexpr float kAdaptDarkerSeconds = 2.2f;
// The incident reading's share of the target by day; below EV100 4 the image
// alone meters the night.
inline constexpr float kDayIncidentWeight = 0.6f;

inline float IncidentMeterWeight(float incidentEv100)
{
    return kDayIncidentWeight * std::clamp((incidentEv100 - 4.0f) / 4.0f, 0.0f, 1.0f);
}

struct AutoExposureState
{
    float ev100 = 0.0f;
    // The incident reading of the frame that produced ev100.
    float incidentEv100 = 0.0f;
    // Scale of the composed scene.
    float multiplier = 1.0f;
    bool valid = false;
};

// CPU mirror of filter pass 9. meanLog: the metered natural-log luminance of
// the scene (TrimmedMeanLog); an invalid previous state adopts the target.
inline AutoExposureState AdvanceAutoExposure(const AutoExposureState &previous, float meanLog,
    const HdrCompositionSettings &settings, float seconds)
{
    using namespace Presentation::Photometry;
    const float incident = settings.incidentEv100;
    const float reflected = meanLog / std::log(2.0f) - std::log2(std::max(settings.sceneExposure, 1e-20f)) +
        std::log2(100.0f / kReflectedCalibration);
    const float weight = IncidentMeterWeight(incident);
    const float target = std::clamp(reflected + (incident - reflected) * weight, kMinimumEv100, kMaximumEv100);
    const float prior = previous.valid ? previous.ev100 + (incident - previous.incidentEv100) : target;
    const float tau = target > prior ? kAdaptBrighterSeconds : kAdaptDarkerSeconds;
    const float share = previous.valid ? 1.0f - std::exp(-std::clamp(seconds, 0.0f, 0.5f) / tau) : 1.0f;
    AutoExposureState state;
    state.ev100 = prior + (target - prior) * share;
    state.incidentEv100 = incident;
    state.multiplier = std::exp2(CompensationStops(state.ev100) - CompensationStops(incident) + incident - state.ev100);
    state.valid = true;
    return state;
}

// The metering chain: centre-weighted log luminance of the scene (filter pass
// 7, red the weighted log, green the weight), its 4x4 average (pass 8), the
// weighted histogram of each of its rows (pass 10, one texel per bin and row),
// the histogram of the level (pass 13, the rows summed), its trimmed mean
// (pass 11) and the adaptation (pass 9).
struct AdaptationLevel
{
    int width, height, pass;
};
inline constexpr AdaptationLevel kAdaptationLevelChain[] = {{256, 256, 7}, {64, 64, 8}, {64, 64, 10}, {64, 1, 13},
    {1, 1, 11}};
inline constexpr int kAdaptationHistogramBins = 64;
// Natural-log luminance range of the histogram's bins.
inline constexpr float kAdaptationHistogramMinLog = -8.0f;
inline constexpr float kAdaptationHistogramMaxLog = 4.0f;

inline int AdaptationHistogramBin(float logLuminance)
{
    const float scale = kAdaptationHistogramBins / (kAdaptationHistogramMaxLog - kAdaptationHistogramMinLog);
    return std::clamp(static_cast<int>(std::floor((logLuminance - kAdaptationHistogramMinLog) * scale)), 0,
        kAdaptationHistogramBins - 1);
}

// CPU mirror of filter passes 10 and 11: the weighted histogram of the
// samples; the mean of its bin centres over the weight between the low and
// high percentiles.
inline float TrimmedMeanLog(const float *samples, const float *weights, int count, float low, float high)
{
    float bins[kAdaptationHistogramBins] = {};
    float total = 0.0f;
    for(int i = 0; i < count; ++i)
    {
        bins[AdaptationHistogramBin(samples[i])] += weights[i];
        total += weights[i];
    }
    const float first = low * total, last = high * total;
    const float width = (kAdaptationHistogramMaxLog - kAdaptationHistogramMinLog) / kAdaptationHistogramBins;
    float cumulative = 0.0f, sum = 0.0f, kept = 0.0f;
    for(int bin = 0; bin < kAdaptationHistogramBins; ++bin)
    {
        const float take = std::clamp(cumulative + bins[bin], first, last) - std::clamp(cumulative, first, last);
        sum += take * (kAdaptationHistogramMinLog + (bin + 0.5f) * width);
        kept += take;
        cumulative += bins[bin];
    }
    return kept > 0.0f ? sum / kept : 0.0f;
}

inline constexpr unsigned int kMaxBloomLevels = 6;
// Smallest side of the coarsest bloom level.
inline constexpr int kMinBloomLevelSize = 8;
// Khronos PBR Neutral: compression starts at 0.8 - 0.04 and highlights
// desaturate toward white in proportion to the compressed excess.
inline constexpr float kToneCompressionStart = 0.8f - 0.04f;
inline constexpr float kToneDesaturation = 0.15f;

// Exact sRGB transfer functions (power segment above one); negative input is zero.
inline float LinearToSrgb(float value)
{
    value = std::max(value, 0.0f);
    return value <= 0.0031308f ? 12.92f * value : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
}

inline float SrgbToLinear(float value)
{
    value = std::max(value, 0.0f);
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

// Scene value of a display-referred color (clear colors, fog) in the linear target.
inline void DisplayToScene(const float display[4], float scene[4])
{
    for(unsigned int channel = 0; channel < 3; ++channel)
        scene[channel] = SrgbToLinear(display[channel]);
    scene[3] = display[3];
}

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

// AgX (Sobotka; the minimal fit of Wrensch): an inset of the primaries, a
// log2 encoding over [-12.47, 4.03] stops around middle grey 0.18, a sigmoid
// fitted by a polynomial and the outset back, displayed at gamma 2.2. Linear
// output in [0, 1]. Mirrors AgxToneMap in filter.frag.
inline void AgxToneMap(float rgb[3])
{
    constexpr float inset[3][3] = {{0.842479062253094f, 0.0784335999999992f, 0.0792237451477643f},
        {0.0423282422610123f, 0.878468636469772f, 0.0791661274605434f},
        {0.0423756549057051f, 0.0784336f, 0.879142973793104f}};
    constexpr float outset[3][3] = {{1.19687900512017f, -0.0980208811401368f, -0.0990297440797205f},
        {-0.0528968517574562f, 1.15190312990417f, -0.0989611768448433f},
        {-0.0529716355144438f, -0.0980434501171241f, 1.15107367264116f}};
    constexpr float minimumEv = -12.47393f, maximumEv = 4.026069f;
    float encoded[3];
    for(unsigned int row = 0; row < 3; ++row)
    {
        const float value = inset[row][0] * rgb[0] + inset[row][1] * rgb[1] + inset[row][2] * rgb[2];
        const float x = (std::clamp(std::log2(std::max(value, 1e-10f)), minimumEv, maximumEv) - minimumEv) /
            (maximumEv - minimumEv);
        const float x2 = x * x, x4 = x2 * x2;
        encoded[row] = 15.5f * x4 * x2 - 40.14f * x4 * x + 31.96f * x4 - 6.868f * x2 * x + 0.4298f * x2 +
            0.1191f * x - 0.00232f;
    }
    for(unsigned int row = 0; row < 3; ++row)
    {
        const float value = outset[row][0] * encoded[0] + outset[row][1] * encoded[1] + outset[row][2] * encoded[2];
        rgb[row] = std::pow(std::clamp(value, 0.0f, 1.0f), 2.2f);
    }
}

// CPU mirror of ToneMap in the filter shaders: exposure, then the Khronos PBR
// Neutral operator (toe when neutralToe is set) or AgX. Output is linear in
// [0, 1].
inline void ToneMapColor(float rgb[3], const HdrCompositionSettings &settings)
{
    for(unsigned int channel = 0; channel < 3; ++channel)
        rgb[channel] = std::isfinite(rgb[channel]) ? std::max(rgb[channel] * settings.exposure, 0.0f) : 0.0f;
    if(settings.toneMapper == ToneMapper::AgX)
    {
        AgxToneMap(rgb);
        return;
    }
    if(settings.neutralToe)
    {
        const float x = std::min(rgb[0], std::min(rgb[1], rgb[2]));
        const float offset = x < 0.08f ? x - 6.25f * x * x : 0.04f;
        for(unsigned int channel = 0; channel < 3; ++channel)
            rgb[channel] -= offset;
    }
    const float peak = std::max(rgb[0], std::max(rgb[1], rgb[2]));
    if(peak < kToneCompressionStart)
        return;
    const float d = 1.0f - kToneCompressionStart;
    const float compressed = 1.0f - d * d / (peak + d - kToneCompressionStart);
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

// Presented 8-bit color of one linear scene pixel before colour grading (bloom
// and eye adaptation excluded): tone map, then sRGB encoding.
inline void DisplayByteColor(const float source[4], const HdrCompositionSettings &settings, unsigned char output[4])
{
    float rgb[3] = {source[0], source[1], source[2]};
    ToneMapColor(rgb, settings);
    for(unsigned int channel = 0; channel < 3; ++channel)
        output[channel] = static_cast<unsigned char>(std::lround(std::clamp(LinearToSrgb(rgb[channel]), 0.0f, 1.0f) * 255.0f));
    const float alpha = std::isfinite(source[3]) ? std::clamp(source[3], 0.0f, 1.0f) : 0.0f;
    output[3] = static_cast<unsigned char>(std::lround(alpha * 255.0f));
}

// Presented 8-bit color of one scene pixel read back from the scene target (bloom
// and eye adaptation excluded). A linear HDR scene is tone mapped, encoded and
// graded when the settings grade; a scene drawn without composition already
// holds display color.
inline void PresentedSceneByteColor(const float source[4], bool linearScene, const HdrCompositionSettings &settings,
    const ColorGradingTable &grading, unsigned char output[4])
{
    if(!linearScene)
    {
        for(unsigned int channel = 0; channel < 4; ++channel)
        {
            const float value = std::isfinite(source[channel]) ? std::clamp(source[channel], 0.0f, 1.0f) : 0.0f;
            output[channel] = static_cast<unsigned char>(std::lround(value * 255.0f));
        }
        return;
    }
    float rgb[3] = {source[0], source[1], source[2]};
    ToneMapColor(rgb, settings);
    for(float &channel : rgb)
        channel = std::clamp(LinearToSrgb(channel), 0.0f, 1.0f);
    if(settings.colorGrading)
        ApplyColorGrading(rgb, grading);
    for(unsigned int channel = 0; channel < 3; ++channel)
        output[channel] = static_cast<unsigned char>(std::lround(std::clamp(rgb[channel], 0.0f, 1.0f) * 255.0f));
    const float alpha = std::isfinite(source[3]) ? std::clamp(source[3], 0.0f, 1.0f) : 0.0f;
    output[3] = static_cast<unsigned char>(std::lround(alpha * 255.0f));
}
}
