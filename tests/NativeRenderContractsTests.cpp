#include "render/bridge/GameRenderDevice.h"
#include "render/shared/ImageMapping.h"
#include "render/shared/PrimitiveGeometry.h"
#include "smLib3d/smd3d.h"

#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int, int, int) { return nullptr; }
DWORD GetSpeedSum(char*) { return 0; }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { return 0; }
#endif

namespace
{
using namespace Priston::Render;
void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

void VertexContracts()
{
    std::size_t count = 0;
    Require(ValidatePrimitiveCount(PrimitiveTopology::TriangleList, 3, 3, &count) && count == 3,
        "valid typed triangle");
    Require(!ValidatePrimitiveCount(PrimitiveTopology::TriangleList, 3, 2), "truncated typed input");
    for(auto topology : {PrimitiveTopology::TriangleStrip, PrimitiveTopology::TriangleFan})
    {
        Require(ValidatePrimitiveCount(topology, 4, 4, &count) && count == 6,
            "strip/fan output count");
    }
    Require(!ValidatePrimitiveCount(PrimitiveTopology::TriangleList, 4, 4),
        "incomplete triangle list must fail");
    Require(!ValidatePrimitiveCount(PrimitiveTopology::TriangleList, 2, 3), "short list");
    Require(!ValidatePrimitiveCount(static_cast<PrimitiveTopology>(255), 3, 3), "invalid topology");
    Require(!ValidatePrimitiveCount(PrimitiveTopology::TriangleFan,
        std::numeric_limits<std::size_t>::max(), std::numeric_limits<std::size_t>::max()), "count overflow");
    ProjectedMeshVertex vertices[3]{};
    Require(renderDevice.SubmitVertices(PrimitiveTopology::TriangleList,
        static_cast<const ProjectedMeshVertex*>(nullptr), 3, 3) == E_INVALIDARG, "null typed input");
    Require(renderDevice.SubmitVertices(PrimitiveTopology::TriangleList, vertices, 6) == E_INVALIDARG,
        "array capacity must be checked before frame start");
    vertices[0].uv[7][0] = .25f;
    vertices[0].uv[7][1] = .75f;
    Require(ProjectedUv(vertices[0], 7) == std::array<float, 2>{.25f, .75f} &&
        ProjectedUv(vertices[0], 8) == std::array<float, 2>{}, "typed mesh UV mapping");
    ScreenVertex screen{0, 0, 0, 1, 0xffffffffu, 0, .5f, .25f};
    Require(ProjectedUv(screen, 0) == std::array<float, 2>{.5f, .25f} &&
        ProjectedUv(screen, 1) == std::array<float, 2>{}, "screen UV mapping");
    std::vector<std::size_t> indices;
    auto append = [&](std::size_t index) { indices.push_back(index); };
    ExpandPrimitive(PrimitiveTopology::TriangleStrip, 5, append);
    Require(indices == std::vector<std::size_t>{0, 1, 2, 2, 1, 3, 2, 3, 4}, "strip winding");
    indices.clear();
    ExpandPrimitive(PrimitiveTopology::TriangleFan, 5, append);
    Require(indices == std::vector<std::size_t>{0, 1, 2, 0, 2, 3, 0, 3, 4}, "fan anchor");
    indices.clear();
    ExpandPrimitive(PrimitiveTopology::TriangleList, 6, append);
    Require(indices == std::vector<std::size_t>{0, 1, 2, 3, 4, 5}, "list order");

    constexpr TextureOperation decoded[] = {
        TextureOperation::Modulate, TextureOperation::Modulate,
        TextureOperation::SelectTexture, TextureOperation::SelectCurrent,
        TextureOperation::Modulate, TextureOperation::Modulate2X,
        TextureOperation::Modulate4X, TextureOperation::Add,
        TextureOperation::AddSigned, TextureOperation::AddSigned2X,
        TextureOperation::Subtract};
    for(unsigned code = 0; code < std::size(decoded); ++code)
        Require(DecodeAssetTextureOperation(code) == decoded[code], "frozen material operation code");
    Require(DecodeAssetTextureOperation(0xffffffffu) == TextureOperation::Modulate, "unknown asset operation");
}

void SurfaceContracts()
{
    UiImage source(3, 2);
    UiImage target(3, 2);
    Require(source.FillRectangle(nullptr, 0x00030201u) == S_OK, "RGB fill");
    UiImagePixels pixels{};
    Require(source.MapPixels(nullptr, &pixels) == S_OK, "map RGBA pixels");
    Require(pixels.width == 3 && pixels.height == 2 && pixels.pitchBytes == 12, "map dimensions");
    const unsigned char expected[] = {1, 2, 3, 255};
    Require(std::memcmp(pixels.pixels, expected, 4) == 0, "RGBA channel order");
    Require(source.MapPixels(nullptr, &pixels) == E_INVALIDARG, "double map rejected");
    Require(source.UnmapPixels() == S_OK && source.UnmapPixels() == E_FAIL, "unmap ownership");
    RECT subrect{1, 0, 3, 2};
    Require(source.MapPixels(&subrect, &pixels) == S_OK && pixels.width == 2 && pixels.pitchBytes == 12,
        "subrectangle retains parent pitch");
    std::memset(pixels.pixels, 0, 4);
    Require(source.UnmapPixels() == S_OK, "subrectangle unmap");
    source.SetColorKey();
    Require(target.FillRectangle(nullptr, 0x000a0b0cu) == S_OK, "background fill");
    Require(target.CopyRectangle(nullptr, &source, nullptr, true) == S_OK, "keyed copy");
    Require(target.ReadPixels(&pixels) == S_OK, "CPU read");
    const auto* rgba = static_cast<const unsigned char*>(pixels.pixels);
    Require(rgba[0] == 1 && rgba[4] == 12 && rgba[5] == 11 && rgba[6] == 10, "keyed pixel keeps destination");
    Require(target.CopyAt(0, 0, &source, nullptr, false) == S_OK, "opaque copy");
    Require(rgba[4] == 0 && rgba[7] == 0, "opaque copy preserves source alpha");
    Require(target.CopyRectangle(nullptr, nullptr, nullptr) == E_INVALIDARG, "null source rejected");
    Require(target.ReadPixels(nullptr) == E_INVALIDARG, "null description rejected");
    RECT empty{5, 5, 6, 6};
    Require(target.MapPixels(&empty, &pixels) == E_INVALIDARG, "empty clipped map rejected");

    UiImage strip(4, 1);
    UiImage clipped(4, 1);
    Require(strip.MapPixels(nullptr, &pixels) == S_OK, "strip map");
    auto* stripPixels = static_cast<unsigned char*>(pixels.pixels);
    for(int x = 0; x < 4; ++x) { stripPixels[4*x] = static_cast<unsigned char>(10+x); stripPixels[4*x+3] = 255; }
    Require(strip.UnmapPixels() == S_OK, "strip unmap");
    RECT offscreen{-2, 0, 2, 1};
    Require(clipped.CopyRectangle(&offscreen, &strip, nullptr) == S_OK, "clipped copy");
    Require(clipped.ReadPixels(&pixels) == S_OK, "clipped read");
    const auto* result = static_cast<const unsigned char*>(pixels.pixels);
    Require(result[0] == 12 && result[4] == 13 && result[8] == 0, "destination clipping rescaled the source");
    RECT croppedSource{-2, 0, 2, 1};
    Require(clipped.FillRectangle(nullptr, 0) == S_OK &&
        clipped.CopyRectangle(nullptr, &strip, &croppedSource) == S_OK, "source clipping");
    Require(result[0] == 0 && result[4] == 0 && result[8] == 10 && result[12] == 11,
        "source clipping rescaled or moved the destination");
    RECT scaled{-4, 0, 4, 1};
    Require(clipped.CopyRectangle(&scaled, &strip, nullptr) == S_OK &&
        result[0] == 12 && result[4] == 12 && result[8] == 13 && result[12] == 13,
        "scaled clipping lost the original sampling transform");
    UiImageAxis axis;
    Require(ClipUiImageAxis(-2, 2, 0, 4, 4, 4, &axis) && axis.destinationBegin == 0 &&
        axis.destinationEnd == 2 && axis.sourceBegin == 2 && axis.sourceEnd == 4,
        "screen mapping differs from CPU copy");
    Require(ClipUiImageAxis(0, 4, -1, 7, 4, 4, &axis) && axis.destinationBegin == .5 &&
        axis.destinationEnd == 2.5 && axis.sourceBegin == 0 && axis.sourceEnd == 4,
        "fractional source crop changed scale");
    Require(!ClipUiImageAxis(0, 0, 0, 4, 4, 4, &axis) &&
        !ClipUiImageAxis(5, 7, 0, 4, 4, 4, &axis), "empty image mapping accepted");
}

void ItemImageAlpha(const std::filesystem::path& directory)
{
    // This is the catalogue's inventory icon, not the DropItem model texture.
    const auto path = (directory / "itda304.bmp").string();
    UiImage icon(0, 0, path.c_str());
    Require(icon.Width() == 66 && icon.Height() == 88, "DA304 icon dimensions");
    UiImagePixels pixels{};
    Require(icon.ReadPixels(&pixels) == S_OK, "DA304 CPU pixels");
    const auto* rgba = static_cast<const unsigned char*>(pixels.pixels);
    int transparent = 0, partial = 0, opaque = 0, opaqueBlack = 0;
    for(int i = 0; i < 66 * 88; ++i)
    {
        const auto* p = rgba + i * 4;
        if(p[3] == 0) ++transparent;
        else if(p[3] == 255) ++opaque;
        else ++partial;
        if(p[0] == 0 && p[1] == 0 && p[2] == 0 && p[3] == 255) ++opaqueBlack;
    }
    Require(transparent == 2667 && partial == 317 && opaque == 2824,
        "DA304 authored coverage was discarded");
    Require(opaqueBlack > 0, "DA304 black armor detail missing");
    UiImage copy(66, 88);
    Require(copy.FillRectangle(nullptr, 0x00806040) == S_OK &&
        copy.CopyAt(0, 0, &icon, nullptr, true) == S_OK && copy.ReadPixels(&pixels) == S_OK,
        "DA304 keyed UI copy failed");
    Require(std::memcmp(pixels.pixels, rgba, 66 * 88 * 4) == 0,
        "Implicit black key punched holes in authored alpha");
    icon.SetColorKey(); // Explicit overrides remain supported even on alpha images.
    Require(copy.FillRectangle(nullptr, 0x00806040) == S_OK &&
        copy.CopyAt(0, 0, &icon, nullptr, true) == S_OK, "Explicit key failed");
    const auto* copied = static_cast<const unsigned char*>(pixels.pixels);
    for(int i = 0; i < 66 * 88; ++i)
        if(rgba[4*i] == 0 && rgba[4*i+1] == 0 && rgba[4*i+2] == 0)
            Require(copied[4*i] == 64 && copied[4*i+3] == 255, "Explicit key ignored");

    const auto oldPath = (directory / "itda301.bmp").string();
    UiImage keyed(0, 0, oldPath.c_str());
    Require(keyed.Width() == 66 && keyed.Height() == 88, "DA301 icon dimensions");
    Require(copy.FillRectangle(nullptr, 0x00806040) == S_OK &&
        copy.CopyAt(0, 0, &keyed, nullptr, true) == S_OK && keyed.ReadPixels(&pixels) == S_OK,
        "DA301 keyed copy failed");
    const auto* original = static_cast<const unsigned char*>(pixels.pixels);
    for(int i = 0; i < 66 * 88; ++i)
        if(original[4*i] == 0 && original[4*i+1] == 0 && original[4*i+2] == 0)
            Require(copied[4*i] == 64 && copied[4*i+3] == 255,
                "All-opaque BMP lost its default black key");
    std::cout << "DA304: 2667 transparent, 317 partial, 2824 opaque pixels; DA301 key retained\n";
}

void CpuGeometryProducers()
{
    smRENDFACE face{};
    smRENDVERTEX input[3]{};
    smTEXLINK links[8]{};
    const std::uint32_t color = 0xa0403020u, overflow = 0x10030201u;
    for(unsigned v = 0; v < 3; ++v)
    {
        input[v].xy[0] = 10.0f + v;
        input[v].xy[1] = 20.0f + v;
        input[v].zb = .5f;
        input[v].rhw = .25f;
        std::memcpy(input[v].bCol, &color, 4);
        std::memcpy(input[v].bSpe, &overflow, 4);
        face.lpRendVertex[v] = &input[v];
        for(unsigned stage = 0; stage < 8; ++stage)
        {
            links[stage].u[v] = float(stage + v) / 16;
            links[stage].v[v] = float(stage + v + 1) / 16;
        }
    }
    for(unsigned stage = 0; stage < 7; ++stage) links[stage].NextTex = &links[stage + 1];
    face.lpTexLink = links;
    smRender.RendMatrial[0] = {};
    smRender.RendMatrial[0].StartFace = &face;
    smRender.RendMatrial[0].TexClip_StartFace = &face;
    smRender.RendMatrial[0].MatrialCounter = 1;
    smRender.RendMatrial[0].TexClip_MatrialCounter = 1;
    std::fill_n(smRender.TextureFormState, 8, 0);
    smRender.RendAlphaFlag = 0;
    smRender.RendStatTime = 4096;
    std::vector<ProjectedMeshVertex> output;
    Require(smRender.BuildProjectedVertices(output, 0, FALSE) == 3 && output.size() == 3,
        "typed CPU face output count");
    for(unsigned v = 0; v < 3; ++v)
    {
        Require(output[v].sx == 10.0f + v && output[v].sy == 20.0f + v &&
            output[v].sz == .5f && output[v].rhw == .25f &&
            output[v].color == color && output[v].specular == overflow, "typed CPU position/color");
        for(unsigned stage = 0; stage < 8; ++stage)
            Require(output[v].uv[stage][0] == links[stage].u[v] &&
                output[v].uv[stage][1] == links[stage].v[v], "eight-stage CPU UV output");
    }
    links[0].NextTex = nullptr;
    smRender.TextureFormState[0] = smTEXSTATE_FS_SCROLL;
    Require(smRender.BuildProjectedVertices(output, 0, TRUE) == 3 &&
        output[1].uv[0][0] == links[0].u[1] + .25f && output[1].sx == 11 &&
        output[1].uv[7][0] == 0, "clipped face UV scroll/missing-link initialization");
    Require(smRender.BuildUnlitProjectedVertices(output, 0, FALSE) == 3 &&
        output[0].color == (color | 0x00ffffffu) && output[0].specular == 0,
        "unlit producer must preserve alpha and suppress overflow");
    short blink[4]{};
    Require(smRender.BuildBlinkProjectedVertices(output, 0, FALSE, blink) == 3 &&
        output[0].color == color && output[0].specular == overflow, "zero blink changed colors");
    face.ClipStatus = SMCLIP_DISPLAYOUT;
    Require(smRender.BuildProjectedVertices(output, 0, FALSE) == 0, "culled face was submitted");
    face.ClipStatus = 0;
    smRender.RendMatrial[0].MatrialCounter = -1;
    Require(smRender.BuildProjectedVertices(output, 0, FALSE) == 0, "negative face count accepted");
    smRender.RendMatrial[0].MatrialCounter = RENDER_FACE_MAX + 1;
    Require(smRender.BuildProjectedVertices(output, 0, FALSE) == 0, "normal face-pool bound");
    smRender.m_GameFieldView = 1;
    face.NexRendFace = &face;
    Require(smRender.BuildProjectedVertices(output, 0, FALSE) == (RENDER_FACE_MAX + 1) * 3,
        "expanded face pool was restricted to normal capacity");
    smRender.m_GameFieldView = 0;
    smRender.RendMatrial[0] = {};
    std::fill_n(smRender.TextureFormState, 8, 0);
}

void StateContracts()
{
    renderDevice.InitRender();
    Require(renderDevice.DepthWriteEnabled() && !renderDevice.FogEnabled(), "initial typed state");
    renderDevice.SetDepthWriteEnabled(false);
    renderDevice.SetFogEnabled(true);
    renderDevice.SetFogStart(10.5f);
    renderDevice.SetFogEnd(100.25f);
    renderDevice.SetFogColor(0xff123456u);
    Require(!renderDevice.DepthWriteEnabled() && renderDevice.FogEnabled(), "state setters");
    Require(renderDevice.FogStart(0) == 10.5f && renderDevice.FogEnd(0) == 100.25f, "native float fog");
    Require(renderDevice.FogColor(0) == 0xff123456u, "ARGB fog");
    renderDevice.SetFogStart(std::numeric_limits<float>::quiet_NaN());
    renderDevice.SetFogEnd(std::numeric_limits<float>::infinity());
    Require(renderDevice.FogStart(7) == 7 && renderDevice.FogEnd(8) == 8, "nonfinite fog fallback");
    Require(renderDevice.SetTexture(8, nullptr) == E_INVALIDARG, "texture stage bound");
    renderDevice.SetMaterialLayer(8, TextureOperation::Add); // Guarded, no out-of-bounds write.
    renderDevice.InitRender();
    Require(renderDevice.DepthWriteEnabled() && !renderDevice.FogEnabled() && renderDevice.FogColor(17) == 17,
        "state reset clears overrides");
}
}

int main(int argc, char** argv)
{
    try
    {
        VertexContracts(); CpuGeometryProducers(); SurfaceContracts(); StateContracts();
        if(argc == 2) ItemImageAlpha(argv[1]);
        std::cout << "Native render contracts passed\n";
        return 0;
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
