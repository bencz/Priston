float PbrSaturate(float x) { return clamp(x, 0.0, 1.0); }
vec4 PbrSaturate(vec4 x) { return clamp(x, 0.0, 1.0); }
// Metallic/roughness materials operate in linear light. The shared scene target
// stores display-encoded legacy draws, so encode once at this boundary.
vec3 PbrEncode(vec3 linear)
{
    linear = max(linear, 0.0);
    return vec3(linear.x <= 0.0031308 ? 12.92 * linear.x : 1.055 * pow(linear.x, 1.0 / 2.4) - 0.055,
                  linear.y <= 0.0031308 ? 12.92 * linear.y : 1.055 * pow(linear.y, 1.0 / 2.4) - 0.055,
                  linear.z <= 0.0031308 ? 12.92 * linear.z : 1.055 * pow(linear.z, 1.0 / 2.4) - 0.055);
}
vec3 PbrUnit(vec3 value)
{
    return value * inversesqrt(max(dot(value, value), 1e-20));
}
vec3 PbrBrdf(vec3 base, float metallic, float roughness, vec3 n, vec3 v, vec3 l)
{
    vec3 h = PbrUnit(v + l);
    float nv = max(dot(n, v), 0.0001), nl = PbrSaturate(dot(n, l));
    float nh = PbrSaturate(dot(n, h)), vh = PbrSaturate(dot(v, h));
    float a = roughness * roughness, a2 = a * a;
    float denominator = nh * nh * (a2 - 1.0) + 1.0;
    float distribution = a2 / max(3.14159265359 * denominator * denominator, 1e-7);
    float visibility = 0.5 / max(nv * sqrt(nl * nl * (1.0 - a2) + a2) +
        nl * sqrt(nv * nv * (1.0 - a2) + a2), 1e-5);
    vec3 f0 = mix(vec3(0.04), base, metallic);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
    return ((1.0 - fresnel) * (1.0 - metallic) * base / 3.14159265359 +
        distribution * visibility * fresnel) * nl;
}
vec3 PbrNormal(vec3 dx, vec3 dy)
{
    vec3 n = SurfaceShadingNormal(dx, dy, vShadingNormal);
    if(uTextureStage[1].z <= 0.5) return n;
    vec3 t = vSpecular - n * dot(n, vSpecular);
    vec3 b;
    if(uMaterialAlpha.w > 0.5 || dot(t, t) < 1e-12 || abs(vColorClipLevel) < 0.5)
    {
        // Tangents are authored for UV0. Other sets/transformed coordinates and
        // assets without tangents use the actual normal-map UV derivatives.
        vec2 du = dFdx(vTexCoord[1]), dv = dFdy(vTexCoord[1]);
        vec3 dyPerp = cross(dy, n), dxPerp = cross(n, dx);
        t = dyPerp * du.x + dxPerp * dv.x;
        b = dyPerp * du.y + dxPerp * dv.y;
        float basisScale = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-20));
        t *= basisScale; b *= basisScale;
        if(dot(t, t) + dot(b, b) < 1e-12) return n;
    }
    else
    {
        t = PbrUnit(t);
        b = cross(n, t) * vColorClipLevel;
    }
    vec3 sampleNormal = textureGrad(uTexture[1], vTexCoord[1], dFdx(vTexCoordCenter[1]), dFdy(vTexCoordCenter[1])).xyz * 2.0 - 1.0;
    sampleNormal.xy *= uMaterialParameters.z;
    return PbrUnit(t * sampleNormal.x + b * sampleNormal.y + n * sampleNormal.z);
}
vec4 ShadePbr()
{
    vec4 base = uMaterialBaseColor * PbrSaturate(vLegacyLight / 255.0);
    if(uTextureStage[0].z > 0.5) base *= textureGrad(uTexture[0], vTexCoord[0], dFdx(vTexCoordCenter[0]), dFdy(vTexCoordCenter[0]));
    if(uTextureStage[6].z > 0.5)
        base.a *= textureGrad(uTexture[6], vTexCoord[6], dFdx(vTexCoordCenter[6]), dFdy(vTexCoordCenter[6]))[int(uMaterialChannels.w)];
    bool masked = uMaterialAlpha.x > 1.5 && uMaterialAlpha.x < 2.5;
    vec3 dx = dFdx(vShadowReceiverPosition), dy = dFdy(vShadowReceiverPosition);
    vec3 normal = PbrNormal(dx, dy);
    vec3 color = base.rgb;
    if(uMaterialParameters.x < 1.5)
    {
        float roughness = uMaterialEmissiveRoughness.w;
        float metallic = uMaterialParameters.y;
        float occlusion = 1.0;
        if(uTextureStage[2].z > 0.5)
            roughness *= textureGrad(uTexture[2], vTexCoord[2], dFdx(vTexCoordCenter[2]), dFdy(vTexCoordCenter[2]))[int(uMaterialChannels.x)];
        if(uTextureStage[3].z > 0.5)
            metallic *= textureGrad(uTexture[3], vTexCoord[3], dFdx(vTexCoordCenter[3]), dFdy(vTexCoordCenter[3]))[int(uMaterialChannels.y)];
        if(uTextureStage[4].z > 0.5)
            occlusion = mix(1.0, textureGrad(uTexture[4], vTexCoord[4], dFdx(vTexCoordCenter[4]), dFdy(vTexCoordCenter[4]))[int(uMaterialChannels.z)], uMaterialParameters.w);
        roughness = clamp(roughness, 0.045, 1.0); metallic = PbrSaturate(metallic);
        vec3 view = PbrUnit(uCameraPosition.xyz - vec3(uShadowReceiverOriginX, uShadowReceiverOriginY, uShadowReceiverOriginZ) - vShadowReceiverPosition);
        vec3 f0 = mix(vec3(0.04), base.rgb, metallic);
        // Uniform ambient approximation; no reflection probe is implied.
        color = uEnvironmentAmbient.rgb * (base.rgb * (1.0 - metallic) * (1.0 - f0) +
            f0 * (1.0 - 0.5 * roughness)) * occlusion;
        float shadow = EvaluateDirectionalShadowCore(masked && base.a < uMaterialAlpha.y, false);
        color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(uEnvironmentToSun.xyz)) *
            uEnvironmentSunlight.rgb * shadow;
        vec3 geometric = PbrUnit(cross(dx, dy));
        for(int i = 0; i < 8; ++i)
        {
            if(i >= int(uPointLightParameters.x + 0.5)) break;
            vec3 offset = vShadowReceiverPosition - (uPointLightPositionRange[i].xyz - vec3(uShadowReceiverOriginX, uShadowReceiverOriginY, uShadowReceiverOriginZ));
            float attenuation = max(1.0 - dot(offset, offset) * uPointLightPositionRange[i].w, 0.0);
            int slot = int(uPointLightShadowSlots[i / 4][i % 4]);
            if(attenuation > 0.0 && slot >= 0 && slot < int(uPointShadowParameters.x))
                attenuation *= PointShadowVisibility(slot, offset, geometric);
            color += PbrBrdf(base.rgb, metallic, roughness, normal, view, PbrUnit(-offset)) *
                uPointLightColor[i].rgb / 255.0 * attenuation;
        }
    }
    vec3 emission = uMaterialEmissiveRoughness.rgb;
    if(uTextureStage[5].z > 0.5) emission *= textureGrad(uTexture[5], vTexCoord[5], dFdx(vTexCoordCenter[5]), dFdy(vTexCoordCenter[5])).rgb;
    if(masked && base.a < uMaterialAlpha.y) discard;
    // OPAQUE and MASK never blend with the destination through source alpha.
    if(uMaterialAlpha.x < 2.5) base.a = 1.0;
    return vec4(mix(PbrEncode(color + emission), uFogColor.rgb, vFogAmount), base.a);
}
