#include "render/scene/RenderSystem.h"
#include "RenderTestMain.h"
#include "render/scene/RenderMath.h"
#include "render/settings/GraphicsSettings.h"
#include <smLib3d/Library.h>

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

// A GPU-skinned panel facing -z with a white base texture whose light the sun
// computes (Priston endpoint lighting), like a classic character.
struct Character
{
    std::shared_ptr<const smLib3d::Model> source;
    ActorFrameMesh mesh;
    ModernActorResources resources;
    Character(ModernRenderSystem &renderer, double shift)
    {
        smLib3d::Asset asset;
        asset.nodes.resize(1);
        asset.nodes[0].joint = true;
        asset.materials.resize(1);
        asset.materials[0].model = smLib3d::MaterialModel::Priston;
        asset.materials[0].doubleSided = true;
        asset.meshes.resize(1);
        auto &geometry = asset.meshes[0];
        geometry.node = 0;
        geometry.positions = {{shift - 40, -40, 0}, {shift + 40, -40, 0}, {shift - 40, 40, 0}, {shift + 40, 40, 0}};
        geometry.normals.assign(4, {0, 0, -1});
        geometry.colors.assign(4, {1, 1, 1, 1});
        geometry.uvSets = {{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};
        smLib3d::Texture texture;
        texture.encodedImage = smLib3d::EncodePng(smLib3d::Image{1, 1, std::vector<std::uint8_t>(4, 255), false});
        asset.textures.push_back(std::move(texture));
        smLib3d::TextureBinding binding;
        binding.texture = 0;
        binding.semantic = smLib3d::TextureSemantic::BaseColor;
        asset.materials[0].textures.push_back(binding);
        geometry.indices = {0, 1, 2, 2, 1, 3};
        geometry.primitives = {{0, 6, 0}};
        geometry.skin.assign(4, {0, 1});
        geometry.influences = {{0, 1}};
        geometry.vertexLighting = smLib3d::VertexLighting::PristonEndpoint;
        geometry.lightingVectors.assign(4, {0, 70, 0});
        source = std::make_shared<const smLib3d::Model>(std::move(asset));
        mesh.InitializeAsset(source, {});
        const smLib3d::Pose pose(source);
        const POINT3D light{0, 256, 0};
        Require(renderer.UpdateActorResources(resources, mesh, pose, light, 1, 0) && resources.IsSkinned(),
            "The character panel did not take GPU skinning");
        renderer.FinishAssetTextures();
        renderer.UpdateActorTextures(resources, 0);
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
        renderer.DrawMesh(backdrop.resources, constants, FramePointLights{}, anchor, time, false, true, {}, std::nullopt,
            nullptr);
        for (int channel = 0; channel < 3; ++channel) constants.colorAdjustment[channel] += surfaceOffset;
        if (fog[3] > 0.5f)
        {
            constants.fogParameters[0] = 1;
            constants.fogParameters[2] = 1e6f;
            std::copy_n(fog, 3, constants.fogColor);
        }
        renderer.DrawMesh(surface.resources, constants, lights, anchor, time, true, false, {}, std::nullopt, nullptr);
        renderer.CompleteWorld();
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize, "Scene readback failed");
        Require(renderer.EndFrame(kSize, kSize), "End frame failed");
        image = rgba;
        corner = {rgba[0], rgba[1], rgba[2]};
        const auto offset = (static_cast<std::size_t>(kSize / 2) * kSize + kSize / 2) * 4;
        return {rgba[offset], rgba[offset + 1], rgba[offset + 2]};
    }
    std::array<int, 3> corner{};
    float darkness = 0;
    // Colour offset of the surface alone, added to darkness; the backdrop and
    // the probe captured from it keep theirs.
    float surfaceOffset = 0;
    FramePointLights lights{};
    // Classic fog of the surface, never of the backdrop: rgb, w one to fog the
    // whole surface.
    float fog[4]{};
    // Render clock of the frame's draws, in milliseconds.
    DWORD time = 0;
    // The last frame's scene colour.
    std::vector<unsigned char> image;
};

std::string Describe(const std::array<int, 3> &pixel);

// Unlit world surface whose vertex color carries authored (baked) light.
smLib3d::Asset BakedSurface(const smLib3d::Vec3 &emissive, double light = 0.5, const smLib3d::Vec3 &normal = {0, 1, 0})
{
    auto asset = Surface(normal, 0.0, 1.0);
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

// Unlit world content carries baked light in its vertex color. Indoors it is
// lit like a classic stage: display light that the night offset reduces, and
// emission adds linear light on top. Outdoors the baked light tints the albedo
// in linear light that the sky and the sun light: the light doubles with the
// ambient, the sun adds its share, the environment's colour base (the classic
// night offset) leaves it unchanged, a gameplay tint adds albedo * tint / 255
// and emission adds unscaled. The unlit backdrop is unaffected.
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
    const auto linear = [](const std::array<int, 3> &pixel, int c) { return DecodeSrgb(pixel[c] / 255.0); };
    const auto encode = [](const std::array<double, 3> &light) {
        return std::array<double, 3>{EncodeSrgb(light[0]), EncodeSrgb(light[1]), EncodeSrgb(light[2])};
    };
    Model plain(renderer, BakedSurface({}));
    Model white(renderer, BakedSurface({}, 1.0));
    Model emissive(renderer, BakedSurface({glow, glow, glow}));
    scene.environment = {};
    RequireNear(scene.Frame(plain, eye), expect(0.5, 1.0, 0.0), "Unlit world light changed without an environment");
    scene.darkness = -110;
    RequireNear(scene.Frame(white, eye), expect(1.0, 1.0, 0.0), "The night offset is not display-referred indoors");
    const auto skyWithoutEnvironment = scene.corner;
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.25f; scene.environment.sunlight[c] = 0.0f; }
    scene.darkness = 0;
    // The backdrop probe is recaptured a face per frame into the probe not in
    // use: after two captures both hold the current backdrop.
    const auto settled = [&](Model &model) {
        for (int frame = 0; frame < 12; ++frame) scene.Frame(model, eye);
        return scene.Frame(model, eye);
    };
    const auto quarter = settled(plain);
    for (int c = 0; c < 3; ++c) scene.environment.ambient[c] = 0.5f;
    const auto half = settled(plain);
    for (int c = 0; c < 3; ++c)
        Require(std::abs(linear(half, c) / linear(quarter, c) - 2.0) < 0.12,
            "The sky's light does not light unlit world content linearly" + Describe(quarter) + Describe(half));
    for (int c = 0; c < 3; ++c) scene.environment.colorBase[c] = -110.0f;
    scene.surfaceOffset = -110;
    const auto night = settled(plain);
    for (int c = 0; c < 3; ++c)
        Require(std::abs(night[c] - half[c]) <= 1, "The classic night offset darkened outdoor unlit content" +
            Describe(night));
    scene.darkness = -110;
    scene.surfaceOffset = 0;
    scene.Frame(plain, eye);
    Require(scene.corner == skyWithoutEnvironment, "Night darkened the unlit backdrop" + Describe(scene.corner));
    scene.darkness = 0;
    scene.surfaceOffset = -40;
    for (int c = 0; c < 3; ++c) scene.environment.colorBase[c] = 0.0f;
    std::array<double, 3> tinted{};
    for (int c = 0; c < 3; ++c) tinted[c] = std::max(linear(half, c) - albedo[c] * 40.0 / 255.0, 0.0);
    RequireNear(settled(plain), encode(tinted), "A gameplay tint does not add display light outdoors");
    scene.surfaceOffset = 0;
    std::array<double, 3> glowing{};
    for (int c = 0; c < 3; ++c) glowing[c] = linear(half, c) + glow;
    RequireNear(settled(emissive), encode(glowing), "The sky scaled the unlit emission");
    scene.environment.toSun[0] = 0.0f; scene.environment.toSun[1] = 1.0f; scene.environment.toSun[2] = 0.0f;
    for (int c = 0; c < 3; ++c) scene.environment.sunlight[c] = 0.5f;
    std::array<double, 3> sunlit{};
    for (int c = 0; c < 3; ++c) sunlit[c] = linear(half, c) + albedo[c] * 0.5 * 0.5;
    RequireNear(settled(plain), encode(sunlit), "Sunlight did not light an unlit world surface");
    scene.environment = {};
    std::printf("Unlit world content is lit indoors like a classic stage and outdoors in linear light\n");
}

// Physically based world surfaces take a colour offset in display terms before
// linear lighting: indoors the classic night offset scales linear base colour
// by DecodeSrgb(1 - offset/255) for white authored light; outdoors the
// environment's colour base is left out and only gameplay tints apply.
void CheckPbrNight(ModernRenderSystem &renderer, Scene &scene)
{
    Model matte(renderer, Surface({0, 1, 0}, 0.0, 1.0));
    const float eye[3] = {-60, 100, -40};
    for (bool outdoor : {false, true})
    {
        scene.environment = {};
        scene.environment.enabled = outdoor;
        for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.3f; scene.environment.sunlight[c] = 0.0f; }
        scene.darkness = 0;
        scene.Frame(matte, eye);
        const auto day = scene.Frame(matte, eye);
        scene.darkness = -110;
        for (int c = 0; c < 3; ++c) scene.environment.colorBase[c] = -110.0f;
        const auto night = scene.Frame(matte, eye);
        std::array<double, 3> expected{};
        for (int c = 0; c < 3; ++c)
            expected[c] = outdoor ? day[c] / 255.0 : EncodeSrgb(DecodeSrgb(day[c] / 255.0) * DecodeSrgb(1.0 - 110.0 / 255.0));
        Require(day[1] > 60, "The matte PBR surface is too dark to measure" + Describe(day));
        RequireNear(night, expected, outdoor ? "The classic night offset darkened an outdoor PBR surface" :
            "Night did not darken an indoor PBR world surface like a classic stage");
    }
    scene.environment = {};
    scene.darkness = 0;
    std::printf("PBR world surfaces take the night offset indoors and gameplay tints outdoors\n");
}

// Developer buffer views of a white matte PBR wall facing +X with roughness 0.6.
void CheckDebugViews(ModernRenderSystem &renderer, Scene &scene)
{
    using Priston::Render::RenderDebugView;
    Model wall(renderer, Surface({1, 0, 0}, 0.0, 0.6));
    const float eye[3] = {100, -30, 70};
    const auto view = [&](RenderDebugView mode) {
        Priston::Render::DeveloperSettings developer;
        developer.renderDebugView = mode;
        Priston::Render::SetDeveloperSettings(developer);
        scene.Frame(wall, eye);
        const auto pixel = scene.Frame(wall, eye);
        Priston::Render::SetDeveloperSettings({});
        return pixel;
    };
    const auto normals = view(RenderDebugView::Normals);
    Require(normals[0] > 220 && std::abs(normals[1] - 128) <= 6 && std::abs(normals[2] - 128) <= 6,
        "The normal view does not show +X" + Describe(normals));
    const auto roughness = view(RenderDebugView::Roughness);
    Require(std::abs(roughness[0] - 153) <= 6 && roughness[0] == roughness[1] && roughness[1] == roughness[2],
        "The roughness view does not show 0.6" + Describe(roughness));
    const auto albedo = view(RenderDebugView::Albedo);
    Require(albedo[0] > 220 && albedo[0] == albedo[1] && albedo[1] == albedo[2],
        "The albedo view does not show the white base colour" + Describe(albedo));
    scene.Frame(wall, eye);
    const auto shaded = scene.Frame(wall, eye);
    const auto lighting = view(RenderDebugView::Lighting);
    for (int channel = 0; channel < 3; ++channel)
        Require(std::abs(lighting[channel] - shaded[channel]) <= 2,
            "The lighting view of a white surface differs from its shading" + Describe(lighting) + Describe(shaded));
    std::printf("Debug views: normals%s roughness%s albedo%s lighting%s\n", Describe(normals).c_str(),
        Describe(roughness).c_str(), Describe(albedo).c_str(), Describe(lighting).c_str());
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

// A photometric lamp's color is byte light times squared world units: straight
// above the centre it lights the surface by the inverse square of its height,
// and never as if closer than its emitting sphere.
void CheckPhotometricLights(ModernRenderSystem &renderer, Scene &scene)
{
    const float eye[3] = {-60, 100, -40};
    scene.environment.enabled = false;
    scene.darkness = 0;
    Model dark(renderer, BakedSurface({}, 0.0));
    constexpr float kColor = 255.0f * 0.5f * 40.0f * 40.0f;
    const auto frame = [&](float height, float radius)
    {
        scene.lights = {};
        auto &light = scene.lights.lights[scene.lights.count++];
        light.positionRange[1] = height;
        light.positionRange[3] = 1000;
        light.color[0] = light.color[1] = light.color[2] = kColor;
        light.photometric = true;
        light.sourceRadius = radius;
        const auto pixel = scene.Frame(dark, eye);
        scene.lights = {};
        return pixel;
    };
    const double albedo[3] = {0.8, 0.6, 0.4};
    const auto expected = [&](double distanceSquared)
    {
        const double ratio = distanceSquared / (1000.0 * 1000.0);
        const double window = (1.0 - ratio * ratio) * (1.0 - ratio * ratio);
        const double light = std::min(1.0, kColor * window / distanceSquared / 255.0);
        std::array<double, 3> result{};
        for (int c = 0; c < 3; ++c) result[c] = EncodeSrgb(albedo[c]) * light;
        return result;
    };
    RequireNear(frame(40, 0), expected(40.0 * 40.0), "A photometric lamp does not light by its intensity over distance squared");
    RequireNear(frame(80, 0), expected(80.0 * 80.0), "A photometric lamp does not fall off with the inverse square");
    RequireNear(frame(40, 60), expected(60.0 * 60.0), "A photometric lamp is brighter than its emitting sphere allows");
    std::printf("Photometric lamps: inverse-square falloff, limited by the emitting sphere\n");
}

// A mirror's centre reflects a direction that passes 20 units beside a lamp:
// a point lamp leaves no highlight there, while a sphere of 30 units around the
// same centre covers the reflected direction (representative point).
void CheckSphereLights(ModernRenderSystem &renderer, Scene &scene)
{
    const float eye[3] = {-60, 100, -40};
    scene.environment.enabled = false;
    scene.darkness = 0;
    Model mirror(renderer, Surface({0, 1, 0}, 1.0, 0.05));
    const double length = std::sqrt(60.0 * 60 + 100.0 * 100 + 40.0 * 40);
    const double side = std::sqrt(13.0);
    const auto frame = [&](float radius, double offset)
    {
        scene.lights = {};
        auto &light = scene.lights.lights[scene.lights.count++];
        light.positionRange[0] = static_cast<float>(60.0 / length * 100 + 2.0 / side * offset);
        light.positionRange[1] = static_cast<float>(100.0 / length * 100);
        light.positionRange[2] = static_cast<float>(40.0 / length * 100 - 3.0 / side * offset);
        light.positionRange[3] = 400;
        light.color[0] = light.color[1] = light.color[2] = 255;
        light.sourceRadius = radius;
        const auto pixel = scene.Frame(mirror, eye);
        scene.lights = {};
        return pixel;
    };
    const auto reflected = frame(0, 0), point = frame(0, 20), sphere = frame(30, 20);
    const auto sum = [](const std::array<int, 3> &pixel) { return pixel[0] + pixel[1] + pixel[2]; };
    Require(sum(reflected) > sum(point) + 60, "A point lamp on the mirror's reflected direction leaves no highlight" +
        Describe(reflected) + Describe(point));
    Require(sum(sphere) > sum(point) + 60, "A sphere lamp does not reach the mirror's reflected direction" +
        Describe(sphere) + Describe(point));
    std::printf("Sphere lamps: point%s, sphere%s\n", Describe(point).c_str(), Describe(sphere).c_str());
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

// An unlit red wall across +Z at z = 30, rising from the floor.
smLib3d::Asset RedWall()
{
    auto asset = Surface({0, 0, -1}, 0.0, 1.0);
    auto &material = asset.materials.front();
    material.model = smLib3d::MaterialModel::Unlit;
    material.baseColor = {1, 0.05, 0.05, 1};
    auto &mesh = asset.meshes.front();
    for (auto &position : mesh.positions)
    {
        position.y += 60.0f;
        position.z = 30.0f;
    }
    mesh.colors.assign(4, {1, 1, 1, 1});
    return asset;
}

// A mirror floor in front of a red wall: with the world's temporal effects the
// floor reflects the wall through the previous frame's resolved scene; without
// them it reflects only the environment probe (the blue-white sky ahead).
void CheckScreenReflections(ModernRenderSystem &renderer, Scene &scene)
{
    Model floor(renderer, Surface({0, 1, 0}, 1.0, 0.045));
    Model wall(renderer, RedWall());
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.5f; scene.environment.sunlight[c] = 0.0f; }
    scene.darkness = 0;
    const float eye[3] = {0, 30, -90};
    const auto frame = [&](bool temporal)
    {
        const float black[4] = {0, 0, 0, 1};
        Require(renderer.BeginFrame(kSize, kSize, black), "Reflection frame failed");
        renderer.SetEnvironmentLightingFrame(&scene.environment);
        const auto constants = Camera(eye);
        const float anchor[3] = {};
        renderer.DrawMesh(scene.backdrop.resources, constants, FramePointLights{}, anchor, 0, false, true, {},
            std::nullopt, nullptr);
        renderer.DrawMesh(floor.resources, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt, nullptr);
        renderer.DrawMesh(wall.resources, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt, nullptr);
        if (temporal) renderer.RequestWorldViewEffects();
        renderer.CompleteWorld();
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize, "Scene readback failed");
        Require(renderer.EndFrame(kSize, kSize), "End frame failed");
        // The floor just below the centre, where the reflected ray meets the wall.
        const int row = kSize / 2 + 4;
        const auto offset = (static_cast<std::size_t>(row) * kSize + kSize / 2) * 4;
        return std::array<int, 3>{rgba[offset], rgba[offset + 1], rgba[offset + 2]};
    };
    for (int i = 0; i < 3; ++i) frame(false);
    const auto probe = frame(false);
    std::array<int, 3> reflected{};
    for (int i = 0; i < 6; ++i) reflected = frame(true);
    Require(probe[2] > probe[0], "The mirror floor does not reflect the probe's sky" + Describe(probe));
    Require(reflected[0] > reflected[1] + 40 && reflected[0] > reflected[2] + 40,
        "The mirror floor does not reflect the red wall on screen" + Describe(reflected) + Describe(probe));
    std::printf("Screen-space reflections: probe%s, reflected%s\n", Describe(probe).c_str(), Describe(reflected).c_str());
}

// A white matte floor seen from above before a wall that emits red: with
// IndirectLight the floor at the wall's foot takes the wall's light from the
// previous resolved scene, while the open floor below the camera, and the whole
// floor without the setting, keep their ambient. Local probes are off, so the
// wall reaches the floor only through the screen.
void CheckIndirectLight(ModernRenderSystem &renderer, Scene &scene)
{
    Model floor(renderer, Surface({0, 1, 0}, 0.0, 1.0));
    auto wallAsset = RedWall();
    auto &wallMaterial = wallAsset.materials.front();
    wallMaterial.model = smLib3d::MaterialModel::MetallicRoughness;
    wallMaterial.baseColor = {0, 0, 0, 1};
    wallMaterial.emissive = {2, 0, 0};
    Model wall(renderer, std::move(wallAsset));
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.5f; scene.environment.sunlight[c] = 0.0f; }
    scene.darkness = 0;
    const auto saved = Priston::Render::CurrentGraphicsSettings();
    auto graphics = saved;
    graphics.localProbes = false;
    const float eye[3] = {0, 100, -40};
    const auto frame = [&](bool indirect)
    {
        graphics.indirectLight = indirect;
        Priston::Render::SetGraphicsSettings(graphics);
        const float black[4] = {0, 0, 0, 1};
        Require(renderer.BeginFrame(kSize, kSize, black), "Indirect light frame failed");
        renderer.SetEnvironmentLightingFrame(&scene.environment);
        const auto constants = Camera(eye);
        const float anchor[3] = {};
        renderer.DrawMesh(scene.backdrop.resources, constants, FramePointLights{}, anchor, 0, false, true, {},
            std::nullopt, nullptr);
        renderer.DrawMesh(floor.resources, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt, nullptr);
        renderer.DrawMesh(wall.resources, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt, nullptr);
        renderer.RequestWorldViewEffects();
        renderer.CompleteWorld();
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize, "Scene readback failed");
        Require(renderer.EndFrame(kSize, kSize), "End frame failed");
        return rgba;
    };
    // Mean of five pixels around the centre column.
    const auto at = [](const std::vector<unsigned char> &rgba, int row)
    {
        std::array<int, 3> sum{};
        for (int column = kSize / 2 - 2; column <= kSize / 2 + 2; ++column)
            for (int c = 0; c < 3; ++c) sum[c] += rgba[(static_cast<std::size_t>(row) * kSize + column) * 4 + c];
        for (auto &channel : sum) channel /= 5;
        return sum;
    };
    std::vector<unsigned char> off, on;
    for (int i = 0; i < 4; ++i) off = frame(false);
    for (int i = 0; i < 5; ++i) on = frame(true);
    // The wall fills the upper rows; the floor starts below its lowest row.
    int foot = -1;
    for (int row = 0; row < kSize; ++row)
    {
        const auto pixel = at(off, row);
        if (pixel[0] > 240 && pixel[1] < 140) foot = row + 1;
    }
    Require(foot > 0 && foot + 1 < kSize / 2, "The red wall is not where the check expects it");
    const auto offFoot = at(off, foot + 1), onFoot = at(on, foot + 1);
    const auto offOpen = at(off, kSize - 2), onOpen = at(on, kSize - 2);
    std::printf("Screen-space indirect light: wall foot%s -> %s, open floor%s -> %s\n", Describe(offFoot).c_str(),
        Describe(onFoot).c_str(), Describe(offOpen).c_str(), Describe(onOpen).c_str());
    Require(onFoot[0] - onFoot[1] > offFoot[0] - offFoot[1] + 20 && onFoot[0] > offFoot[0] + 15,
        "The floor at the wall's foot does not take the wall's light" + Describe(onFoot) + Describe(offFoot));
    for (int c = 0; c < 3; ++c)
        Require(std::abs(onOpen[c] - offOpen[c]) <= 3,
            "Indirect light reached the open floor" + Describe(onOpen) + Describe(offOpen));
    Priston::Render::SetGraphicsSettings(saved);
}

// A mirror facing the camera reflects a red wall behind the camera: off screen,
// where screen-space reflections cannot reach. Once its six faces are captured
// the local probe around the camera shows the wall in the mirror, a matte
// panel in the mirror's place takes the wall's light as diffuse irradiance (one
// bounce), and a classic character facing the wall takes it as the direction
// and colour of its ambient. The scene lies far from the previous checks, so
// the probe captures it afresh.
void CheckLocalProbe(ModernRenderSystem &renderer, Scene &scene)
{
    constexpr double shift = 1000.0;
    auto mirrorAsset = Surface({0, 0, -1}, 1.0, 0.045);
    for (auto &position : mirrorAsset.meshes.front().positions) position.x += shift;
    Model mirror(renderer, std::move(mirrorAsset));
    auto matteAsset = Surface({0, 0, -1}, 0.0, 1.0);
    for (auto &position : matteAsset.meshes.front().positions) position.x += shift;
    Model matte(renderer, std::move(matteAsset));
    Character character(renderer, shift);
    auto wallAsset = RedWall();
    for (auto &position : wallAsset.meshes.front().positions)
    {
        position.x += shift;
        position.y -= 60.0;
        position.z = -150.0;
    }
    wallAsset.meshes.front().normals.assign(4, {0, 0, 1});
    Model wall(renderer, std::move(wallAsset));
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.5f; scene.environment.sunlight[c] = 0.0f; }
    // A ground as bright as the sky: the wall takes the full ambient.
    scene.environment.groundAlbedo = 1.0f;
    scene.darkness = 0;
    const float eye[3] = {static_cast<float>(shift), 0, -90};
    const auto frame = [&](const ModernActorResources &panel)
    {
        const float black[4] = {0, 0, 0, 1};
        Require(renderer.BeginFrame(kSize, kSize, black), "Probe frame failed");
        renderer.SetEnvironmentLightingFrame(&scene.environment);
        StageShaderConstants constants{};
        BuildWorldViewProjection(constants.worldViewProjection, POINT3D{static_cast<int>(shift * 256), 0, -90 * 256},
            POINT3D{static_cast<int>(shift * 256), 0, 0}, kSize, kSize, 3.14159265f / 4.0f, 20.0f, kSceneFarPlane);
        for (int axis = 0; axis < 3; ++axis) constants.cameraPosition[axis] = eye[axis];
        const float anchor[3] = {};
        renderer.DrawMesh(scene.backdrop.resources, constants, FramePointLights{}, anchor, 0, false, true, {},
            std::nullopt, nullptr);
        renderer.DrawMesh(panel, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt, nullptr);
        renderer.DrawMesh(wall.resources, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt, nullptr);
        renderer.RequestWorldViewEffects();
        renderer.CompleteWorld();
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize, "Scene readback failed");
        Require(renderer.EndFrame(kSize, kSize), "End frame failed");
        const auto offset = (static_cast<std::size_t>(kSize / 2) * kSize + kSize / 2) * 4;
        return std::array<int, 3>{rgba[offset], rgba[offset + 1], rgba[offset + 2]};
    };
    const auto before = frame(mirror.resources);
    const auto matteBefore = frame(matte.resources);
    const auto characterBefore = frame(character.resources);
    std::array<int, 3> local{};
    for (int i = 0; i < 12; ++i) local = frame(mirror.resources);
    // The backdrop alone gives (0.5, 0.5, 0) straight behind.
    Require(local[0] > local[1] + 60 && local[0] > local[2] + 60,
        "The local probe does not reflect the wall behind the camera" + Describe(local) + Describe(before));
    std::array<int, 3> bounce{};
    for (int i = 0; i < 2; ++i) bounce = frame(matte.resources);
    // The backdrop's irradiance around -z is yellow; the wall's light shifts
    // it toward red.
    Require(bounce[0] - bounce[1] > matteBefore[0] - matteBefore[1] + 12,
        "The local probe does not light a matte surface with the wall's light" + Describe(bounce) +
        Describe(matteBefore));
    std::array<int, 3> characterBounce{};
    for (int i = 0; i < 2; ++i) characterBounce = frame(character.resources);
    // Only the wall around the character is covered: its ambient takes the
    // wall's red at the classic level.
    Require(characterBounce[0] - characterBounce[1] > characterBefore[0] - characterBefore[1] + 8 &&
        characterBounce[0] - characterBounce[2] > characterBefore[0] - characterBefore[2] + 8,
        "A classic character's ambient does not take the colour of the wall it faces" + Describe(characterBounce) +
        Describe(characterBefore));
    std::printf("Local reflection probe: backdrop%s, local%s; matte backdrop%s, local%s; character classic%s, local%s\n",
        Describe(before).c_str(), Describe(local).c_str(), Describe(matteBefore).c_str(), Describe(bounce).c_str(),
        Describe(characterBefore).c_str(), Describe(characterBounce).c_str());
    scene.environment.groundAlbedo = 0.0f;
}

// With RayTracing, reflections trace the frame's ray scene: a mirror facing
// the camera reflects a red wall behind it, which neither the screen nor (with
// local probes off) any probe holds. Without ray queries the check is skipped.
void CheckRayTracedReflections(ModernRenderSystem &renderer, Scene &scene)
{
    if (!Priston::Render::RayTracingSupported())
    {
        std::printf("Ray-traced reflections: the device has no ray queries; skipped\n");
        return;
    }
    constexpr double shift = 3000.0;
    auto mirrorAsset = Surface({0, 0, -1}, 1.0, 0.045);
    for (auto &position : mirrorAsset.meshes.front().positions) position.x += shift;
    Model mirror(renderer, std::move(mirrorAsset));
    auto wallAsset = RedWall();
    for (auto &position : wallAsset.meshes.front().positions)
    {
        position.x += shift;
        position.y -= 60.0;
        position.z = -150.0;
    }
    wallAsset.meshes.front().normals.assign(4, {0, 0, 1});
    Model wall(renderer, std::move(wallAsset));
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.5f; scene.environment.sunlight[c] = 0.0f; }
    scene.darkness = 0;
    const auto saved = Priston::Render::CurrentGraphicsSettings();
    const float eye[3] = {static_cast<float>(shift), 0, -90};
    const auto frame = [&](bool rayTracing)
    {
        auto graphics = saved;
        graphics.rayTracing = rayTracing;
        graphics.localProbes = false;
        graphics.screenReflections = true;
        graphics.antiAliasing = Priston::Render::AntiAliasing::Taa;
        Priston::Render::SetGraphicsSettings(graphics);
        const float black[4] = {0, 0, 0, 1};
        Require(renderer.BeginFrame(kSize, kSize, black), "Ray reflection frame failed");
        renderer.SetEnvironmentLightingFrame(&scene.environment);
        // A sun frame makes the shadow pass build the frame's ray scene.
        DirectionalShadowFrame sun{};
        sun.enabled = true;
        sun.strength = 0.5f;
        sun.lightDirection[0] = 0.3f;
        sun.lightDirection[1] = 1.0f;
        sun.lightDirection[2] = 0.2f;
        sun.focus = POINT3D{static_cast<int>(shift * 256), 0, 0};
        renderer.SetDirectionalShadowFrame(&sun);
        StageShaderConstants constants{};
        BuildWorldViewProjection(constants.worldViewProjection, POINT3D{static_cast<int>(shift * 256), 0, -90 * 256},
            POINT3D{static_cast<int>(shift * 256), 0, 0}, kSize, kSize, 3.14159265f / 4.0f, 20.0f, kSceneFarPlane);
        for (int axis = 0; axis < 3; ++axis) constants.cameraPosition[axis] = eye[axis];
        const float anchor[3] = {};
        renderer.DrawMesh(scene.backdrop.resources, constants, FramePointLights{}, anchor, 0, false, true, {},
            std::nullopt, nullptr);
        renderer.DrawMesh(mirror.resources, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt,
            nullptr);
        renderer.DrawMesh(wall.resources, constants, FramePointLights{}, anchor, 0, true, false, {}, std::nullopt,
            nullptr);
        renderer.RequestWorldViewEffects();
        renderer.CompleteWorld();
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize, "Scene readback failed");
        Require(renderer.EndFrame(kSize, kSize), "End frame failed");
        const auto offset = (static_cast<std::size_t>(kSize / 2) * kSize + kSize / 2) * 4;
        return std::array<int, 3>{rgba[offset], rgba[offset + 1], rgba[offset + 2]};
    };
    std::array<int, 3> screen{}, traced{};
    for (int i = 0; i < 6; ++i) screen = frame(false);
    for (int i = 0; i < 6; ++i) traced = frame(true);
    Priston::Render::SetGraphicsSettings(saved);
    Require(!(screen[0] > screen[1] + 60 && screen[0] > screen[2] + 60),
        "Screen-space reflections show a wall behind the camera" + Describe(screen));
    Require(traced[0] > traced[1] + 60 && traced[0] > traced[2] + 60,
        "Traced reflections do not show the wall behind the camera" + Describe(traced) + Describe(screen));
    std::printf("Ray-traced reflections: screen-space%s, traced%s\n", Describe(screen).c_str(),
        Describe(traced).c_str());
}

// Outdoors the ambient comes from the sky above and from the ground below,
// which reflects sky and sun by its albedo, and lights the baked albedo in
// linear light. Distance fog takes the colour of
// the sky behind the surface (the backdrop probe in the horizon band) and the
// sun's forward scattering; without outdoor light, the classic fog colour.
void CheckSkyAmbientAndFog(ModernRenderSystem &renderer, Scene &scene)
{
    constexpr double albedo[3] = {0.8, 0.6, 0.4};
    const auto expect = [&](double scale) {
        std::array<double, 3> result{};
        for (int c = 0; c < 3; ++c) result[c] = EncodeSrgb(std::min(albedo[c] * scale, 1.0));
        return result;
    };
    const auto shade = [&](const smLib3d::Vec3 &normal, const float eye[3]) {
        Model surface(renderer, BakedSurface({}, 1.0, normal));
        scene.Frame(surface, eye);
        return scene.Frame(surface, eye);
    };
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.6f; scene.environment.sunlight[c] = 0.0f; }
    scene.environment.toSun[0] = 0.0f; scene.environment.toSun[1] = 1.0f; scene.environment.toSun[2] = 0.0f;
    scene.environment.groundAlbedo = 0.25f;
    scene.darkness = 0;
    const float above[3] = {-60, 100, -40}, side[3] = {100, -30, 70}, below[3] = {-60, -100, -40};
    const auto up = shade({0, 1, 0}, above), across = shade({1, 0, 0}, side), down = shade({0, -1, 0}, below);
    RequireNear(up, expect(0.6), "An upward surface does not take the sky's ambient");
    RequireNear(across, expect(0.6 * 0.5 * 1.25), "A wall does not take half sky and half ground");
    RequireNear(down, expect(0.6 * 0.25), "A downward surface does not take the ground's reflection");
    for (int c = 0; c < 3; ++c) scene.environment.sunlight[c] = 0.4f;
    RequireNear(shade({0, -1, 0}, below), expect(0.25 * (0.6 + 0.4)), "The ground does not reflect the sun");

    // Below the composition's highlight compression.
    const float fogColor[4] = {0.8f, 0, 0.8f, 1};
    std::copy_n(fogColor, 4, scene.fog);
    for (int c = 0; c < 3; ++c) scene.environment.sunlight[c] = 0.0f;
    const auto fogged = [&](const float eye[3]) {
        const double length = std::sqrt(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2]);
        Model surface(renderer, BakedSurface({}, 1.0, {eye[0] / length, eye[1] / length, eye[2] / length}));
        // The backdrop probe captures a face a frame, then filters a level a frame (thirteen-frame cycles): after
        // the light changed, two cycles take it in.
        for (int frame = 0; frame < 26; ++frame)
            scene.Frame(surface, eye);
        return scene.Frame(surface, eye);
    };
    const float east[3] = {-150, 0, 0}, north[3] = {0, 0, -150}, steep[3] = {0, 150, -40};
    scene.environment.enabled = false;
    RequireNear(fogged(east), {0.8, 0, 0.8}, "Fog without outdoor light is not the classic colour");
    scene.environment.enabled = true;
    // The backdrop's colour encodes its direction: +X red, +Z blue.
    const auto towardX = fogged(east), towardZ = fogged(north);
    Require(towardX[0] > towardX[1] + 20 && towardX[0] > towardX[2] + 20 && towardX[1] > 40,
        "Fog looking along +X does not take the sky behind" + Describe(towardX));
    Require(towardZ[2] > towardZ[0] + 20 && towardZ[2] > towardZ[1] + 20 && towardZ[1] > 40,
        "Fog looking along +Z does not take the sky behind" + Describe(towardZ));
    // Looking steeply down, the backdrop behind is dark green; the fog takes
    // the horizon above it, where green equals red.
    const auto downward = fogged(steep);
    Require(std::abs(downward[0] - downward[1]) <= 16 && downward[2] > downward[0] + 20,
        "Fog looking down does not take the horizon band" + Describe(downward));
    for (int c = 0; c < 3; ++c) scene.environment.sunlight[c] = 0.5f;
    scene.environment.toSun[0] = 1.0f; scene.environment.toSun[1] = 0.0f;
    const auto sunward = fogged(east);
    scene.environment.toSun[0] = -1.0f;
    const auto away = fogged(east);
    Require(sunward[0] + sunward[1] + sunward[2] > away[0] + away[1] + away[2] + 30 &&
        std::abs(away[0] - towardX[0]) <= 4, "The sun does not scatter forward in the fog" + Describe(sunward) +
        Describe(away));
    std::printf("Sky ambient: up%s, wall%s, down%s; fog +X%s, +Z%s, down%s, sunward%s\n", Describe(up).c_str(),
        Describe(across).c_str(), Describe(down).c_str(), Describe(towardX).c_str(), Describe(towardZ).c_str(),
        Describe(downward).c_str(), Describe(sunward).c_str());
    scene.fog[3] = 0.0f;
    scene.environment.groundAlbedo = 0.0f;
}

// Thin two-sided cut-outs (leaves) transmit part of the sun when it shines
// from behind them and stay opaque; classic wind and water scripts move the
// material's vertices with the render clock, and without a script the
// geometry stays still.
void CheckFoliage(ModernRenderSystem &renderer, Scene &scene)
{
    const float eye[3] = {0, 0, -150};
    scene.environment.enabled = true;
    for (int c = 0; c < 3; ++c) { scene.environment.ambient[c] = 0.2f; scene.environment.sunlight[c] = 0.5f; }
    // The sun behind the panel: the camera sees its unlit side.
    scene.environment.toSun[0] = 0.0f; scene.environment.toSun[1] = 0.0f; scene.environment.toSun[2] = 1.0f;
    scene.environment.groundAlbedo = 1.0f;
    scene.darkness = 0;
    const auto panel = [&](smLib3d::AlphaMode alpha, std::uint32_t script) {
        auto asset = Surface({0, 0, -1}, 0.0, 1.0);
        asset.materials.front().alphaMode = alpha;
        asset.materials.front().displacementEffect = script;
        return asset;
    };
    Model leaf(renderer, panel(smLib3d::AlphaMode::Mask, 0)), solid(renderer, panel(smLib3d::AlphaMode::Opaque, 0));
    scene.Frame(leaf, eye);
    const auto backlit = scene.Frame(leaf, eye);
    scene.Frame(solid, eye);
    const auto opaque = scene.Frame(solid, eye);
    Require(backlit[0] > opaque[0] + 30 && backlit[1] > opaque[1] + 30 && backlit[2] > opaque[2] + 30,
        "A backlit leaf does not transmit the sun" + Describe(backlit) + Describe(opaque));
    scene.environment.toSun[2] = -1.0f;
    scene.Frame(leaf, eye);
    const auto frontLit = scene.Frame(leaf, eye);
    scene.Frame(solid, eye);
    Require(std::abs(frontLit[0] - scene.Frame(solid, eye)[0]) <= 2, "A front-lit leaf transmits light");
    // Thin foliage takes a light whichever face the camera sees: seen from its
    // unlit side the leaf is lit at least as much (the forward scattering adds).
    for (int c = 0; c < 3; ++c)
        Require(backlit[c] + 2 >= frontLit[c], "A leaf seen from its unlit side lost the sun" + Describe(backlit) +
            Describe(frontLit));
    // An authored lamp (with incidence) behind the leaf lights it like one in
    // front of it, and does not light the back of an opaque panel.
    for (int c = 0; c < 3; ++c) scene.environment.sunlight[c] = 0.0f;
    scene.environment.lampRadiance = 0.1f;
    const auto lampAt = [&](Model &surface, float z) {
        scene.lights = {};
        scene.lights.lights[scene.lights.count++] = {{0, 0, z, 120}, {200, 200, 200, 0}, true};
        scene.Frame(surface, eye);
        const auto pixel = scene.Frame(surface, eye);
        scene.lights = {};
        return pixel;
    };
    const auto lampBehind = lampAt(leaf, 40), lampFront = lampAt(leaf, -40), solidBehind = lampAt(solid, 40);
    scene.environment.lampRadiance = 0.0f;
    std::printf("Foliage lamp: leaf behind%s, leaf in front%s, opaque behind%s\n", Describe(lampBehind).c_str(),
        Describe(lampFront).c_str(), Describe(solidBehind).c_str());
    for (int c = 0; c < 3; ++c)
        Require(std::abs(lampBehind[c] - lampFront[c]) <= 3 && lampBehind[c] > solidBehind[c] + 30,
            "A lamp behind a leaf does not light it like a lamp in front" + Describe(lampBehind) + Describe(lampFront));
    for (int c = 0; c < 3; ++c) scene.environment.sunlight[c] = 0.5f;

    // A narrow view of the panel's edge: moving geometry changes the image.
    const float edge[3] = {60, 0, -40};
    const auto moves = [&](std::uint32_t script) {
        Model surface(renderer, panel(smLib3d::AlphaMode::Opaque, script));
        // The local probe recaptures a face a frame (six-frame cycles) and the backdrop probe captures a face a
        // frame then filters a level a frame (thirteen-frame cycles): two backdrop cycles let both settle, in the
        // same phase of each, before the images are compared.
        constexpr int kProbeFrames = 26;
        // The wind sways to opposite sides at these clocks (several pixels).
        scene.time = 1750;
        for (int frame = 0; frame < kProbeFrames; ++frame)
            scene.Frame(surface, edge);
        const auto before = scene.image;
        scene.time = 3400;
        for (int frame = 0; frame < kProbeFrames; ++frame)
            scene.Frame(surface, edge);
        std::size_t changed = 0;
        for (std::size_t i = 0; i < before.size(); i += 4)
            changed += before[i] != scene.image[i] || before[i + 1] != scene.image[i + 1] ||
                before[i + 2] != scene.image[i + 2] ? 1 : 0;
        return changed;
    };
    const auto still = moves(0), windX = moves(0x100), windZ = moves(0x40), water = moves(0x200);
    std::printf("Foliage: backlit%s, opaque%s; changed pixels still %zu, wind x2 %zu, wind z2 %zu, water %zu\n",
        Describe(backlit).c_str(), Describe(opaque).c_str(), still, windX, windZ, water);
    Require(still == 0, "Geometry without a displacement script moved");
    Require(windX > 0 && windZ > 0 && water > 0, "Wind or water did not move the material");
    scene.time = 0;
    scene.environment.groundAlbedo = 0.0f;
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
        CheckPhotometricLights(renderer, scene);
        CheckSphereLights(renderer, scene);
        CheckScreenReflections(renderer, scene);
        CheckIndirectLight(renderer, scene);
        CheckLocalProbe(renderer, scene);
        CheckRayTracedReflections(renderer, scene);
        CheckSkyAmbientAndFog(renderer, scene);
        CheckFoliage(renderer, scene);
        CheckDebugViews(renderer, scene);
    }
    renderer.Shutdown();
}
} // namespace

int main()
{
    // The checks read the scene itself, at the output's size, and compare the
    // tone-mapped light without the colour grade.
    auto graphics = Priston::Render::CurrentGraphicsSettings();
    graphics.renderScale = 100;
    graphics.colorGrading = false;
    Priston::Render::SetGraphicsSettings(graphics);
    return RunRenderTest(L"Environment lighting", kSize, kSize, Run);
}
