# Render Device and Render States (`smDsx`)

## Purpose

`smDsx` is the engine's thin wrapper around the DirectDraw 4 / Direct3D 3 (DX6-era "immediate-mode retained through IDirect3DDevice3") API.  It owns every low-level object: the DirectDraw4 interface, the primary and back-buffer surfaces, the Z-buffer surface, the D3D3 interface and device, the viewport, and the optional off-screen render-target surfaces used by `FilterEffect`.  All 3D geometry submission (`DrawPrimitive`), per-draw render state changes, texture binding, and page presentation flow through the single global `renderDevice` instance.

The module also records the canonical initial render-state table that the entire scene renderer assumes is in effect at draw-call time.  Any draw path that diverges from those defaults must restore them; the defaults are set exactly once by `InitRender()` and are **never reset globally** on a per-frame basis by `smDsx` itself.

---

## Key Files

| Path | Role |
|---|---|
| `src/shared/smLib3d/smDsx.cpp` | Implementation: device creation, surface management, flip/blit, `InitRender`, thin wrappers |
| `src/shared/smLib3d/smDsx.h` | Class declaration for `RenderDevice`, `DEVICEDESC` struct, typedef aliases |
| `src/shared/smLib3d/smrend3d.h` | Declaration of `smRENDER3D` (holds `AlphaTestDepth`, `ZWriteAuto`, `DeviceRendMode`, etc.) |
| `src/shared/smLib3d/smRend3d.cpp` | `SetD3DRendState()`, `SetD3DRendStateOnlyAlpha()`, `RenderD3D()` — per-draw state switching |
| `src/shared/smLib3d/FilterEffect.cpp` | Optional off-screen render-target chain; uses `renderDevice.CreateSurface`, `SetRenderTarget` |
| `src/shared/smLib3d/smTexture.cpp` | `GetPixelFormatAlphaTexture()` — texture pixel-format enumeration via `renderDevice.EnumTextureFormats` |
| `src/shared/smLib3d/smType.h` | `smRENDVERTEX`, matrix types, clip-status flags, `fONE`, `FLOATNS` |
| `src/shared/smLib3d/smRead3d.h` | `sMATS_SCRIPT_*` material script-state constants |
| `src/shared/smLib3d/smTexture.h` | `smMATERIAL`, `smTEXTUREHANDLE`, `MATRIAL_MAX` (5000) |

---

## API Typedefs

Defined in `src/shared/smLib3d/smDsx.h`:

```
#define DIRECTDRAWSURFACE   LPDIRECTDRAWSURFACE4
#define DRZTEXTURE2         LPDIRECT3DTEXTURE2
#define WINMODE             01        // value 1 (window mode)
```

These two `#define` aliases are used everywhere in the engine instead of the raw DX types.

---

## `DEVICEDESC` Struct (`smDsx.h:16-27`)

```cpp
typedef struct _DEVICEDESC {
    GUID          guid;        // D3D device GUID (HAL / MMX / RGB)
    char          szName[256]; // short device name from EnumDevices
    char          szDesc[256]; // longer description
    BOOL          bIsHardware; // TRUE if dcmColorModel != 0 (HAL path)
    D3DDEVICEDESC Desc;        // full D3D caps from EnumDevices callback
    _DEVICEDESC  *lpNext;      // singly-linked list node
} DEVICEDESC, *LPDEVICEDESC;
```

The list is built inside `DeviceEnumCallback()` (`smDsx.cpp:45-78`).  After enumeration, `FindBestDevice()` (`smDsx.cpp:140-151`) selects the preferred device in priority order: `IID_IDirect3DHALDevice` → `IID_IDirect3DMMXDevice` → `IID_IDirect3DRGBDevice`.

---

## `RenderDevice` Class (`smDsx.h:48-161`)

### Private Members

| Field | Type | Meaning |
|---|---|---|
| `smFlipCount` | `int` | Page-flip counter; odd/even used to throttle video-player and windowed blits |
| `WindowMode` | `int` | 1 = windowed (WINMODE), 0 = fullscreen exclusive |
| `smTextureBPP` | `int` | Bits-per-pixel passed to `SetDisplayMode`; stored for texture-format selection (see `GetPixelFormatAlphaTexture`) |
| `smScreenWidth` | `int` | Framebuffer width in pixels (set from `SetDisplayMode` / `SetDisplayModeWin`) |
| `smScreenHeight` | `int` | Framebuffer height in pixels |
| `lpD3D` | `LPDIRECT3D3` | Root Direct3D 3 interface |
| `lpDDSZBuffer` | `DIRECTDRAWSURFACE` | Z-buffer attached to back buffer |
| `lpD3DViewport` | `LPDIRECT3DVIEWPORT3` | Active D3D viewport |
| `lpD3DDeviceDesc` | `LPDEVICEDESC` | Pointer into the enumerated device list; the selected device |
| `lpD3DDevice` | `LPDIRECT3DDEVICE3` | The rendering device (`IDirect3DDevice3`) |

### Public Members

| Field | Type | Meaning |
|---|---|---|
| `lpDD` | `LPDIRECTDRAW4` | Root DirectDraw 4 interface; accessed externally by `FilterEffect.cpp` |
| `lpDDSPrimary` | `DIRECTDRAWSURFACE` | Primary (front-buffer) surface |
| `lpDDSBack` | `DIRECTDRAWSURFACE` | Back-buffer surface; D3D renders into this |
| `lpDDClipper` | `LPDIRECTDRAWCLIPPER` | Clipper attached to primary (both modes) |
| `D3DRect` | `D3DRECT` | Viewport rectangle `{x1=0, y1=0, x2=Width, y2=Height}`; also used for `Clear2` |

---

## Initialization Lifecycle

### 1. `CreateD3D()` (`smDsx.cpp:185-231`)

1. Calls `DirectDrawCreate(NULL, ...)` to get a `LPDIRECTDRAW`.
2. Upgrades to `IID_IDirectDraw4` via `QueryInterface`.
3. Gets `IID_IDirect3D3` from the DD4 interface.
4. Calls `lpD3D->EnumDevices(DeviceEnumCallback, ...)` to populate a linked list of `DEVICEDESC` nodes.
5. `FindBestDevice()` picks the HAL device, falling back to MMX then RGB software.

### 2. `SetDisplayMode()` / `SetDisplayModeWin()` (`smDsx.cpp:326-550`)

These two code paths differ in cooperative level and surface topology:

**Fullscreen (`SetDisplayMode`, `smDsx.cpp:326-438`):**
- `SetCooperativeLevel(DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWMODEX)`
- `lpDD->SetDisplayMode(Width, Height, BPP, 0, 0)` — hard mode switch
- Creates a **flip chain** primary surface: `DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_VIDEOMEMORY | DDSCAPS_3DDEVICE`, `dwBackBufferCount = 1`
- Gets `lpDDSBack` via `GetAttachedSurface(DDSCAPS_BACKBUFFER)`
- Creates clipper and attaches to primary

**Windowed (`SetDisplayModeWin`, `smDsx.cpp:441-550`):**
- `SetCooperativeLevel(DDSCL_NORMAL)` — no exclusive access
- Creates `lpDDSPrimary` as a bare primary (`DDSCAPS_PRIMARYSURFACE`, no back buffer)
- Creates `lpDDSBack` as a separate **offscreen plain** surface (`DDSCAPS_OFFSCREENPLAIN | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY`)
- Before creating the back buffer, it checks available video memory and **halves the requested resolution** in a loop (`smDsx.cpp:479-487`) until the surface fits: `while (freeMemory < Width * Height * (BPP / 8)) { Width /= 2; Height /= 2; }`
- Creates clipper and attaches to primary (not to back buffer)

**Both paths then:**
- Enumerate Z-buffer pixel format: `lpD3D->EnumZBufferFormats(IID_IDirect3DHALDevice, EnumZBufferCallback, ...)` which selects the first format with `DDPF_ZBUFFER` (`smDsx.cpp:81-89`)
- The selected Z-buffer format is saved to `g_ddpfPixelFormatZ` (`FilterEffect.cpp:12`) for later reuse by `CreateNewRenderTarget`
- Z-buffer placement: `DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY` for hardware devices, `DDSCAPS_ZBUFFER | DDSCAPS_SYSTEMMEMORY` for software
- Attach Z-buffer: `lpDDSBack->AddAttachedSurface(lpDDSZBuffer)`
- Create the D3D device: `lpD3D->CreateDevice(lpD3DDeviceDesc->guid, lpDDSBack, &lpD3DDevice, NULL)`
- Set `D3DRect`, `smScreenWidth`, `smScreenHeight`
- Call `CreateViewport()`

### 3. `CreateViewport()` (`smDsx.cpp:553-612`)

Creates and configures a `D3DVIEWPORT2`:

```
Viewdata.dwX      = 0
Viewdata.dwY      = 0
Viewdata.dwWidth  = D3DRect.x2        (screen width)
Viewdata.dwHeight = D3DRect.y2        (screen height)
Viewdata.dvClipWidth  = 2.0f
Viewdata.dvClipHeight = (float)(D3DRect.y2 * 2.0 / D3DRect.x2)   // aspect-corrected
Viewdata.dvClipX      = -1.0f
Viewdata.dvClipY      = dvClipHeight / 2.0f
Viewdata.dvMinZ       = 0.0f
Viewdata.dvMaxZ       = 1.0f
```

The clip space is a standard `[-1,+1]` X range with Y range `[-(H/W), +(H/W)]` (i.e., 2:aspect in vertical clip space).  After calling `SetViewport2` and `SetCurrentViewport`, if `g_IsCreateFilterEffect` is nonzero, it immediately calls `CreateNewRenderTarget()` to allocate the off-screen render target textures.

### 4. `InitRender()` (`smDsx.cpp:615-650`)

Sets the global render state that the rest of the engine assumes as the persistent baseline.  Called once after device creation, never again by `smDsx`.

---

## Global Render States — Complete Table (`InitRender`, `smDsx.cpp:615-650`)

| State | Value | Meaning |
|---|---|---|
| `D3DRENDERSTATE_ZENABLE` | `TRUE` | Z-buffer enabled |
| `D3DRENDERSTATE_ZWRITEENABLE` | `TRUE` | Z-write enabled |
| `D3DRENDERSTATE_ZFUNC` | `D3DCMP_LESSEQUAL` | Pass if incoming Z ≤ stored Z |
| `D3DRENDERSTATE_TEXTUREHANDLE` | `0` | Null texture (legacy handle API) |
| `D3DRENDERSTATE_DITHERENABLE` | `TRUE` | Hardware dithering on |
| `D3DRENDERSTATE_TEXTUREADDRESS` | `D3DTADDRESS_WRAP` | UV wrapping in both axes |
| `D3DRENDERSTATE_TEXTUREPERSPECTIVE` | `TRUE` | Perspective-correct UV interpolation |
| `D3DRENDERSTATE_TEXTUREMAG` | `D3DFILTER_LINEAR` | Linear magnification filter |
| `D3DRENDERSTATE_TEXTUREMIN` | `D3DFILTER_LINEAR` | Linear minification filter |
| `D3DRENDERSTATE_SPECULARENABLE` | `TRUE` | Specular vertex color is added post-texture |
| `D3DRENDERSTATE_COLORKEYENABLE` | `FALSE` | D3D color-keyed transparency disabled; alpha-test is used instead |
| `D3DRENDERSTATE_TEXTUREMAPBLEND` | `D3DTBLEND_MODULATE` | Texture color × diffuse vertex color |
| `D3DRENDERSTATE_ALPHABLENDENABLE` | `TRUE` | Alpha blending enabled globally |
| `D3DRENDERSTATE_SRCBLEND` | `D3DBLEND_SRCALPHA` | Source factor = source alpha |
| `D3DRENDERSTATE_DESTBLEND` | `D3DBLEND_INVSRCALPHA` | Destination factor = 1 − source alpha |

Then, in `smRender` (the global `smRENDER3D`):

| Field | Value | Set at |
|---|---|---|
| `smRender.AlphaTestDepth` | `60` | `smDsx.cpp:646` |
| `smRender.dwMatDispMask` | `sMATS_SCRIPT_NOTVIEW` (= `0x0400`) | `smDsx.cpp:647` |
| `smRender.DeviceRendMode` | `TRUE` | `smDsx.cpp:648` |
| `smRender.ZWriteAuto` | `FALSE` | `smDsx.cpp:649` |

### Blend Equation (Default / `SMMAT_BLEND_ALPHA`)

```
output_rgb   = src_rgb  * src_alpha   +  dst_rgb  * (1 - src_alpha)
output_alpha = src_alpha * src_alpha  +  dst_alpha * (1 - src_alpha)
```

This is standard premultiplied-alpha-style blending except the source pixel is not pre-multiplied; the GPU multiplies by `src_alpha` at blend time.

### `COLORKEYENABLE = FALSE` and the Implication

DirectDraw color-keying (matching RGB(0,0,0) or a surface color-key and making those pixels transparent) is **disabled at the D3D level**.  Transparency for assets with a "color key" texture is instead handled by alpha-testing: the opacity-map channel (stored in the alpha bits of the 16-bit 1555 or 32-bit surface) is tested against `AlphaTestDepth = 60` at draw time (see *Alpha-Test Details* below).  This means any BMP/TGA asset with RGB(0,0,0) pixels that relies on color-key transparency must carry a separate opacity map (`smTEXTUREHANDLE::NameA`, loaded via `smTexture.Add(name, nameA)`) to be treated as transparent; pure color-key punch-through is not active during 3D scene rendering.

---

## `AlphaTestDepth = 60` — Detailed Behavior

`smRender.AlphaTestDepth` is set to `60` in `InitRender()` (`smDsx.cpp:646`).  It is the `D3DRENDERSTATE_ALPHAREF` value used whenever a material has an opacity map (`smMATERIAL::MapOpacity == TRUE`).

### Where It Is Used

`SetD3DRendState()` and `SetItem2PassD3DRendState()` both contain the same block (`smRend3d.cpp:3980-3987` and `smRend3d.cpp:3747-3754`):

```cpp
if (MapOpacity) {
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAREF, AlphaTestDepth);   // 60
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL);
}
else {
    renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
}
```

**Test condition:** pixel passes if `pixel_alpha >= 60` (out of 255).  Pixels with alpha 0–59 are discarded; pixels with alpha 60–255 are written.

### Artifact Class

The threshold of 60/255 (≈ 23.5%) means that semi-transparent pixels near the edge of a cut-out sprite will either be fully opaque or fully discarded — there is no anti-aliased fringe.  On 16-bit 1555 surfaces (1 alpha bit = 0 or 255 after surface upload), this reduces to a binary transparency test.  On 32-bit or 16-bit 4444 surfaces, intermediate alpha values (1–59) are silently discarded rather than blended.  This can produce a staircase (jagged) edge on cut-out foliage and similar assets.

### `ZWriteAuto = FALSE`

Because `ZWriteAuto` is initialized to `FALSE`, the Z-write state is **never automatically disabled** for transparent materials — the conditional block in `SetD3DRendState()` (`smRend3d.cpp:3989-3994`) is dead for normal renders:

```cpp
if (ZWriteAuto) {
    if (lpMaterial->Transparency > 0.2f)
        renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
    else
        renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
}
```

Consequence: semi-transparent geometry (`BlendType != SMMAT_BLEND_NONE`) writes to the Z-buffer.  Later-drawn transparent geometry behind an already-drawn transparent surface may be Z-rejected, producing incorrect blending when draw order is wrong.

---

## Per-Draw State Changes (`SetD3DRendState`)

Called by `RenderD3D(int MatNum)` (`smRend3d.cpp:4084-4168`) before each `DrawPrimitive` call.  The function signature is:

```cpp
int smRENDER3D::SetD3DRendState(smMATERIAL *lpMaterial, int TexClip);
```

### Texture-Stage Setup

For `SMTEX_TYPE_MULTIMIX` materials (`smRend3d.cpp:3779-3833`): iterates stages 0..`TextureCounter-1`, setting per-stage:

- `D3DTSS_TEXCOORDINDEX` = stage index
- `D3DTSS_COLOROP` = `lpMaterial->TextureStageState[cnt]` if nonzero, else `D3DTOP_MODULATE`
- `D3DTSS_COLORARG1` = `D3DTA_TEXTURE`, `D3DTSS_COLORARG2` = `D3DTA_CURRENT`
- `D3DTSS_ALPHAOP` = `D3DTOP_MODULATE`; both alpha args = texture / current
- `D3DTSS_MINFILTER` / `D3DTSS_MAGFILTER` = `D3DTFN_LINEAR` / `D3DTFG_LINEAR`
- Sets texture via `renderDevice.SetTexture(cnt, ...)` — uses `lpD3DTextureLarge` (high-res swap) if `TexClip==TRUE` and available

Any remaining stages up to 7 are disabled: `D3DTOP_DISABLE`, point filters, null texture.

For `SMTEX_TYPE_ANIMATION` materials (`smRend3d.cpp:3835-3880`): only stage 0 is used.  The animation frame is computed as `(RendStatTime >> Shift_FrameSpeed) & FrameMask` for auto-animation, or read from `lpMaterial->AnimationFrame`.

### Blend Mode State Machine

After texture stages, `SetD3DRendState` sets `D3DRENDERSTATE_TEXTUREMAPBLEND = D3DTBLEND_MODULATE`, then dispatches on `lpMaterial->BlendType` (`smRend3d.cpp:3885-3927`):

| `BlendType` constant | Value | `ALPHABLENDENABLE` | `SRCBLEND` | `DESTBLEND` | Equation |
|---|---|---|---|---|---|
| `SMMAT_BLEND_NONE` | `0x00` | `FALSE` | `ONE` | `ONE` | No blend (additive without alpha, effectively opaque overwrite) |
| `SMMAT_BLEND_ALPHA` | `0x01` | `TRUE` | `SRCALPHA` | `INVSRCALPHA` | Standard alpha blend: `out = src*a + dst*(1-a)` |
| `SMMAT_BLEND_COLOR` | `0x02` | `TRUE` | `SRCCOLOR` | `INVSRCCOLOR` | Color-multiply blend: `out = src*src_rgb + dst*(1-src_rgb)` |
| `SMMAT_BLEND_SHADOW` | `0x03` | `TRUE` | `ZERO` | `SRCCOLOR` | Shadow: `out = dst * src_rgb` (darkens destination) |
| `SMMAT_BLEND_LAMP` | `0x04` | `TRUE` | `SRCALPHA` | `ONE` | Additive with alpha: `out = src*a + dst` (bloom / glow) |
| `SMMAT_BLEND_ADDCOLOR` | `0x05` | `TRUE` | `SRCCOLOR` | `ONE` | Additive color: `out = src_rgb + dst` |
| `SMMAT_BLEND_INVSHADOW` | `0x06` | `TRUE` | `ZERO` | `INVSRCCOLOR` | Inverse shadow: `out = dst * (1 - src_rgb)` |

Constants defined at `src/shared/smLib3d/smType.h:652-658`.

### Cull Mode

```cpp
if (lpMaterial->TwoSide)
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
else
    renderDevice.SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
```
`smRend3d.cpp:3975-3978`.  Default (single-sided) is clockwise culling, consistent with the engine's left-handed coordinate convention.

### Alpha-Test

Applied if the material has an opacity map (see above).

### Z-Write (conditional)

Only modified if `smRender.ZWriteAuto == TRUE` (default `FALSE`; see above).

---

## `SetD3DRendStateOnlyAlpha()` (`smRend3d.cpp:4002-4081`)

A second-pass variant used when `RendAlphaFlag` is set (returned as `MapDualRend` by `SetD3DRendState`).  This happens when a multi-texture material has an opacity map on a sub-stage while also having other stages — the alpha channel needs to be rendered separately to avoid interaction.  It:

1. Finds the first sub-texture with `MapOpacity` and configures only that stage (stage 0 of the second pass).
2. Disables all other stages.
3. Forces `ALPHABLENDENABLE=TRUE`, `SRC=SRCALPHA`, `DEST=INVSRCALPHA` (always ALPHA blend, ignoring `BlendType`).
4. Sets cull mode from `TwoSide`.
5. Disables `ALPHATESTENABLE` unconditionally.

The second `DrawPrimitive` call reuses the same vertex buffer (`RendBuff`) from the first pass.

---

## `SetItem2PassD3DRendState()` (`smRend3d.cpp:3604-3765`)

Used when the global `s_lpItem2PassTexHandle` is set (item "glow/mix" second-pass texture, textures named `mixS_*.bmp` / `mixM_*.bmp`, `smRend3d.cpp:38-42`).  For `SMTEX_TYPE_MULTIMIX`:

- Stage 0: `D3DTOP_MODULATE` (base texture × diffuse)
- Stage 1: `D3DTOP_ADD` (the mix texture is added on top)

Then proceeds with the same blend-mode dispatch as `SetD3DRendState`.  This is the only place where a two-stage operation other than plain MODULATE is set up by default.

---

## Texture Format Selection (`smTexture.cpp:1496-1526`)

Called from `InitTexture()` (`smTexture.cpp:1528-1535`).  `GetPixelFormatAlphaTexture()` calls `renderDevice.EnumTextureFormats` twice:

1. **Alpha format** (`MinAlpha = 8`, stored in `ddTextureFormat`): selects a 16-bit (or 32-bit if `smTextureBPP==32`) format that has at least 8 alpha bits (`dwRGBAlphaBitMask` count ≥ 8).  On typical DX6-era hardware this resolves to **ARGB 4444** (16-bit, 4 alpha bits — but the code checks the bit count of the mask value which is the number of consecutive bits, so 8-bit alpha forces a 32-bit surface on hardware without 4444; on most hardware this lands on **ARGB 8888**).  Textures loaded with a `NameA` (opacity map) use this format.
2. **Default format** (`MinAlpha = 0`, stored in `ddDefaultTextureFormat`): selects the first 16-bit format **without** alpha pixels.  On typical hardware this is **RGB 565**.  Textures without an opacity map use this.

**Implication for 16-bit mode (`smTextureBPP == 16`):**
- Regular textures → RGB 565: no alpha channel, 5/6/5 bits per component.
- Alpha textures → driver-dependent 16-bit alpha format: on most DX6 hardware this is **ARGB 1555** (1 bit alpha).  With only 1 bit alpha, the `AlphaTestDepth` of 60 becomes irrelevant — any nonzero alpha passes and zero alpha fails.

When `smTextureBPP == 32`, both formats become 32-bit, giving full 8-bit alpha precision.

---

## Page Flipping / Present (`Flip()`, `smDsx.cpp:653-678`)

```cpp
int RenderDevice::Flip()
```

Three code paths, checked in order:

1. **Video playback path** (`ParkPlaying && (smFlipCount & 1) == 0`): calls `updateFrameWin_Video()` which blits 4 separate rectangles around the video player region, avoiding the area described by `ParkPlayRect`.
2. **Windowed or focus-lost path** (`WindowMode || (hFocusWnd && (smFlipCount & 1) == 0)`): calls `updateFrameWin()`, which blits the entire back-buffer rectangle to the primary surface using `Blt()`.
3. **Fullscreen flip path**: `lpDDSPrimary->Flip(NULL, DDFLIP_WAIT)`.  If `DDERR_SURFACELOST`, calls `lpDDSPrimary->Restore()` and returns `FALSE`.

`smFlipCount` is incremented only on the fullscreen path (`smDsx.cpp:675`).  The odd/even check on `smFlipCount` in paths 1 and 2 throttles those blits to every other flip, effectively halving the update rate for video frames and windowed focus-lost renders.

---

## `ClearViewport()` (`smDsx.cpp:814-817`)

```cpp
void RenderDevice::ClearViewport(DWORD flags)
{
    lpD3DViewport->Clear2(1UL, &renderDevice.D3DRect, flags, smBackColor, 1, 0L);
}
```

`smBackColor` is an external `DWORD` (ARGB packed color).  `flags` is passed directly — callers use `D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET` to clear both (seen at `HoLogin.cpp:2758` and `HoLogin.cpp:2764`).  The Z clear value is always `1` (far plane).

---

## Public Wrapper Methods (Thin Delegation to `lpD3DDevice`)

All defined in `smDsx.cpp:827-901`.  Each simply forwards to the raw D3D interface member:

| Method | Delegates to |
|---|---|
| `SetRenderState(_D3DRENDERSTATETYPE, DWORD)` | `lpD3DDevice->SetRenderState` |
| `SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE, DWORD)` | `lpD3DDevice->SetTextureStageState` |
| `SetTexture(DWORD sampler, DRZTEXTURE2)` | `lpD3DDevice->SetTexture` |
| `DrawPrimitive(D3DPRIMITIVETYPE, DWORD fvf, LPVOID, DWORD count, DWORD flags)` | `lpD3DDevice->DrawPrimitive` |
| `SetRenderTarget(DIRECTDRAWSURFACE, DWORD index)` | `lpD3DDevice->SetRenderTarget` |
| `GetRenderTarget(DIRECTDRAWSURFACE*)` | `lpD3DDevice->GetRenderTarget` |
| `EnumTextureFormats(LPD3DENUMPIXELFORMATSCALLBACK, LPVOID)` | `lpD3DDevice->EnumTextureFormats` |
| `SetTransform(D3DTRANSFORMSTATETYPE, LPD3DMATRIX)` | `lpD3DDevice->SetTransform` |
| `Blt(target, destRect, src, srcRect, flags, bltfx)` | `target->Blt(...)` |
| `BltFast(target, x, y, src, srcRect, flags)` | `target->BltFast(...)` |
| `CreateSurface(LPDDSURFACEDESC2, DIRECTDRAWSURFACE*, IUnknown*)` | `lpDD->CreateSurface` |
| `BeginScene()` | `lpD3DDevice->BeginScene` |
| `EndScene()` | `lpD3DDevice->EndScene` |

`Blt` logs an error on failure; `BltFast` has the error log **commented out** (`smDsx.cpp:883-885`).

### Accessor Methods

| Method | Returns |
|---|---|
| `GetWindowMode()` | `WindowMode` |
| `GetTextureBPP()` | `smTextureBPP` |
| `GetScreenWidth()` / `GetScreenHeight()` | Framebuffer dimensions |
| `GetFlipCount()` | `smFlipCount` |
| `GetDeviceDesc_IsHardware()` | `lpD3DDeviceDesc->bIsHardware` |
| `GetDeviceDesc_MaxTextureWidth()` / `…Height()` | Max texture dimension from caps |
| `GetDeviceDesc_TextureFilterCaps()` | `Desc.dpcTriCaps.dwTextureFilterCaps` |
| `GetDeviceDesc_TextureCaps()` | `Desc.dpcTriCaps.dwTextureCaps` |
| `GetDeviceDesc_RasterCaps()` | `Desc.dpcTriCaps.dwRasterCaps` |
| `IsDevice()` | `TRUE` if `lpD3DDevice != NULL` |

---

## Render-Device Teardown (`ReleaseD3D()`, `smDsx.cpp:234-307`)

Order of release is important — D3D requires the correct order:

1. `DestroyDevice(lpDeviceDesc)` — frees the `DEVICEDESC` linked list
2. `ReleaseNewRenderTarget()` — releases FilterEffect off-screen surfaces
3. `lpD3DDevice->DeleteViewport(lpD3DViewport)` then release `lpD3DViewport`
4. Release `lpD3DDevice`
5. `lpDDSBack->DeleteAttachedSurface(lpDDSZBuffer)` then release `lpDDSZBuffer`
6. Release `lpDDSBack`
7. Release `lpD3D`
8. Release `lpDDSPrimary`
9. `lpDD->RestoreDisplayMode()` then release `lpDD`

---

## FilterEffect Off-Screen Render Targets (`FilterEffect.cpp`)

If `g_IsCreateFilterEffect` is nonzero, `CreateViewport()` calls `CreateNewRenderTarget()` which allocates three off-screen texture surfaces at fixed sizes (Primary: 1024×1024; Back: 1024×1024; Rate/Back: 256×256), each with its own Z-buffer attachment.  The surfaces are created with `DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE` and are themselves `IDirect3DTexture2` objects (via `QueryInterface(IID_IDirect3DTexture2)`).  This enables render-to-texture for post-process effects (motion blur, ice effect).  The pixel format is inherited from the existing back-buffer surface via `GetSurfaceDesc`.

Guard conditions (`FilterEffect.cpp:64-68`): refuses to create if:
- Resolution > 1024 in either dimension
- Device max texture width/height < 1024

After creation, `renderDevice.SetRenderTarget(renderDevice.lpDDSBack, 0L)` restores the original render target, confirming the allocation did not change the active render target.

---

## `smRENDER3D` Fields Relevant to Device State

The global `smRender` object (`smRend3d.cpp:230`) contains state that controls how `SetD3DRendState` programs the device:

| Field | Type | Init value | Role |
|---|---|---|---|
| `AlphaTestDepth` | `DWORD` | 60 (set by `InitRender`) | `D3DRENDERSTATE_ALPHAREF` when alpha-testing is enabled |
| `dwMatDispMask` | `DWORD` | `sMATS_SCRIPT_NOTVIEW` (0x0400) | Material script-state bits that suppress rendering |
| `DeviceRendMode` | `DWORD` | `TRUE` | If true, `RenderD3D()` wraps the frame in `BeginScene`/`EndScene` |
| `ZWriteAuto` | `int` | `FALSE` | If true, enables auto Z-write disable for transparent materials |
| `RendStatTime` | `DWORD` | (runtime timer) | Used for animated texture frame selection |
| `isRenderOutLine` | `int` | 0 | If > 0, renders outline pass before main pass |

---

## Draw Call Flow (Summary)

```
[Game loop]
  renderDevice.ClearViewport(D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET)
  renderDevice.BeginScene()            ← if DeviceRendMode==TRUE, called in RenderD3D()
    for each material in RendMatrialList:
      SetD3DRendState(material, TexClip)
        SetTextureStageState(...)      ← programs texture pipeline
        SetRenderState(ALPHABLENDENABLE, ...)  ← per BlendType
        SetRenderState(CULLMODE, ...)
        SetRenderState(ALPHATESTENABLE, ...)  ← if MapOpacity
        [conditionally] SetRenderState(ZWRITEENABLE, ...)  ← if ZWriteAuto
      SetD3DRendBuff(RendBuff, MatNum, TexClip)  ← packs DRZD3DTLVERTEX data
      DrawPrimitive(D3DPT_TRIANGLELIST, fvf, RendBuff, count, NULL)
      if (RendAlphaFlag):
        SetD3DRendStateOnlyAlpha(material, TexClip)
        DrawPrimitive(...)             ← second pass for alpha channel
  renderDevice.EndScene()
  renderDevice.Flip()
    fullscreen: lpDDSPrimary->Flip(NULL, DDFLIP_WAIT)
    windowed:   Blt(primary, destRect, back, srcRect, ...)
```

The `sMATS_SCRIPT_RENDLATTER` flag (`smRead3d.h:61`, value `0x2000`) defers a material's `RenderD3D(MatNum)` call to after all non-deferred materials have been drawn, implementing a basic back-to-front sorting bucket for transparent objects.

---

## Constants and Magic Numbers — Exact Values

| Constant | Value | Location | Meaning |
|---|---|---|---|
| `WINMODE` | `1` | `smDsx.h:4` | Default `WindowMode`; set in constructor |
| `smTextureBPP` (default) | `16` | `smDsx.cpp:94` | 16-bit textures unless overridden |
| `AlphaTestDepth` | `60` | `smDsx.cpp:646` | Alpha-ref threshold (0–255) |
| `sMATS_SCRIPT_NOTVIEW` | `0x0400` | `smRead3d.h:56` | dwMatDispMask: materials with this script bit are not submitted |
| `MATRIAL_MAX` | `5000` | `smTexture.h:167` | Maximum materials in a `smMATERIAL_GROUP` |
| `RENDER_FACE_MAX` | `20000` | `smrend3d.h:44` | Maximum render faces per frame |
| `RENDER_VERTEX_MAX` | `20000` | `smrend3d.h:45` | Maximum render vertices per frame |
| `REND_LIGHT_MAX` | `64` | `smrend3d.h:48` | Maximum dynamic lights |
| `dvClipWidth` | `2.0f` | `smDsx.cpp:580` | D3D viewport clip space width |
| `dvMinZ` | `0.0f` | `smDsx.cpp:585` | Near Z in normalized device coordinates |
| `dvMaxZ` | `1.0f` | `smDsx.cpp:586` | Far Z in normalized device coordinates |
| Z clear value | `1` | `smDsx.cpp:816` | Far plane, passed to `Clear2` |
| FilterEffect primary surface size | 1024×1024 | `FilterEffect.cpp:82-83` | Max render-target texture size |
| FilterEffect rate surface size | 256×256 | `FilterEffect.cpp:131-132` | Smaller surface for rate/zoom effects |

---

## Surprising / Implicit Behaviors

### No Per-Frame State Reset

The states set by `InitRender()` are the **assumed baseline** for every draw call.  `SetD3DRendState` changes states and does not restore them afterward.  Each subsequent call to `SetD3DRendState` overwrites the previous material's state.  If `RenderD3D()` is called multiple times (e.g., for deferred materials), the states from the last `SetD3DRendState` call remain active going into the next `SetD3DRendState` call.  The `SPECULARENABLE`, `DITHERENABLE`, `TEXTUREPERSPECTIVE`, `TEXTUREADDRESS`, and `TEXTUREMIN/MAG` states are never touched by `SetD3DRendState` — they remain at the `InitRender` defaults for the entire lifetime of the device.

### `SMMAT_BLEND_NONE` Does Not Disable Blend Correctly

`SMMAT_BLEND_NONE` sets `ALPHABLENDENABLE = FALSE` but also sets `SRCBLEND = ONE`, `DESTBLEND = ONE` (`smRend3d.cpp:3888-3891`).  With `ALPHABLENDENABLE = FALSE`, the blend factor settings are irrelevant and the pixel is written directly.  However, the redundant factor settings could be confusing when debugging state leaks.

### `COLORKEYENABLE = FALSE` Is Permanent

`D3DRENDERSTATE_COLORKEYENABLE` is set to `FALSE` in `InitRender` and **never toggled** anywhere in the engine.  Color-key transparency (the DirectDraw/D3D feature where a specific RGB value makes a pixel transparent) is completely unused.  All transparency is achieved through alpha-testing or alpha-blending.

### Windowed Mode Resolution Auto-Reduction

The windowed path (`SetDisplayModeWin`) silently reduces the rendering resolution if VRAM is insufficient (`smDsx.cpp:479-487`), halving both dimensions each iteration.  The `smScreenWidth` / `smScreenHeight` fields will reflect the actual (reduced) resolution, but the engine does not otherwise notify callers of the change.

### Z-Buffer Format Is Hardware-Selected

`EnumZBufferCallback` cancels on the very first `DDPF_ZBUFFER` format it encounters (`smDsx.cpp:83-88`), so it accepts whatever the driver presents first without specifying depth precision.  On many DX6-era drivers this is 16-bit Z (`D3DFMT_D16`).  16-bit Z with a 0–1 linear range causes significant Z-fighting artifacts on geometry that is not very close together in view space.

### `smFlipCount` Even/Odd Throttle

In fullscreen mode, `smFlipCount` is incremented every flip.  In windowed and focus-lost mode, the test `(smFlipCount & 1) == 0` means the blit only executes on even-numbered invocations of `Flip()`.  Since `smFlipCount` is not incremented on the windowed path, this condition is permanently true when running windowed (odd count never happens), so windowed mode blits every call.  The throttling only activates for the `hFocusWnd` case (window has focus but is not the exclusive fullscreen owner).

---

## Cross-References

- [engine/software-render-pipeline.md](software-render-pipeline.md) — Describes the software transform/clip/raster pipeline in `smRend3d.cpp` that produces the `RendBuff` vertex data consumed by `DrawPrimitive`.
- [engine/materials-and-blend-modes.md](materials-and-blend-modes.md) — Full description of `smMATERIAL`, `ASE_MATERIAL`, `smMATERIAL_GROUP`, `CreateTextureMaterial`, and how `BlendType` / `MapOpacity` / `SelfIllum` affect rendering.
- [engine/smd-smb-format.md](smd-smb-format.md) — On-disk model format; materials embedded in `.smd`/`.smb` files reference the same `BlendType` and texture-name fields.
- [engine/smlib3d-overview.md](smlib3d-overview.md) — Top-level engine overview with file sizes and module responsibilities.
