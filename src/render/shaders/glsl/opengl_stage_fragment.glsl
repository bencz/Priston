

void main()
{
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
    else if(uPointLightParameters.y > 0.5 && uPointLightParameters.x > 0.5)
    {
        vec4 local = EvaluateShadowedPointLights(vShadowReceiverPosition, vShadingNormal);
        vec4 light = vLegacyLight + local;
        color = clamp(light / 255.0, 0.0, 1.0) * (1.0 - vColorClipLevel);
        specular = mix(clamp((light.rgb - vec3(256.0)) / 255.0, 0.0, 1.0),
            uColorClipTarget.rgb, vColorClipLevel);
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
