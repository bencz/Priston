// Authored RGB layer operations shared by world and projected materials.
// Operation ordinals mirror TextureOperation, not serialized asset codes.
vec3 ApplyTextureOperation(float encoded, vec3 textureColor, vec3 currentColor)
{
    int operation = int(encoded + 0.5);
    vec3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0;
    else if(operation == 4) result = textureColor * currentColor * 4.0;
    else if(operation == 5) result = textureColor + currentColor;
    else if(operation == 6) result = textureColor + currentColor - vec3(0.5);
    else if(operation == 7) result = (textureColor + currentColor - vec3(0.5)) * 2.0;
    else if(operation == 8) result = textureColor - currentColor;
    return clamp(result, vec3(0.0), vec3(1.0));
}
