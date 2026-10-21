#pragma once

#include <cstdint>
#include <d3d11.h>

namespace Priston
{
namespace Render
{
	// Single-sample camera depth of the opaque scene (D32) and, for temporal
	// antialiasing, the screen motion of its surfaces (RG16F, target UV,
	// current minus previous). Targets follow the scene size at first use.
	class D3D11CameraDepth
	{
	public:
		~D3D11CameraDepth();

		void Shutdown();
		// Saves the bound targets and viewport, then binds and clears the depth
		// (and the motion target when motion is set) of a width x height scene.
		bool Begin(ID3D11Device *device, ID3D11DeviceContext *context, int width, int height, bool motion);
		void End(ID3D11DeviceContext *context);

		ID3D11ShaderResourceView *DepthView() const { return depthView_; }
		ID3D11ShaderResourceView *MotionView() const { return motionView_; }
		int Width() const { return width_; }
		int Height() const { return height_; }
		std::uint64_t TargetTexels() const
		{
			return std::uint64_t(width_) * height_ * (motionView_ ? 2 : 1);
		}

	private:
		bool ResizeTargets(ID3D11Device *device, int width, int height, bool motion);
		void ReleaseTargets();

		int width_ = 0, height_ = 0;
		bool passActive_ = false;
		ID3D11Texture2D *depthTexture_ = nullptr;
		ID3D11DepthStencilView *depthTarget_ = nullptr;
		ID3D11ShaderResourceView *depthView_ = nullptr;
		ID3D11Texture2D *motionTexture_ = nullptr;
		ID3D11RenderTargetView *motionTarget_ = nullptr;
		ID3D11ShaderResourceView *motionView_ = nullptr;
		ID3D11RenderTargetView *savedColorTarget_ = nullptr;
		ID3D11DepthStencilView *savedDepthTarget_ = nullptr;
		D3D11_VIEWPORT savedViewport_{};
		UINT savedViewportCount_ = 0;
	};
}
}
