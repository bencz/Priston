#include "render/backends/d3d11/D3D11ShadowMap.h"

#include <algorithm>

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
	D3D11ShadowMap::~D3D11ShadowMap()
	{
		Shutdown();
	}

	bool D3D11ShadowMap::Initialize(ID3D11Device *device,
		const std::array<int, kDirectionalShadowCascadeCount> &resolutions)
	{
		Shutdown();
		if(!device)
			return false;

		D3D11_TEXTURE2D_DESC texture = {};
		texture.MipLevels = 1;
		texture.ArraySize = 1;
		texture.Format = DXGI_FORMAT_R32_TYPELESS;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
		D3D11_DEPTH_STENCIL_VIEW_DESC depthView = {};
		depthView.Format = DXGI_FORMAT_D32_FLOAT;
		depthView.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
		D3D11_SHADER_RESOURCE_VIEW_DESC sampleView = {};
		sampleView.Format = DXGI_FORMAT_R32_FLOAT;
		sampleView.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		sampleView.Texture2D.MipLevels = 1;

		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			resolutions_[cascade] = std::max(256, resolutions[cascade]);
			texture.Width = texture.Height = static_cast<UINT>(resolutions_[cascade]);
			bool created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &depthTextures_[cascade]));
			if(created) created = SUCCEEDED(device->CreateShaderResourceView(depthTextures_[cascade],
				&sampleView, &depthViews_[cascade]));
			if(created) created = SUCCEEDED(device->CreateDepthStencilView(depthTextures_[cascade], &depthView,
				&depthTargets_[cascade]));
			if(!created)
			{
				Log::getInstance()->output(LOG_ERROR,
					"D3D11 shadow cascade %u allocation failed", cascade);
				Shutdown();
				return false;
			}
		}
		ready_ = true;
		Log::getInstance()->output(LOG_DEBUG, "D3D11 shadow targets: sizes=%d/%d/%d",
			resolutions_[0], resolutions_[1], resolutions_[2]);
		return true;
	}

	void D3D11ShadowMap::Shutdown()
	{
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			Release(&depthTargets_[cascade]);
			Release(&depthViews_[cascade]);
			Release(&depthTextures_[cascade]);
		}
		Release(&savedColorTarget_);
		Release(&savedDepthTarget_);
		ready_ = false;
		resolutions_ = {};
		passActive_ = false;
	}

	void D3D11ShadowMap::BeginCascade(ID3D11DeviceContext *context, unsigned int cascade)
	{
		if(!ready_ || !context || cascade >= kDirectionalShadowCascadeCount)
			return;
		if(!passActive_)
		{
			passActive_ = true;
			Release(&savedColorTarget_);
			Release(&savedDepthTarget_);
			context->OMGetRenderTargets(1, &savedColorTarget_, &savedDepthTarget_);
			savedViewportCount_ = 1;
			context->RSGetViewports(&savedViewportCount_, &savedViewport_);
		}
		ID3D11ShaderResourceView *empty[kDirectionalShadowCascadeCount + 1] = {};
		context->PSSetShaderResources(8, kDirectionalShadowCascadeCount + 1, empty);
		context->OMSetRenderTargets(0, nullptr, depthTargets_[cascade]);
		D3D11_VIEWPORT viewport = {};
		viewport.Width = static_cast<float>(resolutions_[cascade]);
		viewport.Height = static_cast<float>(resolutions_[cascade]);
		viewport.MinDepth = 0.0f;
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
		context->ClearDepthStencilView(depthTargets_[cascade], D3D11_CLEAR_DEPTH, 1.0f, 0);
	}

	void D3D11ShadowMap::EndCascades(ID3D11DeviceContext *context)
	{
		if(!ready_ || !context || !passActive_)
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
