// The clouds' hemisphere image (render/shared/Atmosphere.h AtmosphereCloudsUv): u the azimuth (wrapping), v the square
// root of the elevation's share of a right angle (0 at the horizon), so the low sky the camera looks at holds most of
// the texels. rgb the light the clouds send toward the viewer, a the share of the sky behind they let through.
vec2 CloudImageUv(vec3 direction)
{
    float elevation = asin(clamp(direction.y, 0.0, 1.0));
    return vec2(atan(direction.x, direction.z) / (2.0 * 3.14159265359) + 0.5, sqrt(elevation / 1.57079632679));
}

vec3 CloudImageDirection(vec2 uv)
{
    float elevation = uv.y * uv.y * 1.57079632679;
    float azimuth = (uv.x - 0.5) * 2.0 * 3.14159265359;
    return vec3(sin(azimuth) * cos(elevation), sin(elevation), cos(azimuth) * cos(elevation));
}

// The image read through a Catmull-Rom spline (nine bilinear fetches): it passes through every texel, so the clouds
// keep their edges, and bends smoothly between them, so the magnified texels show no grid. The spline overshoots a
// little at sharp edges: the light stays non-negative and the transmittance in range.
vec4 CloudImageAt(sampler2D image, vec2 uv)
{
    vec2 size = vec2(textureSize(image, 0));
    vec2 position = uv * size - 0.5;
    vec2 cell = floor(position);
    vec2 f = position - cell;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 t0 = (cell - 0.5) / size;
    vec2 t3 = (cell + 2.5) / size;
    vec2 t12 = (cell + 0.5 + w2 / w12) / size;
    vec4 result = textureLod(image, vec2(t0.x, t0.y), 0.0) * w0.x * w0.y +
        textureLod(image, vec2(t12.x, t0.y), 0.0) * w12.x * w0.y +
        textureLod(image, vec2(t3.x, t0.y), 0.0) * w3.x * w0.y +
        textureLod(image, vec2(t0.x, t12.y), 0.0) * w0.x * w12.y +
        textureLod(image, vec2(t12.x, t12.y), 0.0) * w12.x * w12.y +
        textureLod(image, vec2(t3.x, t12.y), 0.0) * w3.x * w12.y +
        textureLod(image, vec2(t0.x, t3.y), 0.0) * w0.x * w3.y +
        textureLod(image, vec2(t12.x, t3.y), 0.0) * w12.x * w3.y +
        textureLod(image, vec2(t3.x, t3.y), 0.0) * w3.x * w3.y;
    return vec4(max(result.rgb, vec3(0.0)), clamp(result.a, 0.0, 1.0));
}

// The image as the sky shows it: the average of four bilinear reads half a texel around the direction on each axis.
// The march renews one texel of each 2x2 block a frame and the moved history softens a little each time, so the
// texel marched last stands out from its block; this read cancels that two-texel period at every sub-texel position,
// where the spline above sharpened it into a grain that grew as the clouds drifted.
vec4 CloudImageShown(sampler2D image, vec2 uv)
{
    vec2 offset = 0.5 / vec2(textureSize(image, 0));
    return 0.25 * (textureLod(image, uv + vec2(-offset.x, -offset.y), 0.0) +
        textureLod(image, uv + vec2(offset.x, -offset.y), 0.0) +
        textureLod(image, uv + vec2(-offset.x, offset.y), 0.0) +
        textureLod(image, uv + vec2(offset.x, offset.y), 0.0));
}
