# smLib3d Engine Overview

## Purpose

The current build contains the portable CPU asset implementation under
`src/smLib3d/include/smLib3d` and `src/smLib3d/src`, compiled into the existing
`PristonEngine` target. It provides explicit version-2 SMD/SMB serialization,
old-format/ASE/GLB import, images and independent `Model`/`Pose` evaluation.
See [version-2 format and loading](smd-smb-v2-format.md). Actors, equipment,
world items, animated effects and stage props retain immutable native models
with independent poses. Terrain uses native stage assets and the game-owned
`Priston::World::Stage` collision projection. `render/scene/AssetMesh.cpp`
prepares their geometry and material batches for both graphics backends.
The old model conversion entry points, `smOBJ3D`/`smPAT3D` and shared physique
loader state have been removed, along with the old ASE material structure and
material group file codec. No original source/header remains at the root of
`src/smLib3d`; game and renderer consumers include their current owners directly.
The native asset sources are compiled with the existing engine target, without
a separate smLib3d library. Procedural geometry belongs to
`render/scene/ProjectedGeometry`, with one typed vertex emitter for Surface,
Unlit and Blink color modes and instance-owned scratch storage. The native
asset API does not expose those game rendering classes. Mutable effect/UI
materials and texture references belong to `render/materials/EffectMaterials`;
they share the existing backend image caches and retain their procedural clocks.

Active graphics use Vulkan in `src/render`, not DirectDraw or Direct3D 3.
Game fixed-point math and angle tables are owned by `src/core`; game configuration
and INX metadata by `src/app/config` and `src/assets/models`. JPEG capture uses
the portable codec through `render/resources/CaptureImage.cpp`; `CJpeg` has been
removed. Original DirectDraw/device and JPEG descriptions below are historical
reference. Refer to [native rendering contracts](render-device-and-states.md)
and [image loading](textures-and-image-loading.md) for the current paths.

### Historical device implementation

The original smLib3d was the custom 3D rendering engine for Priston Tale Classic. It wrapped
**DirectDraw4** surface management and **Direct3D 3 Immediate Mode** geometry
submission (DirectX 8 SDK headers, legacy D3D3 interfaces) behind a thin C++
layer. The same engine code compiles for both the game client (game.exe) and,
to a lesser extent, the dedicated server — but all rendering paths are
client-only; the server builds use smLib3d only for geometry/collision math.

The engine handles the full pipeline from world-space vertex submission through
software clipping and perspective projection to final `DrawPrimitive` calls, as
well as texture management, map/stage rendering, animated stage objects,
post-process filter effects (motion blur, bloom-approximation), and the fixed-
point math library that underpins all world transforms.

Cross-reference: [engine/smd-smb-format.md](smd-smb-format.md) for the binary
`.smd`/`.smb` file layout. The standalone viewer that exercises smLib3d lives
in `smrender/`.

---

## Current owners and historical file map

The active CPU asset API is in `src/smLib3d/include/smLib3d`, its implementation
in `src/smLib3d/src`. `assets/models/PatternCache.cpp` owns shared model loading;
`game/world/Stage.cpp` owns Q8 terrain collision and lifetime, and
`game/world/StageObjects.cpp` owns dressing instances and playback.
`core/GameUnits.h`, `core/AngleTables.cpp` and `core/GameMath.cpp` own game units,
lookup tables and fixed-point math. Native world/actor submission belongs to
`render/bridge/GameRenderDevice.cpp`, with meshes in `render/scene` and GPU
resources in the selected backend. These sources build in the existing targets.
`Priston::Render::ProjectedGeometry` owns procedural fixed-point transformation,
clipping and ordered projected submission. References below to `smRENDER3D`,
`smRend3d.cpp` and `smrend3d.h` are historical names for that responsibility;
the old class/files are removed. See the
[procedural geometry reference](software-render-pipeline.md) for the current API.

The shared byte-script helpers (`GetWord`, `GetString`) live in `src/core/text/ScriptTokens.cpp`.
Logical path helpers used by INX keyword checksums and camera files live with
asset path/open handling in `platform/common/AssetPath.cpp`. Frozen model header
and range fixtures belong to `tests/LegacyModelFixtures.h`; production decoding
reads explicit offsets in `smLib3d/src/smLib3d/src/ImportVersion1.cpp`. The current game motion interval
belongs to `assets/models/ModelMetadata.h`. No model loader owns those game or
filesystem responsibilities.

The table below retains the original source map for interpreting the historical
sections. Paths containing `src/shared`, removed stage classes, DirectDraw and
the standalone viewer are historical locations, not build membership.

| Path | Role |
|---|---|
| `smd3d.h` (removed) | Master include; pulls in every subsystem header in order |
| `smType.h` (removed; now `src/core/GameUnits.h`) | All fundamental constants, struct definitions, and `MAX_TEXTURE` |
| `smDsx.h` (removed) / `smDsx.cpp` | `RenderDevice` class — DirectDraw4 + D3D3 device init, flip, surface management |
| `smrend3d.h` (removed; now `src/render/scene/ProjectedGeometry.h`) / `smRend3d.cpp` | `smRENDER3D` class — the software geometry pipeline (transform, clip, light, submit) |
| `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`) / `smTexture.cpp` | `smTEXTURE` + `smMATERIAL_GROUP` — texture loading/caching and material system |
| `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) / `smObj3d.cpp` | `smOBJ3D` (single mesh node), `smPAT3D` (hierarchical character pattern) |
| `smStage3d.h` (removed; now `src/game/world/Stage.h`) / `smStage3d.cpp` | `smSTAGE3D` — map geometry, height queries, collision, stage rendering |
| `src/game/world/StageObjects.h` / `StageObjects.cpp` | Native dressing instances, authored placement and independent clocks |
| `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) / `smRead3d.cpp` | ASE/binary file loaders; material script parser |
| `smMap3d.h` (removed) / `smMap3d.cpp` | Camera-space globals, viewport tables, fog, color z-clip |
| `smmatrix.h` (removed; now `src/core/GameMath.h`) / `smmatrix.cpp` | Fixed-point and float matrix/quaternion math |
| `smSin.h` (removed; now `src/core/AngleTables.h`) / `smSin.cpp` | Pre-computed sin/cos lookup tables |
| `src/core/GameMath.h` / `GameMath.cpp` | Geometry utilities (point-in-triangle, distance, angle, camera trace matrix) |
| `smJpeg.h` (removed; now `src/assets/textures/ImageDecode.h`) / `smJpeg.cpp` | Software JPEG decode/encode (`CJpeg` class) |
| `FilterEffect.h` (removed; now `src/compat/render/GameFilterEffect.h`) / `FilterEffect.cpp` | Post-process render targets (motion blur, bright/contrast) |
| `smrender/glue.cpp` | Standalone-viewer stubs for game symbols expected by smLib3d |

---

## Fixed-Point Arithmetic Conventions

All world-space coordinates and matrices are stored as **8-bit fractional
integers** (fixed-point). The scale factor and shift constants are defined in
`src/core/GameUnits.h` (historically `smType.h`):

```
fONE        = 256        // "1.0" in fixed-point  (smType.h:21)
FLOATNS     = 8          // number of fractional bits  (smType.h:22)
FLOATDS     = 8          // division shift             (smType.h:23)
```

A value `v` in world units maps to the integer `v * fONE`. So a character at
world position 100 units stores `x = 25600` internally. Division or dot-product
results are right-shifted by `FLOATNS` (8 bits) to re-normalise.

The `smEMATRIX` variant uses higher precision:

```
wfONE   = 32768   // 15-bit fractional ("extended" matrix)  (smType.h:26)
wFLOATS = 15
```

`smEMATRIX` is used for camera rotation (`smRENDER3D::mCamera`) because it is
built from the sin/cos table which stores values scaled to 65536 (16-bit), then
right-shifted by 4 inside `SetCameraPosi` to give a final `smMATRIX` with
8-bit fractional parts — see `smRend3d.cpp:509` (`smMatrixShift( mCamera, 4 )`).

Map cell size:

```
SizeMAPCELL         = 64   // one terrain cell in world units (smType.h:31)
ShiftMAPCELL_MULT   = 6    // log2(64)                        (smType.h:32)
MAP_SIZE            = 256  // cells per axis (smType.h:2, smStage3d.h:6)
```

So a 256×256-cell map spans `256 * 64 = 16384` world units per axis.

Angles use a custom unit system (`ANGLE_360 = 4096`, `ANGLE_1 = 11`).
`initSinCos()` pre-computes tables `sinus[]` / `cosinus[]` of size 4097 at
initialisation (`smSin.cpp:45-65`). Lookup: `GetSin[angle & ANGLE_MASK]` where
the result is scaled by 65536.

---

## DirectX Initialisation — `RenderDevice` (`smDsx.h`, `smDsx.cpp`)

`RenderDevice` is a non-singleton global defined in `smDsx.cpp:13` and exposed
externally via a declaration at the bottom of `smDsx.h`:

```cpp
extern RenderDevice renderDevice;   // smDsx.h:166
```

### Key Members

The class has a mix of `public` and `private` members. The render-critical
members are:

| Member | Type | Access | Description |
|---|---|---|---|
| `lpDD` | `LPDIRECTDRAW4` | public | Main DirectDraw4 interface |
| `lpDDSPrimary` | `DIRECTDRAWSURFACE` (= `LPDIRECTDRAWSURFACE4`) | public | Primary display surface |
| `lpDDSBack` | `DIRECTDRAWSURFACE` | public | Back buffer (render target) |
| `lpDDClipper` | `LPDIRECTDRAWCLIPPER` | public | Window-mode clipper |
| `D3DRect` | `D3DRECT` | public | Viewport rectangle |
| `lpD3D` | `LPDIRECT3D3` | private | Direct3D 3 interface |
| `lpD3DDevice` | `LPDIRECT3DDEVICE3` | private | The 3D device |
| `lpD3DViewport` | `LPDIRECT3DVIEWPORT3` | private | Active viewport |
| `lpDDSZBuffer` | `DIRECTDRAWSURFACE` | private | Z-buffer surface attached to back buffer |
| `lpD3DDeviceDesc` | `LPDEVICEDESC` | private | Best available device descriptor (HAL > MMX > RGB) |
| `WindowMode` | `int` | private | `1` = windowed, `0` = fullscreen |
| `smTextureBPP` | `int` | private | Texture colour depth (16 by default) |

### Initialisation Sequence

Called from `src/app/WinMain.cpp`:

1. `renderDevice.CreateD3D()` — `DirectDrawCreate` → QI to `IDirectDraw4` → QI
   to `IDirect3D3` → `EnumDevices` to fill `DEVICEDESC` linked list →
   `FindBestDevice` (prefers HAL, falls back to MMX then RGB). `smDsx.cpp:185`.
2. `renderDevice.SetDisplayMode(hWnd, W, H, BPP)` — fullscreen or windowed
   branch (see below). Creates primary + back surfaces, z-buffer, D3D device,
   and calls `CreateViewport()`. `smDsx.cpp:326`.
3. `renderDevice.InitRender()` — sets default render states: z-buffering on
   (`LESSEQUAL`), dithering on, perspective-correct textures, linear filtering,
   specular on, alpha blend `SRC_ALPHA / INV_SRC_ALPHA`, `TEXTUREMAPBLEND =
   MODULATE`. Sets `smRender.AlphaTestDepth = 60`, `dwMatDispMask =
   sMATS_SCRIPT_NOTVIEW`, `DeviceRendMode = TRUE`, `ZWriteAuto = FALSE`.
   `smDsx.cpp:615`.

**Fullscreen** creates a flipping primary surface chain
(`DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX`). The back buffer
is retrieved with `GetAttachedSurface(DDSCAPS_BACKBUFFER)`.

**Windowed** creates an offscreen-plain back surface (`DDSCAPS_OFFSCREENPLAIN |
DDSCAPS_3DDEVICE`) and uses `BltFast` / `Blt` to copy to primary each frame.
The windowed path also performs a video-memory availability check and halves
resolution repeatedly until memory is available (`smDsx.cpp:479-486`).

`CreateViewport()` (`smDsx.cpp:553`) sets the D3D viewport with
`dvClipWidth = 2.0f`, `dvClipHeight = 2*height/width` (aspect-ratio aware),
z range `[0, 1]`. If `g_IsCreateFilterEffect` is set it also calls
`CreateNewRenderTarget()` for post-process surfaces (`smDsx.cpp:607-608`).

### Per-Frame: `Flip()` (`smDsx.cpp:653`)

In fullscreen: `lpDDSPrimary->Flip(NULL, DDFLIP_WAIT)`. In windowed (or when
`hFocusWnd` indicates focus is elsewhere): calls `updateFrameWin()` which
`Blt`s the back buffer rect to the primary surface. A video-playback special
case (`ParkPlaying`) calls `updateFrameWin_Video()` which splits the Blt into
four sub-rects to leave the video region untouched (`smDsx.cpp:680`).

---

## Texture Management (`smTexture.h`, `smTexture.cpp`)

### Constants

```
MAX_TEXTURE = 5000   // client  (smType.h:74 — #ifndef _W_SERVER)
MAX_TEXTURE = 8000   // server  (smType.h:73 — #ifdef _W_SERVER)
SWAPTEXTURE_MAX = 64 // smTexture.h:13
MATRIAL_MAX = 5000   // smTexture.h:167
```

The server gets a larger pool because it can load many zone textures
simultaneously. The client is capped at 5000.

### `smTEXTUREHANDLE` (`smType.h:528`)

Flat array of `MAX_TEXTURE` handles stored in the global `smTEXTURE smTexture`
(`smTexture.cpp`). The `smTEXTURE` class also owns a parallel `TexSpeedSum[MAX_TEXTURE]`
DWORD array (`smTexture.h:53`) holding the precomputed hash for each slot.

| Field | Type | Description |
|---|---|---|
| `Name[64]` | `char` | File path |
| `NameA[64]` | `char` | Optional alpha-mask file path |
| `lpD3DTexture` | `DRZTEXTURE2` (= `LPDIRECT3DTEXTURE2`) | Texture handle for use in VRAM |
| `lpDDSurface` | `DIRECTDRAWSURFACE` | Associated surface |
| `lpD3DTextureLarge` | `DRZTEXTURE2` | Full-resolution texture (when texture swap is on) |
| `lpDDSSysMemory` | `DIRECTDRAWSURFACE` | System-memory copy (used when TextureSwapMode is active) |
| `Width`, `Height` | `int` | Texture dimensions |
| `UsedTime` | `int` | Last frame it was referenced (for eviction) |
| `UseCounter` | `int` | Reference count |
| `MapOpacity` | `int` | Has opacity/alpha map |
| `TexSwapMode` | `DWORD` | Whether this texture participates in system-mem swap |
| `TexChild` | `smTEXTUREHANDLE*` | Declared but **never assigned or read** in any .cpp file in the current source tree. Dead field — purpose unknown. |

**Lookup** (`smTEXTURE::Find(DWORD dwCode, char* Name)`, `smTexture.cpp:220`):
iterates all `MAX_TEXTURE` slots, checking `TexSpeedSum[cnt] == dwCode` first,
then `_stricmp(Texture[cnt].Name, Name)` for full verification. This avoids
O(MAX_TEXTURE) string compares on nearly every call.

**`GetSpeedSum(char* name)`** — called by `smTEXTURE::Add` (`smTexture.cpp:241`
`extern` declaration; `smTexture.cpp:243` call site) to compute the hash code.
The real implementation lives in `src/game/actors/character.cpp:360` — it is a lightweight
polynomial checksum: for each byte `ch` (uppercased), `Sum2 += ch*(pos+1)` and
`dwSum += ch*(pos*pos)`; the result packs `(dwSum<<24)|(len<<16)|Sum2` into a
`DWORD`. The standalone viewer (`smrender/glue.cpp:36`) provides a zero-returning
stub (making the hash useless but not broken, since `_stricmp` is the
authoritative comparator). Hash collisions are harmless.

**Texture quality levels** (`smSetTextureLevel`, `smTexture.cpp:130`):
- Level 0: all textures in VRAM (`TextureSwapMode = FALSE`, no downscale)
- Level 1: system-memory swap enabled (`TextureSwapMode = TRUE`, `TexturHalfSize = 0`)
- Level 2: half-size downscale + swap (`TexturHalfSize = 1`)
- Level 3: quarter-size downscale + swap (`TexturHalfSize = 2`)

**MipMap support**: up to 5 levels (`MIPMAP_FILELIST = 5`, `smTexture.h:26`).
Filename suffixes `_mm1`..`_mm4` are attempted. Controlled by `MipMapModeCreate`
and `SQUARE_MODE` / `NOSQUARE_MODE` flags (`smTexture.h:27-28`).

### `smMATERIAL` (`smType.h:592`)

Each D3D draw call is driven by an `smMATERIAL`. Up to `MATRIAL_MAX = 5000`
materials per `smMATERIAL_GROUP`.

| Field | Type | Description |
|---|---|---|
| `InUse` | `DWORD` | Slot occupied |
| `TextureCounter` | `DWORD` | Number of active texture stages (0–8) |
| `smTexture[8]` | `smTEXTUREHANDLE*[8]` | Textures for stages 0–7 |
| `TextureStageState[8]` | `DWORD` | D3D texture stage blend operation per layer |
| `TextureFormState[8]` | `DWORD` | UV coordinate generation mode (scroll/reflect/etc.) |
| `ReformTexture` | `int` | Flag: texture-attribute reload pending |
| `MapOpacity` | `int` | Alpha map present |
| `TextureType` | `DWORD` | `SMTEX_TYPE_MULTIMIX (0)` or `SMTEX_TYPE_ANIMATION (1)` |
| `BlendType` | `DWORD` | `SMMAT_BLEND_NONE/ALPHA/COLOR/SHADOW/LAMP/ADDCOLOR/INVSHADOW` |
| `Shade` | `DWORD` | Shading mode (flat vs Gouraud) |
| `TwoSide` | `DWORD` | Double-sided rendering |
| `SerialNum` | `DWORD` | Material serial number |
| `Diffuse` | `smFCOLOR` | Diffuse colour (r,g,b floats) |
| `Transparency` | `float` | Overall opacity |
| `SelfIllum` | `float` | Self-illumination factor |
| `TextureSwap` | `int` | Whether texture can be swapped out |
| `MatFrame` | `int` | Animation control (pause/seek) |
| `TextureClip` | `int` | Enable texture-space clipping for large textures |
| `UseState` | `int` | Script flags: `sMATS_SCRIPT_WIND`, `sMATS_SCRIPT_WATER`, `sMATS_SCRIPT_NOTVIEW`, etc. |
| `MeshState` | `int` | `SMMAT_STAT_CHECK_FACE (1)` — face culling; also `sMATS_SCRIPT_RENDLATTER` checked here |
| `WindMeshBottom` | `int` | Wind animation bottom-clamp row; also used as `BlinkStep` for `BLINK_COLOR` |
| `smAnimTexture[32]` | `smTEXTUREHANDLE*[32]` | Animated texture frames |
| `AnimTexCounter` | `DWORD` | Number of animation frames |
| `FrameMask` | `DWORD` | Frame index bitmask |
| `Shift_FrameSpeed` | `DWORD` | Animation speed shift |
| `AnimationFrame` | `DWORD` | Current frame; `SMTEX_AUTOANIMATION (0x100)` = auto-advance |

**Blend type constants** (`smType.h:652`):
```
SMMAT_BLEND_NONE      = 0x00
SMMAT_BLEND_ALPHA     = 0x01   // SRC_ALPHA / INV_SRC_ALPHA
SMMAT_BLEND_COLOR     = 0x02
SMMAT_BLEND_SHADOW    = 0x03
SMMAT_BLEND_LAMP      = 0x04   // additive lamp glow
SMMAT_BLEND_ADDCOLOR  = 0x05   // additive colour
SMMAT_BLEND_INVSHADOW = 0x06
```

**UV animation / texture form state** (`smType.h:501`):
```
smTEXSTATE_FS_NONE         = 0
smTEXSTATE_FS_FORMX        = 1    // project UV from world X
smTEXSTATE_FS_FORMY        = 2
smTEXSTATE_FS_FORMZ        = 3
smTEXSTATE_FS_SCROLL       = 4    // scrolling UV
smTEXSTATE_FS_REFLEX       = 5    // reflection
smTEXSTATE_FS_SCROLL2..10  = 6..14
smTEXSTATE_FS_SCROLLSLOW1..4 = 15..18
```

### Material Script Flags (`smRead3d.h:44`)

Parsed from ASE material names at load time. The **actual keyword strings**
that trigger each flag are in `MaterialFormScript[]` (`smRead3d.cpp:201`):

| Flag constant | Value | ASE keyword string | Meaning |
|---|---|---|---|
| `sMATS_SCRIPT_WIND` | 0x0001 | `wind:` | Wind animation (X/Z wave) |
| `sMATS_SCRIPT_ANIM2/4/8/16` | 0x02..0x10 | `anim2:` .. `anim16:` | Texture animation frame count |
| `sMATS_SCRIPT_WINDZ1/Z2` | 0x0020/0x0040 | `wind_z1:` / `wind_z2:` | Wind along Z |
| `sMATS_SCRIPT_WINDX1/X2` | 0x0080/0x0100 | `wind_x1:` / `wind_x2:` | Wind along X |
| `sMATS_SCRIPT_WATER` | 0x0200 | `water:` | Water surface |
| `sMATS_SCRIPT_NOTVIEW` | 0x0400 | **`wall:`** | Hidden (not rendered — default for `dwMatDispMask`) |
| `sMATS_SCRIPT_PASS` | 0x0800 | `pass:` | Passable terrain |
| `sMATS_SCRIPT_NOTPASS` | 0x1000 | `notpass:` | Impassable |
| `sMATS_SCRIPT_RENDLATTER` | 0x2000 | `render_latter:` | Render after all opaque geometry |
| `sMATS_SCRIPT_BLINK_COLOR` | 0x4000 | `BLINK_COLOR:` | Pulsing colour effect |
| `sMATS_SCRIPT_CHECK_ICE` | 0x8000 | `ice:` | Ice-floor check |
| `sMATS_SCRIPT_ORG_WATER` | 0x10000 | `orgwater:` | Original water type |

**IMPORTANT**: `sMATS_SCRIPT_NOTVIEW` (0x0400) is set by the string `"wall:"` in
ASE material names, **not** `"notview:"`. The constant name is misleading.
`smRender.dwMatDispMask` is initialised to `sMATS_SCRIPT_NOTVIEW` in
`InitRender()`, hiding all `wall:`-tagged materials by default.

**Blend mode keywords** (from `MaterialFormBlend[]`, `smRead3d.cpp:240`):
`BLEND_ALPHA:`, `BLEND_COLOR:`, `BLEND_ADDCOLOR:`, `BLEND_SHADOW:`, `BLEND_LAMP:`

**Texture stage operation keywords** (from `szMapStageScript[]`, `smRead3d.cpp:125`):
`BS_MODULATE:`, `BS_MODULATE2X:`, `BS_MODULATE4X:`, `BS_ADD:`, `BS_ADDSIGNED:`,
`BS_ADDSIGNED2X:`, `BS_SUBTRACT:` — mapped to `D3DTOP_*` constants.

**UV scroll keywords** (from `szMapFormScript[]`, `smRead3d.cpp:156`):
`FS_NONE:`, `FS_FORMX:`, `FS_FORMY:`, `FS_FORMZ:`, `FS_SCROLL:`, `FS_REFLEX:`,
`FS_SCROLL2:` .. `FS_SCROLL10:`, `FS_SCROLLSLOW1:` .. `FS_SCROLLSLOW4:`

---

## Geometry Classes

### `smVERTEX` / `smFACE` (`smType.h:184`)

Raw mesh data as loaded from `.smd` files:

```cpp
struct smVERTEX { int x,y,z; int nx,ny,nz; };  // position + normal
struct smFACE {
    WORD v[4];           // v[0..2] = vertex indices a,b,c; v[3] = material index
    smFTPOINT t[3];      // UV coordinates per vertex (float u,v)
    smTEXLINK *lpTexLink; // pointer to texture coordinate chain
};
```

### `smSTAGE_VERTEX` / `smSTAGE_FACE` (`smType.h:300`)

Stage-specific vertex/face that also carry a "sum" counter for visibility
culling:

```cpp
struct smSTAGE_VERTEX {
    DWORD           sum;            // frame-visibility serial
    smRENDVERTEX   *lpRendVertex;   // cached render vertex pointer
    int             x,y,z;
    short           sDef_Color[4];  // baked vertex colour (RGBA) (short, not BYTE)
};
struct smSTAGE_FACE {
    DWORD    sum;
    int      CalcSum;
    WORD     Vertex[4];             // a,b,c,material
    smTEXLINK *lpTexLink;
    short    VectNormal[4];         // cross-product normal + Y-dot
};
```

### `smRENDVERTEX` (`smType.h:221`)

The working vertex after camera transform and lighting. One array of
`RENDER_VERTEX_MAX` (20000 normal; 40000 in expanded field view) is
pre-allocated by `smRENDER3D::CreateRenderBuff` (`smRend3d.cpp:316`).

| Field | Type | Description |
|---|---|---|
| `tx,ty,tz` | `int` | Camera-space position (fixed-point) |
| `ClipStatus` | `DWORD` | `SMCLIP_*` flags — which planes clip this vertex |
| `xy[2]` | `float` | 2D screen-space X, Y (changed from `short` to `float`) |
| `zb` | `float` | Z-buffer value (0..1) |
| `rhw` | `float` | Reciprocal homogeneous W |
| `nx,ny,nz` | `int` | Transformed normal |
| `sLight[4]` | `short[4]` | Accumulated light contribution (RGBA) |
| `bCol[4]` | `BYTE[4]` | Final diffuse colour (RGBA) |
| `bSpe[4]` | `BYTE[4]` | Specular colour (RGBA) |
| `lpSourceVertex` | `void*` | Back-pointer to the source `smSTAGE_VERTEX` or `smVERTEX` |

### `smRENDFACE` (`smType.h:245`)

Linked-list node for the material bucket system:

```cpp
struct smRENDFACE {
    smRENDVERTEX  *lpRendVertex[3]; // a, b, c
    DWORD          Matrial;         // material index
    smTEXLINK     *lpTexLink;
    DWORD          ClipStatus;
    smRENDFACE    *NexRendFace;     // next face in same material bucket
};
```

### `smRENDMATRIAL` (`smType.h:267`)

Per-material face bucket. Two sub-buckets: normal faces and texture-clip faces
(faces needing large-texture UV clipping).

```cpp
struct smRENDMATRIAL {
    int RegistRendList;
    DWORD MatrialCounter;           // face count in main list
    smRENDFACE *StartFace;
    smRENDFACE *LastLinkFace;
    DWORD TexClip_MatrialCounter;
    smRENDFACE *TexClip_StartFace;
    smRENDFACE *TexClip_LastLinkFace;
};
```

---

## Procedural Geometry (`render/scene/ProjectedGeometry`)

Game instance: `Priston::Render::projectedGeometry`, declared in
`render/scene/ProjectedGeometry.h`.

This noncopyable class owns procedural geometry preparation. It does **not**
hold a graphics device; typed submissions go through `renderDevice` and the
ordered scene command storage.

### Buffer Sizing

```
RENDER_FACE_MAX   = 20000  (default field view)
RENDER_VERTEX_MAX = 20000
// Expanded field view (m_GameFieldView != 0):
vertex count = 40000
face count   = 40000
```

`ProjectedGeometry::CreateRenderBuff(int fieldViewType)` creates both zeroed
page sets before replacing either owner. Private `GeometryPages<T>` stores
4096 records per `unique_ptr<T[]>`, retains capacity between submissions and
grows without relocating existing records. An allocation failure preserves
previously allocated pages and propagates the exception. Clipping may exceed
the initial capacities above. An explicit buffer reset invalidates old geometry;
`Init` only resets used counts and reuses storage. UV links use the same private
page-storage policy instead of a fixed 20000-record array.

### Key Fields

| Field | Type | Description |
|---|---|---|
| `vertices_`, `faces_` | private `GeometryPages<T>` | Working records with stable addresses on growth |
| `nRendVertex`, `nRendFace` | `int` | Current fill counts |
| `textureLinks_` | private `GeometryPages<smTEXLINK>` | UV coordinate chains allocated/reused through `AddRendTempTexLink` |
| `RendMatrial[MATRIAL_MAX]` | `smRENDMATRIAL[]` | Per-material face buckets |
| `RendMatrialList[MATRIAL_MAX]` | `DWORD[]` | Which material slots are active this frame |
| `RMatListCnt`, `RMatListRearCnt` | `int` | Fill count for the active-material list |
| `mCamera` | `smMATRIX` | Camera rotation matrix (built from Euler angles or external `smEMATRIX`) |
| `CameraPosiX/Y/Z` | `int` | Camera world position |
| `CameraAngX/Y/Z` | `int` | Camera Euler angles |
| `smRendLight[REND_LIGHT_MAX]` | `smRENDLIGHT[64]` | Dynamic stage lights this frame |
| `nRendLight` | `int` | Active light count |
| `smRendObjLight[REND_LIGHT_MAX]` | `smRENDLIGHT[64]` | Object-attached lights |
| `nRendObjLight` | `int` | Active object-light count |
| `dwMatDispMask` | `DWORD` | Bitmask of `sMATS_SCRIPT_*` flags to hide |
| `DeviceRendMode` | `DWORD` | `TRUE` = wrap RenderD3D() in BeginScene/EndScene |
| `ZWriteAuto` | `int` | Auto-restore z-write after render |
| `AlphaTestDepth` | `DWORD` | Alpha test threshold (default 60) |
| `Color_R/G/B/A` | `int` | Global colour tint applied to all vertices |
| `SMSHIFT_PERSPECTIVE_WIDTH` | `int` | Clip plane width shift (default `RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH = 1`) |
| `SMMULT_PERSPECTIVE_HEIGHT` | `int` | Clip plane height factor (default `2.7*fONE`; wide = `3.36*fONE`) |
| `isRenderOutLine` | `int` | Outline rendering pass enabled |
| `m_FogIsRend` | `int` | Fog enabled |
| `m_FogMode` | `int` | Fog mode |
| `m_fFogStNum` | `float` | Fog start distance (default 400.0) |
| `m_fFogEndNum` | `float` | Fog end distance (default 3000.0) |
| `m_dwFogColor` | `DWORD` | Fog colour (`0xC0C0C0C0` by default) |
| `m_GameFieldView` | `int` | 0 = normal view, nonzero = expanded view |
| `m_GameFieldViewStep` | `int` | Incremental expansion step count |
| `m_dwRenderType` | `DWORD` | `smRENDER_TYPE_ICE (0x01)` for ice outline pass |

### Camera Setup

```cpp
int smRENDER3D::SetCameraPosi(int x, int y, int z, int angX, int angY, int angZ);
// smRend3d.cpp:480
// Builds smEMATRIX from Euler angles (rY * rX * rZ order),
// then smMatrixShift(mCamera, 4) to give smMATRIX mCamera.

int smRENDER3D::SetCameraPosi(int x, int y, int z, smEMATRIX *lpeMatrix);
// smRend3d.cpp:518 — accepts pre-built rotation matrix (for cutscenes etc.)
// Also calls smMatrixShift(mCamera, 4).
```

World→camera transform is a 3×3 rotation (no translation column) using
`__int64` intermediate accumulation to avoid 32-bit overflow:
```
tx = (x-CamX)*m._11 + (y-CamY)*m._21 + (z-CamZ)*m._31
```
Shift `FLOATS_EM = FLOATNS + 3 = 11` applied (`smRend3d.cpp:387`).

### Perspective Projection

Two projection modes:

**Legacy (software)**: `smConvZ3D(z)` in `smMap3d.cpp` used for old-style
2D coordinate conversion. `viewdistZ = 320` (= 640/2), `ZDivision = 160`
(= 640/4) — these are the initial defaults in `smMap3d.cpp:6-8`.

**D3D projection** (`SetDxProjection` / `DxProjectionWork`, `smRend3d.cpp:161`):
```cpp
void SetDxProjection(float radians, int SizeX, int SizeY, float near_z, float far_z);
// Computes standard perspective projection coefficients.
// DxProjectionWork() maps a smRENDVERTEX from camera space to screen xy + zb + rhw.
```
Near Z = 16 world units (`SM_DIST_NEARZ = 16`, `smRend3d.cpp:4`).
Far Z = 1600 world units (`SM_DIST_FARZ = 64*25`, `smRend3d.cpp:7`).
Texture clip distance = 512 units (`SM_DIST_TEXCLIP = 64*8`, `smRend3d.cpp:10`).

### Clipping

Clip status bits (`smType.h:46`):
```
SMCLIP_NEARZ     = 0x01
SMCLIP_FARZ      = 0x02
SMCLIP_LEFT      = 0x04
SMCLIP_RIGHT     = 0x08
SMCLIP_TOP       = 0x10
SMCLIP_BOTTOM    = 0x20
SMCLIP_TEXTURE   = 0x40   // face needs UV re-clip (large texture)
SMCLIP_DISPLAYOUT= 0x80
SMCLIP_DISPLAYIN = 0x100
SMCLIP_VIEWPORT  = 0x3F   // (NEARZ|FARZ|LEFT|RIGHT|TOP|BOTTOM|DISPLAYOUT = 0xFF actually)
```

Note: `SMCLIP_VIEWPORT` is defined as the bitwise OR of NEARZ through DISPLAYOUT
(`smType.h:56`). `ClipRendFace()` (`smRend3d.cpp` ~line 2460) iterates all
`nRendFace` faces, checks `ClipStatus`, and for clipped faces calls per-plane
clip routines (`AddRendVertex_ClipLeft`, `_ClipRight`, `_ClipTop`, `_ClipBottom`,
`_ClipNearZ`, `_ClipFarZ`). Each routine creates new interpolated vertices and
new clipped faces.

### Lighting

**Dynamic lights** (`AddDynamicLight`, `smRend3d.cpp:534`): added per-frame,
transformed to camera space. Up to 64 lights (`REND_LIGHT_MAX = 64`,
`smrend3d.h:48`). Two pools: `smRendLight` (stage lights) and `smRendObjLight`
(object-attached lights, identified by `SMLIGHT_TYPE_OBJ = 0x00008` flag in
`smType.h:137`).

**`SetDynamicLight(sv, z)`** (`smRend3d.cpp` ~line 2292): for a given render
vertex, loops over all `nRendLight` lights, accumulates RGBA light contribution
into `sLight[4]`.

**`SetColorZclip(sv, z)`** (`smRend3d.cpp` ~line 2341): applies distance fog by
blending vertex colour toward `ccBackColor` when `z > ccDistZMin`
(`ViewPointLen - 20*SizeMAPCELL`). This is the software distance fade, separate
from D3D fog.

**`ShiftLight` / `AddLight` / `SetRendColor`**: shift or add to `sLight`, then
pack into `bCol`/`bSpe` bytes.

### The RenderD3D Path

`smRENDER3D::RenderD3D()` (`smRend3d.cpp:4171`) is the final stage:

1. If `DeviceRendMode` is TRUE, calls `renderDevice.BeginScene()`.
2. Optionally calls `RenderD3D_OutLine()` (ice/outline pass) if
   `isRenderOutLine > 0`.
3. Iterates `RendMatrialList[0..RMatListCnt]` and
   `RendMatrialList[RMatListRearCnt+1..nMaterial]` — collects materials where
   `MeshState & sMATS_SCRIPT_RENDLATTER` is set into `RendLatterBuff[]` (up to
   1024 entries); renders the rest immediately.
4. Calls `RenderD3D(MatNum)` for each non-deferred material.
5. Calls `RenderD3D(MatNum)` for each deferred `RendLatterBuff` material.
6. If `DeviceRendMode` calls `renderDevice.EndScene()`.
7. If `ZWriteAuto`, restores `D3DRENDERSTATE_ZWRITEENABLE = TRUE`.

`ProjectedGeometry::RenderD3D(int MatNum)`:
- Calls `ConfigureProjectedMaterial(material, texClip)` to configure blend modes, texture
  stages, and UV coordinate generation.
- Calls `BuildProjectedVertices` with `ColorMode::Unlit` when self-illumination
  is nonzero, otherwise `Blink` when BLINK_COLOR is set, otherwise `Surface`.
  This packs visible `smRENDFACE` corners into typed `ProjectedMeshVertex` values.
- Calls `renderDevice.SubmitVertices(PrimitiveTopology::TriangleList, ...)`.
- If alpha blending requires a second pass (`RendAlphaFlag`), calls
  `ConfigureProjectedOpacity` and submits the same vertices again.

`ProjectedMeshVertex` contains screen x/y/z, reciprocal w, packed diffuse and
specular colors and eight UV pairs (88 bytes). It has no FVF descriptor;
missing UV links leave zeroed pairs without changing the vertex layout.

**Render buffer**: instance-owned `std::vector<ProjectedMeshVertex>`, retaining
capacity between material draws. Its size is exactly the number of visible
corners. Invalid input clears the whole output. The render-thread submission
copies geometry into frame storage, allowing the producer to reuse its vector
after each call. Surface/Unlit and Blink retain different reflection formulas,
and slow-scroll phases carry between corners as detailed in
[typed projected geometry](software-render-pipeline.md#typed-projected-geometry-buildprojectedvertices).

---

## Map/Stage Rendering

The active terrain owner is `game/world/Stage.h/.cpp`. It retains an immutable
stage model, rebuilds the 256-by-256 Q8 collision index, and exposes height,
movement, water and ice queries. Draw entry points live in the render bridge;
native `StageMesh` batches use camera and shadow frusta rather than software
`MapPosi` scanlines. Loading and failure/lifetime semantics are specified in
[Stage and Map System](stage-and-map-system.md). The removed runtime class and
software algorithm below describe the historical FILE32 implementation only.

### `smSTAGE3D` Class

Owns the entire level geometry:

| Field | Type | Description |
|---|---|---|
| `Vertex` | `smSTAGE_VERTEX*` | Terrain vertex array |
| `Face` | `smSTAGE_FACE*` | Terrain face array |
| `TexLink` | `smTEXLINK*` | UV coordinate list |
| `smLight` | `smLIGHT3D*` | Static light positions |
| `smMaterialGroup` | `smMATERIAL_GROUP*` | All stage materials |
| `StageObject` | `smSTAGE_OBJECT*` | Historical dressing-object owner; not the native Stage representation |
| `StageArea[256][256]` | `WORD*[256][256]` | Spatial index: face lists per 64-unit cell |
| `lpwAreaBuff` | `WORD*` | Backing buffer for `StageArea` pointers |
| `Contrast`, `Bright` | `int` | Global brightness/contrast (default 300, 160 — `smType.h:40-41`) |
| `VectLight` | `POINT3D` | Directional light vector for baked shading |
| `StageMapRect` | `RECT` | Bounding rectangle of this stage in cell coordinates |

**`DrawStage(x, y, z, angX, angY, angZ, eRotMatrix)`** (`smStage3d.cpp`):
- Sets camera via `smRender.SetCameraPosi`.
- Determines visible cell range from `MapPosiLeft/Right/Top/Bot` tables.
- For each visible cell, iterates faces in `StageArea[ax][az]` and submits
  visible ones via `smRender.AddStageVertex` + `smRender.AddStageFace`.
- Finally calls `smRender.RenderD3D()`.

**`DrawStage2`** submits only terrain through the modern bridge. Its game caller
then invokes `Priston::World::StageObjects::Draw` for native prop submission after
lens sprites; `DrawStage` includes both terrain and props itself.

**`GetHeight(x, z)`** and `GetAreaHeight(ax, az, x, z)` implement terrain
height queries by iterating `StageArea` and testing each face via
`GetPolyHeight(face, x, z)` (plane intersection). Used for character footing
and camera attachment.

**`CheckSolid(sx, sy, sz, dx, dy, dz)`** checks movement for collision with
impassable (non-`sMATS_SCRIPT_PASS`) faces.

**`SetupPolyAreas()`** (`smStage3d.cpp`) builds `StageArea` from faces by
calling `getPolyAreas` for each triangle (AABB to cells).

**`SaveFile(szFile)` / `LoadFile(szFile)`** — serialize/deserialize the stage
geometry to a binary cache file. Used by the mesh-caching system in
`smRead3d.cpp` (see ASE/binary loading below).

### Viewport / Fog Globals (`smMap3d.h`, `smMap3d.cpp`)

```cpp
int ViewPointLen = 38*SizeMAPCELL;   // = 2432 world units far clip (smMap3d.cpp:44)
int ccDistZMin   = ViewPointLen - 20*SizeMAPCELL;  // = 1152 fog start
smRGB ccBackColor;                   // fog/background colour (RGB DWORDs)
DWORD smBackColor;                   // packed RGBA
int MidX = 640/2;                    // screen centre X (smMap3d.cpp:5)
int MidY = 480/2;                    // screen centre Y (smMap3d.cpp:6)
int viewdistZ = 640/2;               // perspective divisor (smMap3d.cpp:7)
int ZDivision = 640/4;               // (smMap3d.cpp:8)
```

`smInitColorZClip(r, g, b)` (`smMap3d.cpp:51`) sets the fog colour and
background clear colour.

Visibility tables `MapPosiLeft[256]` / `MapPosiRight[256]` / `MapPosiTop` /
`MapPosiBot` store cell-space columns visible to the camera — built by
`MakeMapTable()`.

**Extended field-of-view** (`smRENDER3D::SetGameFieldViewStep`,
`smRend3d.cpp:353`): when `m_GameFieldView != 0`, adjusts both `ViewPointLen`
and `ccDistZMin`:
```cpp
ViewPointLen = (38 + m_GameFieldViewStep) * SizeMAPCELL;
ccDistZMin   = ViewPointLen - (20 + (m_GameFieldViewStep/4)) * SizeMAPCELL;
```

---

## Native Stage Objects (`game/world/StageObjects.h/.cpp`)

`Priston::World::StageObjects` owns at most 1024 unique instances. Each holds a
shared immutable `smLib3d::Model`, independent `Pose`, texture directory, Q8
reference anchor and animation clock. Field loading uses `Assets::LoadModel` in
`game/world/field.cpp`; it does not create another cache or retain a borrowed SMB.
The first source-object pivot is stored explicitly in native metadata schema 4,
including when that object has no geometry. Per-mesh authored placement remains
in the hierarchy; the reference anchor is not added again to the geometry.

Draw visits every instance once, advances two timeline ticks per elapsed ms and
preserves the strict-greater wrap/reset-to-160 rule. Static objects remain at
frame zero while their material textures can animate. Opening scenes supply an
explicit frame and do not perform an additional elapsed-time update. The existing
bridge owns cached mesh/resources, releases them through the prop destruction
callback and preserves queued frame snapshots. Static poses avoid deformation
uploads; camera and light views independently cull animated batch bounds.

DrawStage includes props. DrawStage2 draws only terrain; the game explicitly
submits props after lens sprites. Neither path relies on software MapPosi tables
or a prop ObjectMap. See [native stage objects](stage-and-map-system.md#native-stage-objects)
for units, fallback behavior, failure semantics, exact wrap comparisons and lifetime.

---

## Character/Object Models (`smObj3d.h`, `smObj3d.cpp`)

### `smOBJ3D`

A single named mesh node, analogous to a 3ds Max node:

| Field | Description |
|---|---|
| `Vertex`, `Face`, `TexLink` | Mesh data |
| `NodeName[32]`, `NodeParent[32]`, `pParent` | Scene hierarchy |
| `Tm`, `TmInvert` | Node's default TM matrix and its inverse |
| `TmResult` (`smFMATRIX`) | Current animated TM result |
| `TmRot`, `TmPos`, `TmScale` | Per-frame keyframe animation arrays |
| `TmRotCnt`, `TmPosCnt`, `TmScaleCnt` | Array sizes |
| `TmRotFrame[]`, `TmPosFrame[]`, `TmScaleFrame[]` | Frame seek tables for O(log n) frame search |
| `Physique` | `smOBJ3D**` — physique/skinning bone pointers per vertex |
| `Bound`, `dBound` | Bounding sphere radius and radius-squared |
| `lFrame` | Current frame |
| `qx,qy,qz,qw` | Current rotation quaternion |

**Animation** (`TmAnimation(frame, ax, ay, az, ...)`, `smObj3d.cpp`):
1. `GetRotFrame` — SLERP between keyframes; calls `D3DMath_QuaternionSlerp`.
2. `GetPosFrame` — linear interpolation between position keys.
3. `GetScaleFrame` — linear interpolation between scale keys.
4. `smFMatrixFromQuaternion` converts to `TmResult` float matrix.
5. `WorldForm()` applies parent chain and `smObjFixPos` offset.

### `smPAT3D`

A pattern (complete character or object): up to 128 `smOBJ3D` nodes in
hierarchy order (`TmSort[128]` gives the evaluation order).

`SetFrame(frame)` / `TmAnimation(frame, ax, ay, az)` animate all nodes in sort
order.

`RenderD3D(camera, angle)` calls `smRender.SetCameraPosi`, iterates all nodes,
and submits to `smRender.AddObjectVertex`/`AddObjectFace`, then
`smRender.RenderD3D()`.

**Physique skinning**: `ReformPhysique()` applies bone transforms weighted per
vertex before rendering. Each vertex's `Physique` pointer array references the
bone `smOBJ3D` nodes that influence it.

---

## ASE / Binary File Loading (`smRead3d.h`, `smRead3d.cpp`)

The engine natively reads **Autodesk ASE** (ASCII Scene Export) text files
exported from 3ds Max, or pre-parsed binary cache files (`.smb` / custom
extension) that are the serialised output of `smSTAGE3D::SaveFile`.

`smASE_Read(file, szModelName)` — load a character/object:
1. Parses ASE text, builds `ASE_MATERIAL` array.
2. Translates material names into `sMATS_SCRIPT_*` and `smTEXSTATE_FS_*` flags.
3. Creates `smPAT3D` + `smOBJ3D` nodes.
4. Calls `smMATERIAL_GROUP::AddMaterial` for each material.

`smSTAGE3D_ReadASE(file, smStagep)` (`smRead3d.cpp:3123`) — load a stage:
1. **Mesh caching check**: if `smMeshReload == TRUE` (the default),
   calls `smFindFile(file, szFileModel)` to look for a binary-cache file with
   the stage's cached extension. If found, loads with `smSTAGE3D::LoadFile`
   and returns immediately. (`smRead3d.cpp:3154-3158`)
2. If no cache: two-pass ASE parse (first pass counts vertices/faces to
   allocate `smSTAGE3D`; second pass fills data).
3. After parsing: calls `SetupPolyAreas()`, `SetVertexShade()`, and processes
   lights.
4. If `smMeshReload || smMeshSave`, saves binary cache with
   `smSTAGE3D::SaveFile`. (`smRead3d.cpp:3317-3321`)

**`smSetMeshReload(int flag, int MeshSave)`** (`smRead3d.cpp:3328`): controls
the cache behaviour.
- `flag=TRUE, MeshSave=0` (default): load from cache if available, save after
  parse if not.
- `flag=FALSE`: always re-parse ASE; never serve from cache.
- The function is declared in `smRead3d.h:41`. **No callers exist anywhere in
  the `src/` tree** (confirmed by exhaustive grep). `smSetMeshReload` is dead
  code in the shipping build — it is a developer convenience function that was
  never wired up to any game configuration path.

`smASE_ReadBone(file)` / `smASE_MergeBone(szMeshFile, FileList, FileCnt)` —
load skeleton `.smb` files and attach physique.

**Material script keywords** (from ASE material `*MATERIAL_NAME` field):
embedded in the material name string, parsed by `ReadASE_MATERIAL` in
`smRead3d.cpp:258`. See the "Material Script Flags" section above for the full
keyword table.

---

## Post-Process Filter Effects (`FilterEffect.h`, `FilterEffect.cpp`)

Requires `g_IsCreateFilterEffect = 1` before `CreateViewport()` is called.
Creates three off-screen render targets:

| Surface | Size | Purpose |
|---|---|---|
| `s_lpDDS_NewTarget_Primary` | 1024×1024 | Accumulation buffer for motion blur |
| `s_lpDDS_NewTarget_Back` | 1024×1024 | Current-frame capture buffer |
| `s_lpDDS_NewTarget_Rate_Back` | 256×256 | Downscaled buffer for bloom approximation |

Also creates matching 1024×1024 and 256×256 z-buffers. Surfaces must fit in
hardware VRAM (aborts if screen resolution > 1024 in either dimension OR device
max texture < 1024). (`FilterEffect.cpp:64-68`)

### Render Target Enum

```cpp
enum eNEW_RENDER_TARGET_TYPE {
    ORG_TARGET            = 1,  // back buffer (lpDDSBack)
    NEW_TARGET_PRIMARY    = 2,  // motion blur accumulator
    NEW_TARGET_BACK       = 3,  // current frame
    NEW_TARGET_RATE_BACK  = 4,  // 256×256 downscale
};
```

`ChangeRenderTarget(eRTtype)` switches `renderDevice.SetRenderTarget`.

### Effect Types

```cpp
enum eFILTER_EFFECT_TYPE {
    FILTER_EFFECT_NULL              = 0,
    FILTER_EFFECT_SET_MOTION_BLUR   = 1,
    FILTER_EFFECT_SET_BRIGHT_CONTRAST = 2,
    FILTER_EFFECT_DEL_MOTION_BLUR   = 3,
    FILTER_EFFECT_DEL_BRIGHT_CONTRAST = 4,
};
```

`SetFilterEffect(type, dwAlpha)` — arms the effect and stores alpha.

`RenderFilterEffect()` (`FilterEffect.cpp:730`) is called from game code after
all 3D geometry is submitted but before the cursor/UI pass:
- **Motion blur only**: composite `NEW_TARGET_BACK` onto `NEW_TARGET_PRIMARY`
  at `dwAlpha` opacity, then blit `NEW_TARGET_PRIMARY` to `ORG_TARGET`.
- **Bright/contrast only**: downsample `NEW_TARGET_BACK` to `NEW_TARGET_RATE_BACK`,
  then `RenderBlurDraw` (4-tap offscreen blur at `s_texNum = 1.f/1024.f`) back to
  `ORG_TARGET`, plus an alpha-blended overlay of the original frame.
- **Both active**: motion blur step first, then bright/contrast on the result.

`SetNewTargetTextureState()` / `DefaultsNewTargetTextureState()` switch the
D3D texture stage states between clamp-linear (for screen-space quads) and
wrap-point (for normal geometry).

---

## `CJpeg` — Software JPEG Codec (`smJpeg.h`, `smJpeg.cpp`)

A hand-rolled baseline JPEG decoder/encoder. Implements:
- `LoadJPG(filename)` — full parse and decode pipeline: SOI, DQT, DHT, SOF,
  SOS markers; Huffman decode; IDCT; YUV→RGB conversion.
- `SaveJPG(filename, w, h, pixels)` — encode RGB to JPEG.

Included as part of the smLib3d compilation unit (`smd3d.h:25`). `SaveJPG` is
called from `src/app/HoLinkHeader.cpp:315-316` inside the
`CAPTURE_JPG` branch of the screenshot-save function — when the user triggers a
JPEG screenshot, a `CJpeg tempJpeg` is stack-allocated and
`tempJpeg.SaveJPG(Path, width, height, buffer)` converts and writes the file.
`LoadJPG` has no callers in the current source tree; it may have been intended
for intro-image loading but is unused in this build.

---

## Matrix Library (`smmatrix.h`, `smmatrix.cpp`)

Four matrix types with separate function families:

| Type | Precision | Use |
|---|---|---|
| `smMATRIX` | Fixed-point `int`, `fONE = 256` | Object transforms, camera matrix (after shift) |
| `smEMATRIX` | Extended fixed-point `int`, `wfONE = 32768` | Camera rotation (high-precision intermediate) |
| `smDMATRIX` | `double` | Bone animation intermediate |
| `smFMATRIX` | `float` | Final animated node TM, physique |

All families have `Identity`, `Zero`, `RotateX/Y/Z`, `Translate`, `Mult`
functions. Matrix multiply for `smMATRIX` right-shifts by `FLOATNS` after each
accumulation term.

Quaternion support: `smFMatrixFromQuaternion`, `smDMatrixFromQuaternion`,
`D3DMath_QuaternionSlerp` (spherical linear interpolation for smooth animation
blending).

`smMatrixShift(m, n)` right-shifts all 16 elements of `smMATRIX` by `n` bits —
used to convert an `smEMATRIX` (15-bit fractional) to `smMATRIX` (8-bit
fractional) after camera matrix construction. The shift value used in
`SetCameraPosi` is `4` (not `wSHIFT_FLOAT = wFLOATS - FLOATNS = 7`), making
the result have `wfONE >> 4 = 2048` normalisation rather than exactly `fONE = 256`.
This is intentional — camera matrices built from `smEMATRIX` use the `FLOATS_EM = 11`
shift in the transform, not `FLOATNS = 8`.

---

## Geometry Utilities (`core/GameMath.h`, `core/GameMath.cpp`)

| Function | Signature | Description |
|---|---|---|
| `PointInTri` | `(a1..a3, b1..b3, mouseX, mouseY)` | 2D point-in-triangle (for picking); takes `float` args |
| `GetMoveLocation` | `(x, y, z, AngX, AngY, AngZ)` | Compute destination after a move delta; result in `GeoResult_X/Y/Z` |
| `GetTraceAngle` | `(posi, angle, tx, ty, tz)` | Compute heading angle from a point toward a target |
| `CheckLocateBox` | `(sx, sz, tx, tz, size)` | Axis-aligned proximity check |
| `GetSubAngle` | `(a1, a2)` | Signed angle difference (wraps at ANGLE_360) |
| `GetRadian2D` | `(x1,y1, x2,y2)` | 2D bearing angle |
| `GetDistance` | `(x1,y1,z1, x2,y2,z2)` | 3D Euclidean distance (integer) |
| `MakeTraceMatrix` | `(eTrace, sx,sy,sz, tx,ty,tz)` | Build camera rotation matrix for a look-at |

Output written to globals `GeoResult_X/Y/Z` (`core/GameMath.cpp`) for
`GetMoveLocation`.

---

## Sine/Cosine Tables (`smSin.h`, `smSin.cpp`)

```cpp
int  sinus[4097],   cosinus[4097];    // scale 65536, for smMATRIX
int  wSinus[4097],  wCosinus[4097];   // scale 32768, for smEMATRIX
double dbSinus[4097], dbCosinus[4097]; // for smDMATRIX / bone math
```

`initSinCos()` must be called at startup (`smSin.cpp:45`). `ANGLE_360 = 4096`
means ~11.25 integer units per degree.

Note from `smSin.cpp:55-60`: `sinus[count] = int(sin(ang) * 65536)` and
`wSinus[count] = int(sin(ang) * 32768)`. The `smEMATRIX` rotation functions
(`smERotateXMatrix` etc.) use `wSinus`/`wCosinus`; `smMATRIX` rotation
functions use `sinus`/`cosinus` and right-shift by `FLOATDS = 8` internally
giving `fONE = 256` normalisation.

---

## Full Render Loop (Per Frame)

The main render function in the client is in `src/app/WinMain.cpp`, called from
the Windows message loop. Typical game frame (field mode):

```
DrawGameState()  [Winmain.cpp]
  smRender.SetCameraPosi(x, y, z, angX, angY, angZ)
  renderDevice.ClearViewport(D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET)

  // -- optional filter-effect pre-pass --
  if FilterEffect == BRIGHT_CONTRAST:
    ChangeRenderTarget(NEW_TARGET_BACK)
    renderDevice.ClearViewport(...)

  // -- geometry submission --
  Stage->DrawStage(x, y, z, angX, angY, angZ)
    smRender.AddStageVertex / AddStageFace  (for all visible cells)
    smRender.RenderD3D()                    (BeginScene / DrawPrimitive / EndScene)

  // -- characters, effects --
  smPAT3D::RenderD3D(...)                  (per character)
  AssaParticle / HoEffect rendering
    smRender.AddRendVertex / AddRendFace / AddFace2D
    smRender.RenderD3D()

  // -- filter effect composite --
  if FilterEffect active:
    SetNewTargetTextureState()
    renderDevice.BeginScene()
    RenderFilterEffect()
    renderDevice.EndScene()
    DefaultsNewTargetTextureState()

  // -- UI pass --
  renderDevice.BeginScene()
  DrawGameFrame() / DrawTitle() / ...  (2D UI via smFACE2D / AddFace2D_Direct)
  DrawCursor()
  renderDevice.EndScene()

renderDevice.Flip()
```

Key insight: `smRender.RenderD3D()` already calls `BeginScene`/`EndScene`
internally when `DeviceRendMode = TRUE`. The outer `BeginScene`/`EndScene`
calls around `DrawGameFrame` are a **separate** scene for 2D UI.

---

## Client vs Server Differences

The smLib3d directory has **no** `#ifdef _W_SERVER` guards of its own.
`smType.h` does include `nettype.h` solely to check `_W_SERVER` for
`MAX_TEXTURE`:

```cpp
// smType.h:71-76
#include "..\\nettype.h"
#ifdef _W_SERVER
#define MAX_TEXTURE  8000
#else
#define MAX_TEXTURE  5000
#endif
```

On the **server build** (`_W_SERVER` defined), the smLib3d headers are
compiled with the larger `MAX_TEXTURE` table but the rendering code is never
called (no window, no DirectX device). `smSTAGE3D` is used for collision
(`GetHeight`, `CheckSolid`, `CheckNextMove`) and area queries only.

The D3D device, `RenderDevice`, `smRENDER3D::RenderD3D`, `FilterEffect` and
texture loading are all dead code on the server.

---

## Non-Obvious Conventions and Gotchas

1. **Y-Z axis swap**: The engine stores Y as "up" in model space but the stage
   files swap Y and Z during import (the smtoase converter documents this
   explicitly). Be careful when reading raw stage vertices — `smSTAGE_VERTEX.y`
   is height.

2. **`smRENDER3D::RenderD3D()` calls `BeginScene`/`EndScene` itself** when
   `DeviceRendMode = TRUE`. Do not wrap it in another scene unless `DeviceRendMode`
   is set to FALSE first.

3. **`sMATS_SCRIPT_NOTVIEW` is triggered by the string `"wall:"` in ASE
   material names**, not `"notview:"`. The constant's name is misleading.
   `smRender.dwMatDispMask = sMATS_SCRIPT_NOTVIEW` on init hides all `wall:`-
   tagged geometry.

4. **Texture slot `Find()` uses a hash** (`GetSpeedSum`). The actual game
   implementation of `GetSpeedSum` is **not in this source tree** — the
   smrender standalone viewer stubs it as always returning 0 (`smrender/glue.cpp:36`).
   The game binary must define it somewhere in the non-engine sources. Hash
   collisions are harmless: `_stricmp` is the authoritative comparator.

5. **Procedural vertex output is instance-owned reusable typed storage.**
   `ProjectedGeometry::BuildProjectedVertices` emits only visible corners.
   Scene submission copies them before the next material reuses the vector.
   The game singleton and material/light state are used on the render thread;
   separate scratch ownership does not make the full pipeline thread-safe.

6. **Procedural UV chains use private reusable pages.** They grow together with
   generated geometry and keep referenced addresses stable. `Init` resets their
   used count; submission rebuilds the links for the new geometry.

7. **Material `sMATS_SCRIPT_RENDLATTER`** defers a material to after all
   opaque materials are drawn. The check uses `smRendMaterial[MatCnt].MeshState`
   (not `UseState`) in `smRend3d.cpp:4194`. Use this for semi-transparent meshes
   to avoid z-fighting artefacts.

8. **`SMTEX_AUTOANIMATION (0x100)`** in `AnimationFrame` means the material
   auto-advances its frame counter via `IncTextureFrame()` based on
   `Shift_FrameSpeed`. Non-auto animation is driven externally by
   `SetMaterialAnimFrame`.

9. **`FilterEffect` requires screen ≤ 1024 in both dimensions** to allocate
   1024×1024 off-screen surfaces. Check: `D3DRect.x2 > 1024 || D3DRect.y2 > 1024`
   (`FilterEffect.cpp:64`). Resolutions above 1024 in either dimension silently
   skip filter effect initialisation.

10. **`smSin` trig values scale by 65536** (`smSin.cpp:55`). `smMATRIX`
    rotation functions right-shift by `FLOATDS = 8` after lookup, giving
    a result with `fONE = 256` normalisation. `smEMATRIX` functions use the
    `wSinus` table (scaled by 32768) and do **not** shift further — this is
    why the camera matrix needs `smMatrixShift(mCamera, 4)` after construction
    (shift of 4 is a compromise: `32768 >> 4 = 2048`, not `256`; the camera
    transform uses `FLOATS_EM = 11` shift to compensate).

11. **`smFACE.v[3]`** (the fourth WORD in the vertex index array) is **not** a
    vertex index — it is the **material index** for the face. This matches the
    `smSTAGE_FACE.Vertex[3]` convention.

12. **`Priston::World::Stage::stepHeight = 10*fONE`**: maximum step height
    (in fixed-point units) a character can auto-climb during `CheckNextMove`.
    The server initializes it to `20*fONE`. It is game collision policy, not a
    serialized asset value.

13. **`smTEXTUREHANDLE::TexChild`** is declared in `smType.h:546` but has
    **zero usages** in any .cpp file in the source tree (confirmed by grep).
    It is effectively a dead field — do not rely on it.

14. **`smMeshReload` state**: the static `smMeshReload = TRUE` default in
    `smRead3d.cpp:7` means stage loads always try the binary cache first via
    `smFindFile`. If the cache extension file exists it is loaded instead of
    parsing ASE. `smSetMeshReload()` (`smRead3d.cpp:3328`) exists to change this
    flag but has no callers anywhere in `src/` — it is dead code in the
    shipping build, retained only as a developer tool.

15. **Windowed-mode VRAM check** (`smDsx.cpp:479-486`): the windowed path
    checks available VRAM and automatically halves resolution until the surface
    fits. This is a silent quality fallback — log `"Adjusted resolution to %dx%d"`
    will appear in the debug log if triggered.

---

## Cross-Links

- [engine/smd-smb-format.md](smd-smb-format.md) — binary `.smd` (model and
  stage) and `.smb` (skeleton) file format field-by-field reference.
- `src/smtoase/README.md` — SMD-to-ASE converter documentation.
- `smrender/README.md` — standalone smLib3d viewer using the same engine.
- `smrender/glue.cpp` — stub implementations for game symbols required by
  smLib3d (including `GetSpeedSum` stub).
- `src/HoBaram/` — particle system and effect rendering that calls
  `smRender.AddRendVertex` / `AddRendFace` / `AddFace2D` and `RenderD3D`.
- `src/game/actors/character.cpp` — `smPAT3D::RenderD3D` calls and animation state machine.
- `smType.h` (removed; now `src/core/GameUnits.h`) — ground-truth for all constants and struct layouts.
