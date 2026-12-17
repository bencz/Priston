#pragma once

namespace Priston::Render
{
// Uniform block layouts of the screen-space passes, uploaded unchanged to the
// std140 blocks of the shader sources (src/render/shaders). Every member keeps
// its std140 offset.

// ui_interface.glsl UiConstants.
struct UiShaderConstants
{
    float ortho[16];
    float useTexture;
    float alphaRef;
    // One for screen triangles inside the linear HDR scene.
    float outputLinear;
    float padding;
};
static_assert(sizeof(UiShaderConstants) == 80, "UiShaderConstants no longer matches UiConstants");

// antialiasing.frag AntiAliasingConstants.
struct AntiAliasingShaderConstants
{
    // 1 / width, 1 / height, width, height.
    float metrics[4];
    int overlays;
    int padding[3];
};
static_assert(sizeof(AntiAliasingShaderConstants) == 32, "AntiAliasingShaderConstants no longer matches AntiAliasingConstants");

// filter.frag FilterConstants; each composition step is its own program (PRISTON_FILTER_MODE).
struct FilterShaderConstants
{
    float controls[4];
    float sourceTexel[4];
    // x exposure, y one for the PBR Neutral toe, z bloom weight per level,
    // w bright-contrast enabled.
    float toneParameters[4];
    float bloomParameters[4];
    float adaptParameters[4];
    // x grading strength (zero skips the table), y table size, z sharpening,
    // w one when the composition's overlay texture is bound.
    float gradeParameters[4];
    // x tone mapper (ToneMapper), y output dither in 8-bit steps, z share of
    // the scene the lens scatters (composition), w that share per unit of
    // bloom intensity (bloom prefilter).
    float outputParameters[4];
    // xyz the rods' tint, w cd/m^2 per unit of scene light; w zero disables
    // mesopic vision (composition only).
    float mesopicParameters[4];
    // x vignette, y chromatic aberration, z grain, w grain phase (composition).
    float lensParameters[4];
    int reserved;
    // log2 of the scene light per cd/m^2 (automatic exposure, pass 9).
    float sceneExposureLog2;
    // One when the composition writes the display luma to alpha (FXAA, SMAA).
    float lumaAlpha;
    float padding;
};
static_assert(sizeof(FilterShaderConstants) == 160, "FilterShaderConstants no longer matches FilterConstants");

// environment.frag EnvironmentConstants.
struct EnvironmentShaderConstants
{
    // x face, y perceptual roughness, z source mip count, w pass (0 specular, 1 irradiance).
    float parameters[4];
    // x target size, y source base size.
    float sizes[4];
};
static_assert(sizeof(EnvironmentShaderConstants) == 32, "EnvironmentShaderConstants no longer matches EnvironmentConstants");

// ambient_occlusion_interface.glsl AmbientOcclusionConstants.
struct AmbientOcclusionShaderConstants
{
    // Camera-relative world position -> Direct3D clip space, and its inverse.
    float viewProjection[16];
    float inverseViewProjection[16];
    float depthSize[4];
    // x world radius, y largest screen radius in pixels, zw fade-out distances.
    float occlusionParameters[4];
    // xyz unit vector toward the sun, w ray length (zero disables).
    float contactParameters[4];
    // x filter distance tolerance, y contact thickness, z contact fade distance,
    // w temporal phase of the sampling pattern.
    float filterParameters[4];
    // Ray-traced occlusion: xyz the camera relative to the ray scene's origin.
    float rayParameters[4];
    // Indirect light: camera-relative world position -> the previous frame's
    // clip, and x one when the previous resolved scene continues the view.
    float previousViewProjection[16];
    float indirectParameters[4];
    // The inverse projection without its perspective's zero terms: a depth d at
    // normalized device coordinates (x, y) unprojects to
    // (xyz0 + x xyz1 + y xyz2 + d xyz3) / (w0 d + w1).
    float reconstruction[4][4];
};
static_assert(sizeof(AmbientOcclusionShaderConstants) == 352,
    "AmbientOcclusionShaderConstants no longer matches AmbientOcclusionConstants");

// temporal.frag TemporalConstants.
struct TemporalShaderConstants
{
    // Current unjittered clip position -> previous clip position (sky pixels).
    float reprojection[16];
    float targetSize[4];
    // x history valid, y current-frame weight, z weight at full motion, w the
    // motion in pixels that reaches it.
    float temporalParameters[4];
    // xy the jitter's shift of the geometry in current-frame pixels (x right,
    // y down); z the motion in pixels up to which the current-frame weight stays
    // at rest; w reserved zero.
    float jitter[4];
};
static_assert(sizeof(TemporalShaderConstants) == 112, "TemporalShaderConstants no longer matches TemporalConstants");

// motion_blur.frag MotionBlurConstants.
struct MotionBlurShaderConstants
{
    float reprojection[16];
    float targetSize[4];
    // x exposure (frame fraction), y largest radius in pixels, z tile size, w pass.
    float blurParameters[4];
    // xy clip depth -> view depth (w = y / (z - x)), z one for perspective, w noise phase.
    float depthParameters[4];
};
static_assert(sizeof(MotionBlurShaderConstants) == 112, "MotionBlurShaderConstants no longer matches MotionBlurConstants");

// depth_of_field.frag DepthOfFieldConstants.
struct DepthOfFieldShaderConstants
{
    float targetSize[4];
    // xy clip depth -> view depth (w = y / (z - x)), z one for perspective, w focus view depth.
    float depthParameters[4];
    // x background, y foreground radius limit (full-resolution pixels), z sharp range start (focus
    // multiple), w its end (view depth).
    float cocParameters[4];
    // x tile size (half-resolution texels), y spiral rotation (radians), z pass.
    float passParameters[4];
    // The aperture: x blades, y roundness, z cat's-eye clipping, w rotation (radians).
    float bokehParameters[4];
};
static_assert(sizeof(DepthOfFieldShaderConstants) == 80, "DepthOfFieldShaderConstants no longer matches DepthOfFieldConstants");

// volumetric.frag VolumetricConstants.
inline constexpr unsigned int kMaxVolumetricLamps = 16;
struct VolumetricShaderConstants
{
    // Camera-relative clip -> camera-relative world position.
    float inverseViewProjection[16];
    float lightViewProjection[3][16];
    // Camera-relative world position -> the previous frame's clip.
    float previousViewProjection[16];
    // xyz camera position.
    float camera[4];
    // xyz cascade receiver coverage, w noise phase.
    float cascadeCoverage[4];
    // xyz unit vector toward the sun, w Henyey-Greenstein anisotropy.
    float toSun[4];
    // rgb scattered sunlight, w density at the ground.
    float sunlight[4];
    // x height falloff per unit, y ground height, z sunlit distance, w grid's far distance.
    float fog[4];
    // xy scene size, zw its reciprocal.
    float depthSize[4];
    // x columns, y rows, z slices of the froxel grid, w log(far / near distance).
    float grid[4];
    // xyz previous camera position minus the camera's, w one when the history continues the view.
    float previous[4];
    // x grid's near distance, y the current frame's weight, z point-shadow near plane, w its texel size.
    float froxel[4];
    // Lamps scattering in the fog: xyz world position, w range.
    float lampPositionRange[kMaxVolumetricLamps][4];
    // rgb scattered light per unit density and falloff; w the photometric
    // falloff's nearest distance, or minus the core distance of a classic lamp.
    float lampColor[kMaxVolumetricLamps][4];
    // x point-shadow slot plus one (zero: none), y its strength, z its range.
    float lampShadow[kMaxVolumetricLamps][4];
    // x lamp count.
    float lamps[4];
};
static_assert(sizeof(VolumetricShaderConstants) == 1248, "VolumetricShaderConstants no longer matches VolumetricConstants");

// atmosphere.frag AtmosphereConstants. Lengths in km.
struct AtmosphereShaderConstants
{
    // rgb Rayleigh scattering per km, w its scale height.
    float rayleigh[4];
    // x Mie scattering, y Mie extinction per km, z scale height, w phase anisotropy.
    float mie[4];
    // rgb ozone absorption per km, w the layer's centre altitude.
    float ozone[4];
    // x ground radius, y top of the atmosphere, z viewer altitude, w ozone half width.
    float radii[4];
    // rgb ground albedo, w the night sky's glow.
    float ground[4];
    // xyz unit direction toward the sun, w its illuminance.
    float toSun[4];
    // xyz toward the moon, w its illuminance.
    float toMoon[4];
    // rgb moonlight.
    float moonColor[4];
    // xy target size, zw its reciprocal.
    float targetSize[4];
    // Clouds: x bottom above the ground and y thickness (km), z coverage
    // (zero: none), w density scale.
    float clouds[4];
    // xy the cloud field's offset (wind and camera, km), z the frame's count (its low two bits the 2x2 phase), w the
    // share of the new march in the history (one: a new sky).
    float cloudOffset[4];
    // xy how far the cloud field moved since the last frame (km), z the clouds' own glow at night (sky-view radiance),
    // w padding.
    float cloudMotion[4];
};
static_assert(sizeof(AtmosphereShaderConstants) == 192, "AtmosphereShaderConstants no longer matches AtmosphereConstants");

// RainConstants of rain_interface.glsl (render/shared/Rain.h).
struct RainShaderConstants
{
    // The frame's world view-projection, as the stage's.
    float viewProjection[16];
    // xyz the centre of the drop boxes, w the seconds since the rain began.
    float volume[4];
    // x the near box's width, y the far box's, z their height, w the seconds a streak spans.
    float boxes[4];
    // xyz a drop's velocity (units per second), w unused.
    float fall[4];
    // xyz the camera's velocity, w unused.
    float cameraVelocity[4];
    // xyz the eye, w the focal length in pixels.
    float cameraPosition[4];
    // xy the target's size in pixels, z the least streak width in pixels, w a drop's width.
    float screen[4];
    // rgb a lit drop's radiance, a a streak's opacity.
    float color[4];
    // xy the occlusion map's centre, z its cell size, w one while it holds the field.
    float occlusion[4];
    // xy the temporal jitter (clip units), z the occlusion map's cells along a side, w one when the scene is linear.
    float output[4];
};
static_assert(sizeof(RainShaderConstants) == 208, "RainShaderConstants no longer matches RainConstants");
} // namespace Priston::Render
