#include "render/scene/RenderSystem.h"
#include "render/scene/RenderMath.h"
#include <smLib3d/Library.h>
#if !defined(PRISTON_RENDER_D3D11)
#include <SDL.h>
#include "NativeTestWindow.h"
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Environment test reached legacy collision"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("Environment test reached legacy asset cache"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Environment test reached legacy message pump"); }
#endif

namespace
{
using namespace Priston::Render;
constexpr int kSize = 64;

void Require(bool condition, const std::string &message)
{
    if (!condition) throw std::runtime_error(message);
}

// Unlit backdrop sphere whose linear color encodes its direction: dir * 0.5 + 0.5.
smLib3d::Asset DirectionSphere()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(1);
    auto &material = asset.materials.front();
    material.model = smLib3d::MaterialModel::Unlit;
    material.alphaMode = smLib3d::AlphaMode::Opaque;
    material.doubleSided = true;
    material.baseColor = {1, 1, 1, 1};
    asset.meshes.resize(1);
    auto &mesh = asset.meshes.front();
    mesh.node = 0;
    constexpr int rings = 24, segments = 48;
    constexpr double radius = 4000.0, pi = 3.14159265358979323846;
    mesh.uvSets.resize(1);
    for (int ring = 0; ring <= rings; ++ring)
        for (int segment = 0; segment <= segments; ++segment)
        {
            const double theta = pi * ring / rings, phi = 2.0 * pi * segment / segments;
            const smLib3d::Vec3 direction{std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)};
            mesh.positions.push_back({direction.x * radius, direction.y * radius, direction.z * radius});
            mesh.normals.push_back({-direction.x, -direction.y, -direction.z});
            mesh.tangents.push_back({1, 0, 0, 1});
            mesh.uvSets[0].push_back({0, 0});
            mesh.colors.push_back({direction.x * 0.5 + 0.5, direction.y * 0.5 + 0.5, direction.z * 0.5 + 0.5, 1});
        }
    for (int ring = 0; ring < rings; ++ring)
        for (int segment = 0; segment < segments; ++segment)
        {
            const auto first = static_cast<smLib3d::Index>(ring * (segments + 1) + segment);
            const auto below = first + segments + 1;
            mesh.indices.insert(mesh.indices.end(), {first, below, first + 1, first + 1, below, below + 1});
        }
    mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), 0}};
    return asset;
}

// A square physically based surface through the origin, facing along normal.
smLib3d::Asset Surface(const smLib3d::Vec3 &normal, double metallic, double roughness)
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(1);
    auto &material = asset.materials.front();
    material.model = smLib3d::MaterialModel::MetallicRoughness;
    material.alphaMode = smLib3d::AlphaMode::Opaque;
    material.doubleSided = true;
    material.baseColor = {1, 1, 1, 1};
    material.metallic = metallic;
    material.roughness = roughness;
    asset.meshes.resize(1);
    auto &mesh = asset.meshes.front();
    mesh.node = 0;
    const smLib3d::Vec3 helper = std::abs(normal.y) < 0.9 ? smLib3d::Vec3{0, 1, 0} : smLib3d::Vec3{1, 0, 0};
    smLib3d::Vec3 tangent{helper.y * normal.z - helper.z * normal.y, helper.z * normal.x - helper.x * normal.z,
        helper.x * normal.y - helper.y * normal.x};
    const double length = std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y + tangent.z * tangent.z);
    tangent = {tangent.x / length, tangent.y / length, tangent.z / length};
    const smLib3d::Vec3 bitangent{normal.y * tangent.z - normal.z * tangent.y, normal.z * tangent.x - normal.x * tangent.z,
        normal.x * tangent.y - normal.y * tangent.x};
    constexpr double extent = 60.0;
    mesh.uvSets.resize(1);
    for (const auto &corner : std::array<std::array<double, 2>, 4>{{{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}})
    {
        mesh.positions.push_back({(tangent.x * corner[0] + bitangent.x * corner[1]) * extent,
            (tangent.y * corner[0] + bitangent.y * corner[1]) * extent,
            (tangent.z * corner[0] + bitangent.z * corner[1]) * extent});
        mesh.normals.push_back(normal);
        mesh.tangents.push_back({tangent.x, tangent.y, tangent.z, 1});
        mesh.uvSets[0].push_back({corner[0] * 0.5 + 0.5, corner[1] * 0.5 + 0.5});
    }
    mesh.indices = {0, 1, 2, 2, 1, 3};
    mesh.primitives = {{0, 6, 0}};
    return asset;
}

struct Model
{
    std::shared_ptr<const smLib3d::Model> source;
    ActorFrameMesh mesh;
    ModernActorResources resources;
    Model(ModernRenderSystem &renderer, smLib3d::Asset asset)
        : source(std::make_shared<const smLib3d::Model>(std::move(asset)))
    {
        mesh.InitializeAsset(source, {});
        Require(renderer.UpdateDynamicResources(resources, mesh, 0), "Test model upload failed");
    }
};

StageShaderConstants Camera(const float eye[3])
{
    StageShaderConstants constants{};
    const POINT3D camera{static_cast<int>(eye[0] * 256), static_cast<int>(eye[1] * 256), static_cast<int>(eye[2] * 256)};
    BuildWorldViewProjection(constants.worldViewProjection, camera, POINT3D{0, 0, 0}, kSize, kSize,
        3.14159265f / 4.0f, 20.0f, kSceneFarPlane);
    for (int axis = 0; axis < 3; ++axis) constants.cameraPosition[axis] = eye[axis];
    return constants;
}

struct Scene
{
    ModernRenderSystem &renderer;
    Model &backdrop;
    EnvironmentLightingFrame environment;

    // Renders the backdrop and one surface; returns the surface's centre pixel.
    std::array<int, 3> Frame(Model &surface, const float eye[3])
    {
        const float black[4] = {0, 0, 0, 1};
        Require(renderer.BeginFrame(kSize, kSize, black), "Frame failed");
        renderer.SetEnvironmentLightingFrame(&environment);
        auto constants = Camera(eye);
        for (int channel = 0; channel < 3; ++channel) constants.colorAdjustment[channel] = darkness;
        const float anchor[3] = {};
        renderer.DrawMesh(backdrop.resources, constants, FramePointLights{}, anchor, 0, false, true, {}, std::nullopt, nullptr);
        renderer.DrawMesh(surface.resources, constants, lights, anchor, 0, true, false, {}, std::nullopt, nullptr);
        renderer.CompleteWorld();
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize, "Scene readback failed");
        Require(renderer.EndFrame(kSize, kSize), "End frame failed");
        corner = {rgba[0], rgba[1], rgba[2]};
        const auto offset = (static_cast<std::size_t>(kSize / 2) * kSize + kSize / 2) * 4;
        return {rgba[offset], rgba[offset + 1], rgba[offset + 2]};
    }
    std::array<int, 3> corner{};
    float darkness = 0;
    FramePointLights lights{};
};

std::string Describe(const std::array<int, 3> &pixel);

// Unlit world surface whose vertex color carries authored (baked) light.
smLib3d::Asset BakedSurface(const smLib3d::Vec3 &emissive, double light = 0.5)
{
    auto asset = Surface({0, 1, 0}, 0.0, 1.0);
    auto &material = asset.materials.front();
    material.model = smLib3d::MaterialModel::Unlit;
    material.baseColor = {0.8, 0.6, 0.4, 1};
    material.emissive = emissive;
    asset.meshes.front().colors.assign(4, {light, light, light, 1});
    return asset;
}

double EncodeSrgb(double linear)
{
    return linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
}

double DecodeSrgb(double encoded)
{
    return encoded <= 0.04045 ? encoded / 12.92 : std::pow((encoded + 0.055) / 1.055, 2.4);
}

void RequireNear(const std::array<int, 3> &pixel, const std::array<double, 3> &expected, const char *what)
{
    for (int channel = 0; channel < 3; ++channel)
        Require(std::abs(pixel[channel] - expected[channel] * 255.0) <= 3.0,
            std::string(what) + Describe(pixel) + " expected (" + std::to_string(expected[0] * 255.0) + ", " +
            std::to_string(expected[1] * 255.0) + ", " + std::to_string(expected[2] * 255.0) + ")");
}

// Unlit world content is lit like a classic stage: its vertex color is authored
// display light that the night offset reduces and the environment scales, and
// emission adds linear light on top. The unlit backdrop is unaffected.
void CheckBakedUnlitWorld(ModernRenderSystem &renderer, Scene &scene)
{
    constexpr double albedo[3] = {0.8, 0.6, 0.4};
    constexpr double glow = 0.1;
    const float eye[3] = {-60, 100, -40};
    const auto expect = [&](double light, double scale, double emission) {
        std::array<double, 3> result{};
        for (int c = 0; c < 3; ++c)
        {
            const double lit = std::clamp(EncodeSrgb(light) + scene.darkness / 255.0, 0.0, 1.0) * scale;
            result[c] = std::min(1.0, EncodeSrgb(DecodeSrgb(EncodeSrgb(albedo[c]) * std::min(lit, 1.0)) + emission));
        }
        return result;
    };
    Model plain(renderer, BakedSurface({}));
    Model white(renderer, BakedSurface({}, 1.0));
    Model emissive(renderer, BakedSurface({glow, glow, glow}));
    scene.environment.enabled = false;
    RequireNear(scene.Frame(plain, eye), expect(0.5, 1.0, 0.0), "Unlit world light changed without an environment");
    scene.darkness = -110;
    RequireNear(scene.Frame(white, eye), expect(1.0, 1.0, 0.0), "The night offset is not display-referred indoors");
    const auto skyWithoutEnvironment = scene.corner;
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 1.0f; scene.environment.sunlight[c] = 0.0f; }
    scene.darkness = 0;
    RequireNear(scene.Frame(plain, eye), expect(0.5, 1.0, 0.0), "A neutral environment changed unlit world color");
    for (int c = 0; c < 3; ++c) scene.environment.ambient[c] = 0.64f;
    scene.darkness = -110;
    RequireNear(scene.Frame(white, eye), expect(1.0, 0.64, 0.0), "Night did not darken unlit world content like a classic stage");
    Require(scene.corner == skyWithoutEnvironment, "Night darkened the unlit backdrop" + Describe(scene.corner));
    scene.darkness = 0;
    for (int c = 0; c < 3; ++c) scene.environment.ambient[c] = 0.3f;
    RequireNear(scene.Frame(emissive, eye), expect(0.5, 0.3, glow), "Night scaled the unlit emission");
    scene.environment.toSun[0] = 0.0f; scene.environment.toSun[1] = 1.0f; scene.environment.toSun[2] = 0.0f;
    for (int c = 0; c < 3; ++c) scene.environment.sunlight[c] = 0.5f;
    RequireNear(scene.Frame(plain, eye), expect(0.5, 0.8, 0.0), "Sunlight did not light an unlit world surface");
    std::printf("Unlit world content is lit like a classic stage; backdrop and emission unchanged\n");
}

// Physically based world surfaces take the night offset in display terms,
// like classic stages, before linear lighting: the offset scales linear base
// color by DecodeSrgb(1 - offset/255) for white authored light.
void CheckPbrNight(ModernRenderSystem &renderer, Scene &scene)
{
    Model matte(renderer, Surface({0, 1, 0}, 0.0, 1.0));
    const float eye[3] = {-60, 100, -40};
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.3f; scene.environment.sunlight[c] = 0.0f; }
    scene.darkness = 0;
    scene.Frame(matte, eye);
    const auto day = scene.Frame(matte, eye);
    scene.darkness = -110;
    const auto night = scene.Frame(matte, eye);
    std::array<double, 3> expected{};
    for (int c = 0; c < 3; ++c)
        expected[c] = EncodeSrgb(DecodeSrgb(day[c] / 255.0) * DecodeSrgb(1.0 - 110.0 / 255.0));
    Require(day[1] > 60, "The matte PBR surface is too dark to measure" + Describe(day));
    RequireNear(night, expected, "Night did not darken a PBR world surface like a classic stage");
    scene.darkness = 0;
    std::printf("PBR world surfaces take the night offset in display terms\n");
}

// A constant 8x8 lightmap whose sRGB value 188 is about 0.5 linear.
void AddLightmap(smLib3d::Asset &asset)
{
    smLib3d::Texture texture;
    texture.encodedImage = smLib3d::EncodePng(smLib3d::Image{8, 8, std::vector<std::uint8_t>(256, 188), false});
    asset.textures.push_back(std::move(texture));
    smLib3d::TextureBinding binding;
    binding.texture = asset.textures.size() - 1;
    binding.semantic = smLib3d::TextureSemantic::Lightmap;
    asset.materials.front().textures.push_back(binding);
}

// A textured batch is skipped until its asynchronously prepared texture is
// resident; finish the preparation before drawing.
std::array<int, 3> TexturedFrame(Scene &scene, Model &model, const float eye[3])
{
    scene.renderer.FinishAssetTextures();
    scene.renderer.UpdateActorTextures(model.resources, 0);
    scene.Frame(model, eye);
    return scene.Frame(model, eye);
}

// A lightmap is per-pixel baked light for unlit surfaces and baked sky
// visibility for lit ones: it scales only their ambient light.
void CheckLightmaps(ModernRenderSystem &renderer, Scene &scene)
{
    const float eye[3] = {-60, 100, -40};
    const double light = DecodeSrgb(188.0 / 255.0);
    scene.environment.enabled = false;
    scene.darkness = 0;
    auto unlit = BakedSurface({}, 1.0);
    AddLightmap(unlit);
    Model baked(renderer, std::move(unlit));
    const auto bakedPixel = TexturedFrame(scene, baked, eye);
    std::array<double, 3> expected{};
    const double albedo[3] = {0.8, 0.6, 0.4};
    for (int c = 0; c < 3; ++c) expected[c] = EncodeSrgb(DecodeSrgb(EncodeSrgb(albedo[c]) * EncodeSrgb(light)));
    RequireNear(bakedPixel, expected, "An unlit lightmap is not the surface's baked light");

    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.5f; scene.environment.sunlight[c] = 0.0f; }
    Model open(renderer, Surface({0, 1, 0}, 0.0, 1.0));
    auto occludedAsset = Surface({0, 1, 0}, 0.0, 1.0);
    AddLightmap(occludedAsset);
    Model occluded(renderer, std::move(occludedAsset));
    scene.Frame(open, eye);
    const auto sky = scene.Frame(open, eye);
    const auto shaded = TexturedFrame(scene, occluded, eye);
    for (int c = 0; c < 3; ++c)
    {
        const double ratio = DecodeSrgb(shaded[c] / 255.0) / DecodeSrgb(sky[c] / 255.0);
        Require(sky[c] > 40 && std::abs(ratio - light) < 0.04,
            "A lit lightmap did not scale ambient light by its visibility" + Describe(shaded) + Describe(sky));
    }
    std::printf("Lightmaps: unlit baked light and lit sky visibility\n");
}

// Every lamp reaching a pixel lights it: twelve overlapping lamps exceed the
// eight a batch could carry, and a lamp outside its range adds nothing.
void CheckClusteredLights(ModernRenderSystem &renderer, Scene &scene)
{
    const float eye[3] = {-60, 100, -40};
    scene.environment.enabled = false;
    scene.darkness = 0;
    Model dark(renderer, BakedSurface({}, 0.0));
    constexpr float kPi = 3.14159265f;
    scene.lights = {};
    for (unsigned int index = 0; index < 13; ++index)
    {
        auto &light = scene.lights.lights[scene.lights.count++];
        const float angle = 2 * kPi * index / 12;
        const bool distant = index == 12;
        light.positionRange[0] = distant ? 400.0f : 30 * std::cos(angle);
        light.positionRange[1] = 20;
        light.positionRange[2] = distant ? 0.0f : 30 * std::sin(angle);
        light.positionRange[3] = 100;
        light.color[0] = light.color[1] = light.color[2] = static_cast<float>(4 + 2 * index);
    }
    const auto lit = scene.Frame(dark, eye);
    scene.lights = {};
    double sum = 0;
    for (unsigned int index = 0; index < 12; ++index) sum += 4 + 2 * index;
    const double light = std::min(1.0, sum * (1 - (30.0 * 30 + 20 * 20) / (100.0 * 100)) / 255);
    const double albedo[3] = {0.8, 0.6, 0.4};
    std::array<double, 3> expected{};
    for (int c = 0; c < 3; ++c) expected[c] = EncodeSrgb(albedo[c]) * light;
    RequireNear(lit, expected, "Overlapping lamps beyond eight per batch were not all applied");
    std::printf("Clustered lights: every lamp reaching a pixel applies\n");
}

// The game world is mirrored like ASE imports: a single-sided face is front
// facing when it winds clockwise seen from its normal side.
void CheckWinding(ModernRenderSystem &renderer, Scene &scene)
{
    auto asset = BakedSurface({}, 1.0);
    asset.materials.front().doubleSided = false;
    auto &indices = asset.meshes.front().indices;
    for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3) std::swap(indices[corner + 1], indices[corner + 2]);
    Model single(renderer, std::move(asset));
    scene.environment.enabled = false;
    scene.darkness = 0;
    const std::array<double, 3> surface{EncodeSrgb(0.8), EncodeSrgb(0.6), EncodeSrgb(0.4)};
    const float above[3] = {-60, 100, -40}, below[3] = {-60, -100, -40};
    RequireNear(scene.Frame(single, above), surface, "A clockwise single-sided face was culled from its normal side");
    const auto back = scene.Frame(single, below);
    Require(std::abs(back[0] - surface[0] * 255) + std::abs(back[1] - surface[1] * 255) + std::abs(back[2] - surface[2] * 255) > 30,
        "A single-sided face was drawn from behind" + Describe(back));
    std::printf("Single-sided faces follow the mirrored world winding\n");
}

std::string Describe(const std::array<int, 3> &pixel)
{
    return " (" + std::to_string(pixel[0]) + ", " + std::to_string(pixel[1]) + ", " + std::to_string(pixel[2]) + ")";
}

// Channels ordered as the reflected or irradiance-weighted direction predicts.
void RequireOrder(const std::array<int, 3> &pixel, int first, int second, int third, const char *what)
{
    Require(pixel[first] >= pixel[second] + 4 && pixel[second] >= pixel[third] + 4,
        std::string(what) + " does not sample the expected environment direction" + Describe(pixel));
}

void Run(Priston::Platform::NativeWindowHandle window)
{
    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, kSize, kSize, false, 1), "Renderer initialization failed");
    {
        Model backdrop(renderer, DirectionSphere());
        Scene scene{renderer, backdrop, {}};
        scene.environment.ambient[0] = scene.environment.ambient[1] = scene.environment.ambient[2] = 0.3f;
        scene.environment.enabled = true;

        Model floor(renderer, Surface({0, 1, 0}, 1.0, 0.045));
        const float floorEye[3] = {-60, 100, -40};
        const auto uniform = scene.Frame(floor, floorEye);
        Require(std::abs(uniform[0] - uniform[1]) <= 2 && std::abs(uniform[1] - uniform[2]) <= 2,
            "Without a captured backdrop the ambient is not uniform" + Describe(uniform));
        // The reflected direction is (0.49, 0.81, 0.33): green, then red, then blue.
        RequireOrder(scene.Frame(floor, floorEye), 1, 0, 2, "A floor mirror");

        Model wall(renderer, Surface({1, 0, 0}, 1.0, 0.045));
        const float wallEye[3] = {100, -30, 70};
        scene.Frame(wall, wallEye);
        // (0.80, 0.24, -0.56): red, green, blue.
        RequireOrder(scene.Frame(wall, wallEye), 0, 1, 2, "A +X mirror");

        Model front(renderer, Surface({0, 0, 1}, 1.0, 0.045));
        const float frontEye[3] = {-30, -50, 100};
        scene.Frame(front, frontEye);
        // (0.26, 0.43, 0.86): blue, green, red.
        RequireOrder(scene.Frame(front, frontEye), 2, 1, 0, "A +Z mirror");

        Model matte(renderer, Surface({1, 0, 0}, 0.0, 1.0));
        scene.Frame(matte, wallEye);
        const auto diffuse = scene.Frame(matte, wallEye);
        // Irradiance around +X is red; green and blue are symmetric about it.
        Require(diffuse[0] >= diffuse[1] + 8 && diffuse[0] >= diffuse[2] + 8 && std::abs(diffuse[1] - diffuse[2]) <= 6,
            "Diffuse ambient does not follow the irradiance around its normal" + Describe(diffuse));

        CheckBakedUnlitWorld(renderer, scene);
        CheckWinding(renderer, scene);
        CheckPbrNight(renderer, scene);
        CheckLightmaps(renderer, scene);
        CheckClusteredLights(renderer, scene);
    }
    renderer.Shutdown();
}
} // namespace

int main()
{
    int result = 0;
#ifdef PRISTON_RENDER_D3D11
    const auto window = CreateWindowExW(0, L"STATIC", L"Environment lighting", WS_OVERLAPPEDWINDOW,
        0, 0, kSize, kSize, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window) return 77;
    try { Run(window); }
    catch (const std::exception &error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
    DestroyWindow(window);
#else
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window *window = SDL_CreateWindow("Environment lighting", 0, 0, kSize, kSize, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    try { Run(NativeTestWindow(window)); }
    catch (const std::exception &error) { std::fprintf(stderr, "%s\n", error.what()); result = 1; }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
#endif
    return result;
}
