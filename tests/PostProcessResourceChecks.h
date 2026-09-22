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
    filter.Shutdown();
    require(filter.OptionalTargetTexels() == 0, "post shutdown retained optional resources");
}
