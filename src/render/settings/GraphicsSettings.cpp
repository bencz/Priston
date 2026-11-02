#include "render/settings/GraphicsSettings.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace
{
using Priston::Render::AntiAliasing;
using Priston::Render::GraphicsSettings;
using Priston::Render::QualityPreset;
using Priston::Render::ToneMapping;
using Priston::Render::VolumetricQuality;
using Priston::Render::CloudQuality;
using Priston::Render::ShadowQuality;

constexpr unsigned int kMaximumPacingRate = 1000;

bool EqualsAsciiIgnoreCase(const char* value, const char* expected)
{
    if(!value || !expected)
        return false;
    while(*value && *expected)
    {
        const unsigned char left = static_cast<unsigned char>(*value++);
        const unsigned char right = static_cast<unsigned char>(*expected++);
        const unsigned char normalizedLeft = left >= 'A' && left <= 'Z'
            ? static_cast<unsigned char>(left + ('a' - 'A')) : left;
        const unsigned char normalizedRight = right >= 'A' && right <= 'Z'
            ? static_cast<unsigned char>(right + ('a' - 'A')) : right;
        if(normalizedLeft != normalizedRight)
            return false;
    }
    return *value == '\0' && *expected == '\0';
}

// on/off, true/false and 1/0; anything else is not a boolean.
bool ParseBoolean(const char* value, bool* result)
{
    if(EqualsAsciiIgnoreCase(value, "on") || EqualsAsciiIgnoreCase(value, "true") || EqualsAsciiIgnoreCase(value, "1"))
        return *result = true, true;
    if(EqualsAsciiIgnoreCase(value, "off") || EqualsAsciiIgnoreCase(value, "false") || EqualsAsciiIgnoreCase(value, "0"))
        return *result = false, true;
    return false;
}

bool ParseUnsigned(const char* value, unsigned int maximum, unsigned int* result)
{
    if(!value || !*value)
        return false;
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(value, &end, 10);
    if(*end || parsed > maximum)
        return false;
    *result = static_cast<unsigned int>(parsed);
    return true;
}

struct AntiAliasingName
{
    AntiAliasing mode;
    const char* name;
};
constexpr AntiAliasingName kAntiAliasingNames[] = {
    {AntiAliasing::Off, "off"},
    {AntiAliasing::Fxaa, "fxaa"},
    {AntiAliasing::Smaa, "smaa"},
    {AntiAliasing::Msaa, "msaa"},
    {AntiAliasing::Taa, "taa"}};

struct CloudQualityName
{
    CloudQuality quality;
    const char* name;
};
constexpr CloudQualityName kCloudQualityNames[] = {
    {CloudQuality::Off, "off"},
    {CloudQuality::Low, "low"},
    {CloudQuality::Medium, "medium"},
    {CloudQuality::High, "high"}};

struct PresetName
{
    QualityPreset preset;
    const char* name;
};
constexpr PresetName kPresetNames[] = {
    {QualityPreset::Low, "Low"},
    {QualityPreset::Medium, "Medium"},
    {QualityPreset::High, "High"},
    {QualityPreset::Ultra, "Ultra"},
    {QualityPreset::Custom, "Custom"}};

// One on/off option of GraphicsSettings.
struct BooleanKey
{
    const char* key;
    bool GraphicsSettings::*field;
};
constexpr BooleanKey kBooleanKeys[] = {
    {"VSync", &GraphicsSettings::vsync},
    {"AmbientOcclusion", &GraphicsSettings::ambientOcclusion},
    {"ContactShadows", &GraphicsSettings::contactShadows},
    {"ScreenReflections", &GraphicsSettings::screenReflections},
    {"IndirectLight", &GraphicsSettings::indirectLight},
    {"LocalProbes", &GraphicsSettings::localProbes},
    {"DepthOfField", &GraphicsSettings::depthOfField},
    {"CameraMotionBlur", &GraphicsSettings::cameraMotionBlur},
    {"PointShadows", &GraphicsSettings::pointShadows},
    {"RayTracing", &GraphicsSettings::rayTracing},
    {"MesopicVision", &GraphicsSettings::mesopicVision},
    {"LensEffects", &GraphicsSettings::lensEffects},
    {"ColorGrading", &GraphicsSettings::colorGrading},
    {"PhysicalSky", &GraphicsSettings::physicalSky}};

constexpr unsigned int kMinimumRenderScale = 50;

constexpr const char* kGraphicsKeys[] = {
    "GraphicsPreset", "VSync", "FrameRateLimit", "AntiAliasing", "MSAASamples", "RenderScale", "AmbientOcclusion",
    "ContactShadows",
    "ScreenReflections", "IndirectLight", "LocalProbes", "VolumetricLight", "ShadowQuality", "DepthOfField", "CameraMotionBlur",
    "PointShadows",
    "PointLighting", "ToneMapper", "MesopicVision", "LensEffects", "ColorGrading", "PhysicalSky", "Clouds", "RayTracing"};

Priston::Render::GraphicsSettings currentGraphics;
Priston::Render::DeveloperSettings currentDeveloper;
Priston::Render::PresentationSettings currentPresentation;
unsigned int graphicsRevision = 0;
unsigned int fallbackPacingRate = 0;
bool rayTracingSupported = false;
void (*settingsWriteGuard)() = nullptr;

bool SameQuality(const GraphicsSettings& a, const GraphicsSettings& b)
{
    for(const auto& key : kBooleanKeys)
        if(key.field != &GraphicsSettings::vsync && key.field != &GraphicsSettings::mesopicVision &&
            key.field != &GraphicsSettings::lensEffects && key.field != &GraphicsSettings::colorGrading &&
            key.field != &GraphicsSettings::physicalSky &&
            a.*key.field != b.*key.field)
            return false;
    return a.antiAliasing == b.antiAliasing &&
        (a.antiAliasing != AntiAliasing::Msaa || a.msaaSamples == b.msaaSamples) && a.pixelPointLighting == b.pixelPointLighting &&
        a.volumetric == b.volumetric && a.shadowQuality == b.shadowQuality && a.clouds == b.clouds &&
        a.renderScale == b.renderScale;
}

void UpdatePresentation()
{
    currentPresentation.synchronized = currentGraphics.vsync;
    currentPresentation.multisampleLimit = currentGraphics.MultisampleLimit();
    currentPresentation.pacingRate = currentGraphics.vsync ? fallbackPacingRate :
        std::min(currentGraphics.frameRateLimit, kMaximumPacingRate);
}
}

namespace Priston::Render
{
GraphicsSettings PresetGraphicsSettings(QualityPreset preset)
{
    GraphicsSettings settings;
    settings.preset = preset;
    switch(preset)
    {
    case QualityPreset::Low:
        settings.renderScale = 100;
        settings.antiAliasing = AntiAliasing::Fxaa;
        settings.ambientOcclusion = settings.contactShadows = settings.screenReflections = false;
        settings.indirectLight = settings.localProbes = settings.depthOfField = false;
        settings.volumetric = VolumetricQuality::Off;
        settings.shadowQuality = ShadowQuality::Low;
        settings.cameraMotionBlur = settings.pointShadows = settings.pixelPointLighting = false;
        settings.clouds = CloudQuality::Off;
        break;
    case QualityPreset::Medium:
        settings.renderScale = 77;
        settings.contactShadows = settings.screenReflections = settings.indirectLight = false;
        settings.depthOfField = false;
        settings.volumetric = VolumetricQuality::Low;
        settings.shadowQuality = ShadowQuality::Low;
        settings.cameraMotionBlur = settings.pointShadows = false;
        settings.clouds = CloudQuality::Low;
        break;
    case QualityPreset::Ultra:
        settings.renderScale = 100;
        settings.rayTracing = true;
        settings.shadowQuality = ShadowQuality::Ultra;
        settings.depthOfField = settings.cameraMotionBlur = true;
        settings.clouds = CloudQuality::High;
        break;
    case QualityPreset::High:
    case QualityPreset::Custom:
        break;
    }
    return settings;
}

GraphicsSettings ReadGraphicsSettings(const SettingReader& read)
{
    QualityPreset preset = QualityPreset::High;
    const char* presetValue = read("GraphicsPreset");
    if(!presetValue)
        return PresetGraphicsSettings(preset);
    for(const auto& entry : kPresetNames)
        if(EqualsAsciiIgnoreCase(presetValue, entry.name))
            preset = entry.preset;
    GraphicsSettings settings = PresetGraphicsSettings(preset);
    for(const auto& key : kBooleanKeys)
    {
        bool value = false;
        if(ParseBoolean(read(key.key), &value))
            settings.*key.field = value;
    }
    unsigned int number = 0;
    if(ParseUnsigned(read("FrameRateLimit"), kMaximumPacingRate, &number))
        settings.frameRateLimit = number;
    const char* antiAliasing = read("AntiAliasing");
    for(const auto& entry : kAntiAliasingNames)
        if(EqualsAsciiIgnoreCase(antiAliasing, entry.name))
            settings.antiAliasing = entry.mode;
    if(ParseUnsigned(read("MSAASamples"), 8, &number) && (number == 2 || number == 4 || number == 8))
        settings.msaaSamples = number;
    if(ParseUnsigned(read("RenderScale"), 100, &number) && number >= kMinimumRenderScale)
        settings.renderScale = number;
    const char* lighting = read("PointLighting");
    if(EqualsAsciiIgnoreCase(lighting, "pixel"))
        settings.pixelPointLighting = true;
    else if(EqualsAsciiIgnoreCase(lighting, "vertex"))
        settings.pixelPointLighting = false;
    const char* volumetric = read("VolumetricLight");
    bool volumetricOn = false;
    if(EqualsAsciiIgnoreCase(volumetric, "low"))
        settings.volumetric = VolumetricQuality::Low;
    else if(EqualsAsciiIgnoreCase(volumetric, "high"))
        settings.volumetric = VolumetricQuality::High;
    else if(ParseBoolean(volumetric, &volumetricOn))
        settings.volumetric = volumetricOn ? VolumetricQuality::High : VolumetricQuality::Off;
    const char* clouds = read("Clouds");
    for(const auto& entry : kCloudQualityNames)
        if(EqualsAsciiIgnoreCase(clouds, entry.name))
            settings.clouds = entry.quality;
    const char* shadows = read("ShadowQuality");
    if(EqualsAsciiIgnoreCase(shadows, "low"))
        settings.shadowQuality = ShadowQuality::Low;
    else if(EqualsAsciiIgnoreCase(shadows, "high"))
        settings.shadowQuality = ShadowQuality::High;
    else if(EqualsAsciiIgnoreCase(shadows, "ultra"))
        settings.shadowQuality = ShadowQuality::Ultra;
    const char* mapper = read("ToneMapper");
    if(EqualsAsciiIgnoreCase(mapper, "neutral"))
        settings.toneMapping = ToneMapping::PbrNeutral;
    else if(EqualsAsciiIgnoreCase(mapper, "agx"))
        settings.toneMapping = ToneMapping::AgX;
    if(preset != QualityPreset::Custom && !SameQuality(settings, PresetGraphicsSettings(preset)))
        settings.preset = QualityPreset::Custom;
    return settings;
}

GraphicsSettings ApplyQualityPreset(const GraphicsSettings& settings, QualityPreset preset)
{
    GraphicsSettings result = preset == QualityPreset::Custom ? settings : PresetGraphicsSettings(preset);
    result.preset = preset;
    result.vsync = settings.vsync;
    result.frameRateLimit = settings.frameRateLimit;
    result.toneMapping = settings.toneMapping;
    result.mesopicVision = settings.mesopicVision;
    result.lensEffects = settings.lensEffects;
    result.colorGrading = settings.colorGrading;
    result.physicalSky = settings.physicalSky;
    return result;
}

QualityPreset MatchingPreset(const GraphicsSettings& settings)
{
    for(const auto preset : {QualityPreset::Low, QualityPreset::Medium, QualityPreset::High, QualityPreset::Ultra})
        if(SameQuality(settings, PresetGraphicsSettings(preset)))
            return preset;
    return QualityPreset::Custom;
}

const char* QualityPresetName(QualityPreset preset)
{
    for(const auto& entry : kPresetNames)
        if(entry.preset == preset)
            return entry.name;
    return "Custom";
}

DeveloperSettings ReadDeveloperSettings(const SettingReader& read)
{
    DeveloperSettings settings;
    ParseBoolean(read("DevVulkanValidation"), &settings.vulkanValidation);
    ParseBoolean(read("DevCalibrationSpheres"), &settings.calibrationSpheres);
    constexpr std::pair<const char*, RenderDebugView> kDebugViews[] = {{"off", RenderDebugView::Off},
        {"albedo", RenderDebugView::Albedo}, {"normals", RenderDebugView::Normals},
        {"roughness", RenderDebugView::Roughness}, {"lighting", RenderDebugView::Lighting},
        {"occlusion", RenderDebugView::Occlusion}};
    const char* view = read("DevRenderDebugView");
    for(const auto& [name, value] : kDebugViews)
        if(EqualsAsciiIgnoreCase(view, name))
            settings.renderDebugView = value;
    ParseBoolean(read("DevRenderStatistics"), &settings.renderStatistics);
    ParseBoolean(read("DevShadowTrace"), &settings.shadowTrace);
    ParseBoolean(read("DevProjectedMetrics"), &settings.projectedMetrics);
    ParseBoolean(read("DevSerialRecording"), &settings.serialRecording);
    ParseBoolean(read("DevShaderStatistics"), &settings.shaderStatistics);
    if(const char* path = read("DevFrameMetrics"))
        settings.frameMetricsPath = path;
    if(const char* scene = read("DevMetricsScene"))
        settings.metricsScene = scene;
    if(const char* entities = read("DevMetricsEntityCount"))
        settings.metricsEntityCount = entities;
    return settings;
}

void WriteGraphicsSettings(const GraphicsSettings& settings, const SettingWriter& write)
{
    write("GraphicsPreset", QualityPresetName(settings.preset));
    for(const auto& key : kBooleanKeys)
        write(key.key, settings.*key.field ? "on" : "off");
    write("FrameRateLimit", std::to_string(settings.frameRateLimit).c_str());
    for(const auto& entry : kAntiAliasingNames)
        if(entry.mode == settings.antiAliasing)
            write("AntiAliasing", entry.name);
    write("MSAASamples", std::to_string(settings.msaaSamples).c_str());
    write("RenderScale", std::to_string(settings.renderScale).c_str());
    write("PointLighting", settings.pixelPointLighting ? "pixel" : "vertex");
    write("VolumetricLight", settings.volumetric == VolumetricQuality::Off ? "off" :
        settings.volumetric == VolumetricQuality::Low ? "low" : "high");
    for(const auto& entry : kCloudQualityNames)
        if(entry.quality == settings.clouds)
            write("Clouds", entry.name);
    write("ShadowQuality", settings.shadowQuality == ShadowQuality::Low ? "low" :
        settings.shadowQuality == ShadowQuality::High ? "high" : "ultra");
    write("ToneMapper", settings.toneMapping == ToneMapping::AgX ? "agx" : "neutral");
}

const char* const* GraphicsSettingKeys(unsigned int* count)
{
    if(count)
        *count = static_cast<unsigned int>(sizeof(kGraphicsKeys) / sizeof(kGraphicsKeys[0]));
    return kGraphicsKeys;
}

const GraphicsSettings& CurrentGraphicsSettings()
{
    return currentGraphics;
}

const DeveloperSettings& CurrentDeveloperSettings()
{
    return currentDeveloper;
}

void SetSettingsWriteGuard(void (*guard)())
{
    settingsWriteGuard = guard;
}

void SetGraphicsSettings(const GraphicsSettings& settings)
{
    if(settingsWriteGuard)
        settingsWriteGuard();
    currentGraphics = settings;
    ++graphicsRevision;
    UpdatePresentation();
}

void SetDeveloperSettings(const DeveloperSettings& settings)
{
    if(settingsWriteGuard)
        settingsWriteGuard();
    currentDeveloper = settings;
}

unsigned int GraphicsSettingsRevision()
{
    return graphicsRevision;
}

const PresentationSettings& CurrentPresentationSettings()
{
    UpdatePresentation();
    return currentPresentation;
}

void SetPresentationPacingRate(unsigned int hertz)
{
    if(settingsWriteGuard)
        settingsWriteGuard();
    fallbackPacingRate = std::min(hertz, kMaximumPacingRate);
    UpdatePresentation();
}

void SetRayTracingSupported(bool supported)
{
    rayTracingSupported = supported;
}

bool RayTracingSupported()
{
    return rayTracingSupported;
}
}
