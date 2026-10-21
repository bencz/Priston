#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "ui_interface.glsl"

layout(binding = 0) uniform sampler2D uTexture;
layout(location = 0) in vec2 vTexCoord;
layout(location = 1) in vec4 vColor;
layout(location = 2) in vec4 vSpecular;
layout(location = 3) in vec4 vFogColor;
layout(location = 4) in float vFogAmount;
layout(location = 0) out vec4 fragmentColor;

void main()
{
    vec4 color = vColor;
    if(uUseTexture > 0.5)
        color *= texture(uTexture, vTexCoord);
    color.rgb = saturate(color.rgb + vSpecular.rgb);
    if(color.a < uAlphaRef) discard;
    color.rgb = mix(color.rgb, vFogColor.rgb, saturate(vFogAmount));
    fragmentColor = uOutputLinear > 0.5 ? vec4(SrgbToLinear(color.rgb), color.a) : color;
}
