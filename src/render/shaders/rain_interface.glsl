// Rain in the scene (render/shared/Rain.h); RainConstants mirrors RainShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform RainConstants
{
    mat4 uViewProjection;
    vec4 uVolume;
    vec4 uBoxes;
    vec4 uFall;
    vec4 uCameraVelocity;
    vec4 uCameraPosition;
    vec4 uScreen;
    vec4 uRainColor;
    vec4 uOcclusion;
    vec4 uRainOutput;
};

// The occlusion map's heights (R32F), toroidal: cell (x, z) of the world at texel (z & (n-1)) * n + (x & (n-1)).
layout(binding = 0) uniform samplerBuffer uOcclusionMap;

const float kNoSurface = -1.0e8;
