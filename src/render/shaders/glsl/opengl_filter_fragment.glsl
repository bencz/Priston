#version 330 core
out vec4 fragmentColor;
uniform sampler2D primaryTexture;
uniform sampler2D secondaryTexture;
uniform sampler2D bloomTexture;
uniform sampler2D adaptationTexture;
// x motion alpha, y bright-contrast alpha, zw reciprocal scene size.
uniform vec4 controls;
uniform int passMode;
// xy texel size of the primary texture.
uniform vec4 sourceTexel;
// x exposure, y shoulder start, z bloom weight per level, w bright-contrast enabled.
uniform vec4 toneParameters;
// x threshold, y knee.
uniform vec4 bloomParameters;
// Eye adaptation: x short and y long blend per frame (1 resets), z minimum and
// w maximum exposure factor; w zero disables it.
uniform vec4 adaptParameters;
in vec2 uv;

vec4 alphaComposite(vec4 destination, vec4 source, float vertexAlpha)
{
    vec4 modulated = vec4(source.rgb, source.a * vertexAlpha);
    return modulated * modulated.a + destination * (1.0 - modulated.a);
}

vec4 brightContrast(vec4 primary)
{
    vec2 texel = controls.zw;
    const float quarterAlpha = 63.0 / 255.0;
    vec4 sampleColor = texture(secondaryTexture, uv + vec2(texel.x, 0.0));
    vec4 blurred = vec4(sampleColor.rgb, sampleColor.a * quarterAlpha);
    blurred = alphaComposite(blurred, texture(secondaryTexture, uv + vec2(0.0, texel.y)), quarterAlpha);
    blurred = alphaComposite(blurred, texture(secondaryTexture, uv - vec2(texel.x, 0.0)), quarterAlpha);
    blurred = alphaComposite(blurred, texture(secondaryTexture, uv - vec2(0.0, texel.y)), quarterAlpha);
    return alphaComposite(blurred, primary, controls.y);
}

vec3 tap(vec2 offset)
{
    return max(texture(primaryTexture, uv + offset * sourceTexel.xy).rgb, vec3(0.0));
}

float karisWeight(vec3 color)
{
    return 1.0 / (1.0 + dot(color, vec3(0.2126, 0.7152, 0.0722)));
}

// 13-tap box downsample; the first bloom level weights each 2x2 group by its
// inverse luma so isolated overbright texels cannot flicker.
vec3 downsample(bool karis)
{
    vec3 a = tap(vec2(-2, -2)), b = tap(vec2(0, -2)), c = tap(vec2(2, -2));
    vec3 d = tap(vec2(-1, -1)), e = tap(vec2(1, -1));
    vec3 f = tap(vec2(-2, 0)), g = tap(vec2(0, 0)), h = tap(vec2(2, 0));
    vec3 i = tap(vec2(-1, 1)), j = tap(vec2(1, 1));
    vec3 k = tap(vec2(-2, 2)), l = tap(vec2(0, 2)), m = tap(vec2(2, 2));
    vec3 groups[5] = vec3[5]((d + e + i + j) * 0.25, (a + b + f + g) * 0.25, (b + c + g + h) * 0.25,
        (f + g + k + l) * 0.25, (g + h + l + m) * 0.25);
    float weights[5] = float[5](0.5, 0.125, 0.125, 0.125, 0.125);
    vec3 result = vec3(0.0);
    float total = 0.0;
    for(int index = 0; index < 5; ++index)
    {
        float weight = weights[index] * (karis ? karisWeight(groups[index]) : 1.0);
        result += groups[index] * weight;
        total += weight;
    }
    return result / total;
}

vec3 prefilter(vec3 color)
{
    float peak = max(color.r, max(color.g, color.b));
    float knee = max(bloomParameters.y, 0.00001);
    float soft = clamp(peak - bloomParameters.x + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee);
    return color * (max(soft, peak - bloomParameters.x) / max(peak, 0.00001));
}

vec3 upsample()
{
    vec3 result = tap(vec2(0, 0)) * 4.0;
    result += (tap(vec2(-1, 0)) + tap(vec2(1, 0)) + tap(vec2(0, -1)) + tap(vec2(0, 1))) * 2.0;
    result += tap(vec2(-1, -1)) + tap(vec2(1, -1)) + tap(vec2(-1, 1)) + tap(vec2(1, 1));
    return result / 16.0;
}

// Mean log luminance of the display-encoded scene; xy of sourceTexel is the
// source texel, zw the destination texel. Four bilinear taps average a 4x4 block.
float logLuminance()
{
    vec2 offset = sourceTexel.zw * 0.25;
    float total = 0.0;
    for(int y = -1; y <= 1; y += 2)
        for(int x = -1; x <= 1; x += 2)
            total += log(max(dot(max(texture(primaryTexture, uv + vec2(x, y) * offset).rgb, vec3(0.0)),
                vec3(0.2126, 0.7152, 0.0722)), 0.0001));
    return total * 0.25;
}

float averageQuarter()
{
    vec2 offset = sourceTexel.zw * 0.25;
    float total = 0.0;
    for(int y = -1; y <= 1; y += 2)
        for(int x = -1; x <= 1; x += 2)
            total += texture(primaryTexture, uv + vec2(x, y) * offset).r;
    return total * 0.25;
}

// Mirrors EyeAdaptationExposure in render/shared/HdrComposition.h.
float adaptationExposure()
{
    if(adaptParameters.w <= 0.0) return 1.0;
    vec2 adapted = texelFetch(adaptationTexture, ivec2(0, 0), 0).rg;
    return clamp(exp(adapted.y - adapted.x), adaptParameters.z, adaptParameters.w);
}

// Mirrors ToneMapColor in render/shared/HdrComposition.h.
vec3 toneMap(vec3 color)
{
    color = max(color * toneParameters.x * adaptationExposure(), vec3(0.0));
    float peak = max(color.r, max(color.g, color.b));
    float start = clamp(toneParameters.y, 0.0, 1.0);
    if(peak <= start)
        return color;
    if(start >= 1.0)
        return min(color, vec3(1.0));
    float range = 1.0 - start;
    float excess = peak - start;
    float compressed = range > 0.0 ? start + range * excess / (excess + range) : 1.0;
    float blend = 1.0 - 1.0 / (0.15 * (peak - compressed) + 1.0);
    return mix(color * (compressed / peak), vec3(compressed), blend);
}

void main()
{
    if(passMode == 3)
    {
        fragmentColor = vec4(prefilter(downsample(true)), 1.0);
        return;
    }
    if(passMode == 4)
    {
        fragmentColor = vec4(downsample(false), 1.0);
        return;
    }
    if(passMode == 5)
    {
        fragmentColor = vec4(upsample(), 1.0);
        return;
    }
    if(passMode == 7)
    {
        fragmentColor = vec4(logLuminance(), 0.0, 0.0, 1.0);
        return;
    }
    if(passMode == 8)
    {
        fragmentColor = vec4(averageQuarter(), 0.0, 0.0, 1.0);
        return;
    }
    if(passMode == 9)
    {
        float current = texelFetch(primaryTexture, ivec2(0, 0), 0).r;
        vec2 previous = texelFetch(secondaryTexture, ivec2(0, 0), 0).rg;
        fragmentColor = vec4(mix(previous.x, current, adaptParameters.x), mix(previous.y, current, adaptParameters.y), 0.0, 1.0);
        return;
    }
    vec4 primary = texture(primaryTexture, uv);
    if(passMode == 1)
    {
        fragmentColor = alphaComposite(texture(secondaryTexture, uv), primary, controls.x);
        return;
    }
    if(passMode == 6)
    {
        vec4 basis = toneParameters.w > 0.5 ? brightContrast(primary) : primary;
        vec3 bloom = toneParameters.z > 0.0 ? texture(bloomTexture, uv).rgb * toneParameters.z : vec3(0.0);
        fragmentColor = vec4(toneMap(basis.rgb + bloom), basis.a);
        return;
    }
    fragmentColor = primary;
}
