#include "render/backends/d3d11/D3D11Shaders.h"

#include "core/diagnostics/Log.h"

namespace Priston::Render
{
bool CreateD3D11VertexShader(ID3D11Device *device, const CompiledShader &shader, ID3D11VertexShader **result)
{
    const HRESULT hr = device ? device->CreateVertexShader(shader.code, shader.size, nullptr, result) : E_POINTER;
    if (FAILED(hr))
        Log::getInstance()->output(LOG_ERROR, "CreateVertexShader %s failed: 0x%08X", shader.name, hr);
    return SUCCEEDED(hr);
}

bool CreateD3D11PixelShader(ID3D11Device *device, const CompiledShader &shader, ID3D11PixelShader **result)
{
    const HRESULT hr = device ? device->CreatePixelShader(shader.code, shader.size, nullptr, result) : E_POINTER;
    if (FAILED(hr))
        Log::getInstance()->output(LOG_ERROR, "CreatePixelShader %s failed: 0x%08X", shader.name, hr);
    return SUCCEEDED(hr);
}

bool CreateD3D11InputLayout(ID3D11Device *device, const CompiledShader &vertexShader,
    const D3D11_INPUT_ELEMENT_DESC *elements, UINT count, ID3D11InputLayout **result)
{
    const HRESULT hr = device ? device->CreateInputLayout(elements, count, vertexShader.code, vertexShader.size, result)
                              : E_POINTER;
    if (FAILED(hr))
        Log::getInstance()->output(LOG_ERROR, "CreateInputLayout %s failed: 0x%08X", vertexShader.name, hr);
    return SUCCEEDED(hr);
}
} // namespace Priston::Render
