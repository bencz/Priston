#pragma once

#include "render/backends/BackendTypes.h"
#include <array>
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
    frame({1,0,0,1}, {255,0,0});
    require(filter.OptionalTargetTexels() == 0, "disabled filters allocated history or glow");
    settings.brightContrast = true; settings.brightContrastAlpha = 0.7f;
    frame({1,0,0,1}, {255,0,0});
    const auto glow = std::uint64_t(std::max(1, fixture.width / 4)) * std::max(1, fixture.height / 4);
    require(filter.OptionalTargetTexels() == glow, "glow-only allocated temporal history");
    settings.brightContrast = false; settings.motionBlur = true; settings.motionAlpha = 0.5f;
    frame({0,1,0,1}, {0,255,0});
    const auto both = glow + std::uint64_t(fixture.width) * fixture.height * 2;
    require(filter.OptionalTargetTexels() == both, "first motion frame did not create ping-pong history");
    frame({0,0,1,1}, {0,128,128});
    settings.motionBlur = false;
    frame({1,0,0,1}, {255,0,0});
    require(filter.OptionalTargetTexels() == both, "temporary effect disable discarded reusable allocations");
    settings.motionBlur = true;
    frame({1,0,0,1}, {255,0,0}); // Re-enable cannot blend with stale green/blue history.
    // The half-float scene keeps overbright color and composition blooms its excess
    // (0.6 * (1, 0.5, 0.25) on a uniform scene). The legacy preset then clips each
    // channel; the physically based one compresses along the hue instead.
    settings = {};
    filter.SetSettings(settings);
    const std::array<float, 4> overbright{2.0f, 1.0f, 0.5f, 1.0f};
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
    const auto legacy = hdrFrame(HdrCompositionSettings{});
    require(legacy[0] >= 254 && legacy[1] >= 254 && legacy[2] >= 150 && legacy[2] <= 182,
        "overbright legacy scene did not clip per channel over its bloom");
    const auto physical = hdrFrame(PhysicallyBasedHdrComposition());
    require(physical[0] >= 240 && physical[1] >= 135 && physical[1] <= 165 &&
        physical[2] >= 85 && physical[2] <= 115, "overbright physically based scene lost hue-preserving composition");
    // Eye adaptation briefly compensates a sudden brightness change, then the
    // long average follows and a steady scene returns to exposure one.
    auto adaptive = PhysicallyBasedHdrComposition();
    adaptive.bloomIntensity = 0.0f;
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
    // The previous overbright frames are remembered; let both averages settle.
    for(int frame = 0; frame < 200; ++frame) uniformFrame(0.2f, 1.0f);
    require(std::abs(uniformFrame(0.2f, 1.0f / 30) - 51) <= 2, "a steady scene was not composed at exposure one");
    int flash = 0;
    for(int frame = 0; frame < 30; ++frame) flash = uniformFrame(0.6f, 1.0f / 30);
    require(std::abs(flash - int(0.6f * adaptive.adaptationMinimum * 255 + 0.5f)) <= 3,
        "a sudden bright scene was not compensated down to the minimum exposure");
    int settled = 0;
    for(int frame = 0; frame < 200; ++frame) settled = uniformFrame(0.6f, 1.0f);
    require(std::abs(settled - 153) <= 2, "the adapted exposure did not return to one");
    filter.SetFrameSeconds(0.0f);
    filter.SetHdrSettings(HdrCompositionSettings{});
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
