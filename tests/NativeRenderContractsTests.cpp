#include "render/bridge/GameRenderDevice.h"

#include <array>
#include <cmath>
#include <cstring>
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
    std::array<unsigned char, 3 * 88> bytes{};
    for(unsigned uv = 0; uv <= 8; ++uv)
    {
        const ProjectedVertexLayout layout{uv, true, true};
        Require(layout.Stride() == 24 + uv * 8, "projected layout stride");
        std::size_t count = 0;
        Require(ValidateProjectedInput(PrimitiveTopology::TriangleList, layout,
            bytes.data(), 3, 3 * layout.Stride(), &count) && count == 3, "valid packed triangle");
        Require(!ValidateProjectedInput(PrimitiveTopology::TriangleList, layout,
            bytes.data(), 3, 3 * layout.Stride() - 1), "truncated packed input");
    }
    Require(ProjectedVertexLayout{1, true, false}.Stride() == 28, "outline stride");
    Require(ProjectedVertexLayout{0, false, false}.Stride() == 16, "position-only stride");
    Require(ProjectedVertexLayout{}.Stride() == sizeof(ScreenVertex), "screen vertex stride");
    for(auto topology : {PrimitiveTopology::TriangleStrip, PrimitiveTopology::TriangleFan})
    {
        std::size_t count = 0;
        Require(ValidateProjectedInput(topology, {}, bytes.data(), 4, 128, &count) && count == 6,
            "strip/fan output count");
    }
    Require(!ValidateProjectedInput(PrimitiveTopology::TriangleList, {}, bytes.data(), 4, 128),
        "incomplete triangle list must fail");
    Require(!ValidateProjectedInput(PrimitiveTopology::TriangleList, {9, true, true}, bytes.data(), 3, bytes.size()),
        "ninth UV rejected");
    Require(!ValidateProjectedInput(PrimitiveTopology::TriangleList, {}, nullptr, 3, bytes.size()), "null data");
    Require(!ValidateProjectedInput(PrimitiveTopology::TriangleList, {}, bytes.data(), 2, bytes.size()), "short list");
    Require(!ValidateProjectedInput(static_cast<PrimitiveTopology>(255), {}, bytes.data(), 3, bytes.size()), "invalid topology");
    Require(!ValidateProjectedInput(PrimitiveTopology::TriangleFan, {}, bytes.data(),
        std::numeric_limits<std::size_t>::max(), std::numeric_limits<std::size_t>::max()), "count overflow");

    constexpr ProjectedTextureOperation decoded[] = {
        ProjectedTextureOperation::Modulate, ProjectedTextureOperation::Disable,
        ProjectedTextureOperation::SelectArgument1, ProjectedTextureOperation::SelectArgument2,
        ProjectedTextureOperation::Modulate, ProjectedTextureOperation::Modulate2X,
        ProjectedTextureOperation::Modulate4X, ProjectedTextureOperation::Add,
        ProjectedTextureOperation::AddSigned, ProjectedTextureOperation::AddSigned2X,
        ProjectedTextureOperation::Subtract};
    for(unsigned code = 0; code < std::size(decoded); ++code)
        Require(DecodeAssetTextureOperation(code) == decoded[code], "frozen material operation code");
    Require(DecodeAssetTextureOperation(0xffffffffu) == ProjectedTextureOperation::Modulate, "unknown asset operation");
}

void SurfaceContracts()
{
    GameSurface source(GameSurface::Kind::Dynamic, 3, 2);
    GameSurface target(GameSurface::Kind::Dynamic, 3, 2);
    Require(source.FillRectangle(nullptr, 0x00030201u) == S_OK, "RGB fill");
    GameSurfacePixels pixels{};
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
    renderDevice.SetColorOperation(8, ProjectedTextureOperation::Add); // Guarded, no out-of-bounds write.
    renderDevice.InitRender();
    Require(renderDevice.DepthWriteEnabled() && !renderDevice.FogEnabled() && renderDevice.FogColor(17) == 17,
        "state reset clears overrides");
}
}

int main()
{
    try
    {
        VertexContracts(); SurfaceContracts(); StateContracts();
        std::cout << "Native render contracts passed\n";
        return 0;
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
