#include "render/scene/RenderSystem.h"
#include "RenderTestMain.h"
#include "render/scene/RenderMath.h"
#include "render/shared/Atmosphere.h"
#include "RenderEvidence.h"
#include <smLib3d/Library.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR *CheckOtherPlayPosi(int, int, int) { throw std::runtime_error("Atmosphere test reached legacy collision"); }
DWORD GetSpeedSum(char *) { throw std::runtime_error("Atmosphere test reached legacy asset cache"); }
DWORD dwPlayTime = 0;
#ifdef _WIN32
int smPlayWindowMessage() { throw std::runtime_error("Atmosphere test reached legacy message pump"); }
#endif

namespace
{
using namespace Priston::Render;
constexpr int kSize = 64;
constexpr double kPi = 3.14159265358979323846;

void Require(bool condition, const std::string &message)
{
    if(!condition) throw std::runtime_error(message);
}

std::string Describe(const std::array<double, 3> &pixel)
{
    char text[64];
    std::snprintf(text, sizeof(text), " (%.1f, %.1f, %.1f)", pixel[0], pixel[1], pixel[2]);
    return text;
}

double Luminance(const std::array<double, 3> &pixel)
{
    return 0.2126 * pixel[0] + 0.7152 * pixel[1] + 0.0722 * pixel[2];
}

// The readback is display-encoded: light ratios compare decoded values.
double LinearLuminance(const std::array<double, 3> &pixel)
{
    std::array<double, 3> linear{};
    for(int c = 0; c < 3; ++c)
    {
        const double v = pixel[c] / 255.0;
        linear[c] = v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    }
    return Luminance(linear);
}

// An unlit green sphere around the origin: its own colour where the physical
// sky is not shown.
std::shared_ptr<const smLib3d::Model> MakeDome()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(1);
    auto &material = asset.materials.front();
    material.model = smLib3d::MaterialModel::Unlit;
    material.alphaMode = smLib3d::AlphaMode::Opaque;
    material.doubleSided = true;
    material.baseColor = {0.2, 0.6, 0.1, 1};
    asset.meshes.resize(1);
    auto &mesh = asset.meshes.front();
    mesh.node = 0;
    mesh.uvSets.resize(1);
    constexpr int rings = 48, segments = 96;
    constexpr double radius = 12000.0;
    for(int ring = 0; ring <= rings; ++ring)
        for(int segment = 0; segment <= segments; ++segment)
        {
            const double theta = kPi * ring / rings, phi = 2.0 * kPi * segment / segments;
            const double x = std::sin(theta) * std::cos(phi), y = std::cos(theta), z = std::sin(theta) * std::sin(phi);
            mesh.positions.push_back({x * radius, y * radius, z * radius});
            mesh.normals.push_back({-x, -y, -z});
            mesh.tangents.push_back({1, 0, 0, 1});
            mesh.uvSets[0].push_back({0, 0});
            mesh.colors.push_back({1, 1, 1, 1});
        }
    for(int ring = 0; ring < rings; ++ring)
        for(int segment = 0; segment < segments; ++segment)
        {
            const auto first = static_cast<smLib3d::Index>(ring * (segments + 1) + segment);
            const auto below = first + segments + 1;
            mesh.indices.insert(mesh.indices.end(), {first, below, first + 1, first + 1, below, below + 1});
        }
    mesh.primitives = {{0, static_cast<smLib3d::Index>(mesh.indices.size()), 0}};
    return std::make_shared<const smLib3d::Model>(std::move(asset));
}

struct Sky
{
    float toSun[3] = {0.0f, 1.0f, 0.0f};
    float toMoon[3] = {0.0f, 1.0f, 0.0f};
    float moon = 0.0f;
    bool enabled = true;
};

std::array<float, 3> Direction(double azimuthDegrees, double elevationDegrees)
{
    const double azimuth = azimuthDegrees * kPi / 180.0, elevation = elevationDegrees * kPi / 180.0;
    return {static_cast<float>(std::cos(elevation) * std::cos(azimuth)), static_cast<float>(std::sin(elevation)),
        static_cast<float>(std::cos(elevation) * std::sin(azimuth))};
}

class Scene
{
public:
    explicit Scene(ModernRenderSystem &renderer) : renderer_(renderer)
    {
        mesh_.InitializeAsset(MakeDome(), {});
        Require(renderer.UpdateDynamicResources(resources_, mesh_, 0), "Dome upload failed");
    }

    // The scene's light (8-bit linear) at the centre of a view along look,
    // averaged over 3x3 pixels, or offset pixels right of it.
    std::array<double, 3> Frame(const Sky &sky, const std::array<float, 3> &look, bool atmosphere,
        float fovDegrees = 45.0f, int offset = 0, std::vector<unsigned char> *image = nullptr)
    {
        EnvironmentLightingFrame environment;
        environment.enabled = true;
        environment.sky = sky.enabled;
        std::copy_n(sky.toSun, 3, environment.skyToSun);
        std::copy_n(sky.toMoon, 3, environment.skyToMoon);
        environment.skySunIlluminance = 1.0f;
        environment.skyMoonIlluminance = sky.moon;
        const float black[4] = {0, 0, 0, 1};
        Require(renderer_.BeginFrame(kSize, kSize, black), "Frame failed");
        renderer_.SetEnvironmentLightingFrame(&environment);
        StageShaderConstants constants{};
        const POINT3D target{static_cast<int>(look[0] * 256000.0f), static_cast<int>(look[1] * 256000.0f),
            static_cast<int>(look[2] * 256000.0f)};
        BuildWorldViewProjection(constants.worldViewProjection, POINT3D{0, 0, 0}, target, kSize, kSize,
            fovDegrees * static_cast<float>(kPi) / 180.0f, 20.0f, kSceneFarPlane);
        constants.atmosphere[0] = atmosphere ? 1.0f : 0.0f;
        const float anchor[3] = {};
        renderer_.DrawMesh(resources_, constants, FramePointLights{}, anchor, 0, false, true, {}, std::nullopt, nullptr);
        renderer_.CompleteWorld();
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        Require(renderer_.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize,
            "Scene readback failed");
        Require(renderer_.EndFrame(kSize, kSize), "End frame failed");
        std::array<double, 3> sum{};
        for(int y = kSize / 2 - 1; y <= kSize / 2 + 1; ++y)
            for(int x = kSize / 2 + offset - 1; x <= kSize / 2 + offset + 1; ++x)
                for(int c = 0; c < 3; ++c)
                    sum[c] += rgba[(static_cast<std::size_t>(y) * kSize + x) * 4 + c] / 9.0;
        if(image) *image = std::move(rgba);
        return sum;
    }

private:
    ModernRenderSystem &renderer_;
    ActorFrameMesh mesh_;
    ModernActorResources resources_;
};

void Run(Priston::Platform::NativeWindowHandle window)
{
    ModernRenderSystem renderer;
    Require(renderer.Initialize(window, kSize, kSize, false, 1), "Renderer initialization failed");
    {
        Scene scene(renderer);
        // Until a frame brings the sky's lights, a sky backdrop keeps its own colour.
        Sky none;
        none.enabled = false;
        const auto painted = scene.Frame(none, Direction(0, 30), false);
        const auto early = scene.Frame(none, Direction(0, 30), true);
        Require(painted == early, "A sky backdrop without the atmosphere's tables changed" + Describe(early) +
            Describe(painted));

        // Noon, the sun high in the east-south-east.
        Sky noon;
        const auto sun = Direction(20, 70);
        std::copy(sun.begin(), sun.end(), noon.toSun);
        const auto zenith = scene.Frame(noon, Direction(200, 80), true);
        const auto horizon = scene.Frame(noon, Direction(200, 3), true);
        std::vector<unsigned char> disc;
        const auto atSun = scene.Frame(noon, sun, true, 4.0f, 0, &disc);
        SaveRenderEvidence(disc, kSize, kSize, "atmosphere-sun");
        const auto besideSun = scene.Frame(noon, sun, true, 4.0f, 16);
        std::printf("Noon: zenith%s, horizon%s, sun%s, one degree beside it%s\n", Describe(zenith).c_str(),
            Describe(horizon).c_str(), Describe(atSun).c_str(), Describe(besideSun).c_str());
        Require(zenith[2] > zenith[1] && zenith[1] > zenith[0], "The noon zenith is not blue" + Describe(zenith));
        Require(Luminance(horizon) > Luminance(zenith) && horizon[2] / horizon[0] < zenith[2] / zenith[0],
            "The horizon is not brighter and paler than the zenith" + Describe(horizon) + Describe(zenith));
        Require(Luminance(atSun) > 2.0 * Luminance(besideSun) && Luminance(atSun) > 200.0,
            "The sun's disc is missing" + Describe(atSun) + Describe(besideSun));
        Require(painted != zenith, "The atmosphere did not replace the backdrop's colour");

        // Sunset: the sun two degrees above the western horizon.
        Sky sunset;
        const auto low = Direction(180, 2);
        std::copy(low.begin(), low.end(), sunset.toSun);
        const auto toward = scene.Frame(sunset, Direction(170, 4), true);
        const auto away = scene.Frame(sunset, Direction(0, 4), true);
        std::printf("Sunset: horizon toward the sun%s, away from it%s\n", Describe(toward).c_str(),
            Describe(away).c_str());
        Require(toward[0] > toward[2] && toward[0] / std::max(toward[2], 1.0) > 1.2 * away[0] / std::max(away[2], 1.0),
            "The horizon does not redden toward the setting sun" + Describe(toward) + Describe(away));

        // Night: the sun far below the horizon and the moon high.
        Sky night;
        const auto below = Direction(90, -60), moon = Direction(270, 60);
        std::copy(below.begin(), below.end(), night.toSun);
        std::copy(moon.begin(), moon.end(), night.toMoon);
        night.moon = kMoonSkyIlluminance;
        const auto dark = scene.Frame(night, Direction(200, 80), true);
        std::printf("Night: zenith%s\n", Describe(dark).c_str());
        Require(Luminance(dark) > 0.5 && LinearLuminance(dark) < LinearLuminance(zenith) / 8.0 && dark[2] >= dark[0],
            "The moonlit night sky is not a dim blue" + Describe(dark) + Describe(zenith));
    }
    renderer.Shutdown();
}
} // namespace

int main(int argc, char **argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    return RunRenderTest(L"Atmosphere", kSize, kSize, Run);
}
