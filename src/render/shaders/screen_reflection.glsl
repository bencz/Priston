// Screen-space reflections of physically based materials: the reflected ray is
// marched through this frame's camera depth and, on a hit, the previous
// frame's temporally resolved scene is read where that point was (a forward
// renderer's substitute for the current frame, as in Doom 2016). Both are read
// without samplers: Direct3D 11 has none past s15.
layout(binding = 17) uniform sampler2D uPreviousScene;
layout(binding = 18) uniform sampler2D uCameraDepth;

const int kReflectionSteps = 24;

// Distance along the camera axis of a depth texel (or a ray's clip position).
float ReflectionDepth(float depth)
{
    return uScreenDepth.z > 0.5 ? uScreenDepth.y / min(depth - uScreenDepth.x, -1e-7) : depth;
}
float ReflectionClipDepth(vec4 clip)
{
    return uScreenDepth.z > 0.5 ? clip.w : clip.z / clip.w;
}
float ReflectionBehind(vec3 point, out vec2 uv)
{
    vec4 clip = uWorldViewProjection * vec4(point, 1.0);
    uv = NdcToTargetUv(clip.xy / max(clip.w, 1e-6));
    ivec2 size = textureSize(uCameraDepth, 0);
    ivec2 texel = clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1);
    return clip.w > 0.0 ? ReflectionClipDepth(clip) - ReflectionDepth(texelFetch(uCameraDepth, texel, 0).r) : -1e6;
}
vec3 PreviousScene(vec2 uv)
{
    ivec2 size = textureSize(uPreviousScene, 0);
    vec2 position = uv * vec2(size) - 0.5;
    ivec2 base = ivec2(floor(position));
    vec2 f = position - vec2(base);
    ivec2 last = size - 1;
    vec3 a = texelFetch(uPreviousScene, clamp(base, ivec2(0), last), 0).rgb;
    vec3 b = texelFetch(uPreviousScene, clamp(base + ivec2(1, 0), ivec2(0), last), 0).rgb;
    vec3 c = texelFetch(uPreviousScene, clamp(base + ivec2(0, 1), ivec2(0), last), 0).rgb;
    vec3 d = texelFetch(uPreviousScene, clamp(base + ivec2(1, 1), ivec2(0), last), 0).rgb;
    return max(mix(mix(a, b, f.x), mix(c, d, f.x), f.y), vec3(0.0));
}
float ScreenEdgeFade(vec2 uv)
{
    vec2 edge = min(uv, 1.0 - uv);
    return saturate(min(edge.x, edge.y) * 20.0);
}

// Reflected radiance (rgb) and its confidence (a); zero where the screen does
// not hold the reflected surface.
vec4 ScreenReflection(vec3 position, vec3 n, vec3 v, float roughness)
{
    if(uScreenReflection.x <= 0.0 || roughness >= uScreenReflection.w)
        return vec4(0.0);
    vec3 r = reflect(-v, n);
    // Rays toward the camera reach surfaces the camera depth cannot see.
    float facing = saturate((0.7 - dot(r, v)) * 2.0);
    float rough = saturate((uScreenReflection.w - roughness) / (0.4 * uScreenReflection.w));
    if(facing * rough <= 0.0)
        return vec4(0.0);
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy + uScreenDepth.w * 5.588238, vec2(0.06711056, 0.00583715))));
    float maxDistance = uScreenReflection.y;
    vec3 origin = position + n * 0.05;
    float before = 0.0, after = -1.0;
    vec2 uv;
    for(int i = 0; i < kReflectionSteps; ++i)
    {
        float s = (float(i) + noise) / float(kReflectionSteps);
        float t = maxDistance * s * s + 0.25;
        float behind = ReflectionBehind(origin + r * t, uv);
        if(any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))) || behind < -1e5)
            break;
        // The ray crossed a surface between two steps when it went behind it by
        // less than the surface's thickness plus that step.
        if(behind > 0.0 && behind < uScreenReflection.z + (t - before))
        {
            after = t;
            break;
        }
        before = t;
    }
    if(after < 0.0)
        return vec4(0.0);
    for(int i = 0; i < 4; ++i)
    {
        float middle = 0.5 * (before + after);
        if(ReflectionBehind(origin + r * middle, uv) > 0.0) after = middle;
        else before = middle;
    }
    vec3 hit = origin + r * after;
    ReflectionBehind(hit, uv);
    vec4 previous = uPreviousViewProjection * vec4(hit, 1.0);
    if(previous.w <= 0.0)
        return vec4(0.0);
    vec2 previousUv = NdcToTargetUv(previous.xy / previous.w);
    float confidence = facing * rough * ScreenEdgeFade(uv) * ScreenEdgeFade(previousUv) *
        (1.0 - smoothstep(0.6, 1.0, after / maxDistance)) * uScreenReflection.x;
    return confidence > 0.0 ? vec4(PreviousScene(saturate(previousUv)), confidence) : vec4(0.0);
}
