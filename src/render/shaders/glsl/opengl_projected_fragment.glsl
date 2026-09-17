#version 330 core
out vec4 fragmentColor;
uniform sampler2D uTexture[8];
uniform vec4 uColorState[8];
uniform vec4 uAlphaState[8];
uniform vec4 uTextureFactor;
uniform float uAlphaRef;
in vec4 vDiffuse;
in vec3 vSpecular;
in vec4 vFogColor;
in float vFogAmount;
in vec2 vUv[8];

vec4 SelectArgument(float encoded, vec4 textureColor, vec4 currentColor)
{
    int value = int(encoded + 0.5);
    int argument = value & 3;
    vec4 selected = currentColor;
    if(argument == 0) selected = vDiffuse;
    else if(argument == 2) selected = textureColor;
    else if(argument == 3) selected = uTextureFactor;
    if((value & 4) != 0) selected = vec4(1.0) - selected;
    if((value & 8) != 0) selected = vec4(selected.a);
    return selected;
}

vec3 ApplyColor(float encoded, vec3 argument1, vec3 argument2)
{
    int operation = int(encoded + 0.5);
    vec3 result = argument1 * argument2;
    if(operation == 1) result = argument1;
    else if(operation == 2) result = argument2;
    else if(operation == 4) result = argument1 * argument2 * 2.0;
    else if(operation == 5) result = argument1 * argument2 * 4.0;
    else if(operation == 6) result = argument1 + argument2;
    else if(operation == 7) result = argument1 + argument2 - vec3(0.5);
    else if(operation == 8) result = (argument1 + argument2 - vec3(0.5)) * 2.0;
    else if(operation == 9) result = argument1 - argument2;
    return clamp(result, vec3(0.0), vec3(1.0));
}

float ApplyAlpha(float encoded, float argument1, float argument2)
{
    int operation = int(encoded + 0.5);
    float result = argument1 * argument2;
    if(operation == 1) result = argument1;
    else if(operation == 2) result = argument2;
    else if(operation == 4) result = argument1 * argument2 * 2.0;
    else if(operation == 5) result = argument1 * argument2 * 4.0;
    else if(operation == 6) result = argument1 + argument2;
    else if(operation == 7) result = argument1 + argument2 - 0.5;
    else if(operation == 8) result = (argument1 + argument2 - 0.5) * 2.0;
    else if(operation == 9) result = argument1 - argument2;
    return clamp(result, 0.0, 1.0);
}

void ApplyStage(inout vec4 currentColor, vec4 textureColor, vec4 colorState, vec4 alphaState)
{
    vec4 color1 = SelectArgument(colorState.y, textureColor, currentColor);
    vec4 color2 = SelectArgument(colorState.z, textureColor, currentColor);
    vec4 alpha1 = SelectArgument(alphaState.y, textureColor, currentColor);
    vec4 alpha2 = SelectArgument(alphaState.z, textureColor, currentColor);
    currentColor.rgb = ApplyColor(colorState.x, color1.rgb, color2.rgb);
    if(int(alphaState.x + 0.5) != 0)
        currentColor.a = ApplyAlpha(alphaState.x, alpha1.a, alpha2.a);
}

void main()
{
    vec4 color = vDiffuse;
#define APPLY_STAGE(I) if(uColorState[I].w > 0.5) { \
        vec4 textureColor = uAlphaState[I].w > 0.5 ? texture(uTexture[I], vUv[I]) : vec4(1.0); \
        ApplyStage(color, textureColor, uColorState[I], uAlphaState[I]); }
    APPLY_STAGE(0) APPLY_STAGE(1) APPLY_STAGE(2) APPLY_STAGE(3)
    APPLY_STAGE(4) APPLY_STAGE(5) APPLY_STAGE(6) APPLY_STAGE(7)
#undef APPLY_STAGE
    color.rgb = min(color.rgb + vSpecular, vec3(1.0));
    if(color.a < uAlphaRef) discard;
    color.rgb = mix(color.rgb, vFogColor.rgb, clamp(vFogAmount, 0.0, 1.0));
    fragmentColor = color;
}
