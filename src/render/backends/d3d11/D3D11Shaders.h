#pragma once

#include <d3d11.h>

#include "render/shared/CompiledShader.h"

namespace Priston::Render
{
// Programs built by PristonShaderCompiler take each vertex attribute from the
// TEXCOORD semantic whose index is the attribute's location in the source.
inline D3D11_INPUT_ELEMENT_DESC D3D11VertexElement(UINT location, DXGI_FORMAT format, UINT offset)
{
    return {"TEXCOORD", location, format, 0, offset, D3D11_INPUT_PER_VERTEX_DATA, 0};
}

bool CreateD3D11VertexShader(ID3D11Device *device, const CompiledShader &shader, ID3D11VertexShader **result);
bool CreateD3D11PixelShader(ID3D11Device *device, const CompiledShader &shader, ID3D11PixelShader **result);
bool CreateD3D11InputLayout(ID3D11Device *device, const CompiledShader &vertexShader,
    const D3D11_INPUT_ELEMENT_DESC *elements, UINT count, ID3D11InputLayout **result);
} // namespace Priston::Render
