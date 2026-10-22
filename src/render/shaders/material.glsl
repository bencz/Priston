// Authored RGB layer operations shared by world and projected materials.
// Operation ordinals mirror TextureOperation, not serialized asset codes.
// additiveLight scales what the additive operations (5-7: the classic shine
// and glow layers) add, so that they follow the light the surface receives.
vec3 ApplyTextureOperation(float encoded, vec3 textureColor, vec3 currentColor, float additiveLight)
{
    int operation = int(encoded + 0.5);
    vec3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0;
    else if(operation == 4) result = textureColor * currentColor * 4.0;
    else if(operation == 5) result = textureColor * additiveLight + currentColor;
    else if(operation == 6) result = (textureColor - vec3(0.5)) * additiveLight + currentColor;
    else if(operation == 7) result = ((textureColor - vec3(0.5)) * additiveLight + currentColor) * 2.0;
    else if(operation == 8) result = textureColor - currentColor;
    return saturate(result);
}
vec3 ApplyTextureOperation(float encoded, vec3 textureColor, vec3 currentColor)
{
    return ApplyTextureOperation(encoded, textureColor, currentColor, 1.0);
}
