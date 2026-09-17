#version 330 core
out vec4 fragmentColor;
uniform sampler2D uTexture;
uniform float uUseTexture;
uniform float uAlphaRef;
in vec2 vTexCoord;
in vec4 vColor;
in vec4 vSpecular;
in vec4 vFogColor;
in float vFogAmount;
void main()
{
    vec4 color = vColor;
    if(uUseTexture > 0.5)
        color *= texture(uTexture, vTexCoord);
    color.rgb = clamp(color.rgb + vSpecular.rgb, 0.0, 1.0);
    if(color.a < uAlphaRef) discard;
    color.rgb = mix(color.rgb, vFogColor.rgb, clamp(vFogAmount, 0.0, 1.0));
    fragmentColor = color;
}
