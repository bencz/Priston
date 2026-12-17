#include "render/scene/RenderSystem.h"
#include "RenderTestMain.h"
#include "render/scene/RenderMath.h"
#include "render/shared/Atmosphere.h"
#include "render/shared/Clouds.h"
#include "RenderEvidence.h"
#include <smLib3d/Library.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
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

// A white matte floor through the origin, facing up.
std::shared_ptr<const smLib3d::Model> MakeFloor()
{
    smLib3d::Asset asset;
    asset.nodes.resize(1);
    asset.materials.resize(1);
    auto &material = asset.materials.front();
    material.model = smLib3d::MaterialModel::MetallicRoughness;
    material.alphaMode = smLib3d::AlphaMode::Opaque;
    material.doubleSided = true;
    material.baseColor = {1, 1, 1, 1};
    material.metallic = 0.0;
    material.roughness = 1.0;
    asset.meshes.resize(1);
    auto &mesh = asset.meshes.front();
    mesh.node = 0;
    mesh.uvSets.resize(1);
    for(const auto &corner : std::array<std::array<double, 2>, 4>{{{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}})
    {
        mesh.positions.push_back({corner[0] * 60.0, 0.0, corner[1] * 60.0});
        mesh.normals.push_back({0, 1, 0});
        mesh.tangents.push_back({1, 0, 0, 1});
        mesh.uvSets[0].push_back({corner[0] * 0.5 + 0.5, corner[1] * 0.5 + 0.5});
    }
    mesh.indices = {0, 1, 2, 2, 1, 3};
    mesh.primitives = {{0, 6, 0}};
    return std::make_shared<const smLib3d::Model>(std::move(asset));
}

struct Sky
{
    float toSun[3] = {0.0f, 1.0f, 0.0f};
    float toMoon[3] = {0.0f, 1.0f, 0.0f};
    float moon = 0.0f;
    // Fair-weather cloud cover and the weather's cloud and rain blends.
    float cover = 0.0f, cloud = 0.0f, rain = 0.0f;
    // A lightning flash, its strike toward +z, and the morning mist.
    float flash = 0.0f;
    float mist = 0.0f;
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
        floorMesh_.InitializeAsset(MakeFloor(), {});
        Require(renderer.UpdateDynamicResources(floorResources_, floorMesh_, 0), "Floor upload failed");
    }

    // Pixels of the last frame brighter than its median by threshold.
    int Bright(const std::vector<unsigned char> &rgba, int threshold) const
    {
        std::vector<int> levels;
        for(std::size_t i = 0; i < rgba.size(); i += 4)
            levels.push_back(rgba[i] + rgba[i + 1] + rgba[i + 2]);
        auto sorted = levels;
        std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
        const int median = sorted[sorted.size() / 2];
        return static_cast<int>(std::count_if(levels.begin(), levels.end(),
            [&](int level) { return level > median + threshold; }));
    }

    // The scene's light (8-bit linear) at the centre of a view along look,
    // averaged over 3x3 pixels, or offset pixels right of it.
    // mode: 0 the dome's own colour, 1 the physical sky, 2 painted scenery seen through the air.
    // rain: drawn into the scene after the world, through the frame's camera.
    std::array<double, 3> Frame(const Sky &sky, const std::array<float, 3> &look, float mode,
        float fovDegrees = 45.0f, int offset = 0, std::vector<unsigned char> *image = nullptr, bool floor = false,
        const RainFrame *rain = nullptr)
    {
        EnvironmentLightingFrame environment;
        environment.enabled = true;
        for(int c = 0; c < 3; ++c)
        {
            environment.ambient[c] = 0.2f;
            environment.sunlight[c] = 0.6f;
            environment.toSun[c] = sky.toSun[c];
        }
        environment.sky = sky.enabled;
        environment.skyCloudCover = sky.cover;
        environment.skyCloud = sky.cloud;
        environment.skyRain = sky.rain;
        environment.skyFlash = sky.flash;
        environment.mist = sky.mist;
        std::copy_n(sky.toSun, 3, environment.skyToSun);
        std::copy_n(sky.toMoon, 3, environment.skyToMoon);
        environment.skySunIlluminance = 1.0f;
        environment.skyMoonIlluminance = sky.moon;
        const float black[4] = {0, 0, 0, 1};
        // The clouds' history converges over frames: a new sky renders until it settles.
        const bool settled = lastSky_ && std::memcmp(&*lastSky_, &sky, sizeof(Sky)) == 0;
        lastSky_ = sky;
        std::vector<unsigned char> rgba;
        for(int frame = settled ? 1 : kCloudSettleFrames; frame > 0; --frame)
        {
            // The clouds march at most every kCloudMarchInterval: a settling sky waits for each march.
            if(!settled && frame != kCloudSettleFrames)
                std::this_thread::sleep_until(lastFrame_ + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                    std::chrono::duration<double>(kCloudMarchInterval) + std::chrono::milliseconds(2)));
            lastFrame_ = std::chrono::steady_clock::now();
            Require(renderer_.BeginFrame(kSize, kSize, black), "Frame failed");
            renderer_.SetEnvironmentLightingFrame(&environment);
            StageShaderConstants constants{};
            // Over the floor the camera looks down at it from above.
            const POINT3D eye = floor ? POINT3D{0, 100 * 256, -40 * 256} : POINT3D{0, 0, 0};
            const POINT3D target = floor ? POINT3D{0, 0, 0} : POINT3D{static_cast<int>(look[0] * 256000.0f),
                static_cast<int>(look[1] * 256000.0f), static_cast<int>(look[2] * 256000.0f)};
            BuildWorldViewProjection(constants.worldViewProjection, eye, target, kSize, kSize,
                fovDegrees * static_cast<float>(kPi) / 180.0f, 20.0f, kSceneFarPlane);
            constants.cameraPosition[1] = eye.y / 256.0f;
            constants.cameraPosition[2] = eye.z / 256.0f;
            constants.atmosphere[0] = mode;
            const float anchor[3] = {};
            renderer_.DrawMesh(resources_, constants, FramePointLights{}, anchor, 0, false, true, {}, std::nullopt, nullptr);
            if(floor)
            {
                auto floorConstants = constants;
                floorConstants.atmosphere[0] = 0.0f;
                renderer_.DrawMesh(floorResources_, floorConstants, FramePointLights{}, anchor, 0, true, false, {},
                    std::nullopt, nullptr);
            }
            renderer_.CompleteWorld();
            if(rain)
            {
                const float centre[3] = {look[0] * kRainVolumeAhead, constants.cameraPosition[1],
                    look[2] * kRainVolumeAhead};
                renderer_.DrawRain(*rain, constants.worldViewProjection, constants.cameraPosition, centre,
                    0.5f / std::tan(fovDegrees * static_cast<float>(kPi) / 360.0f), kSize, kSize);
            }
            int width = 0, height = 0;
            Require(renderer_.ReadSceneColor(rgba, width, height) && width == kSize && height == kSize,
                "Scene readback failed");
            Require(renderer_.EndFrame(kSize, kSize), "End frame failed");
        }
        std::array<double, 3> sum{};
        for(int y = kSize / 2 - 1; y <= kSize / 2 + 1; ++y)
            for(int x = kSize / 2 + offset - 1; x <= kSize / 2 + offset + 1; ++x)
                for(int c = 0; c < 3; ++c)
                    sum[c] += rgba[(static_cast<std::size_t>(y) * kSize + x) * 4 + c] / 9.0;
        if(image) *image = std::move(rgba);
        return sum;
    }

private:
    // Frames a new sky renders before its readback: the clouds keep a tenth of each march a visit, every fourth frame.
    static constexpr int kCloudSettleFrames = 48;
    std::optional<Sky> lastSky_;
    std::chrono::steady_clock::time_point lastFrame_{};
    ModernRenderSystem &renderer_;
    ActorFrameMesh mesh_, floorMesh_;
    ModernActorResources resources_, floorResources_;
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
        // The aureole: a glow that burns white around the disc and fades into the sky within tens of degrees.
        const auto glow = scene.Frame(noon, sun, true, 45.0f, 14);
        const auto glowFar = scene.Frame(noon, Direction(20, 45), true);
        const auto opposite = scene.Frame(noon, Direction(200, 45), true);
        std::printf("Noon: zenith%s, horizon%s, sun%s, ten degrees beside it%s, twenty-five%s, opposite%s\n",
            Describe(zenith).c_str(), Describe(horizon).c_str(), Describe(atSun).c_str(), Describe(glow).c_str(),
            Describe(glowFar).c_str(), Describe(opposite).c_str());
        Require(zenith[2] > zenith[1] && zenith[1] > zenith[0], "The noon zenith is not blue" + Describe(zenith));
        Require(Luminance(horizon) > Luminance(zenith) && horizon[2] / horizon[0] < zenith[2] / zenith[0],
            "The horizon is not brighter and paler than the zenith" + Describe(horizon) + Describe(zenith));
        Require(Luminance(atSun) > 250.0, "The sun's disc is missing" + Describe(atSun));
        // The morning mist widens the sun's glow into a soft bright patch.
        Sky misty = noon;
        misty.mist = 1.0f;
        const auto mistyFar = scene.Frame(misty, Direction(20, 45), true);
        std::printf("Mist: twenty-five degrees from the sun%s against%s\n", Describe(mistyFar).c_str(),
            Describe(glowFar).c_str());
        Require(Luminance(mistyFar) > Luminance(glowFar) + 20.0, "The mist does not widen the sun's glow" +
            Describe(mistyFar) + Describe(glowFar));
        Require(Luminance(glow) > Luminance(glowFar) + 20.0 && Luminance(glowFar) > Luminance(opposite) + 5.0,
            "The sun's aureole does not fade away from the disc" + Describe(glow) + Describe(glowFar) +
            Describe(opposite));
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

        // Rain closes the sky: a grey zenith, the sun hidden behind the clouds.
        Sky rain = noon;
        rain.cover = 0.4f;
        rain.cloud = rain.rain = 1.0f;
        const auto overcast = scene.Frame(rain, Direction(200, 80), true);
        const auto hidden = scene.Frame(rain, sun, true, 4.0f);
        std::vector<unsigned char> view;
        scene.Frame(rain, Direction(200, 45), true, 90.0f, 0, &view);
        SaveRenderEvidence(view, kSize, kSize, "atmosphere-rain");
        std::printf("Rain: zenith%s, sun%s\n", Describe(overcast).c_str(), Describe(hidden).c_str());

        // A lightning strike lights the storm's clouds from inside on its side of the sky (toward +z, 19 degrees up).
        Sky strike = rain;
        strike.flash = 1.0f;
        const auto struckSide = scene.Frame(strike, Direction(90, 19), true);
        const auto farSide = scene.Frame(strike, Direction(270, 19), true);
        const auto stormSide = scene.Frame(rain, Direction(90, 19), true);
        const auto stormFar = scene.Frame(rain, Direction(270, 19), true);
        std::printf("Lightning: struck side%s against%s, far side%s against%s\n", Describe(struckSide).c_str(),
            Describe(stormSide).c_str(), Describe(farSide).c_str(), Describe(stormFar).c_str());
        Require(Luminance(struckSide) > Luminance(stormSide) + 30.0 && Luminance(farSide) < Luminance(stormFar) + 10.0,
            "A lightning strike does not light the clouds on its side" + Describe(struckSide) + Describe(stormSide));

        // A fair-weather sky: clouds and blue gaps alternate around it.
        Sky fair = noon;
        fair.cover = 0.5f;
        double least = 1e9, most = 0.0;
        for(int azimuth = 0; azimuth < 360; azimuth += 30)
        {
            const auto pixel = scene.Frame(fair, Direction(azimuth, 35), true);
            const double ratio = pixel[0] / std::max(pixel[2], 1.0);
            least = std::min(least, ratio);
            most = std::max(most, ratio);
        }
        scene.Frame(fair, Direction(200, 45), true, 90.0f, 0, &view);
        SaveRenderEvidence(view, kSize, kSize, "atmosphere-fair");
        std::printf("Fair weather: red to blue from %.2f to %.2f around the sky\n", least, most);
        Require(most - least > 0.15, "A fair-weather sky has no clouds between its gaps");
        // The clouds march at most every kCloudMarchInterval; the frames in between keep the last march.
        {
            const auto start = std::chrono::steady_clock::now();
            const auto before = renderer.CloudMarches();
            for(int frame = 0; frame < 4; ++frame)
                scene.Frame(fair, Direction(200, 45), true);
            const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            Require(renderer.CloudMarches() - before <= static_cast<std::uint64_t>(elapsed / kCloudMarchInterval) + 1,
                "The clouds marched more often than every kCloudMarchInterval");
            std::this_thread::sleep_for(std::chrono::duration<double>(kCloudMarchInterval * 1.2));
            const auto waited = renderer.CloudMarches();
            scene.Frame(fair, Direction(200, 45), true);
            Require(renderer.CloudMarches() == waited + 1, "A frame after the march interval kept the last march");
        }

        // The moon: bright where the sun lights its face from behind the viewer,
        // dark at its centre when the sun has just set below it (a crescent).
        Sky fullMoon = night;
        const auto fullDisc = scene.Frame(fullMoon, moon, true, 6.0f);
        const auto besideMoon = scene.Frame(fullMoon, moon, true, 6.0f, 20);
        Sky newMoon = night;
        const auto beside = Direction(270, -5);
        std::copy(beside.begin(), beside.end(), newMoon.toSun);
        const auto darkDisc = scene.Frame(newMoon, moon, true, 6.0f);
        std::printf("Moon: full%s, beside it%s, a crescent%s\n", Describe(fullDisc).c_str(),
            Describe(besideMoon).c_str(), Describe(darkDisc).c_str());
        Require(Luminance(fullDisc) > Luminance(besideMoon) + 80.0 && Luminance(darkDisc) < Luminance(fullDisc) - 80.0,
            "The moon's disc or its phase is missing" + Describe(fullDisc) + Describe(darkDisc));

        // Stars: on a clear night, not by day nor behind rain clouds.
        Sky starry = night;
        starry.moon = 0.0f;
        std::vector<unsigned char> image;
        scene.Frame(starry, Direction(200, 70), true, 60.0f, 0, &image);
        SaveRenderEvidence(image, kSize, kSize, "atmosphere-stars");
        const int nightStars = scene.Bright(image, 60);
        // By day the view keeps the sun's aureole out of it.
        scene.Frame(noon, Direction(200, 70), true, 30.0f, 0, &image);
        const int dayStars = scene.Bright(image, 60);
        Sky cloudyNight = starry;
        cloudyNight.cover = 0.4f;
        cloudyNight.cloud = cloudyNight.rain = 1.0f;
        scene.Frame(cloudyNight, Direction(200, 70), true, 60.0f, 0, &image);
        const int hiddenStars = scene.Bright(image, 60);
        std::printf("Stars: %d at night, %d by day, %d behind rain clouds\n", nightStars, dayStars, hiddenStars);
        Require(nightStars >= 3 && dayStars == 0 && hiddenStars == 0, "The stars do not follow the night and the clouds");

        // Painted scenery takes a share of the air's colour at the horizon.
        const auto paintedHill = scene.Frame(noon, Direction(200, 2), 0.0f);
        const auto hazedHill = scene.Frame(noon, Direction(200, 2), 2.0f);
        std::printf("Hill: painted%s, through the air%s\n", Describe(paintedHill).c_str(), Describe(hazedHill).c_str());
        Require(hazedHill[2] > paintedHill[2] + 20.0 && hazedHill[1] < paintedHill[1],
            "Distant scenery does not take the air's colour" + Describe(hazedHill) + Describe(paintedHill));

        // The clouds' shadow: the sunlit floor darkens under a fair-weather sky
        // the clouds close; an overcast weather, which already dims the
        // direct light, takes their shadow away.
        Sky closed = noon;
        closed.cover = 1.0f;
        Sky overcastWeather = closed;
        overcastWeather.cloud = 1.0f;
        const auto clearFloor = scene.Frame(noon, sun, true, 45.0f, 0, nullptr, true);
        const auto shadedFloor = scene.Frame(closed, sun, true, 45.0f, 0, nullptr, true);
        const auto overcastFloor = scene.Frame(overcastWeather, sun, true, 45.0f, 0, nullptr, true);
        Require(overcast[2] / std::max(overcast[0], 1.0) < 1.3, "The rainy sky is not grey" + Describe(overcast));
        Require(Luminance(hidden) < 0.5 * Luminance(atSun), "The clouds do not hide the sun" + Describe(hidden));
        std::printf("Floor: clear%s, under closing clouds%s, overcast weather%s\n", Describe(clearFloor).c_str(),
            Describe(shadedFloor).c_str(), Describe(overcastFloor).c_str());
        Require(LinearLuminance(shadedFloor) < 0.85 * LinearLuminance(clearFloor),
            "The clouds cast no shadow on the floor" + Describe(shadedFloor) + Describe(clearFloor));
        Require(LinearLuminance(overcastFloor) > 0.95 * LinearLuminance(clearFloor),
            "The clouds' shadow adds to the overcast weather's" + Describe(overcastFloor) + Describe(clearFloor));

        // The band just below the horizon: a closing sky's deck reaches down over it, an open sky leaves it the air's
        // glow (the shader skips the deck's reads there).
        const auto openBand = scene.Frame(noon, Direction(200, -1), true);
        const auto deckBand = scene.Frame(closed, Direction(200, -1), true);
        std::printf("Below the horizon: open%s, under a closing deck%s\n", Describe(openBand).c_str(),
            Describe(deckBand).c_str());
        Require(Luminance(deckBand) < Luminance(openBand) - 15.0,
            "The closing deck does not reach below the horizon" + Describe(deckBand) + Describe(openBand));

        // Rain: bright streaks before the grey sky, hidden under a roof the occlusion map holds over the camera; only
        // the far drops, beyond the map's 1024 units, still fall.
        std::vector<float> open(static_cast<std::size_t>(kRainOcclusionCells) * kRainOcclusionCells, kRainNoSurface);
        std::vector<float> roofed(open.size(), 1.0e6f);
        RainFrame falling;
        falling.rain = 1.0f;
        falling.clock = 1.0f;
        falling.radiance[0] = falling.radiance[1] = falling.radiance[2] = 3.0f;
        falling.occlusion = open.data();
        falling.occlusionReady = true;
        falling.occlusionGeneration = 1;
        RainFrame sheltered = falling;
        sheltered.occlusion = roofed.data();
        sheltered.occlusionGeneration = 2;
        const auto streaks = [&](const RainFrame *frame) {
            std::vector<unsigned char> image;
            scene.Frame(rain, Direction(200, 10), true, 90.0f, 0, &image, false, frame);
            return image;
        };
        const auto dry = streaks(nullptr);
        const auto wet = streaks(&falling);
        const auto covered = streaks(&sheltered);
        SaveRenderEvidence(wet, kSize, kSize, "atmosphere-rain-streaks");
        const auto brighter = [&](const std::vector<unsigned char> &image) {
            int count = 0;
            for(std::size_t i = 0; i < image.size(); i += 4)
                count += image[i] + image[i + 1] + image[i + 2] > dry[i] + dry[i + 1] + dry[i + 2] + 30 ? 1 : 0;
            return count;
        };
        std::printf("Rain: %d pixels streaked in the open, %d under a roof\n", brighter(wet), brighter(covered));
        Require(brighter(wet) > 400 && brighter(covered) < brighter(wet) / 10,
            "The rain does not streak the open sky or falls under a roof");
    }
    renderer.Shutdown();
}
} // namespace

int main(int argc, char **argv)
{
    TakeRenderEvidenceArgument(argc, argv);
    return RunRenderTest(L"Atmosphere", kSize, kSize, Run);
}
