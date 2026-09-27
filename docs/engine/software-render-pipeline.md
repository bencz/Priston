# Procedural Geometry and Projected Rendering

## Purpose

`src/render/scene/ProjectedGeometry.cpp` owns the fixed-point geometry preparation
and submission path for procedural effects. It is **not** a software rasterizer:
the active RenderDevice submits typed geometry to the selected OpenGL or D3D11
backend. Stage/actor models and mesh-based effects use separate native mesh
submissions, including their CPU skinning fallback.
Procedural sprites, particle trails and projected primitives use this path. Its responsibilities are:

- A fixed-point camera transform that converts world-space vertices into camera-space using
  integer arithmetic with an 8-bit fractional part (`FLOATNS = 8`, `fONE = 256`).
- Clip-flag tests against six frustum planes (near-Z, far-Z, left, right, top, bottom) plus
  a texture-distance plane, all expressed in the same fixed-point space.
- A per-triangle Sutherland–Hodgman clipping pass that subdivides triangles that straddle a
  plane boundary, generating new vertices with interpolated lighting colors.
- Per-vertex directional lighting via a single global static light vector `pLight`, plus
  up to 64 dynamic point lights per frame.
- A perspective-projection step (using floating-point math, via `DxProjectionWork`) that
  converts clipped camera-space vertices to screen-space (sx, sy, zb, rhw) for
  projected geometry submission.
- Sorting rendered faces into per-material linked lists, differentiating opaque materials
  (front bucket) from transparent/opacity-mapped materials (rear bucket), and handling
  `sMATS_SCRIPT_RENDLATTER` materials as a deferred pass.
- Writing screen-space coordinates, packed colors and eight typed UV pairs into
  the instance-owned reusable `projectedVertices_` vector and submitting each material through
  `RenderDevice::SubmitVertices`.

The pipeline operates on `Priston::Render::projectedGeometry`, an instance of
`Priston::Render::ProjectedGeometry` declared in `render/scene/ProjectedGeometry.h`.
CPU face lists are re-initialized by `Init()` and filled from
scratch. The bridge copies visible vertices into ordered scene commands; backend
streaming buffers own GPU upload and rasterization. This does not replace the
world renderer's retained geometry/cache ownership.

`TransformToCamera` is the private canonical scalar transform for camera-relative
Q8 coordinates and Q11 matrix coefficients. `GetRect2D`, stage/object vertices,
normal endpoints, both light insertion overloads and world-space billboards use
it after their existing scaling, deformation and camera-origin subtraction.
Each signed 64-bit product is shifted by 11 before the three terms are added in
64 bits and narrowed to `int`. It does not transform directions or apply
translation itself. `GetDepthZ`, used for effect ordering, retains its distinct
32-bit product/sum-before-shift arithmetic; it is not interchangeable with this
helper. The existing general fixed-matrix SIMD kernels also have different
32-bit product-wrap semantics and cannot substitute for this wide transform.

`SetDxProjection` caches the rounded Q8 horizontal projection multiplier. Each
boundary lookup still observes the global `SMSHIFT_PERSPECTIVE_WIDTH`: portrait
passes temporarily override it with the existing power-of-two multiplier and
restore it afterward. Resize/projection updates refresh the cached default even
while that override is active. No per-vertex `lround` is needed. The pre-projection
fallback remains `2 * fONE`. Directly created vertices retain strict `<` clipping
tests; stage/object inputs retain `<=`. Projection divisions, clipping
interpolation precision and material/transparent ordering are unchanged.

The fixed-point algorithms below remain relevant to CPU callers. Historical
line numbers naming `smRend3d.cpp` or `smrend3d.h` refer to the removed source and
its corresponding retained algorithms in `ProjectedGeometry`; they are not current
file locations. Older device-state descriptions are historical context, not
evidence of active graphics SDK dependencies. The current submission contract
is [typed projected input](render-device-and-states.md#typed-projected-input-and-validation).

---

## Key Files

| Path | Role |
|---|---|
| `src/render/scene/ProjectedGeometry.cpp` | Procedural geometry, clipping, lighting and material submission |
| `src/render/scene/ProjectedGeometry.h` | Geometry producer, clip flags, working vertex/face/light records, buffer ownership and color-mode contract |
| `src/core/GameUnits.h` | World fixed-point and angle units (`fONE`, `FLOATNS`) |
| `src/render/scene/RenderMath.cpp` | Shared projection/color variables: `MidX`, `MidY`, viewport extent, `viewdistZ`, `ViewPointLen`, `ccDistZMin`, `ccBackColor`, `smConvZ3D()` |
| `src/render/materials/EffectMaterials.h` | Procedural material group, `MATRIAL_MAX` (5000), `MaterialFrame`, `sMATS_SCRIPT_*` flags |
| `src/render/materials/EffectMaterials.cpp` | Procedural texture/material lifetime, `ReSwapMaterial()`, `MaterialFrame` global |
| `src/core/GameMath.cpp` | Fixed-point camera matrix operations (`smEIdentityMatrix`, `smERotateXMatrix/Y/Z`, `smEMatrixMult`, `smMatrixShift`) |
| `src/render/bridge/GameRenderDevice.cpp` | `RenderDevice::InitRender()` and typed submission to scene commands |
| `src/render/bridge/RenderTypes.h` | Backend-independent `ProjectedMeshVertex` input layout |

---

## Fixed-Point System

The engine uses a **uniform 8-bit fractional fixed-point** representation. All definitions
are in `src/core/GameUnits.h` (historically `smType.h:21-23`):

```c
#define fONE    256     // 1.0 in fixed-point  (smType.h:21)
#define FLOATNS 8       // fractional bits      (smType.h:22)
#define FLOATDS 8       // (same value, used in division contexts) (smType.h:23)
```

A world-unit coordinate stored as an `int` with value `x` represents the real distance
`x / fONE = x / 256`. To convert a floating-point value `f` to fixed-point: `(int)(f * fONE)`.
To recover: `value >> FLOATNS` (integer part) or `(float)value / fONE` (real value).

Vertex coordinates in `smSTAGE_VERTEX` and `smVERTEX` are stored pre-scaled (world units * 256).
Camera-space output coordinates in `smRENDVERTEX.tx/ty/tz` are also in this same fixed-point
scale.

There is a second fixed-point scale for the **E-matrix** (camera rotation matrix `smEMATRIX`):

```c
#define wfONE   32768   // 1.0 in 15-bit fixed-point  (smType.h:26)
#define wFLOATS 15      // E-matrix fractional bits    (smType.h:27)
#define wSHIFT_FLOAT (wFLOATS - FLOATNS)  // = 7    (smType.h:28)
```

After `smEMatrixMult` multiplies two E-matrices (shifting by `wFLOATS = 15` per multiply at
`smmatrix.cpp:543`), the resulting camera matrix is downscaled via `smMatrixShift(mCamera, 4)`
(`smRend3d.cpp:509, 528, 795`) so the effective resolution of each element becomes
`wFLOATS - 4 = 11` fractional bits — midway between the 15-bit trig tables and the 8-bit
world coordinate scale.

The vertex transform uses `FLOATS_EM = FLOATNS + 3 = 11` as the total right-shift after
multiplying a world-coordinate (8-bit fixed) by a camera matrix element (11-bit fixed). This
is defined at `smRend3d.cpp:23`:

```c
#define FLOATS_EM (FLOATNS+3)    // = 11
```

Each matrix-vector multiply uses 64-bit intermediate arithmetic (`__int64`) to avoid
overflow, shifting right by 11 bits to return to 8-bit fixed-point camera coordinates
(`smRend3d.cpp:1085-1099`).

---

## Clip-Plane Constants

All defined in `smRend3d.cpp:4-10`:

| Constant | Integer value | Fixed-point (`>>8`) | Meaning |
|---|---|---|---|
| `SM_DIST_NEARZ` | `16` | 16 world-units | Near clipping plane Z distance |
| `SMFLOAT_DIST_NEARZ` | `16 << 8 = 4096` | — | Near-Z in fixed-point; vertices with `tz <= 4096` get `SMCLIP_NEARZ` |
| `SM_DIST_FARZ` | `64 * 25 = 1600` | 1600 world-units | Far clipping plane Z distance |
| `SMFLOAT_DIST_FARZ` | `1600 << 8 = 409600` | — | Far-Z in fixed-point |
| `SM_DIST_TEXCLIP` | `64 * 8 = 512` | 512 world-units | Texture-clip (LOD) plane — marks vertices needing high-res texture (`SMCLIP_TEXTURE`) |
| `SMFLOAT_DIST_TEXCLIP` | `512 << 8 = 131072` | — | Texture-clip in fixed-point |

(The commented-out alternative `SM_DIST_FARZ = 64*26 = 1664` is at `smRend3d.cpp:6`.)

Viewport frustum clipping parameters for left/right planes:

```c
#define smCLIP_DETAIL      (fONE*8)   // = 2048  (smRend3d.cpp:19)
#define smCLIP_DETAIL_SHIFT (FLOATNS+3) // = 11  (smRend3d.cpp:20)
```

`smCLIP_DETAIL` is used as a high-precision interpolation multiplier in the
`AddRendVertex_ClipXxx` routines, providing 11 bits of sub-unit precision for the
clip intersection parameter `t` (the fractional distance along the edge to the clip plane).

---

## Clip Flag Bits

Defined in `smType.h:46-57`:

| Flag | Value | Meaning |
|---|---|---|
| `SMCLIP_NEARZ` | `0x01` | Vertex is behind near-Z plane |
| `SMCLIP_FARZ` | `0x02` | Vertex is beyond far-Z plane |
| `SMCLIP_LEFT` | `0x04` | Vertex is outside left frustum plane |
| `SMCLIP_RIGHT` | `0x08` | Vertex is outside right frustum plane |
| `SMCLIP_TOP` | `0x10` | Vertex is outside top frustum plane |
| `SMCLIP_BOTTOM` | `0x20` | Vertex is outside bottom frustum plane |
| `SMCLIP_TEXTURE` | `0x40` | Vertex is closer than texture-clip plane (unused in current code) |
| `SMCLIP_DISPLAYOUT` | `0x80` | Face has been processed (clipped or culled — do not render) |
| `SMCLIP_DISPLAYIN` | `0x100` | Vertex is referenced by at least one visible face — run 2D projection |
| `SMCLIP_VIEWPORT` | `0xEF` | Combined mask: all six frustum planes + DISPLAYOUT |

The clip flags are computed per-vertex at transform time and OR'd across the three vertices
to form the face `ClipStatus` (`smRend3d.cpp:1193, 1507, 1511, 1919`).

---

## Perspective Frustum (Clip-Space Planes)

The engine does **not** use a traditional homogeneous clip space. Instead, it tests vertices
directly in camera space using a rectangular frustum approximation.

**Horizontal (left/right) planes** are 45° from the Z axis, scaled by
`SMSHIFT_PERSPECTIVE_WIDTH = 1` (a right-shift of 1 = divide by 2). The test at
`smRend3d.cpp:1131-1148`:

```c
ad = abs(x) << SMSHIFT_PERSPECTIVE_WIDTH;   // = |tx| * 2
if (x < 0) { if (z <= ad) ClipStatus |= SMCLIP_LEFT;  }
else        { if (z <= ad) ClipStatus |= SMCLIP_RIGHT; }
```

This encodes the condition `z <= 2 * |x|`, equivalently `|x/z| >= 0.5`. The half-angle
of the horizontal FOV is `arctan(0.5) ≈ 26.6°`, giving a full horizontal FOV of ~53°.

**Vertical (top/bottom) planes** use a taller multiplier
`SMMULT_PERSPECTIVE_HEIGHT = (int)(2.7 * fONE) = 691` (default) or
`(int)(3.36 * fONE) = 860` (widescreen mode). These are declared in `smrend3d.h:53-54`:

```c
#define RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT  (int)(2.7  * fONE)  // = 691
#define RENDCLIP_WIDE_MULT_PERSPECTIVE_HEIGHT     (int)(3.36 * fONE)  // = 860
```

The test at `smRend3d.cpp:1140-1148`:

```c
ad = (abs(y) * SMMULT_PERSPECTIVE_HEIGHT) >> FLOATNS;  // = |ty| * 2.7
if (y < 0) { if (z <= ad) ClipStatus |= SMCLIP_BOTTOM; }
else        { if (z <= ad) ClipStatus |= SMCLIP_TOP;    }
```

This encodes `z <= |y| * 2.7`, or `|y/z| >= 1/2.7 ≈ 0.370`. The half-angle of the
vertical FOV is `arctan(0.370) ≈ 20.3°`, giving a full vertical FOV of ~40.6° (default).
The widescreen value of 3.36 gives `arctan(1/3.36) ≈ 16.6°` half-angle, so ~33° full vertical.

These parameters allow a wider image to be squeezed into the same viewport without adjusting
the D3D projection matrix for the stage.

---

## Key Structures

### `smRENDVERTEX` (`smType.h:221-242`)

The intermediate per-vertex working structure. Allocated in the private
`ProjectedGeometry::vertices_` page storage.

| Field | Type | Meaning |
|---|---|---|
| `tx, ty, tz` | `int` | Camera-space position in 8-bit fixed-point (`fONE = 256`) |
| `ClipStatus` | `DWORD` | OR of `SMCLIP_*` flags computed at transform time |
| `xy[2]` | `float[2]` | Screen-space pixel position (X, Y), filled by `DxProjectionWork()` |
| `zb` | `float` | Normalized depth buffer value [0..1], filled by `DxProjectionWork()` |
| `rhw` | `float` | Reciprocal homogeneous W (`1 / tz_float`), filled by `DxProjectionWork()` |
| `nx, ny, nz` | `int` | Camera-space normal (for reflection UV; stored as world normal + vertex offset) |
| `sLight[4]` | `short[4]` | Intermediate signed lighting accumulator [BGRA order mapped as SMC_B=0, SMC_G=1, SMC_R=2, SMC_A=3] — may exceed 255 |
| `bCol[4]` | `BYTE[4]` | Final diffuse color [0..255] after `SetRendColor()` |
| `bSpe[4]` | `BYTE[4]` | Final specular color [0..255] after `SetRendColor()` — overflow from sLight goes here |
| `lpSourceVertex` | `void*` | Back-pointer to source `smSTAGE_VERTEX*` (stage) or not used (object) |

**Note:** `sLight` values are `short` so they can go negative (dark) or above 255 (bright with specular
overflow). `SetRendColor()` clamps: if `sLight[i] < 0` then `bCol[i] = 0, bSpe[i] = 0`; if
`sLight[i] > 255` then `bCol[i] = 255, bSpe[i] = sLight[i] - 256` (clamped at 255).
(`smRend3d.cpp:2427-2437`).

### `smRENDFACE` (`smType.h:244-253`)

| Field | Type | Meaning |
|---|---|---|
| `lpRendVertex[3]` | `smRENDVERTEX*[3]` | Pointers to the three vertices (A, B, C) |
| `Matrial` | `DWORD` | Index into `smRendMaterial[]` array |
| `lpTexLink` | `smTEXLINK*` | Head of linked list of UV coordinate sets |
| `ClipStatus` | `DWORD` | OR of all three vertex `ClipStatus` values |
| `NexRendFace` | `smRENDFACE*` | Linked list pointer — next face in same material bucket |

### `smRENDMATRIAL` (`smType.h:266-280`)

Per-material bucket of visible faces. Array `RendMatrial[MATRIAL_MAX]` (5000 entries, zeroed
each frame at `Init()`).

| Field | Type | Meaning |
|---|---|---|
| `RegistRendList` | `int` | TRUE if this material index has been added to `RendMatrialList[]` |
| `MatrialCounter` | `DWORD` | Count of non-clipped faces with this material (normal distance) |
| `StartFace` | `smRENDFACE*` | Head of the normal face linked list |
| `LastLinkFace` | `smRENDFACE*` | Tail of the normal face linked list (for O(1) append) |
| `TexClip_MatrialCounter` | `DWORD` | Count of near-distance (TexClip) faces |
| `TexClip_StartFace` | `smRENDFACE*` | Head of the TexClip face list (uses high-res texture) |
| `TexClip_LastLinkFace` | `smRENDFACE*` | Tail of the TexClip face list |

### `smRENDLIGHT` (`smType.h:255-263`)

| Field | Type | Meaning |
|---|---|---|
| `type` | `int` | Light type flags (`smLIGHT_TYPE_*`) |
| `x, y, z` | `int` | World-space position (fixed-point) |
| `rx, ry, rz` | `int` | Camera-space position (after camera transform) |
| `Range` | `int` | Bounding sphere radius (fixed-point) |
| `dRange` | `int` | `(Range >> FLOATNS)^2` — squared distance threshold in integer units |
| `r, g, b, a` | `int` | Color intensities |

Two arrays in `smRENDER3D`: `smRendLight[64]` (stage lights, up to `REND_LIGHT_MAX = 64`)
and `smRendObjLight[64]` (object lights). (`smrend3d.h:117-120`, `smrend3d.h:123-125`)

### `Priston::Render::ProjectedGeometry`

The render-thread geometry state is noncopyable. The game uses the global
`projectedGeometry` instance; output scratch storage belongs to that instance.

| Field | Type | Meaning |
|---|---|---|
| `vertices_` | private `GeometryPages<smRENDVERTEX>` | Owned vertex pages; `VertexAt(index)` accesses a submitted vertex |
| `faces_` | private `GeometryPages<smRENDFACE>` | Owned face pages; effect callers submit through `AddRendFace` |
| `nRendVertex` | `int` | Count of submitted vertices this frame |
| `nRendFace` | `int` | Count of submitted faces this frame |
| `nTempTexLink` | `int` | Count of temporary UV coordinate records |
| `textureLinks_` | private `GeometryPages<smTEXLINK>` | Reusable UV pages; `AddRendTempTexLink` attaches records to faces |
| `RendMatrial[5000]` | `smRENDMATRIAL[]` | Per-material face buckets; zero-initialized with the instance, and each Init resets the buckets registered since the previous Init |
| `RendMatrialList[5000]` | `DWORD[]` | Ordered list of active material indices |
| `RMatListCnt` | `int` | Count of opaque materials in front of `RendMatrialList` |
| `RMatListRearCnt` | `int` | Count of transparent materials from rear of `RendMatrialList` |
| `smRendMaterial` | `EffectMaterial*` | Borrowed pointer to the current procedural material array |
| `nMaterial` | `int` | Total material count |
| `mCamera` | `smMATRIX` | Camera rotation+scale matrix (4x4, elements in 11-bit fixed-point after shift-4) |
| `CameraPosiX/Y/Z` | `int` | Camera world-space position (fixed-point) |
| `CameraAngX/Y/Z` | `int` | Camera Euler angles (radians table index) |
| `CameraPosiMask` | `int` | When TRUE, `SetCameraPosi` does not rebuild `mCamera` |
| `SMSHIFT_PERSPECTIVE_WIDTH` | `int` | Right-shift for horizontal FOV (default 1) |
| `SMMULT_PERSPECTIVE_HEIGHT` | `int` | Vertical FOV multiplier × fONE (default 691 = 2.7×256) |
| `AlphaTestDepth` | `DWORD` | Alpha-test threshold (default **60**, set in `smDsx.cpp:646`) |
| `ClipStates` | `DWORD` | Which clip planes are active (bitmask of `SMCLIP_*`) |
| `Color_R/G/B/A` | `int` | Per-frame global light addition applied to every vertex |
| `TextureFormState[8]` | `int[8]` | Per-texture-stage UV transform modes (`smTEXSTATE_FS_*`) |
| `RendAlphaFlag` | `int` | Set by `ConfigureProjectedMaterial` when dual-pass alpha opacity is needed |
| `ObjectVertexScale` | `int` | Non-zero: scale object vertices by this/fONE before transform |
| `ZWriteAuto` | `int` | When TRUE: disable Z-write for materials with Transparency > 0.2 |
| `DistortionMesh` | `int` | Non-zero: apply sinusoidal vertex distortion to objects |
| `dwMatDispMask` | `DWORD` | Material `UseState` bits that suppress rendering (default `sMATS_SCRIPT_NOTVIEW = 0x0400`) |
| `DeviceRendMode` | `DWORD` | When TRUE: wrap `RenderD3D` with `BeginScene/EndScene` |
| `nRendLight` | `int` | Count of active stage dynamic lights |
| `nRendObjLight` | `int` | Count of active object-specific dynamic lights |
| `bApplyRendObjLight` | `int` | Enable object-specific dynamic lights |
| `smRendLight[64]` | `smRENDLIGHT[]` | Stage dynamic lights |
| `smRendObjLight[64]` | `smRENDLIGHT[]` | Object dynamic lights |
| `RendStatTime` | `DWORD` | Snapshot of `GetCurrentTime()` at `Init()`; used for animation/scroll time |
| `SumCount` | `DWORD` | Frame counter: `smSTAGE_VERTEX.sum` must match for re-use |
| `m_GameFieldView` | `int` | Non-zero for expanded-field-of-view mode; preallocates at least 40000 vertices/faces |
| `m_GameFieldViewStep` | `int` | Step within expanded mode; modifies `ViewPointLen` and `ccDistZMin` |
| `m_FogIsRend` | `int` | D3D linear fog enabled |
| `m_FogMode` | `int` | Fog mode |
| `m_fFogStNum` | `float` | Fog start distance |
| `m_fFogEndNum` | `float` | Fog end distance (default 3000.0) |
| `m_dwFogColor` | `DWORD` | Fog color (default `0xC0C0C0C0`) |
| `isRenderOutLine` | `int` | Enable outline pass |
| `fOutLineRatio` | `float` | Outline strength (fades with distance 300–1300) |
| `fOutLineX/Y` | `float` | Outline offset in screen pixels |
| `OutLineColor` | `DWORD` | Outline D3D `TEXTUREFACTOR` color |
| `m_dwRenderType` | `DWORD` | Special render type flags (e.g., `smRENDER_TYPE_ICE = 0x01`) |

---

## Shared Projection and Color Variables

These are defined in `src/render/scene/RenderMath.cpp` and referenced across the
renderer. Historical source annotations below refer to the removed `smMap3d`.
Its camera scanline/corner-ray tables and visibility functions are gone; they
are not required by native terrain batches. `smViewportWidth/Height` retain
the real positive viewport extent independently from the movable `MidX/Y`:

```c
int MidX = 640 / 2;             // screen centre X pixel        (smMap3d.cpp:5)
int MidY = 480 / 2;             // screen centre Y pixel        (smMap3d.cpp:6)
int viewdistZ = 640 / 2;        // legacy focal length (not used by DxProjectionWork) (smMap3d.cpp:7)
int ViewPointLen = 38 * 64;     // = 2432: far view extent world-units (smMap3d.cpp:44)
int ccDistZMin   = ViewPointLen - 20 * 64;  // = 1152: fog begin distance (smMap3d.cpp:45)
smRGB ccBackColor;               // RGB fog/sky color (set by smInitColorZClip) (smMap3d.cpp:48)
```

`ccDistZMin` is the distance (in **integer** camera-space units, i.e., `tz >> FLOATNS`) at
which the fog colour starts blending in (`SetColorZclip`). It is **not** in fixed-point; the
conversion `z = int(rv->tz / fONE)` is done before the comparison
(`smRend3d.cpp:2605, 2343`).

`ViewPointLen` and `ccDistZMin` are mutated by `SetGameFieldViewStep()` when `m_GameFieldView != 0`
(`smRend3d.cpp:353-360`):

```c
ViewPointLen = (38 + m_GameFieldViewStep) * SizeMAPCELL;
ccDistZMin   = ViewPointLen - (20 + m_GameFieldViewStep / 4) * SizeMAPCELL;
```

---

## Static Light Vector (`pLight`)

```c
static POINT3D pLight = { fONE/4, fONE/2, -fONE };   // smRend3d.cpp:29
```

This is the primary **directional light direction** vector used in per-vertex lighting. Its
values in fixed-point are:

- X = 64 (= 0.25 in real units)
- Y = 128 (= 0.5)
- Z = -256 (= -1.0)

The vector points roughly toward the camera (negative Z is toward the viewer in camera space),
slightly up and right. This is **not** normalized; the division by `DEFAULT_CONTRAST` and
`DEFAULT_BRIGHT` constants compensates.

`pLight` is a module-global `static` — it can only be changed through the global function
`smSetRendLightVect(int x, int y, int z)` (`smRend3d.cpp:4239-4244`), which replaces
`pLight.x/y/z` directly. The vector is read from `smCONFIG.MapLightVector` during stage
loading.

---

## Buffer Sizing

`CreateRenderBuff` preallocates vertex and face storage with these initial capacities:

| Mode | Initial vertex count | Initial face count |
|---|---|---|
| Normal (`m_GameFieldView == 0`) | `RENDER_VERTEX_MAX = 20000` | `RENDER_FACE_MAX = 20000` |
| Expanded (`m_GameFieldView != 0`) | **40000** | **40000** |

`GeometryPages<T>` is private to `ProjectedGeometry`. Each heap allocation owns
4096 value-initialized records; the directory is a vector of `unique_ptr<T[]>`.
An index selects `index / 4096`, then `index % 4096`. Growing the directory or
appending a page does not relocate records already referenced by faces or UV
chains. Initial capacities round up to whole pages. UV pages are allocated on
first use. The former fixed 20000-record UV array is removed.

`CreateRenderBuff` allocates both zero-initialized page sets before replacing either
owner or the field-view mode. An allocation failure leaves the old pools intact
and propagates the allocation exception. A successful reset invalidates all
previous face/vertex pointers; callers must rebuild geometry before drawing.
Appending checks signed counter overflow before incrementing and acquires storage
before publishing the new count. `Init` resets used counts without releasing or
relocating pages. Records remain scratch data and may be overwritten by the next
submission after `Init`. An explicit `VertexAt` index beyond the used count throws
`std::out_of_range`. Face allocation is internal; effects reuse `AddRendFace` with
the authored corner order, material index and UV chain.

`projectedVertices_` is a reusable vector of 88-byte `ProjectedMeshVertex` values.
`BuildProjectedVertices` reserves `materialFaceCount * 3` capacity and appends only
visible corners. Valid counts are nonnegative, no greater than `INT_MAX / 3`,
and no greater than the larger of the initial mode limit and the current submitted
face count. Growth during clipping therefore remains drawable beyond the initial
20000/40000 capacities. Its return value equals the output size. Capacity is
retained across draws; payload is `visibleFaceCount * 3 * 88` bytes, excluding
allocator overhead. Out-of-memory allocation errors propagate; the storage does
not silently truncate a primitive or overwrite another pool.
The outline pass uses this same instance-owned scratch vector. This storage is
independent of serialized model vertex layouts and is not shared between instances.

---

## Per-Frame/Per-Mesh Render Flow

### Phase 1: Initialization

Called once per frame before submitting any geometry:

```c
smRender.Init();                    // → InitStageMesh(0, 0)
```

`InitStageMesh` (`smRend3d.cpp:829-855`):
- Zeros `nRendVertex`, `nRendFace`, `nTempTexLink`, `RMatListCnt`.
- Sets `RMatListRearCnt = nMaterial - 1` (transparent materials fill from rear).
- Sets `ClipStates = SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM`.
- Resets to zero every `RendMatrial` bucket recorded in the private `registeredMaterials_` list, then
  clears the list. `ClipRendFace` is the only writer of a bucket and registers it through
  `AddRendMaterialList` in the same pass, so every non-zero bucket is listed; unlisted buckets are
  already zero. The result equals zeroing `RendMatrial[0..nMaterial)` without touching the
  5000 x 48-byte table on every call (Init runs per effect instance, quad or particle sequence).
  Callers that write buckets directly (test fixtures) must restore them to zero themselves.
- Snapshots `RendStatTime = GetCurrentTime()`.

### Phase 2: Camera Setup

```c
smRender.SetCameraPosi(x, y, z, angX, angY, angZ);
// or:
smRender.SetCameraPosi(x, y, z, &eMatrix);
```

`SetCameraPosi` with angles (`smRend3d.cpp:480-515`):
1. Stores `CameraPosiX/Y/Z` and angles.
2. Builds three rotation matrices with `smEIdentityMatrix` + `smERotateX/Y/Z`.
3. Multiplies `rY * rX`, then `result * rZ` via `smEMatrixMult` to get the combined camera
   rotation matrix (in 15-bit E-matrix scale).
4. Calls `smMatrixShift(mCamera, 4)` to shift all 16 elements right by 4, reducing the
   E-matrix 15-bit scale to 11-bit scale used in the vertex transform.
5. Records the angles and the resulting matrix. A later call with the same three angles
   skips steps 2-4 while `mCamera` still equals that recorded matrix; the matrix overload,
   `OpenCameraPosi` or any direct write to `mCamera` makes the comparison fail and forces a
   rebuild. The mask check (`CameraPosiMask`) still precedes the rebuild.

`SetCameraPosi` with `smEMATRIX*` (`smRend3d.cpp:517-531`):
- Copies the external matrix directly, then calls `smMatrixShift(mCamera, 4)`.

### Phase 3: Vertex and Face Submission

For **stage geometry**:
```c
smRender.AddStageFace(face);   // calls AddStageVertex per unique vertex
```

For **object geometry** (skinned/animated models):
```c
smRender.AddObjectVertex(sv, dwObjHead);
smRender.AddObjectFace(face);
```

For **billboard quads** (2D sprites in world space):
```c
smRender.AddFace2D(face);           // no rotation
smRender.AddFace2D(face, angle);    // with in-plane rotation
smRender.AddFace2D_Direct(face);    // already in screen space
```

### Phase 4: Clipping and Projection

```c
smRender.ClipRendFace();
smRender.GeomVertex2D(ColorEffect);
```

`ClipRendFace()` (`smRend3d.cpp:2460-2585`):
1. Runs six clipping passes in order: NEARZ, FARZ, LEFT, RIGHT, TOP, BOTTOM. Each pass
   iterates all currently used `faces_` entries; faces with the plane's clip bit set and not
   already marked `SMCLIP_DISPLAYOUT` are passed to `AddRendFaceClip()`.
2. **Special FARZ handling** (`smRend3d.cpp:2488-2508`): when `m_GameFieldView == 0` or
   `m_GameFieldViewStep == 1`, the FARZ clip is also applied to faces whose first texture
   has an alpha-transparency (`smTexture[0]->NameA[0] != 0`). This allows alpha-blended
   geometry to extend to the far plane when the far-clip value of the alpha path's FARZ is
   enabled.
3. Texture-clip pass: iterates the original `nrface` count, calling `ReSwapMaterial()` for
   faces whose material frame does not match `MaterialFrame` (handles animated textures and
   texture swapping).
4. Face bucket assembly: walks all `nRendFace` entries. For each face not marked
   `SMCLIP_DISPLAYOUT`, appends it to the material's `StartFace/LastLinkFace` linked list,
   increments `MatrialCounter`, and calls `AddRendMaterialList(MatNum)` (which adds the
   material index to `RendMatrialList` — transparent/opacity materials go into the rear
   bucket, others go into the front).
5. Marks each vertex referenced by a visible face with `SMCLIP_DISPLAYIN`.

`GeomVertex2D(ColorEffect)` (`smRend3d.cpp:2588-2722`):
- Iterates all `nRendVertex` entries.
- For each vertex with `SMCLIP_DISPLAYIN` set:
  1. Extracts integer Z: `z = int(rv->tz / fONE)`.
  2. Calls `DxProjectionWork(rv)` to fill `rv->xy[0/1]`, `rv->zb`, `rv->rhw`.
  3. If `bApplyRendObjLight`: applies object-specific dynamic point lights via `SetDynamicObjLight`.
  4. If `nRendLight > 0`: applies stage dynamic lights via `SetDynamicLight`.
  5. Adds global color offset: `AddLight(rv, Color_R, Color_G, Color_B, Color_A)`.
  6. Calls `SetRendColor(rv)` to clamp `sLight[]` → `bCol[]` + `bSpe[]`.
  7. If `ColorEffect == TRUE`: calls `SetColorZclip(rv, z)` to fade the vertex color toward
     `ccBackColor` when `z > ccDistZMin` (distance fog).

### Phase 5: Render Submission

```c
smRender.RenderD3D();
```

`RenderD3D()` (`smRend3d.cpp:4171-4236`):
1. Optional `BeginScene()` (when `DeviceRendMode == TRUE`).
2. If outline mode: calls `RenderD3D_OutLine()` for all opaque materials.
3. **Opaque pass** (front of `RendMatrialList`, indices `0..RMatListCnt-1`): calls
   `RenderD3D(MatNum)` for each material unless it has `sMATS_SCRIPT_RENDLATTER` set (those
   are deferred).
4. **Transparent pass** (rear of `RendMatrialList`, indices `RMatListRearCnt+1..nMaterial-1`):
   same filtering.
5. **Deferred pass**: renders all materials with `sMATS_SCRIPT_RENDLATTER` last.
6. Optional `EndScene()`.
7. If `ZWriteAuto`: re-enables Z-write after all rendering.

`RenderD3D(MatNum)` (`smRend3d.cpp:4084-4168`):
1. Skips if material has no textures.
2. If material has `sMATS_SCRIPT_BLINK_COLOR`: calls `SetBlinkColor()` to compute the
   time-pulsed color `sColors[4]`.
3. Calls `ConfigureProjectedMaterial()` (or `ConfigureItemOverlayMaterial()` for two-layer items).
4. Selects render buffer fill function:
   - `SelfIllum != 0` → `ColorMode::Unlit` (forces RGB white, preserves alpha, ignores specular).
   - `sMATS_SCRIPT_BLINK_COLOR` set → `ColorMode::Blink` (applies blinking color overlay).
   - Otherwise → `ColorMode::Surface`.
   All modes use `BuildProjectedVertices`; selection precedence and both material
   list traversals are the same for ordinary and texture-clipped faces.
5. Calls `renderDevice.SubmitVertices(PrimitiveTopology::TriangleList, ...)`.
6. If `RendAlphaFlag` (dual-pass needed for opacity texture):
   calls `ConfigureProjectedOpacity()` and SubmitVertices again with the same typed buffer.

---

## Vertex Transform

### Stage Vertices (`AddStageVertex`)

`smRend3d.cpp:930-1165`:

1. Apply wind/water mesh distortion based on `lpMaterial->WindMeshBottom` and
   `lpMaterial->UseState & sMATS_SCRIPT_BLINK_COLOR` (blink disables wind):
   - `sMATS_SCRIPT_WINDX1/X2`: offset `x` by a cosine of `RendStatTime`, amplitude `>>5` or `>>3`.
   - `sMATS_SCRIPT_WINDZ1/Z2`: same but offsets `z`.
   - `sMATS_SCRIPT_WATER`: adds sinusoidal displacement in X and Z based on position.
2. Subtract camera position: `x -= CameraPosiX; y -= CameraPosiY; z -= CameraPosiZ`.
3. Apply camera rotation using 64-bit multiply + right-shift 11:

```c
rx_64  = ((x_64 * mCamera._11) >> FLOATS_EM);   // FLOATS_EM = 11
rx_64 += ((y_64 * mCamera._21) >> FLOATS_EM);
rx_64 += ((z_64 * mCamera._31) >> FLOATS_EM);
// ... y and z rows similarly
```

4. Store `tx = x, ty = y, tz = z` in the `smRENDVERTEX`.
5. Compute clip flags (Z, left/right, top/bottom).
6. Copy `sv->sDef_Color` directly into `rv->sLight` (the stage vertex pre-computed light
   is used as a starting point — no per-vertex lighting recalculation for stage geometry).

Stage vertices use their pre-baked `sDef_Color` (a `short[4]`), which is set from map data
and is not recalculated from `pLight` at submission time. Dynamic lights are applied later
in `GeomVertex2D`.

### Object Vertices (`AddObjectVertex`)

`smRend3d.cpp:1239-1492`:

1. Optionally scale: if `ObjectVertexScale != 0`, multiply `x/y/z` by `ObjectVertexScale / fONE`.
2. Subtract camera position, apply camera rotation (same 64-bit arithmetic).
3. Optionally apply distortion mesh if `DistortionMesh != 0`:
   - Adds `GetSin[]`/`GetCos[]` offsets proportional to camera-space position (creates
     a ripple/wave effect).
4. Compute clip flags.
5. **Per-vertex directional lighting** (the critical path for object rendering):

   **New-normal path** (`OBJ_HEAD_TYPE_NEW_NORMAL` flag set in `dwObjHead`):
   - The normal is stored in `smVERTEX.nx/ny/nz` as a separate world-space point displaced
     from the vertex position (not a unit vector; the direction `sv->n - sv->pos` is the normal).
   - Transform the normal through the camera matrix the same way as the vertex.
   - Store in `rv->nx/ny/nz` for reflection UV computation.
   - Compute shading: `gShade = ((dx * pLight.x) + (dy * pLight.y) + (dz * pLight.z)) >> FLOATNS`
     where `dx = sv->nx - sv->x` etc. (normal vector in original coordinates).
   - `gShade = abs(gShade) / 140` (CONTRAST = 140).
   - `r = g = b = DEFAULT_BRIGHT - 50 = 110`, add gShade to R, `gShade * 0.93` to G,
     `gShade * 0.84` to B (slight warm tinting).

   **Legacy-normal path** (`nx/ny/nz` stored as per-vertex normals in `smVERTEX`):
   - `gShade = ((sv->nx * pLight.x) + (sv->ny * pLight.y) + (sv->nz * pLight.z)) >> FLOATNS`.
   - `gShade /= DEFAULT_CONTRAST + 64 = 364`.
   - `gShade += DEFAULT_BRIGHT + 48 = 208`.
   - `r = g = b = gShade` (grey shading, no color tinting).

   Constants from `smType.h:39-43`:
   ```c
   #define DEFAULT_CONTRAST 300
   #define DEFAULT_BRIGHT   160
   ```
   (The actual CONTRAST divisors used differ from `DEFAULT_CONTRAST`: 140 for new-normal
   path, `DEFAULT_CONTRAST + 64 = 364` for legacy path.)

   Stores the computed `r, g, b` into `rv->sLight[SMC_R/G/B]` with `rv->sLight[SMC_A] = 255`.

---

## Perspective Projection (`DxProjectionWork`)

`smRend3d.cpp:182-227`. Called once per visible vertex during `GeomVertex2D`.

Uses a pre-computed projection matrix set by `SetDxProjection(radians, SizeX, SizeY, near_z, far_z)`:

```c
s_DxProjection_h  = 1 / tan(radians / 2)
s_DxProjection_w  = s_DxProjection_h / (SizeX / SizeY)
s_DxProjection_q1 = far_z / (far_z - near_z)
s_DxProjection_q2 = -near_z * s_DxProjection_q1
```

For each vertex:
```c
fx = rv->tx / fONE;   fy = rv->ty / fONE;   fz = rv->tz / fONE;

fx_p = s_DxProjection_w * fx;
fy_p = s_DxProjection_h * fy;
fz_p = s_DxProjection_q1 * fz + s_DxProjection_q2;
fw_p = fz;

rv->xy[0] = (1 + fx_p / fw_p) * s_CenterX;          // screen X
rv->xy[1] = (1 - fy_p / fw_p) * s_CenterY;          // screen Y (Y flipped)
rv->zb    = fz_p / fw_p;                              // normalized depth [0..1]
rv->rhw   = 1 / fw_p;                                 // reciprocal Z
```

Then offsets `xy[0]` and `xy[1]` by `-(s_CenterX - MidX)` and `-(s_CenterY - MidY)` to
account for windowed rendering where `MidX/MidY` differ from the screen center.

When `g_IsDxProjectZoomIn` is true, the screen-space position is clamped to the viewport
and then rescaled and offset using `g_fZoomInDiv_x/y` and `g_fZoomInAdd_x/y` (which are
computed relative to an 800x600 reference in `SetDxProjection`). This zooms the 3D scene
into a sub-rectangle of the screen (the "project view" minimap feature).

**Note**: `viewdistZ` (in `smMap3d.cpp`) is **not** used by `DxProjectionWork`. It is a
legacy variable from the commented-out software projection path. The active path uses the
floating-point projection matrix computed by `SetDxProjection`.

### Source-anchored billboards

The nonrotating `smRENDER3D::AddFace2D(face, BillboardDepth)` transforms Q8
world XYZ with the current camera matrix before constructing its quad.
`EffectOffset`, the default, subtracts `24*fONE` from view Z and preserves
existing particle presentation. `Source` leaves Z unchanged; map-lamp cores
and halos explicitly select it so their perspective center matches GetRect2D.
Width/height are still Q8 world extents, not pixels. Both paths share the quad
builder, near rejection, UVs, clipping and projection. The rotated integer-angle
overload and AddFace2D_Direct retain their previous behavior. No file structure
or material code contains this runtime-only enum. Source visibility may query
a nearer depth, but that bias must not move the billboard's projected center.

---

## Per-Vertex Lighting Detail

### `AddLight` (`smRend3d.cpp:2410-2418`)

Adds `r, g, b, a` directly to the four `sLight` channels (no clamping at this stage):

```c
sv->sLight[SMC_R] += r;
sv->sLight[SMC_G] += g;
sv->sLight[SMC_B] += b;
sv->sLight[SMC_A] += a;
```

### `SetRendColor` (`smRend3d.cpp:2422-2438`)

Finalizes `sLight` → `bCol + bSpe` for all 4 channels:
```c
col = sLight[cnt];
if (col < 0)   { col = 0; spe = 0; }
if (col > 255) { spe = col - 256; col = 255; }
if (spe > 255)   spe = 255;
bCol[cnt] = col;   bSpe[cnt] = spe;
```

This means a vertex that receives `sLight[R] = 300` from dynamic lights will output
`bCol[R] = 255` and `bSpe[R] = 44`. The overflow channels (`bSpe`) are stored in
ProjectedMeshVertex.specular and added by the fragment shader when enabled,
allowing authored over-bright highlights up to `255 + 255 = 510` per channel
before clamping. This is not a physical specular BRDF or an SDK vertex-layout flag.

### Dynamic Point Lights (`SetDynamicLight` / `SetDynamicObjLight`)

`smRend3d.cpp:2291-2336` (stage), `smRend3d.cpp:2239-2288` (object):

Both functions are called only when `z < ccDistZMin + 6*64` (within 384 units past the fog
start — lights beyond this distance are skipped for performance).

For each light in the respective array:
1. Compute separable axis-aligned bounding box check: `|tx - rx| < Range` for X, Y, Z.
2. Convert to integer distance: `sx >>= FLOATNS`, etc.
3. Compute squared distance: `dist = sx*sx + sy*sy + sz*sz`.
4. If `dist < dRange` (where `dRange = (Range >> FLOATNS)^2`):
   ```c
   power = (dRange - dist) / (dRange >> FLOATNS);
   r = (light.r * power) >> FLOATNS;
   // ...
   AddLight(sv, r, g, b, a);
   ```
5. Clamp `sLight[R/G/B]` to 540 maximum (`smRend3d.cpp:2280-2282, 2328-2330`). The 540
   cap means the maximum over-bright contribution per dynamic light is 540 - 255 = 285 in
   specular overflow.

**Note**: `dRange = (Range >> FLOATNS)^2` is computed with `Range` in fixed-point, so
`dRange >> FLOATNS` recovers the integer range, and `dist` is also in integer units (after
the `>>= FLOATNS` shift). The falloff is **linear** in squared-distance, not quadratic in
distance: power is proportional to `(maxDist^2 - dist^2)` with linear normalization.

### Distance Fog (`SetColorZclip`)

`smRend3d.cpp:2341-2353`:

```c
if (z > ccDistZMin) {
    int lev = (z - ccDistZMin) << (13 - ShiftMAPCELL_MULT);  // ShiftMAPCELL_MULT = 6
    result = ShiftLight(sv, lev >> 8, ccBackColor.r >> 8, ccBackColor.g >> 8, ccBackColor.b >> 8, 0);
}
```

`(z - ccDistZMin) << 7 >> 8` = `(z - ccDistZMin) >> 1`. So `lev` saturates to 255 at
`ccDistZMin + 510` world-units. Beyond that distance (510 units past the fog start),
`ShiftLight` returns TRUE and the vertex is fully fogged.

`ShiftLight` (`smRend3d.cpp:2356-2407`):
```c
col -= (col * lev) >> 8;       // scale color toward 0
spe += ((target - spe) * lev) >> 8;   // lerp specular toward fog color
```

The fog is applied to `bCol` and `bSpe` together (the specular channel lerps toward the
fog color while the diffuse fades to black, with the net effect being an approach toward
`ccBackColor`).

---

## Triangle Clipping

### `AddRendFaceClip` (`smRend3d.cpp:1957-2118`)

Sutherland–Hodgman single-plane clip for one triangle against one `SMCLIP_*` plane:

1. Marks the original face `SMCLIP_DISPLAYOUT`.
2. Checks all-outside: if all three vertices have the clip bit set, returns NULL.
3. Finds the transition vertex `midcnt` where a vertex transitions from inside to outside.
4. Based on whether one or two vertices are clipped:
   - **2 clipped**: generates 2 new vertices on the clip edge → 2 output triangles.
   - **1 clipped**: generates 2 new vertices → 1 output triangle.
5. Calls the appropriate `AddRendVertex_ClipXxx(face, a, b, &fMultPoint)` to compute the
   intersection, then `AddRendFace` to register the new triangles.
6. Re-splits the UV `smTEXLINK` chain for up to 8 texture stages using the same linear
   interpolation parameter `fMultPoint`.

### Clip Intersection Computation

Each `AddRendVertex_ClipXxx` function computes the intersection parameter `t` using the
distances from each vertex to the plane, then interpolates:

```c
s1 = abs(t1->tz - plane_z);
s2 = abs(t2->tz - plane_z);
fMult = s1 / (s1 + s2);               // float fraction
Mult  = (int)(fMult * smCLIP_DETAIL); // = fMult * 2048
x = t1->tx + ((t2->tx - t1->tx) * Mult) >> smCLIP_DETAIL_SHIFT;  // >>11
```

For left/right planes the clip position is not on the Z axis but on the diagonal
`z = ±x * 2` (SMSHIFT_PERSPECTIVE_WIDTH = 1), so:
- Left: `z1 = -(x1 << 1)`, the plane equation in camera space.
- Right: `z1 = x1 << 1`.
- Top: `z1 = (y1 * SMMULT_PERSPECTIVE_HEIGHT) >> FLOATNS`.
- Bottom: `z1 = -(y1 * SMMULT_PERSPECTIVE_HEIGHT) >> FLOATNS`.
- NearZ/FarZ/TextureClip: `z1 = SMFLOAT_DIST_*`.

Color (`sLight[]`) is also linearly interpolated at the same fraction using fixed-point:
```c
sCol[cnt] = (short)(t1->sLight[cnt] + ((t2->sLight[cnt] - t1->sLight[cnt]) * Mult) >> 11);
```

**Consequence**: clipped vertices have their `sLight` interpolated before
`SetRendColor` runs — so fog and light effects already baked into `sLight` propagate through
the clip boundary. However, dynamic lights and `AddLight(Color_R...)` are applied *after*
clipping in `GeomVertex2D`, so they affect only vertices present at projection time (both
original and newly clipped vertices, since clipped vertices are also tagged for processing).

The normal fields `nx, ny, nz` are also propagated using the delta from the source vertex:
```c
int nx = t2->nx - t2->tx;   // normal offset stored as displacement from position
AddRendVertex(x, y, z, sCol, x+nx, y+ny, z+nz);
```

This encoding matches the object vertex path where `nx/ny/nz` store the endpoint of the
normal vector (not the direction directly).

---

## Typed Projected Geometry (`BuildProjectedVertices`)

`BuildProjectedVertices(output, material, textureClip, colorMode, blink)` walks
the selected material face list in insertion order and appends native fields to
`output`. `textureClip` selects the independent `TexClip_*` list. Each vertex contains:

```
[sx] [sy] [sz] [rhw] [color:uint32] [specular:uint32] [uv:float[8][2]]
```

There is no selectable layout or raw float/color stream. A vertex is initialized
before assignment, so missing UV links remain zero without shifting the next
vertex's coordinates. `Surface`, `Unlit` and `Blink` share this producer.
The outline path also uses this type with zero overflow and only UV pair zero.

The producer clears output before validation. Invalid material indices, invalid
face counts, a missing `blink` BGRA input in Blink mode, a prematurely terminated
face list or a missing corner in a visible face return zero with empty output.
There is no partially submitted triangle or stale output from an earlier call.
Face-list traversal is bounded by the declared count. Culled faces need no corner
data. The face and UV pointers remain caller-owned and must refer to live records.
Packed colors are copied with `memcpy`, without alignment or aliasing assumptions.

`RenderD3D_OutLine(material)` additionally requires a live material table and
an index below its `nMaterial`, and rejects a visible face without a base UV
link. It accumulates only visible corners and submits only after the complete
declared list passes validation. Outline position offsets remain
`(fOutLineX, fOutLineY) * fOutLineRatio`; depth remains `zb + rhw / 2`.
Only authored UV pair zero is copied: surface scroll/reflection forms do not
apply. Specular stays zero. Nonzero `SelfIllum` selects white RGB with the
original alpha; otherwise distance attenuation uses the same integer
`alpha / 2 + alpha / 3` rule as Surface. Lighting-channel and packed-color
copies in procedural vertex creation likewise preserve the source bits with
byte copies rather than reinterpreting `short[4]` or `BYTE[4]` as `DWORD*`.

For Surface and Blink with `RendAlphaFlag` set and
`rv->tz > int64_t(ccDistZMin) * fONE`:
```c
dwColor[3] = dwColor[3]/2 + dwColor[3]/3;      // ≈ alpha * 0.833
dwSpecular[3] = dwSpecular[3]/2 + dwSpecular[3]/3;
```
This reduces the alpha of distant transparent objects to soften distance artifacts.
This branch takes precedence over blink additions. Unlit always preserves the
original diffuse alpha and writes zero specular, regardless of distance.

The time-based UV scrolling in `BuildProjectedVertices`:
```c
int wtime = (RendStatTime >> 6) & 0xFF;
float fwtime = (float)wtime / 256;
```
`wtime` cycles 0–255 over `256 * 64 = 16384` ticks (~16 seconds at ~1000 ticks/sec).
`smTEXSTATE_FS_SCROLL` adds `fwtime` to U. `smTEXSTATE_FS_SCROLL2..10` multiply `fwtime` by
a factor `(state - (smTEXSTATE_FS_SCROLL2 - 2))` = `(state - 4)` ranging 2 through 10.

Slow scroll variants (`smTEXSTATE_FS_SCROLLSLOW1..4`):
```c
int factor = smTEXSTATE_FS_SCROLLSLOW4 - TextureFormState[tcnt] + 4;   // 4..7
wtime = (RendStatTime >> 6) & (0xFFFF >> factor);
fwtime = float(wtime) / float(0xFFFF >> factor);
```
The mask ranges from 511 (Slow1, factor 7) to 4095 (Slow4, factor 4); the period
is `(mask + 1) * 64` clock ticks. A larger mask scrolls more slowly. The producer
keeps one mutable `fwtime`/phase for the entire list: a slow-scroll stage replaces
the phase used by subsequent stages, corners and faces, including ordinary Scroll
and Scroll2..10. Resetting it independently per vertex would change effect motion.

Surface and Unlit reflection UV (`smTEXSTATE_FS_REFLEX`):
```c
float fEx = rv->tx / fONE;  // view direction
// ... (normalize)
float fNx = (rv->nx - rv->tx) / 32767.f;  // normal (encoded as displacement from position)
// R = E - 2*(E·N)*N
vertex.uv[tcnt][0] = (fx * 0.5f) + 0.5f;   // U
vertex.uv[tcnt][1] = (-fy * 0.5f) + 0.5f;  // V
```

Blink uses the authored camera-position offset instead:
`u = sourceU + float(tx >> 1) / 65536` and
`v = sourceV + float(ty >> 2) / 65536`. Surface/Unlit may repeat UV link zero
when stage one is missing and an item overlay is active; Blink does not repeat
that link. Unknown form codes leave that UV pair zero-initialized.

---

## CPU Material Preparation (`ConfigureProjectedMaterial`)

`smRend3d.cpp::ConfigureProjectedMaterial` prepares native material layers,
texture bindings, blend/depth/cull/alpha state before typed submission.
The matching opacity and item-overlay functions share those engine contracts;
there is no general argument-selector or alpha-combiner interpreter. See the
[material execution contract](render-device-and-states.md#material-decoding-and-layer-execution)
for decoding and shader equations. The SDK names in the historical equation
table below describe asset provenance, not calls emitted by this function.

### Texture Type Dispatch

- `SMTEX_TYPE_MULTIMIX` (0x0000): up to 8 textures bound to stages 0–7. Each stage uses
  TextureOperation::Modulate unless the frozen TextureStageState code overrides;
  filter is Linear. TexClip selects the CPU face list, not a second obsolete GPU
  texture surface; both material branches bind the same texture handle.
- `SMTEX_TYPE_ANIMATION` (0x0001): only stage 0; selects animation frame either from
  `AnimationFrame` or auto-compute `(RendStatTime >> Shift_FrameSpeed) & FrameMask`.

### Blend Modes

All blend equations are D3D7 source-over-destination (`src OP dst`):

| `BlendType` constant | Constant value | `D3DRENDERSTATE_SRCBLEND` | `D3DRENDERSTATE_DESTBLEND` | Effect |
|---|---|---|---|---|
| `SMMAT_BLEND_NONE` | 0x00 | `D3DBLEND_ONE` | `D3DBLEND_ONE` | Additive (but ALPHABLENDENABLE = FALSE, so opaque) |
| `SMMAT_BLEND_ALPHA` | 0x01 | `D3DBLEND_SRCALPHA` | `D3DBLEND_INVSRCALPHA` | Standard alpha blend: `src*α + dst*(1-α)` |
| `SMMAT_BLEND_COLOR` | 0x02 | `D3DBLEND_SRCCOLOR` | `D3DBLEND_INVSRCCOLOR` | Color modulation blend |
| `SMMAT_BLEND_SHADOW` | 0x03 | `D3DBLEND_ZERO` | `D3DBLEND_SRCCOLOR` | Multiplicative darkening (shadow) |
| `SMMAT_BLEND_LAMP` | 0x04 | `D3DBLEND_SRCALPHA` | `D3DBLEND_ONE` | Additive with alpha (glow/light) |
| `SMMAT_BLEND_ADDCOLOR` | 0x05 | `D3DBLEND_SRCCOLOR` | `D3DBLEND_ONE` | Pure additive (fire/particles) |
| `SMMAT_BLEND_INVSHADOW` | 0x06 | `D3DBLEND_ZERO` | `D3DBLEND_INVSRCCOLOR` | Inverse shadow (brightening) |

All blend modes except `SMMAT_BLEND_NONE` set `D3DRENDERSTATE_ALPHABLENDENABLE = TRUE`.

### Alpha Test (Opacity Map)

When any texture in the material has `smTexture[cnt]->MapOpacity == TRUE`:
```c
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, TRUE);
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAREF, AlphaTestDepth);    // = 60
renderDevice.SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATEREQUAL);
```

`AlphaTestDepth = 60` (set in `smDsx.cpp:646`). Pixels with alpha < 60/255 (~23.5%) are
discarded. The `D3DCMP_GREATEREQUAL` comparison means pixels survive if `alpha >= 60`.

This is the mechanism by which color-keyed BMP textures work: the `MapOpacity` flag on a
texture handle is set when the texture has an alpha channel (loaded from a separate `NameA`
file or derived from a color-key). Pixels with the color key (alpha = 0) do not pass the
alpha test and are culled before reaching the Z-buffer or frame-buffer.

### Culling

- `TwoSide == TRUE`: `D3DCULL_NONE` (double-sided).
- `TwoSide == FALSE`: `D3DCULL_CW` (back-face cull clockwise, camera looks down +Z).

### Z-Write Auto

When `ZWriteAuto == TRUE` (FALSE by default per `smDsx.cpp:649`):
```c
if (lpMaterial->Transparency > 0.2f)
    D3DRENDERSTATE_ZWRITEENABLE = FALSE;
else
    D3DRENDERSTATE_ZWRITEENABLE = TRUE;
```

This disables Z-writes for semi-transparent materials to avoid Z-fighting between
overlapping transparent geometry.

---

## Material Ordering (Draw Order)

`AddRendMaterialList` (`smRend3d.cpp:2441-2457`):
```c
if (smRendMaterial[MatNum].MapOpacity == TRUE || smRendMaterial[MatNum].Transparency != 0) {
    RendMatrialList[RMatListRearCnt--] = MatNum;   // transparent: rear bucket
} else {
    RendMatrialList[RMatListCnt++] = MatNum;        // opaque: front bucket
}
```

`RenderD3D()` renders front-bucket (opaque) materials first in registration order, then
rear-bucket (transparent) materials. Within each bucket the order is the order of first face
submission. Materials with `sMATS_SCRIPT_RENDLATTER` are deferred to a final pass.

This is **not** a true back-to-front sort for transparent geometry. Transparent faces
rendered out-of-order will produce incorrect alpha blending. The engine relies on stage
geometry being submitted roughly front-to-back by the frustum culling in `smStage3d.cpp`,
and on most effects not requiring precise ordering.

---

## Vertex Pool Capacity and Overflow

The initial 20000/40000 vertex/face sizes are allocation hints rather than hard
limits. All producers acquire a record from private `GeometryPages` before
writing it, including generated clip intersections, triangles and UV links.
Growth allocates another 4096-record page and preserves prior pointers. Signed
counter exhaustion throws `std::length_error`; allocation failure propagates.
The output builder independently bounds tripled face counts and validates
referenced records before submitting the material. See [buffer sizing](#buffer-sizing)
for reuse, reset and exception contracts. Raw external writes into the former
fixed arrays are no longer part of the API.

---

## Outline Rendering (`RenderD3D_OutLine`)

`smRend3d.cpp:4247-4489`:

A separate silhouette pass invoked before opaque materials when `isRenderOutLine > 0`.
It overrides the color source with `D3DTA_TFACTOR` (the `OutLineColor` DWORD), and shifts
each vertex slightly:

```c
rv->xy[0] + (fOutLineX * fOutLineRatio)
rv->xy[1] + (fOutLineY * fOutLineRatio)
rv->zb    + (rv->rhw / 2.f)            // push slightly further in depth
```

`fOutLineRatio` fades from 1.0 (at distance 300) to 0.0 (at distance 1300) based on the
object-to-camera distance passed to `SetD3D_OutLine`. The shifted Z (`+rhw/2`) prevents
Z-fighting with the base mesh.

---

## Blink Color Effect (`SetBlinkColor` / `SetBlinkColorVertex`)

`smRend3d.cpp:77-140`:

Materials with `sMATS_SCRIPT_BLINK_COLOR` (0x4000) in `UseState` undergo a pulsing color
modulation. `SetBlinkColor` computes `sColors[4]`:

```c
int BlinkTime = 1 << BlinkStep;   // BlinkStep stored in material.WindMeshBottom
int BlinkMsk  = BlinkTime - 1;
int bTime     = dwPlayTime & BlinkMsk;
if ((dwPlayTime & BlinkTime) == 0) bTime = BlinkMsk - bTime;  // triangle wave
sColors[SMC_R] = (bTime * r) >> BlinkStep;
```

This produces a triangle-wave ramp in [0, r] with period `2 * BlinkTime` game ticks.

`SetBlinkColorVertex` (`smRend3d.cpp:102-140`) then blends the blink color on top of the
vertex's already-computed `bCol`, spilling overflow into `bSpe`. It also scales the blink
amplitude by a Z-distance factor when `z > ccDistZMin` (fog fade applies to blink too).

---

## 2D Sprite (Billboard) Submission

`AddFace2D` (`smRend3d.cpp:1521-1636`):
1. Transforms the sprite center through the camera matrix.
2. Subtracts `24 * fONE` from Z (pulls the sprite 24 units closer, avoiding Z-clip with
   the world surface).
3. Clips against near-Z; drops the sprite if behind camera.
4. Generates 4 vertices at `(x ± width/2, y ± height/2, z)`, creates 2 triangles.
5. UV comes from `smFACE2D.TexRect`.

`AddFace2D` with angle (`smRend3d.cpp:1638-1778`): rotates the four corner offsets using
`GetSin[]`/`GetCos[]` table entries divided by `fONE` before generating vertices.

`AddFace2D_Direct` (`smRend3d.cpp:1782-1845`): bypasses the 3D pipeline entirely. Writes
screen-space `xy`, `zb = smConvZ3D(face->z)`, `rhw = 1`, into the owned vertex pages. Used
for UI elements drawn at a specific pixel position.

---

## Interaction with smObj3d and smStage3d

This subsystem connects to:

- **smStage3d** (`smStage3d.cpp`): calls `smRender.AddStageFace()` for each visible map cell
  face, passing `smSTAGE_FACE*` which references `smSTAGE_VERTEX*` in the stage's vertex
  array. Stage vertices carry pre-baked `sDef_Color` which seeds `sLight`.
- **smObj3d** (`smObj3d.cpp`): calls `smRender.AddObjectVertex()` + `AddObjectFace()` after
  skinning is applied, passing transformed `smVERTEX*` per frame. The `dwObjHead` flag
  `OBJ_HEAD_TYPE_NEW_NORMAL` selects the enhanced normal path.
- **smDsx / RenderDevice** (`smDsx.cpp`): provides `renderDevice.DrawPrimitive()`,
  `BeginScene()`, `EndScene()`, and `SetRenderState()` / `SetTextureStageState()`.
- **smTexture** (`smTexture.cpp`): provides `ReSwapMaterial()` (called in `ClipRendFace`)
  and `MaterialFrame` (texture animation frame counter). `AlphaTestDepth` (60) is set
  by `smDsx.cpp:646` on `smRender` during device initialization.

---

## Surprising / Implicit Behaviors

### Alpha Test Threshold is 60, Not 128

The common assumption that alpha test fires at 50% is wrong here. `AlphaTestDepth = 60`
means a pixel must have alpha >= 60/255 ≈ 23.5% to survive. Color-keyed textures (BMP with
RGB(0,0,0) transparent) have alpha=0 from the key, and alpha=255 everywhere else, so the
threshold of 60 works fine — but any semi-transparent pixel with alpha between 1 and 59 will
be invisible. This has no practical consequence for pure color-key textures, but if a texture
has soft alpha edges (e.g., from JPG compression or gradient), pixels with alpha < 60 will
pop out abruptly rather than fade.

### Stage Vertices Are Not Re-Lit by `pLight`

Stage geometry (`AddStageVertex`) does **not** perform a dot-product with `pLight`. It copies
`sv->sDef_Color` directly into `sLight`. The `pLight` direction only affects object meshes
(`AddObjectVertex`). Stage lighting is pre-baked from the map editor and stored in the stage
vertex array.

### Clip-Space is Not Normalized Homogeneous

The clipping planes are tested in camera space, not in normalized device coordinates.
The left/right planes are 45°×2 = at half the horizontal extent of the D3D projection,
which is not the same as the D3D projection frustum unless the D3D FOV also uses the same
angle. If `SetDxProjection` is called with a different field of view than what the fixed-point
frustum tests expect, geometry that passes the fixed-point clip tests may be outside the
D3D viewport or vice versa. The fixed-point tests serve as a coarse conservative cull;
D3D performs its own clipping in hardware.

### sLight Accumulates in Signed 16-bit; Overflow is Specular

`sLight` is `short[4]`. If dynamic lights push a channel above 255, the excess is stored
as specular. The specular contribution is added to diffuse by the D3D specular stage
(`SPECULARENABLE = TRUE` is set in `RenderDevice::InitRender`, `smDsx.cpp:637`). This means
a strongly-lit vertex can exceed maximum brightness — the specular component provides a
"glow" up to 255 additional units per channel. The total maximum visible intensity per
channel is `bCol[i] + bSpe[i] = 255 + 255 = 510` (the hardware then clamps to 255 in
the output).

### Near-Z Clipping is 16 World-Units

`SM_DIST_NEARZ = 16` camera-space units (= 16/fONE = 0.0625 in normalized units). This is
the closest geometry can be to the camera without being clipped. Objects extremely close to
the camera will begin to show through walls or have visible clip artifacts at the near plane.

### FARZ Clip Skips Alpha Geometry in Game-Field Mode

When `m_GameFieldView != 0` and `m_GameFieldViewStep > 1`, the FARZ clip is not applied to
faces with an alpha texture (`smTexture[0]->NameA[0] != 0`). This means alpha-transparent
geometry (foliage, fences, etc.) is rendered beyond the far clipping plane in expanded field
modes — intentional since those materials need to be visible at longer range even if the far
plane is being enforced for opaque geometry.

### Face Submission Uses a `sum` Counter for Deduplication (Stage Only)

`smRend3d.cpp:1176-1234`: `smSTAGE_FACE.sum` and `smSTAGE_VERTEX.sum` are compared to
`SumCount`. Only faces not yet seen this frame are processed; vertex transforms are cached
in `sv->lpRendVertex` and re-used. This means stage vertices are never transformed twice
in one frame even if two faces share a vertex.

### `smCLIP_TEXTURE` Is Defined But Not Applied

`SMCLIP_TEXTURE = 0x40` is defined in `smType.h:52` and `SMFLOAT_DIST_TEXCLIP` is defined
at `smRend3d.cpp:10`. The vertex classification code has the texture-clip test commented out
(`//if (z <= SMFLOAT_DIST_TEXCLIP) ClipStatus |= SMCLIP_TEXTURE;` at `smRend3d.cpp:1129`
and `1349`). The `AddRendFaceTextureClip()` function is also commented out in `ClipRendFace`
(`smRend3d.cpp:2523-2525`). The TexClip face bucket (`TexClip_StartFace`, etc.) is therefore
never filled, and only `RendMatrial.MatrialCounter/StartFace` is used. The `TextureClip`
field in `smMATERIAL` is present but has no effect in the current code.

---

## Cross-References

- [render-device-and-states.md](render-device-and-states.md) — `RenderDevice` class,
  `InitRender()`, `DrawPrimitive()`, D3D surface management, `AlphaTestDepth = 60` origin.
- [lighting-and-shadows.md](lighting-and-shadows.md) — `smRENDLIGHT`, `AddDynamicLight`,
  `smSetRendLightVect`, stage light vectors, shadow geometry.
- [math-matrix-fixedpoint.md](math-matrix-fixedpoint.md) — `smEMATRIX`, `smMATRIX`,
  `fONE`, `FLOATNS`, `wfONE`, `wFLOATS`, `smERotateXMatrix/Y/Z`, `smEMatrixMult`,
  `smMatrixShift`, trig table access.
- [smd-smb-format.md](smd-smb-format.md) — `smVERTEX`, `smFACE`, `smMATERIAL` field
  meanings, `OBJ_HEAD_TYPE_NEW_NORMAL` flag in the SMD object header.
- [smlib3d-overview.md](smlib3d-overview.md) — system-level overview, `smMATERIAL` blend
  type table, material script constants, overall data flow.
