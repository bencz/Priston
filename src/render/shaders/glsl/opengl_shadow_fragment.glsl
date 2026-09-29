
uniform sampler2D uShadowAlphaTexture;
in vec2 vShadowTexCoord;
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
        }
        else alpha = texture(uShadowAlphaTexture, vShadowTexCoord).a;
        if(alpha < uAlphaRef) discard;
    }
}
