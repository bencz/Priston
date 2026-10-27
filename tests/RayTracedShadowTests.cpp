#include "render/scene/RenderSystem.h"
#include "presentation/PresentationSettings.h"
#include "RenderTestMain.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("unexpected collision call"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("unexpected asset hash call"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;
using Pixels = std::vector<unsigned char>;
constexpr int kSize = 128;
// The view maps world x and z in [-180, 180] onto the target.
constexpr float kViewExtent = 180.0f;
constexpr float kCasterHeight = 65.0f, kCasterExtent = 15.0f, kCasterOffset = 60.0f;
// The sun (0.6, 1, 0) moves each shadow this far along x, clear of its caster
// in the top-down view.
constexpr float kSunSlope = 0.6f;
constexpr float kShadowShift = -kCasterHeight * kSunSlope;

void Require(bool condition, const char *message)
{
    if(!condition) throw std::runtime_error(message);
}

void SetRayTracing(bool enabled, bool occlusion = false)
{
    auto settings = Priston::Presentation::CurrentGraphicsSettings();
    settings.antiAliasing = Priston::Presentation::AntiAliasing::Off;
    settings.ambientOcclusion = settings.contactShadows = false;
    settings.ambientOcclusion = occlusion;
    settings.screenReflections = settings.localProbes = settings.depthOfField = false;
    settings.cameraMotionBlur = false;
    settings.volumetric = Priston::Presentation::VolumetricQuality::Off;
    settings.rayTracing = enabled;
    Priston::Presentation::SetGraphicsSettings(settings);
}

// A horizontal quad centred at x; u runs from 0 to 1 along x.
StageMesh MakeQuad(float centerX, float extent, float height, const EffectMaterial *material)
{
    std::vector<WorldVertex> vertices;
    for(const auto &corner : std::array<std::array<float, 2>, 4>{{{{-1, -1}}, {{1, -1}}, {{-1, 1}}, {{1, 1}}}})
    {
        WorldVertex vertex{};
        vertex.x = centerX + corner[0] * extent;
        vertex.y = height;
        vertex.z = corner[1] * extent;
        vertex.ny = 1.0f;
        vertex.light[0] = vertex.light[1] = vertex.light[2] = vertex.light[3] = 255;
        vertex.uv[0][0] = 0.5f * (corner[0] + 1.0f);
        vertex.uv[0][1] = 0.5f * (corner[1] + 1.0f);
        vertices.push_back(vertex);
    }
    std::vector<unsigned int> indices{0, 1, 2, 2, 1, 3};
    std::vector<MeshBatch> batches;
    if(material)
    {
        batches.resize(1);
        batches[0].legacyMaterial = material;
        batches[0].indexCount = 6;
        batches[0].descriptor.textureCount = 1;
        batches[0].descriptor.blendMode = BlendMode::Opaque;
        batches[0].descriptor.writesDepth = true;
        batches[0].descriptor.cullMode = CullMode::None;
    }
    StageMesh mesh;
    Require(mesh.SetData(vertices, indices, batches), "quad creation failed");
    return mesh;
}

// A 2x1 TGA: the left texel transparent, the right one opaque white (a TGA's
// alpha makes the material a cutout).
void WriteCutoutTexture(const std::filesystem::path &path)
{
    unsigned char header[18] = {};
    header[2] = 2;
    header[12] = 2;
    header[14] = 1;
    header[16] = 32;
    header[17] = 8;
    const unsigned char texels[8] = {255, 255, 255, 0, 255, 255, 255, 255};
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(header), sizeof(header));
    file.write(reinterpret_cast<const char *>(texels), sizeof(texels));
    Require(static_cast<bool>(file), "cutout texture write failed");
}

std::size_t PixelAt(float x)
{
    const int column = static_cast<int>((x / kViewExtent * 0.5f + 0.5f) * kSize);
    return static_cast<std::size_t>(kSize / 2) * kSize + static_cast<std::size_t>(column);
}

void Run(Priston::Platform::NativeWindowHandle window, bool &skipped)
{
    const auto texturePath = std::filesystem::temp_directory_path() /
        ("pt-rt-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000) + ".tga");
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup()
        {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{texturePath};
    WriteCutoutTexture(texturePath);
    TextureReference texture{};
    std::strncpy(texture.Name, texturePath.string().c_str(), sizeof(texture.Name) - 1);
    EffectMaterial material{};
    material.TextureCounter = 1;
    material.smTexture[0] = &texture;

    SetRayTracing(true);
    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, kSize, kSize, false, 1), "renderer initialization failed");
    if(!Priston::Presentation::RayTracingSupported())
    {
        std::printf("The device has no ray queries; skipped\n");
        skipped = true;
        renderer.Shutdown();
        return;
    }
    ModernStageResources floor, opaque, cutout;
    Require(renderer.UploadStageResources(floor, MakeQuad(0.0f, 150.0f, 0.0f, nullptr)) &&
            renderer.UploadStageResources(opaque, MakeQuad(-kCasterOffset, kCasterExtent, kCasterHeight, nullptr)) &&
            renderer.UploadStageResources(cutout, MakeQuad(kCasterOffset, kCasterExtent, kCasterHeight, &material)),
        "fixture upload failed");
    Require(renderer.UpdateStageTextures(cutout, 0) && cutout.BatchTextures()[0].stages[0] != 0,
        "cutout texture is not resident");

    StageShaderConstants constants{};
    constants.worldViewProjection[0] = 1.0f / kViewExtent;
    constants.worldViewProjection[9] = 1.0f / kViewExtent;
    constants.worldViewProjection[6] = -1.0f / 200.0f;
    constants.worldViewProjection[14] = 0.7f;
    constants.worldViewProjection[15] = 1.0f;
    constants.alphaRef = 0.5f;
    const FramePointLights lights{};
    const float black[4] = {0, 0, 0, 1};
    bool traced = false;
    const auto frame = [&](bool rayTracing, bool casters) {
        SetRayTracing(rayTracing);
        Require(renderer.BeginFrame(kSize, kSize, black), "frame failed");
        DirectionalShadowFrame sun{};
        sun.enabled = true;
        sun.strength = 127.0f / 255.0f;
        sun.lightDirection[0] = kSunSlope;
        sun.lightDirection[1] = 1.0f;
        sun.lightDirection[2] = 0.0f;
        renderer.SetDirectionalShadowFrame(&sun);
        renderer.DrawMesh(floor, constants, lights, 0, true);
        if(casters)
        {
            renderer.DrawMesh(opaque, constants, lights, 0, true);
            renderer.DrawMesh(cutout, constants, lights, 0, true);
        }
        renderer.CompleteWorld();
        traced = renderer.RayTracedShadowsBuilt();
        Pixels pixels;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(pixels, width, height) && width == kSize && height == kSize,
            "scene readback failed");
        renderer.EndFrame(kSize, kSize);
        return pixels;
    };

    // The sunlit floor without casters, incidence included.
    frame(false, false);
    const Pixels lit = frame(false, false);
    frame(false, true);
    const Pixels raster = frame(false, true);
    frame(true, true);
    const Pixels rays = frame(true, true);
    Require(traced, "no ray-traced scene was built");
    const std::size_t underOpaque = PixelAt(-kCasterOffset + kShadowShift);
    const std::size_t underClear = PixelAt(kCasterOffset - kCasterExtent * 0.5f + kShadowShift);
    const std::size_t underSolid = PixelAt(kCasterOffset + kCasterExtent * 0.5f + kShadowShift);
    const std::size_t open = PixelAt(-kCasterOffset - kShadowShift);
    std::printf("lit %d %d %d %d raster %d %d %d %d rays %d %d %d %d (opaque, clear, solid, open)\n",
        lit[underOpaque * 4], lit[underClear * 4], lit[underSolid * 4], lit[open * 4], raster[underOpaque * 4],
        raster[underClear * 4], raster[underSolid * 4], raster[open * 4], rays[underOpaque * 4],
        rays[underClear * 4], rays[underSolid * 4], rays[open * 4]);
    const auto darker = [&](const Pixels &image, std::size_t pixel) { return image[pixel * 4] + 40 < lit[pixel * 4]; };
    const auto same = [&](const Pixels &image, std::size_t pixel) {
        return std::abs(int(image[pixel * 4]) - int(lit[pixel * 4])) <= 3;
    };
    Require(darker(raster, underOpaque) && darker(raster, underSolid) && same(raster, underClear) &&
            same(raster, open),
        "the raster reference shadows differ from the fixture");
    Require(darker(rays, underOpaque), "the opaque caster casts no traced shadow");
    Require(darker(rays, underSolid), "the cutout's opaque half casts no traced shadow");
    Require(same(rays, underClear), "the cutout's transparent half casts a traced shadow");
    Require(same(rays, open), "an open receiver is shadowed by the traced scene");
    Require(std::abs(int(rays[underOpaque * 4]) - int(raster[underOpaque * 4])) <= 3,
        "traced and raster shadows darken the receiver differently");

    // Receivers whose shadow state differs between the two paths lie along
    // the casters' edges only.
    std::size_t differing = 0;
    for(std::size_t pixel = 0; pixel < static_cast<std::size_t>(kSize) * kSize; ++pixel)
        differing += darker(rays, pixel) != darker(raster, pixel) ? 1 : 0;
    std::printf("pixels with a different shadow state: %zu\n", differing);
    Require(differing < static_cast<std::size_t>(kSize) * 6, "traced shadows do not match the raster ones");

    // Traced occlusion reaches geometry the camera does not see: a ceiling 6
    // units over the floor, nearer to the camera than its near plane (20), is
    // missing from the view and its depth, so the screen-space occlusion cannot
    // darken the floor under it. A steep sun moves the ceiling's own shadow 18
    // units away from the measured points.
    ModernStageResources ceiling;
    Require(renderer.UploadStageResources(ceiling, MakeQuad(0.0f, 8.0f, 6.0f, nullptr)),
        "ceiling upload failed");
    StageShaderConstants view{};
    BuildWorldViewProjection(view.worldViewProjection, POINT3D{0, 22 * fONE, -5 * fONE}, POINT3D{0, 0, 5 * fONE},
        kSize, kSize, 1.6f, 20.0f, kSceneFarPlane);
    view.cameraPosition[1] = 22.0f;
    view.cameraPosition[2] = -5.0f;
    // The pixel of a world point in the top-down rows ReadSceneColor returns.
    const auto pixelOf = [&](float x, float y, float z) {
        const float *m = view.worldViewProjection;
        const float clipX = m[0] * x + m[4] * y + m[8] * z + m[12];
        const float clipY = m[1] * x + m[5] * y + m[9] * z + m[13];
        const float clipW = m[3] * x + m[7] * y + m[11] * z + m[15];
        const int column = static_cast<int>((clipX / clipW * 0.5f + 0.5f) * kSize);
        const int row = static_cast<int>((0.5f - clipY / clipW * 0.5f) * kSize);
        Require(column >= 0 && column < kSize && row >= 0 && row < kSize, "occlusion probe outside the view");
        return static_cast<std::size_t>(row) * kSize + static_cast<std::size_t>(column);
    };
    const auto occlusionFrame = [&](bool rayTracing) {
        SetRayTracing(rayTracing, true);
        Require(renderer.BeginFrame(kSize, kSize, black), "occlusion frame failed");
        DirectionalShadowFrame sun{};
        sun.enabled = true;
        sun.strength = 127.0f / 255.0f;
        sun.lightDirection[0] = 3.0f;
        sun.lightDirection[1] = 1.0f;
        renderer.SetDirectionalShadowFrame(&sun);
        renderer.DrawMesh(floor, view, lights, 0, true);
        renderer.DrawMesh(ceiling, view, lights, 0, true);
        renderer.CompleteWorld();
        traced = renderer.RayTracedShadowsBuilt();
        Pixels pixels;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(pixels, width, height) && width == kSize && height == kSize,
            "occlusion readback failed");
        renderer.EndFrame(kSize, kSize);
        return pixels;
    };
    occlusionFrame(false);
    const Pixels screenSpace = occlusionFrame(false);
    occlusionFrame(true);
    const Pixels tracedOcclusion = occlusionFrame(true);
    Require(traced, "no ray-traced scene was built for the occlusion");
    const std::size_t underCeiling = pixelOf(0.0f, 0.0f, 0.0f), openFloor = pixelOf(-20.0f, 0.0f, 30.0f);
    std::printf("occlusion: screen-space %d (under the ceiling) %d (open); traced %d %d\n",
        screenSpace[underCeiling * 4], screenSpace[openFloor * 4], tracedOcclusion[underCeiling * 4],
        tracedOcclusion[openFloor * 4]);
    Require(screenSpace[underCeiling * 4] + 4 >= screenSpace[openFloor * 4],
        "screen-space occlusion saw geometry outside the camera depth");
    Require(tracedOcclusion[underCeiling * 4] + 20 < tracedOcclusion[openFloor * 4],
        "traced occlusion misses a ceiling outside the view");
    // The horizon search leaves a flat open floor slightly occluded; rays do not.
    Require(tracedOcclusion[openFloor * 4] + 3 >= screenSpace[openFloor * 4],
        "traced occlusion darkens an open floor");
    ceiling.Shutdown();
    renderer.Shutdown();
}
} // namespace

int main()
{
    bool skipped = false;
    const int result =
        RunRenderTest(L"Ray-traced shadows", kSize, kSize, [&](auto window) { Run(window, skipped); });
    return result == 0 && skipped ? 77 : result;
}
