// Restores the static depth of one point-shadow face inside a rectangle given
// in normalized device coordinates (x0, y0, x1, y1).
cbuffer RestoreConstants : register(b3)
{
    float4 restoreRect;
    uint4 restoreSlice;
};
Texture2DArray<float> staticDepth : register(t12);

float4 VSRestore(uint vertex : SV_VertexID) : SV_Position
{
    float2 corner = float2(vertex & 1, vertex >> 1);
    return float4(lerp(restoreRect.xy, restoreRect.zw, corner), 0.0f, 1.0f);
}

float PSRestore(float4 position : SV_Position) : SV_Depth
{
    return staticDepth.Load(int4(int2(position.xy), restoreSlice.x, 0));
}
