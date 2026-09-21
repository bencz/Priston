#pragma once

#include <d3d11.h>

#include "render/scene/RenderMesh.h"

namespace Priston
{
namespace Render
{
	class D3D11ShadowMap
	{
	public:
		~D3D11ShadowMap();

		bool Initialize(ID3D11Device *device, int resolution, bool pointAtlas = false);
		void Shutdown();
		void BeginCascade(ID3D11DeviceContext *context, unsigned int cascade);
		void EndCascades(ID3D11DeviceContext *context);
		void SetPointFace(ID3D11DeviceContext *context, unsigned int light, unsigned int face);

		bool Ready() const { return ready_; }
		int Resolution() const { return resolution_; }
		float TexelSize() const
		{
			return resolution_ > 0 ? 1.0f / static_cast<float>(resolution_) : 0.0f;
		}
		ID3D11ShaderResourceView *const *DepthViews() const { return depthViews_; }
		ID3D11ShaderResourceView *const *DepthResources() const { return depthViews_; }

	private:
		bool ready_ = false;
		int resolution_ = 0;
		bool pointAtlas_ = false;
		bool passActive_ = false;
		ID3D11Texture2D *depthTextures_[kDirectionalShadowCascadeCount] = {};
		ID3D11DepthStencilView *depthTargets_[kPointShadowLightCount] = {};
		ID3D11ShaderResourceView *depthViews_[kDirectionalShadowCascadeCount] = {};
		ID3D11RenderTargetView *savedColorTarget_ = nullptr;
		ID3D11DepthStencilView *savedDepthTarget_ = nullptr;
		D3D11_VIEWPORT savedViewport_{};
		UINT savedViewportCount_ = 0;
	};
}
}
