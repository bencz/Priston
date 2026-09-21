
vec3 ApplyTextureOperation(float encoded, vec3 textureColor, vec3 currentColor)
{
    int operation = int(encoded + 0.5);
    vec3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0;
    else if(operation == 4) result = textureColor * currentColor * 4.0;
    else if(operation == 5) result = textureColor + currentColor;
    else if(operation == 6) result = textureColor + currentColor - vec3(0.5);
    else if(operation == 7) result = (textureColor + currentColor - vec3(0.5)) * 2.0;
    else if(operation == 8) result = textureColor - currentColor;
    return clamp(result, vec3(0.0), vec3(1.0));
}

void main()
{
    vec4 color = vDiffuse;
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
#define APPLY_STAGE(I) if (uTextureStage[I].z > 0.5) { \
        vec4 sampleColor = textureGrad(uTexture[I], vTexCoord[I], \
            dFdx(vTexCoordCenter[I]), dFdy(vTexCoordCenter[I])); \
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
