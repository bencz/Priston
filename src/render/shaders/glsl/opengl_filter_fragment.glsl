#version 330 core
out vec4 fragmentColor;
uniform sampler2D primaryTexture;
uniform sampler2D secondaryTexture;
uniform vec4 controls;
uniform int passMode;
in vec2 uv;

vec4 alphaComposite(vec4 destination, vec4 source, float vertexAlpha)
{
    vec4 modulated = vec4(source.rgb, source.a * vertexAlpha);
    return modulated * modulated.a + destination * (1.0 - modulated.a);
}

void main()
{
    vec4 primary = texture(primaryTexture, uv);
    if(passMode == 1)
    {
        fragmentColor = alphaComposite(texture(secondaryTexture, uv),
            primary, controls.x);
        return;
    }
    if(passMode == 2)
    {
        vec2 texel = controls.zw;
        const float quarterAlpha = 63.0 / 255.0;
        vec4 sampleColor = texture(secondaryTexture, uv + vec2(texel.x, 0.0));
        vec4 blurred = vec4(sampleColor.rgb, sampleColor.a * quarterAlpha);
        blurred = alphaComposite(blurred,
            texture(secondaryTexture, uv + vec2(0.0, texel.y)), quarterAlpha);
        blurred = alphaComposite(blurred,
            texture(secondaryTexture, uv - vec2(texel.x, 0.0)), quarterAlpha);
        blurred = alphaComposite(blurred,
            texture(secondaryTexture, uv - vec2(0.0, texel.y)), quarterAlpha);
        fragmentColor = alphaComposite(blurred, primary, controls.y);
        return;
    }
    fragmentColor = primary;
}
