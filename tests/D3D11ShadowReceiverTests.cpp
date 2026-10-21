#include "render/CompiledShaders.h"
#include "render/backends/d3d11/D3D11RenderBackend.h"
#include "render/backends/d3d11/D3D11Shaders.h"
#include "render/backends/d3d11/D3D11PointShadowAtlas.h"
#include "render/backends/d3d11/D3D11ShadowMap.h"
#include "render/backends/d3d11/D3D11StageRenderer.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "LocalLightingChecks.h"
#include "PointShadowReceiverChecks.h"
#include "EnvironmentLightingChecks.h"
#include "SoftShadowChecks.h"
#include "ActorPresentationChecks.h"
#include "ProjectedMaterialChecks.h"
#include "OptionalShadowAllocationChecks.h"
#include "PostProcessResourceChecks.h"
#include "render/backends/d3d11/D3D11ProjectedPrimitiveRenderer.h"
#include "render/scene/RenderMath.h"
#include "render/scene/PointShadow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>
#include <wrl/client.h>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int)
{
    throw std::runtime_error("unexpected collision");
}
DWORD GetSpeedSum(char *)
{
    throw std::runtime_error("unexpected asset hash");
}
DWORD dwPlayTime = 0;
int smPlayWindowMessage()
{
    return 0;
}

namespace
{
using namespace Priston::Render;
float receiverBias = kShadowReceiverDepthBias;
unsigned shadowFailures = 0;
void CheckShadow(bool value, const char *message)
{
    if (!value)
    {
        std::fprintf(stderr, "%s\n", message);
        ++shadowFailures;
    }
}
void Require(bool value, const char *message)
{
    if (!value)
        throw std::runtime_error(message);
}
void CheckPointShadowTargets(D3D11RenderBackend& backend, D3D11StageRenderer& renderer)
{
    using Microsoft::WRL::ComPtr;
    D3D11PointShadowAtlas atlas;
    Require(atlas.Initialize(backend.Device(), 256), "point atlas allocation failed");
    const float positionRange[4] = {0, 0, 0, 500};
    const auto drawQuad = [&](unsigned face, float depth)
    {
        StageShaderConstants constants{};
        Require(BuildPointShadowMatrix(constants.worldViewProjection, positionRange, face),
            "point caster projection failed");
        const auto* matrix = constants.worldViewProjection;
        const float corners[4][2] = {{-20,-20}, {20,-20}, {-20,20}, {20,20}};
        std::vector<WorldVertex> vertices(4);
        for(unsigned int vertex = 0; vertex < 4; ++vertex)
        {
            float position[3]{};
            for(unsigned int axis = 0; axis < 3; ++axis)
                position[axis] = matrix[axis * 4 + 3] * depth +
                    matrix[axis * 4] * corners[vertex][0] + matrix[axis * 4 + 1] * corners[vertex][1];
            vertices[vertex].x = position[0]; vertices[vertex].y = position[1]; vertices[vertex].z = position[2];
        }
        std::vector<unsigned int> indices{0, 1, 2, 2, 1, 3};
        std::vector<MeshBatch> batches;
        StageMesh source;
        Require(source.SetData(vertices, indices, batches), "point caster geometry failed");
        D3D11Mesh mesh;
        Require(mesh.Upload(backend.Device(), source), "point caster upload failed");
        renderer.DrawShadow(backend.Context(), mesh, constants, {});
    };
    const auto staticDepth = [](unsigned slot, unsigned face) { return 80.0f + slot * 20.0f + face * 5.0f; };
    atlas.BeginPass(backend.Context());
    renderer.BeginShadowPass();
    for(unsigned int slot = 0; slot < kPointShadowLightCount; ++slot)
        for(unsigned int face = 0; face < kPointShadowFaceCount; ++face)
        {
            atlas.BeginStaticFace(backend.Context(), slot, face);
            drawQuad(face, staticDepth(slot, face));
        }
    renderer.EndShadowPass(backend.Context());
    for(unsigned int slot = 0; slot < kPointShadowLightCount; ++slot)
        for(unsigned int face = 0; face < kPointShadowFaceCount; ++face)
            atlas.CopyStaticFace(backend.Context(), slot, face);
    // A dynamic caster lands on top of the copied static depth of one face.
    renderer.BeginShadowPass();
    atlas.BindComposedFace(backend.Context(), 3, 2);
    drawQuad(2, 40.0f);
    renderer.EndShadowPass(backend.Context());
    atlas.EndPass(backend.Context());

    ComPtr<ID3D11Resource> resource;
    atlas.View()->GetResource(&resource);
    ComPtr<ID3D11Texture2D> depthTexture;
    Require(SUCCEEDED(resource.As(&depthTexture)), "point atlas resource is not a texture");
    D3D11_TEXTURE2D_DESC desc{};
    depthTexture->GetDesc(&desc);
    Require(desc.Width == 256 && desc.Height == 256 &&
        desc.ArraySize == kPointShadowLightCount * kPointShadowFaceCount, "point atlas dimensions changed");
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readback;
    Require(SUCCEEDED(backend.Device()->CreateTexture2D(&desc, nullptr, &readback)), "point readback failed");
    const auto centerDepth = [&](unsigned slot, unsigned face)
    {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        const UINT slice = PointShadowFaceSlice(slot, face);
        Require(SUCCEEDED(backend.Context()->Map(readback.Get(), slice, D3D11_MAP_READ, 0, &mapped)),
            "point depth map failed");
        const float value = reinterpret_cast<const float*>(
            static_cast<const unsigned char*>(mapped.pData) + 128 * mapped.RowPitch)[128];
        backend.Context()->Unmap(readback.Get(), slice);
        return value;
    };
    const auto expected = [](float depth) { return 500.0f / 496.0f * (1.0f - 4.0f / depth); };
    backend.Context()->CopyResource(readback.Get(), depthTexture.Get());
    bool correct = true;
    for(unsigned int slot = 0; slot < kPointShadowLightCount; ++slot)
        for(unsigned int face = 0; face < kPointShadowFaceCount; ++face)
            correct = correct && std::fabs(centerDepth(slot, face) -
                expected(slot == 3 && face == 2 ? 40.0f : staticDepth(slot, face))) < 0.00001f;
    Require(correct, "point faces overwrote neighbors, lost static depth or used an incorrect projection");
    // A rectangle restore rewrites static depth only inside its NDC bounds.
    atlas.BeginPass(backend.Context());
    atlas.RestoreStaticRect(backend.Context(), 3, 2, PointShadowRect{{0.7f, 0.7f}, {0.9f, 0.9f}});
    atlas.EndPass(backend.Context());
    backend.Context()->CopyResource(readback.Get(), depthTexture.Get());
    Require(std::fabs(centerDepth(3, 2) - expected(40.0f)) < 0.00001f,
        "point shadow restore wrote outside its rectangle");
    // The quad spans NDC +-0.5 at depth 40; restoring its footprint removes it.
    atlas.BeginPass(backend.Context());
    atlas.RestoreStaticRect(backend.Context(), 3, 2, PointShadowRect{{-0.6f, -0.6f}, {0.6f, 0.6f}});
    atlas.EndPass(backend.Context());
    backend.Context()->CopyResource(readback.Get(), depthTexture.Get());
    Require(std::fabs(centerDepth(3, 2) - expected(staticDepth(3, 2))) < 0.00001f &&
        std::fabs(centerDepth(3, 1) - expected(staticDepth(3, 1))) < 0.00001f &&
        std::fabs(centerDepth(4, 2) - expected(staticDepth(4, 2))) < 0.00001f,
        "restoring a face kept a removed caster or erased another face");
}

struct Fixture
{
    D3D11RenderBackend backend;
    D3D11StageRenderer renderer;
    D3D11ProjectedPrimitiveRenderer projected;
    D3D11Mesh mesh;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> color, depths[3];
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pointAtlas;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> readback;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> multisampleColor;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> multisampleView;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> fallbackShader;
    std::vector<WorldBatchState> batches{1};
    std::vector<D3D11BatchTextureSet> textures{1};
    StageShaderConstants constants{};
    FramePointLights frameLights{};
    int width = 128, height = 128;
    static constexpr int depthSize = 256;

    void Initialize(HWND window, int w, int h)
    {
        width = w;
        height = h;
        Require(backend.Initialize(window, w, h, false) && renderer.Initialize(backend.Device()), "renderer failed");
        Require(projected.Initialize(backend.Device()), "projected renderer failed");
        ShadingNormal(0.0f, 0.0f, 0.0f);
        MeshBatch batch{};
        batch.indexCount = 3;
        batch.descriptor.textureCount = 1;
        batch.descriptor.cullMode = CullMode::None;
        batches[0].geometry = batch;
        batches[0].baseTextureCount = 1;
        batches[0].texturePresent[0] = true;
        batches[0].alphaTest = true;

        for (int i = 0; i < 4; ++i)
            constants.worldViewProjection[i * 5] = 1;
        constants.alphaRef = 0.5f;
        constants.shadowParameters[0] = 0.65f;
        constants.shadowParameters[1] = receiverBias;
        std::fill_n(constants.shadowCascadeTexel, 3, 1.0f / depthSize);
        constants.shadowParameters[3] = 3;
        constants.shadowCascadeCoverage[0] = constants.shadowCascadeCoverage[1] = constants.shadowCascadeCoverage[2] =
            0.9f;
        constants.shadowCascadeCoverage[3] = 0.08f;
    }
    template<std::size_t N>
    void DrawProjected(const std::array<ProjectedPrimitiveVertex, N>& vertices,
        const ProjectedPrimitiveState& state,
        const std::array<std::array<unsigned char, 4>, 8>& colors, float alphaRef,
        UiBlendMode blend = UiBlendMode::Opaque, UiDepthMode depth = UiDepthMode::Off, bool clear = true,
        const DecodedImage* texture = nullptr)
    {
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> views[8];
        UiTexture images[8]{};
        const UiTexture* bindings[8]{};
        for(unsigned i = 0; i < 8; ++i)
        {
            const bool image = i == 0 && texture;
            views[i] = Texture(DXGI_FORMAT_R8G8B8A8_UNORM, image ? texture->width : 1,
                image ? texture->rgba.data() : colors[i].data());
            images[i].srv = views[i].Get(); images[i].width = images[i].height = 1;
            bindings[i] = &images[i];
        }
        if(clear) { BeginFrame(); Clear(); }
        projected.Draw(backend.Context(), vertices.data(), vertices.size(), bindings, state,
            blend, depth, alphaRef, width, height);
    }
    DepthVisibilityRequest PrepareVisibility(std::uint64_t key) { return projected.PrepareDepthVisibility(backend.Context(), key); }
    void IssueVisibility(const DepthVisibilityProbe& probe) { projected.IssueDepthVisibility(backend.Context(), probe); }
    void FinishVisibility()
    {
        Microsoft::WRL::ComPtr<ID3D11Query> complete;
        D3D11_QUERY_DESC description{D3D11_QUERY_EVENT, 0};
        Require(SUCCEEDED(backend.Device()->CreateQuery(&description, &complete)), "test fence allocation failed");
        backend.Context()->End(complete.Get());
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        HRESULT result;
        while((result = backend.Context()->GetData(complete.Get(), nullptr, 0, 0)) == S_FALSE &&
            std::chrono::steady_clock::now() < deadline) Sleep(1);
        Require(result == S_OK, "test-only GPU fence did not complete");
    }
    void Alpha(unsigned mode)
    {
        std::array<unsigned char, 64 * 64 * 4> pixels;
        for (unsigned y = 0; y < 64; ++y)
            for (unsigned x = 0; x < 64; ++x)
            {
                auto *pixel = &pixels[(y * 64 + x) * 4];
                pixel[0] = pixel[1] = pixel[2] = 255;
                pixel[3] = (mode == 0 || (mode == 1 ? (x + y) % 2 == 0 : x % 8 == 0 && y % 8 == 0)) ? 255 : 0;
            }
        ColorPixels(pixels.data(), 64);
    }
    void ColorPixels(const unsigned char* pixels, int size)
    {
        color = Texture(DXGI_FORMAT_R8G8B8A8_UNORM, size, pixels);
        textures[0].stages[0] = color.Get();
    }
    void SmoothReceiver(bool smooth)
    {
        const auto source = EnvironmentReceiverMesh(smooth);
        Require(mesh.Upload(backend.Device(), source), "smooth receiver upload failed");
    }
    void PointReceiver(const float direction[3])
    {
        const auto source = PointShadowReceiverMesh(direction, constants);
        Require(mesh.Upload(backend.Device(), source), "point receiver upload failed");
        batches[0].geometry = source.Batches()[0];
    }
    void DrawSmoothSkinned()
    {
        EnvironmentSkinnedReceiver source;
        Microsoft::WRL::ComPtr<ID3D11Buffer> vertex, index;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(source.vertices); desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA data{}; data.pSysMem = source.vertices.data();
        Require(SUCCEEDED(backend.Device()->CreateBuffer(&desc, &data, &vertex)), "skinned receiver vertices failed");
        desc.ByteWidth = sizeof(source.indices); desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        data.pSysMem = source.indices.data();
        Require(SUCCEEDED(backend.Device()->CreateBuffer(&desc, &data, &index)), "skinned receiver indices failed");
        auto draw = constants;
        BeginFrame();
        Clear();
        renderer.DrawSkinned(backend.Context(), vertex.Get(), index.Get(), batches, source.palette,
            &source.lighting, 1, draw, {}, source.anchor, false, &textures);
    }
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> Texture(DXGI_FORMAT format, int size, const void *pixels)
    {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = desc.Height = size;
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA data{pixels, UINT(size * 4), 0};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        Require(SUCCEEDED(backend.Device()->CreateTexture2D(&desc, &data, &texture)), "texture failed");
        Require(SUCCEEDED(backend.Device()->CreateShaderResourceView(texture.Get(), nullptr, &view)), "view failed");
        return view;
    }

    void PointAtlas(unsigned slot, unsigned face)
    {
        constexpr unsigned resolution = 8;
        std::vector<float> pixels(resolution * resolution * kPointShadowLightCount * kPointShadowFaceCount, 1.0f);
        std::fill_n(pixels.begin() + PointShadowFaceSlice(slot, face) * resolution * resolution,
            resolution * resolution, 0.0f);
        PointAtlasData(resolution, pixels);
    }
    void PointAtlasData(unsigned resolution, const std::vector<float>& pixels)
    {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = desc.Height = resolution;
        desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.ArraySize = kPointShadowLightCount * kPointShadowFaceCount;
        desc.Format = DXGI_FORMAT_R32_FLOAT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        std::array<D3D11_SUBRESOURCE_DATA, kPointShadowLightCount * kPointShadowFaceCount> data{};
        for(unsigned i = 0; i < data.size(); ++i)
            data[i] = {pixels.data() + i * resolution * resolution, resolution * sizeof(float), 0};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Require(SUCCEEDED(backend.Device()->CreateTexture2D(&desc, data.data(), &texture)), "point atlas creation failed");
        pointAtlas.Reset();
        Require(SUCCEEDED(backend.Device()->CreateShaderResourceView(texture.Get(), nullptr, &pointAtlas)), "point atlas view failed");
        renderer.SetPointShadowTexture(pointAtlas.Get());
    }
    float PointAtlasYSign() const { return -1; }
    // The full-screen receiver; a zero normal shades with its geometric plane.
    void ShadingNormal(float x, float y, float z)
    {
        std::vector<WorldVertex> vertices(3);
        vertices[0].x = -1;
        vertices[0].y = -1;
        vertices[1].x = 3;
        vertices[1].y = -1;
        vertices[2].x = -1;
        vertices[2].y = 3;
        for (auto &v : vertices)
        {
            v.z = 0.5f;
            v.nx = x;
            v.ny = y;
            v.nz = z;
            for (auto &value : v.light)
                value = 255;
            v.uv[0][0] = (v.x + 1) * 1.3f;
            v.uv[0][1] = (v.y + 1) * 1.3f;
        }
        MeshBatch batch{};
        batch.indexCount = 3;
        batch.descriptor.textureCount = 1;
        batch.descriptor.cullMode = CullMode::None;
        std::vector<MeshBatch> geometry{batch};
        std::vector<unsigned> indices{0, 1, 2};
        StageMesh source;
        Require(source.SetData(vertices, indices, geometry) && mesh.Upload(backend.Device(), source), "mesh failed");
    }
    // fold raises the map's right half above the plane: a concave crease.
    void Plane(float slopeU, float slopeV, float footprint, float shift, bool occluder, float separation = 0.15f,
        float fold = 0.0f)
    {
        for (int cascade = 0; cascade < 3; ++cascade)
        {
            auto *matrix = constants.lightViewProjection[cascade];
            std::fill(matrix, matrix + 16, 0.0f);
            matrix[0] = matrix[5] = footprint;
            matrix[2] = 0.5f * footprint * slopeU;
            matrix[6] = -0.5f * footprint * slopeV;
            matrix[12] = shift;
            matrix[10] = 1.0f;
            matrix[14] = 0.5f * shift * slopeU;
            matrix[15] = 1;
            std::vector<float> values(depthSize * depthSize);
            for (int y = 0; y < depthSize; ++y)
                for (int x = 0; x < depthSize; ++x)
                    values[y * depthSize + x] = 0.5f + slopeU * ((x + 0.5f) / depthSize - 0.5f) +
                                                slopeV * ((y + 0.5f) / depthSize - 0.5f) -
                                                (occluder && x < depthSize / 2 ? separation : 0) -
                                                (x >= depthSize / 2 ? fold * ((x + 0.5f) / depthSize - 0.5f) : 0);
            depths[cascade] = Texture(DXGI_FORMAT_R32_FLOAT, depthSize, values.data());
        }
    }
    bool EnableMultisampling()
    {
        UINT levels = 0;
        Require(SUCCEEDED(backend.Device()->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 8, &levels)),
                "multisample query failed");
        if (!levels)
            return false;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = width;
        desc.Height = height;
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 8;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        Require(SUCCEEDED(backend.Device()->CreateTexture2D(&desc, nullptr, &multisampleColor)), "MSAA texture failed");
        Require(SUCCEEDED(backend.Device()->CreateRenderTargetView(multisampleColor.Get(), nullptr, &multisampleView)),
                "MSAA target failed");
        return true;
    }
    void BeginFrame()
    {
        Require(backend.BeginFrame(), "begin frame failed");
        if (multisampleView)
        {
            auto *target = multisampleView.Get();
            backend.Context()->OMSetRenderTargets(1, &target, nullptr);
        }
    }
    void Clear()
    {
        backend.Clear(0, 0, 0, 1);
        if (multisampleView)
        {
            const float black[]{0, 0, 0, 1};
            backend.Context()->ClearRenderTargetView(multisampleView.Get(), black);
        }
    }
    void Draw()
    {
        ID3D11ShaderResourceView *views[]{depths[0].Get(), depths[1].Get(), depths[2].Get()};
        renderer.SetShadowTextures(views);
        BeginFrame();
        Clear();
        renderer.Draw(backend.Context(), mesh, constants, frameLights, batches, false, &textures);
    }
    void DrawFallback()
    {
        if (!fallbackShader)
            Require(Priston::Render::CreateD3D11PixelShader(backend.Device(),
                        Priston::Render::CompiledShaders::StageFragmentCompatible, &fallbackShader),
                    "SM4.0 fallback shader creation failed");
        // Reuse the production draw's bindings, replacing only its pixel shader.
        // This exercises the FL10.0 path even on a gather-capable GPU.
        Clear();
        backend.Context()->PSSetShader(fallbackShader.Get(), nullptr, 0);
        backend.Context()->DrawIndexed(3, 0, 0);
    }
    std::vector<unsigned char> Pixels()
    {
        Microsoft::WRL::ComPtr<ID3D11Resource> source;
        backend.BackBufferView()->GetResource(&source);
        if (multisampleColor)
            backend.Context()->ResolveSubresource(source.Get(), 0, multisampleColor.Get(), 0,
                                                  DXGI_FORMAT_R8G8B8A8_UNORM);
        if (!readback)
        {
            D3D11_TEXTURE2D_DESC desc{};
            static_cast<ID3D11Texture2D *>(source.Get())->GetDesc(&desc);
            desc.Usage = D3D11_USAGE_STAGING;
            desc.BindFlags = desc.MiscFlags = 0;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            Require(SUCCEEDED(backend.Device()->CreateTexture2D(&desc, nullptr, &readback)), "readback failed");
        }
        backend.Context()->CopyResource(readback.Get(), source.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        Require(SUCCEEDED(backend.Context()->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)),
                "readback map failed");
        std::vector<unsigned char> pixels(width * height * 4);
        for (int y = 0; y < height; ++y)
            std::copy_n(static_cast<const unsigned char *>(mapped.pData) + y * mapped.RowPitch, width * 4,
                        pixels.data() + y * width * 4);
        backend.Context()->Unmap(readback.Get(), 0);
        return pixels;
    }

    std::uint64_t Hash(const std::vector<unsigned char> &pixels)
    {
        std::uint64_t value = 1469598103934665603ull;
        for (auto byte : pixels)
            value = (value ^ byte) * 1099511628211ull;
        return value;
    }
    void Shutdown()
    {

        projected.Shutdown();
        mesh.Shutdown();
        renderer.Shutdown();
        backend.Shutdown();
    }
    void RasterizedPlane(const POINT3D &focus, float radius, float depthExtent, bool skinned)
    {
        const float origin[]{float(focus.x) / fONE, float(focus.y) / fONE, float(focus.z) / fONE};
        D3D11ShadowMap maps;
        Require(maps.Initialize(backend.Device(), 3072), "shadow map allocation failed");
        std::vector<WorldVertex> vertices(4);
        for (int i = 0; i < 4; ++i)
        {
            vertices[i].x = origin[0] + ((i & 1) ? 30.0f : -30.0f);
            vertices[i].y = origin[1] + ((i & 2) ? 30.0f : -30.0f);
            vertices[i].z = origin[2];
            for (auto &light : vertices[i].light)
                light = 255;
        }
        MeshBatch batch{};
        batch.indexCount = 6;
        batch.descriptor.textureCount = 1;
        batch.descriptor.cullMode = CullMode::None;
        batch.descriptor.writesDepth = true;
        StageMesh source;
        std::vector<unsigned> indices{0, 1, 2, 2, 1, 3};
        std::vector<MeshBatch> geometry{batch};
        Require(source.SetData(vertices, indices, geometry), "rasterized mesh failed");
        D3D11Mesh plane;
        Require(plane.Upload(backend.Device(), source), "rasterized upload failed");
        std::array<SkinnedVertex, 4> skinVertices{};
        for (int i = 0; i < 4; ++i)
        {
            skinVertices[i].position[0] = (i & 1) ? 30.0f : -30.0f;
            skinVertices[i].position[1] = (i & 2) ? 30.0f : -30.0f;
            skinVertices[i].weights[0] = 1;
            for(auto &channel : skinVertices[i].light) channel = 255;
        }
        Microsoft::WRL::ComPtr<ID3D11Buffer> skinBuffer;
        D3D11_BUFFER_DESC skinDesc{};
        skinDesc.ByteWidth = sizeof(skinVertices);
        skinDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA skinData{skinVertices.data(), 0, 0};
        Require(SUCCEEDED(backend.Device()->CreateBuffer(&skinDesc, &skinData, &skinBuffer)), "skin buffer failed");
        float palette[16]{};
        for (int i = 0; i < 4; ++i)
            palette[5 * i] = 1;
        std::copy_n(origin, 3, palette + 12);
        ActorNormalMatrix lighting{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
        // A nearby opaque parallel surface must retain its contact shadow.
        // The former analytic fixture placed its blocker 0.15 normalized
        // depth units away (540 world units in the near cascade).
        std::vector<WorldVertex> blockerVertices(4);
        for (int i = 0; i < 4; ++i)
        {
            blockerVertices[i].x = origin[0] + ((i & 1) ? 30.0f : -30.0f);
            blockerVertices[i].y = origin[1] + ((i & 2) ? 30.0f : -30.0f);
            blockerVertices[i].z = origin[2] - 0.25f;
        }
        StageMesh blockerSource;
        std::vector<unsigned> blockerIndices{0, 1, 2, 2, 1, 3};
        std::vector<MeshBatch> blockerGeometry{batch};
        Require(blockerSource.SetData(blockerVertices, blockerIndices, blockerGeometry), "blocker mesh failed");
        D3D11Mesh blocker;
        Require(blocker.Upload(backend.Device(), blockerSource), "blocker upload failed");
        std::vector<ShadowBatchState> casters(1);
        casters[0].geometry = batch;
        casters[0].hasBaseTexture = true;
        batches[0].geometry = batch;
        batches[0].alphaTest = false;
        Alpha(0);
        constants = {};
        constants.worldViewProjection[0] = constants.worldViewProjection[5] = 1.0f / 32;
        constants.worldViewProjection[12] = -origin[0] / 32;
        constants.worldViewProjection[13] = -origin[1] / 32;
        constants.worldViewProjection[10] = 0.01f;
        constants.worldViewProjection[14] = 0.5f - origin[2] * 0.01f;
        constants.worldViewProjection[15] = 1;
        std::copy_n(origin, 3, constants.shadowReceiverOrigin);
        constants.shadowParameters[0] = 0.65f;
        constants.shadowParameters[1] = receiverBias;
        std::fill_n(constants.shadowCascadeTexel, 3, 1.0f / 3072);
        constants.shadowParameters[3] = 3;
        constants.shadowCascadeCoverage[0] = constants.shadowCascadeCoverage[1] = constants.shadowCascadeCoverage[2] =
            0.9f;
        constants.shadowCascadeCoverage[3] = 0.08f;
        const auto drawReceiver = [&]() {
            if (skinned)
                renderer.DrawSkinned(backend.Context(), skinBuffer.Get(), plane.IndexBuffer(), batches, palette,
                                     &lighting, 1, constants, {}, origin, false, &textures);
            else
                renderer.Draw(backend.Context(), plane, constants, {}, batches, false, &textures);
        };
        for (float z : {-0.5f, -0.01f, 0.5f, 0.1f, 0.01f, 0.001f, 0.0001f})
        {
            BeginFrame();
            const float sun[]{0.7f, 0.5f, -z};
            StageShaderConstants caster{};
            BuildDirectionalLightViewProjection(caster.worldViewProjection, sun, focus, radius, depthExtent, 3072,
                                                nullptr);
            for (unsigned c = 0; c < 3; ++c)
            {
                maps.BeginCascade(backend.Context(), c);
                if (skinned)
                    renderer.DrawSkinnedShadow(backend.Context(), skinBuffer.Get(), plane.IndexBuffer(), casters,
                                               palette, 1, caster, &textures);
                else
                    renderer.DrawShadow(backend.Context(), plane, caster, casters, &textures);
                std::copy_n(caster.worldViewProjection, 16, constants.lightViewProjection[c]);
            }
            maps.EndCascades(backend.Context());
            renderer.SetShadowTextures(maps.DepthViews());
            Clear();
            drawReceiver();
            const auto pixels = Pixels();
            int darkest = 255;
            for (int y = height / 4; y < 3 * height / 4; ++y)
                for (int x = width / 4; x < 3 * width / 4; ++x)
                    darkest = std::min(darkest, int(pixels[(y * width + x) * 4]));
            std::printf("rasterized z=%g darkest=%d\n", z, darkest);
            const float cosine = z / std::sqrt(0.7f * 0.7f + 0.5f * 0.5f + z * z);
            const float t = std::clamp(cosine, 0.0f, 1.0f);
            const int expected = int(std::lround(255 * (0.35f + 0.65f * t)));
            CheckShadow(std::abs(darkest - expected) <= 2, "rasterized plane differs from geometric horizon");
        }
        for (const auto sun : {std::array<float, 3>{0, 0, -1}, {0.2f, 0.1f, -1}})
        {
            StageShaderConstants caster{};
            BuildDirectionalLightViewProjection(caster.worldViewProjection, sun.data(), focus, radius, depthExtent,
                                                3072, nullptr);
            for (unsigned c = 0; c < 3; ++c)
            {
                maps.BeginCascade(backend.Context(), c);
                renderer.DrawShadow(backend.Context(), blocker, caster, casters, &textures);
                std::copy_n(caster.worldViewProjection, 16, constants.lightViewProjection[c]);
            }
            maps.EndCascades(backend.Context());
            renderer.SetShadowTextures(maps.DepthViews());
            Clear();
            drawReceiver();
            const auto pixels = Pixels();
            const int center = pixels[(height / 2 * width + width / 2) * 4];
            std::printf("contact blocker gap=0.25 sunX=%g radius=%g intensity=%d\n", sun[0], radius, center);
            CheckShadow(center < 120, "depth bias erased a nearby opaque blocker");
        }
    }
};
} // namespace

int main(int argc, char **argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    LampAssetDirectory() = TakeArgument(argc, argv, "--lamp-assets");
    if (argc == 2 && std::string(argv[1]) == "--legacy-bias")
        receiverBias = 0.00022f;
    const int width = 128, height = 128;
    auto window = CreateWindowExW(0, L"STATIC", L"Shadow receivers", WS_OVERLAPPEDWINDOW, 0, 0, width, height, nullptr,
                                  nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window)
        return 77;
    int result = 0;
    try
    {
        CheckOptionalShadowAllocation(window);
        Fixture fixture;
        fixture.Initialize(window, width, height);
        CheckLocalLighting(fixture);
        CheckEnvironmentLighting(fixture);
        CheckSoftShadows(fixture);
        CheckShadowCrease(fixture);
        CheckActorOutline(fixture);
        CheckActorEquipmentOverlay(fixture);
        CheckProjectedMaterials(fixture);
        CheckPostProcessResources(fixture);
        CheckPointShadowReceivers(fixture);
        CheckPointShadowReceiverPlane(fixture);
        CheckOutdoorLampReceivers(fixture);
        CheckPointShadowTargets(fixture.backend, fixture.renderer);
        CheckBackFacingCoverage(fixture);
        // Check slopes and subtexel motion at normal and tiny cascade footprints.
        // Surviving alpha samples must match the same fully opaque receiver.
        for (float scale : {0.8f, 0.0001f})
            for (float shift : {-0.003f, 0.0f, 0.003f})
            {
                fixture.Plane(0.5f, -0.2f, scale, shift, false);
                fixture.Alpha(0);
                fixture.Draw();
                const auto opaque = fixture.Pixels();
                fixture.Alpha(1);
                fixture.Draw();
                const auto cutout = fixture.Pixels();
                unsigned lit = 0, holes = 0;
                const int expected = int(std::lround(255 * (0.35f + 0.65f / std::sqrt(1 + 0.0725f * scale * scale))));
                int darkest = 255;
                for (std::size_t i = 0; i < opaque.size(); i += 4)
                    darkest = std::min(darkest, int(opaque[i]));
                for (int y = height / 4; y < height * 3 / 4; ++y)
                    for (int x = width / 4; x < width * 3 / 4; ++x)
                    {
                        const auto i = std::size_t(y * width + x) * 4;
                        Require(std::abs(int(opaque[i]) - expected) <= 1, "sloped receiver self-shadowed");
                        if (!cutout[i])
                            ++holes;
                        if (cutout[i])
                        {
                            ++lit;
                            Require(std::abs(int(cutout[i]) - int(opaque[i])) <= 1,
                                    "alpha discard damaged receiver derivatives");
                        }
                    }
                Require(lit > 0 && holes > 0, "alpha fixture must contain both holes and surviving samples");
                Require(std::abs(darkest - expected) <= 1, "receiver slope changed with subtexel projection motion");
                std::printf("darkest=%d\n", darkest);
                std::printf("plane scale=%.4f shift=%.3f opaque=%llu cutout=%llu\n", scale, shift,
                            (unsigned long long)fixture.Hash(opaque), (unsigned long long)fixture.Hash(cutout));
            }
        // A nearby blocker on a grazing receiver must not disappear as the
        // sampling grid moves. One reference for four bilinear comparisons
        // cannot compensate the different receiver depth at each texel.
        for (float shift : {-0.003f, 0.0f, 0.003f})
        {
            fixture.Plane(5.0f, -0.2f, 0.08f, shift, true, 0.0004f);
            fixture.Alpha(0);
            fixture.Draw();
            const auto contact = fixture.Pixels();
            const int shadowed = contact[(height / 2 * width + width / 4) * 4];
            const int lit = contact[(height / 2 * width + width * 3 / 4) * 4];
            std::printf("sloped contact shift=%g shadow=%d lit=%d\n", shift, shadowed, lit);
            CheckShadow(shadowed < 120 && lit > 250, "bilinear comparison erased a sloped contact shadow");
            fixture.DrawFallback();
            const auto fallback = fixture.Pixels();
            for (std::size_t i = 0; i < contact.size(); ++i)
                Require(std::abs(int(contact[i]) - int(fallback[i])) <= 1,
                        "SM4.0 fallback differs from the gather receiver");
        }
        // A plane viewed from its unlit side must remain shadowed even when
        // it is also the nearest surface in the light's depth map.
        for (float cosine : {-0.2f, -0.01f, 0.0f, 0.01f, 0.025f, 0.04f, 0.05f, 0.2f})
        {
            fixture.Plane(1.0f, 0.0f, 0.08f, 0.0f, false);
            fixture.Alpha(0);
            for (int cascade = 0; cascade < 3; ++cascade)
            {
                auto *matrix = fixture.constants.lightViewProjection[cascade];
                matrix[10] = 0.04f * cosine / std::sqrt(1.0f - cosine * cosine);
                matrix[14] = 0.5f - 0.5f * matrix[10];
            }
            fixture.Draw();
            const auto pixels = fixture.Pixels();
            const float t = std::clamp(cosine, 0.0f, 1.0f);
            const int expected = int(std::lround(255 * (0.35f + 0.65f * t)));
            Require(std::abs(int(pixels[(height / 2 * width + width / 2) * 4]) - expected) <= 2,
                    "geometric horizon leaked sunlight or changed abruptly");
        }
        // Smooth handoff from a shadowed near cascade to a lit middle cascade.
        fixture.Plane(0, 0, 0.8f, 0, false);
        fixture.Alpha(0);
        for (int cascade = 0; cascade < 3; ++cascade)
        {
            auto *matrix = fixture.constants.lightViewProjection[cascade];
            std::fill(matrix, matrix + 16, 0.0f);
            matrix[14] = 0.5f;
            matrix[15] = 1;
            const float depth = cascade == 0 ? 0.25f : 1.0f;
            fixture.depths[cascade] = fixture.Texture(DXGI_FORMAT_R32_FLOAT, 1, &depth);
        }
        int previous = -1;
        for (unsigned step = 0; step <= 41; ++step)
        {
            fixture.constants.lightViewProjection[0][12] = 0.819f + step * 0.002f;
            fixture.Draw();
            const auto pixels = fixture.Pixels();
            const auto *pixel = pixels.data() + (height / 2 * width + width / 2) * 4;
            Require(pixel[0] >= previous && (previous < 0 || pixel[0] - previous <= 9),
                    "cascade transition jumped or reversed");
            previous = pixel[0];
        }
        Require(previous == 255, "cascade handoff did not reach the lit receiver");
        fixture.Plane(0.5f, -0.2f, 0.8f, 0, true);
        fixture.Alpha(0);
        fixture.Draw();
        const auto separated = fixture.Pixels();
        Require(separated[(height / 2 * width + width / 4) * 4] < 120 &&
                    separated[(height / 2 * width + width * 3 / 4) * 4] > 250,
                "receiver bias erased a separated caster");
        for (unsigned alpha = 0; alpha < 3; ++alpha)
        {
            fixture.Alpha(alpha);
            fixture.Draw();
            std::printf("alpha=%u hash=%llu\n", alpha, (unsigned long long)fixture.Hash(fixture.Pixels()));
        }
        for (unsigned samples : {1u, 8u})
        {
            if (samples == 8 && !fixture.EnableMultisampling())
            {
                std::printf("MSAA 8x unsupported; single-sample checks completed\n");
                continue;
            }
            std::printf("samples=%u\n", samples);
            for (const POINT3D focus : {POINT3D{}, POINT3D{-2592 * fONE, 327 * fONE, -18566 * fONE}})
                for (bool skinned : {false, true})
                    for (const auto cascade : {std::array<float, 2>{384, 1800}, {1344, 3200}, {5376, 7000}})
                    {
                        std::printf("world origin=(%d,%d,%d) radius=%g skinned=%d\n", focus.x, focus.y, focus.z,
                                    cascade[0], skinned);
                        fixture.RasterizedPlane(focus, cascade[0], cascade[1], skinned);
                    }
        }
        fixture.Shutdown();
        Require(shadowFailures == 0, "rasterized shadow regressions failed");
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        result = 1;
    }
    DestroyWindow(window);
    return result;
}
