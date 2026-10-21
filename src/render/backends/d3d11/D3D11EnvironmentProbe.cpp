#include "render/backends/d3d11/D3D11EnvironmentProbe.h"
#include "render/CompiledShaders.h"
#include "render/backends/d3d11/D3D11Shaders.h"
#include "render/shared/PassConstants.h"

#include <cstring>
#include <vector>

#include "core/diagnostics/Log.h"

namespace
{
	template <typename T> void SafeRelease(T **value)
	{
		if (value && *value)
		{
			(*value)->Release();
			*value = nullptr;
		}
	}
}

namespace Priston
{
namespace Render
{
	bool D3D11EnvironmentProbe::CreateCube(ID3D11Device *device, int size, unsigned mips, DXGI_FORMAT storage,
		DXGI_FORMAT target, DXGI_FORMAT view, bool generateMips, ID3D11Texture2D **texture,
		ID3D11RenderTargetView **targets, ID3D11ShaderResourceView **shaderView)
	{
		D3D11_TEXTURE2D_DESC description = {};
		description.Width = description.Height = static_cast<UINT>(size);
		description.MipLevels = mips;
		description.ArraySize = 6;
		description.Format = storage;
		description.SampleDesc.Count = 1;
		description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		description.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE | (generateMips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0);
		if (FAILED(device->CreateTexture2D(&description, nullptr, texture)))
			return false;
		// With generated mips only level 0 is rendered; otherwise every level is.
		const unsigned targetMips = generateMips ? 1 : mips;
		for (unsigned face = 0; face < 6; ++face)
			for (unsigned mip = 0; mip < targetMips; ++mip)
			{
				D3D11_RENDER_TARGET_VIEW_DESC targetView = {};
				targetView.Format = target;
				targetView.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
				targetView.Texture2DArray.MipSlice = mip;
				targetView.Texture2DArray.FirstArraySlice = face;
				targetView.Texture2DArray.ArraySize = 1;
				if (FAILED(device->CreateRenderTargetView(*texture, &targetView, &targets[face * targetMips + mip])))
					return false;
			}
		D3D11_SHADER_RESOURCE_VIEW_DESC resourceView = {};
		resourceView.Format = view;
		resourceView.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
		resourceView.TextureCube.MipLevels = mips;
		return SUCCEEDED(device->CreateShaderResourceView(*texture, &resourceView, shaderView));
	}

	bool D3D11EnvironmentProbe::Initialize(ID3D11Device *device, bool depth)
	{
		Shutdown();
		if (!device) return false;
		captureMips_ = 1;
		for (int size = kEnvironmentCubeSize; size > 1; size /= 2) ++captureMips_;
		bool ok = CreateCube(device, kEnvironmentCubeSize, captureMips_, DXGI_FORMAT_R16G16B16A16_FLOAT,
				DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT, true, &capture_, captureTargets_, &captureView_) &&
			CreateCube(device, kEnvironmentCubeSize, kEnvironmentSpecularMips, DXGI_FORMAT_R16G16B16A16_FLOAT,
				DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT, false, &specular_, specularTargets_,
				&specularView_) &&
			CreateCube(device, kEnvironmentIrradianceSize, 1, DXGI_FORMAT_R16G16B16A16_FLOAT,
				DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT, false, &irradiance_, irradianceTargets_,
				&irradianceView_);

		if (ok)
		{
			const auto table = BuildEnvironmentBrdf(kEnvironmentBrdfSize);
			D3D11_TEXTURE2D_DESC description = {};
			description.Width = description.Height = kEnvironmentBrdfSize;
			description.MipLevels = description.ArraySize = 1;
			description.Format = DXGI_FORMAT_R16G16_FLOAT;
			description.SampleDesc.Count = 1;
			description.Usage = D3D11_USAGE_IMMUTABLE;
			description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			const D3D11_SUBRESOURCE_DATA data{table.data(), static_cast<UINT>(kEnvironmentBrdfSize * 4), 0};
			ok = SUCCEEDED(device->CreateTexture2D(&description, &data, &brdf_)) &&
				SUCCEEDED(device->CreateShaderResourceView(brdf_, nullptr, &brdfView_));
		}
		if (ok)
		{
			D3D11_SAMPLER_DESC sampler = {};
			sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
			sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
			sampler.MaxLOD = D3D11_FLOAT32_MAX;
			D3D11_BUFFER_DESC buffer = {};
			buffer.ByteWidth = sizeof(EnvironmentShaderConstants);
			buffer.Usage = D3D11_USAGE_DEFAULT;
			buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			D3D11_RASTERIZER_DESC rasterizer = {};
			rasterizer.FillMode = D3D11_FILL_SOLID;
			rasterizer.CullMode = D3D11_CULL_NONE;
			rasterizer.DepthClipEnable = TRUE;
			D3D11_DEPTH_STENCIL_DESC depth = {};
			D3D11_BLEND_DESC blend = {};
			blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			ok = SUCCEEDED(device->CreateSamplerState(&sampler, &sampler_)) &&
				SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &constants_)) &&
				SUCCEEDED(device->CreateRasterizerState(&rasterizer, &rasterizer_)) &&
				SUCCEEDED(device->CreateDepthStencilState(&depth, &depthDisabled_)) &&
				SUCCEEDED(device->CreateBlendState(&blend, &opaque_));
		}
		if (ok && depth)
		{
			D3D11_TEXTURE2D_DESC description = {};
			description.Width = description.Height = kEnvironmentCubeSize;
			description.MipLevels = description.ArraySize = 1;
			description.Format = DXGI_FORMAT_D32_FLOAT;
			description.SampleDesc.Count = 1;
			description.BindFlags = D3D11_BIND_DEPTH_STENCIL;
			ok = SUCCEEDED(device->CreateTexture2D(&description, nullptr, &depth_)) &&
				SUCCEEDED(device->CreateDepthStencilView(depth_, nullptr, &depthTarget_));
		}
		ok = ok && CreateD3D11VertexShader(device, CompiledShaders::FullscreenVertex, &filterVertexShader_) &&
			CreateD3D11PixelShader(device, CompiledShaders::EnvironmentFragment, &filterPixelShader_);
		if (!ok)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 environment probe initialization failed; ambient stays uniform");
			Shutdown();
		}
		return ok;
	}

	void D3D11EnvironmentProbe::Shutdown()
	{
		for (auto &target : captureTargets_) SafeRelease(&target);
		for (auto &target : specularTargets_) SafeRelease(&target);
		for (auto &target : irradianceTargets_) SafeRelease(&target);
		SafeRelease(&captureView_);
		SafeRelease(&capture_);
		SafeRelease(&specularView_);
		SafeRelease(&specular_);
		SafeRelease(&irradianceView_);
		SafeRelease(&irradiance_);
		SafeRelease(&brdfView_);
		SafeRelease(&brdf_);
		SafeRelease(&sampler_);
		SafeRelease(&depthTarget_);
		SafeRelease(&depth_);
		SafeRelease(&filterVertexShader_);
		SafeRelease(&filterPixelShader_);
		SafeRelease(&constants_);
		SafeRelease(&rasterizer_);
		SafeRelease(&depthDisabled_);
		SafeRelease(&opaque_);
		captureMips_ = 0;
	}

	void D3D11EnvironmentProbe::BeginCapture(ID3D11DeviceContext *context)
	{
		savedViewports_ = savedScissors_ = 1;
		context->RSGetViewports(&savedViewports_, &savedViewport_);
		context->RSGetScissorRects(&savedScissors_, &savedScissor_);
	}

	void D3D11EnvironmentProbe::BeginFace(ID3D11DeviceContext *context, unsigned face, const float clearColor[4])
	{
		// The stage draws read the probes at t12-t15.
		ID3D11ShaderResourceView *none[4] = {};
		context->PSSetShaderResources(12, 4, none);
		context->OMSetRenderTargets(1, &captureTargets_[face % 6], depthTarget_);
		if (depthTarget_)
			context->ClearDepthStencilView(depthTarget_, D3D11_CLEAR_DEPTH, 1.0f, 0);
		const D3D11_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(kEnvironmentCubeSize),
			static_cast<float>(kEnvironmentCubeSize), 0.0f, 1.0f};
		const D3D11_RECT scissor{0, 0, kEnvironmentCubeSize, kEnvironmentCubeSize};
		context->RSSetViewports(1, &viewport);
		context->RSSetScissorRects(1, &scissor);
		context->ClearRenderTargetView(captureTargets_[face % 6], clearColor);
	}

	void D3D11EnvironmentProbe::EndCapture(ID3D11DeviceContext *context)
	{
		context->OMSetRenderTargets(0, nullptr, nullptr);
		if (savedViewports_) context->RSSetViewports(1, &savedViewport_);
		if (savedScissors_) context->RSSetScissorRects(1, &savedScissor_);
	}

	void D3D11EnvironmentProbe::Pass(ID3D11DeviceContext *context, ID3D11RenderTargetView *target, int size,
		unsigned face, float roughness, float pass)
	{
		const EnvironmentShaderConstants constants{{static_cast<float>(face), roughness, static_cast<float>(captureMips_), pass},
			{static_cast<float>(size), static_cast<float>(kEnvironmentCubeSize), 0.0f, 0.0f}};
		context->UpdateSubresource(constants_, 0, nullptr, &constants, 0, 0);
		context->OMSetRenderTargets(1, &target, nullptr);
		const D3D11_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(size), static_cast<float>(size), 0.0f, 1.0f};
		context->RSSetViewports(1, &viewport);
		context->Draw(3, 0);
	}

	void D3D11EnvironmentProbe::Filter(ID3D11DeviceContext *context)
	{
		context->OMSetRenderTargets(0, nullptr, nullptr);
		context->GenerateMips(captureView_);
		ID3D11ShaderResourceView *none[4] = {};
		context->PSSetShaderResources(12, 4, none);
		ID3D11Buffer *nullBuffer = nullptr;
		UINT stride = 0, offset = 0;
		const float blendFactor[4] = {};
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->IASetVertexBuffers(0, 1, &nullBuffer, &stride, &offset);
		context->VSSetShader(filterVertexShader_, nullptr, 0);
		context->PSSetShader(filterPixelShader_, nullptr, 0);
		context->PSSetConstantBuffers(0, 1, &constants_);
		context->PSSetSamplers(0, 1, &sampler_);
		context->PSSetShaderResources(0, 1, &captureView_);
		context->RSSetState(rasterizer_);
		context->OMSetDepthStencilState(depthDisabled_, 0);
		context->OMSetBlendState(opaque_, blendFactor, 0xffffffff);
		for (unsigned mip = 0; mip < kEnvironmentSpecularMips; ++mip)
			for (unsigned face = 0; face < 6; ++face)
				Pass(context, specularTargets_[face * kEnvironmentSpecularMips + mip], kEnvironmentCubeSize >> mip, face,
					static_cast<float>(mip) / (kEnvironmentSpecularMips - 1), 0.0f);
		for (unsigned face = 0; face < 6; ++face)
			Pass(context, irradianceTargets_[face], kEnvironmentIrradianceSize, face, 0.0f, 1.0f);
		ID3D11ShaderResourceView *nullView = nullptr;
		context->PSSetShaderResources(0, 1, &nullView);
		context->OMSetRenderTargets(0, nullptr, nullptr);
		if (savedViewports_) context->RSSetViewports(1, &savedViewport_);
		if (savedScissors_) context->RSSetScissorRects(1, &savedScissor_);
	}
}
}
