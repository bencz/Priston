#pragma once

#include "render/scene/ProjectedPrimitive.h"
#include <array>
#include <cmath>
#include <stdexcept>

// Same inputs and reference pixels exercise the real HLSL and GLSL programs.
// RGB readback is portable even when the platform window has no alpha channel;
// alpha multiplication is checked through the discard boundary instead.
template<class Fixture>
void CheckProjectedMaterials(Fixture& fixture)
{
    using namespace Priston::Render;
    std::array<ProjectedPrimitiveVertex, 3> vertices{};
    vertices[1].position[0] = float(fixture.width * 2);
    vertices[2].position[1] = float(fixture.height * 2);
    for(auto& vertex : vertices)
    {
        vertex.position[2] = 0.5f;
        vertex.rhw = 1;
        vertex.diffuse = 0xc8c08040; // RGBA bytes: 64,128,192,200
    }
    std::array<std::array<unsigned char, 4>, 8> colors{};
    for(auto& color : colors) color = {128, 192, 64, 128};
    ProjectedPrimitiveState state{};
    state.cullMode = CullMode::None;
    state.textureStages[0].enabled = true;
    const auto check = [&](std::array<float, 3> expected, float alphaRef = 0.0f)
    {
        fixture.DrawProjected(vertices, state, colors, alphaRef);
        const auto pixels = fixture.Pixels();
        // Away from the diagonal/top-left rasterization edge on both APIs.
        const auto offset = std::size_t((fixture.height / 3) * fixture.width + fixture.width / 3) * 4;
        for(unsigned channel = 0; channel < 3; ++channel)
            if(std::abs(float(pixels[offset + channel]) - expected[channel]) > 2.0f)
                throw std::runtime_error("projected material reference pixel mismatch");
    };
    const float r = 64 * 128 / 255.0f, g = 128 * 192 / 255.0f, b = 192 * 64 / 255.0f;
    // Independent authored equations, including saturation at each layer.
    const std::array<std::array<float, 3>, 9> expected{{
        {r, g, b}, {128,192,64}, {64,128,192}, {r*2,g*2,b*2},
        {r*4,255,b*4}, {192,255,255}, {64.5f,192.5f,128.5f},
        {129,255,255}, {64,64,0}}};
    for(unsigned operation = 0; operation < expected.size(); ++operation)
    {
        state.textureStages[0].colorOperation = static_cast<TextureOperation>(operation);
        check(expected[operation]);
    }
    state.textureStages[0].colorOperation = TextureOperation::Modulate;
    check({0,0,0}, 0.40f); // 200/255 * 128/255 < .40
    check({r,g,b}, 0.39f);
    state.textureStages[1].enabled = true;
    state.textureStages[1].colorOperation = TextureOperation::Add;
    colors[1] = {16,32,48,128};
    check({r+16,g+32,b+48}, 0.19f);
    check({0,0,0}, 0.20f); // alpha multiplies on SelectCurrent/Add too
    state.textureStages[1].enabled = false;
    state.outline = true;
    state.outlineColor[0] = 0.5f; state.outlineColor[1] = 0.25f; state.outlineColor[2] = 1;
    check({32,32,192}); // RGB ignores the texture; its alpha still masks
    check({0,0,0}, 0.40f);
    state.outline = false;
    for(auto& vertex : vertices)
    {
        vertex.specular = 0x00100804;
        vertex.fogColor = 0xff204080;
        vertex.fogAmount = 0.25f;
    }
    check({(r+4)*.75f+128*.25f, (g+8)*.75f+64*.25f, (b+16)*.75f+32*.25f});
}
