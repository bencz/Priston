
uniform sampler2D uShadowAlphaTexture;
in vec2 vShadowTexCoord;
void main()
{
    if(uAlphaRef > 0.0 && texture(uShadowAlphaTexture, vShadowTexCoord).a < uAlphaRef)
        discard;
}
