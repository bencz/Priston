// ProjectedConstants mirrors ProjectedShaderConstants (render/shared/ProjectedMaterial.h).
layout(std140, binding = 0) uniform ProjectedConstants
{
    mat4 uOrtho;
    vec4 uOutlineColor;
    // x operation, y has texture, z enabled.
    vec4 uMaterialLayer[8];
    float uAlphaRef;
    float uOutline;
    // One when the target is the linear high-dynamic-range scene.
    float uOutputLinear;
    float uProjectedPadding;
};
