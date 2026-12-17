#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Depth of field around the player (after Jimenez 2014): a half-resolution
// copy with each texel's signed circle of confusion, tile maxima of the near
// field, separate gathers of the background (which never takes colour from
// sharper surfaces in front of it) and of the foreground (which spreads over
// what lies behind it, with its coverage as alpha), and a full-resolution
// composite. Passes: 0 half-resolution copy, 1 tile maxima, 2 neighbourhood
// maxima, 3 background, 4 foreground, 5 composite. The gathers sample the
// lens's aperture, a rounded polygon clipped into a cat's eye toward the
// image's corners, so out-of-focus highlights take its shape (bokeh).
// DepthOfFieldConstants mirrors DepthOfFieldShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform DepthOfFieldConstants
{
    // xy full target size, zw its reciprocal.
    vec4 uTargetSize;
    // xy clip depth -> view depth (w = y / (z - x)) when z is one, otherwise
    // depth itself; w the focus view depth.
    vec4 uDepthParameters;
    // x background and y foreground radius limits in full-resolution pixels;
    // z the sharp range's start as a multiple of the focus depth, w its end
    // as a view depth.
    vec4 uCocParameters;
    // x tile size in half-resolution texels, y spiral rotation in radians,
    // z the pass (its program's PRISTON_DOF_PASS).
    vec4 uPassParameters;
    // The aperture: x blades, y roundness, z cat's-eye clipping, w rotation.
    vec4 uBokehParameters;
};
layout(binding = 0) uniform sampler2D uColor;
layout(binding = 1) uniform sampler2D uDepth;
// Half-resolution colour, alpha the signed circle of confusion.
layout(binding = 2) uniform sampler2D uHalf;
// Foreground and background radius maxima per tile (or their neighbourhood).
layout(binding = 3) uniform sampler2D uTiles;
layout(binding = 4) uniform sampler2D uBackground;
// Foreground colour premultiplied by its coverage (alpha).
layout(binding = 5) uniform sampler2D uForeground;
// The gathers' samples for a unit aperture, one row per spiral rotation
// (BuildDepthOfFieldSpiral): xy the offset, z the distance in units of the
// aperture's extent.
layout(binding = 6) uniform sampler2D uSpiral;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;

// Samples per gather grow with the disc's area, two per square texel
// (kDepthOfFieldMinSamples, kDepthOfFieldMaxSamples).
const int kMinSamples = 8;
const int kMaxSamples = 32;
const int kSpiralRows = 8;
// Foreground and background below this radius (full-resolution pixels) stay
// sharp at full resolution.
const float kSharpRadius = 1.0;

float ViewDepth(ivec2 pixel)
{
    float depth = texelFetch(uDepth, pixel, 0).r;
    return uDepthParameters.z > 0.5 ? uDepthParameters.y / min(depth - uDepthParameters.x, -1e-7) : depth;
}

// Signed radius in full-resolution pixels: positive behind the focus range,
// negative in front of it. DepthOfFieldRadius (render/shared/DepthOfField.cpp)
// is the CPU mirror. The sky has no camera-depth surface and stays sharp.
float CircleOfConfusion(ivec2 pixel)
{
    if(texelFetch(uDepth, pixel, 0).r >= 1.0)
        return 0.0;
    float z = max(ViewDepth(pixel), 1e-4);
    float background = uCocParameters.x * max(1.0 - uCocParameters.w / z, 0.0);
    float foreground = uCocParameters.y * saturate(uDepthParameters.w * uCocParameters.z / z - 1.0);
    return background - foreground;
}

int SampleCount(float radius)
{
    return clamp(int(ceil(2.0 * radius * radius)), kMinSamples, kMaxSamples);
}

// The spiral's first texel for count samples in this frame's rotation (x the
// entry, y the row).
ivec2 SpiralStart(int count)
{
    int row = int(round(uPassParameters.y * (float(kSpiralRows) / 6.28318531))) % kSpiralRows;
    return ivec2((count * (count - 1) - kMinSamples * (kMinSamples - 1)) / 2, row);
}
// The aperture's displaced barrel circle toward the image's corners, in units
// of the radius (the cat's eye of mechanical vignetting); half-resolution
// gathers.
vec2 CatsEyeCenter()
{
    return (gl_FragCoord.xy * 4.0 * uTargetSize.zw - 1.0) * uBokehParameters.z;
}
// The barrel's clipping of a sample at offset unit (unit radius) of a disc of
// radius texels.
float CatsEye(vec2 unit, float radius, vec2 center)
{
    return saturate((1.0 - length(unit + center)) * radius + 0.5);
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    // Each pass is its own program (PRISTON_DOF_PASS, shaders.txt), so the compiler keeps only that pass's path.
    const int pass = PRISTON_DOF_PASS;
    ivec2 lastPixel = ivec2(uTargetSize.xy) - 1;
    if(pass == 0)
    {
        // The most foreground radius of the 2x2 block: the foreground spreads
        // and the background never takes a sharp pixel's colour. Colour favours
        // the pixels of that radius.
        float radii[4];
        vec3 colors[4];
        float chosen = 1e9;
        for(int i = 0; i < 4; ++i)
        {
            ivec2 source = min(pixel * 2 + ivec2(i & 1, i >> 1), lastPixel);
            radii[i] = CircleOfConfusion(source);
            colors[i] = texelFetch(uColor, source, 0).rgb;
            chosen = min(chosen, radii[i]);
        }
        vec3 sum = vec3(0.0);
        float total = 0.0;
        for(int i = 0; i < 4; ++i)
        {
            float weight = 1.0 / (1.0 + abs(radii[i] - chosen));
            sum += colors[i] * weight;
            total += weight;
        }
        fragmentColor = vec4(sum / total, chosen);
        return;
    }
    if(pass == 1)
    {
        // Largest foreground (x) and background (y) radius of the tile.
        int tile = int(uPassParameters.x);
        ivec2 lastHalf = textureSize(uHalf, 0) - 1;
        vec2 largest = vec2(0.0);
        for(int y = 0; y < tile; ++y)
            for(int x = 0; x < tile; ++x)
            {
                float radius = texelFetch(uHalf, min(pixel * tile + ivec2(x, y), lastHalf), 0).a;
                largest = max(largest, vec2(-radius, radius));
            }
        fragmentColor = vec4(largest, 0.0, 1.0);
        return;
    }
    if(pass == 2)
    {
        // A neighbouring tile's foreground may spread into this one.
        ivec2 lastTile = textureSize(uTiles, 0) - 1;
        vec2 largest = vec2(0.0);
        for(int y = -1; y <= 1; ++y)
            for(int x = -1; x <= 1; ++x)
                largest = max(largest, texelFetch(uTiles, clamp(pixel + ivec2(x, y), ivec2(0), lastTile), 0).rg);
        fragmentColor = vec4(largest, 0.0, 1.0);
        return;
    }
    if(pass == 3 || pass == 4)
    {
        ivec2 lastHalf = textureSize(uHalf, 0) - 1;
        vec4 center = texelFetch(uHalf, pixel, 0);
        if(pass == 3)
        {
            // Background: a sample contributes where its own blur and this
            // texel's both reach the distance between them, so sharper and
            // foreground surfaces never bleed into the blurred background.
            float radius = max(center.a, 0.0) * 0.5;
            if(radius < kSharpRadius * 0.5)
            {
                fragmentColor = vec4(center.rgb, 1.0);
                return;
            }
            vec3 sum = center.rgb;
            float total = 1.0;
            int count = SampleCount(radius);
            ivec2 start = SpiralStart(count);
            vec2 eye = CatsEyeCenter();
            for(int i = 0; i < count; ++i)
            {
                vec3 spiral = texelFetch(uSpiral, start + ivec2(i, 0), 0).xyz;
                vec4 tap = texelFetch(uHalf, clamp(pixel + ivec2(round(spiral.xy * radius)), ivec2(0), lastHalf), 0);
                float reach = min(max(tap.a, 0.0) * 0.5, radius);
                float weight = saturate(reach - spiral.z * radius + 0.5) * CatsEye(spiral.xy, radius, eye);
                sum += tap.rgb * weight;
                total += weight;
            }
            fragmentColor = vec4(sum / total, 1.0);
            return;
        }
        // Foreground: every sample whose blur reaches this texel spreads its
        // colour, weighted by the inverse of its blur's area, so a uniformly
        // blurred surface keeps coverage one and its silhouette fades to half.
        ivec2 tileCount = textureSize(uTiles, 0);
        float radius = texelFetch(uTiles, min(pixel / int(uPassParameters.x), tileCount - 1), 0).r * 0.5;
        if(radius < kSharpRadius * 0.5)
        {
            fragmentColor = vec4(0.0);
            return;
        }
        vec3 sum = vec3(0.0);
        float total = 0.0;
        int count = SampleCount(radius);
        ivec2 start = SpiralStart(count);
        vec2 eye = CatsEyeCenter();
        for(int i = -1; i < count; ++i)
        {
            vec3 spiral = i < 0 ? vec3(0.0) : texelFetch(uSpiral, start + ivec2(i, 0), 0).xyz;
            vec4 tap = i < 0 ? center :
                texelFetch(uHalf, clamp(pixel + ivec2(round(spiral.xy * radius)), ivec2(0), lastHalf), 0);
            float reach = -tap.a * 0.5;
            if(reach < kSharpRadius * 0.5)
                continue;
            float weight = saturate(reach - spiral.z * radius + 0.5) * CatsEye(spiral.xy, radius, eye) /
                max(reach * reach, 0.25);
            sum += tap.rgb * weight;
            total += weight;
        }
        float coverage = saturate(total * radius * radius / float(count));
        fragmentColor = total > 0.0 ? vec4(sum / total * coverage, coverage) : vec4(0.0);
        return;
    }
    // Composite, blended into the color itself (color * alpha + rgb, its alpha kept): the background layer
    // replaces pixels blurred beyond the sharp radius, then the foreground covers by its coverage.
    vec2 uv = (vec2(pixel) + 0.5) * uTargetSize.zw;
    float radius = CircleOfConfusion(pixel);
    float background = radius > kSharpRadius ? saturate(radius - kSharpRadius) : 0.0;
    vec4 foreground = textureLod(uForeground, uv, 0.0);
    vec3 blurred = background > 0.0 ? textureLod(uBackground, uv, 0.0).rgb * background : vec3(0.0);
    fragmentColor = vec4(blurred * (1.0 - foreground.a) + foreground.rgb, (1.0 - background) * (1.0 - foreground.a));
}
