#pragma once

#include "platform/Platform.h"
#include "render/profiling/RenderDiagnostics.h"

#include <cstddef>
#include <cstdint>

// Data contracts used by the original client renderer. These are deliberately
// backend neutral: OpenGL and D3D11 consume the same pre-transformed vertices.
// They also retain the 32-bit scalar widths of the original Direct3D 7 ABI.
using D3DCOLOR = std::uint32_t;
using D3DPRIMITIVETYPE = std::uint32_t;
using D3DRENDERSTATETYPE = std::uint32_t;
using D3DTEXTURESTAGESTATETYPE = std::uint32_t;
using D3DTRANSFORMSTATETYPE = std::uint32_t;

#ifndef RGBA_MAKE
#define RGBA_MAKE(r, g, b, a) \
    (static_cast<D3DCOLOR>((static_cast<DWORD>(a) << 24u) | \
                           (static_cast<DWORD>(r) << 16u) | \
                           (static_cast<DWORD>(g) << 8u) | static_cast<DWORD>(b)))
#endif

struct D3DVECTOR
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};
using VECTOR = D3DVECTOR;

#ifndef D3DCOLORVALUE_DEFINED
#define D3DCOLORVALUE_DEFINED
struct D3DCOLORVALUE
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
};
#endif

struct D3DMATRIX
{
    union
    {
        struct
        {
            float _11, _12, _13, _14;
            float _21, _22, _23, _24;
            float _31, _32, _33, _34;
            float _41, _42, _43, _44;
        };
        float m[4][4];
    };
};

struct D3DTLVERTEX
{
    float sx, sy, sz, rhw;
    D3DCOLOR color, specular;
    float tu, tv;
};

struct DDBLTFX
{
    DWORD dwSize = sizeof(DDBLTFX);
    DWORD dwDDFX = 0;
    DWORD dwROP = 0;
    DWORD dwDDROP = 0;
    DWORD dwRotationAngle = 0;
    DWORD dwZBufferOpCode = 0;
    DWORD dwZBufferLow = 0;
    DWORD dwZBufferHigh = 0;
    DWORD dwZBufferBaseDest = 0;
    DWORD dwZDestConstBitDepth = 0;
    DWORD dwZDestConst = 0;
    DWORD dwZSrcConstBitDepth = 0;
    DWORD dwZSrcConst = 0;
    DWORD dwAlphaEdgeBlendBitDepth = 0;
    DWORD dwAlphaEdgeBlend = 0;
    DWORD dwReserved = 0;
    DWORD dwAlphaDestConstBitDepth = 0;
    DWORD dwAlphaDestConst = 0;
    DWORD dwAlphaSrcConstBitDepth = 0;
    DWORD dwAlphaSrcConst = 0;
    DWORD dwFillColor = 0;
};
using LPDDBLTFX = DDBLTFX*;

struct DDCOLORKEY
{
    DWORD dwColorSpaceLowValue = 0;
    DWORD dwColorSpaceHighValue = 0;
};

struct DDSURFACEDESC2
{
    DWORD dwSize = sizeof(DDSURFACEDESC2);
    DWORD dwFlags = 0;
    DWORD dwHeight = 0;
    DWORD dwWidth = 0;
    std::int32_t lPitch = 0;
    void* lpSurface = nullptr;
};
using DDSURFACEDESC = DDSURFACEDESC2;
using LPDDSURFACEDESC2 = DDSURFACEDESC2*;

struct smTEXTUREHANDLE;
namespace Priston::Render
{
struct DirectionalShadowFrame;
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
    HRESULT SetColorKey(DWORD flags, const void* colorKey);
    HRESULT GetSurfaceDesc(DDSURFACEDESC2* description) const;
    HRESULT GetDC(HDC* context);
    HRESULT ReleaseDC(HDC context);
    HRESULT IsLost() const;
    HRESULT Restore();
    HRESULT Lock(RECT* rectangle, DDSURFACEDESC2* description, DWORD flags, void* event);
    HRESULT Unlock(RECT* rectangle);
    HRESULT Blt(RECT* destination, GameSurface* source, RECT* sourceRect, DWORD flags, DDBLTFX* effects);
    HRESULT BltFast(DWORD x, DWORD y, GameSurface* source, RECT* sourceRect, DWORD flags);
    HRESULT Flip(GameSurface* targetOverride, DWORD flags);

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

using DIRECTDRAWSURFACE = GameSurface*;
using DRZTEXTURE2 = const smTEXTUREHANDLE*;

class RenderDevice
{
public:
    RenderDevice();
    ~RenderDevice();
    RenderDevice(const RenderDevice&) = delete;
    RenderDevice& operator=(const RenderDevice&) = delete;

    BOOL CreateD3D();
    void ReleaseD3D();
    BOOL SetDisplayMode(void* window, DWORD width, DWORD height, DWORD bitsPerPixel);
    BOOL Resize(DWORD width, DWORD height);
    void InitRender();
    int Flip();
    DWORD GetFlipCount() const;
    Priston::Render::RenderDiagnostics GetRenderDiagnostics() const;
    void SetRenderDiagnosticsEnabled(bool enabled);
    BOOL IsDevice() const;

    void SetRenderState(D3DRENDERSTATETYPE state, DWORD value);
	DWORD GetRenderState(D3DRENDERSTATETYPE state, DWORD fallback = 0) const;
    void SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE state, DWORD value);
    HRESULT SetTexture(DWORD sampler, DRZTEXTURE2 texture);
    HRESULT DrawPrimitive(D3DPRIMITIVETYPE primitive, DWORD vertexFormat, const void* vertices, DWORD vertexCount, DWORD flags);
    HRESULT SetTransform(D3DTRANSFORMSTATETYPE type, const D3DMATRIX* matrix);
    HRESULT Blt(DIRECTDRAWSURFACE target, RECT* destination, DIRECTDRAWSURFACE source, RECT* sourceRect, DWORD flags, DDBLTFX* effects);
    HRESULT BltFast(DIRECTDRAWSURFACE target, DWORD x, DWORD y, DIRECTDRAWSURFACE source, RECT* sourceRect, DWORD flags);
    void ClearViewport(DWORD flags);
    void BeginScene();
    void EndScene();
	void CompleteWorld();
	void SetDirectionalShadowFrame(const Priston::Render::DirectionalShadowFrame* frame);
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
    BOOL GetDeviceDesc_IsHardware() const;
    DWORD GetDeviceDesc_MaxTextureWidth() const;
    DWORD GetDeviceDesc_MaxTextureHeight() const;
    DWORD GetDeviceDesc_TextureFilterCaps() const;
    DWORD GetDeviceDesc_TextureCaps() const;
    DWORD GetDeviceDesc_RasterCaps() const;

    bool PreloadTexture(const smTEXTUREHANDLE* texture);
    void ReloadTextures();
    std::size_t ResidentTextureBytes() const;

    // Legacy client UI bridge. Texture ids are owned by the active backend and
    // quads are appended to the frame list presented by Flip().
    int LoadUiTexture(const char* path);
    int CreateUiTexture(const char* key, const unsigned char* rgba, int width, int height);
    void AddUiQuad(int textureId, float x, float y, float width, float height,
        float u0, float v0, float u1, float v1, DWORD color, float additive = 0.0f);
    void ConfigurePostEffects(bool motionBlur, DWORD motionAlpha,
                              bool brightContrast, DWORD brightContrastAlpha);
    void SetPostCompositionState(bool enabled);

    DIRECTDRAWSURFACE lpDDSPrimary = nullptr;
    DIRECTDRAWSURFACE lpDDSBack = nullptr;

private:
    friend class GameSurface;
    struct Impl;
    Impl* impl_;
};

extern RenderDevice renderDevice;
extern RenderDevice* lpD3DDevice;
extern DIRECTDRAWSURFACE lpDDSPrimary;
extern DIRECTDRAWSURFACE lpDDSBack;

namespace Priston::Render
{
class ModernRenderSystem;
ModernRenderSystem* GetModernRenderSystem();
void SetLegacyTextColor(DWORD color);
using FrameOverlayCallback = void (*)();
void SetFrameOverlayCallback(FrameOverlayCallback callback);
}

DIRECTDRAWSURFACE LoadDibSurfaceOffscreen(const char* filename);
void D3D_SetProjectionMatrix(D3DMATRIX& matrix, float fieldOfView, float aspect, float nearPlane, float farPlane);

// Values match Direct3D 7 where binary interpretation matters (FVF and flags).
constexpr DWORD D3DFVF_XYZRHW = 0x000004u;
constexpr DWORD D3DFVF_DIFFUSE = 0x000040u;
constexpr DWORD D3DFVF_SPECULAR = 0x000080u;
constexpr DWORD D3DFVF_TEXCOUNT_MASK = 0x000F00u;
constexpr DWORD D3DFVF_TEX0 = 0x000000u;
constexpr DWORD D3DFVF_TEX1 = 0x000100u;
constexpr DWORD D3DFVF_TEX2 = 0x000200u;
constexpr DWORD D3DFVF_TEX3 = 0x000300u;
constexpr DWORD D3DFVF_TEX4 = 0x000400u;
constexpr DWORD D3DFVF_TEX5 = 0x000500u;
constexpr DWORD D3DFVF_TEX6 = 0x000600u;
constexpr DWORD D3DFVF_TEX7 = 0x000700u;
constexpr DWORD D3DFVF_TEX8 = 0x000800u;
constexpr DWORD D3DFVF_TLVERTEX = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1;

constexpr D3DPRIMITIVETYPE D3DPT_TRIANGLELIST = 4;
constexpr D3DPRIMITIVETYPE D3DPT_TRIANGLESTRIP = 5;
constexpr D3DPRIMITIVETYPE D3DPT_TRIANGLEFAN = 6;

constexpr DWORD D3DCLEAR_TARGET = 0x00000001u;
constexpr DWORD D3DCLEAR_ZBUFFER = 0x00000002u;
constexpr DWORD DDBLT_COLORFILL = 0x00000400u;
constexpr DWORD DDBLT_KEYSRC = 0x00008000u;
constexpr DWORD DDBLT_WAIT = 0x01000000u;
constexpr DWORD DDBLTFAST_SRCCOLORKEY = 0x00000001u;
constexpr DWORD DDBLTFAST_WAIT = 0x00000010u;
constexpr DWORD DDLOCK_WAIT = 0x00000001u;
constexpr DWORD DDCKEY_COLORSPACE = 0x00000008u;
constexpr HRESULT DDERR_SURFACELOST = static_cast<HRESULT>(0x887601C2u);
constexpr HRESULT DDERR_WASSTILLDRAWING = static_cast<HRESULT>(0x8876021Cu);

enum : D3DRENDERSTATETYPE
{
    D3DRENDERSTATE_TEXTUREHANDLE = 1, D3DRENDERSTATE_ZENABLE = 7,
    D3DRENDERSTATE_FILLMODE = 8, D3DRENDERSTATE_SHADEMODE = 9,
    D3DRENDERSTATE_ZWRITEENABLE = 14, D3DRENDERSTATE_ALPHATESTENABLE = 15,
    D3DRENDERSTATE_LASTPIXEL = 16, D3DRENDERSTATE_SRCBLEND = 19,
    D3DRENDERSTATE_DESTBLEND = 20, D3DRENDERSTATE_CULLMODE = 22,
    D3DRENDERSTATE_ZFUNC = 23, D3DRENDERSTATE_ALPHAREF = 24,
    D3DRENDERSTATE_ALPHAFUNC = 25, D3DRENDERSTATE_DITHERENABLE = 26,
    D3DRENDERSTATE_ALPHABLENDENABLE = 27, D3DRENDERSTATE_FOGENABLE = 28,
    D3DRENDERSTATE_SPECULARENABLE = 29, D3DRENDERSTATE_FOGCOLOR = 34,
    D3DRENDERSTATE_FOGTABLEMODE = 35, D3DRENDERSTATE_FOGTABLESTART = 36,
    D3DRENDERSTATE_FOGTABLEEND = 37, D3DRENDERSTATE_TEXTUREADDRESS = 3,
    D3DRENDERSTATE_TEXTUREPERSPECTIVE = 4, D3DRENDERSTATE_TEXTUREMAG = 17,
    D3DRENDERSTATE_TEXTUREMIN = 18, D3DRENDERSTATE_TEXTUREMAPBLEND = 21,
    D3DRENDERSTATE_COLORKEYENABLE = 41, D3DRENDERSTATE_TEXTUREFACTOR = 60
};

enum : D3DTEXTURESTAGESTATETYPE
{
    D3DTSS_COLOROP = 1, D3DTSS_COLORARG1 = 2, D3DTSS_COLORARG2 = 3,
    D3DTSS_ALPHAOP = 4, D3DTSS_ALPHAARG1 = 5, D3DTSS_ALPHAARG2 = 6,
    D3DTSS_ADDRESS = 12, D3DTSS_ADDRESSU = 13, D3DTSS_ADDRESSV = 14,
    D3DTSS_MAGFILTER = 16, D3DTSS_MINFILTER = 17,
    D3DTSS_MIPFILTER = 18, D3DTSS_TEXCOORDINDEX = 11
};

constexpr DWORD D3DBLEND_ZERO = 1, D3DBLEND_ONE = 2, D3DBLEND_SRCCOLOR = 3,
    D3DBLEND_INVSRCCOLOR = 4, D3DBLEND_SRCALPHA = 5, D3DBLEND_INVSRCALPHA = 6,
    D3DBLEND_DESTALPHA = 7, D3DBLEND_INVDESTALPHA = 8, D3DBLEND_DESTCOLOR = 9,
    D3DBLEND_INVDESTCOLOR = 10, D3DBLEND_SRCALPHASAT = 11;
constexpr DWORD D3DCULL_NONE = 1, D3DCULL_CW = 2;
constexpr DWORD D3DCMP_EQUAL = 3, D3DCMP_LESSEQUAL = 4, D3DCMP_GREATEREQUAL = 7;
constexpr DWORD D3DTOP_DISABLE = 1, D3DTOP_SELECTARG1 = 2, D3DTOP_SELECTARG2 = 3,
    D3DTOP_MODULATE = 4, D3DTOP_MODULATE2X = 5, D3DTOP_MODULATE4X = 6,
    D3DTOP_ADD = 7, D3DTOP_ADDSIGNED = 8, D3DTOP_ADDSIGNED2X = 9,
    D3DTOP_SUBTRACT = 10;
constexpr DWORD D3DTA_CURRENT = 0x00000001u, D3DTA_DIFFUSE = 0x00000000u,
    D3DTA_TEXTURE = 0x00000002u, D3DTA_TFACTOR = 0x00000003u,
    D3DTA_COMPLEMENT = 0x00000010u, D3DTA_ALPHAREPLICATE = 0x00000020u;
constexpr DWORD D3DTADDRESS_WRAP = 1, D3DTADDRESS_MIRROR = 2;
constexpr DWORD D3DTADDRESS_CLAMP = 3;
constexpr DWORD D3DTFN_POINT = 1, D3DTFN_LINEAR = 2;
constexpr DWORD D3DTFG_POINT = 1, D3DTFG_LINEAR = 2;
constexpr DWORD D3DTFP_NONE = 1, D3DTFP_LINEAR = 2;
constexpr DWORD D3DFILTER_LINEAR = 2;
constexpr DWORD D3DTBLEND_MODULATE = 2;
constexpr DWORD D3DZB_USEW = 2;
constexpr DWORD D3DFOG_LINEAR = 3;
constexpr D3DTRANSFORMSTATETYPE D3DTRANSFORMSTATE_PROJECTION = 3;
constexpr DWORD D3DPTFILTERCAPS_LINEARMIPLINEAR = 0x00040000u;
constexpr DWORD D3DPTEXTURECAPS_SQUAREONLY = 0x00000020u;
constexpr DWORD D3DPRASTERCAPS_FOGTABLE = 0x00000100u;
constexpr DWORD D3DPRASTERCAPS_WFOG = 0x00100000u;

static_assert(sizeof(D3DVECTOR) == 12 && sizeof(D3DCOLORVALUE) == 16);
static_assert(sizeof(D3DTLVERTEX) == 32);
