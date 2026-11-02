#pragma once

#include <functional>
#include <string>

namespace Priston::Render
{
// Central registry of the client's graphics options. Every option is declared
// here once, persisted in bin/Client/ptReg.rgx (keys in docs/data/ini-and-config.md)
// and changed by the in-game graphics options or the registry API. Presentation
// policy only: nothing here supplies timing to simulation or gameplay.

enum class QualityPreset
{
    Low,
    Medium,
    High,
    Ultra,
    Custom
};

enum class ToneMapping
{
    PbrNeutral,
    AgX
};

// Anti-aliasing of the world view: none, FXAA or SMAA 1x on the composed
// image, MSAA of the scene target (msaaSamples), or the temporal resolve
// (jittered frames, motion vectors and a history).
enum class AntiAliasing
{
    Off,
    Fxaa,
    Smaa,
    Msaa,
    Taa
};

// The physical sky's clouds and their shadow: off, or their hemisphere at 768 x 192, 1024 x 256 or 1536 x 384 texels
// (render/shared/Clouds.h CloudImageSize), a quarter of them marched each frame.
enum class CloudQuality
{
    Off,
    Low,
    Medium,
    High
};

// Volumetric light: off, or marched with half (Low) or all (High) the samples
// per ray; the temporal resolve integrates either.
enum class VolumetricQuality
{
    Off,
    Low,
    High
};

// Filter of the sun's shadow: a 3x3 tent (Low), a 5x5 tent (High), or the 5x5
// tent widened into contact-hardening penumbrae (Ultra).
enum class ShadowQuality
{
    Low,
    High,
    Ultra
};

// Options a player may change. A preset fills the quality fields; VSync, the
// frame-rate limit and the tone mapper are independent of it. Keys present in
// ptReg.rgx override single fields; a quality field that differs from its
// preset makes the selection Custom.
struct GraphicsSettings
{
    QualityPreset preset = QualityPreset::High;
    bool vsync = true;
    // Frames per second when VSync is off; 0 leaves the frame rate unlimited.
    unsigned int frameRateLimit = 0;
    AntiAliasing antiAliasing = AntiAliasing::Taa;
    // Samples of the scene target with MSAA (2, 4 or 8); the backend uses the
    // largest supported count up to it.
    unsigned int msaaSamples = 4;
    // Percent of the output size the world and its screen effects render at;
    // the temporal resolve reconstructs the output. Applies with TAA.
    unsigned int renderScale = 87;
    bool ambientOcclusion = true;
    bool contactShadows = true;
    bool screenReflections = true;
    // Light the occluding surfaces around a physically based surface reflect
    // onto it, from the previous resolved scene; needs ambient occlusion.
    bool indirectLight = true;
    bool localProbes = true;
    VolumetricQuality volumetric = VolumetricQuality::High;
    ShadowQuality shadowQuality = ShadowQuality::Low;
    bool depthOfField = false;
    bool cameraMotionBlur = false;
    bool pointShadows = true;
    // Pixel lighting of local lights; vertex lighting is the lower-cost option.
    bool pixelPointLighting = true;
    // Sun shadows traced through the frame's casters with ray queries, where
    // the device supports them; the raster cascades remain otherwise.
    bool rayTracing = false;
    ToneMapping toneMapping = ToneMapping::PbrNeutral;
    // Night vision look: very dark pixels lose colour toward the rods' blue
    // grey. Not part of a preset, like the tone mapper.
    bool mesopicVision = false;
    // Subtle lens imperfections of the world view: vignetting, lateral
    // chromatic aberration and film grain. A look, not part of a preset.
    bool lensEffects = true;
    // The colour grade of the composition (image/ColorGrading.png, otherwise
    // the built-in look). A look, not part of a preset.
    bool colorGrading = true;
    // Open-field skies show the physical atmosphere and sun behind their
    // painted scenery; off keeps every sky painted. A look, not part of a preset.
    bool physicalSky = true;
    CloudQuality clouds = CloudQuality::Medium;

    // Upper bound of the scene target's samples (1 without MSAA).
    unsigned int MultisampleLimit() const { return antiAliasing == AntiAliasing::Msaa ? msaaSamples : 1; }
    bool TemporalAntialiasing() const { return antiAliasing == AntiAliasing::Taa; }
};

// Buffer views of world draws (DevRenderDebugView): the surface's albedo,
// shading normal, roughness, its light on a white albedo, or the screen-space
// occlusion.
enum class RenderDebugView : unsigned int { Off, Albedo, Normals, Roughness, Lighting, Occlusion };

// Developer diagnostics, all off by default. ptReg.rgx keys start with "Dev".
// Benchmarks and tests set them through SetDeveloperSettings.
struct DeveloperSettings
{
    // Khronos validation layer on the Vulkan device, when it is installed.
    bool vulkanValidation = false;
    RenderDebugView renderDebugView = RenderDebugView::Off;
    // An 18% grey diffuse sphere and a chrome sphere beside the player.
    bool calibrationSpheres = false;
    bool renderStatistics = false;
    bool shadowTrace = false;
    bool projectedMetrics = false;
    // The world passes record one after another on the immediate context
    // instead of in parallel (A/B measurement).
    bool serialRecording = false;
    // Logs each shader program's compiled statistics (registers, instructions)
    // once (DevShaderStatistics).
    bool shaderStatistics = false;
    // Frame-metrics CSV written while non-empty.
    std::string frameMetricsPath;
    // Operator-supplied scene description and entity count for the metrics CSV
    // (DevMetricsScene, DevMetricsEntityCount).
    std::string metricsScene;
    std::string metricsEntityCount;
};

// Presentation policy derived from the graphics settings.
struct PresentationSettings
{
    bool synchronized = true;
    unsigned int multisampleLimit = 1;
    // Nonzero when the frame loop paces itself: the display rate when VSync was
    // requested but the swap chain runs unsynchronized, or the frame-rate limit.
    unsigned int pacingRate = 0;
};

GraphicsSettings PresetGraphicsSettings(QualityPreset preset);
// The quality fields of a preset over the settings' VSync, frame-rate limit and
// tone mapper; Custom leaves the quality fields unchanged.
GraphicsSettings ApplyQualityPreset(const GraphicsSettings& settings, QualityPreset preset);
// The preset whose quality fields equal the settings', otherwise Custom.
QualityPreset MatchingPreset(const GraphicsSettings& settings);
const char* QualityPresetName(QualityPreset preset);

// Reads a ptReg.rgx-style key; returns null when the key is absent.
using SettingReader = std::function<const char*(const char* key)>;
using SettingWriter = std::function<void(const char* key, const char* value)>;

// GraphicsPreset selects the starting values (High when unknown); every other key
// present and valid overrides its field. Without a GraphicsPreset key (a file
// written before this registry) the High preset is returned unchanged. Values
// are ASCII case-insensitive.
GraphicsSettings ReadGraphicsSettings(const SettingReader& read);
DeveloperSettings ReadDeveloperSettings(const SettingReader& read);
// Writes every graphics key, so the file lists all options.
void WriteGraphicsSettings(const GraphicsSettings& settings, const SettingWriter& write);
// The ptReg.rgx keys of the graphics settings, in written order.
const char* const* GraphicsSettingKeys(unsigned int* count);

const GraphicsSettings& CurrentGraphicsSettings();
const DeveloperSettings& CurrentDeveloperSettings();
void SetGraphicsSettings(const GraphicsSettings& settings);
void SetDeveloperSettings(const DeveloperSettings& settings);
// Called before every settings change (null for none): a renderer finishing a
// frame on another thread completes it before the settings it reads change.
void SetSettingsWriteGuard(void (*guard)());
// Increments on every SetGraphicsSettings; consumers re-apply on change.
unsigned int GraphicsSettingsRevision();

const PresentationSettings& CurrentPresentationSettings();
// The display rate the frame loop paces to when a synchronized swap chain could
// not be created; 0 when the swap chain synchronizes itself.
void SetPresentationPacingRate(unsigned int hertz);
// The renderer's device can trace rays (RayTracing applies), set when it starts.
void SetRayTracingSupported(bool supported);
bool RayTracingSupported();
}
