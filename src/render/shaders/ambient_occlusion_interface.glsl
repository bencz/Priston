// AmbientOcclusionConstants mirrors AmbientOcclusionShaderConstants
// (render/shared/PassConstants.h). Positions are relative to the camera.
layout(std140, binding = 0) uniform AmbientOcclusionConstants
{
    mat4 uViewProjection;
    mat4 uInverseViewProjection;
    // xy camera depth size, zw its reciprocal.
    vec4 uDepthSize;
    // x world radius, y largest screen radius in pixels, z distance where
    // occlusion starts to fade out, w distance where it is gone.
    vec4 uOcclusionParameters;
    // xyz unit vector toward the sun, w ray length (zero disables contact shadows).
    vec4 uContactParameters;
    // x relative distance tolerance of the bilateral filter, y contact shadow
    // thickness, z contact shadow fade distance, w temporal phase: frames that
    // temporal antialiasing accumulates rotate the sampling pattern.
    vec4 uFilterParameters;
    // Ray-traced occlusion (AmbientOcclusionRayFragment): xyz the camera
    // relative to the ray scene's origin.
    vec4 uRayParameters;
    // Indirect light: camera-relative world position -> the previous frame's
    // clip, and x one when the previous resolved scene continues the view.
    mat4 uPreviousViewProjection;
    vec4 uIndirectParameters;
    // The inverse projection without its perspective's zero terms: a depth d at
    // normalized device coordinates (x, y) unprojects to
    // (xyz0 + x xyz1 + y xyz2 + d xyz3) / (w0 d + w1).
    vec4 uReconstruction[4];
};

// Raw and filtered results: x ambient visibility, y sun visibility, z camera
// distance of the evaluated surface (kOcclusionNoSurface where there is none).
const float kOcclusionNoSurface = 65504.0;
