#pragma once

#include "RenderEvidence.h"
#include "render/backends/BackendTypes.h"
#include "render/bridge/GameRenderDevice.h"
#include <cmath>
#include <filesystem>

// Shared real-asset composition check. Each GPU host supplies its readback;
// decode, UI image copying, texture caching and blending are production code.
template<class ReadPixels>
void CheckItemImageAlpha(Priston::Render::ModernRenderBackend& backend,
    Priston::Render::ModernUiRenderer& ui, const char* directory, ReadPixels&& readPixels)
{
    using namespace Priston::Render;
    auto require = [](bool ok, const char* why) { if(!ok) throw std::runtime_error(why); };
    require(backend.Resize(128, 128), "Item alpha resize failed");
    ModernUiTextureCache textures;
    struct Cleanup { ModernUiTextureCache& cache; ~Cleanup() { cache.Clear(); } } cleanup{textures};
    for(const char* name : {"itda304", "itda303", "itda302", "itda301"})
    {
        const auto path = (std::filesystem::path(directory) / (std::string(name) + ".bmp")).string();
        DecodedImage reference;
        require(DecodeImageFile(path.c_str(), &reference, BmpAlphaMode::UiCoverage), "Item decode failed");
        require(reference.width == 66 && reference.height == 88, "Item dimensions changed");
        const auto* texture = textures.Load(backend.Device(), path.c_str());
        require(texture != nullptr, "Item cache upload failed");
        if(reference.hasAlpha)
            require(textures.LoadWithOpacity(backend.Device(), path.c_str(), "missing-mask.bmp"),
                "Embedded UI coverage did not take precedence over external mask");
        for(bool keyedCopy : {false, true})
        {
            auto expected = reference.rgba;
            if(keyedCopy)
            {
                UiImage source(0, 0, path.c_str()), copy(66, 88);
                require(copy.CopyAt(0, 0, &source, nullptr, true) == S_OK, "Item UI copy failed");
                UiImagePixels view{};
                require(copy.ReadPixels(&view) == S_OK, "Item CPU view failed");
                const auto key = std::string(name) + "-copy";
                texture = textures.CreateFromRgba(backend.Device(), key.c_str(),
                    static_cast<const unsigned char*>(view.pixels), 66, 88);
                require(texture != nullptr, "Item UI copy upload failed");
                if(!reference.hasAlpha)
                    for(std::size_t p = 0; p < expected.size(); p += 4)
                        if(!expected[p] && !expected[p+1] && !expected[p+2]) expected[p+3] = 0;
            }
            require(backend.BeginFrame(), "Item alpha frame failed");
            backend.Clear(0, 0, 0, 1);
            ui.Begin(backend.Context(), 128, 128);
            ui.SetBlendMode(UiBlendMode::Alpha);
            ui.SetAlphaRef(0);
            for(int y = 0; y < 128; y += 8) for(int x = 0; x < 128; x += 8)
            {
                const unsigned shade = ((x/8+y/8) % 2) ? 56 : 88;
                ui.DrawQuad({float(x), float(y), 8, 8}, 0,0,1,1,
                    0xff000000u | shade | (shade << 8) | (shade << 16), nullptr);
            }
            ui.DrawQuad({0,0,66,88}, 0,0,1,1, 0xffffffffu, texture);
            ui.End(backend.Context());
            const auto pixels = readPixels();
            require(pixels.size() == 128*128*4, "Item readback size");
            for(int y = 0; y < 88; ++y) for(int x = 0; x < 66; ++x)
            {
                const auto* input = expected.data() + (y*66+x)*4;
#ifdef PRISTON_RENDER_OPENGL
                const int row = 127-y;
#else
                const int row = y;
#endif
                const auto* output = pixels.data() + (row*128+x)*4;
                const int shade = ((x/8+y/8) % 2) ? 56 : 88;
                for(int c = 0; c < 3; ++c)
                {
                    const int blended = (input[c]*input[3] + shade*(255-input[3]) + 127)/255;
                    require(std::abs(int(output[c])-blended) <= 2,
                        "Item alpha composition differs from authored coverage");
                }
            }
            SaveRenderEvidence(pixels, 128, 128, std::string(name) + (keyedCopy ? "-ui" : "-cache"));
        }
    }
}
