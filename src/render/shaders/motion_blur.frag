#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Velocity motion blur (McGuire et al. 2012, with Guertin et al. 2014's tile
// dilation and soft depth comparisons): the dominant motion of each tile and
// its neighbours steers a gather that lets moving surfaces smear over what
// lies behind them, never over what covers them.
// MotionBlurConstants mirrors MotionBlurShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform MotionBlurConstants
{
    // Current unjittered clip position -> previous one, for pixels without a
    // camera-depth surface.
    mat4 uReprojection;
    // xy target size, zw its reciprocal.
    vec4 uTargetSize;
    // x exposure (shutter fraction of a frame), y largest blur radius in
    // pixels, z tile size in pixels, w the pass (its program's PRISTON_BLUR_PASS): 0 per-pixel blur vector and view
    // depth, 1 row maximum within each tile column, 2 tile maximum,
    // 3 neighbourhood maximum, 4 reconstruction.
    vec4 uBlurParameters;
    // View depth from Direct3D clip depth: w = y / (z - x) when z is one,
    // otherwise depth itself; w: noise phase.
    vec4 uDepthParameters;
};
layout(binding = 0) uniform sampler2D uColor;
// Motion of camera-depth surfaces in target UV (current - previous).
layout(binding = 1) uniform sampler2D uMotion;
layout(binding = 2) uniform sampler2D uDepth;
// Row maxima (pass 2 input), tile maxima (pass 3 input) or their
// neighbourhood maxima (pass 4 input), in pixels.
layout(binding = 3) uniform sampler2D uTiles;
// Pass 0's output: xy blur vector in pixels, z view depth.
layout(binding = 4) uniform sampler2D uPrepared;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;

const int kSamples = 16;
// Blur shorter than this (pixels) is removed from every vector.
const float kDeadZone = 1.0;
// Half-float range for the sky's view depth; every surface is nearer.
const float kFarthestDepth = 65000.0;

ivec2 LastPixel() { return ivec2(uTargetSize.xy) - 1; }

// Moving characters and props blur by this share of their screen motion; the
// static world keeps the camera's full blur.
const float kObjectBlur = 0.35;

// The camera depth and motion texel under a target pixel: the target may be
// larger (a frame rendered smaller and reconstructed by the temporal resolve).
ivec2 SourcePixel(ivec2 pixel)
{
    ivec2 size = textureSize(uDepth, 0);
    return min(ivec2((vec2(pixel) + 0.5) * vec2(size) * uTargetSize.zw), size - 1);
}

// Blur vector in pixels: the motion during the exposure, limited in length.
vec2 BlurVector(ivec2 pixel)
{
    vec2 uv = (vec2(pixel) + 0.5) * uTargetSize.zw;
    float depth = texelFetch(uDepth, SourcePixel(pixel), 0).r;
    // The motion the surface would have if it stood still in the world.
    vec4 previous = uReprojection * vec4((uv - 0.5) / vec2(0.5, kTargetUvScaleY), min(depth, 1.0), 1.0);
    vec2 cameraMotion = uv - NdcToTargetUv(previous.xy / previous.w);
    vec2 motion = depth < 1.0 ? texelFetch(uMotion, SourcePixel(pixel), 0).rg : cameraMotion;
    // A surface moving on its own (beyond half a pixel) takes the reduced share,
    // so a character the camera follows stays sharp and animation smears less.
    float own = length((motion - cameraMotion) * uTargetSize.xy);
    vec2 blur = motion * uTargetSize.xy * uBlurParameters.x * mix(1.0, kObjectBlur, saturate(own - 0.5));
    float length0 = length(blur);
    if(length0 <= kDeadZone)
        return vec2(0.0);
    // Slow motion stays sharp and the blur grows from zero past the dead zone.
    return blur * (min(length0 - kDeadZone, uBlurParameters.y) / length0);
}

float ViewDepth(ivec2 pixel)
{
    float depth = texelFetch(uDepth, SourcePixel(pixel), 0).r;
    return uDepthParameters.z > 0.5 ? uDepthParameters.y / min(depth - uDepthParameters.x, -1e-7) : depth;
}

// Soft comparison: one when a is clearly in front of b.
float SoftDepth(float a, float b)
{
    return saturate(1.0 - (a - b) / max(0.01 * min(a, b), 1e-5));
}
float Cone(float distance, float speed)
{
    return saturate(1.0 - distance / max(speed, 1e-4));
}
float Cylinder(float distance, float speed)
{
    return 1.0 - smoothstep(0.95 * speed, 1.05 * speed, distance);
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    // Each pass is its own program (PRISTON_BLUR_PASS, shaders.txt), so the compiler keeps only that pass's path.
    const int pass = PRISTON_BLUR_PASS;
    // Each pixel's blur vector and view depth once, for the tiles and for
    // every reconstruction sample that reads it.
    if(pass == 0)
    {
        fragmentColor = vec4(BlurVector(pixel), min(ViewDepth(pixel), kFarthestDepth), 1.0);
        return;
    }
    // The tile maximum is separable: a row pass, one fragment per tile column
    // and pixel row, then a column pass, so each fragment loops over one tile
    // edge instead of a whole tile.
    if(pass == 1)
    {
        int tile = int(uBlurParameters.z);
        vec2 longest = vec2(0.0);
        for(int x = 0; x < tile; ++x)
        {
            vec2 blur = texelFetch(uPrepared, min(ivec2(pixel.x * tile + x, pixel.y), LastPixel()), 0).xy;
            if(dot(blur, blur) > dot(longest, longest)) longest = blur;
        }
        fragmentColor = vec4(longest, 0.0, 1.0);
        return;
    }
    if(pass == 2)
    {
        int tile = int(uBlurParameters.z);
        int lastRow = textureSize(uTiles, 0).y - 1;
        vec2 longest = vec2(0.0);
        for(int y = 0; y < tile; ++y)
        {
            vec2 blur = texelFetch(uTiles, ivec2(pixel.x, min(pixel.y * tile + y, lastRow)), 0).rg;
            if(dot(blur, blur) > dot(longest, longest)) longest = blur;
        }
        fragmentColor = vec4(longest, 0.0, 1.0);
        return;
    }
    if(pass == 3)
    {
        // Neighbouring tiles' blur may reach into this one.
        ivec2 lastTile = textureSize(uTiles, 0) - 1;
        vec2 longest = vec2(0.0);
        for(int y = -1; y <= 1; ++y)
            for(int x = -1; x <= 1; ++x)
            {
                vec2 blur = texelFetch(uTiles, clamp(pixel + ivec2(x, y), ivec2(0), lastTile), 0).rg;
                if(dot(blur, blur) > dot(longest, longest)) longest = blur;
            }
        fragmentColor = vec4(longest, 0.0, 1.0);
        return;
    }
    vec4 center = texelFetch(uColor, pixel, 0);
    // Interleaved gradient noise offsets the samples and the tile lookup
    // (Guertin), so that neither the steps nor the tile edges form patterns.
    float noise = InterleavedGradientNoise(vec2(pixel) + uDepthParameters.w * 5.588238);
    float tileSize = uBlurParameters.z;
    vec2 tileJitter = (vec2(noise, fract(noise * 7.31)) - 0.5) * (0.5 * tileSize);
    ivec2 tile = clamp(ivec2((vec2(pixel) + tileJitter) / tileSize), ivec2(0), textureSize(uTiles, 0) - 1);
    vec2 dominant = texelFetch(uTiles, tile, 0).rg;
    float dominantSpeed = length(dominant);
    if(dominantSpeed < 0.5)
    {
        fragmentColor = center;
        return;
    }
    vec3 centerPrepared = texelFetch(uPrepared, pixel, 0).xyz;
    float centerSpeed = max(length(centerPrepared.xy), 0.5);
    float centerDepth = centerPrepared.z;
    float total = 1.0 / centerSpeed;
    vec3 sum = center.rgb * total;
    for(int i = 0; i < kSamples; ++i)
    {
        float t = mix(-1.0, 1.0, (float(i) + noise) / float(kSamples));
        vec2 offset = dominant * t;
        ivec2 sampleTexel = clamp(pixel + ivec2(round(offset)), ivec2(0), LastPixel());
        float distance = length(offset);
        vec3 prepared = texelFetch(uPrepared, sampleTexel, 0).xyz;
        float sampleDepth = prepared.z;
        float sampleSpeed = max(length(prepared.xy), 0.5);
        float front = SoftDepth(sampleDepth, centerDepth);
        float back = SoftDepth(centerDepth, sampleDepth);
        // A sample in front blurs over this pixel; this pixel blurs over one
        // behind; two moving surfaces blend where both cover the distance.
        float weight = front * Cone(distance, sampleSpeed) + back * Cone(distance, centerSpeed) +
            Cylinder(distance, sampleSpeed) * Cylinder(distance, centerSpeed) * 2.0;
        // Colour between texels: the sample's exact position along the blur.
        vec2 sampleUv = clamp((vec2(pixel) + 0.5 + offset) * uTargetSize.zw, vec2(0.0), vec2(1.0));
        sum += textureLod(uColor, sampleUv, 0.0).rgb * weight;
        total += weight;
    }
    fragmentColor = vec4(sum / total, center.a);
}
