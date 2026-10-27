#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// Anti-aliasing of the composed, display-encoded world view (its luma in
// alpha), then the overlays drawn into the scene after the world. One program
// per pass, so that each keeps only its own registers: PRISTON_FXAA,
// PRISTON_SMAA_EDGES (edge detection), PRISTON_SMAA_WEIGHTS (blending weights)
// and PRISTON_SMAA_BLEND (neighbourhood blending).
//
// SMAA 1x (preset High) is adapted from SMAA.hlsl, "SMAA: Enhanced Subpixel
// Morphological Antialiasing", Jimenez, Echevarria, Sousa and Gutierrez,
// Eurographics 2012, http://www.iryoku.com/smaa/; licence and lookup tables in
// smaa/CREDITS.md.

// AntiAliasingConstants mirrors AntiAliasingShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform AntiAliasingConstants
{
    // 1 / width, 1 / height, width, height of the image.
    vec4 metrics;
    // One when overlayTexture is bound (the final pass).
    int overlays;
};
layout(binding = 0) uniform sampler2D colorTexture;
layout(binding = 1) uniform sampler2D edgesTexture;
layout(binding = 2) uniform sampler2D blendTexture;
layout(binding = 3) uniform sampler2D areaTexture;
layout(binding = 4) uniform sampler2D searchTexture;
// Overlays drawn into the scene after the world: their linear colour, alpha one
// where they cover (VulkanFilterEffect::SeparateOverlays).
layout(binding = 5) uniform sampler2D overlayTexture;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;

float LumaAt(vec2 uv)
{
    return textureLod(colorTexture, uv, 0.0).a;
}

// Lumas of the 2x2 texels whose shared corner is offset half a texel from the
// pixel centre (corner -1: up-left, +1: down-right of the pixel); gathering at
// a corner, not a centre, keeps the footprint exact. Components: x the
// lower-left, y the lower-right, z the upper-right, w the upper-left texel.
vec4 GatherLuma(float corner)
{
    return textureGather(colorTexture, vUv + corner * 0.5 * metrics.xy, 3);
}

// After Lottes, "FXAA 3.11" (NVIDIA 2011), with a short six-step edge search.
vec3 Fxaa()
{
    const float edgeThresholdMin = 0.0833, edgeThresholdMax = 0.166, subpixelQuality = 0.75;
    const float searchSteps[4] = float[4](1.5, 2.0, 4.0, 8.0);
    vec2 texel = metrics.xy;
    vec2 uv = vUv;
    vec4 upLeft = GatherLuma(-1.0), downRight = GatherLuma(1.0);
    float lumaC = upLeft.y;
    float lumaU = upLeft.z, lumaL = upLeft.x, lumaUL = upLeft.w;
    float lumaR = downRight.z, lumaD = downRight.x, lumaDR = downRight.y;
    float lumaMin = min(lumaC, min(min(lumaD, lumaU), min(lumaL, lumaR)));
    float lumaMax = max(lumaC, max(max(lumaD, lumaU), max(lumaL, lumaR)));
    float range = lumaMax - lumaMin;
    if(range < max(edgeThresholdMin, lumaMax * edgeThresholdMax))
        return textureLod(colorTexture, uv, 0.0).rgb;

    float lumaDL = LumaAt(uv + vec2(-texel.x, texel.y));
    float lumaUR = LumaAt(uv + vec2(texel.x, -texel.y));
    float lumaDownUp = lumaD + lumaU;
    float lumaLeftRight = lumaL + lumaR;
    float lumaLeftCorners = lumaDL + lumaUL;
    float lumaDownCorners = lumaDL + lumaDR;
    float lumaRightCorners = lumaDR + lumaUR;
    float lumaUpCorners = lumaUR + lumaUL;
    float edgeHorizontal = abs(-2.0 * lumaL + lumaLeftCorners) + abs(-2.0 * lumaC + lumaDownUp) * 2.0 +
        abs(-2.0 * lumaR + lumaRightCorners);
    float edgeVertical = abs(-2.0 * lumaU + lumaUpCorners) + abs(-2.0 * lumaC + lumaLeftRight) * 2.0 +
        abs(-2.0 * lumaD + lumaDownCorners);
    bool horizontal = edgeHorizontal >= edgeVertical;

    float luma1 = horizontal ? lumaU : lumaL;
    float luma2 = horizontal ? lumaD : lumaR;
    float gradient1 = luma1 - lumaC;
    float gradient2 = luma2 - lumaC;
    bool steepest1 = abs(gradient1) >= abs(gradient2);
    float gradientScaled = 0.25 * max(abs(gradient1), abs(gradient2));
    float stepLength = horizontal ? texel.y : texel.x;
    float lumaLocalAverage = 0.5 * ((steepest1 ? luma1 : luma2) + lumaC);
    if(steepest1)
        stepLength = -stepLength;

    vec2 currentUv = uv;
    if(horizontal)
        currentUv.y += stepLength * 0.5;
    else
        currentUv.x += stepLength * 0.5;
    vec2 offset = horizontal ? vec2(texel.x, 0.0) : vec2(0.0, texel.y);
    vec2 uv1 = currentUv - offset;
    vec2 uv2 = currentUv + offset;
    float lumaEnd1 = LumaAt(uv1) - lumaLocalAverage;
    float lumaEnd2 = LumaAt(uv2) - lumaLocalAverage;
    bool reached1 = abs(lumaEnd1) >= gradientScaled;
    bool reached2 = abs(lumaEnd2) >= gradientScaled;
    if(!reached1)
        uv1 -= offset;
    if(!reached2)
        uv2 += offset;
    for(int k = 0; k < 4 && !(reached1 && reached2); ++k)
    {
        if(!reached1)
        {
            lumaEnd1 = LumaAt(uv1) - lumaLocalAverage;
            reached1 = abs(lumaEnd1) >= gradientScaled;
            if(!reached1)
                uv1 -= offset * searchSteps[k];
        }
        if(!reached2)
        {
            lumaEnd2 = LumaAt(uv2) - lumaLocalAverage;
            reached2 = abs(lumaEnd2) >= gradientScaled;
            if(!reached2)
                uv2 += offset * searchSteps[k];
        }
    }

    float distance1 = horizontal ? uv.x - uv1.x : uv.y - uv1.y;
    float distance2 = horizontal ? uv2.x - uv.x : uv2.y - uv.y;
    bool direction1 = distance1 < distance2;
    float pixelOffset = -min(distance1, distance2) / (distance1 + distance2) + 0.5;
    bool centreSmaller = lumaC < lumaLocalAverage;
    bool correctVariation = ((direction1 ? lumaEnd1 : lumaEnd2) < 0.0) != centreSmaller;
    float finalOffset = correctVariation ? pixelOffset : 0.0;

    float lumaAverage = (1.0 / 12.0) * (2.0 * (lumaDownUp + lumaLeftRight) + lumaLeftCorners + lumaRightCorners);
    float subPixel = saturate(abs(lumaAverage - lumaC) / range);
    subPixel = (-2.0 * subPixel + 3.0) * subPixel * subPixel;
    finalOffset = max(finalOffset, subPixel * subPixel * subpixelQuality);

    vec2 finalUv = uv;
    if(horizontal)
        finalUv.y += finalOffset * stepLength;
    else
        finalUv.x += finalOffset * stepLength;
    return textureLod(colorTexture, finalUv, 0.0).rgb;
}

#define SMAA_THRESHOLD 0.1
#define SMAA_MAX_SEARCH_STEPS 16
#define SMAA_MAX_SEARCH_STEPS_DIAG 8
#define SMAA_CORNER_ROUNDING_NORM 0.25
#define SMAA_LOCAL_CONTRAST_ADAPTATION_FACTOR 2.0
#define SMAA_AREATEX_MAX_DISTANCE 16.0
#define SMAA_AREATEX_MAX_DISTANCE_DIAG 20.0
#define SMAA_AREATEX_PIXEL_SIZE (1.0 / vec2(160.0, 560.0))
#define SMAA_AREATEX_SUBTEX_SIZE (1.0 / 7.0)
#define SMAA_SEARCHTEX_SIZE vec2(66.0, 33.0)
#define SMAA_SEARCHTEX_PACKED_SIZE vec2(64.0, 16.0)

vec4 Edges(vec2 uv)
{
    return textureLod(edgesTexture, uv, 0.0);
}

vec4 EdgesOffset(vec2 uv, vec2 offset)
{
    return textureLod(edgesTexture, uv + offset * metrics.xy, 0.0);
}

// Luma edge detection with local contrast adaptation: red the edge at the
// left, green the edge at the top.
vec2 SmaaEdges()
{
    vec4 offset2 = metrics.xyxy * vec4(-2.0, 0.0, 0.0, -2.0) + vUv.xyxy;
    vec4 upLeft = GatherLuma(-1.0);
    float l = upLeft.y;
    float left = upLeft.x, top = upLeft.z;
    vec4 delta;
    delta.xy = abs(l - vec2(left, top));
    vec2 edges = step(vec2(SMAA_THRESHOLD), delta.xy);
    if(dot(edges, vec2(1.0)) == 0.0)
        discard;
    vec4 downRight = GatherLuma(1.0);
    delta.zw = abs(l - vec2(downRight.z, downRight.x));
    vec2 maxDelta = max(delta.xy, delta.zw);
    delta.zw = abs(vec2(left, top) - vec2(LumaAt(offset2.xy), LumaAt(offset2.zw)));
    maxDelta = max(maxDelta.xy, delta.zw);
    float finalDelta = max(maxDelta.x, maxDelta.y);
    return edges * step(vec2(finalDelta), SMAA_LOCAL_CONTRAST_ADAPTATION_FACTOR * delta.xy);
}

vec2 DecodeDiagBilinearAccess(vec2 e)
{
    e.r = e.r * abs(5.0 * e.r - 5.0 * 0.75);
    return round(e);
}

vec4 DecodeDiagBilinearAccess(vec4 e)
{
    e.rb = e.rb * abs(5.0 * e.rb - 5.0 * 0.75);
    return round(e);
}

vec2 SearchDiag1(vec2 texcoord, vec2 direction, out vec2 e)
{
    vec4 coord = vec4(texcoord, -1.0, 1.0);
    vec3 t = vec3(metrics.xy, 1.0);
    e = vec2(0.0);
    while(coord.z < float(SMAA_MAX_SEARCH_STEPS_DIAG - 1) && coord.w > 0.9)
    {
        coord.xyz = t * vec3(direction, 1.0) + coord.xyz;
        e = Edges(coord.xy).rg;
        coord.w = dot(e, vec2(0.5));
    }
    return coord.zw;
}

// Both edges at once through bilinear filtering.
vec2 SearchDiag2(vec2 texcoord, vec2 direction, out vec2 e)
{
    vec4 coord = vec4(texcoord, -1.0, 1.0);
    coord.x += 0.25 * metrics.x;
    vec3 t = vec3(metrics.xy, 1.0);
    e = vec2(0.0);
    while(coord.z < float(SMAA_MAX_SEARCH_STEPS_DIAG - 1) && coord.w > 0.9)
    {
        coord.xyz = t * vec3(direction, 1.0) + coord.xyz;
        e = DecodeDiagBilinearAccess(Edges(coord.xy).rg);
        coord.w = dot(e, vec2(0.5));
    }
    return coord.zw;
}

vec2 AreaDiag(vec2 distance, vec2 e)
{
    vec2 texcoord = vec2(SMAA_AREATEX_MAX_DISTANCE_DIAG) * e + distance;
    texcoord = SMAA_AREATEX_PIXEL_SIZE * texcoord + 0.5 * SMAA_AREATEX_PIXEL_SIZE;
    texcoord.x += 0.5;
    return textureLod(areaTexture, texcoord, 0.0).rg;
}

vec2 CalculateDiagWeights(vec2 texcoord, vec2 e)
{
    vec2 weights = vec2(0.0);
    vec4 d;
    vec2 end;
    if(e.r > 0.0)
    {
        d.xz = SearchDiag1(texcoord, vec2(-1.0, 1.0), end);
        d.x += float(end.y > 0.9);
    }
    else
        d.xz = vec2(0.0);
    d.yw = SearchDiag1(texcoord, vec2(1.0, -1.0), end);
    if(d.x + d.y > 2.0)
    {
        vec4 coords = vec4(-d.x + 0.25, d.x, d.y, -d.y - 0.25) * metrics.xyxy + texcoord.xyxy;
        vec4 c;
        c.xy = EdgesOffset(coords.xy, vec2(-1.0, 0.0)).rg;
        c.zw = EdgesOffset(coords.zw, vec2(1.0, 0.0)).rg;
        c.yxwz = DecodeDiagBilinearAccess(c.xyzw);
        vec2 cc = vec2(2.0) * c.xz + c.yw;
        cc = mix(cc, vec2(0.0), step(vec2(0.9), d.zw));
        weights += AreaDiag(d.xy, cc);
    }

    d.xz = SearchDiag2(texcoord, vec2(-1.0, -1.0), end);
    if(EdgesOffset(texcoord, vec2(1.0, 0.0)).r > 0.0)
    {
        d.yw = SearchDiag2(texcoord, vec2(1.0, 1.0), end);
        d.y += float(end.y > 0.9);
    }
    else
        d.yw = vec2(0.0);
    if(d.x + d.y > 2.0)
    {
        vec4 coords = vec4(-d.x, -d.x, d.y, d.y) * metrics.xyxy + texcoord.xyxy;
        vec4 c;
        c.x = EdgesOffset(coords.xy, vec2(-1.0, 0.0)).g;
        c.y = EdgesOffset(coords.xy, vec2(0.0, -1.0)).r;
        c.zw = EdgesOffset(coords.zw, vec2(1.0, 0.0)).gr;
        vec2 cc = vec2(2.0) * c.xz + c.yw;
        cc = mix(cc, vec2(0.0), step(vec2(0.9), d.zw));
        weights += AreaDiag(d.xy, cc).gr;
    }
    return weights;
}

// The search texture is flipped vertically, left and right cases side by side;
// it is read with point sampling.
float SearchLength(vec2 e, float offset)
{
    vec2 scale = SMAA_SEARCHTEX_SIZE * vec2(0.5, -1.0) + vec2(-1.0, 1.0);
    vec2 bias = SMAA_SEARCHTEX_SIZE * vec2(offset, 1.0) + vec2(0.5, -0.5);
    ivec2 texel = ivec2(floor(scale * e + bias));
    return texelFetch(searchTexture, clamp(texel, ivec2(0), ivec2(SMAA_SEARCHTEX_PACKED_SIZE) - 1), 0).r;
}

float SearchXLeft(vec2 texcoord, float end)
{
    vec2 e = vec2(0.0, 1.0);
    while(texcoord.x > end && e.g > 0.8281 && e.r == 0.0)
    {
        e = Edges(texcoord).rg;
        texcoord = -vec2(2.0, 0.0) * metrics.xy + texcoord;
    }
    float offset = -(255.0 / 127.0) * SearchLength(e, 0.0) + 3.25;
    return metrics.x * offset + texcoord.x;
}

float SearchXRight(vec2 texcoord, float end)
{
    vec2 e = vec2(0.0, 1.0);
    while(texcoord.x < end && e.g > 0.8281 && e.r == 0.0)
    {
        e = Edges(texcoord).rg;
        texcoord = vec2(2.0, 0.0) * metrics.xy + texcoord;
    }
    float offset = -(255.0 / 127.0) * SearchLength(e, 0.5) + 3.25;
    return -metrics.x * offset + texcoord.x;
}

float SearchYUp(vec2 texcoord, float end)
{
    vec2 e = vec2(1.0, 0.0);
    while(texcoord.y > end && e.r > 0.8281 && e.g == 0.0)
    {
        e = Edges(texcoord).rg;
        texcoord = -vec2(0.0, 2.0) * metrics.xy + texcoord;
    }
    float offset = -(255.0 / 127.0) * SearchLength(e.gr, 0.0) + 3.25;
    return metrics.y * offset + texcoord.y;
}

float SearchYDown(vec2 texcoord, float end)
{
    vec2 e = vec2(1.0, 0.0);
    while(texcoord.y < end && e.r > 0.8281 && e.g == 0.0)
    {
        e = Edges(texcoord).rg;
        texcoord = vec2(0.0, 2.0) * metrics.xy + texcoord;
    }
    float offset = -(255.0 / 127.0) * SearchLength(e.gr, 0.5) + 3.25;
    return -metrics.y * offset + texcoord.y;
}

// Rounding prevents precision errors of bilinear filtering.
vec2 Area(vec2 distance, float e1, float e2)
{
    vec2 texcoord = vec2(SMAA_AREATEX_MAX_DISTANCE) * round(4.0 * vec2(e1, e2)) + distance;
    texcoord = SMAA_AREATEX_PIXEL_SIZE * texcoord + 0.5 * SMAA_AREATEX_PIXEL_SIZE;
    return textureLod(areaTexture, texcoord, 0.0).rg;
}

vec2 HorizontalCornerPattern(vec2 weights, vec4 texcoord, vec2 d)
{
    vec2 leftRight = step(d.xy, d.yx);
    vec2 rounding = (1.0 - SMAA_CORNER_ROUNDING_NORM) * leftRight / (leftRight.x + leftRight.y);
    vec2 factor = vec2(1.0);
    factor.x -= rounding.x * EdgesOffset(texcoord.xy, vec2(0.0, 1.0)).r;
    factor.x -= rounding.y * EdgesOffset(texcoord.zw, vec2(1.0, 1.0)).r;
    factor.y -= rounding.x * EdgesOffset(texcoord.xy, vec2(0.0, -2.0)).r;
    factor.y -= rounding.y * EdgesOffset(texcoord.zw, vec2(1.0, -2.0)).r;
    return weights * saturate(factor);
}

vec2 VerticalCornerPattern(vec2 weights, vec4 texcoord, vec2 d)
{
    vec2 leftRight = step(d.xy, d.yx);
    vec2 rounding = (1.0 - SMAA_CORNER_ROUNDING_NORM) * leftRight / (leftRight.x + leftRight.y);
    vec2 factor = vec2(1.0);
    factor.x -= rounding.x * EdgesOffset(texcoord.xy, vec2(1.0, 0.0)).g;
    factor.x -= rounding.y * EdgesOffset(texcoord.zw, vec2(1.0, 1.0)).g;
    factor.y -= rounding.x * EdgesOffset(texcoord.xy, vec2(-2.0, 0.0)).g;
    factor.y -= rounding.y * EdgesOffset(texcoord.zw, vec2(-2.0, 1.0)).g;
    return weights * saturate(factor);
}

vec4 SmaaWeights()
{
    vec2 pixel = vUv * metrics.zw;
    // Pseudo-gathers of four edges per bilinear fetch, and the ends of the searches.
    vec4 offset0 = metrics.xyxy * vec4(-0.25, -0.125, 1.25, -0.125) + vUv.xyxy;
    vec4 offset1 = metrics.xyxy * vec4(-0.125, -0.25, -0.125, 1.25) + vUv.xyxy;
    vec4 offset2 = metrics.xxyy * vec4(-2.0, 2.0, -2.0, 2.0) * float(SMAA_MAX_SEARCH_STEPS) +
        vec4(offset0.xz, offset1.yw);
    vec4 weights = vec4(0.0);
    vec2 e = Edges(vUv).rg;
    if(e.g > 0.0)
    {
        // Diagonals have both edges; searching from one is enough, and they
        // win over the horizontal and vertical patterns.
        weights.rg = CalculateDiagWeights(vUv, e);
        if(weights.r == -weights.g)
        {
            vec3 coords;
            coords.x = SearchXLeft(offset0.xy, offset2.x);
            coords.y = offset1.y;
            vec2 d;
            d.x = coords.x;
            float e1 = Edges(coords.xy).r;
            coords.z = SearchXRight(offset0.zw, offset2.y);
            d.y = coords.z;
            d = abs(round(metrics.zz * d - pixel.xx));
            float e2 = EdgesOffset(coords.zy, vec2(1.0, 0.0)).r;
            weights.rg = Area(sqrt(d), e1, e2);
            coords.y = vUv.y;
            weights.rg = HorizontalCornerPattern(weights.rg, coords.xyzy, d);
        }
        else
            e.r = 0.0;
    }
    if(e.r > 0.0)
    {
        vec3 coords;
        coords.y = SearchYUp(offset1.xy, offset2.z);
        coords.x = offset0.x;
        vec2 d;
        d.x = coords.y;
        float e1 = Edges(coords.xy).g;
        coords.z = SearchYDown(offset1.zw, offset2.w);
        d.y = coords.z;
        d = abs(round(metrics.ww * d - pixel.yy));
        float e2 = EdgesOffset(coords.xz, vec2(0.0, 1.0)).g;
        weights.ba = Area(sqrt(d), e1, e2);
        coords.x = vUv.x;
        weights.ba = VerticalCornerPattern(weights.ba, coords.xyxz, d);
    }
    return weights;
}

vec3 SmaaBlend()
{
    vec4 offset = metrics.xyxy * vec4(1.0, 0.0, 0.0, 1.0) + vUv.xyxy;
    vec4 a;
    a.x = textureLod(blendTexture, offset.xy, 0.0).a;
    a.y = textureLod(blendTexture, offset.zw, 0.0).g;
    a.wz = textureLod(blendTexture, vUv, 0.0).xz;
    if(dot(a, vec4(1.0)) < 1e-5)
        return textureLod(colorTexture, vUv, 0.0).rgb;
    bool horizontal = max(a.x, a.z) > max(a.y, a.w);
    vec4 blendingOffset = horizontal ? vec4(a.x, 0.0, a.z, 0.0) : vec4(0.0, a.y, 0.0, a.w);
    vec2 blendingWeight = horizontal ? a.xz : a.yw;
    blendingWeight /= dot(blendingWeight, vec2(1.0));
    vec4 blendingCoord = blendingOffset * vec4(metrics.xy, -metrics.xy) + vUv.xyxy;
    // Bilinear filtering mixes the pixel with the chosen neighbour.
    return blendingWeight.x * textureLod(colorTexture, blendingCoord.xy, 0.0).rgb +
        blendingWeight.y * textureLod(colorTexture, blendingCoord.zw, 0.0).rgb;
}

void main()
{
#if defined(PRISTON_SMAA_EDGES)
    fragmentColor = vec4(SmaaEdges(), 0.0, 1.0);
#elif defined(PRISTON_SMAA_WEIGHTS)
    fragmentColor = SmaaWeights();
#else
    if(overlays != 0)
    {
        // The overlays have the scene's size, which may be smaller than the target.
        ivec2 overlaySize = textureSize(overlayTexture, 0);
        vec4 overlay = texelFetch(overlayTexture, min(ivec2(vUv * vec2(overlaySize)), overlaySize - 1), 0);
        if(overlay.a > 0.5)
        {
            fragmentColor = vec4(LinearToSrgb(overlay.rgb), 1.0);
            return;
        }
    }
#if defined(PRISTON_SMAA_BLEND)
    fragmentColor = vec4(SmaaBlend(), 1.0);
#elif defined(PRISTON_FXAA)
    fragmentColor = vec4(Fxaa(), 1.0);
#else
#error antialiasing.frag needs a pass define
#endif
#endif
}
