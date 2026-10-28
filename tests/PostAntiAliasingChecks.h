#pragma once

#include "render/backends/BackendTypes.h"
#include "render/shared/EnvironmentProbe.h"
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <vector>

// FXAA and SMAA of the composition: a shallow staircase edge between black and
// grey must gain intermediate values along it, pixels away from it must keep
// the unfiltered composition exactly, an overlay drawn after the world must
// show unfiltered, and the UI drawn after the composition must land on it.
template<class Fixture>
void CheckPostAntiAliasing(Fixture& fixture)
{
    using namespace Priston::Render;
    const auto require = [](bool condition, const char* message)
    { if(!condition) throw std::runtime_error(message); };
    const int width = fixture.width, height = fixture.height;
    // The edge's height at column x; pixels below it are grey.
    const auto edge = [&](int x) { return 0.3 * x + height * 0.25; };
    const auto image = [&](const char* name, auto texel)
    {
        Vulkan::ImageDesc desc;
        desc.format = VK_FORMAT_R16G16B16A16_SFLOAT;
        desc.width = static_cast<std::uint32_t>(width);
        desc.height = static_cast<std::uint32_t>(height);
        desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        auto created = fixture.backend.Device()->CreateImage(desc, name);
        require(created != nullptr, "anti-aliasing source allocation failed");
        std::vector<std::uint16_t> halves(std::size_t(width) * height * 4);
        for(int y = 0; y < height; ++y)
            for(int x = 0; x < width; ++x)
            {
                float rgba[4] = {};
                texel(x, y, rgba);
                for(int c = 0; c < 4; ++c)
                    halves[(std::size_t(y) * width + x) * 4 + c] = FloatToHalf(rgba[c]);
            }
        Vulkan::Context& context = *fixture.backend.Context();
        context.UploadImage(*created, 0, 0, halves.data(), halves.size() * sizeof(std::uint16_t));
        context.TransitionForSampling(*created);
        return created;
    };
    const auto scene = image("anti-aliasing scene", [&](int x, int y, float* rgba) {
        const float value = y > edge(x) ? 0.5f : 0.0f;
        rgba[0] = rgba[1] = rgba[2] = value;
        rgba[3] = 1.0f;
    });
    const int overlayX = width - 24, overlayY = 4, overlaySize = 12;
    const auto inOverlay = [&](int x, int y)
    { return x >= overlayX && x < overlayX + overlaySize && y >= overlayY && y < overlayY + overlaySize; };
    const auto overlay = image("anti-aliasing overlay", [&](int x, int y, float* rgba) {
        if(!inOverlay(x, y))
            return;
        rgba[0] = 0.8f;
        rgba[1] = 0.1f;
        rgba[2] = 0.1f;
        rgba[3] = 1.0f;
    });

    ModernFilterEffect filter;
    require(filter.Initialize(fixture.backend.Device(), 1), "anti-aliasing filter initialization failed");
    ModernUiRenderer ui;
    require(ui.Initialize(fixture.backend.Device()), "anti-aliasing UI initialization failed");
    const int uiX = 4, uiY = height - 12, uiSize = 8;
    HdrCompositionSettings hdr;
    hdr.bloomIntensity = hdr.lensScatter = hdr.outputDither = 0.0f;
    filter.SetHdrSettings(hdr);
    const float black[4] = {0, 0, 0, 1};
    const auto compose = [&](PostAntiAliasing mode)
    {
        filter.SetPostAntiAliasing(mode);
        require(filter.BeginScene(fixture.backend.Device(), fixture.backend.Context(), width, height, black),
            "anti-aliasing scene allocation failed");
        filter.Apply(fixture.backend.Context(), fixture.backend.BackBufferView(), width, height, scene.get(),
            overlay.get());
        ui.Begin(fixture.backend.Context(), width, height);
        ui.DrawQuad(UiRect{float(uiX), float(uiY), float(uiSize), float(uiSize)}, 0, 0, 1, 1, 0xFFFFFFFFu, nullptr);
        ui.End(fixture.backend.Context());
        return fixture.Pixels();
    };
    const auto plain = compose(PostAntiAliasing::Off);
    const auto at = [&](const std::vector<unsigned char>& pixels, int x, int y)
    { return int(pixels[(std::size_t(y) * width + x) * 4 + 1]); };
    const int low = at(plain, 0, 0), high = at(plain, 0, height - 1);
    require(high - low > 100, "the anti-aliasing scene has no contrast");
    // Edge columns holding a value between the two sides.
    const auto blendedColumns = [&](const std::vector<unsigned char>& pixels)
    {
        int columns = 0;
        for(int x = 4; x < overlayX - 4; ++x)
            for(int y = 0; y < height; ++y)
                if(at(pixels, x, y) > low + 3 && at(pixels, x, y) < high - 3)
                {
                    ++columns;
                    break;
                }
        return columns;
    };
    const int edgeColumns = overlayX - 8;
    require(blendedColumns(plain) == 0, "the unfiltered staircase is not aliased");
    for(const auto mode : {PostAntiAliasing::Fxaa, PostAntiAliasing::Smaa})
    {
        const auto filtered = compose(mode);
        for(int y = 0; y < height; ++y)
            for(int x = 0; x < width; ++x)
                if(std::abs(y - edge(x)) > 3.0)
                    for(int c = 0; c < 4; ++c)
                        require(filtered[(std::size_t(y) * width + x) * 4 + c] ==
                            plain[(std::size_t(y) * width + x) * 4 + c], "anti-aliasing changed a pixel away from edges");
        require(blendedColumns(filtered) * 10 >= edgeColumns * 9, mode == PostAntiAliasing::Fxaa ?
            "FXAA left the staircase edge aliased" : "SMAA left the staircase edge aliased");
        for(int y = overlayY; y < overlayY + overlaySize; ++y)
            for(int x = overlayX; x < overlayX + overlaySize; ++x)
                for(int c = 0; c < 4; ++c)
                    require(filtered[(std::size_t(y) * width + x) * 4 + c] ==
                        plain[(std::size_t(y) * width + x) * 4 + c], "anti-aliasing filtered an overlay");
        for(int y = uiY; y < uiY + uiSize; ++y)
            for(int x = uiX; x < uiX + uiSize; ++x)
                require(at(filtered, x, y) == 255, "the UI drawn after anti-aliasing is missing");
    }
    for(int y = uiY; y < uiY + uiSize; ++y)
        for(int x = uiX; x < uiX + uiSize; ++x)
            require(at(plain, x, y) == 255, "the UI drawn after the composition is missing");
    ui.Shutdown();
    filter.Shutdown();
}
