#include "render/backends/d3d11/D3D11PointShadowAtlas.h"
#include "priston_render_shaders.h"

#include <algorithm>
#include <cstring>
#include <d3dcompiler.h>

#include "core/diagnostics/Log.h"

namespace
{
	template<typename T>
	void Release(T **object)
	{
		if(object && *object)
		{
			(*object)->Release();
			*object = nullptr;
		}
	}

	struct RestoreConstants
	{
		float rect[4];
		unsigned int slice[4];
	};
	static_assert(sizeof(RestoreConstants) == 32, "RestoreConstants no longer matches the HLSL constant buffer");
	constexpr UINT kRestoreConstantSlot = 3;
	constexpr UINT kRestoreDepthSlot = 12;

	ID3DBlob *CompileRestore(const char *entryPoint, const char *target)
	{
		const char *source = Priston::Render::EmbeddedShaders::d3d11_point_shadow_restore;
		UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
		ID3DBlob *code = nullptr, *errors = nullptr;
		if(FAILED(D3DCompile(source, std::strlen(source), "PointShadowRestore", nullptr, nullptr,
			entryPoint, target, flags, 0, &code, &errors)))
		{
			Log::getInstance()->output(LOG_ERROR, "D3DCompile point shadow restore %s failed: %s", entryPoint,
				errors ? static_cast<const char *>(errors->GetBufferPointer()) : "no diagnostics");
			Release(&code);
		}
		Release(&errors);
		return code;
	}
}

namespace Priston
{
namespace Render
{
	D3D11PointShadowAtlas::~D3D11PointShadowAtlas()
	{
		Shutdown();
	}

	bool D3D11PointShadowAtlas::CreateRestorePipeline(ID3D11Device *device)
	{
		ID3DBlob *vertex = CompileRestore("VSRestore", "vs_4_0");
		ID3DBlob *pixel = CompileRestore("PSRestore", "ps_4_0");
		bool created = vertex && pixel &&
			SUCCEEDED(device->CreateVertexShader(vertex->GetBufferPointer(), vertex->GetBufferSize(),
				nullptr, &restoreVertexShader_)) &&
			SUCCEEDED(device->CreatePixelShader(pixel->GetBufferPointer(), pixel->GetBufferSize(),
				nullptr, &restorePixelShader_));
		Release(&vertex);
		Release(&pixel);
		D3D11_BUFFER_DESC constants = {};
		constants.ByteWidth = sizeof(RestoreConstants);
		constants.Usage = D3D11_USAGE_DYNAMIC;
		constants.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		constants.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		D3D11_DEPTH_STENCIL_DESC depth = {};
		depth.DepthEnable = TRUE;
		depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
		depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
		D3D11_RASTERIZER_DESC rasterizer = {};
		rasterizer.FillMode = D3D11_FILL_SOLID;
		rasterizer.CullMode = D3D11_CULL_NONE;
		rasterizer.DepthClipEnable = TRUE;
		return created &&
			SUCCEEDED(device->CreateBuffer(&constants, nullptr, &restoreConstants_)) &&
			SUCCEEDED(device->CreateDepthStencilState(&depth, &restoreDepthState_)) &&
			SUCCEEDED(device->CreateRasterizerState(&rasterizer, &restoreRasterizer_));
	}

	bool D3D11PointShadowAtlas::Initialize(ID3D11Device *device, int resolution)
	{
		Shutdown();
		if(!device)
			return false;
		resolution_ = std::max(64, resolution);
		D3D11_TEXTURE2D_DESC texture = {};
		texture.Width = texture.Height = static_cast<UINT>(resolution_);
		texture.MipLevels = 1;
		texture.ArraySize = kSliceCount;
		texture.Format = DXGI_FORMAT_R32_TYPELESS;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
		D3D11_DEPTH_STENCIL_VIEW_DESC target = {};
		target.Format = DXGI_FORMAT_D32_FLOAT;
		target.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
		target.Texture2DArray.ArraySize = 1;
		D3D11_SHADER_RESOURCE_VIEW_DESC sample = {};
		sample.Format = DXGI_FORMAT_R32_FLOAT;
		sample.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
		sample.Texture2DArray.MipLevels = 1;
		sample.Texture2DArray.ArraySize = kSliceCount;
		bool created = CreateRestorePipeline(device);
		for(unsigned int layer = 0; created && layer < LayerCount; ++layer)
		{
			created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &textures_[layer])) &&
				SUCCEEDED(device->CreateShaderResourceView(textures_[layer], &sample, &views_[layer]));
			for(unsigned int slice = 0; created && slice < kSliceCount; ++slice)
			{
				target.Texture2DArray.FirstArraySlice = slice;
				created = SUCCEEDED(device->CreateDepthStencilView(textures_[layer], &target,
					&targets_[layer][slice]));
			}
		}
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 point shadow atlas allocation failed");
			Shutdown();
			return false;
		}
		ready_ = true;
		Log::getInstance()->output(LOG_DEBUG, "D3D11 point shadow atlas: face=%d slices=%u",
			resolution_, kSliceCount);
		return true;
	}

	void D3D11PointShadowAtlas::Shutdown()
	{
		for(auto &layer : targets_)
			for(auto &target : layer)
				Release(&target);
		for(auto &view : views_)
			Release(&view);
		for(auto &texture : textures_)
			Release(&texture);
		Release(&restoreVertexShader_);
		Release(&restorePixelShader_);
		Release(&restoreConstants_);
		Release(&restoreDepthState_);
		Release(&restoreRasterizer_);
		Release(&savedColorTarget_);
		Release(&savedDepthTarget_);
		ready_ = false;
		resolution_ = 0;
		passActive_ = false;
	}

	void D3D11PointShadowAtlas::BeginPass(ID3D11DeviceContext *context)
	{
		if(!ready_ || !context || passActive_)
			return;
		passActive_ = true;
		context->OMGetRenderTargets(1, &savedColorTarget_, &savedDepthTarget_);
		savedViewportCount_ = 1;
		context->RSGetViewports(&savedViewportCount_, &savedViewport_);
		ID3D11ShaderResourceView *empty[kDirectionalShadowCascadeCount + 1] = {};
		context->PSSetShaderResources(8, kDirectionalShadowCascadeCount + 1, empty);
		D3D11_VIEWPORT viewport = {};
		viewport.Width = viewport.Height = static_cast<float>(resolution_);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
	}

	void D3D11PointShadowAtlas::BeginStaticFace(ID3D11DeviceContext *context, unsigned int slot, unsigned int face)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
			return;
		auto *target = targets_[Static][PointShadowFaceSlice(slot, face)];
		context->OMSetRenderTargets(0, nullptr, target);
		context->ClearDepthStencilView(target, D3D11_CLEAR_DEPTH, 1.0f, 0);
	}

	void D3D11PointShadowAtlas::CopyStaticFace(ID3D11DeviceContext *context, unsigned int slot, unsigned int face)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
			return;
		const UINT slice = PointShadowFaceSlice(slot, face);
		// Depth resources allow only whole-subresource copies; each face is one.
		context->OMSetRenderTargets(0, nullptr, nullptr);
		context->CopySubresourceRegion(textures_[Composed], slice, 0, 0, 0, textures_[Static], slice, nullptr);
	}

	void D3D11PointShadowAtlas::RestoreStaticRect(ID3D11DeviceContext *context, unsigned int slot,
		unsigned int face, const PointShadowRect &rect)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount || rect.Empty())
			return;
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if(FAILED(context->Map(restoreConstants_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			return;
		RestoreConstants constants = {{rect.minimum[0], rect.minimum[1], rect.maximum[0], rect.maximum[1]},
			{PointShadowFaceSlice(slot, face), 0, 0, 0}};
		std::memcpy(mapped.pData, &constants, sizeof(constants));
		context->Unmap(restoreConstants_, 0);
		context->OMSetRenderTargets(0, nullptr, targets_[Composed][PointShadowFaceSlice(slot, face)]);
		context->OMSetDepthStencilState(restoreDepthState_, 0);
		context->RSSetState(restoreRasterizer_);
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
		context->VSSetShader(restoreVertexShader_, nullptr, 0);
		context->VSSetConstantBuffers(kRestoreConstantSlot, 1, &restoreConstants_);
		context->PSSetShader(restorePixelShader_, nullptr, 0);
		context->PSSetConstantBuffers(kRestoreConstantSlot, 1, &restoreConstants_);
		context->PSSetShaderResources(kRestoreDepthSlot, 1, &views_[Static]);
		context->Draw(4, 0);
		ID3D11ShaderResourceView *none = nullptr;
		context->PSSetShaderResources(kRestoreDepthSlot, 1, &none);
	}

	void D3D11PointShadowAtlas::BindComposedFace(ID3D11DeviceContext *context, unsigned int slot, unsigned int face)
	{
		if(!passActive_ || slot >= kPointShadowLightCount || face >= kPointShadowFaceCount)
			return;
		context->OMSetRenderTargets(0, nullptr, targets_[Composed][PointShadowFaceSlice(slot, face)]);
	}

	void D3D11PointShadowAtlas::EndPass(ID3D11DeviceContext *context)
	{
		if(!passActive_ || !context)
			return;
		context->OMSetRenderTargets(1, &savedColorTarget_, savedDepthTarget_);
		if(savedViewportCount_ > 0)
			context->RSSetViewports(1, &savedViewport_);
		Release(&savedColorTarget_);
		Release(&savedDepthTarget_);
		passActive_ = false;
	}
}
}
