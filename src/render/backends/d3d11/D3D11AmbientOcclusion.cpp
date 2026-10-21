#include "render/backends/d3d11/D3D11AmbientOcclusion.h"
#include "render/CompiledShaders.h"
#include "render/backends/d3d11/D3D11Shaders.h"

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
}

namespace Priston
{
namespace Render
{
	D3D11AmbientOcclusion::~D3D11AmbientOcclusion()
	{
		Shutdown();
	}

	bool D3D11AmbientOcclusion::Initialize(ID3D11Device *device)
	{
		Shutdown();
		if(!device)
			return false;
		D3D11_BUFFER_DESC buffer = {};
		buffer.ByteWidth = sizeof(AmbientOcclusionShaderConstants);
		buffer.Usage = D3D11_USAGE_DEFAULT;
		buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		D3D11_DEPTH_STENCIL_DESC depth = {};
		depth.DepthEnable = FALSE;
		depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
		D3D11_BLEND_DESC blend = {};
		blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
		D3D11_RASTERIZER_DESC rasterizer = {};
		rasterizer.FillMode = D3D11_FILL_SOLID;
		rasterizer.CullMode = D3D11_CULL_NONE;
		rasterizer.DepthClipEnable = TRUE;
		ID3D11VertexShader *vertexShader = nullptr;
		const bool created = CreateD3D11VertexShader(device, CompiledShaders::FullscreenVertex, &vertexShader) &&
			CreateD3D11PixelShader(device, CompiledShaders::AmbientOcclusionFragment, &occlusionShader_) &&
			CreateD3D11PixelShader(device, CompiledShaders::AmbientOcclusionFilterFragment, &filterShader_) &&
			SUCCEEDED(device->CreateBuffer(&buffer, nullptr, &constantBuffer_)) &&
			SUCCEEDED(device->CreateDepthStencilState(&depth, &depthDisabledState_)) &&
			SUCCEEDED(device->CreateBlendState(&blend, &opaqueBlendState_)) &&
			SUCCEEDED(device->CreateRasterizerState(&rasterizer, &rasterizerState_));
		if(!created)
		{
			Release(&vertexShader);
			Log::getInstance()->output(LOG_ERROR, "D3D11 ambient occlusion initialization failed");
			Shutdown();
			return false;
		}
		vertexShader_ = vertexShader;
		return true;
	}

	void D3D11AmbientOcclusion::Shutdown()
	{
		ReleaseTargets();
		Release(&vertexShader_);
		Release(&occlusionShader_);
		Release(&filterShader_);
		Release(&constantBuffer_);
		Release(&depthDisabledState_);
		Release(&opaqueBlendState_);
		Release(&rasterizerState_);
	}

	void D3D11AmbientOcclusion::ReleaseTargets()
	{
		for(unsigned int index = 0; index < 2; ++index)
		{
			Release(&occlusionTargets_[index]);
			Release(&occlusionViews_[index]);
			Release(&occlusionTextures_[index]);
		}
		halfWidth_ = halfHeight_ = 0;
	}

	bool D3D11AmbientOcclusion::ResizeTargets(ID3D11Device *device, int width, int height)
	{
		const int halfWidth = (width + 1) / 2, halfHeight = (height + 1) / 2;
		if(halfWidth == halfWidth_ && halfHeight == halfHeight_ && occlusionTargets_[1])
			return true;
		ReleaseTargets();
		D3D11_TEXTURE2D_DESC texture = {};
		texture.Width = static_cast<UINT>(halfWidth);
		texture.Height = static_cast<UINT>(halfHeight);
		texture.MipLevels = 1;
		texture.ArraySize = 1;
		texture.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		bool created = true;
		for(unsigned int index = 0; created && index < 2; ++index)
			created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &occlusionTextures_[index])) &&
				SUCCEEDED(device->CreateRenderTargetView(occlusionTextures_[index], nullptr, &occlusionTargets_[index])) &&
				SUCCEEDED(device->CreateShaderResourceView(occlusionTextures_[index], nullptr, &occlusionViews_[index]));
		if(!created)
		{
			Log::getInstance()->output(LOG_ERROR, "D3D11 ambient occlusion targets %dx%d allocation failed",
				halfWidth, halfHeight);
			ReleaseTargets();
			return false;
		}
		halfWidth_ = halfWidth;
		halfHeight_ = halfHeight;
		return true;
	}

	void D3D11AmbientOcclusion::DrawPass(ID3D11DeviceContext *context, ID3D11PixelShader *shader,
		ID3D11RenderTargetView *target, ID3D11ShaderResourceView *source)
	{
		ID3D11ShaderResourceView *empty = nullptr;
		context->PSSetShaderResources(0, 1, &empty);
		context->OMSetRenderTargets(1, &target, nullptr);
		context->PSSetShader(shader, nullptr, 0);
		context->PSSetShaderResources(0, 1, &source);
		context->Draw(3, 0);
	}

	bool D3D11AmbientOcclusion::Resolve(ID3D11Device *device, ID3D11DeviceContext *context,
		ID3D11ShaderResourceView *depth, int width, int height, const AmbientOcclusionShaderConstants &constants)
	{
		if(!Ready() || !device || !context || !depth || !ResizeTargets(device, width, height))
			return false;
		ID3D11RenderTargetView *savedColor = nullptr;
		ID3D11DepthStencilView *savedDepth = nullptr;
		context->OMGetRenderTargets(1, &savedColor, &savedDepth);
		D3D11_VIEWPORT savedViewport{};
		UINT savedViewportCount = 1;
		context->RSGetViewports(&savedViewportCount, &savedViewport);
		ID3D11ShaderResourceView *empty = nullptr;
		context->PSSetShaderResources(16, 1, &empty);
		context->UpdateSubresource(constantBuffer_, 0, nullptr, &constants, 0, 0);
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(vertexShader_, nullptr, 0);
		context->PSSetConstantBuffers(0, 1, &constantBuffer_);
		context->OMSetDepthStencilState(depthDisabledState_, 0);
		const float blendFactor[4] = {};
		context->OMSetBlendState(opaqueBlendState_, blendFactor, 0xffffffffu);
		context->RSSetState(rasterizerState_);
		D3D11_VIEWPORT viewport = {};
		viewport.Width = static_cast<float>(halfWidth_);
		viewport.Height = static_cast<float>(halfHeight_);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
		DrawPass(context, occlusionShader_, occlusionTargets_[0], depth);
		DrawPass(context, filterShader_, occlusionTargets_[1], occlusionViews_[0]);
		context->PSSetShaderResources(0, 1, &empty);
		context->OMSetRenderTargets(1, &savedColor, savedDepth);
		if(savedViewportCount > 0)
			context->RSSetViewports(1, &savedViewport);
		Release(&savedColor);
		Release(&savedDepth);
		return true;
	}
}
}
