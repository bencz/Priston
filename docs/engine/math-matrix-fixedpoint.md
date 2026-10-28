# smLib3d — Math, Matrices & Fixed-Point Reference

## Purpose

The game arithmetic described here is owned by `src/core/GameUnits.h`,
`GameMath.h/.cpp` and `AngleTables.h/.cpp`, compiled into `PristonEngineCore`.
The function names, matrix ordering, fixed-point rounding and lookup-table
initialization contract remain unchanged. Historical `smType.h`, `smmatrix`,
`smGeosub` and `smSin` references below identify the origin of these algorithms.
`GetMoveLocation`, angle/distance helpers (including `GetRadian`), `PointInTri` and `MakeTraceMatrix`
share the existing GameMath translation unit. `eCAMERA_TRACE` is a GameUnits
record, with fixed source/target coordinates, a Q15 camera matrix and integer
angles. `GeoResult_X/Y/Z` remain process-local shared scratch: callers must consume
them before another geometry operation overwrites them; these APIs are not
independent per-thread evaluators. No asset-library or graphics dependency is
required for these gameplay calculations.
The portable asset library instead uses `smLib3d::Matrix` (column-major doubles);
the two representations must not be reinterpreted as one another.

The fixed matrix kernels preserve 32-bit product wrap and a shift of each
product before summation, including the optional SSE4.1 implementation. This is
not a general wide-intermediate world-transform API. `GetMoveLocation` likewise
rotates relative Q8 displacements with the original 32-bit products; callers
add the world origin separately. `WorldToFixed(double)` is the explicit native
world-to-Q8 boundary: it multiplies by 256, rejects non-finite/out-of-int32-range
results with `std::out_of_range`, and otherwise truncates toward zero. It does
not change the legacy matrix rounding or singular-inverse behavior described
by the original algorithms.

`PRISTON_ENABLE_X86_SIMD=OFF` excludes the explicit x86 kernels in
`GameMath.cpp`, including the x64 SSE float conversions and matrix product.
With the option enabled, fixed products dispatch to SSE4.1 only when the shared
CPU detector reports support; x64 provides the baseline SSE/SSE2 operations.
The detector continues to report hardware capabilities when kernels are disabled;
its preferred-backend string is not evidence that a particular function used SIMD.
The scalar configuration does not prohibit compiler auto-vectorization or the
architecture's scalar floating-point instructions. ARM uses the scalar GameMath
implementations; detecting NEON support does not imply a NEON matrix kernel exists.

The detailed legacy algorithms below describe the fixed game-math contracts,
not a universal numeric representation for the current renderer. World game
positions use Q8 (`fONE = 256`); rotation matrices and camera transforms use
their explicitly declared fractional-bit counts. `ProjectedGeometry` combines
fixed camera coordinates with floating-point projection/UV interpolation and
double-precision clipping calculations. Native model animation and skinning
use the asset library's double-precision math at runtime; backend vertex and
shader inputs use floats. Conversions between these domains belong at their
existing game, asset and rendering boundaries. A change to one domain must not
silently change rounding, overflow or authored lighting semantics in another.

Cross-links: [engine/software-render-pipeline.md](software-render-pipeline.md),
[engine/geometry-models-and-skinning.md](smd-smb-format.md),
[engine/core-types-smtype.md](smd-smb-format.md) (section "Core Types").

---

## Key Files

| Path | Role |
|------|------|
| `smType.h` (removed; now `src/core/GameUnits.h`) (688 lines) | All fixed-point constants, every struct (POINT3D, smMATRIX, smEMATRIX, smDMATRIX, smFMATRIX, smVERTEX, smTM_ROT, smTM_POS, smTM_SCALE, smRENDVERTEX, smRENDFACE, smSTAGE_VERTEX, smSTAGE_FACE, and more). The single authoritative definition file. |
| `smmatrix.cpp` (removed; now `src/core/GameMath.cpp`) (977 lines) | All matrix and quaternion functions for every precision tier. |
| `smmatrix.h` (removed; now `src/core/GameMath.h`) (104 lines) | Forward declarations for every function in smmatrix.cpp; also defines `g_PI` as a global `const FLOAT`. |
| `smSin.h` (removed; now `src/core/AngleTables.h`) (49 lines) | Angle unit constants, declarations for the three lookup-table pointer families (`GetSin/GetCos`, `sdGetSin/sdGetCos`, `dbGetSin/dbGetCos`) and helper functions. |
| `smSin.cpp` (removed; now `src/core/AngleTables.cpp`) (67 lines) | Allocates and populates all three lookup-table arrays; `initSinCos()` must be called once at engine startup. |
| `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`) (4636 lines) | Consumes all math types; camera-transform inner loops (FLOATS_EM shift), perspective divide, vertex lighting with `pLight`. |
| `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (3047 lines) | Animation interpolation (GetRotFrame, GetPosFrame, GetScaleFrame), TM reforming, skinning inverse-bind application, normal computation — all use smMATRIX/smFMATRIX arithmetic. |
| `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) (3332 lines) | ASE parser populates TmRot/TmPos/TmScale arrays; accumulates incremental quaternion rotations with smDMatrixMult+smDQuaternionFromAxis; converts to smFMATRIX via smFMatrixFromDMatrix. |

---

## Fixed-Point Representation

### Primary Format: `fONE = 256`, `FLOATNS = 8`

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
#define fONE    256
#define FLOATNS 8
#define FLOATDS 8
```

An integer coordinate or matrix element stored in this format represents the
real value `(stored_int / 256.0)`. One "world unit" equals 256 integer units.
Example: a vertex at world position 1.0 is stored as 256; at 0.5 as 128.

A commented-out alternative that was once active used `fONE=512, FLOATNS=9`
(smType.h:14-16). The current build uses the 256-scale variant throughout.

**FLOATDS (= 8)** is used identically to FLOATNS but specifically for
right-shifting lookup-table sin/cos values: `GetCos[rads] >> FLOATDS` converts
from the Q16.0 table format (integers in range −65536..+65536) down to the Q8.8
matrix element range (−256..+256). The identity element `fONE` appears on the
diagonal of an identity matrix as the value 256.

**Conversion macros (implicit, not defined as macros):**
- Float → fixed: `(int)(fval * fONE)` — used throughout smRead3d when loading
  ASE vertex coordinates and TM rows.
- Fixed → float: `(float)ival / fONE` — used in DxProjectionWork and in
  GetPosFrame interpolation output.
- Product of two Q8.8 values: `(a * b) >> FLOATNS` — used in every matrix
  multiply inner loop.

### Extended Camera Format: `wfONE = 32768`, `wFLOATS = 15`

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
#define wfONE       32768
#define wFLOATS     15
#define wSHIFT_FLOAT  (wFLOATS - FLOATNS)   // = 7
```

`smEMATRIX` uses a 15-bit fractional part (Q1.15 per element, scale = 32768).
This gives higher rotation precision for the camera matrix, where accumulated
rounding errors in the 8-bit variant were too visible. The camera matrix is
built with `smEMatrix*` functions and then shifted down to Q8.8 precision
before use in the hot transform path (see Camera Transform section below).

`wSHIFT_FLOAT = 7` is the shift needed to convert a camera-space coordinate
stored at the E-matrix scale down to the main fixed-point scale. In practice
the renderer applies a larger shift of 11 (`FLOATS_EM`, see below).

### Intermediate Camera Shift: `FLOATS_EM = FLOATNS + 3 = 11`

```c
// `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`)
#define FLOATS_EM  (FLOATNS + 3)
```

The camera matrix `mCamera` is declared as `smMATRIX` (Q8.8) in the renderer
but is populated by copying an `smEMATRIX` (Q15.0) and then right-shifting all
16 elements by 4 (smRend3d.cpp:509,528,795 — calls to `smMatrixShift(mCamera,4)`).
After the shift the matrix elements are in a hybrid Q11.0 scale. The vertex
transform then right-shifts each dot-product component by `FLOATS_EM = 11` to
recover camera-space coordinates in Q8.8.

Concretely, a vertex dot-product looks like:
```c
rx_64 = ((x_64 * mCamera._11) >> FLOATS_EM);   // smRend3d.cpp:1085
```
where `x_64` is a Q8.8 world-space coordinate, `mCamera._11` is a Q11.0 element
(after the shift-by-4 conversion), and the product is Q19.8 before the 11-bit
right-shift, yielding a Q8.8 camera-space result. `__int64` is mandatory here to
avoid overflow in the 32×32 product.

---

## Angle Unit System

### Lookup Table Size

```c
// `smSin.h` (removed; now `src/core/AngleTables.h`)
#define ANGLE_360  4096
```

All angles are expressed as integers in `[0, ANGLE_360)` where 4096 units
equal one full revolution. Named angle fractions:

| Constant | Value | Degrees |
|----------|-------|---------|
| `ANGLE_1` | `ANGLE_360 / 360 = 11` (integer, i.e. ≈11.37) | 1° |
| `ANGLE_45` | `ANGLE_360 / 8 = 512` | 45° |
| `ANGLE_90` | `ANGLE_360 / 4 = 1024` | 90° |
| `ANGLE_180` | `ANGLE_360 / 2 = 2048` | 180° |
| `ANGLE_270` | `ANGLE_180 + ANGLE_90 = 3072` | 270° |
| `ANGLE_MASK` | `ANGLE_360 - 1 = 4095` | Wrapping bitmask |
| `ANGCLIP` | `ANGLE_MASK` (re-alias in smObj3d.cpp:6) | Wrap mask |

**Degree → angle unit:** multiply degrees by `ANGLE_360 / 360.0 ≈ 11.378`.
A helper macro:
```c
// `smSin.h` (removed; now `src/core/AngleTables.h`)
#define smMULT_PIE  ((ANGLE_180 / PI) + 0.5)   // ≈ 652.5
```
Used for converting ASE UVW_ANGLE (in radians, multiplied by smMULT_PIE to
yield an angle-unit index) in smRead3d.cpp:1526.

**Radian conversion helpers:**
```c
// `smSin.cpp` (removed; now `src/core/AngleTables.cpp`)
int zRSin(double rad) { return zDSin((int)(rad * ANGLE_180 / PI)); }
int zRCos(double rad) { return zDCos((int)(rad * ANGLE_180 / PI)); }
```
These convert a radian angle to an angle-unit integer by multiplying by
`2048 / π ≈ 651.9`.

### Three Lookup Table Families

`initSinCos()` (smSin.cpp:45) populates three arrays of size 4097 (ANGLE_360+1)
at engine startup. The extra entry allows boundary-safe indexing at exactly 4096.

```c
// smSin.cpp:55-63
sinus[count]    = (int)(sin(ang) * 65536);     // Q16.0: range [-65536, +65536]
cosinus[count]  = (int)(cos(ang) * 65536);

wSinus[count]   = (int)(sin(ang) * 32768);     // Q15.0: range [-32768, +32768]
wCosinus[count] = (int)(cos(ang) * 32768);

dbSinus[count]  = sin(ang);                    // double, range [-1.0, +1.0]
dbCosinus[count] = cos(ang);
```

| Pointer pair | Scale | Used by |
|---|---|---|
| `GetSin / GetCos` (int[4097]) | ×65536 (Q16.0) | `smRotate{X,Y,Z}Matrix` after `>>FLOATDS` to produce Q8.8 elements; wind/water mesh distortion in smRend3d |
| `sdGetSin / sdGetCos` (int[4097]) | ×32768 (Q15.0) | `smERotate{X,Y,Z}Matrix` — values inserted directly without shift into smEMATRIX elements, which expect wfONE=32768 |
| `dbGetSin / dbGetCos` (double[4097]) | ×1.0 | `smDRotate{X,Y,Z}Matrix`, `smFRotate{X,Y,Z}Matrix` (cast to float), load-time double-precision paths |

**Access pattern for smMATRIX rotation:**
```c
// smmatrix.cpp:66-68 (smRotateXMatrix example)
cosine = GetCos[rads] >> FLOATDS;   // 65536-scale >> 8 = 256-scale (Q8.8)
sine   = GetSin[rads] >> FLOATDS;
```
Consequence: if `FLOATDS` differs from 8 (it currently equals 8, same as
FLOATNS) the rotation elements will be incorrectly scaled. The two defines are
identical by design and must stay equal.

---

## Matrix Types

The engine maintains four distinct matrix types, each with its own arithmetic
family. All are 4×4, row-major, stored as 16 `int` (or `double`/`float`)
fields named `_RC` where R = row, C = column (1-indexed).

### `smMATRIX` — Primary Fixed-Point Matrix (Q8.8)

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
struct smMATRIX {
    int _11, _12, _13, _14;
    int _21, _22, _23, _24;
    int _31, _32, _33, _34;
    int _41, _42, _43, _44;
};
```

Scale: `fONE = 256`. An identity matrix has diagonal elements = 256, off-diagonal = 0.

**Translation** is stored in row 4 (`_41, _42, _43`) in Q8.8 world units. It is
set by `smTranslateMatrix(m, x, y, z)` as `m._4n = n << FLOATNS` where n is a
pure integer world coordinate. When inversion outputs translation into `_41`
etc., it is already in Q8.8.

**Uses:** all model/object vertices (smVERTEX.x/y/z), Tm (bind-pose TM),
TmInvert (inverted TM), mLocal and mWorld (per-bone animated transform),
mCamera after shift-by-4.

### `smEMATRIX` — Extended-Precision Camera Matrix (Q15.0)

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)  (identical field layout to smMATRIX, different scale)
struct smEMATRIX {
    int _11, _12, _13, _14;
    int _21, _22, _23, _24;
    int _31, _32, _33, _34;
    int _41, _42, _43, _44;
};
```

Scale: `wfONE = 32768`. An identity matrix has diagonal = 32768. The E-family
functions use `wFLOATS = 15` for the product shift:
```c
// smmatrix.cpp:543
pM[4*j+i] += (pA[4*j+k] * pB[4*k+i]) >> wFLOATS;
```
Translation is set via `smETranslateMatrix(m, x, y, z)` as `m._4n = n << wSHIFT_FLOAT` where `wSHIFT_FLOAT = 7`, mapping an fONE-scale integer to wfONE scale.

**Uses:** camera rotation accumulation in `smRENDER3D::SetCameraPosi` and
`eCAMERA_TRACE::eRotMatrix` (`core/GameUnits.h`). Always downscaled to smMATRIX
before real-time transforms by calling `smMatrixShift(mCamera, 4)`.

### `smDMATRIX` — Double-Precision Matrix (IEEE 754)

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
struct smDMATRIX {
    double _11, _12, _13, _14;
    double _21, _22, _23, _24;
    double _31, _32, _33, _34;
    double _41, _42, _43, _44;
};
```

Scale: 1.0 (standard real-valued matrix). Identity diagonal = 1.0.

**Uses:** quaternion accumulation during ASE load (`dPrevMat` in
smRead3d.cpp:1613-1670). Each incremental rotation quaternion is converted with
`smDQuaternionFromAxis`, turned into a matrix with `smDMatrixFromQuaternion`,
and then left-multiplied into dPrevMat with `smDMatrixMult`. The result per
frame is converted to `smFMATRIX` via `smFMatrixFromDMatrix`.

### `smFMATRIX` — Single-Precision Floating-Point Matrix

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
struct smFMATRIX {
    float _11, _12, _13, _14;
    float _21, _22, _23, _24;
    float _31, _32, _33, _34;
    float _41, _42, _43, _44;
};
```

Scale: 1.0. Identity diagonal = 1.0f.

**Uses:** animation result storage (`smOBJ3D::TmResult`, `smOBJ3D::TmPrevRot[]`),
SLERP output, intermediate matrices in `TmAnimation`. The translation row
(`_41, _42, _43`) holds positions in raw world units (not scaled by fONE) as
floats. This is the highest-level animation currency; it feeds back into
smMATRIX via `smMatrixFromFMatrix` for the final bone/world transform.

---

## Important Structs with Complete Field Descriptions

### `POINT3D` (smType.h:143-145)
```c
struct POINT3D { int x, y, z; };
```
General-purpose 3D integer point. Scale depends on context:
- World coordinates: Q8.8 (scaled by fONE=256)
- Normal vector: Q8.8 or sometimes raw (see pLight below)
- Angle: angle units (ANGLE_360 = 4096 scale)

### `smVERTEX` (smType.h:184-187)
```c
struct smVERTEX {
    int x, y, z;     // Position in Q8.8 (world units × 256)
    int nx, ny, nz;  // Normal data — see "Normal Storage" section below
};
```
This is the source data for every mesh vertex. After `smOBJ3D::SetGNormals()`,
`nx/ny/nz` hold a **vertex-offset** normal: the per-vertex averaged surface
normal is computed, normalized to length 32767 range, and then **added to the
vertex position** (smObj3d.cpp:792-794):
```c
Vertex[cnt].nx += Vertex[cnt].x;
Vertex[cnt].ny += Vertex[cnt].y;
Vertex[cnt].nz += Vertex[cnt].z;
```
As a result `nx/ny/nz` are NOT unit normals; they are `position + normal_direction`.
The lighting code recovers the direction by subtracting the position:
```c
// smRend3d.cpp:1461-1464
x = sv->nx - sv->x;
y = sv->ny - sv->y;
z = sv->nz - sv->z;
gShade = ((x * pLight.x) + (y * pLight.y) + (z * pLight.z)) >> FLOATNS;
```
This is a significant implicit behavior: `smVERTEX::nx` is NOT a standalone
direction vector; it is always paired with the same vertex's position.

### `smRENDVERTEX` (smType.h:221-242)
```c
struct smRENDVERTEX {
    int   tx, ty, tz;     // Camera-space position, Q8.8
    DWORD ClipStatus;     // Bitfield: SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | etc.
    float xy[2];          // 2D screen coordinates (pixels, post-projection)
    float zb;             // Z-buffer value [0,1] (depth for hardware zbuffer)
    float rhw;            // Reciprocal homogeneous W (= 1/camera_z)
    int   nx, ny, nz;     // Camera-space transformed normal (optional, when OBJ_HEAD_TYPE_NEW_NORMAL set)
    short sLight[4];      // Per-vertex diffuse light level: [B,G,R,A] (0-255+ range short)
    BYTE  bCol[4];        // Final vertex color [B,G,R,A] (BYTE, 0-255)
    BYTE  bSpe[4];        // Final vertex specular [B,G,R,A] (BYTE, 0-255)
    void *lpSourceVertex; // Back-pointer to source smSTAGE_VERTEX or smVERTEX
};
```
`sLight` is short (not BYTE) to accumulate multiple dynamic lights without
clamping until `SetRendColor` copies them into `bCol`/`bSpe`. Array indices
use the `SMC_A=3, SMC_R=2, SMC_G=1, SMC_B=0` constants (smType.h:59-62),
making index 0 blue and index 2 red — a reversed BGRA order.

### `smTM_ROT` (smType.h:197-200)
```c
struct smTM_ROT {
    int   frame;    // Frame number (in ASE ticks; 1 frame = SCENE_TICKSPERFRAME = 160 ticks)
    float x, y, z, w;  // Quaternion components (unit quaternion, converted from axis-angle)
};
```
Stored after `smQuaternionFromAxis` converts the ASE `*TM_ROTAXIS / *TM_ROTANGLE`
data. `w` is the **delta** rotation at this keyframe relative to the previous
frame, stored as a unit quaternion component.

### `smDTM_ROT` (smType.h:201-204)
```c
struct smDTM_ROT {
    int    frame;
    double x, y, z, w;  // Double-precision quaternion for accumulation
};
```
High-precision counterpart, accumulated in smRead3d and then converted down
to `smTM_ROT` float precision for runtime storage.

### `smTM_POS` (smType.h:208-211)
```c
struct smTM_POS {
    int   frame;
    float x, y, z;   // World position in raw world-units (NOT multiplied by fONE)
};
```
Parsed from `*CONTROL_POS_SAMPLE` / `*CONTROL_TCB_POS_KEY` /
`*CONTROL_BEZIER_POS_KEY` in smRead3d. Interpolated by `GetPosFrame` which
writes directly into `smFMATRIX._41/_42/_43` as float world units.

### `smTM_SCALE` (smType.h:214-217)
```c
struct smTM_SCALE {
    int frame;
    int x, y, z;    // Scale factor in Q8.8 (fONE = 256 = 1.0 scale)
};
```
Interpolation uses a fixed-point 8-bit fractional alpha (alpha = `sh<<8 / ch`,
see smObj3d.cpp:1243) rather than floating-point.

---

## Matrix Functions

### `smMATRIX` family (Q8.8, fONE=256)

#### `smZeroMatrix(smMATRIX &m)` — smmatrix.cpp:4
Zeros all 16 elements via `ZeroMemory`.

#### `smIdentityMatrix(smMATRIX &m)` — smmatrix.cpp:12
Sets diagonal to `fONE = 256`, off-diagonal to 0.

#### `smMatrixMult(smMATRIX &m, smMATRIX &a, smMATRIX &b)` — smmatrix.cpp:21
Computes `m = a * b` (standard column-major convention for 3D). Inner loop:
```c
pM[4*j+i] += (pA[4*j+k] * pB[4*k+i]) >> FLOATNS;
```
Column `i`, row `j`, summed over `k`. The `>> FLOATNS` renormalizes after each
multiply to keep result in Q8.8. Result is safe against 32-bit overflow for
reasonable matrices because individual elements are bounded by
`fONE * fONE = 65536` before shift. Note: accumulates into a temporary `int
pM[16]` then copies, so `m` may alias `a` or `b`.

#### `smMatrixMult2(smMATRIX &m, smMATRIX &a, smMATRIX &b)` — smmatrix.cpp:41
Same computation as `smMatrixMult` but with transposed indexing:
```c
pM[4*i+j] += (pA[4*k+j] * pB[4*i+k]) >> FLOATNS;
```
This transposes the layout: effectively computes row-major `m^T = a^T * b^T`.
Usage in the engine is limited. **Do not confuse with the default multiply.**

#### `smRotateXMatrix(smMATRIX &m, int rads)` — smmatrix.cpp:62
Sets the X-rotation subblock of `m`. Does NOT zero the rest of m first —
callers must call `smIdentityMatrix(m)` before calling this:
```c
cosine = GetCos[rads] >> FLOATDS;
sine   = GetSin[rads] >> FLOATDS;
m._22 = cosine;  m._23 = sine;
m._32 = -sine;   m._33 = cosine;
```
Rotation convention is **right-hand** around X: positive angle rotates Y toward Z.

#### `smRotateYMatrix(smMATRIX &m, int rads)` — smmatrix.cpp:76
```c
m._11 = cosine;  m._13 = -sine;
m._31 = sine;    m._33 = cosine;
```

#### `smRotateZMatrix(smMATRIX &m, int rads)` — smmatrix.cpp:91
```c
m._11 = cosine;  m._12 = sine;
m._21 = -sine;   m._22 = cosine;
```

#### `smTranslateMatrix(smMATRIX &m, int x, int y, int z)` — smmatrix.cpp:107
```c
m._41 = x << FLOATNS;   // x is a bare integer world coordinate
m._42 = y << FLOATNS;
m._43 = z << FLOATNS;
```
Translates by left-shifting integer coordinates to Q8.8.

#### `smMatrixShift(smMATRIX &m, int shift)` — smmatrix.cpp:117
Right-shifts every element by `shift`. Used after copying an smEMATRIX into
an smMATRIX to scale from Q15.0 to Q11.0 (with shift=4), see smRend3d.cpp:509.

#### `smMatrixInvert(smMATRIX &q, smMATRIX &a)` — smmatrix.cpp:140
Computes `q = inverse(a)`. Requires the fourth column to be `[0,0,0,fONE]`
(checked at smmatrix.cpp:143-146; returns FALSE if not). The determinant is
computed with two-level fixed-point arithmetic:

```c
int fDetInv = ((a._11 * ((a._22*a._33 - a._23*a._32) >> FLOATNS)) -
               (a._12 * ((a._21*a._33 - a._23*a._31) >> FLOATNS)) +
               (a._13 * ((a._21*a._32 - a._22*a._31) >> FLOATNS))) >> FLOATNS;
if (fDetInv)
    fDetInv = (fONE << FLOATNS) / fDetInv;   // reciprocal, scaled by fONE^2 / fDetInv
```

Each cofactor product `(a._ij * a._kl)` is in Q16.0; after `>>FLOATNS` it
is in Q8.0; the top-level determinant is then `>>FLOATNS` again, yielding Q8.0.
The final `(fONE<<FLOATNS) / fDetInv = 65536 / det_Q8` gives the reciprocal
in Q16. Adjugate elements are computed similarly.

**Critical behavior:** if the determinant is 0, `fDetInv` is set to 0 rather
than causing a divide-by-zero, and the function returns TRUE (not FALSE). The
caller (smOBJ3D::ReformTM, smOBJ3D::ReformPhysique) does not check the return
value, so a singular matrix produces a zero inverse silently. All vertex
coordinates become zero after the transform.

The translation part of the inverse is:
```c
q._41 = -((a._41*q._11 + a._42*q._21 + a._43*q._31) >> FLOATNS);
```
This correctly derives the inverse translation as `-(R^{-1} * t)`.

#### `smMatrixFromQuaternion(smMATRIX &mat, float x, float y, float z, float w)` — smmatrix.cpp:190
Converts a unit quaternion (x,y,z,w) to smMATRIX. The products `x*x`, `x*y`
etc. are computed as float then multiplied by `fONE`:
```c
int xx = (int)(x*x*fONE);
...
mat._11 = fONE - 2*(yy + zz);
mat._12 = 2*(xy - wz);
```
Translation row is zeroed; `mat._44 = fONE`. The rotation formula is standard
quaternion-to-rotation-matrix (see smmatrix.cpp:196-210).

**The formula encodes a Q8.8 rotation matrix directly:** because `x,y,z,w`
are unit-length floats (sum of squares = 1), the terms `2*(yy+zz)` are in
`[0, 2*fONE]`, and `fONE - 2*(yy+zz)` is in `[-fONE, +fONE]`, which is
exactly the valid range for a Q8.8 rotation matrix element.

#### `smQuaternionMult(int &Qx, ...)` — smmatrix.cpp:217
Multiplies two quaternions in Q8.8 fixed-point:
```c
int Dx = (Bw*Ax + Bx*Aw + By*Az + Bz*Ay) >> FLOATNS;
```
All four components shifted by FLOATNS after accumulation. Called at load time
to compose incremental delta quaternions (UNVERIFIED: actual call sites use the
`smDQuaternionFromAxis + smDMatrixMult` path instead, not this function directly).

#### `smQuaternionFromAxis(float &x, float &y, float &z, float &w)` — smmatrix.cpp:233
Converts an axis-angle to a unit quaternion. Input: `x,y,z` = axis, `w` = angle
in radians (as stored in `*TM_ROTANGLE`). Output overwrites all four:
```c
double fHalfAngle = w / 2;
double sn = sin(fHalfAngle);
x = (float)(sn * x); y = (float)(sn * y); z = (float)(sn * z);
w = (float)(cos(fHalfAngle));
```
Uses `double` internally. Called for every `smTM_ROT` entry after ASE parsing
(smRead3d.cpp:1673-1675). The float version `smDQuaternionFromAxis` is also
provided for double-precision accumulation.

#### `smMatrixFromDMatrix(smMATRIX &m, smDMATRIX &d)` — smmatrix.cpp:334
Converts double matrix to int by `(int)(d._ij * fONE)`.

#### `smMatrixFromFMatrix(smMATRIX &m, smFMATRIX &d)` — smmatrix.cpp:840
Converts float matrix to int: `(int)(d._ij * fONE)`.

#### `smFMatrixFromMatrix(smFMATRIX &m, smMATRIX &d)` — smmatrix.cpp:863
Reverse: `d._ij / fONE` → float.

---

### `smEMATRIX` family (Q15.0, wfONE=32768)

Parallel set of functions. Notable differences from smMATRIX family:

- `smEIdentityMatrix`: diagonal = `wfONE = 32768`
- `smERotate{X,Y,Z}Matrix`: uses `sdGetSin/sdGetCos` (Q15 table) directly
  without any shift — values are already in `wfONE` scale:
  ```c
  cosine = sdGetCos[rads];   // directly a Q15.0 value
  sine   = sdGetSin[rads];
  ```
- `smETranslateMatrix`: `m._41 = x << wSHIFT_FLOAT` where `wSHIFT_FLOAT=7`
  (converts a Q8.8 coordinate to Q15.0)
- `smEMatrixMult`: `>>wFLOATS` (=15) in the inner loop
- `smEMatrixInvert` (smmatrix.cpp:942): uses `(wfONE<<wFLOATS) / det`
  without the guarded zero-check of `smMatrixInvert` — **will divide by zero
  if the matrix is singular**. In practice only called on non-singular camera
  rotation matrices.

---

### `smDMATRIX` family (double, scale=1.0)

- `smDMatrixMult`: standard floating-point `pM[4*j+i] += pA[4*j+k] * pB[4*k+i]`
  (no shift)
- `smDRotate{X,Y,Z}Matrix`: uses `dbGetSin/dbGetCos` directly
- `smDMatrixFromQuaternion(smDMATRIX &mat, double x, y, z, w)`: identical to the
  float version but using all-double arithmetic (smmatrix.cpp:446). Used during
  ASE load for `TmPrevRot` accumulation.
- `smDQuaternionFromMatrix(FLOAT &x,y,z,w, smDMATRIX &mat)`: extracts quaternion
  from a double matrix and then immediately overwrites the matrix with the
  back-converted rotation (smmatrix.cpp:473-508). Used infrequently; the
  "else" branch (negative trace) is **empty** (no implementation), so the
  function will produce garbage quaternion components for rotations near 180°.

---

### `smFMATRIX` family (float, scale=1.0)

- `smFMatrixMult`: identical to smDMatrixMult but using `float`
- `smFMatrixInvert(smFMATRIX &q, smFMATRIX &a)` (smmatrix.cpp:668, returns
  `HRESULT`): floating-point inverse, same algorithm as smMatrixInvert but
  using `float` division
- `smFRotate{X,Y,Z}Matrix`: uses `(float)dbGetSin[rads]` — casts from double
  lookup table
- `smFMatrixFromDMatrix(smFMATRIX &m, smDMATRIX &d)` (smmatrix.cpp:890):
  simple cast, no scale conversion
- `smFMatrixFromQuaternion(smFMATRIX &mat, float x,y,z,w)`: rotation matrix from
  quaternion with float arithmetic, sets `mat._44 = 1.0f` (smmatrix.cpp:776)
- `smFQuaternionFromMatrix`: like `smDQuaternionFromMatrix`, the negative-trace
  branch is **empty** (smmatrix.cpp:815-818)

---

### D3D Projection Matrix

```c
// smmatrix.cpp:917
HRESULT D3D_SetProjectionMatrix(D3DMATRIX &mat, float fFOV, float fAspect,
                                 float fNearPlane, float fFarPlane)
```
Standard D3D perspective projection, column 4 = `[0, 0, Q, 1]^T`:
- `w = fAspect * cos(fFOV/2) / sin(fFOV/2)`
- `h = cos(fFOV/2) / sin(fFOV/2)`
- `Q = farPlane / (farPlane - nearPlane)`
- `mat._43 = -Q * nearPlane`

Used when the renderer switches to hardware Direct3D mode. Not used in the
software-transform path (which builds its own projection in `DxProjectionWork`,
smRend3d.cpp:182).

---

## Quaternion SLERP

```c
// smmatrix.cpp:284
VOID D3DMath_QuaternionSlerp(FLOAT &Qx, FLOAT &Qy, FLOAT &Qz, FLOAT &Qw,
                              FLOAT Ax, FLOAT Ay, FLOAT Az, FLOAT Aw,
                              FLOAT Bx, FLOAT By, FLOAT Bz, FLOAT Bw,
                              FLOAT fAlpha)
```

Called at runtime from `smOBJ3D::GetRotFrame` (smObj3d.cpp:1178) to
interpolate between two consecutive keyframe quaternions. The function implements:

1. Compute `fCosTheta = dot(A, B)`.
2. If `fCosTheta < 0`, flip quaternion A (negate all components) and negate
   `fCosTheta` to choose the shorter arc.
3. If `1 - fCosTheta < 0.05` (quaternions nearly equal), use linear
   interpolation: `fScale1 = 1 - alpha`, `fScale2 = alpha`.
4. Otherwise use spherical linear interpolation: `fScale1 = sin(theta*(1-alpha)) / sin(theta)`.
5. If `fCosTheta + 1 < 0.05` (nearly antipodal, angle ≈ 180°), construct an
   arbitrary perpendicular quaternion for B and use `sin(pi*(0.5 - alpha))`
   scaling.

**Known bug in the flip code (smmatrix.cpp:296-297):**
```c
Ax = -Ax; Ay = -Ay; Ax = -Az; Aw = -Aw;
```
The third line assigns to `Ax` again instead of `Az`. This means `Ay` and `Az`
are incorrectly negated/aliased. For rotations requiring the flip path (angle
between quaternions > 90°), the SLERP will produce incorrect interpolation.
Bug is in the original code, verified at smmatrix.cpp:296.

In `GetRotFrame`, SLERP is always called with the **A** quaternion as all zeros
`(0,0,0,0)` and B as the delta quaternion at the next keyframe
(smObj3d.cpp:1178). This effectively calls `slerp(zero, B, alpha)`, which
gives `B * alpha` approximately — the per-frame delta rotation scaled by the
fractional position within the keyframe interval. The resulting quaternion is
then converted to smFMATRIX and composed with the accumulated previous-frame
matrix `PrevRot[cnt]`.

---

## Camera Transform Pipeline

### Step 1: Build E-Matrix (Q15)

In `smRENDER3D::SetCameraPosi(x, y, z, angX, angY, angZ)` (smRend3d.cpp:480):
```c
smEIdentityMatrix(rX); smEIdentityMatrix(rY); smEIdentityMatrix(rZ);
smERotateXMatrix(rX, GetRadian(-angX));
smERotateYMatrix(rY, GetRadian(-angY));
smERotateZMatrix(rZ, GetRadian(-angZ));
smEMatrixMult(tm1, rY, rX);
smEMatrixMult((smEMATRIX &)mCamera, tm1, rZ);
smMatrixShift(mCamera, 4);   // converts Q15 → Q11
```
Camera angles are negated before building the matrix (to invert the camera
rotation). Rotation order is Y then X then Z.

### Step 2: Vertex Transform (Q11 × Q8.8 → Q8.8)

For every visible vertex (smRend3d.cpp:1085-1096 for objects; line 1041-1095
for stage):
```c
rx_64  = ((x_64 * mCamera._11) >> FLOATS_EM);    // FLOATS_EM = 11
rx_64 += ((y_64 * mCamera._21) >> FLOATS_EM);
rx_64 += ((z_64 * mCamera._31) >> FLOATS_EM);
// ... ry_64, rz_64 similarly for y and z columns
```
Input `x_64` is Q8.8 (world minus camera position). `mCamera._11` is Q11.0
after the shift-by-4. Product is Q19.8; right-shift by 11 yields Q8.8
camera-space coordinate. `__int64` avoids the 32-bit overflow that would occur
at large world coordinates.

### Step 3: Perspective Projection

The renderer has two paths:

**Old software path** (still used in stage/object clipping and `xform2d`):
```c
x2d = MidX + ((X * viewdistZ) / Z);
y2d = MidY - ((Y * viewdistZ) / Z);
```
`viewdistZ` is an integer scaling factor. `X`, `Y`, `Z` are camera-space Q8.8
values (smObj3d.cpp:354-356). Result is in pixels.

**DxProjectionWork path** (smRend3d.cpp:182): used when the renderer submits
to Direct3D hardware:
```c
fx = float(lpRendVer->tx) / fONE;    // camera-space float
fx_p = s_DxProjection_w * fx;         // perspective-scale x
lpRendVer->xy[0] = (1.0f + fx_p/fz) * s_CenterX;
lpRendVer->zb    = fz_p / fz;         // normalized depth
lpRendVer->rhw   = 1.0f / fz;
```
where `s_DxProjection_w` and `s_DxProjection_h` derive from `1/tan(fFOV/2)`.

---

## Vertex Lighting

### Static Directional Light `pLight`

```c
// smRend3d.cpp:29
static POINT3D pLight = { fONE/4, fONE/2, -fONE };
// = { 64, 128, -256 } in Q8.8
// ≈ direction (0.25, 0.5, -1.0) — normalized to unit length externally
```

A single static directional light, module-static, non-configurable at runtime
(the vector cannot be changed without recompiling). Applied to every object
vertex in `AddObjectVertex` (smRend3d.cpp:1459-1481).

**Legacy normal path** (when `OBJ_HEAD_TYPE_NEW_NORMAL` is NOT set in `Head`):
```c
gShade = ((sv->nx * pLight.x) + (sv->ny * pLight.y) + (sv->nz * pLight.z))
          >> FLOATNS;
gShade /= (DEFAULT_CONTRAST + 64);    // = 364
gShade += (DEFAULT_BRIGHT + 48);      // = 208
r = g = b = gShade;
```
`DEFAULT_CONTRAST = 300`, `DEFAULT_BRIGHT = 160` (smType.h:40-41).
`sv->nx/ny/nz` here are the raw normals from the file (not the offset-normal
encoding), scaled to ≈32767 range. The dot product divided by 364 clips to
roughly ±90, then the +208 bias keeps most surfaces in the 120–295 range
(stored into `sLight` as short, later clamped to [0,255] in `SetRendColor`).

**New-normal path** (when `OBJ_HEAD_TYPE_NEW_NORMAL` is set):
```c
x = sv->nx - sv->x;   // recover direction from offset-normal encoding
y = sv->ny - sv->y;
z = sv->nz - sv->z;
gShade = ((x * pLight.x) + (y * pLight.y) + (z * pLight.z)) >> FLOATNS;
gShade = abs(gShade);
gShade = gShade / 140;                  // contrast divisor
r = g = b = DEFAULT_BRIGHT - 50;        // = 110 base
r += gShade;
g += (int)(gShade * 0.93f);            // slight blue-green tint reduction
b += (int)(gShade * 0.84f);
```
The `abs()` makes this a two-sided light (both faces of a surface receive the
same shading level). The color channels are slightly desaturated differently —
red gets 100% of gShade, green 93%, blue 84% — giving highlights a warm tint.

Stage vertices do not have the new-normal path; they copy their `sDef_Color`
directly (precomputed by the stage lighting pass, smRend3d.cpp:1156-1160).

---

## Animation Interpolation

### Rotation Keyframes: Incremental Quaternion Accumulation

During ASE load (smRead3d.cpp:1638-1678), the `*CONTROL_ROT_SAMPLE` keyframes
store **incremental** delta rotations (each frame relative to the previous),
not absolute rotations. They are accumulated into absolute matrices:

```c
smDIdentityMatrix(dPrevMat);
for (cnt = 0; cnt < TmRotCnt; cnt++) {
    smDQuaternionFromAxis(tRot.x, tRot.y, tRot.z, tRot.w);  // axis-angle → quat
    smDMatrixFromQuaternion(dtmat, tRot.x, tRot.y, tRot.z, tRot.w);
    smDMatrixMult(dPrevMat, dPrevMat, dtmat);  // accumulate: left-multiply
    smFMatrixFromDMatrix(obj->TmPrevRot[cnt], dPrevMat);  // save accumulated mat
}
```

`TmPrevRot[cnt]` thus holds the absolute rotation (as a float matrix) up to
and including frame `cnt`. At runtime, `GetRotFrame` calls SLERP between the
zero quaternion and the **delta** quaternion of the next keyframe, multiplies
the result by `TmPrevRot[cnt]` to get the final interpolated rotation matrix.

### Position Keyframes: Linear Interpolation

```c
// smObj3d.cpp:1215-1219
alpha = float(sh) / float(ch);   // fractional position within interval
x = tmPos[cnt].x + (tmPos[cnt+1].x - tmPos[cnt].x) * alpha;
y = tmPos[cnt].y + (tmPos[cnt+1].y - tmPos[cnt].y) * alpha;
z = tmPos[cnt].z + (tmPos[cnt+1].z - tmPos[cnt].z) * alpha;
```
Pure linear float interpolation. Position values are in raw world units (not
scaled by fONE) as stored in `smTM_POS.x/y/z`.

### Scale Keyframes: Fixed-Point Linear Interpolation

```c
// smObj3d.cpp:1243-1247
alpha = (sh << 8) / ch;    // 8-bit fractional alpha, range [0,255]
x = tmScale[cnt].x + (((tmScale[cnt+1].x - tmScale[cnt].x) * alpha) >> 8);
```
Scale values are Q8.8 (fONE=256 = 1.0×). Alpha uses integer arithmetic with
8-bit fraction to avoid float overhead. Precision is 1/256 of the scale range
per frame interval.

### Animation Composition (TmAnimation)

The full animation transform for a bone (smObj3d.cpp:1402-1631):

1. Start with identity `smFMATRIX qmat`
2. `GetRotFrame` → write rotation into `qmat` 3×3 block via SLERP
3. `GetScaleFrame` → write diagonal scale into temporary smMATRIX, convert to
   smFMATRIX, multiply `qmat = qmat * scaleMat`
4. `GetPosFrame` → write `qmat._41/_42/_43` directly as float world positions
5. If this bone has a parent: `TmResult = qmat * pParent->TmResult`
6. If local rotation override (ax,ay,az angles passed in): build smMATRIX local
   rotation, then `mWorld = TmResult_as_smMATRIX * mLocal`

Step 5 propagates parent transforms down the hierarchy. Bones without animation
data fall back to `Tm * pParent->TmInvert` (the rest-pose relative transform),
smObj3d.cpp:1565-1566.

---

## Skinning: Inverse Bind-Pose

When a mesh object has physique (skin) assignment, `smOBJ3D::ReformPhysique`
(smObj3d.cpp:1009) applies the inverse of each assigned bone's bind-pose TM to
put the mesh vertices into bone-local space:

```c
for (cnt = 0; cnt < nVertex; cnt++) {
    pBone = Physique[cnt];    // pointer to controlling bone
    smMatrixInvert(q, pBone->Tm);
    x = Vertex[cnt].x * q._11 + Vertex[cnt].y * q._21 + Vertex[cnt].z * q._31;
    // ...
    Vertex[cnt].x = (x >> FLOATNS) + q._41;
}
```

After this, vertices are in the coordinate space of their controlling bone
(as if the bone were at the origin in bind pose). At render time, `WorldForm`
multiplies each vertex by the bone's current animated `mWorld` matrix to
produce the world-space position for rendering. The fixed-point matrix multiply
uses `>> FLOATNS` per component.

---

## Normal Computation: `SetGNormals`

`smOBJ3D::SetGNormals()` (smObj3d.cpp:739) computes per-vertex smooth normals.

1. Compute face normal using cross product in float arithmetic (smobj3d.cpp:763-765):
   ```c
   i = (p2->y - p1->y)*(p3->z - p1->z) - (p2->z - p1->z)*(p3->y - p1->y);
   j = (p2->z - p1->z)*(p3->x - p1->x) - (p2->x - p1->x)*(p3->z - p1->z);
   k = (p2->x - p1->x)*(p3->y - p1->y) - (p2->y - p1->y)*(p3->x - p1->x);
   ```
   Inputs (p1/p2/p3 as smVERTEX) are in Q8.8; the cross products are
   therefore in Q16.0. The sign is correct; magnitude is proportional to
   face area.

2. Normalize to length 32767 and cast back to int:
   ```c
   d = sqrt(i*i + j*j + k*k);
   i = i / d * 32767;
   ```

3. Accumulate per vertex, average by dividing by face count.

4. **Apply offset encoding**: add vertex position to the averaged normal:
   ```c
   Vertex[cnt].nx += Vertex[cnt].x;
   Vertex[cnt].ny += Vertex[cnt].y;
   Vertex[cnt].nz += Vertex[cnt].z;
   ```
   This means `smVERTEX::nx = position.x + normal.x` — the normal direction
   is recoverable only as `(nx - x, ny - y, nz - z)`. This encoding has the
   consequence that mesh vertices at the origin (`x=y=z=0`) have `nx == normal.x`
   (correct), while vertices far from the origin have normals with the base
   position baked in. If a vertex is at (256, 0, 0) = (1.0, 0, 0) world units
   and its averaged surface normal is (0, 32767, 0), then `nx = 256, ny = 32767,
   nz = 0`. The light calculation subtracts correctly, so there is no visual
   artifact — but any external code trying to read `smVERTEX::nx` as a normal
   directly will get incorrect values.

---

## Clipping Constants

```c
// smRend3d.cpp:4-8
#define SM_DIST_NEARZ          16
#define SMFLOAT_DIST_NEARZ     (SM_DIST_NEARZ << FLOATNS)   // = 4096 Q8.8
#define SM_DIST_FARZ           64*25                          // = 1600 world units
#define SMFLOAT_DIST_FARZ      (SM_DIST_FARZ << FLOATNS)    // = 409600 Q8.8
#define SM_DIST_TEXCLIP        64*8
#define SMFLOAT_DIST_TEXCLIP   (SM_DIST_TEXCLIP << FLOATNS)
```

**Near plane:** 16 world units (= 16 * 64 pixels per cell / 64 = 16 cells
from the camera). In Q8.8: 4096.

**Far plane:** 1600 world units. In Q8.8: 409600. A cell is 64 world units
(`SizeMAPCELL = 64`, smType.h:31), so the far plane is 25 cells.

Perspective clipping is axis-aligned in camera space:
```c
// smRend3d.cpp:1132-1148
ad = abs(x) << SMSHIFT_PERSPECTIVE_WIDTH;    // SMSHIFT_PERSPECTIVE_WIDTH=1 by default
if (x < 0) { if (z <= ad) ClipStatus |= SMCLIP_LEFT; }
else        { if (z <= ad) ClipStatus |= SMCLIP_RIGHT; }
ad = (abs(y) * SMMULT_PERSPECTIVE_HEIGHT) >> FLOATNS;
// SMMULT_PERSPECTIVE_HEIGHT = (int)(2.7 * fONE) = 691
if (y < 0) { if (z <= ad) ClipStatus |= SMCLIP_BOTTOM; }
else        { if (z <= ad) ClipStatus |= SMCLIP_TOP; }
```
The horizontal clip ratio is `2^SMSHIFT_PERSPECTIVE_WIDTH = 2`, giving a
horizontal half-FOV of 45° (`arctan(z/x) < 45°` → in-frustum).
The vertical clip ratio is `SMMULT_PERSPECTIVE_HEIGHT / fONE = 2.7`, giving
a tighter vertical frustum. These values are configurable fields on `smRENDER3D`.

---

## Precision Artifacts and Consequences

### Rotation Accumulation Error
The smMATRIX multiply uses `>>FLOATNS` per inner-loop step. For a chain of N
matrix multiplies, the truncation error per multiply is up to 0.5 LSB in Q8.8
(up to 0.002 of a world unit per element). For long animation chains with many
bones, error accumulates. The smEMATRIX/smDMATRIX paths exist to mitigate this
for camera rotation; bone chains use smFMATRIX (float) in `TmResult` and
smMATRIX (Q8.8) in `mWorld`, so the final bone matrix accuracy is float-limited.

### Integer Near/Far Z Comparison
The clipping comparisons `if (z <= SMFLOAT_DIST_NEARZ)` use signed 32-bit
integer comparison. `tz` is camera-space Z in Q8.8. If a vertex is behind the
camera (tz < 0), `tz <= 4096` is trivially true and SMCLIP_NEARZ is set. The
far check `z > SMFLOAT_DIST_FARZ` uses `>`, so a vertex exactly at the far
plane passes (does not get SMCLIP_FARZ).

### Normal Offset Encoding
Documented in "Normal Computation" above. Callers must subtract position before
using nx/ny/nz as a direction vector.

### SLERP Zero-Quaternion Start
`GetRotFrame` always calls `D3DMath_QuaternionSlerp(..., A=(0,0,0,0), B=delta, alpha)`.
The all-zero quaternion is not a valid unit quaternion. The linear interpolation
path (`fCosTheta + 1 > 0.05` and `1 - fCosTheta < 0.05`) will be taken only if
the dot product is close to 1 — impossible for the zero vector. In practice, if
the delta quaternion B is near-unit, `fCosTheta ≈ 0` and the spherical path is
taken. `sin(acos(0)) = 1`, so `fScale1 = sin(theta*(1-alpha)) = sin(acos(0)*(1-alpha))`
and `fScale2 = sin(theta*alpha)`. With A=0, the output is `qx = fScale2 * Bx` etc.,
which is the correct scaling of the delta quaternion by the fractional alpha.
The result is geometrically correct for this special case despite the zero-vector
A, because `PrevRot[cnt]` (the accumulated matrix to frame cnt) supplies the
base orientation in the subsequent `smFMatrixMult(gmat, PrevRot[cnt], gmat)`.

### `smMatrixInvert` Zero-Det Guard vs. `smEMatrixInvert`
`smMatrixInvert` guards zero determinant (sets fDetInv=0, returns TRUE silently).
`smEMatrixInvert` does **not** guard and will crash or produce garbage on singular
input. This discrepancy means that code passing a singular matrix to smEMatrixInvert
is a latent crash.

### smDQuaternionFromMatrix / smFQuaternionFromMatrix Empty Else Branch
Both functions have a `// TODO`-style empty else branch for the case where the
rotation matrix trace is negative (meaning the principal rotation is greater than
90°). These functions are only called in rarely-exercised code paths (tool
utilities); the empty branch is UNVERIFIED to be actually reached at runtime in
normal gameplay.

---

## Clip-Status Bit Definitions

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
#define SMCLIP_NEARZ     0x00000001  // z <= near plane
#define SMCLIP_FARZ      0x00000002  // z > far plane
#define SMCLIP_LEFT      0x00000004
#define SMCLIP_RIGHT     0x00000008
#define SMCLIP_TOP       0x00000010
#define SMCLIP_BOTTOM    0x00000020
#define SMCLIP_TEXTURE   0x00000040  // z <= texture-clip distance (optional)
#define SMCLIP_DISPLAYOUT 0x00000080 // explicitly outside display (face culled)
#define SMCLIP_DISPLAYIN  0x00000100 // explicitly inside display
#define SMCLIP_VIEWPORT  (SMCLIP_NEARZ|SMCLIP_FARZ|SMCLIP_LEFT|SMCLIP_RIGHT|SMCLIP_TOP|SMCLIP_BOTTOM|SMCLIP_DISPLAYOUT)
```

ClipStatus is ORed across all three vertices of a face. A face with any
ClipStatus bit set triggers clipping/rejection in `ClipRendFace`.

---

## RGBA Channel Index Order

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
#define SMC_A  3
#define SMC_R  2
#define SMC_G  1
#define SMC_B  0
```

Arrays indexed with these constants are in BGRA byte order (B at index 0). This
applies to `bCol[4]`, `bSpe[4]` in smRENDVERTEX, `sDef_Color[4]` in
smSTAGE_VERTEX, and `sLight[4]` in smRENDVERTEX. All lighting arithmetic uses
`SMC_R=2`, `SMC_G=1`, `SMC_B=0`, `SMC_A=3` consistently. The hardware vertex
format submitted to D3D (`D3DCOLOR color`) is ARGB, so color-assembly code
must pack them accordingly.

---

## Map/Cell Scale Constants

```c
// `smType.h` (removed; now `src/core/GameUnits.h`)
#define SizeMAPCELL         64     // 1 cell = 64 world units
#define ShiftMAPCELL_MULT   6      // multiply by 64: x << 6
#define ShiftMAPCELL_DIV    6      // divide by 64: x >> 6
#define SHIFT_MAPHEIGHT     (ShiftMAPCELL_MULT - 3)  // = 3
#define AND_SizeMAPCELL     (SizeMAPCELL - 1)         // = 63, bit-mask for cell-local offset
#define OR_SizeMAPCELL      (0xFFFFFFFF - AND_SizeMAPCELL)  // align to cell boundary
```

World coordinates are stored Q8.8 (×256 of real units). A map cell covers
`64 * 256 = 16384` integer units. Cell index from coordinate: `(coord >> FLOATNS) >> ShiftMAPCELL_DIV`.

---

## Cross-References

- **Software render pipeline** (transform, clip, rasterize):
  [engine/software-render-pipeline.md](software-render-pipeline.md) —
  documents how mCamera, FLOATS_EM, and all clip constants are applied in the
  rendering loop.
- **Geometry, models, skinning**:
  [engine/smd-smb-format.md](smd-smb-format.md) — documents smOBJ3D,
  smPAT3D, smVERTEX/smFACE layout on disk, bone hierarchy, and
  ReformTM/ReformPhysique relationship to Tm/TmInvert.
- **Core types** (smType.h full catalog):
  The present document covers all math-relevant structs; smType.h also defines
  smMATERIAL, smTEXTUREHANDLE, smCONFIG, smMOTIONINFO, smMODELINFO which
  are documented in [engine/smd-smb-format.md](smd-smb-format.md).
