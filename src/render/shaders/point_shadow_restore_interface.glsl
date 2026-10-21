// RestoreConstants mirrors PointShadowRestoreConstants (render/shared/PassConstants.h).
layout(std140, binding = 3) uniform RestoreConstants
{
    // Rectangle in normalized device coordinates (x0, y0, x1, y1).
    vec4 uRestoreRect;
    // x is the atlas slice of the face.
    uvec4 uRestoreSlice;
};
