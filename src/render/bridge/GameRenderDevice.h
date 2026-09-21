#pragma once

struct POINT3D;

#include "platform/Platform.h"
#include "render/profiling/RenderDiagnostics.h"
#include "render/bridge/RenderTypes.h"
#include "render/scene/ProjectedPrimitive.h"

#include <cstddef>
#include <cstdint>

#ifndef RGBA_MAKE
#define RGBA_MAKE(r, g, b, a) \
    (static_cast<std::uint32_t>((static_cast<DWORD>(a) << 24u) | \
                           (static_cast<DWORD>(r) << 16u) | \
                           (static_cast<DWORD>(g) << 8u) | static_cast<DWORD>(b)))
#endif

// Borrowed, tightly packed RGBA8 CPU pixels. Mapping a subrectangle preserves
// the parent row pitch. Ownership remains with GameSurface until resize/release.
struct GameSurfacePixels
{
    int width = 0;
    int height = 0;
    std::int32_t pitchBytes = 0;
    void* pixels = nullptr;
};

struct smTEXTUREHANDLE;
namespace Priston::Render
{
struct DirectionalShadowFrame;
struct EnvironmentLightingFrame;
}

class GameSurface
{
public:
    enum class Kind { Primary, BackBuffer, Image, Dynamic };

    GameSurface(Kind kind, int width, int height, const char* sourcePath = nullptr);
    ~GameSurface();
    GameSurface(const GameSurface&) = delete;
    GameSurface& operator=(const GameSurface&) = delete;

    std::uint32_t Release();
    void SetColorKey(std::uint32_t low = 0, std::uint32_t high = 0);
    HRESULT ReadPixels(GameSurfacePixels* description) const;
    HRESULT GetDC(HDC* context);
    HRESULT ReleaseDC(HDC context);
    HRESULT MapPixels(const RECT* rectangle, GameSurfacePixels* description);
    HRESULT UnmapPixels();
    HRESULT FillRectangle(const RECT* destination, std::uint32_t rgb);
    HRESULT CopyRectangle(const RECT* destination, GameSurface* source,
        const RECT* sourceRect, bool useColorKey = false);
    HRESULT CopyAt(int x, int y, GameSurface* source,
        const RECT* sourceRect, bool useColorKey = false);

    Kind SurfaceKind() const;
    int Width() const;
    int Height() const;
    const char* SourcePath() const;

private:
    friend class RenderDevice;
    bool Resize(int width, int height);

    struct Impl;
    Impl* impl_;
};

using GameSurfaceHandle = GameSurface*;

class RenderDevice
{
public:
    RenderDevice();
    ~RenderDevice();
    RenderDevice(const RenderDevice&) = delete;
    RenderDevice& operator=(const RenderDevice&) = delete;

    BOOL Create();
    void Shutdown();
    BOOL SetDisplayMode(void* window, DWORD width, DWORD height, DWORD bitsPerPixel);
    BOOL Resize(DWORD width, DWORD height);
    void InitRender();
    int Flip();
    DWORD GetFlipCount() const;
    Priston::Render::RenderDiagnostics GetRenderDiagnostics() const;
    void SetRenderDiagnosticsEnabled(bool enabled);
    BOOL IsDevice() const;

    // Typed setters update the CPU draw descriptor; draws capture its values.
    // No raw API state IDs, integer type punning or implicit state dictionaries.
    void SetDepthTestEnabled(bool enabled);
    void SetDepthWriteEnabled(bool enabled);
    bool DepthWriteEnabled() const;
    void SetAlphaTestEnabled(bool enabled);
    void SetAlphaReference(std::uint32_t reference);
    void SetBlendEnabled(bool enabled);
    void SetSourceBlend(Priston::Render::BlendFactor factor);
    void SetDestinationBlend(Priston::Render::BlendFactor factor);
    void SetCullMode(Priston::Render::CullMode mode);
    void SetSpecularEnabled(bool enabled);
    void SetFogEnabled(bool enabled);
    bool FogEnabled() const;
    void SetFogStart(float distance);
    void SetFogEnd(float distance);
    float FogStart(float fallback) const;
    float FogEnd(float fallback) const;
    void SetFogColor(std::uint32_t argb);
    std::uint32_t FogColor(std::uint32_t fallback) const;
    void SetTextureFactor(std::uint32_t argb);
    void SetDefaultTextureAddress(Priston::Render::UiAddressMode mode);
    void SetColorOperation(unsigned stage, Priston::Render::ProjectedTextureOperation operation);
    void SetAlphaOperation(unsigned stage, Priston::Render::ProjectedTextureOperation operation);
    void SetColorArgument1(unsigned stage, Priston::Render::ProjectedTextureArgument argument);
    void SetColorArgument2(unsigned stage, Priston::Render::ProjectedTextureArgument argument);
    void SetAlphaArgument1(unsigned stage, Priston::Render::ProjectedTextureArgument argument);
    void SetAlphaArgument2(unsigned stage, Priston::Render::ProjectedTextureArgument argument);
    void SetTextureCoordinate(unsigned stage, unsigned coordinate);
    void SetTextureAddress(unsigned stage, Priston::Render::UiAddressMode mode);
    void SetTextureAddressU(unsigned stage, Priston::Render::UiAddressMode mode);
    void SetTextureAddressV(unsigned stage, Priston::Render::UiAddressMode mode);
    void SetTextureMinFilter(unsigned stage, Priston::Render::UiSamplingMode mode);
    void SetTextureMagFilter(unsigned stage, Priston::Render::UiSamplingMode mode);
    HRESULT SetTexture(unsigned sampler, const smTEXTUREHANDLE* texture);
    HRESULT SubmitVertices(Priston::Render::PrimitiveTopology topology,
        Priston::Render::ProjectedVertexLayout layout, const void* vertices,
        std::size_t vertexCount, std::size_t byteLength);
    HRESULT CopySurface(GameSurface* target, const RECT* destination,
        GameSurface* source, const RECT* sourceRect, bool useColorKey = false);
    HRESULT CopySurfaceAt(GameSurface* target, int x, int y,
        GameSurface* source, const RECT* sourceRect, bool useColorKey = false);
    void ClearViewport(Priston::Render::ClearTarget target);
    void BeginScene();
    void EndScene();
	void CompleteWorld();
	void SetDirectionalShadowFrame(const Priston::Render::DirectionalShadowFrame* frame);
	void SetEnvironmentLightingFrame(const Priston::Render::EnvironmentLightingFrame* frame);
	void SetPointShadowFocus(const POINT3D* focus);
	bool DirectionalShadowsActive() const;
	bool DirectionalShadowsReady() const;
    void FlushUi();
	float TestDepthVisibility(std::uintptr_t key, float centerX, float centerY,
		float depth);
	void SetSceneScissor(bool enabled, int left = 0, int top = 0, int right = 0, int bottom = 0);

    int GetWindowMode() const;
    void SetWindowMode(int mode);
    int GetTextureBPP() const;
    int GetScreenWidth() const;
    int GetScreenHeight() const;

    bool PreloadTexture(const smTEXTUREHANDLE* texture);
    void ReloadTextures();
    std::size_t ResidentTextureBytes() const;

    // Client UI bridge. Texture ids are owned by the active backend and
    // quads are appended to the frame list presented by Flip().
    int LoadUiTexture(const char* path);
    int CreateUiTexture(const char* key, const unsigned char* rgba, int width, int height);
    void AddUiQuad(int textureId, float x, float y, float width, float height,
        float u0, float v0, float u1, float v1, DWORD color, float additive = 0.0f);
    void ConfigurePostEffects(bool motionBlur, DWORD motionAlpha,
                              bool brightContrast, DWORD brightContrastAlpha);
    void SetPostCompositionState(bool enabled);

    GameSurfaceHandle primarySurface = nullptr;
    GameSurfaceHandle backSurface = nullptr;

private:
    friend class GameSurface;
    struct Impl;
    Impl* impl_;
};

extern RenderDevice renderDevice;
extern GameSurfaceHandle primarySurface;
extern GameSurfaceHandle backSurface;

namespace Priston::Render
{
class ModernRenderSystem;
ModernRenderSystem* GetModernRenderSystem();
void SetLegacyTextColor(DWORD color);
using FrameOverlayCallback = void (*)();
void SetFrameOverlayCallback(FrameOverlayCallback callback);
}

GameSurfaceHandle LoadImageSurface(const char* filename);
