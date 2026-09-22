// Authored RGB layer operations shared by world and projected materials.
// Operation ordinals mirror TextureOperation, not serialized asset codes.
float3 ApplyTextureOperation(float encoded, float3 textureColor, float3 currentColor)
{
    int operation = int(encoded + 0.5f);
    float3 result = textureColor * currentColor;
    if(operation == 1) result = textureColor;
    else if(operation == 2) result = currentColor;
    else if(operation == 3) result = textureColor * currentColor * 2.0f;
    else if(operation == 4) result = textureColor * currentColor * 4.0f;
    else if(operation == 5) result = textureColor + currentColor;
    else if(operation == 6) result = textureColor + currentColor - 0.5f;
    else if(operation == 7) result = (textureColor + currentColor - 0.5f) * 2.0f;
    else if(operation == 8) result = textureColor - currentColor;
    return saturate(result);
}
