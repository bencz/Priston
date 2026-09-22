# Textures and Image Loading

## Active OpenGL/D3D11 texture pipeline

The current GPU path is in `src/render/backends/{opengl,d3d11}`, with shared
pixel/mip operations in `src/render/shared/TexturePixels.{h,cpp}` and legacy
BMP/TGA decoding in `src/assets/textures/ImageDecode.cpp`. The DirectDraw
surface reference below is retained for legacy data/compatibility behavior;
its SDK interfaces, original source paths and line numbers are not the current
GPU upload implementation. `src/shared/smLib3d` is now `src/smLib3d`.

### Decode, ownership and upload

World texture lookup starts with the primary legacy Name and, when the first
unsigned NameA byte is >1, the separate opacity path. OpenGL appends `|srgb`
for its optional sRGB variant so differently interpreted textures do not alias.
An empty primary name returns no texture. Failed names are cached until the
cache is cleared; repeated draws do not continuously retry a missing file.
Successful loads and cache hits publish Width/Height back to the legacy handle,
which screen-space atlas helpers need for pixel-to-UV conversion.

Both backends decode BMP/TGA through the shared decoder. D3D11 additionally
uses WIC for other supported formats. OpenGL's world loader is limited to its
BMP/TGA branches; WIC behavior is not a cross-platform format guarantee.
DecodedImage carries integer width/height, an alpha-presence flag and packed
RGBA8 bytes. Image decoding, obfuscated-header handling and
orientation normalization precede mip generation.

`DecodeImageFile(path, out, BmpAlphaMode)` defaults to `Opaque`: world BMP
textures have alpha 255 and `hasAlpha=false`, including 32-bit inputs. This
retains the separate opacity-map contract. The decoder accepts uncompressed
8-bit indexed and 24/32-bit truecolor BMP, including A8/C8 headers, and
uncompressed 16/24/32-bit truecolor TGA, including G8 headers. It does not
support BMP bitfields/RLE or TGA RLE/color maps. A filename extension chooses
the first parser, not the pixel format: the alternate BMP/TGA parser is tried
on failure. Unsupported, oversized or truncated data returns false without
replacing the caller's previous image.

UI consumers (`UiImage`, `UiTextureStore::LoadImage`, `DecodeUiOpacity`)
explicitly select `BmpAlphaMode::UiCoverage`. In 32-bit BI_RGB BMP data, the
fourth byte is interpreted as straight coverage only when there is at least
one nonzero value and at least one value below 255. Fully zero fourth bytes
are treated as unused storage and replaced with 255; fully 255 bytes stay
opaque. Both constant cases set `hasAlpha=false`. Mixed or constant partial
coverage sets `hasAlpha=true` and is retained byte-for-byte, including zero
background and partial edge samples. RGB is never thresholded or modified.
This is an explicit convention for shipped UI assets, not a guarantee that
arbitrary BI_RGB files declare alpha. An intentionally all-transparent BMP
cannot express that intent under this convention; use an alpha-bearing TGA.
Palette reserved bytes are not alpha. TGA alpha behavior is unchanged.

For example, the inventory icon `image/Sinimage/Items/Defense/itda304.bmp`
is an A8 66x88 BI_RGB32 image with authored coverage and a nonblack transparent
background. It is not the model texture under `Items/DropItem`. Ignoring its
coverage leaves a rectangle; treating near-black RGB as transparent also
destroys opaque dark armor detail. UI images with embedded coverage do not
enable the implicit black color key. Images without coverage retain that key;
an explicit `SetColorKey` remains authoritative. Direct UI texture-cache loads
use embedded coverage but do not infer a color key. See
[CPU image and UI submission contracts](render-device-and-states.md#cpu-images-text-workspace-and-ui-submission).

If NameA identifies a path and the color image lacks embedded alpha, its
decoded mask is merged when dimensions match:
`A = floor((mask.R + mask.G + mask.B) / 3)`. RGB is unchanged. Embedded alpha
takes precedence over an external mask. Material blend/alpha-test eligibility
remains independent of loading. UI's DecodeUiOpacity has a stricter failure
contract: absent embedded alpha plus an undecodable/mismatched requested mask
returns false.

D3D11 collects the complete chain into subresource data and creates an immutable
R8G8B8A8_UNORM texture/SRV. OpenGL uploads levels as RGBA8 or its explicit sRGB
variant. World sampling uses mipmapped linear filtering and supported
anisotropy; UI sampling/addressing is separately selected per command.
No compressed-texture container or material PBR interpretation is implied by
this upload path.

TextureResidency tracks cache generations and owners. Pin returns a shared
resource lease; captured world/shadow commands keep that exact GPU generation
alive across owner eviction or cache clearing. Clearing a cache does not
invalidate an already pinned generation. Releases happen on the render thread
with a live device/context. Dynamic UI pixels have separate ordered-update and
pending-HUD rules documented in [render pipeline](../architecture/render-pipeline.md).

### Complete mip-chain contract

`ForEachTextureMip(image, path, authored, srgb, load, emit)` is the shared
chain iterator. It accepts only positive dimensions with at least
`width * height * 4` bytes, validating by division to avoid size overflow.
An invalid base produces no emissions. A valid base is emitted as level zero,
then dimensions are independently floor-halved to a minimum of one until 1×1.
Thus a 5×3 image produces 5×3 → 2×1 → 1×1; a 1×8 image produces
1×8 → 1×4 → 1×2 → 1×1. The current chain is not limited to five levels.

When authored is true, levels 1 through 4 try `name_mmN.ext`, preserving the
original extension spelling. A level is accepted only if loading succeeds,
dimensions exactly match the expected next level and RGBA storage is complete.
Missing, wrong-sized or truncated authored levels are synthesized from the
**previous emitted level**, which may itself be authored. Later authored levels
remain eligible. Levels beyond four are synthesized. The iterator retains
at most two generated/loaded levels; a consumer such as D3D11 may retain copies
of all emitted levels while constructing the GPU resource.

`PrepareWorldTexture` owns authored-mip eligibility for both backends. It first
rejects incomplete base RGBA storage. NameA first-byte values 0 and 1 remain
frozen no-path sentinels. Authored levels are eligible only without an external
mask request and with sRGB disabled. A mask request disables independent authored
color mips even when embedded alpha wins or the requested mask cannot be used.
This conservative rule avoids replacing a decoded opacity chain with unrelated
color-only mip data. It preserves the D3D11 policy on unusual metadata and makes
OpenGL follow the same rule.

Without embedded alpha, a requested mask must decode completely and match both
base dimensions. Invalid masks leave base pixels/alpha-presence unchanged,
produce a load diagnostic and use generated mips; they do not mark an alpha merge
as successful. `ApplyAlphaImage` also validates both RGBA buffers before writing.
World loading remains tolerant of a bad optional mask, unlike the stricter UI
opacity loader. Platform decoder availability itself is unchanged.

### DownsampleRgba: dimensions, footprint and color space

The API takes packed **straight** RGBA8 input, source width/height, distinct
output vector and dimension pointers, plus optional srgb (default false).
Null output pointers return without work. Nonpositive dimensions or truncated
storage clear the output and set both output dimensions to zero. Source and
target must not alias. Alpha is averaged, not coverage-remapped or premultiplied.

Even-sized dimensions use the original 2×2 box, including the one-dimensional
edge cases. RGB and alpha in byte-space mode are truncated integer averages.
When either dimension greater than one is odd, the destination footprint spans
the **whole source extent**; dropping the last row/column is incorrect.
For destination column x, source width S and target width T:

```text
footprint = [x*S/T, (x+1)*S/T)
wx(sx)    = min((x+1)*S, (sx+1)*T) - max(x*S, sx*T)
```

Only overlapping source texels are visited. Y uses the analogous weight.
Each sample has integer weight wx×wy; each channel is the weighted sum divided
by the total weight. Unsigned 64-bit channel accumulators preserve exact
integer weights. A 5→2 reduction shares the middle texel equally between the
two output footprints instead of cropping/duplicating an edge. A lone white
corner in a black 3×3 RGBA image contributes floor(255/9)=28 to its 1×1 mip.
This filtering cost is incurred while building the chain, not per draw/frame.

For srgb=true, RGB bytes are decoded to linear values before averaging:

```text
c <= 0.04045 : linear = c / 12.92
otherwise    : linear = ((c + 0.055) / 1.055)^2.4
l <= 0.0031308 : encoded = 12.92*l
otherwise     : encoded = 1.055*l^(1/2.4) - 0.055
```

Encoded RGB is rounded back to bytes. Alpha always remains a truncated linear
average. Black/white half coverage therefore yields RGB 188 and alpha 127,
not RGB 127, in sRGB mode. This option does not make the rest of the legacy
lighting/composition pipeline linear. No alpha-coverage preservation is applied:
adding it requires a material/threshold-aware texture variant so cutout assets
do not alter ordinary blended/UI alpha.

## Historical DirectDraw texture reference

## Purpose

This document is the exhaustive reference for the smLib3d texture subsystem: how texture
surfaces are created and tracked, how BMP, TGA, and JPEG image files are decoded and
uploaded to DirectDraw surfaces, how the RGB(0,0,0) color-key transparency mechanism
works for BMP surfaces, how the separate-alpha-map (opacity) channel is composed during
upload, how mipmaps are loaded from disk-split files, and how the material-to-texture
binding layer (`smMATERIAL_GROUP`, `smMATERIAL`) connects textures to renderable faces.

The original subsystem described below is software-driven: there is no hardware texture generation. Every
pixel format conversion is done on the CPU, and the result is blitted into a DirectDraw 4
(DX6) surface that is then QI'd to `LPDIRECT3DTEXTURE2` for D3D7 immediate-mode binding.

---

## Key Files

| Path | Role |
|------|------|
| `src/shared/smLib3d/smTexture.cpp` | 4922-line main body: texture table (`smTEXTURE`), material group (`smMATERIAL_GROUP`), all image-decode-and-upload paths, mipmap loading, texture quality levels, the two parallel surface-creation code paths (`smCreateTexture` and `new_smCreateTexture`). |
| `src/shared/smLib3d/smTexture.h` | Declarations for `smTEXTURE`, `smMATERIAL_GROUP`, `smSWAPTEXTURE`, all free functions, and the `SWAPTEXTURE_MAX` / `MIPMAP_FILELIST` / `MATRIAL_MAX` constants. |
| `src/shared/smLib3d/smJpeg.cpp` | 1370-line pure-software JPEG decoder (`class CJpeg`): SOF/DHT/DQT/SOS parse, Huffman decode, dequantization, IDCT, YCbCr-to-BGR conversion. |
| `src/shared/smLib3d/smJpeg.h` | `CJpeg` class declaration; also declares `SET`, `DQT`, `DHT`, `FRAMEHEADER`, `SCANHEADER`. |
| `src/shared/smLib3d/smType.h` | Declares `smTEXTUREHANDLE`, `smMATERIAL`, `ASE_MATERIAL`, `SMMAT_BLEND_*` constants, `MAX_TEXTURE`. |
| `src/shared/smLib3d/smDsx.h` | Defines `DIRECTDRAWSURFACE` = `LPDIRECTDRAWSURFACE4`, `DRZTEXTURE2` = `LPDIRECT3DTEXTURE2`. |
| `src/shared/smLib3d/smd3d.h` | Aggregator header; includes `smTexture.h`, `smJpeg.h`, and the full engine interface. |
| `smrender/nettype.h` | Contains `_WINMODE_DEBUG` and build mode flags; included by `smType.h` to decide `MAX_TEXTURE`. |
| `src/shared/character.cpp` | Defines `GetSpeedSum()` (line 360) — the hash function used for fast texture-name lookup. |

---

## Constants and Limits

All defined in `src/shared/smLib3d/smType.h` and `src/shared/smLib3d/smTexture.h` unless noted.

| Name | Value | Meaning |
|------|-------|---------|
| `MAX_TEXTURE` | 5000 (client) / 8000 (`_W_SERVER`) | Capacity of the flat `smTEXTURE::Texture[]` array. See `smType.h:73-76`. |
| `SWAPTEXTURE_MAX` | 64 | Maximum simultaneous "swap" (large-texture video-memory) slots. `smTexture.h:13`. |
| `MIPMAP_FILELIST` | 5 | Maximum mipmap chain length including the base level. `smTexture.h:26`. |
| `MATRIAL_MAX` | 5000 | Maximum materials in a `smMATERIAL_GROUP`. `smTexture.h:167`. |
| `SQUARE_MODE` | 1 | Mipmap mode: generate chain only for square textures. `smTexture.h:28`. |
| `NOSQUARE_MODE` | 2 | Mipmap mode: generate chain for any texture. `smTexture.h:29`. |
| `AlphaTestDepth` | 60 | Alpha-test reference value set at D3D device init in `smDsx.cpp:646`. Fragments with alpha < 60 are discarded when alpha-testing is active. |
| `TexturHalfSize` | 0/1/2 | Quality-level static: 0 = full size; 1 = half; 2 = quarter. `smTexture.cpp:103`. |

File-type constants (internal to `smTexture.cpp:1845-1847`):

| Name | Value |
|------|-------|
| `smTEXFILETYPE_BMP` | 0 |
| `smTEXFILETYPE_JPG` | 1 |
| `smTEXFILETYPE_TGA` | 2 |

---

## Type Reference

### `smTEXTUREHANDLE` (`src/shared/smLib3d/smType.h:528`)

The leaf unit of texture storage. One slot per unique texture in the global table.

```
struct smTEXTUREHANDLE {
    char  Name[64];            // Primary image file path (BMP/TGA/JPG)
    char  NameA[64];           // Alpha-map file path, or 0x01 sentinel for TGA self-alpha
    DRZTEXTURE2        lpD3DTexture;      // IDirect3DTexture2 pointer (NULL until loaded)
    DIRECTDRAWSURFACE  lpDDSurface;       // LPDIRECTDRAWSURFACE4 (current active surface)
    DRZTEXTURE2        lpD3DTextureLarge; // Large-texture swap slot (set by SetLargeTexture)
    DIRECTDRAWSURFACE  lpDDSSysMemory;    // System-memory copy (used by swap path — currently NULL)
    int   Width, Height;       // Pixel dimensions (set at load time)
    int   UsedTime;            // Swap LRU counter
    int   UseCounter;          // Reference count; 0 = slot available
    int   MapOpacity;          // TRUE if this texture has a real alpha channel
    DWORD TexSwapMode;         // Inherited from global TextureSwapMode at Add() time
    smTEXTUREHANDLE *TexChild; // Optional child texture for multi-texture rendering
};
```

**Key behaviors:**
- `Name[0]` = 0 and `UseCounter` = 0 means the slot is free.
- `NameA[64]` is set to `0x01` (a non-null, non-path sentinel) for 32-bit TGA files after
  load (`new_smCreateTexture`, `smTexture.cpp:4209-4210`). This is how the engine marks
  "has alpha from own channel" without storing an actual filename.
- `lpDDSSysMemory` is set to NULL in the current code even though the swap path previously
  stored a system-memory copy there. The swap subsystem (`SetLargeTexture`) creates its
  own surfaces rather than using this field.
- `VramTotal` is a global DWORD that tracks estimated VRAM usage in bytes at 2 bytes/texel
  (`smTexture.cpp:317`, `smTexture.cpp:479`, `smTexture.cpp:1746`).

---

### `smTEXTURE` (`src/shared/smLib3d/smTexture.h:48`)

Global singleton object `smTexture` (`smTexture.cpp:572`). Manages the flat array of all
loaded textures.

```
class smTEXTURE {
    DWORD             TexSpeedSum[MAX_TEXTURE]; // parallel hash array for fast Find()
    smTEXTUREHANDLE   Texture[MAX_TEXTURE];     // flat texture table
    DIRECTDRAWSURFACE *lpLastTextureSurface;     // pointer into last-allocated slot's surface
    DRZTEXTURE2       *lpLastTexture;            // pointer into last-allocated slot's D3D handle
    CRITICAL_SECTION   cTextureSection;          // guards concurrent texture creation
    smSWAPTEXTURE      SwapTexture[SWAPTEXTURE_MAX]; // video-memory swap slots
    int                SwapCount;                // monotonic counter, incremented by IncTextureFrame
    int                LastTextureCnt;           // index returned by last successful Find
    int                TextureCnt;               // index used by last Add
};
```

---

### `smSWAPTEXTURE` (`src/shared/smLib3d/smTexture.h:36`)

One slot in the large-texture VRAM swap pool.

```
struct smSWAPTEXTURE {
    int                UsedTime;       // Value of SwapCount when this slot was last used
    int                SwapState;      // TRUE when slot is occupied
    DRZTEXTURE2        lpD3DTexture;   // D3D handle for the large surface
    DIRECTDRAWSURFACE  lpDDSurface;    // DirectDraw surface for the large surface
    smTEXTUREHANDLE   *smTextureMaster; // Back-pointer to the owning smTEXTUREHANDLE
};
```

---

### `smMATERIAL` (`src/shared/smLib3d/smType.h:592`)

A render-ready material that holds pointers into the texture table.

```
struct smMATERIAL {
    DWORD           InUse;                  // Non-zero when in use; >1 when referenced by animation too
    DWORD           TextureCounter;         // Number of active entries in smTexture[]
    smTEXTUREHANDLE *smTexture[8];          // Up to 8 multi-texture stages (pointers into smTEXTURE::Texture[])
    DWORD           TextureStageState[8];   // Per-stage texture state flags (from ASE_MATERIAL::BitmapStateState)
    DWORD           TextureFormState[8];    // Per-stage UV transform flags (smTEXSTATE_FS_*)
    int             ReformTexture;          // Sum of TextureFormState values; >0 means UV animation active
    int             MapOpacity;             // TRUE if texture[0] uses a separate alpha map
    DWORD           TextureType;            // SMTEX_TYPE_MULTIMIX (0) or SMTEX_TYPE_ANIMATION (1)
    DWORD           BlendType;              // SMMAT_BLEND_* value
    DWORD           Shade;                  // TRUE = normal vertex lighting; FALSE = unlit
    DWORD           TwoSide;               // TRUE = render both faces (no backface cull)
    DWORD           SerialNum;             // Material serial number
    smFCOLOR        Diffuse;               // Base diffuse color (r,g,b floats)
    float           Transparency;          // 0.0 = opaque; affects collision check flag
    float           SelfIllum;            // Self-illumination factor
    int             TextureSwap;           // TRUE if any texture has lpDDSSysMemory set
    int             MatFrame;             // Last MaterialFrame value when ReSwapMaterial ran
    int             TextureClip;          // TRUE when using swap-in large texture
    int             UseState;             // Mesh usage flags (from ASE script)
    int             MeshState;            // SMMAT_STAT_CHECK_FACE and other flags
    int             WindMeshBottom;        // Wind/blink animation code
    smTEXTUREHANDLE *smAnimTexture[32];    // Animation frame textures
    DWORD           AnimTexCounter;        // Number of animation frames
    DWORD           FrameMask;            // AnimTexCounter-1 (power-of-2 mask for frame index)
    DWORD           Shift_FrameSpeed;     // Right-shift applied to global timer for frame advance
    DWORD           AnimationFrame;        // Current frame index, or SMTEX_AUTOANIMATION (0x100)
};
```

**Blend type constants** (`smType.h:652-658`):

| Constant | Value | D3D Src Blend | D3D Dest Blend |
|----------|-------|---------------|----------------|
| `SMMAT_BLEND_NONE` | 0x00 | `D3DBLEND_ONE` | `D3DBLEND_ONE` |
| `SMMAT_BLEND_ALPHA` | 0x01 | `D3DBLEND_SRCALPHA` | `D3DBLEND_INVSRCALPHA` |
| `SMMAT_BLEND_COLOR` | 0x02 | `D3DBLEND_SRCCOLOR` | `D3DBLEND_INVSRCCOLOR` |
| `SMMAT_BLEND_SHADOW` | 0x03 | `D3DBLEND_ZERO` | `D3DBLEND_SRCCOLOR` |
| `SMMAT_BLEND_LAMP` | 0x04 | `D3DBLEND_SRCALPHA` | `D3DBLEND_ONE` |
| `SMMAT_BLEND_ADDCOLOR` | 0x05 | `D3DBLEND_SRCCOLOR` | `D3DBLEND_ONE` |
| `SMMAT_BLEND_INVSHADOW` | 0x06 | `D3DBLEND_ZERO` | `D3DBLEND_INVSRCCOLOR` |

These values are applied in `smRend3d.cpp:3698-3737`. See `docs/engine/materials-and-blend-modes.md`.

---

### `smMATERIAL_GROUP` (`src/shared/smLib3d/smTexture.h:102`)

Owns a heap-allocated `smMATERIAL[]` array of up to `MaxMaterial` entries.

```
class smMATERIAL_GROUP {
    DWORD     Head;                  // serialization guard word
    smMATERIAL *smMaterial;          // heap array [0..MaxMaterial)
    DWORD     MaterialCount;         // next-free index (incremented by each Add* call)
    int       ReformTexture;         // count of materials with active UV animation
    int       MaxMaterial;           // capacity of smMaterial[]
    int       LastSearchMaterial;    // state for FindNext...
    char      szLastSearchName[64];  // last searched texture name
};
```

The global singleton `smMaterialGroup` (pointer, `smTexture.cpp:1320`) is allocated by
`InitMaterial()`. The global `smMaterial` pointer is an alias into
`smMaterialGroup->smMaterial` (`smTexture.cpp:1327`).

---

### `smSWAPTEXTURE` format structures (`src/shared/smLib3d/smTexture.h:36`)

See the smSWAPTEXTURE struct above.

---

## Pixel Format Variables

Two module-level `DDPIXELFORMAT` structs guide all surface creation:

| Variable | Role |
|----------|------|
| `ddTextureFormat` | Alpha-capable format: 16-bit with at least 8 alpha bits (or 32-bit if device reports 32). Used for TGA 32-bit and for surfaces paired with an opacity map. |
| `ddDefaultTextureFormat` | No-alpha format: 16-bit with no alpha bits (or 32-bit). Used for opaque BMP and TGA 24-bit surfaces. |

Both are populated once at startup by `GetPixelFormatAlphaTexture()` (`smTexture.cpp:1496`),
which calls `renderDevice.EnumTextureFormats()` with a callback
`TextureSearchCallback` (`smTexture.cpp:1426`). The callback:
1. Rejects luminance/bump formats.
2. Rejects palettized formats.
3. Rejects formats below 16 bpp.
4. For the alpha format: requires `DDPF_ALPHAPIXELS` and a minimum of 8 alpha bits
   (`smTexture.cpp:1505`, `smTexture.cpp:1481`).
5. For the default format: requires the absence of `DDPF_ALPHAPIXELS`.
6. Accepts the first match at the requested BPP (16 or 32 depending on
   `renderDevice.GetTextureBPP()`).

**Consequence**: On a typical DX6/DX7 hardware device the alpha format is almost always
ARGB 4444 (4 alpha, 4R, 4G, 4B) or ARGB 1555 — whichever the driver enumerates first
with ≥8 alpha bits. The no-alpha format is typically RGB 565 or XRGB 1555. The exact
layout is not hard-coded; all pixel-packing uses runtime mask/shift extraction from
`DDPIXELFORMAT::dwRBitMask`, `dwGBitMask`, `dwBBitMask`, `dwRGBAlphaBitMask`.

---

## Pixel-Packing Formula

Every surface-writer uses the same pattern (shown in full in `LoadDibSurfaceAlpha`,
`smTexture.cpp:2567`, and repeated in `DrawSurfaceFromDib`, `smTexture.cpp:2767`):

```c
// Compute bit-field position and width from mask:
Shift[channel]      = trailing zero count of Mask[channel]
ShiftPixel[channel] = number of set bits in Mask[channel]

// Pack an 8-bit source component 'v' into the target word:
v_packed = ((v >> (8 - ShiftPixel[channel])) << Shift[channel]) & Mask[channel]

// Combine all channels:
pixel = r_packed | g_packed | b_packed | a_packed

// Write:
if (MaskAll <= 0xFFFF):   *(WORD*)dest = (WORD)pixel;   dest += 2;
else:                      *(DWORD*)dest = pixel;         dest += 4;
```

`MaskAll = Mask[0]|Mask[1]|Mask[2]|Mask[3]`. When `MaskAll <= 0xFFFF`, all four channels
fit in 16 bits and the surface pixel is 2 bytes wide; otherwise it is 4 bytes wide.

---

## Name Hashing and Deduplication

`smTEXTURE::Add()` (`smTexture.cpp:236`) hashes the filename before searching the table:

```c
DWORD dwCode = GetSpeedSum(name);   // character.cpp:360
TexNum = Find(dwCode, name);
```

`GetSpeedSum` (`src/shared/character.cpp:360-388`) computes:

```
Sum2 = sum over i of: toupper(name[i]) * (i+1)
dwSum = sum over i of: toupper(name[i]) * (i*i)
len = strlen(name)
return (dwSum << 24) | (len << 16) | Sum2
```

(Lowercase ASCII letters are uppercased by subtracting 0x20 before weighting.)

`Find()` (`smTexture.cpp:220`) scans `TexSpeedSum[]` for a matching hash, then does a
case-insensitive `_stricmp` for confirmation. Because `GetSpeedSum` in the `smrender`
glue always returns 0 (`smrender/glue.cpp:36`), the dedup is effectively disabled in
non-game builds — the Find always misses and every `Add` creates a new slot.

On a cache hit, `UseCounter` is incremented and the existing slot is returned. On a miss,
the first slot with `UseCounter==0` is allocated, `Name` and optionally `NameA` are
stored, `UseCounter` is set to 1, and `TexSwapMode` is initialized from the module-global
`TextureSwapMode`.

---

## Texture Quality Levels (`smSetTextureLevel`)

`smTexture.cpp:130`. Controls two module-level statics:

| Level | `TextureSwapMode` | `TexturHalfSize` | Description |
|-------|-------------------|-------------------|-------------|
| 0 | FALSE | 0 | Full-size textures, all in VRAM; no system-memory swap. |
| 1 | TRUE | 0 | Full-size; large textures can be swapped out. |
| 2 | TRUE | 1 | Half-size (dimensions divided by 2) with swap. |
| 3 | TRUE | 2 | Quarter-size (dimensions divided by 4) with swap. |

`TexturHalfSize` is used in `new_smCreateTexture` (`smTexture.cpp:4233`) and
`smCreateTexture` (`smTexture.cpp:3585`) to trigger a second Blt-scaled-down surface
after loading, when the loaded texture is larger than 32x32 and the texture handle has
`TexSwapMode` set.

---

## Load Path Overview

### Phase 1 — Registration (deferred loading)

`smTexture.Add(name, nameA)` registers the filename(s) and returns a
`smTEXTUREHANDLE*`. No pixel data is read at this point. `lpD3DTexture` remains NULL.
This is called from `smMATERIAL_GROUP::AddMaterial`, `CreateTextureMaterial`,
`CreateAnimationMaterial`, and `LoadFile`.

### Phase 2 — Actual Load

`ReadTextures()` → `smTEXTURE::ReadTexture()` → scans `Texture[0..MAX_TEXTURE)` for
entries with `UseCounter > 0` and `lpD3DTexture == NULL`, then calls
`new_smCreateTexture(handle)` (or `smCreateTexture` in the older code path) under the
critical section. The critical section (`cTextureSection`) protects `Texture[]` and
`SwapTexture[]`.

`smMATERIAL_GROUP::ReadTextures(MipMap)` (`smTexture.cpp:1260`) is the material-aware
variant that iterates all materials and calls `smCreateTexture` for each unrealized handle,
allowing per-material mipmap control.

---

## File Format Detection (`GetTextureFileType`)

`smTexture.cpp:1850`. Scans backward from the end of the filename for the last `.`,
then case-insensitively compares the extension:

| Extension(s) | Returns |
|---|---|
| `.jpg`, `.JPG` | `smTEXFILETYPE_JPG` (1) |
| `.bmp`, `.BMP` | `smTEXFILETYPE_BMP` (0) |
| `.tga`, `.TGA` | `smTEXFILETYPE_TGA` (2) |
| `.stg` | `smTEXFILETYPE_JPG` (treated as JPEG) |
| `.sta` | `smTEXFILETYPE_TGA` (treated as TGA) |

Unknown extensions return -1, which causes `new_smCreateTexture` to return -1 immediately.

---

## BMP Loading

### `new_LoadDib(Filename)` / `LoadDib(Filename)` (`smTexture.cpp:4338` / `smTexture.cpp:1663`)

Both functions open the file directly via `CreateFile` / `ReadFile`.

**BMP magic word check** (`smTexture.cpp:4351`, `smTexture.cpp:1677`):
```c
if (bmfh.bfType != *(WORD*)"BM" &&
    bmfh.bfType != *(WORD*)"C8" &&
    bmfh.bfType != *(WORD*)"A8") return NULL;
```

- `"BM"` = standard BMP.
- `"C8"` = accepted but not further processed (no special branch).
- `"A8"` = a trivially obfuscated BMP: the `BITMAPFILEHEADER` bytes are reversed by
  subtracting `(index * index)` from each byte: `byte[i] -= (i*i)`. This produces the
  real header. No data-body encryption is applied (`smTexture.cpp:1681-1692`).

The old `LoadDib` allocates heap memory (`new BYTE[dwDibSize]`). The new `new_LoadDib`
reads into the global `g_DibImageDateBuff[(1024*768)*4]` (`smTexture.cpp:8`) — a static
3 MiB buffer, sufficient for up to 1024×768×4 bytes. Textures larger than this will
silently overflow; in practice the engine caps textures at 512×512 (checked at mipmap
setup) so overflow does not occur in normal operation.

`GetDibBitsAddr`, `GetDibWidth`, `GetDibHeight`, `GetDibBitCount` (`smTexture.cpp:1604`)
are standard DIB helpers. The engine only handles 24-bit BMP in `DrawSurfaceFromDib`
(`smTexture.cpp:2729`); other bit depths result in `return FALSE` silently.

### BMP Near-Black Clamping (`DrawSurfaceFromDib`, `smTexture.cpp:2762`)

For every 24-bit BMP pixel with a non-zero but near-black value:

```c
if ((r + g + b) > 0 && r < 9 && g < 9 && b < 9) {
    r = g = b = 9;
}
```

This prevents any source pixel from encoding as exact RGB(0,0,0) in the final surface
(which is the color-key color for `LoadDibSurface`). A pixel that is exactly (0,0,0) is
left alone (the `(r+g+b)>0` guard), so true black from a black BMP pixel (all zeros) is
not affected — only "almost-black" art pixels (any channel 1..8) are bumped to 9.

**Consequence**: BMP source art with per-channel values in [1,8] will be shifted slightly
toward (9,9,9). This is invisible at normal viewing distances in 16-bit output.

### BMP Row Order

BMP scanlines are stored bottom-up in the DIB. `DrawSurfaceFromDib` (`smTexture.cpp:2741`)
starts writing the destination surface at row `height-1` (topmost in the surface) and
decrements `pBuff_k` by `ddsd.lPitch` each row, effectively flipping the image.

---

## BMP Color-Key Transparency (`LoadDibSurface`)

`LoadDibSurface(Filename, SysMem)` (`smTexture.cpp:2611`) is called only for non-texture
surfaces (UI, offscreen planes). After uploading pixel data it calls:

```c
DDCOLORKEY ColKey;
ColKey.dwColorSpaceLowValue  = RGB(0,0,0);
ColKey.dwColorSpaceHighValue = RGB(255,255,255);
lpDDSurface->SetColorKey(DDCKEY_SRCBLT, &ColKey);
```

`smTexture.cpp:2654-2658`. This registers a source-blt color key spanning the **entire
color space** (low=black, high=white). Under DirectDraw, `DDCKEY_SRCBLT` with a range
means any pixel within that range is keyed-out (transparent) during a BltFast/Blt. With
a range of (0,0,0)-(255,255,255) this keys out every pixel — which is clearly not the
intended behavior for a color-key blit.

The same pattern appears in `new_LoadBmpSurfaceOffscreen` (`smTexture.cpp:4916-4919`).

In practice, the color-keyed surfaces produced here are used with `DDBLTFAST_NOCOLORKEY`
in most blit calls (e.g., the map texture blit at `smTexture.cpp:3901`), so the wide key
range has no visible effect. The color-key infrastructure on these surfaces is vestigial.

**For texture surfaces uploaded to D3D** (the main path through `smCreateTexture` /
`new_smCreateTexture`), `SetColorKey` is **never called**. Transparency for textured
geometry is handled exclusively through the alpha channel embedded in the surface and the
D3D alpha-test (reference 60, `smDsx.cpp:646`) and alpha-blend (`SMMAT_BLEND_*`) states.
There is no color-keyed texture path.

---

## TGA Loading

### `new_LoadTga(Filename)` / `cTGA::LoadTga(Filename)` (`smTexture.cpp:4387` / `smTexture.cpp:1742`)

Both parse the 18-byte TGA header (`TGAHeader[0x12]`).

**TGA "G8" obfuscation** (`smTexture.cpp:1763`, `smTexture.cpp:4402`):
If `TGAHeader[0]=='G' && TGAHeader[1]=='8'`, each header byte is decrypted:
```c
byte[i] -= (i * i);
```
This is identical to the BMP "A8" obfuscation applied to the header only. The pixel body
is read raw afterward.

**Width/Height**: `TGAHeader[0xC..0xD]` = little-endian width, `TGAHeader[0xE..0xF]` =
little-endian height.

**Vertical flip flag**: `TGAHeader[0x11] & 0x20`.
- If the bit is set (`smTexture.cpp:1779`): image is stored top-down → `SwapHeight = FALSE`.
- If clear: image is stored bottom-up (standard TGA default) → `SwapHeight = TRUE`.

All TGA rendering helpers honor `SwapHeight` to flip scanlines into the surface.

**Bit depth** (`TGAHeader[0x10]`):

| Depth | Action |
|-------|--------|
| 16 | Decoded from RGB555 to 24-bit BGR: each 5-bit component is expanded to 8 bits as `(c<<3)|(c>>2)`. `cTGA::LoadTga:1786`. |
| 24 | Read directly as BGR bytes. Max 1024×1024 (`cTGA::LoadTga:1806-1812`). |
| 32 | Read as BGRA bytes. Max 1024×1024. Alpha used for `a` in the pixel-packer. `cTGA::LoadTga:1813-1820`. |

`new_LoadTga` reads into `g_DibImageDateBuff`, updates `g_DibLastReadWidth`,
`g_DibLastReadHeight`, `g_TgaLastBitCnt`, `g_TgaLastSwapHeight`. Only 24 and 32 bit
are handled; 16-bit is not supported in the new path (`smTexture.cpp:4427-4441`).

### TGA 32-bit Alpha

When a 32-bit TGA is loaded, the alpha channel is in `dAddr[pBuff+3]`. The new-path
surface writer `New_DrawSurfaceFromTga` (`smTexture.cpp:4542`) copies it directly:

```c
if (g_TgaLastBitCnt == 32) a = dAddr[pBuff + 3];
else                        a = 255;
```

For 24-bit TGA, alpha is hardcoded to 255. The surface is created with `ddTextureFormat`
(the alpha-capable format) so the hardware sees the alpha values.

`new_smCreateTexture` sets `lpTexHandle->MapOpacity = TRUE` for all TGA files
(`smTexture.cpp:4208`), even 24-bit ones. `MapOpacity` means "use alpha texture format".
For 24-bit TGA, alpha is 255 throughout, so alpha-test/blend will behave opaquely.

### TGA Self-Alpha Sentinel

After `new_smCreateTexture` processes a TGA file, if `NameA[0]` is still zero (no
separate opacity map), it writes `0x01` there (`smTexture.cpp:4210`). This ensures that
the alpha-capable `ddTextureFormat` is selected for any future swap-surface creation
(`smTexture.cpp:422-427` in `SetLargeTexture`), instead of `ddDefaultTextureFormat`.

---

## JPEG Loading (`CJpeg`)

`src/shared/smLib3d/smJpeg.cpp` contains a complete hand-written baseline JPEG decoder with
no external dependencies.

### Constructor/Destructor (`smJpeg.cpp:20-43`)

`CJpeg()` zeroes `m_pData` and initializes all 20 Huffman table `Flag` entries to FALSE.
`~CJpeg()` deletes `m_pData` and all allocated Huffman table arrays.

### `LoadJPG(FileName)` (`smJpeg.cpp:45`)

```
open file with _lopen(FileName, OF_READWRITE)   // note: OF_READWRITE even for read-only access
allocate m_pBuf, read entire file with _lread
loop:
  FindETC()  → skip/parse APP/DRI markers
  FindDHT()  → load Huffman tables
  FindDQT()  → load quantization tables
  FindSOF()  → load frame header (image dimensions, sampling factors)
  FindSOS()  → load scan header, then call Decode()
until EOI marker (0xff 0xd9)
delete m_pBuf
```

On return, `m_pData` points to a heap-allocated buffer of decoded BGR pixel data (3
bytes/pixel, bottom-up order, each row padded to a multiple of 4 bytes). `m_pData` is
`NULL` on error.

### `FindSOI()` (`smJpeg.cpp:82`)

Scans forward from `m_Index` until `0xff 0xd8` is found. Advances `m_Index` past it.

### `FindETC()` (`smJpeg.cpp:230`)

Skips `APPn` markers (`0xffex`) and `JPGn` markers (`0xfffx`); parses `DRI` (Define
Restart Interval, `0xffdd`) to set `Ri`.

### `FindDQT()` (`smJpeg.cpp:189`)

Parses `0xffdb` quantization table segment. Extracts table number from the low nibble of
the first byte, copies 64 bytes into `TbQ[Tq].Q[]`.

### `FindDHT()` (`smJpeg.cpp:89`)

Parses `0xffc4` Huffman table definition. For each table in the segment:
1. Reads the table ID byte (0–19 stored in `TbH[]`).
2. Reads the 16 BITS[] counts.
3. Allocates `HUFFCODE[]`, `HUFFSIZE[]`, `HUFFVAL[]` arrays.
4. Generates HUFFSIZE[] from the BITS[] counts (standard JPEG process).
5. Generates HUFFCODE[] (canonical codes).
6. Computes `MINCODE[i]`, `MAXCODE[i]`, `VALPTR[i]` for the linear decoder.

`Th` (the table index byte) can range 0–19; both DC (Th < 16) and AC (Th >= 16) tables
are stored in the same `TbH[20]` array.

### `FindSOF()` (`smJpeg.cpp:208`)

Parses `0xffc0` (SOF0, baseline DCT). Reads:
- `FrameHeader.Y` = image height
- `FrameHeader.X` = image width
- `FrameHeader.Nf` = number of components (3 for YCbCr color JPEG, 1 for grayscale)
- Per-component: component ID, horizontal and vertical sampling factors, quantization
  table index

### `FindSOS()` (`smJpeg.cpp:248`)

Parses `0xffda` scan header:
- `ScanHeader.Ns` = number of components in scan
- Per-component: selector, DC table ID (`Td`), AC table ID (`Ta`)

Then calls `Decode()`.

**Dimension rounding**: Before calling `Decode()`, `FindSOS` pads `FrameHeader.X` and
`FrameHeader.Y` to multiples of `8*Hmax` and `8*Vmax` respectively (`smJpeg.cpp:284-287`).
The real (un-padded) dimensions are kept in `m_rWidth` and `m_rHeight` for use when
clipping the output buffer.

### `Decode()` (`smJpeg.cpp:576`)

1. Allocates `m_pData = new BYTE[FrameHeader.X * FrameHeader.Y * 3]`.
2. Resets `PrevDC[3]` to 0 (DC predictors).
3. Allocates `MCU = new SET[Vmax * Hmax * 64]`.
4. Iterates over MCU grid (`mx × my` MCUs) calling `DecodeMCU(j, i)` for each.
5. Handles restart markers every `Ri` MCUs.
6. Deletes `MCU`.
7. Calls `ConvertYUV2RGB()`.

### `DecodeMCU(mx, my)` (`smJpeg.cpp:525`)

Decodes one Minimum Coded Unit at grid position `(mx, my)`. For each component `k`:
1. Computes subsampling ratios: `Rh = Hmax / H[k]`, `Rv = Vmax / V[k]`.
2. Calls `DecodeDU(k)` for each `H[k] * V[k]` block.
3. After each block, upsamples by Rh/Rv into the MCU buffer via nested loops.
4. Copies the MCU buffer into `m_pData` at the correct row/column offset.

The data is stored in `m_pData` interleaved as `Y Cb Cr` triplets per pixel.

### `DecodeDU(N)` (`smJpeg.cpp:405`)

Decodes one 8×8 data unit for component `N`:
1. `DecodeDC(ScanHeader.Td[N])` — Huffman decodes the DC coefficient difference.
2. `DecodeAC(ScanHeader.Ta[N] + 16)` — Huffman decodes AC coefficients (table index
   offset by 16 to separate DC/AC in the shared `TbH` array).
3. Adds `PrevDC[N]` and updates the predictor (DPCM restoration).
4. Dequantizes all 64 ZZ[] coefficients using `TbQ[FrameHeader.Tq[N]].Q[i]`.
5. `Zigzag()` — reorders the 64 ZZ[] values from zigzag back to 8×8 raster order.
6. `IDCT()` — 2D separable IDCT using floating-point.
7. Level-shifts each coefficient by +128, clamps to [0, 255].

### `Zigzag()` (`smJpeg.cpp:447`)

Uses a hard-coded 64-element index table to reorder `ZZ[64]` from zigzag order to
natural order. The table encodes the standard JPEG zigzag scan pattern.

### `IDCT()` (`smJpeg.cpp:470`)

2D separable IDCT using a precomputed 8×8 cosine matrix `dct_coeff[8][8]`. The
implementation:
1. Column pass: `tmp1[coeff][x] = sum over index of ZZ[index*8+x] * dct_coeff[index][coeff]`
2. Row pass: `ZZ[y*8+coeff] = (sum over index of tmp1[y][index] * dct_coeff[index][coeff]) / 4`

The divide-by-4 in the row pass accounts for JPEG normalization conventions. This is
float arithmetic with no lookup tables; it is slow compared to fast IDCT algorithms but
correct.

### `ConvertYUV2RGB()` (`smJpeg.cpp:639`)

After `Decode()` fills `m_pData` as YCbCr triplets, `ConvertYUV2RGB()`:

1. Applies standard ITU-R BT.601 YCbCr-to-RGB conversion per pixel:
```
R = Y + 1.402*(Cr-128)
G = Y - 0.34414*(Cb-128) - 0.71414*(Cr-128)
B = Y + 1.772*(Cb-128)
```
   Components are clamped to [0,255].

2. Writes the result **in place** back to `m_pData` as **BGR** triplets (B first, then G,
   then R). This matches the BMP/DIB channel order expected by the surface writers.
   (`smJpeg.cpp:670-672`.)

3. For grayscale JPEG (`ScanHeader.Ns == 1`): writes Y to all three BGR bytes.

4. **Clips the padded dimensions** back to `m_rWidth × m_rHeight`: allocates a new
   buffer, copies rows with stride `(m_rWidth*3+3)/4*4` (4-byte aligned), then frees
   the old buffer and updates `FrameHeader.X/Y` (`smJpeg.cpp:684-700`).

5. **Vertical flip**: swaps rows `i` and `height-1-i` for `i` in `[0, height/2)`. After
   this flip `m_pData[0]` is the top-left pixel of the image in the same bottom-up order
   that BMP/TGA use (`smJpeg.cpp:705-713`).

### Pixel Format Produced by CJpeg

`m_pData` after `LoadJPG` returns:
- Layout: bottom-up scanlines, 3 bytes per pixel, **BGR** order (byte 0 = Blue, byte 1 =
  Green, byte 2 = Red).
- Row stride: `(m_rWidth * 3 + 3) & ~3` (padded to 4 bytes).
- Dimensions: `GetWidth()` = `FrameHeader.X` = `m_rWidth`, `GetHeight()` = `FrameHeader.Y` = `m_rHeight`.

`DrawSurfaceFromJpeg` (`smTexture.cpp:2864`) reads:
```c
pBuff = (height-i-1)*width*3 + j*3;  // bottom-up traversal = top-down on screen
b = dAddr[pBuff]; g = dAddr[pBuff+1]; r = dAddr[pBuff+2];
a = 255;  // JPEG surfaces have no alpha
```
Because the flip was already applied by `ConvertYUV2RGB()`, the `(height-i-1)` indexing
effectively reverses it again, producing correct top-to-bottom surface output.

JPEG textures always receive `a = 255` (fully opaque). They are uploaded with
`ddDefaultTextureFormat` (no-alpha format) when used as the primary texture without an
opacity map. When paired with an opacity-map file (TGA or BMP), `LoadDibSurfaceAlpha`
handles the composition using the alpha-capable format.

---

## Alpha/Opacity Map Composition

When `NameA[0] != 0` at load time, the texture has a separate alpha (opacity) map. This
is handled by `LoadDibSurfaceAlpha()` (`smTexture.cpp:2247`) for single-surface creation,
and `LoadDibSurfaceAlphaMipMap()` (`smTexture.cpp:1901`) for per-mip-level creation.

Both functions:
1. Load the color image (BMP, JPG, or TGA) to get `dAddr`, `width`, `height`, `BitCnt`.
2. Load the alpha image (BMP, JPG, or TGA) to get `dAddrAlpha`, `AlphaBitCnt`.
3. Create a DirectDraw surface using `ddTextureFormat` (alpha-capable).
4. Lock the surface and iterate all pixels, composing:

```c
// Color source: BGR from primary image
b = dAddr[pBuff];
g = dAddr[pBuff+1];
r = dAddr[pBuff+2];

// Alpha source: depends on AlphaBitCnt of the opacity file
if (AlphaBitCnt == 8):
    a = dAddrAlpha[pBuffAl];               // grayscale: direct byte
if (AlphaBitCnt == 24 or 32):
    a = (dAddrAlpha[pBuffAl]              // average of R,G,B channels
       + dAddrAlpha[pBuffAl+1]
       + dAddrAlpha[pBuffAl+2]) / 3;
if source image is 32-bit TGA:
    a = dAddr[pBuff+3];                    // alpha from primary image itself
```

   Then pack all four channels into the surface using the standard mask/shift formula.

**Consequence**: An 8-bit grayscale BMP can serve as the alpha mask, or any 24/32-bit
image can serve (its luma is computed as an arithmetic mean of B, G, R rather than a
proper luminance formula). The RGB channels of the opacity image are discarded except
for the averaging.

The function returns `NULL` (-1 or -2) in several error cases:
- `-1`: primary image file not found or wrong size.
- `-2`: alpha image file not found, wrong size, or surface creation failure.

---

## Mipmap Loading

The historical DirectDraw path uses disk-supplied mipmap levels rather than
hardware or software generation. The active backend's complete generated chain
and odd-dimension area filter are specified above.

### Naming Convention

For a texture at `path/name.ext`, the mipmap levels are named:
```
path/name.ext          → level 0 (base, full size)
path/name_mm1.ext      → level 1 (half size)
path/name_mm2.ext      → level 2 (quarter size)
path/name_mm3.ext      → level 3
path/name_mm4.ext      → level 4
```

The suffix strings are in `MipMapFileListBuff[5]` = `{"", "_mm1", "_mm2", "_mm3", "_mm4"}`.
(`smTexture.cpp:107`).

### Eligibility Check (`MipMapModeCreate`, `MipMapCreateTextureCheck`)

Mipmaps are only attempted when:
- `MipMap` parameter to `smCreateTexture` / `ReadTextures` is non-zero.
- `MipMapModeCreate != 0` (`SQUARE_MODE` or `NOSQUARE_MODE`).
- Source texture is smaller than 512×512.
- For `SQUARE_MODE`: texture must be square (`width == height`).

`MipMapCreateTextureCheck(width, height, MipMapCount)` (`smTexture.cpp:3021`) then
validates that the texture size is appropriate for the chain length:

| MipMapCount | Minimum size required |
|-------------|----------------------|
| 5 | 256×256 exactly |
| 4 | 128×128 |
| 3 | 64×64 |
| 2 | 32×32 |

Any texture larger than 256 in either dimension returns 0 (fail).

### DirectDraw Mipmap Chain Creation

When mipmaps are available, the DDSURFACEDESC2 is set up as:
```c
ddsd.dwFlags       = DDSD_CAPS|DDSD_WIDTH|DDSD_HEIGHT|DDSD_PIXELFORMAT|DDSD_MIPMAPCOUNT;
ddsd.dwMipMapCount = MipMapCount;
ddsd.ddsCaps.dwCaps  = DDSCAPS_MIPMAP | DDSCAPS_COMPLEX | DDSCAPS_TEXTURE;
ddsd.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE;
```
`smTexture.cpp:3248-3255`.

DirectDraw automatically chains the mipmap levels as attached surfaces. The engine
traverses the chain via `GetAttachedSurface(DDSCAPS_TEXTURE|DDSCAPS_MIPMAP)` and loads
each level from its corresponding `_mmN` file. Each level's file must exactly match the
halved dimensions, otherwise loading is aborted and the surface chain is released.

For alpha textures with mipmaps, `LoadDibSurfaceAlphaMipMap` is called per level with
both the color and alpha file paths for that level.

---

## Surface Creation and D3D Handle

After pixel data is uploaded, `smCreateTexture` / `new_smCreateTexture` acquires the D3D
texture interface:

```c
lpDDSurface->QueryInterface(IID_IDirect3DTexture2, (LPVOID*)&lpD3DTexture);
```

On success: `lpTexHandle->lpDDSurface = lpDDSurface; lpTexHandle->lpD3DTexture = lpD3DTexture`.
On failure: the surface is released, `lpDDSurface = NULL`, and the function returns 0.

For hardware devices, surfaces are created with `DDSCAPS_TEXTURE | DDSCAPS2_TEXTUREMANAGE`
(texture-managed, not explicitly in VRAM or system memory). For software (non-hardware)
devices: `DDSCAPS_SYSTEMMEMORY | DDSCAPS_TEXTURE`.

The fallback for textures > 256×256 that fail initial surface creation (`hresult != DD_OK`)
is to retry with `DDSCAPS_SYSTEMMEMORY` and set `TexHalf = TRUE`, which triggers the
half-size downscale pass afterward (`smTexture.cpp:3282-3295`).

---

## VRAM Accounting

`VramTotal` (global DWORD, `smTexture.cpp:75`) tracks estimated VRAM usage:

- Each texture added: `VramTotal += width * height * 2` (always 2 bytes/texel, even for
  32-bit surfaces). `smTexture.cpp:1746`, `smTexture.cpp:3746`.
- Each texture removed: `VramTotal -= width * height * 2`. `smTexture.cpp:317`.
- Swap textures similarly credited/debited. `smTexture.cpp:479`, `smTexture.cpp:344`.

This is a rough estimate; it does not account for mipmaps or the actual surface format.

---

## Swap Texture System (`SetLargeTexture`)

The swap system was designed to cycle large textures through a pool of 64 video-memory
slots. As of the current codebase, `CheckMatreialTextureSwap()` and `ReSwapMaterial()`
both return `TRUE` immediately at the top of their bodies (`smTexture.cpp:1195`,
`smTexture.cpp:1231`), so **the swap system is effectively disabled**. The code path
remains but is never reached during normal rendering.

The intent was: if `TextureSwap` is set on a material, call
`smTexture.SetLargeTexture(handle)` per frame to bring the large surface into a swap
slot, and set `TextureClip = TRUE` so the renderer uses the `lpD3DTextureLarge` handle
instead of `lpD3DTexture`. With the early-return bypass, `TextureClip` stays FALSE and
`lpD3DTextureLarge` is never set.

---

## Material Creation Entry Points

### `CreateTextureMaterial` (`smTexture.cpp:1021`)

```c
int smMATERIAL_GROUP::CreateTextureMaterial(
    char *szBitmap,   // primary image path
    char *szOpacity,  // opacity image path, or NULL
    int   TwoSide,
    int   Shade,
    DWORD TexSwap,    // copied to smTexture[0]->TexSwapMode
    DWORD BlendType   // SMMAT_BLEND_*
)
```

Creates one material with one texture (`TextureCounter = 1`), `SMTEX_TYPE_MULTIMIX`,
`Transparency = 0`. The material's `InUse` is incremented twice (once to 1 for
`InUse = TRUE`, once more at line 1052), so it has `InUse == 2`.

### `AddMaterial(ASE_MATERIAL*)` (`smTexture.cpp:804`)

Creates a material from a loaded ASE material descriptor. Handles:
- Single texture, multiple textures (up to 8 stages).
- Separate opacity map (`aseMaterial->MAP_OPACITY`).
- Animation material creation from script (parsing `anim:` keyword in ASE script).
- Script state flags: WIND, WATER, NOTPASS, RENDLATTER, ICE, BLINK_COLOR, etc.
- BlendType from `aseMaterial->BlendType`.

### `CreateAnimationMaterial(char** szBitmap, int NumTex, DWORD BlendType, int AutoAnimMode)` (`smTexture.cpp:1163`)

Creates a material with `SMTEX_TYPE_ANIMATION` and up to 32 animation frames.
- `FrameMask = NumTex - 1` (requires `NumTex` to be a power of 2).
- `Shift_FrameSpeed = 6` (default timer shift; can be overridden per material).
- `AnimationFrame = SMTEX_AUTOANIMATION` (0x100) if `AutoAnimMode`, else 0.

The active frame is selected by: `(globalTimer >> Shift_FrameSpeed) & FrameMask`.

---

## Material Persistence (`SaveFile` / `LoadFile`)

`smMATERIAL_GROUP::SaveFile` (`smTexture.cpp:663`) serializes:
1. The `smMATERIAL_GROUP` header block.
2. For each material: the `smMATERIAL` struct, followed by null-terminated strings for
   each texture name (Name and NameA interleaved).

`LoadFile` (`smTexture.cpp:713`) reconstructs the material group from a binary file
handle. After reading the `smMATERIAL` struct (which has `smTexture[i]` as raw pointers
— undefined after deserialization), it calls `smTexture.Add(szName, szNameA)` to
re-register each texture and store the live pointer back into the material.

**Caution**: The serialized `smMATERIAL` struct contains raw C++ pointers that are
meaningless after load; only `smTexture[]` and `smAnimTexture[]` are re-established by
the name-lookup calls. All other pointer fields remain with whatever garbage was in the
serialized data.

---

## Texture Animation (`IncTextureFrame`)

`IncTextureFrame()` (`smTexture.cpp:1396-1401`) increments both:
- `MaterialFrame` (used by the swap system to detect stale materials).
- `smTexture.SwapCount` (LRU counter for the swap pool).

This function is called once per render frame by the application. The active animation
frame in each animated material is driven externally by the renderer when it reads
`AnimationFrame`.

---

## Integration with NPK-Packed Assets

The texture loader opens files directly via Win32 `CreateFile` / `ReadFile` (BMP, TGA)
and `_lopen` / `_lread` (JPEG). There is no NPK archive layer in the texture code.
In a retail deployment, textures would be extracted from an `.npk` archive to the
filesystem before the engine starts, or a filesystem-level hook would redirect the
`CreateFile` calls. No such hook is visible in this source tree.

See `docs/engine/asset-encryption.md` for details on the npkcrypt driver and the `.inx`
obfuscation layer, which are the only asset-protection mechanisms present in the source.

---

## Cross-links

- `docs/engine/materials-and-blend-modes.md` — how `BlendType` values are applied as D3D
  render states; alpha-test depth (60); the full blend equation table.
- `docs/engine/asset-encryption.md` — BMP "A8" and TGA "G8" header obfuscation details;
  NPK packing overview.
- `docs/engine/smd-smb-format.md` — how texture names are embedded in `.smd` / `.smb`
  model files and loaded through `smRead3d.cpp`.
- `docs/engine/smlib3d-overview.md` — engine architecture; how `InitTexture`,
  `ReadTextures`, and `CloseTexture` fit into the startup/shutdown sequence.

---

## Surprising/Implicit Behaviors Summary

1. **Color-key is a broad range blit, not a texture-level key.** `LoadDibSurface` /
   `new_LoadBmpSurfaceOffscreen` set `DDCKEY_SRCBLT` with low=(0,0,0) and
   high=(255,255,255), which would key out all colors. This only matters for Blt calls
   that do not pass `DDBLTFAST_NOCOLORKEY`; none of the map-texture blits pass that flag,
   so in practice the key has no effect. Texture surfaces used for 3D rendering never
   have this key set at all.

2. **Near-black BMP texels are clamped.** Any source BMP pixel with at least one channel
   in [1,8] and all channels < 9 is promoted to (9,9,9). Exact black (0,0,0) is not
   affected. This prevents "almost-black" art from accidentally mapping to the color-key
   value in non-D3D blitting paths. See `smTexture.cpp:2762`.

3. **JPEG width is returned as the padded MCU-aligned width** until `ConvertYUV2RGB`
   clips it. After `LoadJPG` returns, `GetWidth()` / `GetHeight()` report the real image
   dimensions. The padded size is only relevant during `Decode`.

4. **TGA 16-bit is not supported in `new_LoadTga`** (only the old `cTGA::LoadTga`
   handles it). If the engine calls `new_smCreateTexture` on a 16-bit TGA, it will read
   garbage pixel data (the raw packed 16-bit words interpreted as the wrong number of
   bytes). This is a latent bug for any 16-bit TGA asset.

5. **The historical DirectDraw mipmap chain must be manually created per level.** That path never generates
   mipmaps from the base level. If `_mm1` through `_mmN` files do not exist,
   `MipMapCount` stays at 0 and a single-level surface is created. If the files exist
   but are the wrong size, the load fails and returns NULL.

6. **Alpha test threshold is fixed at 60.** Set unconditionally in `smDsx.cpp:646` for
   all materials with `MapOpacity` or when using alpha blending. Fragments with alpha in
   [0, 59] are discarded; fragments with alpha >= 60 pass. This means a 4-bit alpha
   channel (ARGB4444, values 0–15) where value = 3 (≈ 51/255 = 0x33) would be discarded
   and value = 4 (≈ 68/255 = 0x44) would pass.

7. **`smMATERIAL_GROUP::LoadFile` leaves raw pointers in the deserialized struct.** The
   `smMATERIAL` struct has 8 `smTEXTUREHANDLE*` entries that are meaningless after
   binary deserialization. The code re-populates them with `smTexture.Add()` calls, but
   only the `smTexture[]` and `smAnimTexture[]` arrays are fixed; the struct's embedded
   pixel-format caches and internal pointers remain as serialized garbage.

8. **`GetSpeedSum` returns 0 in the smrender glue.** Texture deduplication is fully
   disabled in non-game builds because `smrender/glue.cpp:36` returns a constant hash of
   0. Every call to `smTEXTURE::Add` in that build path finds no match and allocates a
   new slot, potentially exhausting `MAX_TEXTURE` if the same filename is added many times.
