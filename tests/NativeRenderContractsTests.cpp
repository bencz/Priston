#include "render/bridge/GameRenderDevice.h"
#include "render/shared/ImageMapping.h"
#include "render/shared/PrimitiveGeometry.h"
#include "platform/Platform.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
#include "core/AngleTables.h"
#include "app/config/NetType.h"
#include "app/config/GameConfig.h"
#include "assets/models/ModelMetadata.h"
#include "render/bridge/GameRenderDevice.h"
#include "compat/render/GameFilterEffect.h"
#include "game/world/StageObjects.h"
#include "render/scene/RenderMath.h"
#include "core/GameMath.h"
#include "render/scene/ProjectedGeometry.h"
#include "render/profiling/FrameMetrics.h"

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
    Priston::Render::projectedGeometry.RendMatrial[0] = {};
    Priston::Render::projectedGeometry.RendMatrial[0].StartFace = &face;
    Priston::Render::projectedGeometry.RendMatrial[0].TexClip_StartFace = &face;
    Priston::Render::projectedGeometry.RendMatrial[0].MatrialCounter = 1;
    Priston::Render::projectedGeometry.RendMatrial[0].TexClip_MatrialCounter = 1;
    std::fill_n(Priston::Render::projectedGeometry.TextureFormState, 8, 0);
    Priston::Render::projectedGeometry.RendAlphaFlag = 0;
    Priston::Render::projectedGeometry.RendStatTime = 4096;
    std::vector<ProjectedMeshVertex> output;
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, FALSE) == 3 && output.size() == 3,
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
    Priston::Render::projectedGeometry.TextureFormState[0] = smTEXSTATE_FS_SCROLL;
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, TRUE) == 3 &&
        output[1].uv[0][0] == links[0].u[1] + .25f && output[1].sx == 11 &&
        output[1].uv[7][0] == 0, "clipped face UV scroll/missing-link initialization");
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, FALSE, ProjectedGeometry::ColorMode::Unlit) == 3 &&
        output[0].color == (color | 0x00ffffffu) && output[0].specular == 0,
        "unlit producer must preserve alpha and suppress overflow");
    short blink[4]{};
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, FALSE, ProjectedGeometry::ColorMode::Blink, blink) == 3 &&
        output[0].color == color && output[0].specular == overflow, "zero blink changed colors");

    // These paths intentionally use different reflection rules. Keep the
    // authored effect coordinates while consolidating their vertex emission.
    auto& geometry = Priston::Render::projectedGeometry;
    const int savedDistance = ccDistZMin;
    ccDistZMin = 100;
    for(auto& vertex : input)
    {
        vertex.tx = 256; vertex.ty = 512; vertex.tz = 1024;
        vertex.nx = 256; vertex.ny = 512; vertex.nz = 1024 + 32767;
    }
    geometry.TextureFormState[0] = smTEXSTATE_FS_REFLEX;
    Require(geometry.BuildProjectedVertices(output, 0, FALSE) == 3 &&
        std::abs(output[0].uv[0][0] - .60910895f) < .000001f &&
        std::abs(output[0].uv[0][1] - .2817821f) < .000001f,
        "surface reflection must use the camera-space normal");
    Require(geometry.BuildProjectedVertices(output, 0, FALSE, ProjectedGeometry::ColorMode::Unlit) == 3 &&
        std::abs(output[0].uv[0][0] - .60910895f) < .000001f,
        "unlit reflection differs from surface reflection");
    blink[0] = 10; blink[1] = 300; blink[2] = -5;
    Require(geometry.BuildProjectedVertices(output, 0, FALSE, ProjectedGeometry::ColorMode::Blink, blink) == 3 &&
        output[0].uv[0][0] == links[0].u[0] + .001953125f &&
        output[0].uv[0][1] == links[0].v[0] + .001953125f &&
        output[0].color == 0xa03bff2au && output[0].specular == 0x10035e01u,
        "blink reflection/color overflow changed");

    links[0].NextTex = &links[1];
    links[1].NextTex = nullptr;
    geometry.TextureFormState[0] = smTEXSTATE_FS_SCROLL;
    geometry.TextureFormState[1] = smTEXSTATE_FS_SCROLLSLOW1;
    Require(geometry.BuildProjectedVertices(output, 0, FALSE) == 3 &&
        output[0].uv[0][0] == links[0].u[0] + .25f &&
        output[0].uv[1][0] == links[1].u[0] + 64.f / 511.f &&
        output[1].uv[0][0] == links[0].u[1] + 64.f / 511.f,
        "slow scrolling must carry its phase to subsequent corners");

    geometry.RendAlphaFlag = 1;
    for(auto& vertex : input) vertex.tz = 101 * fONE;
    Require(geometry.BuildProjectedVertices(output, 0, FALSE) == 3 &&
        output[0].color == 0x85403020u && output[0].specular == 0x0d030201u,
        "distance alpha attenuation changed");
    Require(geometry.BuildProjectedVertices(output, 0, FALSE, ProjectedGeometry::ColorMode::Blink, blink) == 3 &&
        output[0].color == 0x85403020u && output[0].specular == 0x0d030201u,
        "distance alpha must take precedence over blink");
    Require(geometry.BuildProjectedVertices(output, 0, FALSE, ProjectedGeometry::ColorMode::Unlit) == 3 &&
        output[0].color == (color | 0x00ffffffu) && output[0].specular == 0,
        "unlit alpha must remain independent of distance");
    geometry.RendAlphaFlag = 0;
    ccDistZMin = savedDistance;
    const auto savedMaterials = geometry.smRendMaterial;
    const auto savedMaterialCount = geometry.nMaterial;
    EffectMaterial outlineMaterial{};
    outlineMaterial.TextureCounter = 1;
    geometry.smRendMaterial = &outlineMaterial;
    geometry.nMaterial = 1;
    Require(geometry.RenderD3D_OutLine(-1) == 0 && geometry.RenderD3D_OutLine(1) == 0,
        "outline read outside its material table");
    geometry.RendMatrial[0].MatrialCounter = 2;
    Require(geometry.RenderD3D_OutLine(0) == 0, "outline accepted a truncated face chain");
    geometry.RendMatrial[0].MatrialCounter = 1;
    face.lpTexLink = nullptr;
    Require(geometry.RenderD3D_OutLine(0) == 0, "outline dereferenced a missing UV link");
    face.lpTexLink = links;
    face.lpRendVertex[2] = nullptr;
    Require(geometry.RenderD3D_OutLine(0) == 0, "outline accepted a missing corner");
    face.lpRendVertex[2] = &input[2];
    geometry.smRendMaterial = nullptr;
    Require(geometry.RenderD3D_OutLine(0) == 0, "outline dereferenced an absent material table");
    geometry.smRendMaterial = savedMaterials;
    geometry.nMaterial = savedMaterialCount;
    Require(geometry.BuildProjectedVertices(output, MATRIAL_MAX, false) == 0 && output.empty(),
        "invalid material retained an earlier submission");
    Require(geometry.BuildProjectedVertices(output, 0, false, ProjectedGeometry::ColorMode::Blink) == 0 && output.empty(),
        "blink emission accepted a missing color input");
    geometry.RendMatrial[0].MatrialCounter = 2;
    Require(geometry.BuildProjectedVertices(output, 0, false) == 0 && output.empty(),
        "broken face chain left a partial submission");
    smRENDFACE culled{};
    culled.ClipStatus = SMCLIP_DISPLAYOUT;
    face.NexRendFace = &culled;
    Require(geometry.BuildProjectedVertices(output, 0, false) == 3 && output.size() == 3,
        "output includes storage for culled faces");
    face.NexRendFace = nullptr;
    geometry.RendMatrial[0].MatrialCounter = 1;
    face.lpRendVertex[2] = nullptr;
    Require(geometry.BuildProjectedVertices(output, 0, false) == 0 && output.empty(),
        "missing corner left a partial submission");
    face.lpRendVertex[2] = &input[2];
    face.ClipStatus = SMCLIP_DISPLAYOUT;
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, FALSE) == 0, "culled face was submitted");
    face.ClipStatus = 0;
    Priston::Render::projectedGeometry.RendMatrial[0].MatrialCounter = -1;
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, FALSE) == 0, "negative face count accepted");
    Priston::Render::projectedGeometry.RendMatrial[0].MatrialCounter = RENDER_FACE_MAX + 1;
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, FALSE) == 0, "normal face-pool bound");
    Priston::Render::projectedGeometry.m_GameFieldView = 1;
    face.NexRendFace = &face;
    Require(Priston::Render::projectedGeometry.BuildProjectedVertices(output, 0, FALSE) == (RENDER_FACE_MAX + 1) * 3,
        "expanded face pool was restricted to normal capacity");
    Priston::Render::projectedGeometry.m_GameFieldView = 0;
    Priston::Render::projectedGeometry.RendMatrial[0] = {};
    std::fill_n(Priston::Render::projectedGeometry.TextureFormState, 8, 0);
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

void CpuGeometryStorage()
{
    auto geometry = std::make_unique<ProjectedGeometry>();
    geometry->CreateRenderBuff(0);
    Priston::Render::EffectMaterial material{};
    geometry->smRendMaterial = &material;
    geometry->nMaterial = 1;
    geometry->RendAlphaFlag = 0;
    std::fill_n(geometry->TextureFormState, 8, 0);
    geometry->Init();
    geometry->SetClipStates(SMCLIP_NEARZ);
    short light[4] = {255, 255, 255, 255};
    auto* outside = geometry->AddRendVertex(-1024, 0, 8 * fONE, light);
    auto* upper = geometry->AddRendVertex(1024, 1024, 32 * fONE, light);
    auto* lower = geometry->AddRendVertex(1024, -1024, 32 * fONE, light);
    smRENDFACE* first = nullptr;
    constexpr int triangles = RENDER_FACE_MAX + 1;
    for(int i = 0; i < triangles; ++i)
    {
        auto* face = geometry->AddRendFace(outside, upper, lower, 0, nullptr);
        if(!first) first = face;
        geometry->AddRendTempTexLink(face, nullptr, 0, 0, 1, 0, 0, 1);
        geometry->AddRendTempTexLink(face, nullptr, .5f, .5f, 1.5f, .5f, .5f, 1.5f);
    }
    auto* firstUv = first->lpTexLink;
    Require(first->lpRendVertex[0] == outside && outside->tx == -1024 &&
        firstUv->u[1] == 1 && firstUv->NextTex->v[2] == 1.5f,
        "growth invalidated an authored face, vertex or UV link");
    geometry->ClipRendFace();
    Require(geometry->nRendFace == triangles * 3 && geometry->nRendVertex == 3 + triangles * 2 &&
        geometry->nTempTexLink == triangles * 6,
        "clipping beyond the old pool limits lost geometry");
    Require(first->lpRendVertex[0] == outside && outside == &geometry->VertexAt(0) &&
        first->lpTexLink == firstUv && firstUv->NextTex->v[2] == 1.5f,
        "clipping growth relocated existing records");
    std::vector<ProjectedMeshVertex> output;
    Require(geometry->BuildProjectedVertices(output, 0, false) == triangles * 6 &&
        output.size() == triangles * 6 && output[0].uv[0][1] == 1 &&
        std::abs(output[1].uv[0][1] - 1.f / 3.f) < .000001f && output[0].uv[1][1] == 1.5f,
        "expanded clipped geometry changed order or UV interpolation");
    geometry->Init();
    auto* reused = geometry->AddRendVertex(0, 0, 32 * fONE, light);
    auto* face = geometry->AddRendFace(reused, reused, reused, 0, nullptr);
    geometry->AddRendTempTexLink(face, nullptr, 0, 0, 1, 0, 0, 1);
    Require(reused == outside && face == first && face->lpTexLink == firstUv &&
        geometry->nRendFace == 1 && geometry->nRendVertex == 1 && geometry->nTempTexLink == 1,
        "frame reset did not reuse owned geometry pages");
}

void CameraAndLightContracts()
{
    auto geometry = std::make_unique<ProjectedGeometry>();
    geometry->CreateRenderBuff(0);
    geometry->Init();
    geometry->CameraPosiX = 12345;
    geometry->CameraPosiY = -54321;
    geometry->CameraPosiZ = 123;
    geometry->mCamera = {2047, -17, 31, 0, -51, 2039, 7, 0, 19, -23, 2041, 0, 0, 0, 0, 0};
    // Independent matrix/loop reference: Q11 products truncate individually,
    // including negatives. Large positions require wide products.
    const int matrix[3][3] = {{2047, -51, 19}, {-17, 2039, -23}, {31, 7, 2041}};
    const auto reference = [&](int x, int y, int z)
    {
        const int input[3] = {x - 12345, y + 54321, z - 123};
        std::array<int, 3> result{};
        for(int row = 0; row < 3; ++row)
        {
            std::int64_t sum = 0;
            for(int column = 0; column < 3; ++column)
                sum += (std::int64_t(input[column]) * matrix[row][column]) >> 11;
            result[row] = static_cast<int>(sum);
        }
        return result;
    };
    EffectMaterial material{};
    for(int i = -24; i <= 24; ++i)
    {
        smVERTEX source{};
        source.x = i * 131071 + 17; source.y = i * 8191 - 7; source.z = i * 65521 + 777;
        source.nx = source.x + 300; source.ny = source.y - 255; source.nz = source.z + 100;
        const auto expected = reference(source.x, source.y, source.z);
        const auto normal = reference(source.nx, source.ny, source.nz);
        const auto* vertex = geometry->AddObjectVertex(&source, OBJ_HEAD_TYPE_NEW_NORMAL);
        Require(std::array<int, 3>{vertex->tx, vertex->ty, vertex->tz} == expected &&
            std::array<int, 3>{vertex->nx, vertex->ny, vertex->nz} == normal,
            "camera transform changed wide-product rounding or normal endpoints");
        smSTAGE_VERTEX stage{};
        stage.x = source.x; stage.y = source.y; stage.z = source.z;
        vertex = geometry->AddStageVertex(&stage, &material);
        Require(std::array<int, 3>{vertex->tx, vertex->ty, vertex->tz} == expected,
            "stage camera transform differs from object transform");
        geometry->ClearLight(); geometry->ClearObjLight();
        geometry->AddDynamicLight(source.x, source.y, source.z, 1, 2, 3, 4, fONE);
        geometry->AddDynamicLight(SMLIGHT_TYPE_OBJ, source.x, source.y, source.z, 1, 2, 3, 4, fONE);
        for(const auto* light : {geometry->smRendLight, geometry->smRendObjLight})
            Require(std::array<int, 3>{light->rx, light->ry, light->rz} == expected,
                "light camera transform differs from geometry");
    }

    const int savedShift = projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH;
    short color[4] = {100, 100, 100, 100};
    for(const int width : {800, 1920, 600, 800})
    {
        SetDxProjection(.75f, width, 1080, 16, 7000);
        for(const int shift : {1, 3, 4, 1})
        {
            projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH = shift;
            const float scale = float(1.f / tan(.75f / 2.f)) / (float(width) / 1080.f);
            const int multiplier = shift == 1 ? std::max(1, int(std::lround(scale * fONE))) : (1 << shift) * fONE;
            const int boundary = int((std::int64_t(10007) * multiplier) >> FLOATNS);
            for(int offset : {-1, 0, 1})
            for(int sign : {-1, 1})
            {
                const auto* vertex = geometry->AddRendVertex(sign * 10007, 0, boundary + offset, color);
                const auto flag = sign < 0 ? SMCLIP_LEFT : SMCLIP_RIGHT;
                Require(bool(vertex->ClipStatus & flag) == (offset < 0),
                    "viewport/portrait change left a stale horizontal clipping boundary");
            }
        }
    }
    projectedGeometry.SMSHIFT_PERSPECTIVE_WIDTH = savedShift;

    geometry->CameraPosiX = geometry->CameraPosiY = geometry->CameraPosiZ = 0;
    geometry->mCamera = {};
    geometry->mCamera._11 = geometry->mCamera._22 = geometry->mCamera._33 = 2048;
    const int savedDistance = ccDistZMin;
    ccDistZMin = 1000;
    for(int type : {0, SMLIGHT_TYPE_OBJ})
    for(int range : {fONE, 32 * fONE})
    {
        geometry->ClearLight(); geometry->ClearObjLight();
        geometry->AddDynamicLight(type, 0, 0, 64 * fONE, 256, 128, 64, 32, range);
        auto& light = type ? geometry->smRendObjLight[0] : geometry->smRendLight[0];
        for(bool muted : {false, true, false})
        {
            light.Range = muted ? 0 : range;
            geometry->MarkLightStateDirty();
            smRENDVERTEX vertex{};
            vertex.tz = 64 * fONE;
            if(type) geometry->SetDynamicObjLight(&vertex, 64);
            else geometry->SetDynamicLight(&vertex, 64);
            const int power = muted ? 0 : (range == fONE ? 1 : 256);
            Require(vertex.sLight[SMC_R] == power && vertex.sLight[SMC_G] == power / 2 &&
                vertex.sLight[SMC_B] == power / 4 && vertex.sLight[SMC_A] == power / 8,
                "dynamic falloff changed small-range rounding or temporary light suppression");
        }
    }
    ccDistZMin = savedDistance;
}
}

void ReusedStateContracts()
{
    using namespace Priston::Render;
    auto geometry = std::make_unique<ProjectedGeometry>();
    geometry->CreateRenderBuff(0);
    EffectMaterial materials[3]{};
    materials[2].Transparency = .5f;
    geometry->smRendMaterial = materials;
    geometry->nMaterial = 3;
    geometry->RendAlphaFlag = 0;
    std::fill_n(geometry->TextureFormState, 8, 0);
    const smRENDMATRIAL zero{};
    const auto cleared = [&]
    {
        for(const auto& entry : geometry->RendMatrial)
            if(std::memcmp(&entry, &zero, sizeof(zero)) != 0) return false;
        return true;
    };
    Require(cleared(), "a new projected geometry started with stale material lists");
    for(int pass = 0; pass < 2; ++pass)
    {
        geometry->Init();
        geometry->SetClipStates(SMCLIP_NEARZ);
        short light[4] = {255, 255, 255, 255};
        auto* a = geometry->AddRendVertex(0, 0, 32 * fONE, light);
        auto* b = geometry->AddRendVertex(1024, 1024, 32 * fONE, light);
        auto* c = geometry->AddRendVertex(1024, -1024, 32 * fONE, light);
        for(const int material : {0, 2, 0})
            geometry->AddRendTempTexLink(geometry->AddRendFace(a, b, c, material, nullptr), nullptr, 0, 0, 1, 0, 0, 1);
        geometry->ClipRendFace();
        Require(geometry->RendMatrial[0].MatrialCounter == 2 && geometry->RendMatrial[2].MatrialCounter == 1 &&
            geometry->RMatListCnt == 1 && geometry->RMatListRearCnt == 1,
            "reused material lists kept counts or links from the previous frame");
    }
    geometry->Init();
    Require(cleared(), "Init left material list state behind");

    initSinCos();
    auto reference = std::make_unique<ProjectedGeometry>();
    reference->SetCameraPosi(7, 8, 9, 300, 1100, 40);
    geometry->SetCameraPosi(1, 2, 3, 300, 1100, 40);
    const auto same = [&] { return std::memcmp(&geometry->mCamera, &reference->mCamera, sizeof(smMATRIX)) == 0; };
    Require(same(), "camera rotation depends on position");
    geometry->mCamera = {};
    geometry->SetCameraPosi(1, 2, 3, 300, 1100, 40);
    Require(same(), "camera reuse ignored a directly written matrix");
    smEMATRIX other{};
    other._11 = other._22 = other._33 = 4096;
    geometry->SetCameraPosi(0, 0, 0, &other);
    geometry->SetCameraPosi(1, 2, 3, 300, 1100, 40);
    Require(same(), "camera reuse ignored a matrix camera");
    geometry->SetCameraPosi(1, 2, 3, 1300, 1100, 40);
    Require(!same(), "camera reuse ignored an angle change");
    geometry->SetCameraPosi(1, 2, 3, 300, 1100, 40);
    Require(same(), "camera rebuild after an angle change differs");
}

void ProjectedProfilingContracts()
{
    using namespace Priston::Render;
    Profiling::ProjectedCpuSamples samples{};
    auto geometry = std::make_unique<ProjectedGeometry>();
    geometry->Init();
    geometry->mCamera = {};
    geometry->mCamera._11 = geometry->mCamera._22 = geometry->mCamera._33 = 2048;
    Priston::Render::EffectMaterial material{};
    smSTAGE_VERTEX vertex{};
    vertex.z = 64 * fONE;
    Profiling::projectedCpuSamples = &samples;
    geometry->AddStageVertex(&vertex, &material);
    Profiling::projectedCpuSamples = nullptr;
    const auto& sample = samples[static_cast<std::size_t>(Profiling::ProjectedCpuSection::AddStageVertex)];
    Require(sample.calls == (Profiling::ProjectedCpuProfilingAvailable() ? 1u : 0u),
        "engine profiling capability disagrees with compiled geometry scopes");
    Require(sample.milliseconds >= 0 && (sample.calls || sample.milliseconds == 0),
        "disabled geometry profiling recorded a duration");
}

int main(int argc, char** argv)
{
    try
    {
        VertexContracts(); CpuGeometryProducers(); CpuGeometryStorage(); CameraAndLightContracts(); SurfaceContracts(); StateContracts();
        ReusedStateContracts(); ProjectedProfilingContracts();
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
