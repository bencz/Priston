// UiConstants mirrors UiShaderConstants (render/shared/PassConstants.h).
layout(std140, binding = 0) uniform UiConstants
{
    mat4 uOrtho;
    float uUseTexture;
    float uAlphaRef;
    // One for screen triangles inside the linear high-dynamic-range scene; zero
    // for the interface drawn over the presented image.
    float uOutputLinear;
    float uUiPadding;
};
