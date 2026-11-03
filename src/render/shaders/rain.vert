#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "rain_interface.glsl"

layout(location = 0) out vec4 vColor;
layout(location = 1) out vec3 vWorld;
// Drop: side and along the streak; splash: the quad's corner and kind.
layout(location = 2) out vec3 vShape;
// Splash: its age (0..1).
layout(location = 3) out float vAge;

#ifdef PRISTON_RAIN_SPLASH
// A corner of a splash quad (RainSplashVertex): xyz its world position, w the splash's age; its corner (-1..1), kind
// (0 ring, 1 spray) and opacity.
layout(location = 0) in vec4 aPosition;
layout(location = 1) in vec4 aShape;

void main()
{
    gl_Position = uViewProjection * vec4(aPosition.xyz, 1.0);
    gl_Position.xy += uRainOutput.xy * gl_Position.w;
    vColor = vec4(1.0, 1.0, 1.0, aShape.w);
    vWorld = aPosition.xyz;
    vShape = aShape.xyz;
    vAge = aPosition.w;
}
#else
// A drop (RainDropVertex): its seed (x, z: place in the box, y: height phase, w: speed and brightness draw) and the
// corner of its streak (x: side, y: 0 head, 1 tail, z: layer 0 near, 1 far).
layout(location = 0) in vec4 aSeed;
layout(location = 1) in vec4 aCorner;

// The coordinate of a seeded column in a box of the given width around the centre, wrapping as the camera moves.
float Wrap(float seed, float centre, float width)
{
    return centre + (fract((seed - centre) / width + 0.5) - 0.5) * width;
}

void Hide()
{
    gl_Position = vec4(0.0, 0.0, -2.0, 1.0);
    vColor = vec4(0.0);
    vWorld = vec3(0.0);
    vShape = vec3(0.0);
    vAge = 0.0;
}

void main()
{
    float farLayer = aCorner.z;
    float width = mix(uBoxes.x, uBoxes.y, farLayer);
    // Each drop falls 0.8 to 1.2 times the rain's speed.
    vec3 velocity = uFall.xyz * mix(0.8, 1.2, fract(aSeed.w * 7.31));
    vec3 travelled = velocity * uVolume.w;
    vec3 head = vec3(Wrap(aSeed.x * width + travelled.x, uVolume.x, width),
        Wrap(aSeed.y * uBoxes.z + travelled.y, uVolume.y, uBoxes.z),
        Wrap(aSeed.z * width + travelled.z, uVolume.z, width));

    // Seen from the moving camera the streak runs along the drop's velocity less the camera's.
    vec3 tail = head - (velocity - uCameraVelocity.xyz) * uBoxes.w;
    vec4 headClip = uViewProjection * vec4(head, 1.0);
    vec4 tailClip = uViewProjection * vec4(tail, 1.0);
    if(headClip.w < 1.0 || tailClip.w < 1.0)
    {
        Hide();
        return;
    }
    vec2 headPixels = headClip.xy / headClip.w * uScreen.xy * 0.5;
    vec2 tailPixels = tailClip.xy / tailClip.w * uScreen.xy * 0.5;
    vec2 along = tailPixels - headPixels;
    float lengthPixels = length(along);
    vec2 direction = lengthPixels > 1e-3 ? along / lengthPixels : vec2(0.0, 1.0);
    vec2 across = vec2(-direction.y, direction.x);

    // A drop thinner than the least width is drawn at that width, fainter by the ratio.
    float thickness = uScreen.w * uCameraPosition.w / headClip.w;
    float pixels = max(thickness, uScreen.z);
    vec4 clip = aCorner.y < 0.5 ? headClip : tailClip;
    clip.xy += across * (aCorner.x * pixels * 0.5) / (uScreen.xy * 0.5) * clip.w;
    clip.xy += uRainOutput.xy * clip.w;

    // Faint at the box's sides and next to the eye; brighter drops by their draw.
    vec2 fromCentre = abs(vec2(head.x - uVolume.x, head.z - uVolume.z)) / (width * 0.5);
    float edge = clamp((1.0 - max(fromCentre.x, fromCentre.y)) * 5.0, 0.0, 1.0);
    float nearFade = clamp((distance(head, uCameraPosition.xyz) - 12.0) / 30.0, 0.0, 1.0);
    float brightness = mix(0.6, 1.0, fract(aSeed.w * 13.7)) * mix(1.0, 0.7, farLayer);

    gl_Position = clip;
    vColor = vec4(vec3(brightness), edge * nearFade * clamp(thickness / pixels + 0.08, 0.0, 1.0));
    vWorld = aCorner.y < 0.5 ? head : tail;
    vShape = vec3(aCorner.x, aCorner.y, 0.0);
    vAge = 0.0;
}
#endif
