#pragma once

#include <array>
#include <vector>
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

		// Each cascade owns a square map of its own size (at least 256).
		bool Initialize(ID3D11Device *device, const std::array<int, kDirectionalShadowCascadeCount> &resolutions);
		bool Initialize(ID3D11Device *device, int resolution)
		{
			return Initialize(device, {resolution, resolution, resolution});
		}
		void Shutdown();
		void BeginCascade(ID3D11DeviceContext *context, unsigned int cascade);
		void EndCascades(ID3D11DeviceContext *context);

		bool Ready() const { return ready_; }
		int Resolution(unsigned int cascade = 0) const
		{
			return cascade < kDirectionalShadowCascadeCount ? resolutions_[cascade] : 0;
		}
		float TexelSize(unsigned int cascade = 0) const
		{
			const int resolution = Resolution(cascade);
			return resolution > 0 ? 1.0f / static_cast<float>(resolution) : 0.0f;
		}
		ID3D11ShaderResourceView *const *DepthViews() const { return depthViews_; }
		ID3D11ShaderResourceView *const *DepthResources() const { return depthViews_; }
		// Copies one cascade's depth (rows as stored, square); stalls the GPU, for
		// tests and render evidence only.
		bool ReadDepth(ID3D11DeviceContext *context, unsigned int cascade, std::vector<float> &depth, int &size) const;

	private:
		bool ready_ = false;
		std::array<int, kDirectionalShadowCascadeCount> resolutions_{};
		bool passActive_ = false;
		ID3D11Texture2D *depthTextures_[kDirectionalShadowCascadeCount] = {};
		ID3D11DepthStencilView *depthTargets_[kDirectionalShadowCascadeCount] = {};
		ID3D11ShaderResourceView *depthViews_[kDirectionalShadowCascadeCount] = {};
		ID3D11RenderTargetView *savedColorTarget_ = nullptr;
		ID3D11DepthStencilView *savedDepthTarget_ = nullptr;
		D3D11_VIEWPORT savedViewport_{};
		UINT savedViewportCount_ = 0;
	};
}
}
