
uniform sampler2D uShadowAlphaTexture;
uniform sampler2D uShadowOpacityTexture;
in vec2 vShadowTexCoord;
in vec2 vShadowOpacityCoord;
in float vShadowAlpha;
void main()
{
    if(uAlphaRef > 0.0)
    {
        float alpha;
        if(uMaterialParameters.x > 0.5)
        {
            alpha = uMaterialBaseColor.a * vShadowAlpha;
            if(uTextureStage[0].z > 0.5) alpha *= texture(uShadowAlphaTexture, vShadowTexCoord).a;
            if(uTextureStage[6].z > 0.5) alpha *= texture(uShadowOpacityTexture, vShadowOpacityCoord)[int(uMaterialChannels.w)];
        }
        else alpha = texture(uShadowAlphaTexture, vShadowTexCoord).a;
        if(alpha < uAlphaRef) discard;
    }
}
