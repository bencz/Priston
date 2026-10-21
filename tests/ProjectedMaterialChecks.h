#pragma once

#include "render/scene/ProjectedPrimitive.h"
#include <array>
#include <cmath>
#include <stdexcept>
#include <cstdio>
#include "RenderEvidence.h"
#include "assets/textures/ImageDecode.h"
#include "presentation/environment/StageLighting.h"
#include "render/shared/VisibilityQueries.h"

// Client asset directory holding image/glow01.bmp and glow02.bmp, given by
// "--lamp-assets <directory>".
inline std::string& LampAssetDirectory()
{
    static std::string directory;
    return directory;
}

template<class Fixture>
void CheckLampGlowTextures(Fixture& fixture)
{
    using namespace Priston::Render;
    using namespace Priston::Presentation;
    const std::string& assets = LampAssetDirectory();
    if(assets.empty()) return;
    DecodedImage oldHalo, smooth;
    if(!DecodeImageFile((std::string(assets) + "/image/glow01.bmp").c_str(), &oldHalo) ||
        !DecodeImageFile((std::string(assets) + "/image/glow02.bmp").c_str(), &smooth) ||
        oldHalo.width != oldHalo.height || smooth.width != smooth.height)
        throw std::runtime_error("lamp fixture textures missing or nonsquare");
    const auto tint = LampGlowTint(116,108,79);
    const auto render = [&](bool old, float visibility)
    {
        std::array<ProjectedPrimitiveVertex, 3> background{};
        background[1].position[0] = float(fixture.width * 2);
        background[2].position[1] = float(fixture.height * 2);
        for(auto& v : background) { v.diffuse = 0xff383028; v.rhw = 1; v.position[2] = .5f; }
        std::array<std::array<unsigned char,4>,8> colors{};
        ProjectedPrimitiveState state{}; state.cullMode = CullMode::None;
        fixture.DrawProjected(background, state, colors, 0);
        state.textureStages[0].enabled = true;
        state.textureStages[0].sampling = UiSamplingMode::Linear;
        state.textureStages[0].addressU = state.textureStages[0].addressV = UiAddressMode::Clamp;
        const auto glow = ResolveLampGlow(visibility, .9f);
        for(int layer = 0; layer < 2; ++layer)
        {
            const float amplitude = old ? 1 : (layer ? glow.coreAmplitude : glow.haloAmplitude);
            const float size = old ? (layer ? 24.0f : 80.0f) : float(layer ? kLampCoreSize : kLampHaloSize);
            std::uint32_t color = 0xff000000;
            const auto intensity = std::lround(amplitude * 255);
            for(int channel = 0; channel < 3; ++channel)
                color |= std::uint32_t(std::lround(intensity * (old ? 1 : tint[channel]))) << (channel * 8);
            const float corners[6][2] = {{0,0},{1,0},{0,1},{1,0},{1,1},{0,1}};
            std::array<ProjectedPrimitiveVertex,6> vertices{};
            for(int i = 0; i < 6; ++i)
            {
                auto& v = vertices[i];
                v.position[0] = fixture.width*.5f + (corners[i][0]-.5f)*size;
                v.position[1] = fixture.height*.5f + (corners[i][1]-.5f)*size;
                v.position[2] = .001f; v.rhw = 1.0f/400;
                v.diffuse = color;
                v.uv[0][0] = corners[i][0]; v.uv[0][1] = corners[i][1];
            }
            fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::Read,
                false, old && !layer ? &oldHalo : &smooth);
        }
        return fixture.Pixels();
    };
    const auto old = render(true, 1), full = render(false, 1), quarter = render(false, .25f), hidden = render(false, 0);
    const auto center = std::size_t((fixture.height / 2) * fixture.width + fixture.width / 2) * 4;
    SaveRenderEvidence(old, fixture.width, fixture.height, "lamp-authored-old-white-flare");
    SaveRenderEvidence(full, fixture.width, fixture.height, "lamp-authored-soft-warm");
    SaveRenderEvidence(quarter, fixture.width, fixture.height, "lamp-authored-quarter-visible");
    SaveRenderEvidence(hidden, fixture.width, fixture.height, "lamp-authored-hidden");
    // Source legibility matters as well as the upper exposure bound. These
    // pixel checks use the actual shipped texture and both production shaders.
    const float luminance = full[center]*.2126f + full[center+1]*.7152f + full[center+2]*.0722f;
    const float backgroundLuminance = hidden[center]*.2126f + hidden[center+1]*.7152f + hidden[center+2]*.0722f;
    if(luminance - backgroundLuminance < 85)
        throw std::runtime_error("visible lamp source lacks luminance contrast against its night background");
    for(int channel = 0; channel < 3; ++channel)
    {
        if(full[center+channel] >= 220 || full[center+channel] <= hidden[center+channel])
            throw std::runtime_error("lamp soft glow is clipped or absent");
        if(std::abs((quarter[center+channel]-hidden[center+channel])*4 -
            (full[center+channel]-hidden[center+channel])) > 5)
            throw std::runtime_error("lamp shader/blend lost the visibility fade");
    }
    // A brighter source must not turn the entire halo into a larger white ball.
    // Outside the 24-pixel core, only the restrained 56-pixel halo contributes.
    for(int distance : {16, 24})
    {
        const auto offset = center + distance * 4;
        for(int channel = 0; channel < 3; ++channel)
            if(full[offset+channel] - hidden[offset+channel] > 12)
                throw std::runtime_error("source exposure expanded into an overbright halo");
    }
    std::printf("Lamp asset GPU center RGB: old %u,%u,%u; soft %u,%u,%u; quarter %u,%u,%u; hidden %u,%u,%u.\n",
        old[center],old[center+1],old[center+2],full[center],full[center+1],full[center+2],
        quarter[center],quarter[center+1],quarter[center+2],hidden[center],hidden[center+1],hidden[center+2]);
}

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

    // Lamps use source-color/one (alpha cannot fade this blend). Different
    // reciprocal W values must not make overlapping source proxies reject
    // one another or mask later world effects with their nearly-zero Z.
    state = {};
    state.cullMode = CullMode::None;
    for(auto& vertex : vertices)
    {
        vertex.diffuse = 0xff808080;
        vertex.specular = 0;
        vertex.fogAmount = 0;
        vertex.position[2] = 0.001f;
    }
    unsigned oldRejected = 0;
    for(float frontDistance : {100.0f, 173.0f, 256.0f, 517.0f, 1000.0f})
    {
        for(auto& vertex : vertices) vertex.rhw = 1 / frontDistance;
        fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::Read);
        for(auto& vertex : vertices) vertex.rhw = 1 / (frontDistance + 269.0f);
        fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::Read, false);
        const auto correct = fixture.Pixels();
        const auto offset = std::size_t((fixture.height / 3) * fixture.width + fixture.width / 3) * 4;
        if(std::abs(int(correct[offset]) - 128) > 2)
            throw std::runtime_error("overlapping read-only lamp proxies lost additive light");
        if(frontDistance == 173) SaveRenderEvidence(correct, fixture.width, fixture.height, "lamp-overlap-read-only");
        fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::Read);
        for(auto& vertex : vertices) vertex.rhw = 1 / frontDistance;
        fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::Read, false);
        const auto reversed = fixture.Pixels();
        if(reversed != correct) throw std::runtime_error("lamp compositing depends on submission order");
        // Reconstruct the old writable proxy as a diagnostic, not a portability
        // assertion: quantization/interpolation differences are driver-dependent.
        fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::ReadWrite);
        for(auto& vertex : vertices) vertex.rhw = 1 / (frontDistance + 269.0f);
        fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::ReadWrite, false);
        const auto old = fixture.Pixels();
        for(std::size_t pixel = 0; pixel < old.size(); pixel += 4)
            if(old[pixel] + 2 < correct[pixel]) ++oldRejected;
        if(frontDistance == 173) SaveRenderEvidence(old, fixture.width, fixture.height, "lamp-overlap-old-depth-write");
    }
    std::printf("Lamp overlap: %u rejected pixels in old depth-write diagnostic; read-only is order independent.\n",
        oldRejected);
    // A subsequent effect/occlusion probe must still see the world depth, not
    // the artificial lens-proxy depth, including the black border of its quad.
    fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::AddColor, UiDepthMode::Read);
    for(auto& vertex : vertices) { vertex.position[2] = .5f; vertex.diffuse = 0xff204080; vertex.rhw = 1; }
    fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::Opaque, UiDepthMode::Read, false);
    const auto behind = fixture.Pixels();
    const auto middle = std::size_t((fixture.height / 3) * fixture.width + fixture.width / 3) * 4;
    if(behind[middle] != 128 || behind[middle+1] != 64 || behind[middle+2] != 32)
        throw std::runtime_error("lamp polluted scene depth for later effects");

    // Two independent sources at the same screen position, on opposite sides
    // of a blocker. Explicit completion fences are used in tests only.
    for(auto& vertex : vertices) vertex.position[2] = .4f;
    fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::Opaque, UiDepthMode::ReadWrite);
    const auto scene = fixture.Pixels();
    DepthVisibilityProbe front{0x10, float(fixture.width/2), float(fixture.height/2), .2f,
        fixture.width, fixture.height, 64};
    auto back = front; back.key = 0x50; back.depth = .9f;
    fixture.projected.BeginFrame(1);
    for(auto probe : {front, back})
    {
        const auto unknown = fixture.PrepareVisibility(probe.key);
        if(!unknown.issue || unknown.coverage != 0) throw std::runtime_error("unknown lamp flashes before visibility result");
        fixture.IssueVisibility(probe);
    }
    fixture.FinishVisibility();
    if(fixture.Pixels() != scene) throw std::runtime_error("lamp queries modified scene color");
    fixture.projected.BeginFrame(2);
    if(fixture.PrepareVisibility(front.key).coverage != 1 || fixture.PrepareVisibility(back.key).coverage != 0)
        throw std::runtime_error("front/back lamp visibility interfered");
    for(auto& vertex : vertices) vertex.position[2] = .1f;
    fixture.DrawProjected(vertices, state, colors, 0, UiBlendMode::Opaque, UiDepthMode::ReadWrite);
    fixture.projected.BeginFrame(5);
    for(auto probe : {front, back})
    {
        if(!fixture.PrepareVisibility(probe.key).issue) throw std::runtime_error("lamp visibility refresh skipped");
        fixture.IssueVisibility(probe);
    }
    fixture.FinishVisibility();
    fixture.projected.BeginFrame(6);
    for(auto probe : {front, back})
    {
        const auto blocked = fixture.PrepareVisibility(probe.key);
        if(blocked.coverage != 0 || ResolveVisibilityOpacity(1, blocked.coverage, 1.0f/250) != 0)
            throw std::runtime_error("lamp remains visible after completed blocker query");
    }
    CheckLampGlowTextures(fixture);
}
