// Image-based ambient: prefiltered specular and irradiance cubes and the
// split-sum BRDF table of the environment probe.
layout(binding = 12) uniform samplerCube uEnvironmentSpecular;
layout(binding = 13) uniform samplerCube uEnvironmentIrradiance;
layout(binding = 14) uniform sampler2D uEnvironmentBrdf;
// The local reflection probe: the world around the player, captured and
// GGX-prefiltered like the backdrop.
layout(binding = 15) uniform samplerCube uLocalSpecular;

// Box-projected lookup of the local probe (Lagarde and Zanuttini 2012): the
// reflected ray meets the parallax box, and the probe is read toward that
// point. The probe's alpha is its coverage (premultiplied): directions where it
// saw only sky keep the backdrop probe. a: coverage times the weight that fades
// out over the box's outer 15%.
vec4 LocalReflection(vec3 position, vec3 r, float roughness)
{
    if(uLocalProbeCenter.w < 0.5)
        return vec4(0.0);
    vec3 extent = 0.5 * (uLocalProbeMax.xyz - uLocalProbeMin.xyz);
    vec3 offset = abs(position - 0.5 * (uLocalProbeMax.xyz + uLocalProbeMin.xyz)) / max(extent, vec3(1e-3));
    float weight = saturate((1.0 - max(offset.x, max(offset.y, offset.z))) / 0.15);
    if(weight <= 0.0)
        return vec4(0.0);
    vec3 farthest = max((uLocalProbeMax.xyz - position) / r, (uLocalProbeMin.xyz - position) / r);
    float distance = min(farthest.x, min(farthest.y, farthest.z));
    vec3 direction = position + r * distance - uLocalProbeCenter.xyz;
    vec4 local = textureLod(uLocalSpecular, direction, roughness * uLocalProbeMin.w);
    return vec4(local.rgb / max(local.a, 1e-4), saturate(local.a) * weight);
}

// Ratio of the local probe's irradiance along n to the sky's it replaces (the
// backdrop's, or the uniform ambient's without one), in linear light; a: the
// probe's coverage.
vec4 LocalAmbientRatio(vec3 position, vec3 n)
{
    vec4 local = LocalReflection(position, n, 1.0);
    if(local.a <= 0.0)
        return vec4(1.0, 1.0, 1.0, 0.0);
    vec3 sky = SkyAmbient(n);
    if(uEnvironmentProbe.x > 0.5)
    {
        vec4 irradiance = textureLod(uEnvironmentIrradiance, n, 0.0);
        sky = dot(uEnvironmentAmbient.rgb, vec3(0.2126, 0.7152, 0.0722)) / max(irradiance.a, 0.02) * irradiance.rgb;
    }
    return vec4(local.rgb / max(sky, vec3(1e-3)), local.a);
}
// Ambient multiplier of a classic character whose light the sun computes (the
// display-referred SkyAmbient): inside the local probe's box, the part
// of the sky that nearby geometry hides takes the light that geometry reflects
// (one bounce). The classic world reflects far less than the sky its uniform
// ambient stands for, so the surroundings are compared with themselves: the
// ratio along the normal is divided by its coverage-weighted mean luminance
// over the six axes. Indirect light then gives the ambient direction and
// colour (sides facing a lit red wall redder and brighter than those facing a
// dark one) while the character keeps the classic level its light was authored
// for. Directions toward open sky keep the sky ambient exactly.
vec3 ClassicLocalAmbient(vec3 position, vec3 n)
{
    vec4 here = LocalAmbientRatio(position, n);
    if(here.a <= 0.0)
        return SkyAmbient(n);
    const vec3 kAxes[6] = vec3[6](vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 1, 0), vec3(0, -1, 0), vec3(0, 0, 1),
        vec3(0, 0, -1));
    float weighted = 0.0, coverage = 0.0;
    for(int axis = 0; axis < 6; ++axis)
    {
        vec4 around = LocalAmbientRatio(position, kAxes[axis]);
        weighted += around.a * dot(around.rgb, vec3(0.2126, 0.7152, 0.0722));
        coverage += around.a;
    }
    float mean = coverage > 0.0 ? weighted / coverage : dot(here.rgb, vec3(0.2126, 0.7152, 0.0722));
    vec3 ratio = clamp(here.rgb / max(mean, 1e-3), 0.0, 2.0);
    return SkyAmbient(n) * mix(vec3(1.0), pow(ratio, vec3(1.0 / 2.2)), here.a);
}

// Metallic/roughness materials operate in linear light. Their result is
// expressed in display terms like classic draws (fog and authored light are
// display-referred) and converted by SceneOutput with every other draw.
vec3 PbrEncode(vec3 linear)
{
    return LinearToSrgb(linear);
}
// Authored display light is limited to the displayable range before decoding.
vec3 PbrDecode(vec3 encoded)
{
    return SrgbToLinear(saturate(encoded));
}
vec3 PbrUnit(vec3 value)
{
    return value * inversesqrt(max(dot(value, value), 1e-20));
}
// Sunlight thin foliage scatters forward toward a viewer looking into the sun
// through it, per unit of its transmission: it depends on the view and the
// sun, not on which face of the card is seen.
float LeafTransmission(vec3 position)
{
    vec3 toViewer = PbrUnit(uCameraPosition.xyz - position);
    float forward = saturate(dot(-toViewer, PbrUnit(uEnvironmentToSun.xyz)));
    forward *= forward;
    return 0.65 * forward * forward;
}
// The sun's share on a classic or baked thin cut-out: its incidence on either
// face and the forward scattering toward the viewer.
float ThinSheetSunlight(vec3 normal, vec3 position)
{
    return ThinSheetIncidence(normal, PbrUnit(uEnvironmentToSun.xyz)) + uSurfaceMotion.y * LeafTransmission(position);
}
// Schlick's Fresnel toward a roughness-limited grazing reflectance: rough
// surfaces do not turn mirror-bright at the silhouette.
vec3 PbrGrazingReflectance(vec3 f0, float roughness)
{
    return max(vec3(1.0 - roughness), f0);
}
// Distance fog toward the sky behind the surface (display terms). Outdoors with
// a backdrop probe: the probe along the view ray, its elevation halved into the
// horizon band where the domes paint their haze, so that a tall distant
// structure takes the sky close behind its base; plus the forward scattering
// of the sun or moon (Schlick's Henyey-Greenstein phase, g = 0.7). Elsewhere,
// and for masks without outdoor light, the classic fog colour.
const float kFogInScatter = 0.2;
vec3 ApplySceneFog(vec3 display)
{
    if(vFogAmount <= 0.0)
        return display;
    if(uEnvironmentAmbient.w < 0.5 || uEnvironmentProbe.x < 0.5)
        return mix(display, uFogColor.rgb, vFogAmount);
    vec3 view = PbrUnit(ReceiverOrigin() + vShadowReceiverPosition - uCameraPosition.xyz);
    float horizontal = length(view.xz);
    vec3 direction = horizontal > 1e-4 ?
        vec3(view.x, horizontal * clamp(0.5 * view.y / horizontal, -0.03, 0.3), view.z) : vec3(0.0, -1.0, 0.0);
    vec3 sky = textureLod(uEnvironmentSpecular, direction, 0.5 * uEnvironmentProbe.y).rgb;
    const float k = 1.55 * 0.7 - 0.55 * 0.7 * 0.7 * 0.7;
    float denominator = 1.0 - k * dot(view, PbrUnit(uEnvironmentToSun.xyz));
    float phase = (1.0 - k * k) / (4.0 * 3.14159265359 * denominator * denominator);
    return mix(display, LinearToSrgb(sky + uEnvironmentSunlight.rgb * (kFogInScatter * phase)), vFogAmount);
}
// Directional albedo (scale, bias) of the GGX/Smith/Schlick specular lobe:
// Karis's analytic fit of the split-sum table.
vec2 PbrSpecularAlbedo(float roughness, float nv)
{
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
    vec4 r = roughness * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
    return vec2(-1.04, 1.04) * a004 + r.zw;
}
// Multiple-scattering compensation (Fdez-Aguera; Filament): a single-scattering
// lobe loses the energy of rays that bounce between microfacets, darkening rough
// metals by up to 60%. Scaling specular by 1 + F0 (1 / E - 1), E the lobe's
// directional albedo at F0 = 1, restores it.
vec3 PbrEnergyCompensation(vec3 f0, float roughness, float nv)
{
    vec2 albedo = PbrSpecularAlbedo(roughness, nv);
    return 1.0 + f0 * (1.0 / max(albedo.x + albedo.y, 0.04) - 1.0);
}
// Geometric specular antialiasing (Tokuyoshi and Kaplanyan 2019): widen the lobe
// by the screen-space variance of the shading normal so that highlights of
// detailed or distant surfaces do not alias into flickering sparkles.
float PbrFilteredRoughness(vec3 normal, float roughness)
{
    vec3 du = dFdx(normal), dv = dFdy(normal);
    float variance = 0.25 * (dot(du, du) + dot(dv, dv));
    float kernel = min(2.0 * variance, 0.18);
    float a = roughness * roughness;
    return sqrt(sqrt(saturate(a * a + kernel)));
}
// Multiple-bounce ambient occlusion (Jimenez et al. 2016): light reflected
// inside an occluded cavity brightens it in proportion to the albedo.
vec3 PbrMultiBounce(float visibility, vec3 albedo)
{
    vec3 a = 2.0404 * albedo - 0.3324;
    vec3 b = -4.7951 * albedo + 0.6417;
    vec3 c = 2.7552 * albedo + 0.6903;
    return max(vec3(visibility), ((visibility * a + b) * visibility + c) * visibility);
}
// The material's layers at this pixel (ShadePbr): x clearcoat, y its
// roughness; sheen colour and roughness; diffuse transmission colour (rgb) and
// share (a).
vec2 gCoat = vec2(0.0);
vec3 gSheenColor = vec3(0.0);
float gSheenRoughness = 0.0;
vec4 gTransmission = vec4(0.0);

// Diffuse light toward unit ld per unit irradiance times pi: wrapped around
// the terminator per channel by the subsurface scattering (energy conserving),
// and through the surface from behind by diffuse transmission.
vec3 PbrDiffuseLight(vec3 base, vec3 n, vec3 ld)
{
    float nl = dot(n, ld);
    vec3 wrap = uMaterialSubsurface.rgb;
    vec3 reflected = saturate((vec3(nl) + wrap) / ((1.0 + wrap) * (1.0 + wrap)));
    return base * reflected * (1.0 - gTransmission.a) + gTransmission.rgb * (gTransmission.a * saturate(-nl));
}
// Lambertian diffuse toward unit ld and GGX/Smith/Schlick specular toward unit
// ls; the specular distribution takes specularAlpha (an area light's widened
// lobe), the visibility the surface's own alpha.
vec3 PbrBrdfLobes(vec3 base, float metallic, float roughness, vec3 n, vec3 v, vec3 ld, vec3 ls,
    float specularAlpha, vec3 energy)
{
    vec3 f0 = mix(vec3(0.04), base, metallic);
    float nv = max(dot(n, v), 0.0001);
    vec3 h = PbrUnit(v + ls);
    float nl = saturate(dot(n, ls));
    float nh = saturate(dot(n, h)), vh = saturate(dot(v, h));
    float a = roughness * roughness, a2 = a * a;
    float s2 = specularAlpha * specularAlpha;
    float denominator = nh * nh * (s2 - 1.0) + 1.0;
    float distribution = s2 / max(3.14159265359 * denominator * denominator, 1e-7);
    float visibility = 0.5 / max(nv * sqrt(nl * nl * (1.0 - a2) + a2) +
        nl * sqrt(nv * nv * (1.0 - a2) + a2), 1e-5);
    vec3 f90 = PbrGrazingReflectance(f0, roughness);
    vec3 fresnel = f0 + (f90 - f0) * pow(1.0 - vh, 5.0);
    vec3 specular = distribution * visibility * fresnel * energy * nl;
    float diffuseVh = saturate(dot(v, PbrUnit(v + ld)));
    vec3 diffuseFresnel = f0 + (f90 - f0) * pow(1.0 - diffuseVh, 5.0);
    return (1.0 - diffuseFresnel) * (1.0 - metallic) / 3.14159265359 * PbrDiffuseLight(base, n, ld) + specular;
}
// Estevez and Kulla's fitted shadowing of the Charlie sheen distribution
// (EnvironmentProbe.cpp SheenVisibility), bounded by one.
float PbrSheenLambdaHelper(float x, float alpha)
{
    float t = (1.0 - alpha) * (1.0 - alpha);
    return mix(21.5473, 25.3245, t) / (1.0 + mix(3.82987, 3.32435, t) * pow(x, mix(0.19823, 0.16801, t))) +
        mix(-1.97760, -1.27393, t) * x + mix(-4.32054, -4.85967, t);
}
float PbrSheenLambda(float cosine, float alpha)
{
    return cosine < 0.5 ? exp(PbrSheenLambdaHelper(cosine, alpha)) :
        exp(2.0 * PbrSheenLambdaHelper(0.5, alpha) - PbrSheenLambdaHelper(1.0 - cosine, alpha));
}
float PbrSheenVisibility(float nl, float nv, float alpha)
{
    if(nl <= 0.0 || nv <= 0.0) return 0.0;
    return saturate(1.0 / ((1.0 + PbrSheenLambda(nv, alpha) + PbrSheenLambda(nl, alpha)) * 4.0 * nv * nl));
}
// The clearcoat (GGX/Smith with a dielectric's Fresnel, F0 = 0.04, on the
// coat's normal) and sheen (Estevez and Kulla's Charlie distribution and
// fitted visibility) lobes toward unit l.
vec3 PbrLayerLight(vec3 n, vec3 coatNormal, vec3 v, vec3 l)
{
    vec3 result = vec3(0.0);
    vec3 h = PbrUnit(v + l);
    if(gCoat.x > 0.0)
    {
        float nl = saturate(dot(coatNormal, l)), nv = max(dot(coatNormal, v), 0.0001);
        float nh = saturate(dot(coatNormal, h));
        float a = gCoat.y * gCoat.y, a2 = a * a;
        float denominator = nh * nh * (a2 - 1.0) + 1.0;
        float distribution = a2 / max(3.14159265359 * denominator * denominator, 1e-7);
        float visibility = 0.5 / max(nv * sqrt(nl * nl * (1.0 - a2) + a2) + nl * sqrt(nv * nv * (1.0 - a2) + a2), 1e-5);
        float fresnel = 0.04 + 0.96 * pow(1.0 - saturate(dot(v, h)), 5.0);
        result += vec3(gCoat.x * distribution * visibility * fresnel * nl);
    }
    if(max(gSheenColor.r, max(gSheenColor.g, gSheenColor.b)) > 0.0)
    {
        float nl = saturate(dot(n, l)), nv = max(dot(n, v), 0.0001);
        float nh = saturate(dot(n, h));
        float a = max(gSheenRoughness * gSheenRoughness, 1e-3);
        float distribution = (2.0 + 1.0 / a) * pow(sqrt(max(1.0 - nh * nh, 0.0)), 1.0 / a) / (2.0 * 3.14159265359);
        result += gSheenColor * (distribution * PbrSheenVisibility(nl, nv, a) * nl);
    }
    return result;
}
vec3 PbrBrdf(vec3 base, float metallic, float roughness, vec3 n, vec3 v, vec3 l, vec3 energy)
{
    return PbrBrdfLobes(base, metallic, roughness, n, v, l, l, roughness * roughness, energy);
}
// A spherical lamp of the given radius at toLight from the surface (Karis 2013,
// representative point): diffuse toward its centre; specular toward the point
// of the sphere closest to the reflected ray, with the distribution widened by
// the sphere's angular size, alpha' = alpha + radius / (2 distance). Near the
// peak this equals Karis's (alpha / alpha')^2 renormalization of the narrow
// lobe, which the distribution's floor would clip on very smooth surfaces.
vec3 PbrSphereLight(vec3 base, float metallic, float roughness, vec3 n, vec3 v, vec3 toLight, float radius,
    vec3 energy)
{
    vec3 center = PbrUnit(toLight);
    float a = roughness * roughness;
    if(radius <= 0.0)
        return PbrBrdfLobes(base, metallic, roughness, n, v, center, center, a, energy);
    vec3 r = reflect(-v, n);
    vec3 centerToRay = dot(toLight, r) * r - toLight;
    vec3 closest = toLight + centerToRay * saturate(radius * inversesqrt(max(dot(centerToRay, centerToRay), 1e-8)));
    float widened = saturate(a + radius / (2.0 * max(length(toLight), radius)));
    return PbrBrdfLobes(base, metallic, roughness, n, v, center, PbrUnit(closest), widened, energy);
}
// A core map's stage is bound (layer maps take the stages a material leaves
// free; core maps never read them).
bool PbrCoreStage(int stage)
{
    return uTextureStage[stage].z > 0.5 && ((int(uMaterialLayerStages[1].w + 0.5) >> stage) & 1) == 0;
}
// Parallax occlusion: the height map (white at the surface, black at the full
// depth) is marched along the view ray in its own UV space. Every stage read
// through the same coordinates takes the resulting shift.
vec2 PbrParallaxShift(vec3 dx, vec3 dy, vec3 n)
{
    if(uMaterialHeight.x <= 0.0 || !PbrCoreStage(6)) return vec2(0.0);
    vec2 du = dFdx(STAGE_UV_CENTER(6)), dv = ScreenDdy(STAGE_UV_CENTER(6));
    // Fade out once a pixel covers more than 1/64 of the height map's tile.
    float fade = saturate(2.0 - max(length(du), length(dv)) * 64.0);
    if(fade <= 0.0) return vec2(0.0);
    // World-space gradients of U and V: the cotangent frame by its orientation.
    vec3 dyPerp = cross(dy, n), dxPerp = cross(n, dx);
    float orientation = dot(n, cross(dx, dy)) < 0.0 ? -1.0 : 1.0;
    vec3 gradientU = (dyPerp * du.x + dxPerp * dv.x) * orientation;
    vec3 gradientV = (dyPerp * du.y + dxPerp * dv.y) * orientation;
    if(dot(gradientU, gradientU) < 1e-20 || dot(gradientV, gradientV) < 1e-20) return vec2(0.0);
    vec3 view = PbrUnit(uCameraPosition.xyz - ReceiverOrigin() - vShadowReceiverPosition);
    vec3 tangentView = vec3(dot(view, PbrUnit(gradientU)), dot(view, PbrUnit(gradientV)), max(dot(view, n), 0.08));
    vec2 range = -tangentView.xy / tangentView.z * uMaterialHeight.x * fade;
    int steps = int(mix(32.0, 8.0, saturate(tangentView.z)));
    float layer = 1.0 / float(steps);
    int channel = int(uMaterialHeight.y);
    vec2 shift = vec2(0.0);
    float depth = 0.0, surface = 1.0 - textureGrad(uTexture[6], STAGE_UV(6), du, dv)[channel];
    float previousDepth = 0.0, previousSurface = surface;
    for(int i = 0; i < steps && depth < surface; ++i)
    {
        previousDepth = depth; previousSurface = surface;
        shift += range * layer; depth += layer;
        surface = 1.0 - textureGrad(uTexture[6], STAGE_UV(6) + shift, du, dv)[channel];
    }
    // Interpolate between the last two layers, where the ray crossed the surface.
    float after = surface - depth, before = previousSurface - previousDepth;
    return shift - range * layer * saturate(after / min(after - before, -1e-6));
}
vec2 PbrStageShift(uint stage, vec2 shift)
{
    return ((uint(uMaterialHeight.z) >> stage) & 1u) != 0u ? shift : vec2(0.0);
}
// Sampler arrays take constant indices only.
#define PbrStage(stage, shift) textureGrad(uTexture[stage], STAGE_UV(stage) + PbrStageShift(uint(stage), shift), \
    dFdx(STAGE_UV_CENTER(stage)) * TextureGradientScale(), ScreenDdy(STAGE_UV_CENTER(stage)) * TextureGradientScale())
// A stage the material chose (layer maps take free stages).
vec4 PbrStageAt(int stage, vec2 shift)
{
    switch(stage)
    {
    case 0: return PbrStage(0, shift);
    case 1: return PbrStage(1, shift);
    case 2: return PbrStage(2, shift);
    case 3: return PbrStage(3, shift);
    case 4: return PbrStage(4, shift);
    case 5: return PbrStage(5, shift);
    case 6: return PbrStage(6, shift);
    default: return PbrStage(7, shift);
    }
}
// Screen derivatives of a chosen stage's coordinates.
void PbrStageUvDerivatives(int stage, out vec2 du, out vec2 dv)
{
    switch(stage)
    {
    case 0: du = dFdx(STAGE_UV(0)); dv = ScreenDdy(STAGE_UV(0)); break;
    case 1: du = dFdx(STAGE_UV(1)); dv = ScreenDdy(STAGE_UV(1)); break;
    case 2: du = dFdx(STAGE_UV(2)); dv = ScreenDdy(STAGE_UV(2)); break;
    case 3: du = dFdx(STAGE_UV(3)); dv = ScreenDdy(STAGE_UV(3)); break;
    case 4: du = dFdx(STAGE_UV(4)); dv = ScreenDdy(STAGE_UV(4)); break;
    case 5: du = dFdx(STAGE_UV(5)); dv = ScreenDdy(STAGE_UV(5)); break;
    case 6: du = dFdx(STAGE_UV(6)); dv = ScreenDdy(STAGE_UV(6)); break;
    default: du = dFdx(STAGE_UV(7)); dv = ScreenDdy(STAGE_UV(7)); break;
    }
}
// A layer map's value (encoded: stage plus eight times its channel, -1 for
// none): the channel, or one without a map.
float PbrLayerScalar(float encoded, vec2 shift)
{
    if(encoded < 0.0) return 1.0;
    int code = int(encoded + 0.5);
    return PbrStageAt(code % 8, shift)[code / 8];
}
vec3 PbrLayerColor(float encoded, vec2 shift)
{
    if(encoded < 0.0) return vec3(1.0);
    return PbrStageAt(int(encoded + 0.5) % 8, shift).rgb;
}
vec3 PbrNormal(vec3 dx, vec3 dy, vec2 shift)
{
    vec3 n = SurfaceShadingNormal(dx, dy, vShadingNormal);
    if(!PbrCoreStage(1)) return n;
    vec3 t = vSpecular - n * dot(n, vSpecular);
    vec3 b;
    if(uMaterialAlpha.w > 0.5 || dot(t, t) < 1e-12 || abs(vColorClipLevel) < 0.5)
    {
        // Tangents are authored for UV0. Other sets/transformed coordinates and
        // assets without tangents use the actual normal-map UV derivatives.
        vec2 du = dFdx(STAGE_UV(1)), dv = ScreenDdy(STAGE_UV(1));
        vec3 dyPerp = cross(dy, n), dxPerp = cross(n, dx);
        t = dyPerp * du.x + dxPerp * dv.x;
        b = dyPerp * du.y + dxPerp * dv.y;
        // The cotangent frame is scaled by the screen-orientation determinant;
        // glTF normal-map green points against increasing V.
        float orientation = dot(n, cross(dx, dy)) < 0.0 ? -1.0 : 1.0;
        float basisScale = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-20));
        t *= basisScale * orientation; b *= -basisScale * orientation;
        if(dot(t, t) + dot(b, b) < 1e-12) return n;
    }
    else
    {
        t = PbrUnit(t);
        b = cross(n, t) * vColorClipLevel;
    }
    // Normal maps may be stored as X,Y only (BC5); Z is always reconstructed.
    vec3 sampleNormal;
    sampleNormal.xy = PbrStage(1, shift).xy * 2.0 - 1.0;
    sampleNormal.z = sqrt(max(1.0 - dot(sampleNormal.xy, sampleNormal.xy), 1e-8));
    sampleNormal.xy *= uMaterialParameters.z;
    return PbrUnit(t * sampleNormal.x + b * sampleNormal.y + n * sampleNormal.z);
}
// The clearcoat's normal: the surface's (smooth under a base normal map), or
// its own map through the cotangent frame of that map's coordinates.
vec3 PbrCoatNormal(vec3 dx, vec3 dy, vec2 shift)
{
    vec3 n = SurfaceShadingNormal(dx, dy, vShadingNormal);
    float encoded = uMaterialLayerStages[0].z;
    if(encoded < 0.0) return n;
    int stage = int(encoded + 0.5) % 8;
    vec2 du, dv;
    PbrStageUvDerivatives(stage, du, dv);
    vec3 dyPerp = cross(dy, n), dxPerp = cross(n, dx);
    vec3 t = dyPerp * du.x + dxPerp * dv.x;
    vec3 b = dyPerp * du.y + dxPerp * dv.y;
    float orientation = dot(n, cross(dx, dy)) < 0.0 ? -1.0 : 1.0;
    float basisScale = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-20));
    t *= basisScale * orientation; b *= -basisScale * orientation;
    if(dot(t, t) + dot(b, b) < 1e-12) return n;
    vec3 sampleNormal;
    sampleNormal.xy = PbrStageAt(stage, shift).xy * 2.0 - 1.0;
    sampleNormal.z = sqrt(max(1.0 - dot(sampleNormal.xy, sampleNormal.xy), 1e-8));
    sampleNormal.xy *= uMaterialCoat.z;
    return PbrUnit(t * sampleNormal.x + b * sampleNormal.y + n * sampleNormal.z);
}
// Diffuse irradiance along n as PbrAmbient lights a surface.
vec3 PbrIrradiance(vec3 n, vec3 position)
{
    vec4 localDiffuse = LocalReflection(position, n, 1.0);
    vec3 sky = SkyAmbient(n);
    if(uEnvironmentProbe.x > 0.5)
    {
        vec4 irradiance = textureLod(uEnvironmentIrradiance, n, 0.0);
        sky = dot(uEnvironmentAmbient.rgb, vec3(0.2126, 0.7152, 0.0722)) / max(irradiance.a, 0.02) * irradiance.rgb;
    }
    return mix(sky, localDiffuse.rgb, localDiffuse.a);
}
// Specular radiance along r at a roughness as PbrAmbient reflects it, without
// screen-space reflections.
vec3 PbrRadiance(vec3 r, float roughness, vec3 position)
{
    vec4 local = LocalReflection(position, r, roughness);
    vec3 sky = SkyAmbient(r);
    if(uEnvironmentProbe.x > 0.5)
    {
        vec4 irradiance = textureLod(uEnvironmentIrradiance, r, 0.0);
        float scale = dot(uEnvironmentAmbient.rgb, vec3(0.2126, 0.7152, 0.0722)) / max(irradiance.a, 0.02);
        float specularScale = min(scale, 1.0);
        sky = textureLod(uEnvironmentSpecular, r, roughness * uEnvironmentProbe.y).rgb * specularScale +
            irradiance.rgb * (scale - specularScale);
    }
    return mix(sky, local.rgb, local.a);
}
// Ambient light. With a captured backdrop: its irradiance and GGX-prefiltered
// reflection through the split-sum BRDF, scaled so that the backdrop's mean
// luminance equals the time-of-day ambient. Otherwise a uniform ambient.
// Diffuse takes the occlusion and baked sky visibility; specular takes the
// matching specular occlusion (Lagarde).
// Diffuse irradiance: inside the local probe's box, the world around the
// player replaces the sky by its coverage (one bounce of the lit world). The
// probe's roughest level, GGX-prefiltered at roughness one, is a broad lobe
// close to the cosine lobe of irradiance; it is read along the normal with the
// same box projection as reflections.
// Specular radiance: the backdrop probe, the local probe inside its box, and
// screen-space reflections over both by their confidence (reflection.a).
vec3 PbrAmbient(vec3 base, float metallic, float roughness, vec3 f0, vec3 n, vec3 v, vec3 visibility, vec3 energy,
    vec4 reflection, vec3 position)
{
    vec4 local = LocalReflection(position, reflect(-v, n), roughness);
    vec4 localDiffuse = LocalReflection(position, n, 1.0);
    float nv = clamp(dot(n, v), 0.0, 1.0);
    float ao = dot(visibility, vec3(0.2126, 0.7152, 0.0722));
    float specularOcclusion = clamp(pow(nv + ao, exp2(-16.0 * roughness - 1.0)) - 1.0 + ao, 0.0, 1.0);
    if(uEnvironmentProbe.x < 0.5)
        return (mix(SkyAmbient(n), localDiffuse.rgb, localDiffuse.a) * visibility + gSceneIndirect) * base *
            (1.0 - metallic) * (1.0 - f0) * (1.0 - gTransmission.a) +
            mix(mix(SkyAmbient(reflect(-v, n)), local.rgb, local.a) * specularOcclusion, reflection.rgb, reflection.a) *
            f0 * (1.0 - 0.5 * roughness) * energy;
    vec4 irradiance = textureLod(uEnvironmentIrradiance, n, 0.0);
    float scale = dot(uEnvironmentAmbient.rgb, vec3(0.2126, 0.7152, 0.0722)) / max(irradiance.a, 0.02);
    // The probe is scaled to the current ambient. Reflections take the captured
    // sky at most at its own level, so a dark night dome does not amplify its
    // horizon band into the reflection; the rest of the ambient reflects as
    // a uniform sky.
    float specularScale = min(scale, 1.0);
    vec3 specular = textureLod(uEnvironmentSpecular, reflect(-v, n), roughness * uEnvironmentProbe.y).rgb *
        specularScale + irradiance.rgb * (scale - specularScale);
    vec2 brdf = textureLod(uEnvironmentBrdf, vec2(nv, roughness), 0.0).rg;
    vec3 f90 = PbrGrazingReflectance(f0, roughness);
    vec3 fresnel = f0 + (f90 - f0) * pow(1.0 - nv, 5.0);
    vec3 radiance = mix(mix(specular, local.rgb, local.a) * specularOcclusion, reflection.rgb, reflection.a);
    return (mix(scale * irradiance.rgb, localDiffuse.rgb, localDiffuse.a) * visibility + gSceneIndirect) * base *
        (1.0 - metallic) * (1.0 - fresnel) * (1.0 - gTransmission.a) +
        radiance * (f0 * brdf.x + f90 * brdf.y) * energy;
}
vec4 ShadePbr()
{
    vec3 dx = dFdx(vShadowReceiverPosition), dy = ScreenDdy(vShadowReceiverPosition);
    vec2 parallax = PbrParallaxShift(dx, dy, SurfaceShadingNormal(dx, dy, vShadingNormal));
    vec4 albedo = uMaterialBaseColor;
    if(PbrCoreStage(0)) albedo *= PbrStage(0, parallax);
    // The lighting view shades a white albedo.
    if(int(uEnvironmentProbe.z + 0.5) == 4) albedo.rgb = vec3(1.0);
    vec4 base = albedo * saturate(vLegacyLight / 255.0);
    // World surfaces take authored light and the night offset in display terms,
    // as classic stages do; lighting then applies in linear light.
    bool worldSurface = uEnvironmentToSun.w > 0.5;
    vec3 authoredLight = saturate((vLegacyLight.rgb - uColorAdjustment.rgb) / 255.0);
    // A lightmap is baked light for unlit surfaces and baked sky visibility for
    // lit ones, whose sun and lamps stay dynamic.
    vec3 lightmap = vec3(1.0);
    if(PbrCoreStage(7))
        lightmap = textureGrad(uTexture[7], STAGE_UV(7), dFdx(STAGE_UV_CENTER(7)), ScreenDdy(STAGE_UV_CENTER(7))).rgb;
    if(uMaterialParameters.x > 1.5) authoredLight *= lightmap;
    if(worldSurface)
        base.rgb = albedo.rgb * PbrDecode(PbrEncode(authoredLight) + uColorAdjustment.rgb / 255.0);
    bool masked = uMaterialAlpha.x > 1.5 && uMaterialAlpha.x < 2.5;
    vec3 normal = PbrNormal(dx, dy, parallax);
    vec3 color = base.rgb;
    // Unlit world content carries authored light in its vertex color. As on a
    // classic stage, that light is display-referred: the night offset subtracts
    // from it, the outdoor environment scales it and lamps add to it.
    bool bakedWorld = uMaterialParameters.x > 1.5 && worldSurface;
    vec3 bakedLight = vec3(0.0);
    if(bakedWorld)
    {
        bakedLight = PbrEncode(authoredLight) * 255.0 + uColorAdjustment.rgb;
        float ambientOcclusion = DisplayOcclusion(gSceneOcclusion.x);
        if(uEnvironmentAmbient.w > 0.5)
        {
            float sunlight = (ThinSheet() ? ThinSheetSunlight(normal, ReceiverOrigin() + vShadowReceiverPosition) :
                saturate(dot(normal, PbrUnit(uEnvironmentToSun.xyz)))) *
                EvaluateDirectionalShadowCore(masked && base.a < uMaterialAlpha.y, false);
            bakedLight *= SkyAmbient(normal) * ambientOcclusion + uEnvironmentSunlight.rgb * sunlight;
        }
        else
            bakedLight *= ambientOcclusion;
        bakedLight += (uPointLightParameters.y > 0.5 ?
            EvaluateShadowedPointLights(vShadowReceiverPosition, normal) : vDiffuse).rgb;
    }
    if(uMaterialParameters.x < 1.5)
    {
        float roughness = uMaterialEmissiveRoughness.w;
        float metallic = uMaterialParameters.y;
        float occlusion = 1.0;
        if(PbrCoreStage(2))
            roughness *= PbrStage(2, parallax)[int(uMaterialChannels.x)];
        if(PbrCoreStage(3))
            metallic *= PbrStage(3, parallax)[int(uMaterialChannels.y)];
        if(PbrCoreStage(4))
            occlusion = mix(1.0, PbrStage(4, parallax)[int(uMaterialChannels.z)], uMaterialParameters.w);
        roughness = PbrFilteredRoughness(normal, clamp(roughness, 0.045, 1.0)); metallic = saturate(metallic);
        vec3 view = PbrUnit(uCameraPosition.xyz - ReceiverOrigin() - vShadowReceiverPosition);
        vec3 f0 = mix(vec3(0.04), base.rgb, metallic);
        vec3 energy = PbrEnergyCompensation(f0, roughness, saturate(dot(normal, view)));
        vec3 position = ReceiverOrigin() + vShadowReceiverPosition;
        // The layers at this pixel; the base below them keeps what the coat
        // and the sheen do not reflect.
        gCoat = vec2(uMaterialCoat.x * PbrLayerScalar(uMaterialLayerStages[0].x, parallax),
            uMaterialCoat.y * PbrLayerScalar(uMaterialLayerStages[0].y, parallax));
        vec3 coatNormal = normal;
        if(gCoat.x > 0.0)
        {
            coatNormal = PbrCoatNormal(dx, dy, parallax);
            gCoat.y = PbrFilteredRoughness(coatNormal, clamp(gCoat.y, 0.045, 1.0));
        }
        gSheenColor = uMaterialSheen.rgb * PbrLayerColor(uMaterialLayerStages[0].w, parallax);
        gSheenRoughness = uMaterialCoat.w * PbrLayerScalar(uMaterialLayerStages[1].x, parallax);
        gTransmission = vec4(uMaterialTransmission.rgb * PbrLayerColor(uMaterialLayerStages[1].z, parallax),
            uMaterialSheen.w * PbrLayerScalar(uMaterialLayerStages[1].y, parallax)) * (1.0 - metallic);
        float nv = saturate(dot(normal, view));
        vec3 sheenTable = textureLod(uEnvironmentBrdf, vec2(nv, gSheenRoughness), 0.0).rgb;
        float coatFresnel = gCoat.x * (0.04 + 0.96 * pow(1.0 - saturate(dot(coatNormal, view)), 5.0));
        float baseShare = (1.0 - coatFresnel) *
            (1.0 - max(gSheenColor.r, max(gSheenColor.g, gSheenColor.b)) * sheenTable.b);
        vec3 layered = vec3(0.0);
        vec3 visibility = occlusion * lightmap * PbrMultiBounce(gSceneOcclusion.x, base.rgb);
        vec4 reflection = ScreenReflection(position, normal, view, roughness);
        color = PbrAmbient(base.rgb, metallic, roughness, f0, normal, view, visibility, energy, reflection, position);
        // The ambient's layers: light through the surface from behind, the
        // coat's reflection and the sheen's.
        float ambientVisibility = dot(visibility, vec3(0.2126, 0.7152, 0.0722));
        if(gTransmission.a > 0.0)
            color += gTransmission.rgb * gTransmission.a * PbrIrradiance(-normal, position) * ambientVisibility;
        if(gCoat.x > 0.0)
        {
            vec2 coatTable = textureLod(uEnvironmentBrdf, vec2(saturate(dot(coatNormal, view)), gCoat.y), 0.0).rg;
            layered += gCoat.x * PbrRadiance(reflect(-view, coatNormal), gCoat.y, position) *
                (0.04 * coatTable.x + coatTable.y) * ambientVisibility;
        }
        if(sheenTable.b > 0.0)
            layered += gSheenColor * sheenTable.b * PbrRadiance(reflect(-view, normal), gSheenRoughness, position) *
                ambientVisibility;
        float shadow = EvaluateDirectionalShadowCore(masked && base.a < uMaterialAlpha.y, false);
        // A classic light multiplier m (white diffuse shown as m times its
        // albedo) is the irradiance pi * m for the Lambertian BRDF's 1 / pi.
        vec3 toSun = PbrUnit(uEnvironmentToSun.xyz);
        // A thin cut-out takes each light on the face toward it.
        vec3 sunNormal = ThinSheet() && dot(normal, toSun) < 0.0 ? -normal : normal;
        color += PbrBrdf(base.rgb, metallic, roughness, sunNormal, view, toSun, energy) *
            uEnvironmentSunlight.rgb * shadow * 3.14159265359;
        layered += PbrLayerLight(normal, coatNormal, view, toSun) * uEnvironmentSunlight.rgb * shadow * 3.14159265359;
        // Thin foliage scatters a share of the sun forward toward the viewer.
        color += base.rgb * (1.0 - metallic) * uEnvironmentSunlight.rgb *
            (uSurfaceMotion.y * shadow * LeafTransmission(ReceiverOrigin() + vShadowReceiverPosition));
        vec3 geometric = PbrUnit(cross(dx, dy));
        uvec2 range = PointLightRange(vShadowReceiverPosition);
        for(uint k = 0u; k < range.y; ++k)
        {
            int record;
            vec4 positionRange = PointLightPositionRange(range, k, record);
            vec3 offset = vShadowReceiverPosition - (positionRange.xyz - ReceiverOrigin());
            if(!PointLightReaches(offset, positionRange))
                continue;
            PointLightSample light = LoadPointLight(positionRange, record);
            float attenuation = PointLightAttenuation(offset, light.positionRange.w, light.shape);
            if(attenuation > 0.0 && light.slot >= 0 && light.slot < int(uPointShadowParameters.x) &&
                !AnimatedModelReceiver())
                attenuation *= PointShadowVisibility(light.slot, offset, geometric);
            vec3 lampNormal = ThinSheet() && dot(normal, -offset) < 0.0 ? -normal : normal;
            color += PbrSphereLight(base.rgb, metallic, roughness, lampNormal, view, -offset, light.shape.y, energy) *
                light.color.rgb / 255.0 * attenuation * 3.14159265359;
            layered += PbrLayerLight(normal, coatNormal, view, PbrUnit(-offset)) * light.color.rgb / 255.0 *
                attenuation * 3.14159265359;
            // The irradiance pi * share of the lamp's multiplier, reflected by the Lambertian lobe.
            if(AnimatedModelReceiver())
                color += base.rgb * (1.0 - metallic) * light.color.rgb / 255.0 * attenuation *
                    LampGroundBounce(offset, normal);
        }
        color = color * baseShare + layered;
    }
    vec3 emission = uMaterialEmissiveRoughness.rgb;
    if(PbrCoreStage(5)) emission *= PbrStage(5, parallax).rgb;
    if(masked && base.a < uMaterialAlpha.y) discard;
    // OPAQUE and MASK never blend with the destination through source alpha.
    if(uMaterialAlpha.x < 2.5) base.a = 1.0;
    vec3 display = PbrEncode(color + emission);
    if(bakedWorld)
    {
        // Emission adds linear light to the lit display color.
        display = PbrEncode(PbrDecode(PbrEncode(albedo.rgb) * clamp(bakedLight / 255.0, 0.0, 1.0)) + emission);
    }
    return vec4(ApplySceneFog(display), base.a);
}
