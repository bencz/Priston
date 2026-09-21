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

	bool D3D11ShadowMap::Initialize(ID3D11Device *device, int resolution, bool pointAtlas)
	{
		Shutdown();
		if(!device)
			return false;
		resolution_ = std::max(256, resolution);
		pointAtlas_ = pointAtlas;

		D3D11_TEXTURE2D_DESC texture = {};
		texture.Width = static_cast<UINT>(resolution_ * (pointAtlas_ ? 3 : 1));
		texture.Height = static_cast<UINT>(resolution_ * (pointAtlas_ ? 2 : 1));
		texture.MipLevels = 1;
		texture.ArraySize = pointAtlas_ ? kPointShadowLightCount : 1;
		texture.Format = DXGI_FORMAT_R32_TYPELESS;
		texture.SampleDesc.Count = 1;
		texture.Usage = D3D11_USAGE_DEFAULT;
		texture.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
		D3D11_DEPTH_STENCIL_VIEW_DESC depthView = {};
		depthView.Format = DXGI_FORMAT_D32_FLOAT;
		depthView.ViewDimension = pointAtlas_ ? D3D11_DSV_DIMENSION_TEXTURE2DARRAY : D3D11_DSV_DIMENSION_TEXTURE2D;
		if(pointAtlas_) depthView.Texture2DArray.ArraySize = 1;
		D3D11_SHADER_RESOURCE_VIEW_DESC sampleView = {};
		sampleView.Format = DXGI_FORMAT_R32_FLOAT;
		sampleView.ViewDimension = pointAtlas_ ? D3D11_SRV_DIMENSION_TEXTURE2DARRAY : D3D11_SRV_DIMENSION_TEXTURE2D;
		if(pointAtlas_)
		{
			sampleView.Texture2DArray.MipLevels = 1;
			sampleView.Texture2DArray.ArraySize = kPointShadowLightCount;
		}
		else sampleView.Texture2D.MipLevels = 1;

		for(unsigned int cascade = 0; cascade < (pointAtlas_ ? 1u : kDirectionalShadowCascadeCount); ++cascade)
		{
			bool created = SUCCEEDED(device->CreateTexture2D(&texture, nullptr, &depthTextures_[cascade]));
			if(created) created = SUCCEEDED(device->CreateShaderResourceView(depthTextures_[cascade],
				&sampleView, &depthViews_[cascade]));
			for(unsigned layer = 0; created && layer < (pointAtlas_ ? kPointShadowLightCount : 1u); ++layer)
			{
				if(pointAtlas_) depthView.Texture2DArray.FirstArraySlice = layer;
				created = SUCCEEDED(device->CreateDepthStencilView(depthTextures_[cascade], &depthView,
					&depthTargets_[pointAtlas_ ? layer : cascade]));
			}
			if(!created)
			{
				Log::getInstance()->output(LOG_ERROR,
					"D3D11 shadow cascade %u allocation failed", cascade);
				Shutdown();
				return false;
			}
		}
		ready_ = true;
		Log::getInstance()->output(LOG_DEBUG,
			"D3D11 shadow targets: pointAtlas=%d size=%ux%u",
			pointAtlas_ ? 1 : 0, texture.Width, texture.Height);
		return true;
	}

	void D3D11ShadowMap::Shutdown()
	{
		for(unsigned int cascade = 0; cascade < kDirectionalShadowCascadeCount; ++cascade)
		{
			Release(&depthViews_[cascade]);
			Release(&depthTextures_[cascade]);
		}
		for(auto& target : depthTargets_) Release(&target);
		Release(&savedColorTarget_);
		Release(&savedDepthTarget_);
		ready_ = false;
		resolution_ = 0;
		pointAtlas_ = false;
		passActive_ = false;
	}

	void D3D11ShadowMap::BeginCascade(ID3D11DeviceContext *context, unsigned int cascade)
	{
		if(!ready_ || !context || cascade >= (pointAtlas_ ? kPointShadowLightCount : kDirectionalShadowCascadeCount))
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
		viewport.Width = static_cast<float>(resolution_);
		viewport.Height = static_cast<float>(resolution_);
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

	void D3D11ShadowMap::SetPointFace(ID3D11DeviceContext *context, unsigned int light, unsigned int face)
	{
		if(!ready_ || !pointAtlas_ || !context || light >= kPointShadowLightCount || face >= 6) return;
		D3D11_VIEWPORT viewport{};
		viewport.TopLeftX = static_cast<float>((face % 3) * resolution_);
		viewport.TopLeftY = static_cast<float>((face / 3) * resolution_);
		viewport.Width = viewport.Height = static_cast<float>(resolution_);
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);
	}
}
}
