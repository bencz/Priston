# Core Types and Engine-Wide Constants (smType.h)

## Purpose

Current ownership is split by responsibility: game coordinates and matrix records
are in `src/core/GameUnits.h`; angle tables are in `src/core/AngleTables.h`;
process configuration is in `src/app/config/GameConfig.h`; and INI/INX records
are in `src/assets/models/ModelMetadata.h`. Procedural geometry/clip records
belong to `render/scene/ProjectedGeometry.h`, effect/UI materials to
`render/materials/EffectMaterials.h`, and projection color/default lighting
to `render/scene/RenderMath.h`. Cinematic-camera keys are owned by
`presentation/camera/CAutoCamera.h`; frozen old model records used by fixtures
are in `tests/LegacyModelFixtures.h`. The old `smType.h` and `smd3d.h` have been
removed; there is no replacement monolithic asset/game type header. The detailed historical layouts below
remain relevant to their arithmetic and serialized boundaries. New asset data
uses the independent `smLib3d` namespace and explicit version-2 serialization.

Historically, `smType.h` (removed; now `src/core/GameUnits.h`) was the shared vocabulary of the
original engine, included through `smd3d.h`. Its original responsibilities were:

- The fixed-point arithmetic scaling constants used by every matrix, coordinate, and lighting
  computation in the engine.
- The sine/cosine angle-unit system and the tables it indexes.
- All fundamental geometry primitives: points, vertices, faces, normals, texture coordinates,
  bounding volumes.
- The four matrix families (`smMATRIX`, `smEMATRIX`, `smDMATRIX`, `smFMATRIX`) and their
  animation keyframe companions (`smTM_ROT`, `smTM_POS`, `smTM_SCALE`).
- The render-pipeline intermediate types that the software transform/clip path passes data
  between subsystems (`smRENDVERTEX`, `smRENDFACE`, `smRENDMATRIAL`, `smRENDLIGHT`).
- The material and texture handle types (`smMATERIAL`, `ASE_MATERIAL`, `smTEXTUREHANDLE`).
- Clip-status bits, RGBA channel indices, blend-mode codes, texture-state codes, material
  attribute flags, and every engine-wide capacity limit (`MAX_TEXTURE`, `RENDER_FACE_MAX`, …).
- The configuration struct `smCONFIG` and the model-info struct `smMODELINFO`/`smMOTIONINFO`.
- The camera-trace type `eCAMERA_TRACE` used by the geometry subsystem.

Historical type names and line-number citations below explain the original
arithmetic and file provenance. Current procedural names are `EffectMaterial`,
`EffectMaterialGroup`, `TextureReference`, `TextureRegistry` and `MaterialColor`
in `Priston::Render`; no old-name type aliases are provided. Native asset types
are defined by `smLib3d/Asset.h` and `smLib3d/Library.h`. The removed `ASE_MATERIAL`
and model animation structs are not retained as runtime adapters.

---

## Historical File Map

| Path | Role |
|---|---|
| `smType.h` (removed; now `src/core/GameUnits.h`) | **This file** — all core types, constants, limits |
| `smd3d.h` (removed) | Master include aggregator; smType.h is the third header it pulls |
| `smSin.h` (removed; now `src/core/AngleTables.h`) | Angle-system constants (`ANGLE_360`, lookup tables) that smType.h references |
| `smrend3d.h` (removed; now `src/render/scene/ProjectedGeometry.h`) | Declares `smRENDER3D` class whose fields use every render-pipeline type from smType.h |
| `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`) | Declares `smTEXTURE` / `smMATERIAL_GROUP`; adds `MATRIAL_MAX`, `SWAPTEXTURE_MAX` |
| `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | Uses `smVERTEX`, `smFACE`, `smMATRIX`, `smFMATRIX`, `smTM_*` |
| `smStage3d.h` (removed; now `src/game/world/Stage.h`) | Uses `smSTAGE_VERTEX`, `smSTAGE_FACE`, `smLIGHT3D`, `smMATERIAL_GROUP` |
| `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | Material-script flag constants (`sMATS_SCRIPT_*`) live here |
| `smmatrix.cpp` (removed; now `src/core/GameMath.cpp`) | Implements all matrix math; consumes `fONE`, `FLOATNS`, `wfONE`, `wFLOATS` |
| `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`) | Implements `smRENDER3D`; consumes every render-pipeline type |
| `smDsx.cpp` (removed) | Sets `smRender.AlphaTestDepth = 60` (smType.h:46 is transitively in scope) |
| `smrender/nettype.h` | Stub nettype.h used by the standalone viewer; does NOT define `_W_SERVER` |

---

## Fixed-Point Arithmetic Constants

These are the most critical constants in the engine. All world-space integer coordinates and
matrix elements are stored as **scaled integers** where the fractional part is encoded in the
low bits.

### Primary fixed-point system — `smMATRIX`

```c
// smType.h:21-23 (active; the :14-16 block with fONE=512 is commented out)
#define fONE    256     // "one" in fixed-point: 1.0 == 256
#define FLOATNS   8     // number of fractional bits (shift for normalization)
#define FLOATDS   8     // additional shift used when reading from sin/cos tables
```

| Constant | Value | Meaning |
|---|---|---|
| `fONE` | 256 | The integer encoding of the real value 1.0. A rotation matrix diagonal of `fONE` is an identity. |
| `FLOATNS` | 8 | Right-shift applied after a fixed-point multiply to renormalize: `(a * b) >> FLOATNS`. |
| `FLOATDS` | 8 | Right-shift applied when reading from the 16-bit `GetSin`/`GetCos` tables into `smMATRIX` elements. `cosine = GetCos[rads] >> FLOATDS;` (smmatrix.cpp:66). |

A real value `v` is stored as `(int)(v * fONE)`. Addition is direct; multiplication requires
the renormalization shift: `result = (a * b) >> FLOATNS`. All 16 elements of `smMATRIX` obey
this convention.

**Important gotcha**: the commented-out alternative `fONE=512, FLOATNS=9` (smType.h:14-16)
means code that hard-codes the shift value `9` instead of the macro `FLOATNS` is latently
wrong for the live build. Always use the macros.

### Extended fixed-point system — `smEMATRIX`

```c
// smType.h:26-28
#define wfONE       32768   // 1.0 == 32768 (15-bit fractional)
#define wFLOATS        15   // fractional bits for smEMATRIX
#define wSHIFT_FLOAT    7   // = wFLOATS - FLOATNS; used in smETranslateMatrix
```

`smEMATRIX` uses the same `int` element type but a 15-bit fractional encoding, giving higher
precision for camera orientation. `sdGetSin`/`sdGetCos` tables (declared in smSin.h) already
return 15-bit scaled values, so no additional shift is needed when building rotation rows
(smmatrix.cpp:572-609). Translation elements are set as `x << wSHIFT_FLOAT` (smmatrix.cpp:616),
which effectively stores real coordinates scaled to the 15-bit precision.

`smEMatrixMult` uses `>> wFLOATS` (smmatrix.cpp:543) in its inner loop.

### Derived map-cell constants

```c
// smType.h:31-37
#define SizeMAPCELL         64   // world units per map cell (1 cell = 64 units)
#define ShiftMAPCELL_MULT    6   // left-shift to multiply by 64
#define ShiftMAPCELL_DIV     6   // right-shift to divide by 64
#define SHIFT_MAPHEIGHT      3   // = ShiftMAPCELL_MULT - 3; height encoding shift
#define AND_SizeMAPCELL     63   // mask for within-cell coordinate
#define OR_SizeMAPCELL  0xFFFFFFC0  // mask to snap to cell boundary
```

World coordinates are in engine units (fixed-point integers before the `fONE` scale). One map
cell is 64 world units wide. To convert a world X/Z to a cell index: `cell = x >> ShiftMAPCELL_DIV`.

---

## Angle System Constants

Defined in `smSin.h` (removed; now `src/core/AngleTables.h`) but used throughout code that includes `smd3d.h`.

```c
// smSin.h:25-34 (active block; the 8192-unit block at :20-22 is commented out)
#define ANGLE_360    4096   // full circle = 4096 angle units
#define ANGLE_1      (ANGLE_360/360)  // ~11 units per degree (integer: 11)
#define ANGLE_45     (ANGLE_360/8)    // 512
#define ANGLE_90     (ANGLE_360/4)    // 1024
#define ANGLE_180    (ANGLE_360/2)    // 2048
#define ANGLE_270    (ANGLE_180+ANGLE_90)  // 3072
#define ANGLE_MASK   (ANGLE_360-1)    // 4095 — AND mask to wrap angles
```

All angles in the engine are expressed in these units. The three pre-computed table sets are:
- `int *GetSin`, `int *GetCos` — 16-bit scaled (`>>FLOATDS` extracts `smMATRIX` elements)
- `int *sdGetSin`, `int *sdGetCos` — 15-bit scaled (used directly for `smEMATRIX`)
- `double *dbGetSin`, `double *dbGetCos` — native float doubles (used for `smFMATRIX`)

`RAYCLIP_ANGLE` (smType.h:6) equals `ANGLE_45 + ANGLE_1` and is used as the half-cone
angle for ray-clip tests in the stage renderer.

```c
// smType.h:39-43
#define DEFAULT_CONTRAST   300   // divisor in object lighting (normal mode)
#define DEFAULT_BRIGHT     160   // addend after contrast division
```

These control the vertex-level ambient/directional lighting for object meshes in
`smRENDER3D::AddObjectVertex` (smRend3d.cpp: see usage around line 1470-1480).

---

## Clip-Status Flags

Every `smRENDVERTEX` and `smRENDFACE` carries a `ClipStatus` DWORD that is a bitfield of
these flags. The renderer ORs vertex clip bits into face clip bits; a face with any bit set
is routed through the clip routine.

```c
// smType.h:46-56
#define SMCLIP_NEARZ      0x00000001  // vertex is behind near-Z plane
#define SMCLIP_FARZ       0x00000002  // vertex is beyond far-Z plane
#define SMCLIP_LEFT       0x00000004  // vertex is left of frustum
#define SMCLIP_RIGHT      0x00000008  // vertex is right of frustum
#define SMCLIP_TOP        0x00000010  // vertex is above frustum
#define SMCLIP_BOTTOM     0x00000020  // vertex is below frustum
#define SMCLIP_TEXTURE    0x00000040  // reserved; texture-clip zone (unused in live code)
#define SMCLIP_DISPLAYOUT 0x00000080  // outside the display rectangle
#define SMCLIP_DISPLAYIN  0x00000100  // inside the display rectangle (used by 2D faces)

// Composite mask for all viewport clip planes:
#define SMCLIP_VIEWPORT   (SMCLIP_NEARZ|SMCLIP_FARZ|SMCLIP_LEFT|SMCLIP_RIGHT|SMCLIP_TOP|SMCLIP_BOTTOM|SMCLIP_DISPLAYOUT)
```

The near-Z and far-Z thresholds (defined locally in smRend3d.cpp) are:
- `SM_DIST_NEARZ = 16` world units → `SMFLOAT_DIST_NEARZ = 16 << FLOATNS = 4096` fixed-point units
- `SM_DIST_FARZ = 64*25 = 1600` world units → `SMFLOAT_DIST_FARZ = 1600 << FLOATNS = 409600`

Left/right clipping uses the `SMSHIFT_PERSPECTIVE_WIDTH` field of `smRENDER3D` (default 1):
the clipped coordinate is `abs(x) << SMSHIFT_PERSPECTIVE_WIDTH` compared against `z`.
Top/bottom clipping uses `SMMULT_PERSPECTIVE_HEIGHT` (default `2.7 * fONE = 691`):
the clipped coordinate is `(abs(y) * SMMULT_PERSPECTIVE_HEIGHT) >> FLOATNS` compared against `z`.
This yields a ~37-degree vertical half-FOV (derived from the 2.7 multiplier).

---

## RGBA Channel Index Constants

```c
// smType.h:59-62
#define SMC_A    3    // alpha channel index in BYTE[4] or short[4] arrays
#define SMC_R    2    // red
#define SMC_G    1    // green
#define SMC_B    0    // blue
```

These are used to index `bCol[4]`, `bSpe[4]` (BYTE arrays in `smRENDVERTEX`) and
`sLight[4]` (short array in `smRENDVERTEX`), as well as `sDef_Color[4]` in `smSTAGE_VERTEX`.

The ordering is **BGRA** in memory (lowest address = blue). This matches the byte layout of
DirectDraw/D3D7 `D3DCOLOR` (`0xAARRGGBB` as a DWORD viewed in memory on little-endian x86 is
`BB GG RR AA`). However the engine uses separate BYTE arrays rather than a single DWORD, so
callers must use these macros for portable indexing.

---

## Capacity Limits

These limits define static or dynamically allocated array sizes across the engine.

### Texture system

```c
// render/materials/EffectMaterials.h — identical layout for both game roles
#define MAX_TEXTURE   5000
```

`MAX_TEXTURE` sizes `TextureReference Texture[MAX_TEXTURE]` in `TextureRegistry`
and its parallel name-hash array. The historical role-selected values were
8000 for the server and 5000 for the client; those are not current native
runtime layouts. Both roles link the same registry implementation. Native model
textures are owned by assets and backend caches, independently of this effect/UI
pool. `_W_SERVER` continues to select gameplay branches in executable sources.

### Material system

```c
// smTexture.h:167
#define MATRIAL_MAX   5000   // maximum number of smMATERIAL slots
```

Sizes `RendMatrial[MATRIAL_MAX]` and `RendMatrialList[MATRIAL_MAX]` inside `ProjectedGeometry`.
Also the global `smMaterial` array (dynamically allocated via `InitMaterial`).

The removed DirectDraw implementation also defined `SWAPTEXTURE_MAX = 64`.
That swap-pool limit does not control native GPU texture residency.

### Render pipeline

```c
// smrend3d.h:44-47
#define RENDER_FACE_MAX      20000   // maximum smRENDFACE per frame
#define RENDER_VERTEX_MAX    20000   // maximum smRENDVERTEX per frame
#define TEMPTEXLINK_MAX      20000   // temporary texture-link slots per frame
#define REND_LIGHT_MAX          64   // maximum simultaneous dynamic lights
```

`RendVertex` and `RendFace` are allocated dynamically in `smRENDER3D::CreateRenderBuff` but
bounded by these constants. Exceeding them produces undefined behavior (out-of-bounds write).

### Stage geometry

```c
// smStage3d.h:4-6
#define ADD_TEMPFACE    2048   // temporary face list growth chunk
#define ADD_TEMPVERTEX  2048   // temporary vertex list growth chunk
#define MAP_SIZE         256   // map grid dimensions: 256×256 cells
```

`smSTAGE3D::StageArea[256][256]` is a 2D array of `WORD *` (face-list pointers per cell).
The map is therefore at most 256×256 cells, each cell 64×64 world units: the map extent is
16384×16384 world units.

### Stage objects

`Priston::World::StageObjects::capacity` is 1024, declared in
`src/game/world/StageObjects.h`. The collection owns native Model/Pose instances;
there is no separate MAX_PATTERN pool or prop ObjectMap. This limit is runtime
policy and is not a serialized pointer-array capacity in the native model format.

### Object animation

```c
// smObj3d.h:6-7
#define OBJ_FRAME_SEARCH_MAX   32   // binary-search frame-range table size per smOBJ3D
```

`smOBJ3D` and `smPAT3D` each carry `TmFrame[OBJ_FRAME_SEARCH_MAX]`, `TmRotFrame[32]`,
`TmPosFrame[32]`, `TmScaleFrame[32]` arrays to accelerate keyframe lookup.

### Motion/model info

```c
// smType.h:385-406
#define MOTION_LIST_MAX      32    // motions per motion list (UNVERIFIED: purpose unclear)
#define MOTION_INFO_MAX     512    // smMOTIONINFO entries per smMODELINFO
#define MOTION_TOOL_MAX      52    // tool/weapon codes per smMOTIONINFO
#define MOTION_SKIL_MAX       8    // skill codes per smMOTIONINFO
#define NPC_MOTION_INFO_MAX  30    // NPC idle-motion table size
#define TALK_MOTION_INFO_MAX 30    // talk motion table size
#define TALK_MOTION_FILE_MAX  2    // talk motion file count (face + body)
#define TALK_MOTION_FILE      0    // index: body talk motion file
#define FACIAL_MOTION_FILE    1    // index: facial animation file
#define CONFIG_KEY_MONSTER_MAX 5   // monster-name shortcut keys in smCONFIG
```

### Map/collision

```c
// smType.h:2-8
#define MAP_SIZE      256       // grid size (also in smStage3d.h; must match)
#define MAP_CLIP      0xFF      // AND mask to clip map coordinates: x & 0xFF
#define MAX_CELL      4096      // maximum face count per map cell (UNVERIFIED: not seen enforced)
#define MAPTEXTURE_SIZE 64      // single map-cell texture size in pixels
#define RAYCLIP_ANGLE ANGLE_45+ANGLE_1  // ~46.2 degrees — half-cone for ray clip
#define RAYCLIP_ADD   5         // additional angular margin for ray clip
#define ANGCLIP       ANGLE_MASK  // = 4095; angle wrap mask
#define CLIP_OUT      -32767    // sentinel: vertex is clipped out entirely
#define SMFLAG_NONE   0xFFFFFFFF  // "no flag" sentinel value
```

---

## Matrix Families

The engine uses four distinct matrix types, each differing in element precision. They share
a common 4×4 row-major layout: row index is the first subscript, column is the second
(`_RC` notation). All four are plain C structs with no vtable, enabling `memcpy` and
pointer-cast loops in the math implementation.

### `smMATRIX` — primary fixed-point (8-bit fraction)

```c
// smType.h:84-89
struct smMATRIX {
    int _11, _12, _13, _14;   // row 1
    int _21, _22, _23, _24;   // row 2
    int _31, _32, _33, _34;   // row 3
    int _41, _42, _43, _44;   // row 4 (translation in _41,_42,_43)
};
```

- Elements are `int` (32-bit signed). Each element stores a real value multiplied by `fONE=256`.
- Identity diagonal = `fONE`; off-diagonal = `0`.
- Translation is in row 4 (`_41`, `_42`, `_43`), set by `smTranslateMatrix` as
  `m._41 = x << FLOATNS` (smmatrix.cpp:110). World-unit coordinate `x` becomes `x * 256`.
- Multiplication: `pM[4*j+i] += (pA[4*j+k] * pB[4*k+i]) >> FLOATNS` (smmatrix.cpp:33).
  Each product is 32-bit × 32-bit → 64-bit before the shift, but the code uses `int`
  arithmetic which overflows for large values. **For large world coordinates, use the 64-bit
  path in smRend3d.cpp** (which casts to `__int64`).
- Used for: bone TM (`smOBJ3D::Tm`, `TmInvert`, `TmRotate`), world/local transform matrices
  (`mWorld`, `mLocal`), and the camera matrix `smRENDER3D::mCamera`.

### `smEMATRIX` — extended fixed-point (15-bit fraction)

```c
// smType.h:92-97
struct smEMATRIX {
    int _11, _12, _13, _14;
    int _21, _22, _23, _24;
    int _31, _32, _33, _34;
    int _41, _42, _43, _44;
};
```

Structurally identical to `smMATRIX` but with `wfONE=32768` as the scaling factor.
Rotation elements come directly from `sdGetCos[rads]` / `sdGetSin[rads]` which are already
15-bit scaled. Translation is set as `x << wSHIFT_FLOAT` = `x << 7` (smmatrix.cpp:616),
placing real-unit coordinates at 15-bit precision.

Used for: high-precision camera rotation matrix (`eCAMERA_TRACE::eRotMatrix`), the
`smRENDER3D::OpenCameraPosi` / `SetCameraPosi(smEMATRIX*)` overloads, and the camera-trace
matrix built by `MakeTraceMatrix` in smgeosub.cpp.

### `smDMATRIX` — double precision (native float)

```c
// smType.h:101-106
struct smDMATRIX {
    double _11, _12, _13, _14;
    double _21, _22, _23, _24;
    double _31, _32, _33, _34;
    double _41, _42, _43, _44;
};
```

Used during ASE bone loading (`smASE_ReadBone`) to accumulate keyframe quaternion→matrix
conversions with full precision before converting to `smMATRIX` via `smMatrixFromDMatrix`
(smmatrix.cpp:334). Also used for high-precision matrix inversion in the standalone tools.

### `smFMATRIX` — float precision (32-bit float)

```c
// smType.h:109-114
struct smFMATRIX {
    float _11, _12, _13, _14;
    float _21, _22, _23, _24;
    float _31, _32, _33, _34;
    float _41, _42, _43, _44;
};
```

Used as the **animation result matrix** in `smOBJ3D::TmResult` (smObj3d.h:119) and the per-frame
previous-rotation cache `smOBJ3D::TmPrevRot` (smObj3d.h:137). `smFMatrixInvert` implements a full
`HRESULT`-returning inversion (smmatrix.cpp:668). Conversion to/from `smMATRIX` uses
`smMatrixFromFMatrix` / `smFMatrixFromMatrix` (smmatrix.cpp:840, 863).

### Conversion Functions Summary

| From → To | Function | Where |
|---|---|---|
| `smDMATRIX` → `smMATRIX` | `smMatrixFromDMatrix` | smmatrix.cpp:334 |
| `smFMATRIX` → `smMATRIX` | `smMatrixFromFMatrix` | smmatrix.cpp:840 |
| `smMATRIX` → `smFMATRIX` | `smFMatrixFromMatrix` | smmatrix.cpp:863 |
| `smDMATRIX` → `smFMATRIX` | `smFMatrixFromDMatrix` | smmatrix.cpp:890 |
| quaternion (float) → `smMATRIX` | `smMatrixFromQuaternion` | smmatrix.cpp:190 |
| quaternion (double) → `smDMATRIX` | `smDMatrixFromQuaternion` | smmatrix.cpp:446 |
| quaternion (float) → `smFMATRIX` | `smFMatrixFromQuaternion` | smmatrix.cpp:776 |

---

## Color and Light Structs

### `smRGB`

```c
// smType.h:116-118
struct smRGB {
    DWORD r, g, b;   // 32-bit unsigned channels; values 0-255 normally
};
```

Used as an accumulator in `smAddVertexLight` / `smAddVertexLightSpot` (smObj3d.h:346-347).

### `smLIGHTLEVEL`

```c
// smType.h:119-122
struct smLIGHTLEVEL {
    BYTE cr, cg, cb;   // diffuse/color component (0-255)
    BYTE sr, sg, sb;   // specular component (0-255)
};
```

Used in the stage lighting pipeline to pass pre-computed color + specular per vertex.

### `smLIGHT3D` — world-space point light descriptor

```c
// smType.h:124-130
struct smLIGHT3D {
    int  type;      // bitmask of smLIGHT_TYPE_* flags
    int  x, y, z;  // world-space position (world units, NOT fixed-point scaled)
    int  Range;     // influence radius in world units
    short r, g, b; // light color (0-255 range)
};
```

**Light type flags** (smType.h:132-139):

```c
#define smLIGHT_TYPE_NIGHT    0x00001  // night-mode light
#define smLIGHT_TYPE_LENS     0x00002  // lens flare source
#define smLIGHT_TYPE_PULSE2   0x00004  // pulsing light (unused — comment says "no use")
#define SMLIGHT_TYPE_OBJ      0x00008  // object-attached light
#define smLIGHT_TYPE_DYNAMIC  0x80000  // dynamic (per-frame) light
```

`smLIGHT3D` is stored in `smSTAGE3D::smLight[nLight]` (smStage3d.h:33) and referenced
during stage vertex shading.

---

## Geometry Primitives

### `POINT3D` — integer 3D point

```c
// smType.h:143-145
struct POINT3D {
    int x, y, z;   // world-space integer coordinates
};
```

Used pervasively for object positions, angles, camera positions. The values are NOT
fixed-point scaled unless explicitly converted; they represent whole world units.
`smOBJ3D::Posi`, `smPAT3D::Posi`, `smRENDER3D::CameraPosiX/Y/Z` all use plain integers.

### `TPOINT3D` — textured 3D point

```c
// smType.h:147-153
struct TPOINT3D {
    int  x, y, z;     // world-space position
    float u, v;        // texture coordinates (0.0–1.0)
    float zb;          // Z-buffer value
    BYTE  bCol[4];     // BGRA color (SMC_B=0, SMC_G=1, SMC_R=2, SMC_A=3)
    BYTE  bSpe[4];     // BGRA specular
};
```

Used in geometry-submission paths that require pre-packed color and UV data.

### `smLINE3D`

```c
// smType.h:155-158
struct smLINE3D {
    POINT3D sp;   // start point
    POINT3D ep;   // end point
};
```

Used in `smSTAGE3D::GetTriangleImpact` for collision line tests (smStage3d.h:124).

### `smTRECT` — texture coordinate rectangle (4 UV pairs)

```c
// smType.h:160-165
struct smTRECT {
    float u0, v0;   // corner 0
    float u1, v1;   // corner 1
    float u2, v2;   // corner 2
    float u3, v3;   // corner 3
};
```

Used when mapping a 2D surface from a texture atlas to a screen rectangle.

### `smTPOINT` / `smFTPOINT` — UV coordinate pairs

```c
// smType.h:167-173
struct smTPOINT  { int   u, v; };   // integer UV (fixed-point, 0-256 = 0.0-1.0)
struct smFTPOINT { float u, v; };   // float UV (0.0-1.0)
```

`smFTPOINT` is the format used in `smFACE::t[3]` — the three UV coordinates per face.
`smTPOINT` appears in `AddTexLinkTP` where integer UV coordinates are passed in.

### `smTEXLINK` — per-triangle texture coordinate chain

```c
// smType.h:178-182
struct smTEXLINK {
    float    u[3], v[3];    // UV for each of the 3 triangle vertices
    DWORD   *hTexture;      // pointer to texture handle index (points into smTEXTUREHANDLE array)
    smTEXLINK *NextTex;     // linked list: next texture layer for multi-texture
};
```

`smTEXLINK` is a linked list node. Each face can reference multiple texture layers through
the chain. `smRENDFACE::lpTexLink` and `smFACE::lpTexLink` both point to the head of this
chain. The `hTexture` field is a `DWORD *` that points to the `UseCounter` field of a
`smTEXTUREHANDLE`, not a D3D handle directly — the renderer dereferences it at draw time
to get the actual D3D texture via the parent `smTEXTURE` array.

### `smVERTEX` — source mesh vertex

```c
// smType.h:184-187
struct smVERTEX {
    int x, y, z;     // local-space position (fixed-point, scale = fONE)
    int nx, ny, nz;  // vertex normal (fixed-point, length ≈ fONE)
};
```

This is the **source data** stored in `smOBJ3D::Vertex[]`. It is in object local space,
scaled by `fONE=256`. The normal is used for per-vertex lighting in `AddObjectVertex`
(smRend3d.cpp ~line 1480).

### `smFACE` — source mesh face

```c
// smType.h:189-195
struct smFACE {
    WORD v[4];          // v[0..2] = vertex indices; v[3] = material index
    smFTPOINT t[3];     // UV coordinates for each vertex (float)
    smTEXLINK *lpTexLink; // pointer to texture coordinate chain
};
```

Faces are always triangles despite the `v[4]` array. `v[3]` is a material index, not a
fourth vertex index. This is a recurrent source of confusion. Material indices reference
into the `smMATERIAL_GROUP::smMaterial` array.

---

## Animation Keyframe Types

### `smTM_ROT` — rotation keyframe

```c
// smType.h:197-200
struct smTM_ROT {
    int   frame;     // frame number (integer)
    float x, y, z, w; // unit quaternion components
};
```

### `smDTM_ROT` — double-precision rotation keyframe

```c
// smType.h:201-204
struct smDTM_ROT {
    int    frame;
    double x, y, z, w;
};
```

Used during ASE loading for higher-precision intermediate quaternion storage.

### `smTM_POS` — position keyframe

```c
// smType.h:208-211
struct smTM_POS {
    int   frame;
    float x, y, z;  // translation in local space (world units, not scaled)
};
```

### `smTM_SCALE` — scale keyframe

```c
// smType.h:214-217
struct smTM_SCALE {
    int frame;
    int x, y, z;  // scale factors (fixed-point, fONE = 1.0)
};
```

These three types are arrays in `smOBJ3D`: `TmRot[TmRotCnt]`, `TmPos[TmPosCnt]`,
`TmScale[TmScaleCnt]`. Each `smOBJ3D` also caches `TmRotFrame[OBJ_FRAME_SEARCH_MAX]`
etc. for O(log N) binary-search lookup.

---

## Render Pipeline Intermediate Types

### `smRENDVERTEX` — transformed vertex in flight

```c
// smType.h:221-242
struct smRENDVERTEX {
    // Camera-space transformed position
    int    tx, ty, tz;       // camera-space coordinates (fixed-point, fONE scale)
    DWORD  ClipStatus;       // OR of SMCLIP_* flags

    float  xy[2];            // 2D screen-space coordinates (pixels, float)
    float  zb;               // projected Z-buffer value (0.0-1.0)
    float  rhw;              // reciprocal of homogeneous W (1/z in camera space)

    int    nx, ny, nz;       // transformed normal (fixed-point)

    short  sLight[4];        // accumulated light value (BGRA order via SMC_*)
                             // can exceed 0-255; used as intermediate accumulator
    BYTE   bCol[4];          // final diffuse color (BGRA, 0-255)
    BYTE   bSpe[4];          // final specular color (BGRA, 0-255)

    void  *lpSourceVertex;   // back-pointer to source smSTAGE_VERTEX or smVERTEX
};
```

**Data flow for `sLight` → `bCol`/`bSpe`**:

1. `sLight[RGBA]` is initialized from the source vertex's `sDef_Color[4]` (stage path) or
   computed from the normal dot product with `pLight` (object path) and stored as `short`
   values that may exceed 255.
2. `SetRendColor(sv)` (smRend3d.cpp ~line 2420) clamped-converts `sLight` to `bCol`/`bSpe`:
   - `col = sLight[c]`; if `col < 0`: `bCol[c]=0, bSpe[c]=0`.
   - if `col > 255`: `bSpe[c] = col - 256` (specular overflow); `bCol[c] = 255`.
   - if `bSpe > 255`: clamped to 255.
3. Dynamic lights call `AddLight(sv, r, g, b, a)` to add to `sLight` before `SetRendColor`.

**Screen projection** (`DxProjectionWork`, smRend3d.cpp:182):
```
fx = tx / fONE  (convert fixed-point to float)
xy[0] = (1.0 + (w * fx / fz)) * CenterX
xy[1] = (1.0 - (h * fy / fz)) * CenterY
zb    = (q1 * fz + q2) / fz
rhw   = 1.0 / fz
```
where `w`, `h`, `q1`, `q2` are projection parameters set by `SetDxProjection`.

### `smRENDFACE` — face ready for clipping and drawing

```c
// smType.h:245-253
struct smRENDFACE {
    smRENDVERTEX *lpRendVertex[3];  // pointers to three transformed vertices
    DWORD         Matrial;          // material index
    smTEXLINK    *lpTexLink;        // texture coordinate chain
    DWORD         ClipStatus;       // OR of vertices' ClipStatus bits
    smRENDFACE   *NexRendFace;      // singly-linked list within smRENDMATRIAL
};
```

Faces with `ClipStatus == 0` are drawn immediately. Faces with non-zero clip bits are
routed through `ClipRendFace()` which generates new clipped vertices and faces.

### `smRENDLIGHT` — dynamic light for the render frame

```c
// smType.h:256-263
struct smRENDLIGHT {
    int type;              // see smLIGHT_TYPE_* flags
    int x, y, z;          // world-space position
    int rx, ry, rz;       // camera-relative position (set during SetCameraPosi)
    int Range;             // radius
    int dRange;            // Range squared (for fast distance check)
    int r, g, b, a;       // color (0-255 each)
};
```

Up to `REND_LIGHT_MAX = 64` dynamic lights are held in `smRENDER3D::smRendLight[64]` and
`smRendObjLight[64]`. The static directional light is the global `pLight` (defined in
smRend3d.cpp:29):

```c
static POINT3D pLight = { fONE/4, fONE/2, -fONE };
// Normalized direction in fixed-point: approximately (0.25, 0.5, -1.0)
```

### `smRENDMATRIAL` — per-material face bucket

```c
// smType.h:267-280
struct smRENDMATRIAL {
    int         RegistRendList;        // TRUE if this material is in the draw list
    DWORD       MatrialCounter;        // number of opaque faces referencing this material
    smRENDFACE *StartFace;             // head of the opaque face linked list
    smRENDFACE *LastLinkFace;          // tail (for O(1) append)
    DWORD       TexClip_MatrialCounter; // number of texture-clip faces
    smRENDFACE *TexClip_StartFace;
    smRENDFACE *TexClip_LastLinkFace;
};
```

`smRENDER3D` holds `RendMatrial[MATRIAL_MAX]` — one bucket per material slot. The draw
order sorts materials into two groups in `RendMatrialList[]`:
- Opaque materials (`MapOpacity==FALSE` and `Transparency==0`) fill from the front (index 0 upward via `RMatListCnt++`).
- Transparent/opacity-masked materials fill from the back (index `nMaterial-1` downward via `RMatListRearCnt--`).
The two passes in `RenderD3D` iterate `[0, RMatListCnt)` then `[RMatListRearCnt+1, nMaterial)`, ensuring opaque geometry is drawn first.

---

## Texture and Material Types

### `smTEXRECT` — normalized texture sub-rectangle

```c
// smType.h:283-286
struct smTEXRECT {
    float left, right;
    float top, bottom;
};
```

Used in `smFACE2D` to define the UV region of a 2D sprite within its texture.

### `smFACE2D` — 2D screen-space image face

```c
// smType.h:289-296
struct smFACE2D {
    int       x, y, z;         // world-space anchor position
    int       width, height;   // image dimensions
    smTEXRECT TexRect;         // UV sub-rectangle
    int       MatNum;          // material index
    int       Transparency;    // alpha value (0-255, stored in sLight[SMC_A])
    int       r, g, b;         // tint color (stored in sLight[SMC_R/G/B])
};
```

Used by `smRENDER3D::AddFace2D` for UI elements, particles, and 2D sprites.

### `smSTAGE_VERTEX` — stage geometry vertex (optimized)

```c
// smType.h:300-311
struct smSTAGE_VERTEX {
    DWORD          sum;            // frame serial number for caching (avoid re-transform)
    smRENDVERTEX  *lpRendVertex;   // cached pointer to the transformed version

    // Source position (world units, NOT fixed-point)
    int            x, y, z;

    short          sDef_Color[4];  // BGRA default light color (SMC_* indexed)
};                                 // total: 28 bytes
```

The `sum` field is compared against `smRENDER3D::SumCount` each frame; if they match, the
vertex was already transformed this frame and `lpRendVertex` is valid. This is the
**stage vertex cache** — the primary mechanism for avoiding redundant transforms of shared
stage vertices. The comment at smType.h:311 confirms the intended size: 28 bytes.

### `smSTAGE_FACE` — stage geometry face

```c
// smType.h:315-325
struct smSTAGE_FACE {
    DWORD       sum;              // frame serial (same caching as smSTAGE_VERTEX)
    int         CalcSum;          // secondary frame serial for normals

    WORD        Vertex[4];        // Vertex[0..2]=vertex indices; Vertex[3]=material index
    smTEXLINK  *lpTexLink;        // texture coordinate chain

    short       VectNormal[4];    // face normal (nx, ny, nz, dot-product with (0,1,0))
};
```

Same triangle-in-quad-slot trick as `smFACE`: `Vertex[3]` holds the material index.

### `smTEXTUREHANDLE` — runtime texture object

```c
// smType.h:528-547
struct smTEXTUREHANDLE {
    char              Name[64];          // primary texture filename (no path)
    char              NameA[64];         // alpha-map filename; also abused as "alpha loaded" flag
    DRZTEXTURE2       lpD3DTexture;      // LPDIRECT3DTEXTURE2 — main video memory texture
    DIRECTDRAWSURFACE lpDDSurface;       // LPDIRECTDRAWSURFACE4 — system memory surface
    DRZTEXTURE2       lpD3DTextureLarge; // large-format texture (for HQ mode)
    DIRECTDRAWSURFACE lpDDSSysMemory;    // system memory backup surface
    int               Width, Height;     // texture dimensions in pixels
    int               UsedTime;          // LRU timestamp
    int               UseCounter;        // reference count
    int               MapOpacity;        // TRUE if this texture has an alpha/opacity map
    DWORD             TexSwapMode;       // TRUE if texture uses the swap pool
    smTEXTUREHANDLE  *TexChild;          // MIP-map child or secondary texture
};
```

`MapOpacity == TRUE` causes the renderer to enable `D3DRENDERSTATE_ALPHATESTENABLE` with
`ALPHAREF = AlphaTestDepth = 60` (set in smDsx.cpp:646).

**Color key and alpha test**: `LoadDibSurface` (smTexture.cpp:2654-2658) calls
`SetColorKey(DDCKEY_SRCBLT, {low=RGB(0,0,0), high=RGB(255,255,255)})`. However
`D3DRENDERSTATE_COLORKEYENABLE` is explicitly set to `FALSE` in `InitRender` (smDsx.cpp:638),
so this DirectDraw color key is NOT active during D3D rendering. The actual transparency
mechanism is:
- When `MapOpacity == TRUE` (a separate opacity/alpha map was loaded): `D3DRENDERSTATE_ALPHATESTENABLE`
  is set TRUE with `ALPHAREF = AlphaTestDepth = 60`. Texels with alpha ≤ 60 are discarded.
- When `MapOpacity == FALSE`: alpha test is disabled; the texture is rendered fully opaque
  through the D3D pipeline regardless of pixel color.

The comment "RGB(0,0,0) ColorKey" in smTexture.cpp:2654 is thus misleading — the color key
is set on the surface object but is never activated for D3D rendering. The convention that
black pixels are transparent is enforced at **load time** through the opacity-map decode path
(which reads the alpha channel and encodes it into the alpha-format surface), not through
the DirectDraw SRCBLT color key mechanism.
See also [smd-smb-format.md](smd-smb-format.md).

### `ASE_MATERIAL` — material definition read from ASE files

```c
// smType.h:551-587
struct ASE_MATERIAL {
    int       Regist;           // TRUE if converted to smMATERIAL
    int       RegistNum;        // index in the smMATERIAL array
    int       TextureCounter;   // number of bitmap layers
    DWORD     UseCounter;       // reference count (0 = unused)
    smFCOLOR  Diffuse;          // diffuse color (float RGB, 0.0-1.0)
    float     Transparency;     // opacity (0.0 = opaque, 1.0 = fully transparent)
    float     SelfIllum;        // self-illumination (0.0-1.0)
    DWORD     TwoSide;          // render both front and back faces if TRUE
    DWORD     ScriptState;      // material script flags (sMATS_SCRIPT_* bits)
    char      BITMAP[8][64];    // up to 8 texture bitmap names
    DWORD     BitmapStateState[8]; // per-bitmap state flags
    DWORD     BitmapFormState[8];  // per-bitmap UV form/animation state
    char      MAP_OPACITY[64];     // opacity map filename
    float     UVW_U_OFFSET[8];    // per-bitmap U offset
    float     UVW_V_OFFSET[8];    // per-bitmap V offset
    float     UVW_U_TILING[8];    // per-bitmap U tiling
    float     UVW_V_TILING[8];    // per-bitmap V tiling
    float     UVW_ANGLE[8];       // per-bitmap UV rotation angle
    int       SubPoint;            // sub-material index
    int       BlendType;           // one of SMMAT_BLEND_* codes
};
```

### `smMATERIAL` — runtime material object

```c
// smType.h:592-634
struct smMATERIAL {
    DWORD             InUse;              // TRUE if slot is occupied
    DWORD             TextureCounter;     // number of active texture slots
    smTEXTUREHANDLE  *smTexture[8];       // up to 8 texture layers
    DWORD             TextureStageState[8]; // per-layer texture stage state (smTEXSTATE_FS_*)
    DWORD             TextureFormState[8];  // per-layer UV form mode
    int               ReformTexture;       // TRUE if UV reformation is active
    int               MapOpacity;          // TRUE if any texture has opacity/alpha map
    DWORD             TextureType;         // SMTEX_TYPE_MULTIMIX or SMTEX_TYPE_ANIMATION
    DWORD             BlendType;           // one of SMMAT_BLEND_* codes
    DWORD             Shade;               // shading mode flag
    DWORD             TwoSide;             // render both faces
    DWORD             SerialNum;           // serial number for change detection
    smFCOLOR          Diffuse;             // diffuse color (float RGB)
    float             Transparency;        // 0.0 = opaque
    float             SelfIllum;           // self-illumination
    int               TextureSwap;         // use texture swap pool
    int               MatFrame;            // current animation frame
    int               TextureClip;         // TRUE: add face to TexClip list
    int               UseState;            // material usage flags (sMATS_SCRIPT_* OR'd)
    int               MeshState;           // mesh attribute flags (SMMAT_STAT_*)
    int               WindMeshBottom;      // wind-mesh deformation mode
    smTEXTUREHANDLE  *smAnimTexture[32];   // animation texture sequence (up to 32 frames)
    DWORD             AnimTexCounter;      // number of animation frames loaded
    DWORD             FrameMask;           // animation frame index mask
    DWORD             Shift_FrameSpeed;    // animation speed shift (timer >> shift → frame)
    DWORD             AnimationFrame;      // current animation frame index; SMTEX_AUTOANIMATION
};
```

---

## Blend Mode Constants

These constants identify which DirectDraw/D3D blend equation is applied during rendering.
They are set on `smMATERIAL::BlendType` and interpreted by `smRENDER3D::SetD3DRendState`
(smRend3d.cpp:3698-3737).

```c
// smType.h:652-658
#define SMMAT_BLEND_NONE        0x00  // alpha blend disabled; SRC=ONE, DEST=ONE
#define SMMAT_BLEND_ALPHA       0x01  // standard alpha blend: SRC=SRCALPHA, DEST=INVSRCALPHA
#define SMMAT_BLEND_COLOR       0x02  // color blend: SRC=SRCCOLOR, DEST=INVSRCCOLOR
#define SMMAT_BLEND_SHADOW      0x03  // shadow: SRC=ZERO, DEST=SRCCOLOR
#define SMMAT_BLEND_LAMP        0x04  // additive light: SRC=SRCALPHA, DEST=ONE
#define SMMAT_BLEND_ADDCOLOR    0x05  // additive color: SRC=SRCCOLOR, DEST=ONE
#define SMMAT_BLEND_INVSHADOW   0x06  // inverse shadow: SRC=ZERO, DEST=INVSRCCOLOR
```

**Blend equations** (output = `src * SrcBlend + dst * DestBlend`):

| Mode | Equation | Typical use |
|---|---|---|
| `NONE` | `src * 1 + dst * 1` (blending off) | Opaque geometry |
| `ALPHA` | `src * alpha + dst * (1-alpha)` | Trees, fences, standard transparency |
| `COLOR` | `src * srcRGB + dst * (1-srcRGB)` | Color-modulated transparency |
| `SHADOW` | `src * 0 + dst * srcRGB` = `dst * srcRGB` | Drop shadow (darkens destination) |
| `LAMP` | `src * alpha + dst * 1` | Additive glow, magic effects |
| `ADDCOLOR` | `src * srcRGB + dst * 1` | Additive color (fire, sparks) |
| `INVSHADOW` | `src * 0 + dst * (1-srcRGB)` = `dst * (1-srcRGB)` | Inverse shadow (brightens by inverse) |

**Draw order effect**: Transparent materials (`MapOpacity==TRUE` or `Transparency!=0`) are
inserted at the back of `RendMatrialList` and drawn after all opaque materials. This is a
fixed ordering — there is no per-object depth sorting within a transparency tier.

---

## Texture State Constants

These constants control per-layer UV transformation and animation modes in `smMATERIAL::TextureStageState[]`
and `TextureFormState[]`. They originate in the material script parser in smRead3d.cpp.

```c
// smType.h:501-524
#define smTEXSTATE_FS_NONE       0   // no UV transformation
#define smTEXSTATE_FS_FORMX      1   // UV projection from world X axis
#define smTEXSTATE_FS_FORMY      2   // UV projection from world Y axis
#define smTEXSTATE_FS_FORMZ      3   // UV projection from world Z axis
#define smTEXSTATE_FS_SCROLL     4   // scrolling UV (speed 1)
#define smTEXSTATE_FS_REFLEX     5   // reflection UV
#define smTEXSTATE_FS_SCROLL2    6   // scrolling speed 2
// ... SCROLL3 through SCROLL10 (7-14): increasing scroll speeds
#define smTEXSTATE_FS_SCROLL10   14
#define smTEXSTATE_FS_SCROLLSLOW1 15  // slow scroll speeds 1-4
#define smTEXSTATE_FS_SCROLLSLOW2 16
#define smTEXSTATE_FS_SCROLLSLOW3 17
#define smTEXSTATE_FS_SCROLLSLOW4 18
```

### Material texture type flags

```c
// smType.h:639-644
#define SMTEX_TYPE_MULTIMIX     0x0000  // standard multi-texture blending
#define SMTEX_TYPE_ANIMATION    0x0001  // animated texture sequence
#define SMTEX_AUTOANIMATION     0x100   // auto-advance frame counter each tick
```

### Material mesh state flag

```c
// smType.h:649
#define SMMAT_STAT_CHECK_FACE   0x00000001  // floor-check mode (check each face for walkability)
```

---

## Material Script Flags (`sMATS_SCRIPT_*`)

Defined in `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`), these bitmask values are stored in
`ASE_MATERIAL::ScriptState` and copied to `smMATERIAL::UseState`. They are parsed from
embedded text annotations in ASE export files.

```c
// smRead3d.h:44-78
#define sMATS_SCRIPT_WIND         1        // mesh deforms with wind (Y-axis wave)
#define sMATS_SCRIPT_ANIM2        2        // 2-frame auto-animation
#define sMATS_SCRIPT_ANIM4        4        // 4-frame auto-animation
#define sMATS_SCRIPT_ANIM8        8        // 8-frame auto-animation
#define sMATS_SCRIPT_ANIM16      16        // 16-frame auto-animation
#define sMATS_SCRIPT_WINDZ1    0x0020      // wind deformation along Z axis (type 1)
#define sMATS_SCRIPT_WINDZ2    0x0040      // wind deformation along Z axis (type 2)
#define sMATS_SCRIPT_WINDX1    0x0080      // wind deformation along X axis (type 1)
#define sMATS_SCRIPT_WINDX2    0x0100      // wind deformation along X axis (type 2)
#define sMATS_SCRIPT_WATER     0x0200      // water surface (UV scrolls + reflection)
#define sMATS_SCRIPT_NOTVIEW   0x0400      // invisible (culled from render)
#define sMATS_SCRIPT_PASS      0x0800      // passable (character can walk through)
#define sMATS_SCRIPT_NOTPASS   0x1000      // impassable (overrides default)
#define sMATS_SCRIPT_RENDLATTER 0x2000     // render after all other geometry
#define sMATS_SCRIPT_BLINK_COLOR 0x4000   // color blink animation effect
#define sMATS_SCRIPT_CHECK_ICE  0x8000    // ice surface detection
#define sMATS_SCRIPT_ORG_WATER  0x10000   // original water surface variant
```

`smRender.dwMatDispMask` is set to `sMATS_SCRIPT_NOTVIEW` (smDsx.cpp:647), which means
faces whose material has `UseState & sMATS_SCRIPT_NOTVIEW` are culled during normal rendering.

---

## Camera and Viewport Globals

### `eCAMERA_TRACE`

```c
// smType.h:680-686
struct eCAMERA_TRACE {
    int x, y, z;           // current camera world position
    int tx, ty, tz;        // target world position (look-at point)
    smEMATRIX eRotMatrix;  // rotation matrix (15-bit precision) to orient camera
    int AngX, AngY;        // accumulated rotation angles in engine units
};
```

Built by `MakeTraceMatrix(eCAMERA_TRACE*, sx,sy,sz, tx,ty,tz)` in smgeosub.cpp. The
`smRENDER3D::SetCameraPosi(x,y,z, smEMATRIX*)` overload accepts a pre-built `eRotMatrix`
from this structure to position the camera.

### Perspective clip multipliers

```c
// smrend3d.h:51-53
#define RENDCLIP_DEFAULT_SHIFT_PERSPECTIVE_WIDTH    1
#define RENDCLIP_WIDE_MULT_PERSPECTIVE_HEIGHT       (int)(3.36f * fONE)  // = 860
#define RENDCLIP_DEFAULT_MULT_PERSPECTIVE_HEIGHT    (int)(2.7f  * fONE)  // = 691
```

`smRENDER3D::SMSHIFT_PERSPECTIVE_WIDTH` (default 1) and `SMMULT_PERSPECTIVE_HEIGHT` (default
691) control the software clip cone. The wide variant (860) corresponds to a narrower vertical
FOV for widescreen layouts. These are set by `CreateRenderBuff`.

---

## Other Color Types

### `smFCOLOR`

```c
// smType.h:496-498
struct smFCOLOR {
    float r, g, b;   // 0.0-1.0 range
};
```

Used in `smMATERIAL::Diffuse` and `ASE_MATERIAL::Diffuse`.

### `smTEXPOINT`

```c
// smType.h:491-494
struct smTEXPOINT {
    float u, v;
    DWORD hTexture;  // texture handle index (DWORD, not pointer)
};
```

### Alpha Test Threshold

`smRENDER3D::AlphaTestDepth` is initialized to `60` (smDsx.cpp:646) and passed to
`D3DRENDERSTATE_ALPHAREF`. Alpha test function is `D3DCMP_GREATER` (implicit D3D7 default).
Any texel with alpha ≤ 60 (out of 255) is discarded. This is the engine-wide transparency
cutoff for color-keyed and opacity-mapped textures.

---

## Configuration Types

### `smCONFIG`

```c
// smType.h:333-380
struct smCONFIG {
    int   WinMode;                    // 0 = fullscreen, nonzero = windowed
    POINT ScreenSize;                 // resolution (POINT: {cx, cy})
    DWORD ScreenColorBit;             // bits per pixel (16 or 32)
    int   TextureQuality;             // 0=low, 1=medium, 2=high (controls mip/swap)
    int   BGM_Mode;                   // background music mode
    int   NetworkQuality;             // network quality setting
    int   WeatherSwitch;              // weather effects enable
    char  szFile_BackGround[2][64];   // two background image filenames
    char  szFile_Menu[64];            // menu screen filename
    char  szFile_Player[64];          // player character model filename
    POINT Posi_Player;                // player start position
    char  szFile_Enemy[64];           // enemy model filename
    POINT Posi_Enemy;                 // enemy start position
    char  szFile_Stage[64];           // stage filename
    POINT Posi_Stage;                 // stage origin
    char  szFile_StageObject[100][64]; // up to 100 stage dressing object filenames
    int   StageObjCnt;                // count of stage objects
    int   IsStageAniObject[100];      // per-object animation flag
    int   MapBright;                  // global map brightness
    int   MapContrast;                // global map contrast
    POINT3D MapLightVector;           // directional light vector for map
    char  szServerIP[32];             // primary server IP
    DWORD dwServerPort;               // primary server port
    char  szDataServerIP[32];         // data server IP
    DWORD dwDataServerPort;           // data server port
    char  szUserServerIP[32];         // user/auth server IP
    DWORD dwUserServerPort;           // user/auth server port
    char  szExtendServerIP[32];       // extended/relay server IP
    DWORD dwExtendServerPort;
    DWORD DebugMode;                  // debug flag bitmask
    char  szCmdOpenMonster[CONFIG_KEY_MONSTER_MAX][32]; // 5 monster debug names
    int   CmdMonsterCount;
};
```

### `smMOTIONINFO`

```c
// smType.h:408-433
struct smMOTIONINFO {
    DWORD  State;                              // TRUE if valid
    DWORD  MotionKeyWord_1;                    // frame-range start sentinel
    DWORD  StartFrame;                         // first frame of motion
    DWORD  MotionKeyWord_2;                    // frame-range end sentinel
    DWORD  EndFrame;                           // last frame of motion
    DWORD  EventFrame[4];                      // up to 4 event trigger frames
    int    ItemCodeCount;                      // -1=all, 0=none, else count
    BYTE   ItemCodeList[MOTION_TOOL_MAX];      // 52 tool/weapon type codes
    DWORD  dwJobCodeBit;                       // job class bitfield
    BYTE   SkillCodeList[MOTION_SKIL_MAX];     // 8 skill type codes
    int    MapPosition;                        // 0=universal, 1=field, 2=dungeon
    DWORD  Repeat;                             // loop mode
    CHAR   KeyCode;                            // keyboard shortcut
    int    MotionFrame;                        // frame offset into animation file
};
```

`MotionKeyWord_1` and `MotionKeyWord_2` are magic sentinel values stored alongside
`StartFrame`/`EndFrame`; their exact values are read from `.ini` files and are used for
frame-range binary search (UNVERIFIED: specific sentinel values not confirmed from source).

### `smMODELINFO`

The top-level model descriptor loaded from `.ini` files. It references up to 512 motion
entries (`MotionInfo[MOTION_INFO_MAX]`), 30 NPC motion entries, 30 talk motion entries, and
up to 3 LOD model groups. The `FileTypeKeyWord` and `LinkFileKeyWord` fields are file-format
magic numbers.

---

## Historical Cross-Subsystem Usage Map

| Type / Constant | Used by |
|---|---|
| `fONE`, `FLOATNS` | smmatrix.cpp (all ops), smRend3d.cpp (transform, lighting), smObj3d.cpp, smStage3d.cpp |
| `wfONE`, `wFLOATS` | smmatrix.cpp (smE* functions), smgeosub.cpp (camera trace) |
| `SMCLIP_*` | smRend3d.cpp (vertex clip, face clip, clip routing) |
| `SMC_R/G/B/A` | smRend3d.cpp (all color ops), smStage3d.cpp, smObj3d.cpp |
| `smMATRIX` | smObj3d.cpp (TM, Tm, TmInvert), smRend3d.cpp (mCamera), smmatrix.cpp |
| `smEMATRIX` | smgeosub.cpp (camera trace), smRend3d.cpp (OpenCameraPosi) |
| `smFMATRIX` | smObj3d.cpp (TmResult, TmPrevRot), smmatrix.cpp |
| `smDMATRIX` | smmatrix.cpp (precision intermediate), smRead3d.cpp (ASE load) |
| `smVERTEX` / `smFACE` | smObj3d.cpp, smRend3d.cpp (AddObjectVertex/Face) |
| `smSTAGE_VERTEX` / `smSTAGE_FACE` | smStage3d.cpp, smRend3d.cpp (AddStageVertex/Face) |
| `smRENDVERTEX` / `smRENDFACE` | smRend3d.cpp (entire pipeline), smStage3d.cpp |
| `smRENDMATRIAL` | smRend3d.cpp (material bucketing and draw order) |
| `smMATERIAL` | smTexture.cpp/h, smRend3d.cpp (SetD3DRendState), smRead3d.cpp |
| `smTEXTUREHANDLE` | smTexture.cpp/h, smRend3d.cpp, smObj3d.cpp |
| `SMMAT_BLEND_*` | smTexture.cpp (CreateTextureMaterial), smRend3d.cpp (SetD3DRendState) |
| `smTEXSTATE_FS_*` | smRead3d.cpp (ASE parser), smRend3d.cpp (UV form state) |
| `sMATS_SCRIPT_*` | smRead3d.cpp (parser), smStage3d.cpp (culling, wind), smRend3d.cpp |
| `MAX_TEXTURE` | smTexture.h (smTEXTURE::Texture array) |
| `MATRIAL_MAX` | smTexture.h (smMATERIAL_GROUP), smRend3d.cpp (RendMatrial) |
| `RENDER_FACE_MAX` / `RENDER_VERTEX_MAX` | smRend3d.cpp (CreateRenderBuff) |
| `ANGLE_*` | smmatrix.cpp, smgeosub.cpp, smStage3d.cpp, smObj3d.cpp |
| `DEFAULT_CONTRAST` / `DEFAULT_BRIGHT` | smRend3d.cpp (AddObjectVertex lighting) |
| `smLIGHT3D` | smStage3d.h/cpp (light array), smObj3d.cpp (vertex light) |
| `smRENDLIGHT` | smRend3d.cpp/h (dynamic light management) |
| `POINT3D` | all subsystems (position, angle, camera) |
| `smTM_ROT/POS/SCALE` | smObj3d.cpp/h (keyframe arrays), smRead3d.cpp (ASE load) |
| `smCONFIG` | top-level game code (not directly in smLib3d internals) |
| `smMOTIONINFO` / `smMODELINFO` | game client model manager |
| `eCAMERA_TRACE` | smgeosub.cpp (MakeTraceMatrix), camera controller |

---

## Cross-References

- [smlib3d-overview.md](smlib3d-overview.md) — high-level engine architecture and pipeline
- [smd-smb-format.md](smd-smb-format.md) — binary file format; how these types are serialized and reloaded
- `smmatrix.cpp` (removed; now `src/core/GameMath.cpp`) — full implementations of every matrix operation on these types
- `smSin.h` (removed; now `src/core/AngleTables.h`) — angle constants and table declarations
- `smrend3d.h` (removed; now `src/render/scene/ProjectedGeometry.h`) — `smRENDER3D` class that owns the pipeline buffers
- `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`) — `smTEXTURE`/`smMATERIAL_GROUP` classes that manage these types
- `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) — `smOBJ3D`/`smPAT3D` that aggregate the geometry types
- `smStage3d.h` (removed; now `src/game/world/Stage.h`) — `smSTAGE3D` that uses the stage vertex/face types
