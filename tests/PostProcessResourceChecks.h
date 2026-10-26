#pragma once

#include "render/backends/BackendTypes.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include <cmath>
#include <stdexcept>

template<class Fixture>
void CheckPostProcessResources(Fixture& fixture)
{
    using namespace Priston::Render;
    const auto require = [](bool condition, const char* message)
    { if(!condition) throw std::runtime_error(message); };
    ModernFilterEffect filter;
    require(filter.Initialize(fixture.backend.Device()), "post resources initialization failed");
    require(filter.OptionalTargetTexels() == 0, "post initialization eagerly allocated optional targets");
    FilterEffectSettings settings{};
    // Presented bytes of a linear scene color under the classic preset (no bloom
    // below the threshold): PBR Neutral, then sRGB encoding.
    const auto present = [](std::array<float, 3> linear)
    {
        float rgb[3] = {linear[0], linear[1], linear[2]};
        ToneMapColor(rgb, HdrCompositionSettings{});
        std::array<int, 3> bytes{};
        for(unsigned int c = 0; c < 3; ++c)
            bytes[c] = int(std::lround(std::clamp(LinearToSrgb(rgb[c]), 0.0f, 1.0f) * 255.0f));
        return bytes;
    };
    const auto frame = [&](std::array<float, 4> color, std::array<int, 3> expected)
    {
        filter.SetSettings(settings);
        require(filter.BeginScene(fixture.backend.Device(), fixture.backend.Context(),
            fixture.width, fixture.height, color.data()), "post scene allocation failed");
        filter.Apply(fixture.backend.Context(), fixture.backend.BackBufferView(), fixture.width, fixture.height);
        const auto pixels = fixture.Pixels();
        const auto offset = std::size_t((fixture.height / 2) * fixture.width + fixture.width / 2) * 4;
        for(unsigned c = 0; c < 3; ++c)
            require(std::abs(int(pixels[offset + c]) - expected[c]) <= 2, "post history/composition reference mismatch");
    };
    frame({1,0,0,1}, present({1,0,0}));
    require(filter.OptionalTargetTexels() == 0, "disabled filters allocated history or glow");
    settings.brightContrast = true; settings.brightContrastAlpha = 0.7f;
    frame({1,0,0,1}, present({1,0,0}));
    const auto glow = std::uint64_t(std::max(1, fixture.width / 4)) * std::max(1, fixture.height / 4);
    require(filter.OptionalTargetTexels() == glow, "glow-only allocated temporal history");
    settings.brightContrast = false; settings.motionBlur = true; settings.motionAlpha = 0.5f;
    frame({0,1,0,1}, present({0,1,0}));
    const auto both = glow + std::uint64_t(fixture.width) * fixture.height * 2;
    require(filter.OptionalTargetTexels() == both, "first motion frame did not create ping-pong history");
    // Motion accumulation blends linear light: half of the green history.
    frame({0,0,1,1}, present({0,0.5f,0.5f}));
    settings.motionBlur = false;
    frame({1,0,0,1}, present({1,0,0}));
    require(filter.OptionalTargetTexels() == both, "temporary effect disable discarded reusable allocations");
    settings.motionBlur = true;
    frame({1,0,0,1}, present({1,0,0})); // Re-enable cannot blend with stale green/blue history.
    // The clear color is display-referred and the scene stores it as linear light.
    // On a uniform scene every bloom level holds the prefiltered excess over the
    // threshold, so composition adds bloomIntensity times that excess before the
    // PBR Neutral operator and sRGB encoding (the CPU mirror computes both).
    settings = {};
    filter.SetSettings(settings);
    const auto expectedByte = [](float exposure, float bloomIntensity, float threshold,
        const HdrCompositionSettings &hdr, unsigned int channel, const std::array<float, 4> &color)
    {
        float linear[3] = {SrgbToLinear(color[0]) * exposure, SrgbToLinear(color[1]) * exposure,
            SrgbToLinear(color[2]) * exposure};
        const float peak = std::max(linear[0], std::max(linear[1], linear[2]));
        const float excess = peak > threshold ? (peak - threshold) / peak : 0.0f;
        float rgb[3];
        for(unsigned int c = 0; c < 3; ++c)
            rgb[c] = linear[c] + bloomIntensity * linear[c] * excess;
        ToneMapColor(rgb, hdr);
        return int(std::lround(std::clamp(LinearToSrgb(rgb[channel]), 0.0f, 1.0f) * 255.0f));
    };
    const std::array<float, 4> overbright{1.6f, 1.0f, 0.5f, 1.0f};
    const auto hdrFrame = [&](const HdrCompositionSettings &hdr)
    {
        filter.SetHdrSettings(hdr);
        require(filter.BeginScene(fixture.backend.Device(), fixture.backend.Context(),
            fixture.width, fixture.height, overbright.data()), "post HDR scene allocation failed");
        filter.Apply(fixture.backend.Context(), fixture.backend.BackBufferView(), fixture.width, fixture.height);
        const auto pixels = fixture.Pixels();
        const auto center = std::size_t((fixture.height / 2) * fixture.width + fixture.width / 2) * 4;
        return std::array<int, 3>{pixels[center], pixels[center + 1], pixels[center + 2]};
    };
    for(const auto &hdr : {HdrCompositionSettings{}, PhysicallyBasedHdrComposition()})
    {
        const auto steady = hdr;
        const auto pixel = hdrFrame(steady);
        for(unsigned int channel = 0; channel < 3; ++channel)
            require(std::abs(pixel[channel] - expectedByte(1.0f, steady.bloomIntensity, steady.bloomThreshold,
                steady, channel, overbright)) <= 3, "overbright scene differs from bloom, PBR Neutral and sRGB encoding");
        require(pixel[0] < 255 && pixel[0] > pixel[1] && pixel[1] > pixel[2],
            "overbright scene clipped or lost its hue");
    }
    // Automatic exposure: a night scene (incident EV100 3, the image alone
    // meters) is composed at the multiplier of the CPU mirror; a sudden
    // brighter scene shows brighter until the exposure adapts to it.
    auto adaptive = HdrCompositionSettings{};
    adaptive.bloomIntensity = 0.0f;
    adaptive.autoExposure = true;
    adaptive.incidentEv100 = 3.0f;
    adaptive.sceneExposure = Priston::Presentation::Photometry::ExposureAt(3.0f) *
        std::exp2(Priston::Presentation::Photometry::CompensationStops(3.0f));
    const auto uniformFrame = [&](float value, float seconds)
    {
        filter.SetHdrSettings(adaptive);
        filter.SetFrameSeconds(seconds);
        const std::array<float, 4> color{value, value, value, 1.0f};
        require(filter.BeginScene(fixture.backend.Device(), fixture.backend.Context(),
            fixture.width, fixture.height, color.data()), "post adaptation scene allocation failed");
        filter.Apply(fixture.backend.Context(), fixture.backend.BackBufferView(), fixture.width, fixture.height);
        const auto pixels = fixture.Pixels();
        return int(pixels[std::size_t((fixture.height / 2) * fixture.width + fixture.width / 2) * 4]);
    };
    // The clear colour is display-referred: the scene holds its linear light.
    const auto settledMultiplier = [&](float value)
    {
        const float sample = std::log(SrgbToLinear(value)), weight = 1.0f;
        return AdvanceAutoExposure({}, TrimmedMeanLog(&sample, &weight, 1, kMeterLowPercentile, kMeterHighPercentile),
            adaptive, 0.0f).multiplier;
    };
    const auto uniformByte = [&](float value, float exposure)
    {
        return expectedByte(exposure, 0.0f, adaptive.bloomThreshold, adaptive, 0, {value, value, value, 1.0f});
    };
    int steadyByte = 0;
    for(int frame = 0; frame < 200; ++frame) steadyByte = uniformFrame(0.05f, 1.0f);
    require(std::abs(steadyByte - uniformByte(0.05f, settledMultiplier(0.05f))) <= 2,
        "a steady night scene was not composed at its metered exposure");
    const int flash = uniformFrame(0.2f, 1.0f / 30);
    int settled = 0;
    for(int frame = 0; frame < 200; ++frame) settled = uniformFrame(0.2f, 1.0f);
    require(std::abs(settled - uniformByte(0.2f, settledMultiplier(0.2f))) <= 2 && flash > settled + 10,
        "a sudden bright scene was not shown brighter and then adapted to");
    filter.SetFrameSeconds(0.0f);
    filter.SetHdrSettings(HdrCompositionSettings{});
    // Colour grading looks the encoded image up in the table: a 16-texel strip
    // that inverts red, compared with the CPU mirror.
    {
        constexpr int size = 16;
        std::vector<std::uint8_t> strip(std::size_t(size) * size * size * 4);
        for(int blue = 0; blue < size; ++blue)
            for(int green = 0; green < size; ++green)
                for(int red = 0; red < size; ++red)
                {
                    auto *pixel = strip.data() + (std::size_t(green) * size * size + blue * size + red) * 4;
                    pixel[0] = std::uint8_t(std::lround(255.0 * (size - 1 - red) / (size - 1)));
                    pixel[1] = std::uint8_t(std::lround(255.0 * green / (size - 1)));
                    pixel[2] = std::uint8_t(std::lround(255.0 * blue / (size - 1)));
                    pixel[3] = 255;
                }
        ColorGradingTable table;
        require(ColorGradingFromStrip(strip.data(), size * size, size, &table), "grading strip was rejected");
        filter.SetColorGrading(fixture.backend.Device(), table);
        auto graded = filter.HdrSettings();
        graded.colorGrading = true;
        filter.SetHdrSettings(graded);
        settings = {};
        const std::array<float, 4> display{0.25f, 0.5f, 0.75f, 1.0f};
        const auto encoded = present({SrgbToLinear(display[0]), SrgbToLinear(display[1]), SrgbToLinear(display[2])});
        float rgb[3] = {encoded[0] / 255.0f, encoded[1] / 255.0f, encoded[2] / 255.0f};
        ApplyColorGrading(rgb, table);
        frame(display, {int(std::lround(rgb[0] * 255)), int(std::lround(rgb[1] * 255)), int(std::lround(rgb[2] * 255))});
        graded.colorGrading = false;
        filter.SetHdrSettings(graded);
        frame(display, encoded);
        graded.colorGrading = true;
        filter.SetHdrSettings(graded);
        filter.SetColorGrading(fixture.backend.Device(), ColorGradingTable{});
        frame(display, encoded);
        filter.SetHdrSettings(HdrCompositionSettings{});
    }
    require(filter.BloomTargetTexels() > 0, "bloom chain was not allocated");
    // A memory-driven cap reallocates the scene at its next frame; lifting it restores the limit.
    const auto limited = filter.SampleCount();
    filter.SetSampleCap(1);
    require(filter.BeginScene(fixture.backend.Device(), fixture.backend.Context(),
        fixture.width, fixture.height, overbright.data()) && filter.SampleCount() == 1,
        "post scene ignored the sample cap");
    filter.SetSampleCap(filter.SampleLimit());
    require(filter.BeginScene(fixture.backend.Device(), fixture.backend.Context(),
        fixture.width, fixture.height, overbright.data()) && filter.SampleCount() == limited,
        "post scene did not restore multisampling after the cap was lifted");
    filter.Shutdown();
    require(filter.OptionalTargetTexels() == 0 && filter.BloomTargetTexels() == 0,
        "post shutdown retained optional resources");
}
