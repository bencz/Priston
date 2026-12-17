#pragma once

struct POINT3D;

#include "platform/Platform.h"
#include "render/profiling/RenderDiagnostics.h"
#include "render/bridge/RenderTypes.h"
#include "render/scene/ProjectedPrimitive.h"
#include "render/materials/MaterialDescriptor.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <filesystem>
#include <vector>
#include <optional>
#include <string>

namespace smLib3d { class Model; class Pose; struct Matrix; }
namespace Priston::World { class Stage; }

#ifndef RGBA_MAKE
#define RGBA_MAKE(r, g, b, a) \
    (static_cast<std::uint32_t>((static_cast<DWORD>(a) << 24u) | \
                           (static_cast<DWORD>(r) << 16u) | \
                           (static_cast<DWORD>(g) << 8u) | static_cast<DWORD>(b)))
#endif

// Borrowed, tightly packed RGBA8 CPU pixels. Mapping a subrectangle preserves
// the parent row pitch. Ownership remains with UiImage until resize/release.
struct UiImagePixels
{
    int width = 0;
    int height = 0;
    std::int32_t pitchBytes = 0;
    void* pixels = nullptr;
};

namespace Priston::Render { struct TextureReference; }
namespace Priston::Render
{
struct DirectionalShadowFrame;
struct EnvironmentLightingFrame;
struct RainFrame;
class ActorFrameMesh;
}

class UiImage
{
public:
    UiImage(int width, int height, const char* sourcePath = nullptr);
    ~UiImage();
    UiImage(const UiImage&) = delete;
    UiImage& operator=(const UiImage&) = delete;

    std::uint32_t Release();
    void SetColorKey(std::uint32_t low = 0, std::uint32_t high = 0);
    HRESULT ReadPixels(UiImagePixels* description) const;
    HRESULT GetDC(HDC* context);
    HRESULT ReleaseDC(HDC context);
    HRESULT MapPixels(const RECT* rectangle, UiImagePixels* description);
    HRESULT UnmapPixels();
    HRESULT FillRectangle(const RECT* destination, std::uint32_t rgb);
    HRESULT CopyRectangle(const RECT* destination, UiImage* source,
        const RECT* sourceRect, bool useColorKey = false);
    HRESULT CopyAt(int x, int y, UiImage* source,
        const RECT* sourceRect, bool useColorKey = false);

    int Width() const;
    int Height() const;
    const char* SourcePath() const;

private:
    friend class RenderDevice;
    friend class UiTextCanvas;
    bool ResizeTextStorage(int width, int height);
    HRESULT GetTextDC(HDC* context, bool transient);
    HRESULT ReleaseTextDC(HDC context, bool transient);
#ifdef _WIN32
    // Restores a screen-text area to the empty bitmap: transparent pixels and the DIB's sentinel.
    void ClearTextDamage(const RECT& area);
#endif

    struct Impl;
    Impl* impl_;
};

using UiImageHandle = UiImage*;

// Text-only CPU rasterization workspace. It is neither a presentation target
// nor an image copy destination. Windows uploads damage crops; portable text
// queues glyphs from its font atlas. The image snapshot is for CPU consumers.
class UiTextCanvas
{
public:
    UiTextCanvas(int width, int height) : pixels_(width, height) {}
    bool Resize(int width, int height) { return pixels_.ResizeTextStorage(width, height); }
    HRESULT GetDC(HDC* context) { return pixels_.GetTextDC(context, true); }
    HRESULT ReleaseDC(HDC context) { return pixels_.ReleaseTextDC(context, true); }
    HRESULT ReadPixels(UiImagePixels* pixels) const { return pixels_.ReadPixels(pixels); }
private:
    UiImage pixels_;
};

// The text of one name plate or chat balloon, recorded instead of drawn: runs at screen positions, each with the font
// and colour selected when it was added. RenderDevice::DrawUiTextLabel draws it from a cache keyed by its content.
class UiTextLabel
{
public:
    void Font(HFONT font) { font_ = font; }
    void Color(COLORREF color) { color_ = color; }
    void Text(int x, int y, const char* text, int length)
    {
        if(text && length > 0)
            runs_.push_back({x, y, font_, color_, std::string(text, static_cast<std::size_t>(length))});
    }
    bool Empty() const { return runs_.empty(); }

private:
    friend class RenderDevice;
    struct Run
    {
        int x, y;
        HFONT font;
        COLORREF color;
        std::string text;
    };
    std::vector<Run> runs_;
    HFONT font_ = nullptr;
    COLORREF color_ = 0;
};

// How a backdrop model shows: as painted, as the physical sky in place of its
// texture (keeping its coverage and fade), or as painted scenery seen through
// the physical sky's air.
enum class SkyBackdropMode { Painted, Atmosphere, Scenery };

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
    // Backdrop models drawn while set take this mode.
    void SetSkyBackdrop(SkyBackdropMode mode);
    SkyBackdropMode SkyBackdrop() const;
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
    void SetProjectedOutline(bool enabled, std::uint32_t argb = 0xffffffffu);
    void SetDefaultTextureAddress(Priston::Render::UiAddressMode mode);
    void SetMaterialLayer(unsigned stage, Priston::Render::TextureOperation operation, bool enabled = true);
    void SetTextureCoordinate(unsigned stage, unsigned coordinate);
    void SetTextureAddress(unsigned stage, Priston::Render::UiAddressMode mode);
    void SetTextureAddressU(unsigned stage, Priston::Render::UiAddressMode mode);
    void SetTextureAddressV(unsigned stage, Priston::Render::UiAddressMode mode);
    void SetTextureMinFilter(unsigned stage, Priston::Render::UiSamplingMode mode);
    void SetTextureMagFilter(unsigned stage, Priston::Render::UiSamplingMode mode);
    HRESULT SetTexture(unsigned sampler, const Priston::Render::TextureReference* texture);
    HRESULT SubmitVertices(Priston::Render::PrimitiveTopology topology,
        const Priston::Render::ScreenVertex* vertices, std::size_t vertexCount, std::size_t capacity);
    HRESULT SubmitVertices(Priston::Render::PrimitiveTopology topology,
        const Priston::Render::ProjectedMeshVertex* vertices, std::size_t vertexCount, std::size_t capacity);
    template<typename Vertex, std::size_t N>
    HRESULT SubmitVertices(Priston::Render::PrimitiveTopology topology,
        const Vertex (&vertices)[N], std::size_t vertexCount)
    {
        return SubmitVertices(topology, vertices, vertexCount, N);
    }
    HRESULT DrawImage(const RECT* destination,
        UiImage* source, const RECT* sourceRect, bool useColorKey = false);
    HRESULT DrawImageAt(int x, int y,
        UiImage* source, const RECT* sourceRect, bool useColorKey = false);
    HRESULT FillUiRectangle(const RECT* destination, std::uint32_t rgb);
    HRESULT GetUiTextDC(HDC* context);
    HRESULT ReleaseUiTextDC(HDC context);
    // A small DC of its own for measuring text (GetTextExtentPoint32): a session of the screen text canvas clears and
    // copies its last label's area.
    HRESULT GetUiMeasureDC(HDC* context);
    HRESULT ReleaseUiMeasureDC(HDC context);
    // Draws a label's text from a cache keyed by its runs (positions relative to the label's top-left run, fonts,
    // colours, texts): a label is rasterized and uploaded once and drawn as an image after that. Labels not drawn for
    // kUiTextLabelIdleFrames presents are released, and at most kUiTextLabelLimit are kept. At most
    // kUiTextLabelsCreatedPerFrame new labels are rasterized in a frame: a crowd appearing at once shows its later
    // labels over the next frames instead of rasterizing all of them in one.
    HRESULT DrawUiTextLabel(const UiTextLabel& label);
    static constexpr DWORD kUiTextLabelIdleFrames = 300;
    static constexpr std::size_t kUiTextLabelLimit = 512;
    static constexpr unsigned kUiTextLabelsCreatedPerFrame = 16;
    void ClearViewport(Priston::Render::ClearTarget target);
    void BeginScene();
    void EndScene();
	void CompleteWorld();
	// The frame's rain through the world camera at camera, turned by cameraAngle (after CompleteWorld).
	void DrawRain(const Priston::Render::RainFrame& rain, const POINT3D& camera, const POINT3D& cameraAngle);
	void SetDirectionalShadowFrame(const Priston::Render::DirectionalShadowFrame* frame);
	void SetEnvironmentLightingFrame(const Priston::Render::EnvironmentLightingFrame* frame);
	void SetPointShadowFocus(const POINT3D* focus);
	void SetViewFocus(const POINT3D* focus);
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

    bool PreloadTexture(const Priston::Render::TextureReference* texture);
    // Requests the stage's textures; with wait, returns once they are resident (loading waits instead of popping
    // in), else reports whether they are.
    bool PreloadStage(Priston::World::Stage &stage, bool wait = true);
    bool DrawModel(const std::shared_ptr<const smLib3d::Model>& model, const smLib3d::Pose& pose,
        const std::filesystem::path& directory, const POINT3D& anchor,
        const POINT3D& camera, const POINT3D& cameraAngle, bool backdrop = false,
        const std::vector<std::uint64_t>* meshes = nullptr,
        std::optional<Priston::Render::BlendMode> blend = {}, double presentationScale = 1,
        bool persistentPose = true);
    // Submits procedural topology through the same ordered world/effect passes.
    // CPU inputs may be released on return; captured GPU resources retain their frame lifetime.
    bool DrawMesh(const Priston::Render::ActorFrameMesh& mesh, const smLib3d::Matrix& transform,
        const POINT3D& anchor, const POINT3D& camera, const POINT3D& cameraAngle, bool backdrop = false);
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
    // Saves the next presented frame, HUD included, to Capture/<timestamp>.
    void RequestCapture(bool jpeg);

private:
    friend class UiImage;
    // Re-derives the frame-loop pacing after the graphics settings changed.
    void UpdatePresentationPacing();
    template<typename Vertex>
    HRESULT SubmitTypedVertices(Priston::Render::PrimitiveTopology topology,
        const Vertex* vertices, std::size_t vertexCount, std::size_t capacity);
    struct Impl;
    Impl* impl_;
};

extern RenderDevice renderDevice;

namespace Priston::Render
{
class ModernRenderSystem;
// The bridge's renderer once the frame RenderDevice::Flip handed to its frame
// thread has finished; fetch it again after each Flip.
ModernRenderSystem* GetModernRenderSystem();
void SetLegacyTextColor(DWORD color);
using FrameOverlayCallback = void (*)();
void SetFrameOverlayCallback(FrameOverlayCallback callback);
}

UiImageHandle LoadUiImage(const char* filename);
