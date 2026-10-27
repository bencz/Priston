#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// FilterConstants mirrors FilterShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform FilterConstants
{
    // x motion alpha, y bright-contrast alpha, zw reciprocal scene size.
    vec4 controls;
    // xy texel size of the primary texture, zw of the destination.
    vec4 sourceTexel;
    // x exposure, y one for the Khronos PBR Neutral toe, z bloom weight per level,
    // w bright-contrast enabled.
    vec4 toneParameters;
    // x threshold, y knee; zw natural-log luminance range of the adaptation
    // histogram.
    vec4 bloomParameters;
    // Automatic exposure. Pass 9: x seconds since the last frame, y one to adopt
    // the target, z incident EV100, w its weight in the target. Pass 11: zw the
    // low and high percentiles. Composition: w one when the adaptation texture
    // holds the scene's multiplier.
    vec4 adaptParameters;
    // Colour grading: x strength (zero skips the table), y table size; z
    // contrast-adaptive sharpening of the composed scene (zero disables); w one
    // when the overlay texture is bound.
    vec4 gradeParameters;
    // x tone mapper (0 PBR Neutral, 1 AgX), y output dither in 8-bit steps, z
    // share of the scene the lens scatters (composition), w that share per unit
    // of bloom intensity (bloom prefilter).
    vec4 outputParameters;
    // Mesopic vision: xyz the rods' tint, w cd/m^2 per unit of scene light (zero
    // disables it).
    vec4 mesopicParameters;
    // Lens imperfections: x vignetting share lost at the corners, y share of the
    // radius red and blue separate at the corners, z grain in 8-bit steps at mid
    // grey, w grain phase.
    vec4 lensParameters;
    int passMode;
    // log2 of the scene light per cd/m^2 (pass 9).
    float sceneExposureLog2;
    // Composition: one to write the display luma (Rec. 601) to alpha for
    // antialiasing.frag.
    float lumaAlpha;
};
layout(binding = 0) uniform sampler2D primaryTexture;
layout(binding = 1) uniform sampler2D secondaryTexture;
layout(binding = 2) uniform sampler2D bloomTexture;
layout(binding = 3) uniform sampler2D adaptationTexture;
// Colour grading table indexed by display-encoded RGB.
layout(binding = 4) uniform sampler3D gradingTable;
// Overlays drawn into the scene after the world (HUD flushed for a portrait,
// the portrait): their linear colour, alpha one where they cover.
layout(binding = 5) uniform sampler2D overlayTexture;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 fragmentColor;

vec4 AlphaComposite(vec4 destination, vec4 source, float vertexAlpha)
{
    vec4 modulated = vec4(source.rgb, source.a * vertexAlpha);
    return modulated * modulated.a + destination * (1.0 - modulated.a);
}

vec4 BrightContrast(vec4 primary)
{
    vec2 texel = controls.zw;
    const float quarterAlpha = 63.0 / 255.0;
    vec4 sampleColor = texture(secondaryTexture, vUv + vec2(texel.x, 0.0));
    vec4 blurred = vec4(sampleColor.rgb, sampleColor.a * quarterAlpha);
    blurred = AlphaComposite(blurred, texture(secondaryTexture, vUv + vec2(0.0, texel.y)), quarterAlpha);
    blurred = AlphaComposite(blurred, texture(secondaryTexture, vUv - vec2(texel.x, 0.0)), quarterAlpha);
    blurred = AlphaComposite(blurred, texture(secondaryTexture, vUv - vec2(0.0, texel.y)), quarterAlpha);
    return AlphaComposite(blurred, primary, controls.y);
}

vec3 Tap(vec2 offset)
{
    return max(texture(primaryTexture, vUv + offset * sourceTexel.xy).rgb, vec3(0.0));
}

float KarisWeight(vec3 color)
{
    return 1.0 / (1.0 + dot(color, vec3(0.2126, 0.7152, 0.0722)));
}

// 13-tap box downsample; the first bloom level weights each 2x2 group by its
// inverse luma so isolated overbright texels cannot flicker.
vec3 Downsample(bool karis)
{
    vec3 a = Tap(vec2(-2, -2)), b = Tap(vec2(0, -2)), c = Tap(vec2(2, -2));
    vec3 d = Tap(vec2(-1, -1)), e = Tap(vec2(1, -1));
    vec3 f = Tap(vec2(-2, 0)), g = Tap(vec2(0, 0)), h = Tap(vec2(2, 0));
    vec3 i = Tap(vec2(-1, 1)), j = Tap(vec2(1, 1));
    vec3 k = Tap(vec2(-2, 2)), l = Tap(vec2(0, 2)), m = Tap(vec2(2, 2));
    vec3 groups[5] = vec3[5]((d + e + i + j) * 0.25, (a + b + f + g) * 0.25, (b + c + g + h) * 0.25,
        (f + g + k + l) * 0.25, (g + h + l + m) * 0.25);
    const float weights[5] = float[5](0.5, 0.125, 0.125, 0.125, 0.125);
    vec3 result = vec3(0.0);
    float total = 0.0;
    for(int index = 0; index < 5; ++index)
    {
        float weight = weights[index] * (karis ? KarisWeight(groups[index]) : 1.0);
        result += groups[index] * weight;
        total += weight;
    }
    return result / total;
}

vec3 Prefilter(vec3 color)
{
    float peak = max(color.r, max(color.g, color.b));
    float knee = max(bloomParameters.y, 0.00001);
    float soft = clamp(peak - bloomParameters.x + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee);
    return color * (max(soft, peak - bloomParameters.x) / max(peak, 0.00001));
}

vec3 Upsample()
{
    vec3 result = Tap(vec2(0, 0)) * 4.0;
    result += (Tap(vec2(-1, 0)) + Tap(vec2(1, 0)) + Tap(vec2(0, -1)) + Tap(vec2(0, 1))) * 2.0;
    result += Tap(vec2(-1, -1)) + Tap(vec2(1, -1)) + Tap(vec2(-1, 1)) + Tap(vec2(1, 1));
    return result / 16.0;
}

// Centre-weighted log luminance of the linear scene: red the weight times the
// mean log of a 4x4 block (four bilinear taps), green the weight, a Gaussian of
// kMeterCentreSigma image heights around the centre. xy of sourceTexel is the
// source texel, zw the destination texel.
vec2 LogLuminance()
{
    vec2 offset = sourceTexel.zw * 0.25;
    float total = 0.0;
    for(int y = -1; y <= 1; y += 2)
        for(int x = -1; x <= 1; x += 2)
            total += log(max(dot(max(texture(primaryTexture, vUv + vec2(x, y) * offset).rgb, vec3(0.0)),
                vec3(0.2126, 0.7152, 0.0722)), 0.0001));
    vec2 d = (vUv - 0.5) * vec2(sourceTexel.y / sourceTexel.x, 1.0);
    float weight = exp(-dot(d, d) / (2.0 * 0.35 * 0.35));
    return vec2(total * 0.25 * weight, weight);
}

vec2 AverageQuarter()
{
    vec2 offset = sourceTexel.zw * 0.25;
    vec2 total = vec2(0.0);
    for(int y = -1; y <= 1; y += 2)
        for(int x = -1; x <= 1; x += 2)
            total += texture(primaryTexture, vUv + vec2(x, y) * offset).rg;
    return total * 0.25;
}

// One texel per bin (x) and row (y) of the log-luminance level: the weight of
// that row's texels falling in the bin; the destination's width is the number
// of bins. Mirrors AdaptationHistogramBin.
float HistogramBin()
{
    ivec2 cell = ivec2(gl_FragCoord.xy);
    int bins = int(1.0 / sourceTexel.z + 0.5);
    float scale = float(bins) / (bloomParameters.w - bloomParameters.z);
    float weight = 0.0;
    for(int x = 0; x < textureSize(primaryTexture, 0).x; ++x)
    {
        vec2 texel = texelFetch(primaryTexture, ivec2(x, cell.y), 0).rg;
        float level = texel.r / max(texel.g, 1e-20);
        int index = clamp(int(floor((level - bloomParameters.z) * scale)), 0, bins - 1);
        weight += index == cell.x ? texel.g : 0.0;
    }
    return weight;
}

// The level's histogram: the rows' histograms summed per bin.
float HistogramColumn()
{
    int bin = int(gl_FragCoord.x);
    float weight = 0.0;
    for(int y = 0; y < textureSize(primaryTexture, 0).y; ++y)
        weight += texelFetch(primaryTexture, ivec2(bin, y), 0).r;
    return weight;
}

// Mirrors TrimmedMeanLog in render/shared/HdrComposition.h: the mean of the
// histogram's bin centres over the weight between the low and high percentiles.
float HistogramMeanLog()
{
    int bins = textureSize(primaryTexture, 0).x;
    float total = 0.0;
    for(int bin = 0; bin < bins; ++bin)
        total += texelFetch(primaryTexture, ivec2(bin, 0), 0).r;
    float first = adaptParameters.z * total, last = adaptParameters.w * total;
    float width = (bloomParameters.w - bloomParameters.z) / float(bins);
    float cumulative = 0.0, sum = 0.0, kept = 0.0;
    for(int bin = 0; bin < bins; ++bin)
    {
        float weight = texelFetch(primaryTexture, ivec2(bin, 0), 0).r;
        float take = clamp(cumulative + weight, first, last) - clamp(cumulative, first, last);
        sum += take * (bloomParameters.z + (float(bin) + 0.5) * width);
        kept += take;
        cumulative += weight;
    }
    return kept > 0.0 ? sum / kept : 0.0;
}

// Mirrors Photometry::CompensationStops (presentation/environment/PhotometricDaylight.h).
float CompensationStops(float ev100)
{
    return 0.5 - 1.9 * (1.0 - exp(-max(15.0 - ev100, 0.0) / 6.0));
}

// Mirrors AdvanceAutoExposure in render/shared/HdrComposition.h: the adapted
// EV100, the incident reading it followed and the scene's multiplier.
vec4 AdaptExposure()
{
    float meanLog = texelFetch(primaryTexture, ivec2(0, 0), 0).r;
    vec4 previous = texelFetch(secondaryTexture, ivec2(0, 0), 0);
    float incident = adaptParameters.z;
    float reflected = meanLog / log(2.0) - sceneExposureLog2 + log2(100.0 / 12.5);
    float target = clamp(mix(reflected, incident, adaptParameters.w), -4.0, 17.0);
    bool snap = adaptParameters.y > 0.5 || previous.a < 0.5;
    float prior = snap ? target : previous.r + (incident - previous.g);
    float tau = target > prior ? 0.6 : 2.2;
    float share = snap ? 1.0 : 1.0 - exp(-clamp(adaptParameters.x, 0.0, 0.5) / tau);
    float ev = prior + (target - prior) * share;
    return vec4(ev, incident, exp2(CompensationStops(ev) - CompensationStops(incident) + incident - ev), 1.0);
}

// The automatic exposure's multiplier (AdaptExposure), one without it.
float AdaptationExposure()
{
    return adaptParameters.w > 0.5 ? texelFetch(adaptationTexture, ivec2(0, 0), 0).b : 1.0;
}

// Mirrors AgxToneMap in render/shared/HdrComposition.h (AgX, Sobotka; the
// minimal fit of Wrensch). Linear output.
vec3 AgxToneMap(vec3 color)
{
    const mat3 inset = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
        0.0784335999999992, 0.878468636469772, 0.0784336,
        0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const mat3 outset = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
        -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
        -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float minimumEv = -12.47393, maximumEv = 4.026069;
    vec3 x = (clamp(log2(max(inset * color, vec3(1e-10))), minimumEv, maximumEv) - minimumEv) /
        (maximumEv - minimumEv);
    vec3 x2 = x * x, x4 = x2 * x2;
    vec3 encoded = 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
    return pow(saturate(outset * encoded), vec3(2.2));
}

// Mirrors MesopicColor in render/shared/HdrComposition.h.
vec3 MesopicVision(vec3 c)
{
    float x = dot(c, vec3(0.4124, 0.3576, 0.1805));
    float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float z = dot(c, vec3(0.0193, 0.1192, 0.9505));
    float scotopic = max(y * (1.33 * (1.0 + (y + z) / max(x, 1e-6)) - 1.68), 0.0) / 2.5731;
    float rods = 0.04 / (0.04 + max(y, 0.0) * mesopicParameters.w);
    return mix(c, mesopicParameters.xyz * scotopic, rods);
}

// Mirrors ToneMapColor in render/shared/HdrComposition.h: exposure, then the
// Khronos PBR Neutral operator or AgX. Colours below 0.76 keep their value (minus the
// optional toe that removes the 4% dielectric reflection a lit material adds);
// above it the largest channel rolls off toward one along the hue and bright
// colours desaturate toward white.
vec3 ToneMap(vec3 color)
{
    color = max(color * toneParameters.x * AdaptationExposure(), vec3(0.0));
    if(outputParameters.x > 0.5)
        return AgxToneMap(color);
    if(toneParameters.y > 0.5)
    {
        float x = min(color.r, min(color.g, color.b));
        color -= x < 0.08 ? x - 6.25 * x * x : 0.04;
    }
    const float startCompression = 0.8 - 0.04;
    float peak = max(color.r, max(color.g, color.b));
    if(peak < startCompression)
        return color;
    const float d = 1.0 - startCompression;
    float newPeak = 1.0 - d * d / (peak + d - startCompression);
    color *= newPeak / peak;
    float g = 1.0 - 1.0 / (0.15 * (peak - newPeak) + 1.0);
    return mix(color, vec3(newPeak), g);
}

// Trilinear lookup at texel centres of the display-referred grading table.
vec3 Grade(vec3 display)
{
    if(gradeParameters.x <= 0.0) return display;
    float size = gradeParameters.y;
    vec3 graded = textureLod(gradingTable, saturate(display) * ((size - 1.0) / size) + 0.5 / size, 0.0).rgb;
    return mix(display, graded, gradeParameters.x);
}

// Contrast-adaptive sharpening (AMD FidelityFX CAS) of a temporally resolved
// scene, in a bounded range so that highlights do not dominate the weights.
vec3 Bounded(vec3 c) { return c / (1.0 + c); }
vec4 Sharpen(vec4 center)
{
    vec2 texel = sourceTexel.xy;
    vec3 c = Bounded(max(center.rgb, vec3(0.0)));
    vec3 n = Bounded(max(texture(primaryTexture, vUv - vec2(0.0, texel.y)).rgb, vec3(0.0)));
    vec3 s = Bounded(max(texture(primaryTexture, vUv + vec2(0.0, texel.y)).rgb, vec3(0.0)));
    vec3 w = Bounded(max(texture(primaryTexture, vUv - vec2(texel.x, 0.0)).rgb, vec3(0.0)));
    vec3 e = Bounded(max(texture(primaryTexture, vUv + vec2(texel.x, 0.0)).rgb, vec3(0.0)));
    vec3 lower = min(c, min(min(n, s), min(w, e)));
    vec3 upper = max(c, max(max(n, s), max(w, e)));
    vec3 amplitude = sqrt(saturate(min(lower, 1.0 - upper) / max(upper, vec3(1e-5))));
    vec3 weight = -amplitude * mix(0.125, 0.2, gradeParameters.z);
    vec3 sharpened = saturate((c + (n + s + w + e) * weight) / (1.0 + 4.0 * weight));
    return vec4(sharpened / max(1.0 - sharpened, vec3(1e-4)), center.a);
}

void main()
{
    if(passMode == 3)
    {
        // The threshold's highlights and the lens's scatter of all light.
        vec3 level = Downsample(true);
        fragmentColor = vec4(Prefilter(level) + level * outputParameters.w, 1.0);
        return;
    }
    if(passMode == 4) { fragmentColor = vec4(Downsample(false), 1.0); return; }
    if(passMode == 5) { fragmentColor = vec4(Upsample(), 1.0); return; }
    if(passMode == 7) { fragmentColor = vec4(LogLuminance(), 0.0, 1.0); return; }
    if(passMode == 8) { fragmentColor = vec4(AverageQuarter(), 0.0, 1.0); return; }
    if(passMode == 10) { fragmentColor = vec4(HistogramBin(), 0.0, 0.0, 1.0); return; }
    if(passMode == 13) { fragmentColor = vec4(HistogramColumn(), 0.0, 0.0, 1.0); return; }
    if(passMode == 11) { fragmentColor = vec4(HistogramMeanLog(), 0.0, 0.0, 1.0); return; }
    if(passMode == 12)
    {
        // Pixels of the final scene (primary) that differ from the captured world
        // layer (secondary) were drawn after it; untouched pixels resolve to
        // exactly the layer.
        ivec2 pixel = ivec2(gl_FragCoord.xy);
        vec4 scene = texelFetch(primaryTexture, pixel, 0);
        fragmentColor = any(notEqual(scene, texelFetch(secondaryTexture, pixel, 0))) ? vec4(scene.rgb, 1.0) :
            vec4(0.0);
        return;
    }
    if(passMode == 9) { fragmentColor = AdaptExposure(); return; }
    vec4 primary = texture(primaryTexture, vUv);
    if(passMode == 1)
    {
        fragmentColor = AlphaComposite(texture(secondaryTexture, vUv), primary, controls.x);
        return;
    }
    if(passMode == 6)
    {
        // Overlays show as drawn, like the HUD drawn after the composition.
        if(gradeParameters.w > 0.5)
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
        if(gradeParameters.z > 0.0) primary = Sharpen(primary);
        // Lateral chromatic aberration: red images slightly larger and blue
        // slightly smaller toward the corners.
        vec2 fromCentre = vUv - 0.5;
        float radius2 = dot(fromCentre, fromCentre) * 2.0;
        if(lensParameters.y > 0.0)
        {
            float shift = lensParameters.y * radius2;
            primary.r = max(texture(primaryTexture, 0.5 + fromCentre * (1.0 + shift)).r, 0.0);
            primary.b = max(texture(primaryTexture, 0.5 + fromCentre * (1.0 - shift)).b, 0.0);
        }
        vec4 basis = toneParameters.w > 0.5 ? BrightContrast(primary) : primary;
        vec3 bloom = toneParameters.z > 0.0 ? texture(bloomTexture, vUv).rgb * toneParameters.z : vec3(0.0);
        // The scattered share leaves the scene and returns through the bloom.
        vec3 light = basis.rgb * (1.0 - outputParameters.z) + bloom;
        if(mesopicParameters.w > 0.0)
            light = MesopicVision(light);
        // Natural vignetting: cos^4 of the field angle, a corner seen at about
        // 27 degrees.
        if(lensParameters.x > 0.0)
        {
            float slope = 1.0 + radius2 * 0.25;
            light *= 1.0 - lensParameters.x * (1.0 - 1.0 / (slope * slope));
        }
        vec3 display = Grade(LinearToSrgb(ToneMap(light)));
        // Film grain, strongest in the mid tones.
        if(lensParameters.z > 0.0)
        {
            vec2 cell = gl_FragCoord.xy + lensParameters.w * vec2(37.0, 17.0);
            float grain = fract(52.9829189 * fract(dot(cell, vec2(0.06711056, 0.00583715)))) * 2.0 - 1.0;
            float tone = dot(display, vec3(0.2126, 0.7152, 0.0722));
            display += grain * lensParameters.z / 255.0 * 4.0 * tone * (1.0 - tone);
        }
        // Triangular dither of the 8-bit output from two interleaved gradient
        // noises, fixed per pixel.
        vec2 pixel = gl_FragCoord.xy;
        float noise = fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) +
            fract(52.9829189 * fract(dot(pixel + vec2(47.0, 17.0), vec2(0.06711056, 0.00583715)))) - 1.0;
        display += noise * outputParameters.y / 255.0;
        fragmentColor = vec4(display, lumaAlpha > 0.5 ? dot(saturate(display), vec3(0.299, 0.587, 0.114)) : basis.a);
        return;
    }
    fragmentColor = primary;
}
