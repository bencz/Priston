#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Temporal antialiasing (Karis 2014; Salvi's variance clipping): the jittered
// scene accumulates into a history reprojected through per-pixel motion.
// TemporalConstants mirrors TemporalShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform TemporalConstants
{
    // Current unjittered Direct3D clip position -> previous one, for pixels
    // without a camera-depth surface (sky and backdrops).
    mat4 uReprojection;
    // xy target size, zw its reciprocal.
    vec4 uTargetSize;
    // x one when the history is valid, y blend weight of the current frame,
    // z blend weight at full motion, w motion in pixels that reaches it.
    vec4 uTemporalParameters;
    // xy how far this frame's jitter moved the geometry, in pixels of the
    // current frame (x right, y down). The current frame may be smaller than
    // the target: the resolve then reconstructs the target from it. z the
    // motion in pixels up to which the blend weight stays at rest.
    vec4 uJitter;
};
layout(binding = 0) uniform sampler2D uCurrent;
layout(binding = 1) uniform sampler2D uHistory;
// Motion of camera-depth surfaces in target UV (current - previous).
layout(binding = 2) uniform sampler2D uMotion;
layout(binding = 3) uniform sampler2D uDepth;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;

vec3 ToYCoCg(vec3 c)
{
    return vec3(0.25 * c.r + 0.5 * c.g + 0.25 * c.b, 0.5 * c.r - 0.5 * c.b, -0.25 * c.r + 0.5 * c.g - 0.25 * c.b);
}
vec3 FromYCoCg(vec3 c)
{
    return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}
// Bounded range for the statistics: bright pixels cannot dominate them.
vec3 Compress(vec3 c)
{
    return c / (1.0 + max(c.r, max(c.g, c.b)));
}
vec3 Expand(vec3 c)
{
    return c / max(1.0 - max(c.r, max(c.g, c.b)), 1e-4);
}
vec3 LoadCurrent(ivec2 pixel)
{
    vec3 c = texelFetch(uCurrent, pixel, 0).rgb;
    return ToYCoCg(Compress(max(c, vec3(0.0))));
}
// Five-tap Catmull-Rom (Jimenez): sharp history without bilinear blur.
vec3 SampleHistory(vec2 uv)
{
    vec2 position = uv * uTargetSize.xy;
    vec2 center = floor(position - 0.5) + 0.5;
    vec2 f = position - center;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 tc0 = (center - 1.0) * uTargetSize.zw;
    vec2 tc3 = (center + 2.0) * uTargetSize.zw;
    vec2 tc12 = (center + w2 / w12) * uTargetSize.zw;
    vec3 result = textureLod(uHistory, vec2(tc12.x, tc0.y), 0.0).rgb * (w12.x * w0.y) +
        textureLod(uHistory, vec2(tc0.x, tc12.y), 0.0).rgb * (w0.x * w12.y) +
        textureLod(uHistory, tc12, 0.0).rgb * (w12.x * w12.y) +
        textureLod(uHistory, vec2(tc3.x, tc12.y), 0.0).rgb * (w3.x * w12.y) +
        textureLod(uHistory, vec2(tc12.x, tc3.y), 0.0).rgb * (w12.x * w3.y);
    float total = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return max(result / total, vec3(0.0));
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    // The current-frame texel whose jittered sample lies nearest this pixel's
    // centre, and how far: at the target's size it is the pixel itself.
    ivec2 sourceSize = textureSize(uCurrent, 0);
    bool upscale = sourceSize.x < int(uTargetSize.x + 0.5) || sourceSize.y < int(uTargetSize.y + 0.5);
    vec2 sourcePosition = (vec2(pixel) + 0.5) * vec2(sourceSize) * uTargetSize.zw;
    ivec2 last = sourceSize - 1;
    // Jitter is in NDC units (y up); window rows grow downward.
    vec2 jitter = uJitter.xy * vec2(1.0, -2.0 * kTargetUvScaleY);
    ivec2 source = upscale ? clamp(ivec2(floor(sourcePosition + jitter)), ivec2(0), last) : pixel;
    vec2 sampleOffset = vec2(source) + 0.5 - jitter - sourcePosition;
    // A distant sample contributes less of this pixel; the history fills in.
    float confidence = upscale ? exp(-2.0 * dot(sampleOffset, sampleOffset)) : 1.0;
    vec4 current = texelFetch(uCurrent, source, 0);
    current.rgb = max(current.rgb, vec3(0.0));
    if(any(isnan(current.rgb)) || any(isinf(current.rgb)))
        current.rgb = vec3(0.0);
    // Neighbourhood moments over 3x3, and the motion of the nearest surface in
    // a cross: edges move with the foreground that covers them. Taps are
    // written out so that both compilers keep them unrolled.
    ivec2 left = clamp(source - ivec2(1, 0), ivec2(0), last), right = clamp(source + ivec2(1, 0), ivec2(0), last);
    ivec2 up = clamp(source - ivec2(0, 1), ivec2(0), last), down = clamp(source + ivec2(0, 1), ivec2(0), last);
    vec3 c0 = ToYCoCg(Compress(current.rgb));
    vec3 c1 = LoadCurrent(left), c2 = LoadCurrent(right), c3 = LoadCurrent(up), c4 = LoadCurrent(down);
    vec3 c5 = LoadCurrent(clamp(source + ivec2(-1, -1), ivec2(0), last));
    vec3 c6 = LoadCurrent(clamp(source + ivec2(1, -1), ivec2(0), last));
    vec3 c7 = LoadCurrent(clamp(source + ivec2(-1, 1), ivec2(0), last));
    vec3 c8 = LoadCurrent(clamp(source + ivec2(1, 1), ivec2(0), last));
    vec3 moment1 = c0 + c1 + c2 + c3 + c4 + c5 + c6 + c7 + c8;
    vec3 moment2 = c0 * c0 + c1 * c1 + c2 * c2 + c3 * c3 + c4 * c4 + c5 * c5 + c6 * c6 + c7 * c7 + c8 * c8;
    float nearest = texelFetch(uDepth, source, 0).r;
    ivec2 nearestPixel = source;
    float depthLeft = texelFetch(uDepth, left, 0).r, depthRight = texelFetch(uDepth, right, 0).r;
    float depthUp = texelFetch(uDepth, up, 0).r, depthDown = texelFetch(uDepth, down, 0).r;
    if(depthLeft < nearest) { nearest = depthLeft; nearestPixel = left; }
    if(depthRight < nearest) { nearest = depthRight; nearestPixel = right; }
    if(depthUp < nearest) { nearest = depthUp; nearestPixel = up; }
    if(depthDown < nearest) { nearest = depthDown; nearestPixel = down; }
    vec2 uv = (vec2(pixel) + 0.5) * uTargetSize.zw;
    vec2 motion;
    if(nearest < 1.0)
        motion = texelFetch(uMotion, nearestPixel, 0).rg;
    else
    {
        vec2 ndc = (uv - 0.5) / vec2(0.5, kTargetUvScaleY);
        vec4 previous = uReprojection * vec4(ndc, 1.0, 1.0);
        motion = uv - NdcToTargetUv(previous.xy / previous.w);
    }
    vec2 historyUv = uv - motion;
    if(uTemporalParameters.x < 0.5 || any(lessThan(historyUv, vec2(0.0))) || any(greaterThan(historyUv, vec2(1.0))))
    {
        // Without history a smaller frame is interpolated at the pixel's
        // unjittered position.
        fragmentColor = upscale ? textureLod(uCurrent, (sourcePosition + jitter) / vec2(sourceSize), 0.0) : current;
        return;
    }
    vec3 mean = moment1 / 9.0;
    vec3 deviation = sqrt(max(moment2 / 9.0 - mean * mean, vec3(0.0)));
    vec3 lower = mean - deviation, upper = mean + deviation;
    vec3 history = ToYCoCg(Compress(SampleHistory(historyUv)));
    // Clip toward the mean (not a per-axis clamp): keeps the history's hue.
    vec3 offset = history - mean;
    vec3 extent = max(upper - mean, vec3(1e-5));
    vec3 ratio = abs(offset / extent);
    float largest = max(ratio.x, max(ratio.y, ratio.z));
    if(largest > 1.0)
        history = mean + offset / largest;
    vec3 currentYCoCg = c0;
    float speed = length(motion * uTargetSize.xy);
    float moving = saturate((speed - uJitter.z) / max(uTemporalParameters.w - uJitter.z, 1e-3));
    float blend = mix(uTemporalParameters.y, uTemporalParameters.z, moving) * confidence;
    // Luminance weights (Karis) suppress temporal flicker of thin highlights.
    float currentWeight = blend / (1.0 + currentYCoCg.x);
    float historyWeight = (1.0 - blend) / (1.0 + history.x);
    vec3 resolved = (currentYCoCg * currentWeight + history * historyWeight) / (currentWeight + historyWeight);
    fragmentColor = vec4(Expand(FromYCoCg(resolved)), current.a);
}
