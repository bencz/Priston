#include "render/backends/vulkan/VulkanRenderBackend.h"
#include "render/backends/vulkan/VulkanPointShadowAtlas.h"
#include "render/backends/vulkan/VulkanShadowMap.h"
#include "render/backends/vulkan/VulkanStageRenderer.h"
#include "render/backends/vulkan/VulkanProjectedPrimitiveRenderer.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "LocalLightingChecks.h"
#include "PointShadowReceiverChecks.h"
#include "EnvironmentLightingChecks.h"
#include "SoftShadowChecks.h"
#include "ActorPresentationChecks.h"
#include "ProjectedMaterialChecks.h"
#include "OptionalShadowAllocationChecks.h"
#include "PostAntiAliasingChecks.h"
#include "PostProcessResourceChecks.h"
#include "RenderEvidence.h"
#include "RenderTestMain.h"
#include "render/scene/RenderMath.h"
#include "render/scene/PointShadow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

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
    if(!value)
    {
        std::fprintf(stderr, "%s\n", message);
        ++shadowFailures;
    }
}
void Require(bool value, const char *message)
{
    if(!value)
        throw std::runtime_error(message);
}

using ImagePointer = std::unique_ptr<Vulkan::Image>;

ImagePointer UploadTexture(Vulkan::Device &device, VkFormat format, int width, int height, std::uint32_t layers,
    std::uint32_t texelBytes, const void *pixels)
{
    Vulkan::ImageDesc desc;
    desc.format = format;
    desc.width = static_cast<std::uint32_t>(width);
    desc.height = static_cast<std::uint32_t>(height);
    desc.layers = layers;
    desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    auto image = device.CreateImage(desc, "test texture");
    Require(image != nullptr, "test texture allocation failed");
    const std::size_t layerBytes = static_cast<std::size_t>(width) * height * texelBytes;
    for(std::uint32_t layer = 0; layer < layers; ++layer)
        device.Immediate().UploadImage(*image, 0, layer, static_cast<const unsigned char *>(pixels) + layer * layerBytes,
            layerBytes);
    device.Immediate().TransitionForSampling(*image);
    return image;
}

// The point atlas's faces keep their own depth; a dynamic caster lands on its
// face only and rectangle restores rewrite static depth inside their bounds.
void CheckPointShadowTargets(VulkanRenderBackend &backend, VulkanStageRenderer &renderer)
{
    VulkanPointShadowAtlas atlas;
    Require(atlas.Initialize(backend.Device(), 256), "point atlas allocation failed");
    const float positionRange[4] = {0, 0, 0, 500};
    std::vector<std::unique_ptr<VulkanMesh>> meshes;
    const auto drawQuad = [&](unsigned face, float depth)
    {
        StageShaderConstants constants{};
        Require(BuildPointShadowMatrix(constants.worldViewProjection, positionRange, face),
            "point caster projection failed");
        const auto *matrix = constants.worldViewProjection;
        const float corners[4][2] = {{-20, -20}, {20, -20}, {-20, 20}, {20, 20}};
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
        meshes.push_back(std::make_unique<VulkanMesh>());
        Require(meshes.back()->Upload(backend.Device(), source), "point caster upload failed");
        renderer.DrawShadow(backend.Context(), *meshes.back(), constants, {});
    };
    const auto faceDepth = [](unsigned slot, unsigned face) { return 80.0f + slot * 20.0f + face * 5.0f; };
    atlas.BeginPass(backend.Context());
    renderer.BeginShadowPass(*backend.Context());
    for(unsigned int slot = 0; slot < kPointShadowLightCount; ++slot)
        for(unsigned int face = 0; face < kPointShadowFaceCount; ++face)
        {
            atlas.BeginFace(backend.Context(), slot, face);
            drawQuad(face, faceDepth(slot, face));
        }
    renderer.EndShadowPass(backend.Context());
    atlas.EndPass(backend.Context());

    Vulkan::Image &depth = *atlas.View();
    Require(depth.Desc().width == 256 && depth.Desc().height == 256 &&
        depth.Desc().layers == kPointShadowLightCount * kPointShadowFaceCount, "point atlas dimensions changed");
    const auto centerDepth = [&](unsigned slot, unsigned face)
    {
        std::vector<unsigned char> bytes;
        Require(backend.Device()->ReadImage(depth, 0, PointShadowFaceSlice(slot, face), bytes), "point depth read failed");
        float value = 0;
        std::memcpy(&value, bytes.data() + (128 * 256 + 128) * sizeof(float), sizeof(float));
        return value;
    };
    const auto expected = [](float distance) {
        return 500.0f / (500.0f - kPointShadowNearPlane) * (1.0f - kPointShadowNearPlane / distance);
    };
    bool correct = true;
    for(unsigned int slot = 0; slot < kPointShadowLightCount; ++slot)
        for(unsigned int face = 0; face < kPointShadowFaceCount; ++face)
            correct = correct && std::fabs(centerDepth(slot, face) - expected(faceDepth(slot, face))) < 0.00001f;
    Require(correct, "point faces overwrote neighbors or used an incorrect projection");
    // Redrawing a face replaces its casters: a moved caster leaves no trace of
    // its previous position and the other faces keep theirs.
    atlas.BeginPass(backend.Context());
    renderer.BeginShadowPass(*backend.Context());
    atlas.BeginFace(backend.Context(), 3, 2);
    drawQuad(2, 40.0f);
    renderer.EndShadowPass(backend.Context());
    atlas.EndPass(backend.Context());
    Require(std::fabs(centerDepth(3, 2) - expected(40.0f)) < 0.00001f &&
        std::fabs(centerDepth(3, 1) - expected(faceDepth(3, 1))) < 0.00001f &&
        std::fabs(centerDepth(2, 2) - expected(faceDepth(2, 2))) < 0.00001f, "redrawing a face changed another face");
    atlas.BeginPass(backend.Context());
    atlas.BeginFace(backend.Context(), 3, 2);
    atlas.EndPass(backend.Context());
    Require(centerDepth(3, 2) == 1.0f, "a face redrawn without casters kept a removed caster");
    for(auto &mesh : meshes)
        mesh->Shutdown();
    atlas.Shutdown();
}

// The device's backend as the shared checks see it: their back buffer is the
// fixture's own target.
struct TargetBackend
{
    VulkanRenderBackend vulkan;
    Vulkan::Image *target = nullptr;
    Vulkan::Device *Device() { return vulkan.Device(); }
    Vulkan::Context *Context() { return vulkan.Context(); }
    Vulkan::Image *BackBufferView() { return target; }
};

// Draws into an owned RGBA8 target with its own depth, outside the swap
// chain's frames: every readback submits and waits.
struct Fixture
{
    TargetBackend backend;
    VulkanStageRenderer renderer;
    VulkanProjectedPrimitiveRenderer projected;
    VulkanMesh mesh;
    ImagePointer target, targetDepth, multisampleTarget, multisampleDepth, readTarget;
    ImagePointer color, depths[3], pointAtlas;
    std::vector<ImagePointer> projectedImages;
    std::vector<WorldBatchState> batches{1};
    std::vector<VulkanBatchTextureSet> textures{1};
    StageShaderConstants constants{};
    FramePointLights frameLights{};
    int width = 128, height = 128;
    static constexpr int depthSize = 256;

    Vulkan::Device &Device() { return *backend.Device(); }
    Vulkan::Context &Context() { return *backend.Context(); }

    ImagePointer Target(VkFormat format, VkSampleCountFlagBits samples, VkImageUsageFlags usage, const char *name)
    {
        Vulkan::ImageDesc desc;
        desc.format = format;
        desc.width = static_cast<std::uint32_t>(width);
        desc.height = static_cast<std::uint32_t>(height);
        desc.samples = samples;
        desc.usage = usage;
        auto image = Device().CreateImage(desc, name);
        Require(image != nullptr, "test target allocation failed");
        return image;
    }
    VkFormat DepthFormat() { return backend.vulkan.BackBufferDepth()->Desc().format; }

    void Initialize(Priston::Platform::NativeWindowHandle window, int w, int h)
    {
        width = w;
        height = h;
        Require(backend.vulkan.Initialize(window, w, h, false) && renderer.Initialize(backend.Device()), "renderer failed");
        Require(projected.Initialize(backend.Device()), "projected renderer failed");
        constexpr VkImageUsageFlags kColor = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
            VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        target = Target(VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT, kColor, "receiver target");
        backend.target = target.get();
        targetDepth = Target(DepthFormat(), VK_SAMPLE_COUNT_1_BIT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, "receiver depth");
        ShadingNormal(0.0f, 0.0f, 0.0f);
        MeshBatch batch{};
        batch.indexCount = 3;
        batch.descriptor.textureCount = 1;
        batch.descriptor.cullMode = CullMode::None;
        batches[0].geometry = batch;
        batches[0].baseTextureCount = 1;
        batches[0].texturePresent[0] = true;
        batches[0].alphaTest = true;

        for(int i = 0; i < 4; ++i)
            constants.worldViewProjection[i * 5] = 1;
        constants.alphaRef = 0.5f;
        // The High preset's 5x5 tent filter.
        constants.rayTracing[1] = 1.0f;
        constants.shadowParameters[0] = 0.65f;
        constants.shadowParameters[1] = receiverBias;
        std::fill_n(constants.shadowCascadeTexel, 3, 1.0f / depthSize);
        constants.shadowParameters[3] = 3;
        constants.shadowCascadeCoverage[0] = constants.shadowCascadeCoverage[1] = constants.shadowCascadeCoverage[2] =
            0.9f;
        constants.shadowCascadeCoverage[3] = 0.08f;
    }
    template<std::size_t N>
    void DrawProjected(const std::array<ProjectedPrimitiveVertex, N> &vertices, const ProjectedPrimitiveState &state,
        const std::array<std::array<unsigned char, 4>, 8> &colors, float alphaRef,
        UiBlendMode blend = UiBlendMode::Opaque, UiDepthMode depth = UiDepthMode::Off, bool clear = true,
        const DecodedImage *texture = nullptr)
    {
        UiTexture images[8]{};
        const UiTexture *bindings[8]{};
        for(unsigned i = 0; i < 8; ++i)
        {
            const bool image = i == 0 && texture;
            const int size = image ? texture->width : 1;
            projectedImages.push_back(UploadTexture(Device(), VK_FORMAT_R8G8B8A8_UNORM, size, image ? texture->height : 1,
                1, 4, image ? texture->rgba.data() : colors[i].data()));
            images[i].image = std::shared_ptr<Vulkan::Image>(projectedImages.back().get(), [](Vulkan::Image *) {});
            images[i].width = images[i].height = 1;
            bindings[i] = &images[i];
        }
        if(clear) { BeginFrame(); Clear(); }
        projected.BeginPass();
        projected.Draw(backend.Context(), vertices.data(), vertices.size(), bindings, state, blend, depth, alphaRef,
            width, height);
        projected.EndPass(backend.Context());
    }
    DepthVisibilityRequest PrepareVisibility(std::uint64_t key)
    {
        return projected.PrepareDepthVisibility(backend.Context(), key);
    }
    void IssueVisibility(const DepthVisibilityProbe &probe) { projected.IssueDepthVisibility(backend.Context(), probe); }
    // Test-only completion: submits and waits for the recorded work.
    void FinishVisibility() { Device().Flush(); }
    void Alpha(unsigned mode)
    {
        std::array<unsigned char, 64 * 64 * 4> pixels;
        for(unsigned y = 0; y < 64; ++y)
            for(unsigned x = 0; x < 64; ++x)
            {
                auto *pixel = &pixels[(y * 64 + x) * 4];
                pixel[0] = pixel[1] = pixel[2] = 255;
                pixel[3] = (mode == 0 || (mode == 1 ? (x + y) % 2 == 0 : x % 8 == 0 && y % 8 == 0)) ? 255 : 0;
            }
        ColorPixels(pixels.data(), 64);
    }
    void ColorPixels(const unsigned char *pixels, int size)
    {
        color = UploadTexture(Device(), VK_FORMAT_R8G8B8A8_UNORM, size, size, 1, 4, pixels);
        textures[0].stages[0] = color.get();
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
        Vulkan::Buffer vertex, index;
        Require(Device().CreateBuffer(vertex, sizeof(source.vertices), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true,
            "skinned receiver vertices") && Device().CreateBuffer(index, sizeof(source.indices),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT, true, "skinned receiver indices"), "skinned receiver buffers failed");
        std::memcpy(vertex.mapped, source.vertices.data(), sizeof(source.vertices));
        std::memcpy(index.mapped, source.indices.data(), sizeof(source.indices));
        BeginFrame();
        Clear();
        renderer.DrawSkinned(backend.Context(), vertex.buffer, index.buffer, batches, source.palette,
            &source.lighting, 1, constants, {}, source.anchor, false, &textures);
        Device().DestroyBuffer(vertex);
        Device().DestroyBuffer(index);
    }
    void PointAtlas(unsigned slot, unsigned face)
    {
        constexpr unsigned resolution = 8;
        std::vector<float> pixels(resolution * resolution * kPointShadowLightCount * kPointShadowFaceCount, 1.0f);
        std::fill_n(pixels.begin() + PointShadowFaceSlice(slot, face) * resolution * resolution,
            resolution * resolution, 0.0f);
        PointAtlasData(resolution, pixels);
    }
    void PointAtlasData(unsigned resolution, const std::vector<float> &pixels)
    {
        pointAtlas = UploadTexture(Device(), VK_FORMAT_R32_SFLOAT, static_cast<int>(resolution),
            static_cast<int>(resolution), kPointShadowLightCount * kPointShadowFaceCount, sizeof(float), pixels.data());
        renderer.SetPointShadowTexture(pointAtlas.get());
    }
    // Rows are stored top-down, as in Direct3D.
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
        for(auto &v : vertices)
        {
            v.z = 0.5f;
            v.nx = x;
            v.ny = y;
            v.nz = z;
            for(auto &value : v.light)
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
        for(int cascade = 0; cascade < 3; ++cascade)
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
            for(int y = 0; y < depthSize; ++y)
                for(int x = 0; x < depthSize; ++x)
                    values[y * depthSize + x] = 0.5f + slopeU * ((x + 0.5f) / depthSize - 0.5f) +
                        slopeV * ((y + 0.5f) / depthSize - 0.5f) -
                        (occluder && x < depthSize / 2 ? separation : 0) -
                        (x >= depthSize / 2 ? fold * ((x + 0.5f) / depthSize - 0.5f) : 0);
            depths[cascade] = UploadTexture(Device(), VK_FORMAT_R32_SFLOAT, depthSize, depthSize, 1, sizeof(float),
                values.data());
        }
    }
    void DepthValue(int cascade, float depth)
    {
        depths[cascade] = UploadTexture(Device(), VK_FORMAT_R32_SFLOAT, 1, 1, 1, sizeof(float), &depth);
    }
    bool EnableMultisampling()
    {
        if(Device().MaxSamples(VK_FORMAT_R8G8B8A8_UNORM, DepthFormat()) < VK_SAMPLE_COUNT_8_BIT)
            return false;
        multisampleTarget = Target(VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_8_BIT,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            "receiver MSAA target");
        multisampleDepth = Target(DepthFormat(), VK_SAMPLE_COUNT_8_BIT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, "receiver MSAA depth");
        return true;
    }
    void BeginFrame()
    {
        renderer.BeginFrame();
        const Vulkan::RenderTarget colorTarget{multisampleTarget ? multisampleTarget.get() : target.get()};
        const Vulkan::RenderTarget depthTarget{multisampleDepth ? multisampleDepth.get() : targetDepth.get()};
        Context().SetRenderTargets(&colorTarget, 1, &depthTarget);
        Context().SetViewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
        Context().SetScissor(0, 0, width, height);
    }
    void Clear()
    {
        const float black[4]{0, 0, 0, 1};
        Context().ClearColor(0, black);
        Context().ClearDepth(1.0f);
    }
    void Draw()
    {
        Vulkan::Image *views[]{depths[0].get(), depths[1].get(), depths[2].get()};
        renderer.SetShadowTextures(views);
        BeginFrame();
        Clear();
        renderer.Draw(backend.Context(), mesh, constants, frameLights, batches, false, &textures);
    }
    // Reads the target and keeps it bound, as a Direct3D readback would.
    std::vector<unsigned char> Pixels()
    {
        const auto saved = Context().SaveTargets();
        Context().SetRenderTargets(nullptr, 0, nullptr);
        if(multisampleTarget)
            Context().ResolveImage(*multisampleTarget, *target);
        std::vector<unsigned char> pixels;
        Require(Device().ReadImage(*target, 0, 0, pixels) && pixels.size() == std::size_t(width) * height * 4,
            "readback failed");
        Context().RestoreTargets(saved);
        return pixels;
    }

    std::uint64_t Hash(const std::vector<unsigned char> &pixels)
    {
        std::uint64_t value = 1469598103934665603ull;
        for(auto byte : pixels)
            value = (value ^ byte) * 1099511628211ull;
        return value;
    }
    void Shutdown()
    {
        Device().Flush();
        projectedImages.clear();
        color.reset();
        pointAtlas.reset();
        for(auto &depth : depths)
            depth.reset();
        target.reset();
        targetDepth.reset();
        multisampleTarget.reset();
        multisampleDepth.reset();
        projected.Shutdown();
        mesh.Shutdown();
        renderer.Shutdown();
        backend.vulkan.Shutdown();
    }
    void RasterizedPlane(const POINT3D &focus, float radius, float depthExtent, bool skinned)
    {
        const float origin[]{float(focus.x) / fONE, float(focus.y) / fONE, float(focus.z) / fONE};
        VulkanShadowMap maps;
        Require(maps.Initialize(backend.Device(), 3072), "shadow map allocation failed");
        std::vector<WorldVertex> vertices(4);
        for(int i = 0; i < 4; ++i)
        {
            vertices[i].x = origin[0] + ((i & 1) ? 30.0f : -30.0f);
            vertices[i].y = origin[1] + ((i & 2) ? 30.0f : -30.0f);
            vertices[i].z = origin[2];
            for(auto &light : vertices[i].light)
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
        VulkanMesh plane;
        Require(plane.Upload(backend.Device(), source), "rasterized upload failed");
        std::array<SkinnedVertex, 4> skinVertices{};
        for(int i = 0; i < 4; ++i)
        {
            skinVertices[i].position[0] = (i & 1) ? 30.0f : -30.0f;
            skinVertices[i].position[1] = (i & 2) ? 30.0f : -30.0f;
            skinVertices[i].weights[0] = 1;
            for(auto &channel : skinVertices[i].light) channel = 255;
        }
        Vulkan::Buffer skinBuffer;
        Require(Device().CreateBuffer(skinBuffer, sizeof(skinVertices), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true,
            "skin buffer"), "skin buffer failed");
        std::memcpy(skinBuffer.mapped, skinVertices.data(), sizeof(skinVertices));
        float palette[16]{};
        for(int i = 0; i < 4; ++i)
            palette[5 * i] = 1;
        std::copy_n(origin, 3, palette + 12);
        ActorNormalMatrix lighting{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
        // An opaque parallel surface four texels of the cascade away (one world
        // unit in the near cascade), beyond the normal offset's bias, must
        // retain its contact shadow.
        const float gap = 4.0f * 2.0f * radius / 3072.0f;
        std::vector<WorldVertex> blockerVertices(4);
        for(int i = 0; i < 4; ++i)
        {
            blockerVertices[i].x = origin[0] + ((i & 1) ? 30.0f : -30.0f);
            blockerVertices[i].y = origin[1] + ((i & 2) ? 30.0f : -30.0f);
            blockerVertices[i].z = origin[2] - gap;
        }
        StageMesh blockerSource;
        std::vector<unsigned> blockerIndices{0, 1, 2, 2, 1, 3};
        std::vector<MeshBatch> blockerGeometry{batch};
        Require(blockerSource.SetData(blockerVertices, blockerIndices, blockerGeometry), "blocker mesh failed");
        VulkanMesh blocker;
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
            if(skinned)
                renderer.DrawSkinned(backend.Context(), skinBuffer.buffer, plane.IndexBuffer(), batches, palette,
                    &lighting, 1, constants, {}, origin, false, &textures);
            else
                renderer.Draw(backend.Context(), plane, constants, {}, batches, false, &textures);
        };
        const auto drawCascades = [&](const float sun[3], const VulkanMesh &caster, bool skinnedCaster)
        {
            StageShaderConstants casterConstants{};
            BuildDirectionalLightViewProjection(casterConstants.worldViewProjection, sun, focus, radius, depthExtent,
                3072, nullptr);
            BeginFrame();
            for(unsigned c = 0; c < 3; ++c)
            {
                maps.BeginCascade(backend.Context(), c);
                renderer.BeginShadowPass(*backend.Context());
                if(skinnedCaster)
                    renderer.DrawSkinnedShadow(backend.Context(), skinBuffer.buffer, caster.IndexBuffer(), casters,
                        palette, 1, casterConstants, &textures);
                else
                    renderer.DrawShadow(backend.Context(), caster, casterConstants, casters, &textures);
                renderer.EndShadowPass(backend.Context());
                std::copy_n(casterConstants.worldViewProjection, 16, constants.lightViewProjection[c]);
            }
            maps.EndCascades(backend.Context());
            renderer.SetShadowTextures(maps.DepthViews());
            BeginFrame();
            Clear();
            drawReceiver();
            return Pixels();
        };
        for(float z : {-0.5f, -0.01f, 0.5f, 0.1f, 0.01f, 0.001f, 0.0001f})
        {
            const float sun[]{0.7f, 0.5f, -z};
            const auto pixels = drawCascades(sun, plane, skinned);
            int darkest = 255;
            for(int y = height / 4; y < 3 * height / 4; ++y)
                for(int x = width / 4; x < 3 * width / 4; ++x)
                    darkest = std::min(darkest, int(pixels[(y * width + x) * 4]));
            std::printf("rasterized z=%g darkest=%d\n", z, darkest);
            const float cosine = z / std::sqrt(0.7f * 0.7f + 0.5f * 0.5f + z * z);
            const float t = std::clamp(cosine, 0.0f, 1.0f);
            const int expected = int(std::lround(255 * (0.35f + 0.65f * t)));
            CheckShadow(std::abs(darkest - expected) <= 2, "rasterized plane differs from geometric horizon");
        }
        for(const auto sun : {std::array<float, 3>{0, 0, -1}, {0.2f, 0.1f, -1}})
        {
            const auto pixels = drawCascades(sun.data(), blocker, false);
            const int center = pixels[(height / 2 * width + width / 2) * 4];
            std::printf("contact blocker gap=%g sunX=%g radius=%g intensity=%d\n", gap, sun[0], radius, center);
            CheckShadow(center < 120, "depth bias erased a nearby opaque blocker");
        }
        Device().Flush();
        Device().DestroyBuffer(skinBuffer);
        blocker.Shutdown();
        plane.Shutdown();
        maps.Shutdown();
        Vulkan::Image *none[3]{};
        renderer.SetShadowTextures(none);
    }
};

void Run(Priston::Platform::NativeWindowHandle window, int width, int height)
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
    CheckPostAntiAliasing(fixture);
    CheckPointShadowReceivers(fixture);
    CheckPointShadowReceiverPlane(fixture);
    CheckOutdoorLampReceivers(fixture);
    CheckPointShadowTargets(fixture.backend.vulkan, fixture.renderer);
    CheckBackFacingCoverage(fixture);
    // Slopes and subtexel motion at normal and tiny cascade footprints; surviving
    // alpha samples must match the same fully opaque receiver.
    for(float scale : {0.8f, 0.0001f})
        for(float shift : {-0.003f, 0.0f, 0.003f})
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
            for(std::size_t i = 0; i < opaque.size(); i += 4)
                darkest = std::min(darkest, int(opaque[i]));
            for(int y = height / 4; y < height * 3 / 4; ++y)
                for(int x = width / 4; x < width * 3 / 4; ++x)
                {
                    const auto i = std::size_t(y * width + x) * 4;
                    Require(std::abs(int(opaque[i]) - expected) <= 1, "sloped receiver self-shadowed");
                    if(!cutout[i])
                        ++holes;
                    else
                    {
                        ++lit;
                        Require(std::abs(int(cutout[i]) - int(opaque[i])) <= 1,
                            "alpha discard damaged receiver derivatives");
                    }
                }
            Require(lit > 0 && holes > 0, "alpha fixture must contain both holes and surviving samples");
            Require(std::abs(darkest - expected) <= 1, "receiver slope changed with subtexel projection motion");
            std::printf("plane scale=%.4f shift=%.3f darkest=%d\n", scale, shift, darkest);
        }
    // A blocker four texels above a sloped receiver (one world unit in the
    // game's near cascade, beyond the normal offset's bias) must not disappear
    // as the sampling grid moves. A cascade of footprint f spans 2 / f world
    // units over Fixture::depthSize texels.
    const auto texelWorld = [](float footprint) { return 2.0f / footprint / Fixture::depthSize; };
    for(float shift : {-0.003f, 0.0f, 0.003f})
    {
        fixture.Plane(5.0f, -0.2f, 0.08f, shift, true, 4.0f * texelWorld(0.08f));
        fixture.Alpha(0);
        fixture.Draw();
        const auto contact = fixture.Pixels();
        const int shadowed = contact[(height / 2 * width + width / 4) * 4];
        const int lit = contact[(height / 2 * width + width * 3 / 4) * 4];
        std::printf("sloped contact shift=%g shadow=%d lit=%d\n", shift, shadowed, lit);
        CheckShadow(shadowed < 120 && lit > 250, "bilinear comparison erased a sloped contact shadow");
    }
    // A plane viewed from its unlit side must remain shadowed even when it is
    // also the nearest surface in the light's depth map.
    for(float cosine : {-0.2f, -0.01f, 0.0f, 0.01f, 0.025f, 0.04f, 0.05f, 0.2f})
    {
        fixture.Plane(1.0f, 0.0f, 0.08f, 0.0f, false);
        fixture.Alpha(0);
        for(int cascade = 0; cascade < 3; ++cascade)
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
    for(int cascade = 0; cascade < 3; ++cascade)
    {
        auto *matrix = fixture.constants.lightViewProjection[cascade];
        std::fill(matrix, matrix + 16, 0.0f);
        matrix[14] = 0.5f;
        matrix[15] = 1;
        fixture.DepthValue(cascade, cascade == 0 ? 0.25f : 1.0f);
    }
    int previous = -1;
    for(unsigned step = 0; step <= 41; ++step)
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
        separated[(height / 2 * width + width * 3 / 4) * 4] > 250, "receiver bias erased a separated caster");
    fixture.Plane(0, 0, 0.8f, 0, true, 2.0f * texelWorld(0.8f));
    fixture.Draw();
    const auto contact = fixture.Pixels();
    Require(contact[(height / 2 * width + width / 4) * 4] < 120 && contact[(height / 2 * width + width * 3 / 4) * 4] > 250,
        "receiver bias erased a nearby opaque blocker");
    for(unsigned samples : {1u, 8u})
    {
        if(samples == 8 && !fixture.EnableMultisampling())
        {
            std::printf("MSAA 8x unsupported; single-sample checks completed\n");
            continue;
        }
        std::printf("samples=%u\n", samples);
        for(const POINT3D focus : {POINT3D{}, POINT3D{-2592 * fONE, 327 * fONE, -18566 * fONE}})
            for(bool skinned : {false, true})
                for(const auto cascade : {std::array<float, 2>{384, 1800}, {1344, 3200}, {5376, 7000}})
                {
                    std::printf("world origin=(%d,%d,%d) radius=%g skinned=%d\n", focus.x, focus.y, focus.z,
                        cascade[0], skinned);
                    fixture.RasterizedPlane(focus, cascade[0], cascade[1], skinned);
                }
    }
    fixture.Shutdown();
    Require(shadowFailures == 0, "rasterized shadow regressions failed");
}
} // namespace

int main(int argc, char **argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    LampAssetDirectory() = TakeArgument(argc, argv, "--lamp-assets");
    const int width = 128, height = 128;
    return RunRenderTest(L"Shadow receivers", width, height,
        [&](Priston::Platform::NativeWindowHandle window) { Run(window, width, height); });
}
