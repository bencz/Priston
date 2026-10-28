# Core Particles, Shadows & Backgrounds

## Purpose

This document covers the **lower-level, non-effect-system** visual subsystems
that sit outside the Ho/Sinbaram effect stacks: the primitive `smPARTICLE`
particle pool and its companion dynamic-light engine (`scDYNLIGHT`), the
`makeshadow` geometry utilities (ray-polygon intersection and normal-aligned
matrix helpers), the `smBACKGROUND` skybox/background renderer, and the
`Drawsub` 2D screen-space quad drawing layer. These subsystems provide client presentation. Their source membership is shared
with the server through the game source list; compilation into the server does
not imply that its runtime invokes their rendering entry points.

---

## Key Files

| Path | Role |
|---|---|
| `src/presentation/effects/Particle.cpp` | `smPARTICLE` class (file-local), `scDYNLIGHT` class (file-local); global pool arrays, and the five public C functions (`InitParticle`, `SetParticle`, `PlayParticle`, `DrawParticle`, `SetDynLight`, `InitDynLight`, `CloseDynLight`, `DynLightMain`, `DynLightApply`) |
| `src/presentation/effects/particle.h` | Public API of `Particle.cpp`: `PARTICLE_MAX`, `SMPARTICLETYPE_*` constants, and all function declarations |
| `src/presentation/effects/makeshadow.cpp` | `CollisionLineVSPolygon` (ray-polygon hit test), `smVectMatrix` (normal-aligned float-matrix builder), auxiliary `smD/FRotate*MatrixSin` helpers, and `mksInit` (self-contained test stub) |
| `src/presentation/effects/makeshadow.h` | Single declaration: `void mksInit()` |
| `src/presentation/environment/pbackground.cpp` | `smBACKGROUND` implementation: sky geometry construction, per-frame fade, submission of native procedural geometry through `RenderDevice::DrawMesh` |
| `src/presentation/environment/pbackground.h` | `smBACKGROUND` class declaration |
| `src/presentation/ui/drawing/Drawsub.cpp` | 2D screen-quad drawing (`dsDrawColorBox`, `dsDrawTexImage*`), menu-cursor simulation (`dsMenuCursorPos`), draw-offset helpers |
| `src/presentation/ui/drawing/drawsub.h` / `src/presentation/ui/drawing/drawsub.h` | Public API for the 2D draw helpers; `dsARRAY_*` flags |
| `src/game/world/field.h` | `FIELD_BACKIMAGE_*` constants (lines 49–96) consumed by `smBACKGROUND::Init` |

---

## 1. `smPARTICLE` — Primitive Particle Pool (`src/presentation/effects/Particle.cpp`)

### Overview

`smPARTICLE` is a **file-local** class defined entirely inside `Particle.cpp`.
External code never touches the class directly — only the five C-linkage
functions declared in `particle.h` are visible. The pool is a flat static
array of 500 elements (`smParticle[PARTICLE_MAX]`, `Particle.cpp:242`). Only
two particle types exist: a shimmering rise-and-shrink sprite
(`SMPARTICLETYPE_SHINE1`) and two blood-splash variants
(`SMPARTICLETYPE_BLOOD1/2`).

This system is **distinct and independent** from the much larger Ho/Sinbaram
effect stacks (see [effects-hobaram.md](effects-hobaram.md) and
[effects-sinbaram.md](effects-sinbaram.md)). It predates those systems and is
architecturally simpler: no scripting, no inheritance, no per-effect
configuration files.

### Constants (`src/presentation/effects/particle.h`)

```
PARTICLE_MAX            = 500           // particle.h:1
SMPARTICLETYPE_SHINE1   = 0x0001        // particle.h:4
SMPARTICLETYPE_BLOOD1   = 0x0010        // particle.h:5
SMPARTICLETYPE_BLOOD2   = 0x0011        // particle.h:6
```

### `smPARTICLE` Fields (`Particle.cpp:8-42`)

| Field | Type | Meaning |
|---|---|---|
| `InUse` | `int` | Slot alive flag; 0 = free, 1 = live |
| `BaseMaterial` | `int` | Material index at spawn time (used as frame base for blood types) |
| `Material` | `int` | Currently active material index (advances per tick for animation) |
| `AnimType` | `int` | One of the `SMPARTICLETYPE_*` constants |
| `dwStartTime` | `DWORD` | Value of `dwPlayTime` at spawn (external `Particle.cpp:4`) |
| `DefSize` | `POINT` | Initial size (unused after construction — only `DispSize` is read) |
| `Posi` | `POINT3D` | World-space anchor position (updated each tick for SHINE1) |
| `DispPosi` | `POINT3D` | World-space display position submitted to `AddFace2D` |
| `DispSize` | `POINT` | Display size in fixed-point; `.x = .y` for uniform scale |
| `MovePosi` | `POINT3D` | Velocity vector for BLOOD2 (in fixed-point, divided by 64 per tick) |
| `Counter` | `int` | Age in ticks |
| `Angle` | `int` | Orbit angle for SHINE1 (in `ANGLE_MASK` = 4095 units; 0–4095 = full rotation) |
| `SizeAround` | `int` | Orbit radius for SHINE1 (`16 * fONE = 4096` fixed-point units) |
| `EndCounter` | `int` | Maximum age before forced death (128 for SHINE1, 1024 default) |
| `ColR,G,B,A` | `int` | Colour/alpha (0–255 each) |
| `MatFrame` | `int` | Reserved; set to -1 at init, never read in any live path |

### Spawn: `smPARTICLE::SetParticle` (`Particle.cpp:55`)

```cpp
int smPARTICLE::SetParticle(int x, int y, int z, int MatNum, int Type,
                             int Count, int Param);
```

Sets `InUse = TRUE`, initialises `Posi/DispPosi` to `(x,y,z)`, then branches
on `Type`:

**`SMPARTICLETYPE_SHINE1`** (`Particle.cpp:81`):
- `DispSize = (fONE*16, fONE*16)` = `(4096, 4096)`
- Colour selected from `Count & 3`: white/blue-tint/red-tint/green-tint.
- `Angle = ((timeGetTime() - (Count<<4)) << 6) & ANGCLIP` — unique phase per
  particle using `Count` and wall-clock time.
- `EndCounter = 128`.

**`SMPARTICLETYPE_BLOOD1`** (`Particle.cpp:120`):
- Size `(fONE*24, fONE*24)` = `(6144, 6144)`. White colour. No velocity.
- Death: when `BaseMaterial + 4` is reached (4-frame texture animation).

**`SMPARTICLETYPE_BLOOD2`** (`Particle.cpp:130`):
- Size `(fONE*2, fONE*2)` = `(512, 512)`.
- `Param` sets initial heading angle Y; a random ±256 angle-unit spread is
  added to both X and Y angles.
- Two `GetMoveLocation` calls: first moves `DispPosi` back 8 fixed-point units
  along the heading (offset spawn origin), second computes `MovePosi` from
  32768 along the same heading (velocity vector stored at full scale, applied
  at 1/64 per tick).

### Update: `smPARTICLE::Play` (`Particle.cpp:162`)

Called every tick by `PlayParticle` for all live particles.

**SHINE1** (`Particle.cpp:166`):
```
SizeAround = 16 * fONE;
DispPosi.x = Posi.x + (GetSin[Angle >> FLOATDS] * SizeAround) >> FLOATNS
DispPosi.z = Posi.z + (GetCos[Angle >> FLOATDS] * SizeAround) >> FLOATNS
Posi.y    += 128                     // rises 0.5 world units/tick
Angle     += 32                      // orbits ~2.8° per tick (32/4096 * 360)
DispSize.x -= 32  (if > fONE=256)    // shrinks
```
Death when `Counter > EndCounter` (128 ticks ≈ 4.3 s at 30 Hz). Returns
`FALSE` to signal dead; sets `InUse = 0`.

**BLOOD1** (`Particle.cpp:184`):
```
Material = BaseMaterial + (Counter >> 2)
```
Steps through 4 frames (one new frame every 4 ticks). Dies when `Material >=
BaseMaterial + 4`.

**BLOOD2** (`Particle.cpp:193`):
```
DispPosi += MovePosi >> 6    // divide-by-64 velocity
Material  = BaseMaterial + (Counter >> 2)   // same 4-frame animation
```
Dies same as BLOOD1.

### Render: `smPARTICLE::SetRender` (`Particle.cpp:216`)

Fills an `smFACE2D` struct and calls `smRender.AddFace2D(&face2d)`:

```cpp
face2d.TexRect  = {0,1,0,1}     // full texture [0,1] UV range
face2d.width    = DispSize.x
face2d.height   = DispSize.y
face2d.Transparency = ColA
face2d.r/g/b    = ColR/G/B
face2d.x/y/z    = DispPosi.x/y/z
face2d.MatNum   = Material
```

`AddFace2D` is smLib3d's world-space billboard primitive — it projects the
world position to screen, sizes the quad, and adds it to the geometry pipeline
for `RenderD3D`. See [smlib3d-overview.md](smlib3d-overview.md).

### Public API (`particle.h`)

```cpp
int InitParticle();
    // ZeroMemory over smParticle[PARTICLE_MAX].  Particle.cpp:249

int SetParticle(int x, int y, int z, int MatNum, int Type, int Param = 0);
    // Finds a free slot via round-robin (LastParticle cursor), calls
    // smPARTICLE::SetParticle.  Particle.cpp:257

int PlayParticle();
    // Iterates all PARTICLE_MAX slots; calls Play() on live ones.
    // Particle.cpp:279

int DrawParticle(int x, int y, int z, int ax, int ay, int az);
    // Calls smRender.Init() + SetCameraPosi, then SetRender() for all live
    // particles, then ClipRendFace + GeomVertex2D + RenderD3D.
    // Particle.cpp:290
```

**Slot allocation** (`Particle.cpp:260`): `LastParticle` is a module-global
cursor that starts at 0 and increments each call. If it reaches `PARTICLE_MAX`
it wraps to 0. The search loop tries up to `PARTICLE_MAX` consecutive slots
before returning `FALSE` (pool full). `ParticleCnt` is a monotonically
increasing counter used to offset the SHINE1 orbit phase so simultaneous
particles don't overlap.

**`DrawParticle` pipeline** (`Particle.cpp:290-311`):
1. `smRender.Init()` — clears the geometry pipeline.
2. `smRender.SetCameraPosi(x,y,z, ax,ay,az)` — sets view matrix.
3. For each live particle, `SetRender()` → `AddFace2D`.
4. If any particle submitted: `SetClipStates(LEFT|RIGHT|TOP|BOTTOM)`, then
   `ClipRendFace()`, `GeomVertex2D(FALSE)`, `RenderD3D()`.

Note: `DrawParticle` manages its own `smRender.Init()`/`RenderD3D()` cycle, so
it must **not** be called inside an outer `Init`/`RenderD3D` pair. It is
designed to be called as a standalone mini-render.

**Call sites**: Confirmed no call sites in the source tree. `SetParticle`,
`PlayParticle`, and `DrawParticle` are declared in `particle.h` but exhaustive
grep across all `.cpp` and `.h` files in `src/`, `Shared/`, `UnusedCode/`, and
`smrender/` finds zero callers. The only file that ever included `particle.h`
was `src/presentation/effects/HoNewParticleMgr.cpp`, and that include is commented out
(`HoNewParticleMgr.cpp:4: //#include "..\\particle.h"`). These functions are
dead code in the available source tree; they were presumably called from a
higher-level game-loop translation unit that is not present in this repository.

---

## 2. `scDYNLIGHT` — Dynamic Point Lights (`src/presentation/effects/Particle.cpp:328`)

`scDYNLIGHT` is also a **file-local** class inside `Particle.cpp`. It provides
a simple decaying point light that feeds into `smRENDER3D::AddDynamicLight`
each frame.

### Fields (`Particle.cpp:329`)

| Field | Type | Meaning |
|---|---|---|
| `Flag` | `int` | Active flag |
| `Count` | `int` | Declared but never assigned or read in any method — DEAD FIELD |
| `Power` | `int` | Current intensity (0–255 range implied by usage) |
| `pX,pY,pZ` | `int` | World position |
| `R,G,B,A` | `int` | Base colour components (0–255) |
| `Range` | `int` | Light influence radius in fixed-point units (computed in `Apply`) |
| `DecPower` | `int` | Decay amount per tick (default 10) |

### Lifecycle (`Particle.cpp:349-413`)

```
scDYNLIGHT::Set(x,y,z, r,g,b,a, power, type, decPower=10)
    Flag=TRUE, stores position/colour/power.
    Note: 'type' parameter is stored nowhere — DEAD PARAMETER.

scDYNLIGHT::Main()
    If Power > 0: Power -= DecPower; if Power<=0: Flag=0 (killed).
    Returns FALSE if inactive, TRUE always otherwise.

scDYNLIGHT::Apply(smRENDER3D *lpRender)
    Range = (Power >> 1) * fONE;   // half-power as radius, scaled
    if Range < 64*fONE: Range = 64*fONE   // minimum 64 world-unit radius
    r = (Power * R) >> FLOATNS     // modulate colour by intensity
    g = (Power * G) >> FLOATNS
    b = (Power * B) >> FLOATNS
    a = (Power * A) >> FLOATNS
    lpRender->AddDynamicLight(pX,pY,pZ, r,g,b,a, Range)
```

The `FLOATNS = 8` shift means colour values are divided by 256 at full
`Power = 256` and proportionally reduced as power decays.

### Pool (`Particle.cpp:415-489`)

```
#define scLIGHT_MAX  80             // Particle.cpp:415
scDYNLIGHT  scDynLight[scLIGHT_MAX];   // Particle.cpp:417
```

Public API functions (declared in `particle.h`):

```cpp
int InitDynLight();     // loop call Init() on all 80 slots (Init() is empty)
int CloseDynLight();    // loop call Close() (sets Flag=FALSE)
int DynLightMain();     // loop call Main() on all flagged slots
int DynLightApply();    // loop call Apply(&smRender) on all flagged slots
int SetDynLight(int x,int y,int z, int r,int g,int b,int a,
                int power, int DecPower=10);
    // Finds first slot with Flag==0, calls Set().
    // Returns FALSE if pool full.
```

**Intended usage** (confirmed: no call sites exist in source tree — dead code):
Exhaustive grep across all `.cpp` and `.h` files in `src/`, `Shared/`,
`UnusedCode/`, and `smrender/` finds zero callers for `SetDynLight`,
`DynLightMain`, `DynLightApply`, `InitDynLight`, and `CloseDynLight`. None of
these functions are called anywhere in the available source. The intended usage,
inferred from the implementation, would have been:
1. Call `SetDynLight` to spawn a light (e.g. on skill-impact flash).
2. Call `DynLightMain` every frame to decay all active lights.
3. Call `DynLightApply` every frame before stage/character geometry render so
   `smRENDER3D::AddDynamicLight` is populated for that frame's vertex lighting.

---

## 3. `makeshadow` — Geometry / Shadow Utilities (`src/presentation/effects/makeshadow.cpp`)

### Overview

`makeshadow.cpp` does **not implement in-game character shadows** as the name
might suggest. It is a collection of geometric utility functions for:

1. **Ray-polygon intersection** (`CollisionLineVSPolygon`) — finds where a line
   segment crosses a triangle's plane and confirms the hit point is within the
   parametric range `[0, 1]`.
2. **Normal-aligned matrix construction** (`smVectMatrix`) — given three
   vertices, computes the face normal and constructs an `smFMATRIX` that aligns
   a coordinate frame to that normal. This is the mathematical scaffold that
   would project shadow decals onto arbitrary polygon surfaces.
3. **Auxiliary `smD/FRotate*MatrixSin` functions** — partial float/double
   rotation matrix fills used internally.
4. **`mksInit`** — a self-contained test stub that exercises
   `CollisionLineVSPolygon` and `smVectMatrix` on hard-coded triangle/line data
   (`makeshadow.cpp:22-48`). It is **never called** from any other file in the
   source tree. Confirmed: `makeshadow.h` declares only `void mksInit()` and
   exhaustive grep across all `.cpp` and `.h` files in the entire repository
   finds no callers outside `makeshadow.cpp` itself. Dead code.

The public header `makeshadow.h` exposes only `void mksInit()`. The two main
functions `CollisionLineVSPolygon` and `smVectMatrix` are defined `static` or
forward-declared only within the `.cpp` file.

### `CollisionLineVSPolygon` (`makeshadow.cpp:249`)

```cpp
BOOL CollisionLineVSPolygon(
    VECTOR* lpCollisionPoint,   // out: hit point (if TRUE)
    VECTOR* lpLineBegin,        // line start
    VECTOR* lpLineEnd,          // line end
    VECTOR* lpPolygonVtx1,      // triangle vertex A
    VECTOR* lpPolygonVtx2,      // triangle vertex B
    VECTOR* lpPolygonVtx3       // triangle vertex C
);
```

**Algorithm** (`makeshadow.cpp:253`):

1. Compute edge vectors `u = B-A`, `v = C-A`.
2. Cross product → face normal `PolygonNormal = u × v`.
3. Compute ray-plane denominator:
   ```
   denom = N · (lineEnd - lineBegin)
   ```
4. If `denom == 0`: line is parallel to plane, return `FALSE`.
5. Solve for `t`:
   ```
   t = N · (A - lineBegin) / denom
   ```
   where `A` is vertex 1 (any point on the plane).
6. If `t` in `[0, 1]`: compute hit point
   ```
   hitPoint = lineBegin + t * (lineEnd - lineBegin)
   ```
   and return `TRUE`. Otherwise return `FALSE`.

**Note**: This test finds the intersection with the triangle's **infinite
plane**, not the finite triangle. It does not perform a point-in-triangle test
after the plane intersection. This means it can return `TRUE` for points
outside the triangle bounds but within the plane. This is a confirmed
limitation of the implementation (`makeshadow.cpp:274-291`): after solving for
`t`, the code only checks `0.0f <= t <= 1.0f` and immediately computes and
returns the hit point — there is no barycentric or other containment check.
Since `CollisionLineVSPolygon` has no call sites anywhere in the source tree
(it is only called from the test stub `mksInit`), the question of whether this
limitation was intentional for the original callers cannot be answered from the
available source.

### `smVectMatrix` (`makeshadow.cpp:107`)

```cpp
int smVectMatrix(VECTOR* lpPolygonVtx1,
                 VECTOR* lpPolygonVtx2,
                 VECTOR* lpPolygonVtx3);
```

1. Compute `PolygonNormal = (B-A) × (C-A)`.
2. Decompose normal into angles:
   ```
   w   = sqrt(x²+z²)          // horizontal component length
   s   = sqrt(w²+y²)          // total length
   CosX = w/s,  SinX = y/s   // tilt from horizontal
   if w==0: CosY=0, SinY=1   // vertical normal special case
   else: CosY = z/w, SinY = x/w   // rotation in XZ plane
   ```
3. Build `fMatX` (X-axis rotation) and `fMatY` (Y-axis rotation) using
   `smFRotateXMatrixSin`/`smFRotateYMatrixSin`.
4. Compose: `fMatInv = fMatX * fMatY`.
5. Invert: `smFMatrixInvert(fMat, fMatInv)` — `fMat` is the forward transform
   that maps world space into the polygon-normal-aligned frame.
6. Transforms all three vertices into that frame (`rx1..rz3`), then computes
   edge lengths in both original and transformed space. Final result left in
   local float variables — **nothing is returned to the caller** (return value
   is always `TRUE`).

The function is essentially self-contained verification/test code. The actual
shadow matrix data computed in locals (`fMat`, `rx1..rz3`, `w`, `s`) is not
persisted, exported, or stored. The signature (`makeshadow.cpp:107-109`) takes
only three `VECTOR*` inputs and returns `int`; there is no output parameter.
The final two lines before `return TRUE` (`makeshadow.cpp:232-240`) compute
edge lengths in world space (`w`) and in the rotated frame (`s`) but assign
them to locals that fall off the stack — nothing is written out. Given that
`smVectMatrix` has no call sites anywhere in the source tree other than the
test stub `mksInit`, whether an output parameter was planned but never added
cannot be determined from source alone. What is confirmed: in the current
implementation the function produces no observable effect beyond returning
`TRUE`.

### Auxiliary Rotation Matrix Helpers (`makeshadow.cpp:53`)

Six helper functions fill a single rotation column of an `smFMATRIX` or
`smDMATRIX` given pre-computed sine/cosine:

```cpp
void smDRotateXMatrixSin(smDMATRIX &m, double sine, double cosine);
void smDRotateYMatrixSin(smDMATRIX &m, double sine, double cosine);
void smDRotateZMatrixSin(smDMATRIX &m, double sine, double cosine);
void smFRotateXMatrixSin(smFMATRIX &m, float sine, float cosine);
void smFRotateYMatrixSin(smFMATRIX &m, float sine, float cosine);
void smFRotateZMatrixSin(smFMATRIX &m, float sine, float cosine);
```

Each fills only the relevant 2×2 sub-block; off-diagonal elements must have
been set to identity prior to calling (no initialisation is performed). They
replicate the standard `smFRotate*Matrix` functions from smLib3d's
`smmatrix.cpp` but accept float/double sine-cosine directly rather than angle
integers. They are only used internally within `makeshadow.cpp`.

### Hard-Coded Test Data (`makeshadow.cpp:11`)

```cpp
float Vertex[3][3] = { {20,40,0}, {-10,10,10}, {30,5,5} };
float fLine[2][3]  = { {5,10,5}, {5,-10,5} };
```

These module-global arrays exist only for `mksInit`'s self-test. They carry
no game meaning and are not accessed from any other translation unit.

---

## 4. `smBACKGROUND` — Sky / Skybox Renderer (`src/presentation/environment/pbackground.cpp`)

### Purpose

`smBACKGROUND` renders a cylindrical sky mesh around the camera. The cylinder
is constructed from 16 sectors × 4 rings of triangulated quads (see geometry
below), textured with a sky BMP plus an optional scrolling TGA overlay. It is
drawn before terrain and characters, at a camera position locked to near-origin
so it always appears infinitely far away.

### Class Fields (`src/presentation/environment/pbackground.h`)

| Field | Type | Meaning |
|---|---|---|
| `Mesh` | `shared_ptr<const ActorFrameMesh>` | Immutable CPU geometry; its batch borrows the local material group until submission |
| `lpMaterialGroup` | `smMATERIAL_GROUP*` | Owns the sky texture material |
| `BackGroundNum` | `int` | Sky type identifier (`FIELD_BACKIMAGE_*` value) |
| `FadeShowCount` | `int` | Fade-in counter; starts at `DISP_BG_COUNT_MIN-10 = -510`; counts up to 0; negative = fading in |
| `BGMatNum` | `int` | Material slot index within `lpMaterialGroup` |
| `Color_A` | `int` | Alpha tint applied globally during fade (`FadeShowCount >> 1`) |
| `Color_R/G/B` | `int` | RGB tint (all initialised to 0 = black during fade) |

### Sky Type Constants (`src/game/world/field.h`)

Selected by `Init(BgNum)`. The material-selection `switch` handles these
`BgNum` values:

| Constant | Value | Texture (BMP base) | Has scrolling TGA? |
|---|---|---|---|
| `FIELD_BACKIMAGE_RAIN` | 0x00 | `sky/RainSky.bmp` | Yes (`fsky00.tga`) |
| `FIELD_BACKIMAGE_NIGHT` | 0x01 | `sky/nsky00.bmp` | No |
| `FIELD_BACKIMAGE_DAY` | 0x02 | `sky/fsky00.bmp` | No |
| `FIELD_BACKIMAGE_GLOWDAY` | 0x03 | `sky/fgsky00.bmp` | Yes (`fgsky00.tga`) |
| `FIELD_BACKIMAGE_DESERT` | 0x04 | `sky/dsky00.bmp` | Yes (`dsky00.tga`) |
| `FIELD_BACKIMAGE_GLOWDESERT` | 0x05 | `sky/dgsky00.bmp` | Yes (`dgsky00.tga`) |
| `FIELD_BACKIMAGE_NIGHTDESERT` | 0x06 | `sky/dnsky00.bmp` | No |
| `FIELD_BACKIMAGE_RUIN1` | 0x07 | `sky/RuinSky2.bmp` | Yes (`fsky00.tga`) |
| `FIELD_BACKIMAGE_RUIN2` | 0x08 | `sky/RuinSky.bmp` | Yes (`fsky00.tga`) |
| `FIELD_BACKIMAGE_NIGHTRUIN1` | 0x09 | `sky/RuinSky2-n.bmp` | Yes (`fsky00.tga`) |
| `FIELD_BACKIMAGE_NIGHTRUIN2` | 0x0A | `sky/RuinNsky.bmp` | No (has `SelfIllum = 1.0f`) |
| `FIELD_BACKIMAGE_NIGHTFALL` | 0x11 | `sky/forever-Nsky00.bmp` | No |
| `FIELD_BACKIMAGE_DAYFALL` | 0x12 | `sky/forever-Fsky00.bmp` | Yes (`forever-Fsky00.tga`) |
| `FIELD_BACKIMAGE_GLOWFALL` | 0x13 | `sky/forever-Gsky00.bmp` | Yes (`forever-Fsky00.tga`) |

Sky types 0x0B–0x0C (`FIELD_BACKIMAGE_GLOWRUIN1/2`) and 0x14–0x2E (Iron,
Sodden, Snow, Greddy, Lost, Temple series) are defined in `field.h` but are
**not handled by the `switch` in `pbackground.cpp`**. Calling `Init` with those
values is unsupported: the switch has no default material assignment. Callers
must use one of the handled codes. `app/playmain.cpp` owns two background slots
and the `ChangeBG` entry point. Its normal initialization and weather transitions
currently select the separate `HoSky` path through `ChangeSky`; the procedural
background path remains compiled, with `BGMain` advancing both slots.

When a TGA overlay is present, it is added as texture stage 1 with UV scroll
state `smTEXSTATE_FS_SCROLL`:
```cpp
lpMaterialGroup->AddTexture(BGMatNum, "sky/xxx.tga");
lpMaterialGroup->smMaterial[BGMatNum].TextureFormState[1] = smTEXSTATE_FS_SCROLL;
lpMaterialGroup->smMaterial[BGMatNum].MapOpacity = 0;
```
The BMP is stage 0, blended `SMMAT_BLEND_ALPHA`. The TGA provides the animated
cloud/haze overlay that scrolls automatically via the smLib3d UV-animation
system.

### Geometry Construction (`smBACKGROUND::Init`, `pbackground.cpp:22`)

The cylinder uses 16 radial sectors and five height rings. Four bands of
16 quads, each split as `(0,1,2)` and `(1,3,2)`, produce 128 triangles.
The stored `ActorFrameMesh` has 384 corner vertices/indices: corners are
independent because a shared position can have different UVs on either side
of a texture seam. An unreferenced apex is not part of the submitted topology.

**Positions and units:**

- `ViewPointLen` is the radius in world units (normally `38 * SizeMAPCELL`,
  or 2432 before the field-view adjustment). Trig values shifted by `FLOATDS`
  are Q8; `dx * viewDist`, `dz * viewDist` and height are fixed-point positions.
  Divide each position by `fONE=256` exactly once when constructing `WorldVertex`.
  Native vertices use `(x,y,z)` with Y up.
- `stepH = int(float(ViewPointLen) / 6) * fONE`; retain truncation before the
  multiplication. Ring 0 has height `-1000*fONE`, radius zero and `v=-1`.
  Ring 1 starts at `-400*fONE`, radius `ViewPointLen`, and still `v=-1`.
  Rings 2 through 4 add `stepH` per ring and subtract integer `256/3=85`
  from V. Only ring 4 uses radius `ViewPointLen - 4*fONE`: the radius update
  occurs after generating ring 3.
- Sector angle is `sector * (ANGLE_360/16)`; the Q8 offsets are
  `GetSin[angle] >> FLOATDS` and `GetCos[angle] >> FLOATDS`.

**UVs and materials:**

- U advances by `256/4=64` per sector, giving four horizontal texture repeats.
  At sector 15, wrapped corners with U=0 use U=1024.
- For a corner whose U is a multiple of 256, the left edge gets U+1 and the
  right edge U-1. Apply this correction after wrap handling. This preserves
  the authored border inset and avoids merging incompatible seam vertices.
- Divide U and V by 256 for the GPU. When a scrolling overlay exists, copy
  these same coordinates into UV set 1 and mark the batch `hasSecondaryUv`.
- One batch borrows `lpMaterialGroup[BGMatNum]`. `FillMeshBatchMaterial` uses
  the renderer's existing material decoder. Dynamic submission refreshes the
  descriptor, uploads the geometry and pins the resolved images for the frame.
- RGB light is 208 and alpha 255 for every vertex (the zero-normal baseline).
  `Close` releases the CPU mesh before deleting its borrowed material group;
  already captured draw commands retain their own GPU data and image references.

**DISP_BG_COUNT_MIN** (`pbackground.cpp:8`): `#define DISP_BG_COUNT_MIN -500`.
`FadeShowCount` is initialised to `DISP_BG_COUNT_MIN - 10 = -510`. The `Draw`
function returns immediately if `FadeShowCount < DISP_BG_COUNT_MIN` (-500),
providing a 10-frame delay before the sky becomes visible. This prevents a
one-frame flash when the background is first created.

**Backdrop classification and clipping:** `DrawMesh(..., true)` submits the
mesh as a backdrop, disabling distance-colour clipping, environment illumination and shadow participation.
The native GPU projection uses `kSceneFarPlane` (16384 world units), which
encloses the current dome dimensions; it does not implement an infinite far
plane. Fog colour initialization remains `smInitColorZClip(0,0,0)`.

### Fade-In (`smBACKGROUND::Main`)

```
if FadeShowCount < 0:
    FadeShowCount++
    Color_A = FadeShowCount >> 1   // linearly increases from -255 to 0
```

`Color_A` feeds into `smRender.Color_A`. The alpha value is negative while
fading in, which via the engine's blend path clamps to 0 (invisible) at the
start and rises toward 0 over 510 `BGMain` calls. The counter advances in the game update
path, not at a separately enforced 30 Hz presentation rate. When
`FadeShowCount` reaches 0, `Color_A = 0` (fully opaque).

### Draw (`smBACKGROUND::Draw`)

```cpp
int smBACKGROUND::Draw(int x, int y, int z, int ax, int ay, int az);
```

1. Return if `!Mesh` or `FadeShowCount < DISP_BG_COUNT_MIN`.
2. Clamp camera Y above `911*fONE` (negative Y is unchanged).
3. Place the mesh at `(0,50*fONE,0)` with identity rotation. The previous node
   path explicitly evaluated its matrix at zero angles after setting its
   position; its stored `-100*fONE` angle was not the rendered rotation.
4. Use camera `(0,y/8,0)` and input camera angles `(ax,ay,az)`.
5. Save global RGBA tint and `AlphaTestDepth`, apply this background's signed
   tint and zero alpha threshold, and submit through `renderDevice.DrawMesh`.
6. Restore those globals. The immutable geometry and native root transform
   carry draw state; there is no shared mutable animation node.

**Camera Y scaling**: `camera.y = y / 8` means the sky cylinder moves only
1/8 as fast as the camera vertically. This creates a subtle parallax that
makes the sky feel more distant, while keeping it locked horizontally.

### Call Sites

`app/playmain.cpp` owns `smBackMesh[2]` and `lpCurrentBG`. `ChangeBG` selects an
empty slot, initializes its material textures, and starts its fade; the first
selected background has its fade counter set directly to zero. `BGMain` advances
both slots and closes the previous background only when the current fade reaches
zero. `DrawBG` excludes dungeon/room fields, disables depth testing, draws the
two backgrounds in fade-counter order, then reenables depth testing.

The current initialization and field/weather transitions call `ChangeSky`, and
normal scene drawing uses `DrawSky`. `ChangeBG`/`DrawBG` remain callable but are
not invoked by those active paths. `BGMain` and shutdown still maintain the two
procedural slots. Field `BackImageCode[3]` supplies day/dusk/night sky selections;
see [map fields](../gameplay/maps-fields.md).

---

## 5. `Drawsub` — 2D Screen-Space Draw Helpers (`src/presentation/ui/drawing/Drawsub.cpp`)

### Purpose

`Drawsub.cpp` provides plain-C functions for drawing textured quads and
solid-colour boxes directly in 2D screen space (pre-projected `DRZD3DTLVERTEX`
primitives). It is the workhorse for all 2D UI image rendering outside the
sinbaram and HoBaram UI layers. It also provides a menu-cursor coordinate
remapping system for widescreen support.

This is a **client-only** module. It calls `renderDevice.DrawPrimitive`
directly and has no server analogue.

### Draw Offset System (`Drawsub.cpp:9`, `drawsub.h:11`)

```cpp
extern int dsDrawOffsetArray;   // flag bits: dsARRAY_RIGHT (1), dsARRAY_BOTTOM (2)
extern int dsDrawOffset_X;      // pixel offset to add when RIGHT flag is set
extern int dsDrawOffset_Y;      // pixel offset to add when BOTTOM flag is set
```

These three module-globals let callers temporarily shift all 2D draw
coordinates to handle window size differences. Used by `sinItem.cpp` to
position item info boxes in widescreen resolutions.

```cpp
int dsGetDrawOffset(int *sx, int *sy);
    // Adds (dsDrawOffset_X, dsDrawOffset_Y) to (*sx, *sy) based on flags.
    // Called internally by dsDrawColorBox and dsDrawTexImage(int) overload.
    // Drawsub.cpp:27

#define dsARRAY_LEFT    0    // No X offset
#define dsARRAY_TOP     0    // No Y offset
#define dsARRAY_RIGHT   1    // Add dsDrawOffset_X to X
#define dsARRAY_BOTTOM  2    // Add dsDrawOffset_Y to Y
```

### `dsMenuCursorPos` (`Drawsub.cpp:44`)

```cpp
int dsMenuCursorPos(POINT *lpCursorPos, int Mode);
```

Remaps the cursor position for menu UI when the window is larger than the
800×600 reference size. `Mode != 0` applies the transform (saves original
into `BackCursorPos`); `Mode == 0` restores from `BackCursorPos`. The
adjustment subtracts `(WinSizeX-800, WinSizeY-600)` from the cursor
coordinates when the cursor falls in the right/bottom expanded region, keeping
menu hit-boxes aligned to 800×600 layout even at higher resolutions. Also
handles a special case for `sSinWarpGate.ShowFlag` (warp gate UI) and
`MouseItem.Flag` (held item cursor).

### `dsDrawColorBox` / `dsDrawColorBoxFloat` (`Drawsub.cpp:86`)

Draws a solid-coloured untextured quad at screen position using
`D3DPT_TRIANGLESTRIP`, `D3DFVF_TLVERTEX`. `sz = 0`, `rhw = 1` (always at the
near plane). Uses `renderDevice.SetTexture(0, 0)` to disable the texture.

```cpp
int dsDrawColorBox(DWORD Color, int x, int y, int sizeX, int sizeY);
    // Applies dsGetDrawOffset then delegates to float version.
int dsDrawColorBoxFloat(DWORD Color, float x, float y, float sizeX, float sizeY);
    // Directly builds 4 DRZD3DTLVERTEX and calls DrawPrimitive.
```

**Vertex layout** (all four quads in this module use the same pattern):
```
v0 = (x,    y   )  tu=0 tv=0
v1 = (x,    y+h )  tu=0 tv=1
v2 = (x+w,  y   )  tu=1 tv=0
v3 = (x+w,  y+h )  tu=1 tv=1
D3DPT_TRIANGLESTRIP → 2 triangles: (v0,v1,v2) and (v1,v3,v2)
```

### `dsDrawTexImage` Overloads (`Drawsub.cpp:136`)

Four overloads for textured 2D quads:

**Signature 1** (integer, full-texture UV):
```cpp
int dsDrawTexImage(int Mat, int x, int y, int w, int h,
                   DWORD Transp, int specular = 0);
    // Applies dsGetDrawOffset, then calls float version.
    // Transp: if < 256, used as alpha byte of RGBA_MAKE(255,255,255,Transp);
    //         if >= 256, treated as full DWORD colour directly.
```

**Signature 2** (integer, sub-rect UV):
```cpp
int dsDrawTexImage(int Mat, int x, int y, int w, int h,
                   float surW, float surH,
                   float tLeft, float tTop, float tRight, float tBottom,
                   int Transp);
    // UV coordinates: tu = tLeft/surW .. (tRight+1)/surW (note the +1 offset)
    //                 tv = tTop/surH  .. (tBottom+1)/surH
    // The +1 ensures the rightmost/bottom pixel column is included.
```

**Signature 3** (float, full-texture UV, with screen-space clip):
```cpp
int dsDrawTexImageFloat(int Mat, float x, float y, float w, float h,
                        DWORD dwColor, int specular = 0);
    // Screen-clips against (0,0)-(WinSizeX,WinSizeY) before drawing.
    // Returns FALSE if quad is entirely off-screen.
    // Sets render states explicitly each call (z-enable, alpha-blend, etc.)
```

**Signature 4** (float, sub-rect UV, with explicit surface dimensions):
```cpp
int dsDrawTexImageFloat(int Mat, float x, float y, float w, float h,
                        float surW, float surH,
                        float tLeft, float tTop, float tRight, float tBottom,
                        int Transp);
```

**Signature 5** (float, sub-rect UV, full DWORD colour):
```cpp
int dsDrawTexImageFloatColor(int Mat, float x, float y, float w, float h,
                             float surW, float surH,
                             float tLeft, float tTop, float tRight, float tBottom,
                             DWORD dwColor);
```

### Render State Behaviour

Every `dsDrawTexImageFloat` call **explicitly sets** these D3D states before
drawing and **does not restore them** after (`Drawsub.cpp:193-253`):

```
CULLMODE         = D3DCULL_NONE       (float version only)
ZENABLE          = TRUE
ZWRITEENABLE     = TRUE
ZFUNC            = D3DCMP_LESSEQUAL   (sub-rect overloads only)
TEXTUREHANDLE    = 0
DITHERENABLE     = TRUE               (sub-rect overloads only)
TEXTUREADDRESS   = D3DTADDRESS_WRAP
TEXTUREPERSPECTIVE = TRUE             (sub-rect overloads only)
TEXTUREMAG       = D3DFILTER_LINEAR   (sub-rect overloads only)
TEXTUREMIN       = D3DFILTER_LINEAR   (sub-rect overloads only)
SPECULARENABLE   = TRUE
COLORKEYENABLE   = FALSE
TEXTUREMAPBLEND  = D3DTBLEND_MODULATE
ALPHABLENDENABLE = TRUE
DESTBLEND        = D3DBLEND_INVSRCALPHA
SRCBLEND         = D3DBLEND_SRCALPHA
smRender.AlphaTestDepth = 60
TextureStageState[0] MINFILTER = D3DTFN_POINT   (then restored to D3DTFN_LINEAR after draw)
TextureStageState[0] MAGFILTER = D3DTFG_POINT   (then restored to D3DTFG_LINEAR after draw)
```

The point filter is set before draw and restored to linear after draw in the
same call. This means `dsDrawTexImage` draws with point (pixel-exact) filtering
but leaves the device in a linear-filter state for the next draw call.

The material is accessed as `smMaterial[Mat]` — this is the global flat
material array from smLib3d, **not** a per-material-group lookup. The texture
handle is fetched as `smMaterial[Mat].smTexture[0]->lpD3DTexture`.

### `dsTextLineOut` (`Drawsub.cpp:13`)

```cpp
int dsTextLineOut(HDC hdc, int x, int y, LPCTSTR lpszString, int nCount);
    // Wraps Win32 TextOut with dsDrawOffset adjustment applied.
```

Used in `HoLogin.cpp` and `sinItem.cpp` for GDI text rendering over the D3D
surface during menu and item info display.

### Call Sites

- `src/presentation/ui/login/HoLogin.cpp` — extensive use of `dsDrawTexImage` and
  `dsTextLineOut` for the character selection/creation screen.
- `src/game/items/sinItem.cpp` — `dsDrawColorBox` and `dsDrawTexImage` for item
  info tooltip boxes; `dsDrawOffsetArray` manipulation for widescreen offset.

---

## Particle Lifecycle Summary

```
Frame N:
  PlayParticle()         — tick all smPARTICLE[0..499]: update position/size/angle/material
  DynLightMain()         — decay all scDYNLIGHT[0..79]: reduce Power by DecPower

Before stage/char render:
  DynLightApply()        — feed live scDYNLIGHT into smRender.AddDynamicLight()

After main 3D render (or as a separate pass):
  DrawParticle(x,y,z,ax,ay,az)
     smRender.Init()
     SetCameraPosi()
     for each live smPARTICLE: AddFace2D()
     ClipRendFace() → GeomVertex2D() → RenderD3D()

Before terrain render (first render in frame):
  smBACKGROUND::Main()   — advance FadeShowCount
  smBACKGROUND::Draw()   — render sky cylinder via smObjBG->RenderD3D()

During 2D UI pass (after all 3D, inside separate BeginScene/EndScene):
  dsDrawColorBox / dsDrawTexImage   — render UI quads
  dsTextLineOut                     — render GDI text
```

---

## Non-Obvious Conventions and Gotchas

1. **`ANGCLIP == ANGLE_MASK == 4095`** (`smLib3d/smType.h:10`):
   `#define ANGCLIP ANGLE_MASK`. In `Particle.cpp:114`, SHINE1 angle is
   initialised as `((timeGetTime() - (Count<<4)) << 6) & ANGCLIP`. The `<<6`
   scale maps millisecond-space to angle-unit space; `& ANGCLIP` wraps to
   `[0, 4095]`. The same mask is applied in `Play()` at line 168. All angle
   arithmetic in `Particle.cpp` uses this 4096-unit circle.

2. **`smPARTICLE::MatFrame` is set to -1 but never read** (`Particle.cpp:69`).
   It appears to be a forward-planned animation-frame variable that was never
   wired into the render path. Do not rely on it.

3. **`scDYNLIGHT::Count` is declared but never assigned** (`Particle.cpp:331`).
   The field is present in the class but no method writes it. DEAD FIELD.

4. **`scDYNLIGHT::Set` receives a `type` parameter** (`Particle.cpp:343`) but
   stores it nowhere. The `type` value is lost immediately. DEAD PARAMETER.

5. **`smVectMatrix` has no observable output** (`makeshadow.cpp:107`). All
   computed values are local floats or stored in `fMat` which is itself local.
   The function returns `TRUE` regardless. This is test/scaffolding code.

6. **`CollisionLineVSPolygon` does not test point-in-triangle** after plane
   intersection (`makeshadow.cpp:274-291`). It only verifies that `t` is in
   `[0,1]` (the line segment parameter). A hit point outside the triangle's
   extents will still return `TRUE` if it lies on the plane within the
   segment's length. This is a confirmed code limitation, not a design
   assumption documented anywhere in the source. Because there are no call
   sites (only the self-test stub `mksInit` calls it), no caller ever added the
   required containment check.

7. **`smBACKGROUND::Draw` locks camera Y to `y/8`** (`pbackground.cpp:382`).
   The sky cylinder moves 8× slower vertically than the camera. This is
   intentional — it creates a subtle parallax without exposing the cylinder top.

8. **Sky cylinder's bottom ring is a degenerate cone** (`pbackground.cpp:196`):
   `ViewDist = 0` for `cntY == 0`, so all 16 bottom vertices share the same XZ
   origin. The bottom 16 triangles form a flat cone apex, preventing the visible
   gap at the bottom of the skybox.

9. **`dsDrawTexImage` switches point-filter before draw and restores linear
   after** but does **not** restore alpha blend, cull mode, or z-state. Callers
   after `dsDrawTexImage` must not assume any specific D3D render state — always
   reset explicitly.

10. **`smBACKGROUND::Init` does not handle all `FIELD_BACKIMAGE_*` values**.
    Constants from 0x0B onward (excluding the Fall series 0x11–0x13) are
    defined in `field.h` but absent from the `switch` in `pbackground.cpp`.
    Calling `Init` with those values is effectively a no-op for material
    creation, leaving `BGMatNum` uninitialised. Confirmed: there is no other
    code path in the available source that handles these sky types — no second
    `smBACKGROUND::Init` overload exists (`pbackground.h:19`) and no other
    renderer references these constants anywhere in the repository.

11. **UV seam at sector 15**: the face-building loop (`pbackground.cpp:262`)
    detects `cntX == 15` and corrects the rightmost UV to `256*4 = 1024` instead
    of 0, preventing a seam wrap artifact. Additional sub-texel bias (`±1` to
    UV values with `(u & 0xFF) == 0`) avoids sampling exactly on the texture
    boundary (`pbackground.cpp:268-273`).

12. **`Drawsub.cpp` and `particle.h` have no `#ifndef` header guards** — in the
    current state, including them twice in the same translation unit would
    produce duplicate declarations. In practice this is avoided by the include
    structure, but it is a latent bug.

---

## Client vs Server

All four subsystems covered here are **client-only**:

- `Particle.cpp` / `particle.h`: calls `smRender.AddFace2D`, `smRender.RenderD3D`, `smRender.SetCameraPosi`, `AddDynamicLight` — all rendering paths.
- `makeshadow.cpp`: pure float math; would compile on the server, but `mksInit` is never called and the other two functions are forward-declared only within the file. No server game code calls anything from this file.
- `pbackground.cpp`: calls `smOBJ3D::RenderD3D`, `smMATERIAL_GROUP`, `smRender.*` — all rendering paths.
- `Drawsub.cpp`: calls `renderDevice.DrawPrimitive` and Win32 `TextOut` directly.

None of these files contain `#ifdef _W_SERVER` guards. On the server build,
they should simply not be linked (or if they are, the renderer calls will fail
at runtime because `renderDevice` is never initialised).

---

## Cross-Links

- [engine/smlib3d-overview.md](smlib3d-overview.md) — `smRENDER3D`, `AddFace2D`,
  `AddDynamicLight`, `smOBJ3D::RenderD3D`, `smMATERIAL_GROUP`, `smFACE2D`,
  fixed-point conventions (`fONE`, `FLOATNS`, `FLOATDS`), clip flags
  (`SMCLIP_*`), and the per-frame render loop that these systems plug into.
- [engine/effects-hobaram.md](effects-hobaram.md) — the heavy-weight particle
  and effect system (`HoNewParticleMgr`, `cASSAEFFECT`, etc.) that supersedes
  `smPARTICLE` for all in-game skill/combat effects.
- [engine/effects-sinbaram.md](effects-sinbaram.md) — the sinbaram effect layer
  (`sINTER_EFFECT`, `sinAssaParticle*`) that also operates above `smPARTICLE`.
- `src/game/world/field.h:49-96` — `FIELD_BACKIMAGE_*` constants that select the sky type
  passed to `smBACKGROUND::Init`.
- `docs/gameplay/maps-fields.md` — documents `sFIELD::BackImageCode[3]` and
  how day/dusk/night sky types are chosen per field.
- `smSin.h` (removed; now `src/core/AngleTables.h`) — `ANGLE_360 = 4096`, `ANGLE_MASK = 4095` (= `ANGCLIP`),
  `GetSin[]`/`GetCos[]` lookup table pointers used in `Particle.cpp::Play`.
