// Filtered half-resolution ambient occlusion and contact shadow of the camera's
// opaque depth (ambient_occlusion.frag): x ambient visibility, y sun
// visibility, z camera distance of the evaluated surface.
layout(binding = 16) uniform sampler2D uSceneOcclusion;

// Bilateral upsample: the four nearest texels, weighted by how well their
// surface distance matches this fragment's. A fragment no texel describes (a
// surface absent from the camera depth) stays unoccluded.
vec2 SceneOcclusion()
{
    if(uAmbientOcclusion.x < 0.5)
        return vec2(1.0);
    float distance = length(vShadowReceiverPosition + ReceiverOrigin() - uCameraPosition.xyz);
    float tolerance = uAmbientOcclusion.w * distance;
    ivec2 last = textureSize(uSceneOcclusion, 0) - 1;
    vec2 coordinate = gl_FragCoord.xy * 0.5 - 0.5;
    ivec2 base = ivec2(floor(coordinate));
    vec2 f = coordinate - vec2(base);
    vec2 sum = vec2(0.0);
    float total = 0.0;
    for(int i = 0; i < 4; ++i)
    {
        ivec2 offset = ivec2(i & 1, i >> 1);
        vec4 tap = texelFetch(uSceneOcclusion, clamp(base + offset, ivec2(0), last), 0);
        float bilinear = (offset.x == 1 ? f.x : 1.0 - f.x) * (offset.y == 1 ? f.y : 1.0 - f.y);
        float weight = (bilinear + 0.001) * saturate(1.0 - abs(tap.z - distance) / tolerance);
        sum += tap.xy * weight;
        total += weight;
    }
    vec2 occlusion = total > 0.0001 ? sum / total : vec2(1.0);
    return mix(vec2(1.0), occlusion, uAmbientOcclusion.yz);
}
vec2 gSceneOcclusion = vec2(1.0);

// Occlusion of display-referred light: the visibility applied in linear light.
float DisplayOcclusion(float visibility)
{
    return LinearToSrgb(vec3(visibility)).x;
}
