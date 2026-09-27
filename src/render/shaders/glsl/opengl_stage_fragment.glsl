

// LOD cross-fade: the same ordered 4x4 dither as LodDitherKeeps in StageLod.cpp.
bool LodDitherKeeps(uvec2 pixel, float dither)
{
    const float kRank[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
        3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    float rank = (kRank[(pixel.y & 3u) * 4u + (pixel.x & 3u)] + 0.5) / 16.0;
    return dither > 0.0 ? rank < dither : rank >= -dither;
}

void main()
{
    if(uLodParameters.x != 0.0 && !LodDitherKeeps(uvec2(gl_FragCoord.xy), uLodParameters.x))
        discard;
    vec4 color = vDiffuse;
    if(uActorOutlineOffset.w > 0.5)
    {
        if(uTextureStage[0].z > 0.5)
        {
            ivec2 size = textureSize(uTexture[0], 0);
            ivec2 texel = min(ivec2(fract(vTexCoord[0]) * vec2(size)), size - ivec2(1));
            color.a *= texelFetch(uTexture[0], texel, 0).a;
        }
        color.rgb *= uActorOutlineColor.rgb;
        if(color.a < uAlphaRef) discard;
        fragmentColor = vec4(mix(color.rgb, uFogColor.rgb, vFogAmount), color.a);
        return;
    }
    if(uMaterialParameters.x > 0.5)
    {
        fragmentColor = ShadePbr();
        return;
    }
    vec3 specular = vSpecular;
    if(uEnvironmentAmbient.w > 0.5)
    {
        float sunlight = EvaluateDirectionalShadow(false);
        vec4 light = vLegacyLight;
        light.rgb *= uEnvironmentAmbient.rgb + uEnvironmentSunlight.rgb * sunlight;
        light += uPointLightParameters.y > 0.5 ?
            EvaluateShadowedPointLights(vShadowReceiverPosition, vShadingNormal) : vDiffuse;
        color = clamp(light / 255.0, 0.0, 1.0) * (1.0 - vColorClipLevel);
        specular = mix(clamp((light.rgb - vec3(256.0)) / 255.0, 0.0, 1.0),
            uColorClipTarget.rgb, vColorClipLevel);
    }
    else if(uPointLightParameters.y > 0.5 && (uPointLightParameters.x > 0.5 || uLightClusterParameters.x > 0.0))
    {
        vec4 local = EvaluateShadowedPointLights(vShadowReceiverPosition, vShadingNormal);
        // Where no clustered lamp reaches, keep the interpolated vertex light.
        if(uLightClusterParameters.x <= 0.0 || any(notEqual(local, vec4(0.0))))
        {
            vec4 light = vLegacyLight + local;
            color = clamp(light / 255.0, 0.0, 1.0) * (1.0 - vColorClipLevel);
            specular = mix(clamp((light.rgb - vec3(256.0)) / 255.0, 0.0, 1.0),
                uColorClipTarget.rgb, vColorClipLevel);
        }
    }
    // SetD3DRendState uses TEXTURE as argument 1 and CURRENT as argument 2.
    // Preserve every operation accepted by the legacy material file contract;
    // alpha remains MODULATE exactly as configured by smRender.
    // Constant UVs have no minification footprint. Sample level zero explicitly:
    // zero gradients with anisotropy can otherwise produce black texels on Mesa.
#define APPLY_STAGE(I) if (uTextureStage[I].z > 0.5) { \
        vec2 dx = dFdx(vTexCoordCenter[I]), dy = dFdy(vTexCoordCenter[I]); \
        vec4 sampleColor = dot(dx, dx) + dot(dy, dy) == 0.0 \
            ? textureLod(uTexture[I], vTexCoord[I], 0.0) \
            : textureGrad(uTexture[I], vTexCoord[I], dx, dy); \
        color.rgb = ApplyTextureOperation(uTextureStage[I].w, sampleColor.rgb, color.rgb); \
        color.a *= sampleColor.a; }
    APPLY_STAGE(0)
    APPLY_STAGE(1)
    APPLY_STAGE(2)
    APPLY_STAGE(3)
    APPLY_STAGE(4)
    APPLY_STAGE(5)
    APPLY_STAGE(6)
    APPLY_STAGE(7)
#undef APPLY_STAGE
    color.rgb = clamp(color.rgb + specular, 0.0, 1.0);
    if(uEnvironmentAmbient.w <= 0.5)
    {
        float shadow = EvaluateDirectionalShadow(color.a < uAlphaRef);
        color.rgb *= mix(1.0, shadow, clamp(uShadowParameters.x, 0.0, 1.0));
    }
    if (color.a < uAlphaRef)
    {
        discard;
    }
    color.rgb = mix(color.rgb, uFogColor.rgb, vFogAmount);
    fragmentColor = color;
}
