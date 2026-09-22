// Version and shared material arithmetic are prepended by the shader owner.
out vec4 fragmentColor;
uniform sampler2D uTexture[8];
uniform vec4 uMaterialLayer[8];
uniform vec4 uOutlineColor;
uniform float uOutline;
uniform float uAlphaRef;
in vec4 vDiffuse;
in vec3 vSpecular;
in vec4 vFogColor;
in float vFogAmount;
in vec2 vUv[8];

void main()
{
    vec4 color = vDiffuse;
#define APPLY_STAGE(I) if(uMaterialLayer[I].z > 0.5) { \
        vec4 textureColor = uMaterialLayer[I].y > 0.5 ? texture(uTexture[I], vUv[I]) : vec4(1.0); \
        if(uOutline < 0.5) color.rgb = ApplyTextureOperation(uMaterialLayer[I].x, textureColor.rgb, color.rgb); \
        color.a *= textureColor.a; }
    APPLY_STAGE(0) APPLY_STAGE(1) APPLY_STAGE(2) APPLY_STAGE(3)
    APPLY_STAGE(4) APPLY_STAGE(5) APPLY_STAGE(6) APPLY_STAGE(7)
#undef APPLY_STAGE
    if(uOutline > 0.5) color.rgb *= uOutlineColor.rgb;
    color.rgb = min(color.rgb + vSpecular, vec3(1.0));
    if(color.a < uAlphaRef) discard;
    color.rgb = mix(color.rgb, vFogColor.rgb, clamp(vFogAmount, 0.0, 1.0));
    fragmentColor = color;
}
