#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "projected_interface.glsl"
#include "material.glsl"

layout(binding = 0) uniform sampler2D uTexture[8];
layout(location = 0) in vec4 vDiffuse;
layout(location = 1) in vec4 vSpecularFog;
layout(location = 2) in vec4 vFogColor;
layout(location = 3) in vec4 vUv01;
layout(location = 4) in vec4 vUv23;
layout(location = 5) in vec4 vUv45;
layout(location = 6) in vec4 vUv67;
layout(location = 0) out vec4 fragmentColor;

void main()
{
    vec4 color = vDiffuse;
#define APPLY_STAGE(I, UV) if(uMaterialLayer[I].z > 0.5) { \
        vec4 textureColor = uMaterialLayer[I].y > 0.5 ? texture(uTexture[I], UV) : vec4(1.0); \
        if(uOutline < 0.5) color.rgb = ApplyTextureOperation(uMaterialLayer[I].x, textureColor.rgb, color.rgb); \
        color.a *= textureColor.a; }
    APPLY_STAGE(0, vUv01.xy) APPLY_STAGE(1, vUv01.zw) APPLY_STAGE(2, vUv23.xy) APPLY_STAGE(3, vUv23.zw)
    APPLY_STAGE(4, vUv45.xy) APPLY_STAGE(5, vUv45.zw) APPLY_STAGE(6, vUv67.xy) APPLY_STAGE(7, vUv67.zw)
#undef APPLY_STAGE
    if(uOutline > 0.5) color.rgb *= uOutlineColor.rgb;
    color.rgb = saturate(color.rgb + vSpecularFog.rgb);
    if(color.a < uAlphaRef) discard;
    color.rgb = mix(color.rgb, vFogColor.rgb, saturate(vSpecularFog.w));
    fragmentColor = uOutputLinear > 0.5 ? vec4(SrgbToLinear(color.rgb), color.a) : color;
}
