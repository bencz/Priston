// The three blocks mirror the regions of StageShaderConstants
// (render/scene/RenderMesh.h) member for member: per draw, the batch's point
// lights and per view. The three receiver-origin scalars share the 16-byte
// slot that starts with uAlphaRef; a vec3 would start a new std140 slot.
layout(std140, binding = 0) uniform StageDraw
{
    vec4 uColorAdjustment;
    vec4 uFogColor;
    vec4 uColorClipParameters;
    float uAlphaRef;
    float uShadowReceiverOriginX;
    float uShadowReceiverOriginY;
    float uShadowReceiverOriginZ;
    vec4 uTextureStage[8];
    vec4 uShadowParameters;
    vec4 uPointShadowParameters;
    vec4 uEnvironmentAmbient;
    vec4 uEnvironmentToSun;
    // Screen-space occlusion: x one when this draw reads uSceneOcclusion, y
    // ambient occlusion and z contact shadow strength, w relative distance
    // tolerance of the upsample.
    vec4 uAmbientOcclusion;
    vec4 uActorOutlineOffset;
    vec4 uActorOutlineColor;
    // x UV0 for an equipment overlay, y the floor's light under an actor, z one
    // for an animated model, w one when the vertex light is computed.
    vec4 uActorMaterialParameters;
    vec4 uActorOrigin;
    vec4 uActorSkinLight;
    // Camera depth with motion: a skinned caster's previous origin.
    vec4 uPreviousActorOrigin;
    vec4 uMaterialBaseColor;
    vec4 uMaterialEmissiveRoughness;
    vec4 uMaterialParameters;
    vec4 uMaterialAlpha;
    vec4 uMaterialChannels;
    vec4 uMaterialHeight;
    // Physically based layers: x clearcoat, y its roughness, z its normal
    // map's scale, w sheen roughness.
    vec4 uMaterialCoat;
    // rgb sheen colour, w diffuse transmission.
    vec4 uMaterialSheen;
    // rgb diffuse transmission colour.
    vec4 uMaterialTransmission;
    // rgb subsurface scattering around the terminator.
    vec4 uMaterialSubsurface;
    // Stage plus eight times the channel of each layer map (clearcoat, its
    // roughness and normal, sheen colour and roughness, diffuse transmission
    // and its colour), -1 for none; [1].w the mask of the stages they take.
    vec4 uMaterialLayerStages[2];
    vec4 uLodParameters;
    // x classic displacement script, y light share a backlit cut-out leaf
    // transmits, zw render clock of this and the previous frame in seconds.
    vec4 uSurfaceMotion;
    // A backdrop drawn as the physical sky (binding 23): x one, or two for
    // painted distant scenery seen through the air, y classic light per
    // sky-view radiance, z unused, w the
    // scenery's share of the sky's colour.
    vec4 uAtmosphere;
};
layout(std140, binding = 38) uniform StageLights
{
    vec4 uPointLightPositionRange[8];
    vec4 uPointLightColor[8];
    // Per selected point light: x one for photometric falloff, y radius of the
    // emitting sphere in world units.
    vec4 uPointLightShape[8];
    vec4 uPointLightParameters;
    vec4 uPointLightShadowSlots[2];
    // Per selected point light: its colour as photometric receivers take it (Photometry::PointLightLevel).
    vec4 uPointLightLevel[8];
};
layout(std140, binding = 37) uniform StageView
{
    mat4 uWorldViewProjection;
    // Camera depth with motion and reflections: the previous frame's camera.
    mat4 uPreviousViewProjection;
    mat4 uLightViewProjection[3];
    vec4 uFogParameters;
    vec4 uColorClipTarget;
    vec4 uCameraPosition;
    vec4 uEnvironmentSunlight;
    // Outdoor receivers: x a stage lamp's radiance per level^1.4 at
    // kLampReferenceDistance, y an effect light's; rgb of uEnvironmentColorBase
    // the environment's share of uColorAdjustment (night offset, sky tint).
    vec4 uPhotometricLight;
    vec4 uEnvironmentColorBase;
    vec4 uShadowCascadeCoverage;
    vec4 uShadowCascadeTexel;
    // Sun shadow sampling: x longest traced shadow ray in world units
    // (StageFragmentRayQuery), y one for the cascades' 5x5 tent filter (zero:
    // the 3x3 tent).
    vec4 uRayTracing;
    vec4 uPointShadowPositionRange[4];
    vec4 uPointShadowStrength;
    // x one when the environment probe is valid, y its highest specular mip, z
    // the developer buffer view (RenderDebugView).
    vec4 uEnvironmentProbe;
    // Local reflection probe: xyz capture position, w one when valid; the
    // parallax box's minimum (w highest specular mip) and maximum corners.
    vec4 uLocalProbeCenter;
    vec4 uLocalProbeMin;
    vec4 uLocalProbeMax;
    vec4 uLightClusterParameters;
    // x: one when the target is the linear high-dynamic-range scene; zero when
    // the draw writes display-encoded color directly. y: texture level-of-detail
    // bias (log2). zw: temporal jitter in normalized device coordinates (world
    // draws only).
    vec4 uOutputParameters;
    // Screen-space reflections: x strength (zero disables), y longest ray and z
    // thickness in world units, w roughness where they end.
    vec4 uScreenReflection;
    // View depth of the camera depth: w = y / (z - x) when z is one, otherwise
    // the depth itself; w noise phase.
    vec4 uScreenDepth;
    // x one when the screen-space indirect light (binding 22) serves this draw.
    vec4 uIndirectLight;
    // xyz unit direction toward the sun along its true arc.
    vec4 uAtmosphereSun;
    // rgb the sun's light at the viewer through the air (sky-view units).
    vec4 uAtmosphereSunColor;
    // The physical sky's moon: xyz unit direction, w radiance of its lit disc.
    vec4 uAtmosphereMoon;
    // x cosine of the moon's angular radius, y the stars' brightness, z the
    // starry sky's turn (radians), w the aurora's brightness.
    vec4 uAtmosphereNight;
    // The clouds' shadow (binding 26): x the map's extent (zero: none) and yz
    // its centre in world units, w the shadow's strength.
    vec4 uCloudShadow;
    // x the rainbow (0..1), y how far the cloud deck closes the low sky, z the
    // grey of an overcast sky without drawn clouds, w the cirrus cover.
    vec4 uAtmosphereEffects;
    // rgb the air's optical depth straight up, w the morning mist veiling the sun.
    vec4 uAtmosphereAir;
    // xy the cirrus's drift (km, wrapping every kCirrusTile), z the sky's clock
    // (seconds, wrapping every kSkyClockPeriod), w one while the clouds' image
    // holds clouds.
    vec4 uAtmosphereDrift;
    // A lightning strike lighting the clouds from inside: xyz the unit direction
    // of its glow, w its radiance (sky-view units, zero: none).
    vec4 uAtmosphereFlash;
};

// A thin two-sided cut-out (uSurfaceMotion.y, its transmission, above zero:
// leaves, grass, cloth) stands for a volume of foliage. A light reaches it by
// the card's orientation to that light, whichever face the camera sees, so a
// card swaying through edge-on to the camera never flips between lit and
// unlit; kThinSheetWrap of the light still reaches a card edge-on to it.
const float kThinSheetWrap = 0.5;
bool ThinSheet()
{
    return uSurfaceMotion.y > 0.0;
}
float ThinSheetIncidence(vec3 normal, vec3 toLight)
{
    return mix(abs(dot(normal, toLight)), 1.0, kThinSheetWrap);
}

// Classic displacement scripts (MaterialDescriptor.h). Wind sways the whole
// material along its axis, as the original renderer did, with a slow sway, a
// faster one and a flutter across the canopy; the phase travels across the
// world, so neighbouring trees do not move in lockstep. Water wobbles each
// vertex horizontally by up to 16 units exactly as the original did
// (x += 16 sin(2 pi (x / 4 + t / 8.192 s)), and z alike). time wraps every
// 65.536 s; every frequency completes whole cycles in that period. Mirrors
// MaterialDisplacementReach.
vec3 SurfaceDisplacement(vec3 position, float time)
{
    int script = int(uSurfaceMotion.x + 0.5);
    if(script == 0)
        return vec3(0.0);
    const float tau = 6.28318530718;
    if(script == 0x200)
    {
        vec2 phase = fract(position.xz * 0.25 + time / 8.192) * tau;
        return vec3(sin(phase.x), 0.0, sin(phase.y)) * 16.0;
    }
    float amplitude = script == 0x40 || script == 0x100 ? 4.0 : 1.0;
    float travel = dot(position.xz, vec2(1.0, 0.7)) / 1200.0;
    float sway = 0.75 * sin(tau * (time * (24.0 / 65.536) - travel)) +
        0.25 * sin(tau * (time * (61.0 / 65.536) - 2.3 * travel));
    float flutter = 0.15 * sin(tau * (time * (157.0 / 65.536) + dot(position, vec3(1.0 / 37.0, 1.0 / 53.0, 1.0 / 41.0))));
    float shift = amplitude * (sway + flutter);
    return script == 0x80 || script == 0x100 ? vec3(shift, 0.0, 0.0) : vec3(0.0, 0.0, shift);
}

// Classic lamps: 1 - d^2/r^2. Photometric lamps (color in byte light times
// squared world units): the inverse square of distance, never closer than the
// emitting sphere or one unit, windowed to the range (Karis 2013). Mirrors
// PointLightAttenuation (render/shared/PointLightFalloff.h).
float PointLightAttenuation(vec3 offset, float inverseRangeSquared, vec2 shape)
{
    float distanceSquared = dot(offset, offset);
    if(shape.x < 0.5)
        return max(1.0 - distanceSquared * inverseRangeSquared, 0.0);
    float ratio = distanceSquared * inverseRangeSquared;
    float window = saturate(1.0 - ratio * ratio);
    return window * window / max(distanceSquared, max(shape.y * shape.y, 1.0));
}

// A receiver of the outdoor light (PhotometricDaylight): its light is
// pre-exposed linear radiance and its authored vertex light the art's tint.
bool PhotometricReceiver()
{
    return uEnvironmentAmbient.w > 0.5;
}

// Light at offset from a point light, in byte light (255: a white surface's
// level). In a photometric frame a classic level becomes illuminance by
// level^1.4 (Etervale's PristonPhotometry), which the CPU computes once per light
// (level, Photometry::PointLightLevel): a stage lamp (lamp) falls off by
// the inverse square of the distance from its level at kLampReferenceDistance,
// held inside kLampMinimumDistance and windowed to its range by
// (1 - (d/r)^4)^2; an effect light keeps its radial falloff. Photometric lamps
// already carry radiance (PhotometricLampScale).
const float kLampReferenceDistance = 150.0;
const float kLampMinimumDistance = 45.0;
vec4 PointLightContribution(vec4 color, vec3 level, vec3 offset, float inverseRangeSquared, vec2 shape, bool lamp)
{
    if(!PhotometricReceiver() || shape.x > 0.5)
        return color * PointLightAttenuation(offset, inverseRangeSquared, shape);
    float distanceSquared = dot(offset, offset);
    if(!lamp)
        return vec4(level * uPhotometricLight.y * max(1.0 - distanceSquared * inverseRangeSquared, 0.0), 0.0);
    float ratio = distanceSquared * inverseRangeSquared;
    float window = saturate(1.0 - ratio * ratio);
    return vec4(level * (uPhotometricLight.x * window * window * kLampReferenceDistance * kLampReferenceDistance /
        max(distanceSquared, kLampMinimumDistance * kLampMinimumDistance)), 0.0);
}

// Outdoor ambient light along unit n: the sky (uEnvironmentAmbient, the light
// of an upward surface) over the upper hemisphere, and below it the ground,
// which reflects sky and sun by its albedo (uEnvironmentSunlight.w). Without
// an outdoor environment the ambient is uniform.
vec3 SkyAmbient(vec3 n)
{
    vec3 ground = uEnvironmentSunlight.w *
        (uEnvironmentAmbient.rgb + uEnvironmentSunlight.rgb * max(uEnvironmentToSun.y, 0.0));
    float up = uEnvironmentAmbient.w > 0.5 ? clamp(n.y, -1.0, 1.0) : 1.0;
    return uEnvironmentAmbient.rgb * (0.5 + 0.5 * up) + ground * (0.5 - 0.5 * up);
}

// Draws compute display-referred color (classic authored light, fog); the HDR
// scene stores it as linear light.
vec4 SceneOutput(vec4 displayColor)
{
    return uOutputParameters.x > 0.5 ? vec4(SrgbToLinear(displayColor.rgb), displayColor.a) : displayColor;
}

// Texture gradient scale of the level-of-detail bias: temporal antialiasing
// sharpens textures that its accumulation would otherwise soften.
float TextureGradientScale()
{
    return exp2(uOutputParameters.y);
}

vec3 ReceiverOrigin()
{
    return vec3(uShadowReceiverOriginX, uShadowReceiverOriginY, uShadowReceiverOriginZ);
}

// Selection underlay: clip displacement per W and a Direct3D clip-depth offset.
vec4 ApplyActorOutlineOffset(vec4 position)
{
    if(uActorOutlineOffset.w > 0.5)
    {
        position.xy += uActorOutlineOffset.xy * position.w;
        position.z += uActorOutlineOffset.z;
    }
    return position;
}

vec4 EvaluatePointLights(vec3 position, vec3 lightOrigin)
{
    vec4 contribution = vec4(0.0);
    int lightCount = int(uPointLightParameters.x + 0.5);
    for(int lightIndex = 0; lightIndex < 8; ++lightIndex)
    {
        if(lightIndex >= lightCount)
            break;
        vec3 offset = position - (uPointLightPositionRange[lightIndex].xyz - lightOrigin);
        bool lamp = (uint(uPointLightParameters.z) & (1u << uint(lightIndex))) != 0u;
        contribution += PointLightContribution(uPointLightColor[lightIndex], uPointLightLevel[lightIndex].rgb, offset,
            uPointLightPositionRange[lightIndex].w, uPointLightShape[lightIndex].xy, lamp);
    }
    return contribution;
}

vec4 EvaluatePointLights(vec3 worldPosition)
{
    return EvaluatePointLights(worldPosition, vec3(0.0));
}
