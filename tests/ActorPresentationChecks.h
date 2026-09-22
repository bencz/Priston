#pragma once

#include <cmath>
#include <stdexcept>
#include <string>
#include "render/shared/WorldMaterialStages.h"
#include "RenderEvidence.h"

// Both GPU fixtures exercise the same production static/skinned shader contract.
template<class Fixture>
void CheckActorOutline(Fixture& fixture)
{
    const auto saved = fixture.constants;
    fixture.Alpha(0);
    fixture.SmoothReceiver(false);
    fixture.Plane(0, 0, 0.8f, 0, false);
    fixture.constants.environmentAmbient[3] = 0;
    fixture.constants.shadowParameters[0] = 0;
    fixture.constants.actorOutlineOffset[0] = 0.25f;
    fixture.constants.actorOutlineOffset[2] = 0.125f;
    fixture.constants.actorOutlineOffset[3] = 1;
    fixture.constants.actorOutlineColor[0] = 0.2f;
    fixture.constants.actorOutlineColor[1] = 0.4f;
    fixture.constants.actorOutlineColor[2] = 0.6f;
    for(bool skinned : {false, true})
    for(unsigned alpha : {0u, 1u})
    {
        fixture.Alpha(alpha);
        if(skinned) fixture.DrawSmoothSkinned(); else fixture.Draw();
        const auto pixels = fixture.Pixels();
        SaveRenderEvidence(pixels, fixture.width, fixture.height,
            "outline-skin" + std::to_string(skinned) + "-cutout" + std::to_string(alpha));
        unsigned solid = 0, holes = 0;
        for(int y = fixture.height / 4; y < fixture.height * 3 / 4; ++y)
        {
            if(pixels[(y * fixture.width + fixture.width / 16) * 4] != 0)
                throw std::runtime_error("Outline did not retain its screen-pixel displacement");
            for(int x = fixture.width / 4; x < fixture.width * 3 / 4; ++x)
            {
                const auto index = (y * fixture.width + x) * 4;
                if(pixels[index] == 0) { ++holes; continue; }
                ++solid;
                for(int c = 0; c < 3; ++c)
                    if(std::abs(int(pixels[index+c]) - (c+1) * 51) > 1)
                        throw std::runtime_error("Outline RGB differs from captured tint times vertex diffuse");
            }
        }
        if(!solid || (alpha && !holes) || (!alpha && holes))
            throw std::runtime_error("Outline lost base opacity or clipped valid geometry: skinned=" +
                std::to_string(skinned) + " alpha=" + std::to_string(alpha) + " solid=" +
                std::to_string(solid) + " holes=" + std::to_string(holes));
    }
    fixture.constants = saved;
    fixture.Alpha(0);
}

template<class Fixture>
void CheckActorEquipmentOverlay(Fixture& fixture)
{
    using namespace Priston::Render;
    const auto saved = fixture.constants;
    const auto savedBatch = fixture.batches[0];
    const auto savedTextures = fixture.textures[0];
    const auto check = [](bool value, const char* text) { if(!value) throw std::runtime_error(text); };
    fixture.SmoothReceiver(false);
    fixture.constants.environmentAmbient[3] = 0;
    fixture.constants.shadowParameters[0] = 0;
    fixture.constants.pointLightParameters[0] = 0;
    fixture.constants.alphaRef = 0.2f;
    const unsigned char colors[]{24,48,16,128, 80,32,64,128,
                                 24,48,16,128, 80,32,64,128};
    fixture.ColorPixels(colors, 2);
    for(bool skinned : {false, true})
    {
        const auto draw = [&] { if(skinned) fixture.DrawSmoothSkinned(); else fixture.Draw(); };
        fixture.batches[0] = savedBatch;
        draw();
        const auto base = fixture.Pixels();
        SaveRenderEvidence(base, fixture.width, fixture.height, "equipment-base-skin" + std::to_string(skinned));
        const float scroll[2]{};
        ConfigureEquipmentOverlay(fixture.batches[0], scroll, true);
        fixture.textures[0].stages[1] = fixture.textures[0].stages[0];
        draw();
        const auto overlay = fixture.Pixels();
        SaveRenderEvidence(overlay, fixture.width, fixture.height, "equipment-overlay-skin" + std::to_string(skinned));
        for(std::size_t i = 0; i < base.size(); i += 4)
            for(int c = 0; c < 3; ++c)
                check(std::abs(int(overlay[i+c]) - 2 * int(base[i+c])) <= 2,
                    "Equipment overlay lost additive RGB or UV0 fallback");
        fixture.batches[0].geometry.hasSecondaryUv = true;
        draw();
        check(fixture.Pixels() != overlay, "Equipment overlay ignored authored UV1");
        fixture.batches[0].geometry.hasSecondaryUv = false;
        fixture.batches[0].uvOffset[1][0] = 0.5f;
        draw();
        check(fixture.Pixels() != overlay, "Equipment overlay did not scroll independently");
        fixture.constants.alphaRef = 0.3f;
        draw();
        const auto clipped = fixture.Pixels();
        for(std::size_t i = 0; i < clipped.size(); i += 4)
            check(clipped[i] == 0 && clipped[i+1] == 0 && clipped[i+2] == 0,
                "Equipment overlay did not multiply base and overlay alpha");
        fixture.constants.alphaRef = 0.2f;
    }
    fixture.constants = saved;
    fixture.batches[0] = savedBatch;
    fixture.textures[0] = savedTextures;
    fixture.Alpha(0);
}
