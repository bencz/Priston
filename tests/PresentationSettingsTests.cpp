#include "presentation/PresentationSettings.h"

#include <cstdio>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
using namespace Priston::Presentation;

void Require(bool condition, const char* message)
{
    if(!condition)
        throw std::runtime_error(message);
}

using Values = std::map<std::string, std::string>;

SettingReader Reader(const Values& values)
{
    return [&values](const char* key) -> const char* {
        const auto found = values.find(key);
        return found == values.end() ? nullptr : found->second.c_str();
    };
}

bool Same(const GraphicsSettings& a, const GraphicsSettings& b)
{
    return a.preset == b.preset && a.vsync == b.vsync && a.frameRateLimit == b.frameRateLimit &&
        a.multisampleLimit == b.multisampleLimit && a.temporalAntialiasing == b.temporalAntialiasing &&
        a.ambientOcclusion == b.ambientOcclusion && a.contactShadows == b.contactShadows &&
        a.screenReflections == b.screenReflections && a.indirectLight == b.indirectLight &&
        a.localProbes == b.localProbes &&
        a.volumetric == b.volumetric && a.shadowQuality == b.shadowQuality && a.depthOfField == b.depthOfField &&
        a.cameraMotionBlur == b.cameraMotionBlur && a.pointShadows == b.pointShadows &&
        a.pixelPointLighting == b.pixelPointLighting && a.toneMapping == b.toneMapping &&
        a.renderScale == b.renderScale && a.mesopicVision == b.mesopicVision && a.lensEffects == b.lensEffects &&
        a.colorGrading == b.colorGrading && a.physicalSky == b.physicalSky && a.clouds == b.clouds &&
        a.rayTracing == b.rayTracing;
}

void TestPresets()
{
    const auto high = PresetGraphicsSettings(QualityPreset::High);
    Require(high.vsync && high.frameRateLimit == 0 && high.multisampleLimit == 1 && high.temporalAntialiasing &&
        high.ambientOcclusion && high.contactShadows && high.screenReflections && high.indirectLight &&
        high.localProbes && high.clouds &&
        high.volumetric == VolumetricQuality::High && high.depthOfField && high.cameraMotionBlur && high.pointShadows &&
        high.pixelPointLighting && high.toneMapping == ToneMapping::PbrNeutral && high.renderScale == 87,
        "the High preset changed");
    Require(Same(high, GraphicsSettings{}), "the defaults are not the High preset");

    const auto low = PresetGraphicsSettings(QualityPreset::Low);
    Require(low.preset == QualityPreset::Low && low.vsync && low.multisampleLimit == 1 &&
        !low.temporalAntialiasing && !low.ambientOcclusion && !low.contactShadows && !low.screenReflections &&
        !low.indirectLight && !low.clouds &&
        !low.localProbes && low.volumetric == VolumetricQuality::Off && !low.depthOfField && !low.cameraMotionBlur &&
        !low.pointShadows && !low.pixelPointLighting,
        "the Low preset changed");

    const auto medium = PresetGraphicsSettings(QualityPreset::Medium);
    Require(medium.temporalAntialiasing && medium.ambientOcclusion && medium.localProbes &&
        medium.pixelPointLighting && !medium.contactShadows && !medium.screenReflections && !medium.indirectLight &&
        medium.volumetric == VolumetricQuality::Low && !medium.depthOfField && !medium.cameraMotionBlur &&
        !medium.pointShadows && medium.renderScale == 77,
        "the Medium preset changed");

    auto ultra = PresetGraphicsSettings(QualityPreset::Ultra);
    Require(ultra.multisampleLimit == 4 && ultra.renderScale == 100 && ultra.rayTracing && !high.rayTracing &&
        ultra.shadowQuality == ShadowQuality::Ultra && high.shadowQuality == ShadowQuality::High,
        "the Ultra preset changed");
    ultra.multisampleLimit = high.multisampleLimit;
    ultra.renderScale = high.renderScale;
    ultra.rayTracing = high.rayTracing;
    ultra.shadowQuality = high.shadowQuality;
    ultra.preset = high.preset;
    Require(Same(ultra, high), "Ultra differs from High beyond MSAA, render scale, ray tracing and sun shadows");
}

void TestReading()
{
    // A file written before the registry: the launcher's MSAA is ignored.
    const Values legacy = {{"MSAA", "8"}, {"Graphic", "0"}};
    Require(Same(ReadGraphicsSettings(Reader(legacy)), PresetGraphicsSettings(QualityPreset::High)),
        "a legacy file did not start from the High preset");

    const Values ultra = {{"GraphicsPreset", "uLtRa"}, {"MSAA", "4"}, {"VSync", "ON"}};
    Require(Same(ReadGraphicsSettings(Reader(ultra)), PresetGraphicsSettings(QualityPreset::Ultra)),
        "a preset with matching keys did not stay that preset");

    const Values custom = {{"GraphicsPreset", "Low"}, {"TemporalAA", "true"}, {"PointLighting", "PIXEL"},
        {"ToneMapper", "AgX"}, {"FrameRateLimit", "144"}, {"VSync", "0"}};
    const auto read = ReadGraphicsSettings(Reader(custom));
    Require(read.preset == QualityPreset::Custom && read.temporalAntialiasing && read.pixelPointLighting &&
        read.toneMapping == ToneMapping::AgX && read.frameRateLimit == 144 && !read.vsync &&
        !read.ambientOcclusion && !read.depthOfField,
        "overrides were not applied over the preset");

    const Values invalid = {{"GraphicsPreset", "Medium"}, {"MSAA", "16"}, {"VSync", "maybe"},
        {"FrameRateLimit", "5000"}, {"DepthOfField", ""}, {"PointLighting", "per-pixel"}, {"ToneMapper", "aces"}};
    Require(Same(ReadGraphicsSettings(Reader(invalid)), PresetGraphicsSettings(QualityPreset::Medium)),
        "invalid values replaced the preset's values");

    const Values independent = {{"GraphicsPreset", "High"}, {"VSync", "off"}, {"FrameRateLimit", "120"},
        {"ToneMapper", "agx"}, {"MesopicVision", "on"}};
    const auto highUnsynchronized = ReadGraphicsSettings(Reader(independent));
    Require(highUnsynchronized.preset == QualityPreset::High && !highUnsynchronized.vsync &&
        highUnsynchronized.frameRateLimit == 120 && highUnsynchronized.toneMapping == ToneMapping::AgX &&
        highUnsynchronized.mesopicVision,
        "VSync, the frame-rate limit, the tone mapper or night vision changed the preset");

    for(const auto& [value, quality] : {std::pair<const char*, VolumetricQuality>{"off", VolumetricQuality::Off},
        {"LOW", VolumetricQuality::Low}, {"high", VolumetricQuality::High}, {"on", VolumetricQuality::High},
        {"0", VolumetricQuality::Off}})
    {
        const Values volumetric = {{"GraphicsPreset", "High"}, {"VolumetricLight", value}};
        Require(ReadGraphicsSettings(Reader(volumetric)).volumetric == quality, "a volumetric quality was not parsed");
    }
    const Values medium = {{"GraphicsPreset", "Medium"}, {"VolumetricLight", "low"}};
    Require(ReadGraphicsSettings(Reader(medium)).preset == QualityPreset::Medium,
        "Medium's volumetric quality made the preset custom");

    const Values unknownPreset = {{"GraphicsPreset", "Extreme"}};
    Require(Same(ReadGraphicsSettings(Reader(unknownPreset)), PresetGraphicsSettings(QualityPreset::High)),
        "an unknown preset did not select High");

    for(const char* value : {"off", "1"})
    {
        const Values msaa = {{"GraphicsPreset", "Ultra"}, {"MSAA", value}};
        Require(ReadGraphicsSettings(Reader(msaa)).multisampleLimit == 1, "MSAA off was not parsed");
    }
    for(unsigned int samples : {2u, 4u, 8u})
    {
        const Values msaa = {{"GraphicsPreset", "High"}, {"MSAA", std::to_string(samples)}};
        Require(ReadGraphicsSettings(Reader(msaa)).multisampleLimit == samples, "an MSAA count was not parsed");
    }
    // The render resolution is a percent of the output from 50 to 100.
    for(const auto& [value, percent] : {std::pair<const char*, unsigned int>{"50", 50}, {"67", 67}, {"100", 100},
        {"49", 87}, {"101", 87}, {"half", 87}})
    {
        const Values scale = {{"GraphicsPreset", "High"}, {"RenderScale", value}};
        Require(ReadGraphicsSettings(Reader(scale)).renderScale == percent, "a render scale was not parsed");
    }
    const Values scaled = {{"GraphicsPreset", "High"}, {"RenderScale", "67"}};
    Require(ReadGraphicsSettings(Reader(scaled)).preset == QualityPreset::Custom,
        "a changed render scale still matched the preset");
}

void TestPresetSelection()
{
    GraphicsSettings settings;
    settings.vsync = false;
    settings.frameRateLimit = 75;
    settings.toneMapping = ToneMapping::AgX;
    settings.mesopicVision = true;
    settings.lensEffects = false;
    settings.colorGrading = false;
    settings.physicalSky = false;
    const auto low = ApplyQualityPreset(settings, QualityPreset::Low);
    Require(low.preset == QualityPreset::Low && !low.vsync && low.frameRateLimit == 75 &&
        low.toneMapping == ToneMapping::AgX && low.mesopicVision && !low.lensEffects && !low.colorGrading &&
        !low.physicalSky &&
        !low.temporalAntialiasing &&
        !low.pixelPointLighting,
        "a preset did not keep VSync, the frame-rate limit, the tone mapper and night vision");
    Require(MatchingPreset(low) == QualityPreset::Low, "a preset's quality was not recognized");

    auto custom = low;
    custom.depthOfField = true;
    Require(MatchingPreset(custom) == QualityPreset::Custom, "a changed option still matched its preset");
    Require(Same(ApplyQualityPreset(custom, QualityPreset::Custom), [&] {
        auto expected = custom;
        expected.preset = QualityPreset::Custom;
        return expected;
    }()), "Custom changed the quality fields");
    auto ultra = PresetGraphicsSettings(QualityPreset::High);
    ultra.multisampleLimit = 4;
    ultra.renderScale = 100;
    ultra.rayTracing = true;
    ultra.shadowQuality = ShadowQuality::Ultra;
    Require(MatchingPreset(ultra) == QualityPreset::Ultra,
        "High with MSAA 4, full resolution, ray tracing and soft sun shadows is not Ultra");
    Require(std::string(QualityPresetName(QualityPreset::Medium)) == "Medium", "a preset name changed");
}

void TestWriting()
{
    unsigned int count = 0;
    const char* const* keys = GraphicsSettingKeys(&count);
    Require(keys && count == 24, "the graphics key list changed");

    GraphicsSettings custom = PresetGraphicsSettings(QualityPreset::Medium);
    custom.preset = QualityPreset::Custom;
    custom.vsync = false;
    custom.frameRateLimit = 90;
    custom.multisampleLimit = 8;
    custom.depthOfField = true;
    custom.indirectLight = true;
    custom.pixelPointLighting = false;
    custom.toneMapping = ToneMapping::AgX;
    custom.renderScale = 67;
    custom.rayTracing = true;
    custom.colorGrading = false;
    custom.shadowQuality = ShadowQuality::Ultra;
    for(const auto& settings : {custom, PresetGraphicsSettings(QualityPreset::Low),
        PresetGraphicsSettings(QualityPreset::Ultra)})
    {
        Values written;
        WriteGraphicsSettings(settings, [&written](const char* key, const char* value) {
            Require(written.emplace(key, value).second, "a graphics key was written twice");
        });
        Require(written.size() == count, "not every graphics key was written");
        for(unsigned int i = 0; i < count; ++i)
            Require(written.count(keys[i]) == 1, "a listed graphics key was not written");
        Require(Same(ReadGraphicsSettings(Reader(written)), settings), "written settings did not read back");
    }
}

void TestDeveloperSettings()
{
    const DeveloperSettings defaults = ReadDeveloperSettings(Reader({}));
    Require(!defaults.vulkanValidation && !defaults.renderStatistics && !defaults.shadowTrace &&
        !defaults.projectedMetrics && !defaults.serialRecording && defaults.frameMetricsPath.empty() &&
        defaults.metricsScene.empty(),
        "developer diagnostics are not off by default");
    const Values values = {{"DevVulkanValidation", "on"}, {"DevCalibrationSpheres", "on"},
        {"DevRenderDebugView", "NORMALS"}, {"DevRenderStatistics", "1"},
        {"DevShadowTrace", "TRUE"}, {"DevSerialRecording", "on"},
        {"DevProjectedMetrics", "off"}, {"DevFrameMetrics", "frames.csv"}, {"DevMetricsScene", "ricarten"},
        {"DevMetricsEntityCount", "30"}};
    const auto developer = ReadDeveloperSettings(Reader(values));
    Require(developer.vulkanValidation && developer.calibrationSpheres &&
        developer.renderDebugView == RenderDebugView::Normals && developer.renderStatistics && developer.shadowTrace &&
        !developer.projectedMetrics && developer.serialRecording && developer.frameMetricsPath == "frames.csv" &&
        developer.metricsScene == "ricarten" && developer.metricsEntityCount == "30",
        "developer keys were not parsed");
    SetDeveloperSettings(developer);
    Require(CurrentDeveloperSettings().frameMetricsPath == "frames.csv", "developer settings were not retained");
    SetDeveloperSettings({});
}

void TestPresentation()
{
    const auto& initial = CurrentPresentationSettings();
    Require(initial.synchronized && initial.multisampleLimit == 1 && initial.pacingRate == 0,
        "default presentation policy changed");

    const unsigned int revision = GraphicsSettingsRevision();
    GraphicsSettings unlimited;
    unlimited.vsync = false;
    SetGraphicsSettings(unlimited);
    Require(GraphicsSettingsRevision() == revision + 1, "a settings change did not advance the revision");
    SetPresentationPacingRate(144);
    Require(!CurrentPresentationSettings().synchronized && CurrentPresentationSettings().pacingRate == 0,
        "an unlimited unsynchronized frame rate was paced");

    GraphicsSettings limited = unlimited;
    limited.frameRateLimit = 120;
    limited.multisampleLimit = 4;
    SetGraphicsSettings(limited);
    Require(CurrentPresentationSettings().pacingRate == 120 && CurrentPresentationSettings().multisampleLimit == 4,
        "the frame-rate limit was not paced");

    SetGraphicsSettings(GraphicsSettings{});
    Require(CurrentPresentationSettings().synchronized && CurrentPresentationSettings().pacingRate == 144,
        "the fallback display rate was not paced with VSync");
    SetPresentationPacingRate(5000);
    Require(CurrentPresentationSettings().pacingRate == 1000, "fallback pacing rate was not bounded");
    SetPresentationPacingRate(0);
    Require(CurrentPresentationSettings().pacingRate == 0, "fallback pacing could not be disabled");
}
}

int main()
{
    try
    {
        TestPresets();
        TestReading();
        TestPresetSelection();
        TestWriting();
        TestDeveloperSettings();
        TestPresentation();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
