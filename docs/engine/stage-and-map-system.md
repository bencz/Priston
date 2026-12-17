# Stage and Map System

## Purpose

The stage system is the engine's representation of the game world: terrain geometry, surface materials,
spatial partitioning for visibility and collision, baked and dynamic lighting, prop/dressing objects
(stage objects), and the camera-space visibility tables (`smMap3d`). Together these subsystems answer
three classes of queries at runtime:

1. **Rendering**: material/spatial batches submitted to the modern Vulkan
   renderer, with independent camera and shadow visibility.
2. **Collision / movement**: given a character's current and desired position, what is the floor
   height, and does the move path intersect a solid wall face?
3. **Prop animation**: advancing dressing objects (`Priston::World::StageObjects`) and submitting
   their native `smLib3d::Pose` instances to camera and shadow passes.

Terrain uses an immutable native `smLib3d::Model` with `AssetKind::Stage`, paired
with game-owned fixed-point collision in `Priston::World::Stage`. A stage can
contain multiple native meshes. Terrain collision and rendering use the rest
pose; independently animated props belong to `StageObjects`. The loader accepts
native SMD, FILE32 stage SMD and ASE source through `smLib3d::Load`.

## Active stage-rendering contract

The active client entry points `Priston::World::Stage::DrawStage`, `DrawStage2`
and `DrawOpeningStage` are implemented in `src/render/bridge/GameRenderDevice.cpp`.
`src/game/world/Stage.cpp` owns collision and stage lifetime; `field.cpp` owns the
game loading entry point. Native decoding belongs to `src/smLib3d/src`. These
sources compile in the existing engine/game targets, with no separate smLib3d
library target. Client and server use the same CPU collision implementation.

`STG_AREA::LoadStage` requests `Stage::Content::CollisionOnly`. Loading still
validates the complete native asset and constructs the same Q8 vertices, face
flags/planes, map rectangle and spatial index. After that construction succeeds,
the stage releases the source `Model`; normals, tangents, UVs, colors, textures
and other render data are not retained by the server map. The asset cache holds
a weak reference, so the last consumer releases that storage. This changes
retention, not file validation or collision arithmetic. Import/decode still
requires temporary source storage during loading.

`Content::Rendered` is the constructor, reset and `LoadStage` default. Client
terrain retains its native model for rendering and light submission. `Ready()`
reports completed collision construction in either mode; `Model()` can be null
for a ready collision-only stage. Rendering and light entry points require a
model and reject collision-only stages. Failed reset preserves the previously
published collision data and content mode.

The source-era structs and software visibility sections below describe the
FILE32 boundary and historical algorithms, not the active terrain GPU path.
Native memory layout is never the serialized layout.

### Geometry, visibility and ownership

`DrawModernStage` rejects an unready stage or unavailable render device, then
rejects cameras outside `MapRectangle()` expanded by `30*64*fONE`. The bridge
caches `StageMesh` and backend resources by stable `Stage*`, immutable model
identity and hidden-material mask. Reset/destruction invalidates the entry via
`SetStageReleaseCallback`. Captured frame resources retain their required GPU
versions and asset texture ownership independently of that cache entry.

`StageMesh::BuildFromAsset(model, directory, hiddenMaterialMask)` reuses the
native geometry/material decoding in `ActorFrameMesh::InitializeAsset`. It
filters disabled materials and `Material::renderFlags` against the mask. The
default `sMATS_SCRIPT_NOTVIEW = 0x0400` comes from the ASE `wall:` material script;
`smRender.dwMatDispMask` selects it in the game. A zero mask reveals these
surfaces and invalidates the GPU mesh cache. Collision separately uses
`Material::surfaceFlags & SurfaceSolid` (`0x01`); render-hidden walls still block
movement. The mask does not filter by texture filename.

`RenderDevice::PreloadStage` loads the stage and current props' material images,
including animation frames, through `ModernRenderSystem::PreloadAssetTextures`.
Requests are deduplicated by native texture index and usage within each model.
It does not build geometry, evaluate poses, upload vertex/index buffers, begin
a frame or submit a draw. The existing stage/prop bridge entries own the image
leases until their release callbacks run; first draw prepares geometry and
acquires the resource's normal leases from the same texture cache. Missing
images report failure while other preload requests continue. CPU collision
remains available. Backend caches own decoding, residency and frame pins.

Depth-writing surfaces authored as `SMMAT_BLEND_NONE` or `SMMAT_BLEND_ALPHA`,
with zero Transparency and no render-latter flag, use 512-world-unit XZ cells
in addition to their material batch key. The key sums the three rest-pose
render-vertex X (and Z) coordinates in binary64, divides by `3*512` and
truncates toward zero. A triangle belongs to one centroid cell; it is not
subdivided and its bounds still include all three corners. Other blend/late
surfaces preserve material grouping. The shared batch bounds drive camera
clipping, light selection and shadow clipping. In particular, ALPHA does not
mean a terrain surface is geometrically transparent: it is also a common
default material code for opaque floors.

Batch order is the order in which each (material, cell, secondary UV) key first
appears in the material runs; a batch keeps its triangles in source order. A
merged native 2048-unit batch draws its first cell's triangles, then those of
its later cells in order. The build is linear: `InitializeAsset` shares corners
within a material run through a per-vertex slot array stamped with the run's
generation, reserves every output once and evaluates each binding's UV rotation
once per run; terrain assigns each triangle a bucket, then places the index
triples with a counting sort and takes over the rest-pose vertex array.

`DrawStage` submits the static mesh and stage objects; `DrawStage2` submits only
the static mesh. The game calls the latter, draws lens sprites, then explicitly
calls `Objects().Draw`. Opening stages use explicit frame-step submission.
Stage-object submission must not depend on `MapPosi*`: modern terrain rendering
does not populate those software scanlines. See the prop lifecycle below.

### Static stage versus model lighting

The bridge preserves fixed-point authored vertex light but performs local-light
selection and shadow visibility in `src/render`. Ordinary dynamic emitters add
light. Models receive the positive term from `DYNAMIC | OBJ` entries, while
the static stage excludes the object-light pool. This receiver policy does not
guarantee that every asset baked the corresponding light: FILE32 preserves its
stored colors, and native ASE import bakes only its static lights. Existing
baked vertex illumination is neither added again nor
subtracted, so these emitters cannot dynamically shadow their baked glow on
static floors/walls. SMD does not store separable bake layers. See
[interior torches](lighting-and-shadows.md#interior-torches-and-baked-stage-receivers)
for the asset counts, receiver split, limits and shader-mode behavior.

### Field asset bindings

Field codes come from `src/game/world/fields`, not from an inferred filename:

| Field | Definition | Static stage request | Additional model requests |
|---:|---|---|---|
| 13 | Dungeon1.cpp | `dungeon/dun-1.ase` | `dungeon/dun-1-wheel.ase` |
| 14 | Dungeon2.cpp | `dungeon/dun-2.ase` | No AddStageObject entries |
| 23 | Dungeon5.cpp | `dungeon/dun-5.ase` | `dungeon/dun-5-ani-01.ASE` through `-22.ASE` |
| 33 | Castle.cpp | `castle/castle.ase` | `wf_gate_ani.ASE`, `crystal_ani01.ASE` through `06.ASE` in that directory |
| 36 | Boss.cpp | `Boss/Boss.ASE` | No AddStageObject entries |

These are requests relative to the field asset root; existing SMD binaries are
resolved by the loader. An ASE request does not imply the runtime needs to parse
an ASE text file or that a missing `.ase` means its `.smd` failed to load.
Fields 13/23 use DUNGEON policy; field 33 uses CASTLE and field 36 DUNGEON.

---

## Key Files

| Path | Responsibility |
| --- | --- |
| `src/game/world/Stage.h`, `Stage.cpp` | Native asset ownership, Q8 collision projection, spatial index, query scratch and lifetime callbacks. |
| `src/game/world/StageObjects.h`, `StageObjects.cpp` | Native prop instances, authored placement and per-instance playback. |
| `src/game/world/field.cpp` | `LoadStage` and `LoadStageObject` through the existing immutable asset cache. |
| `src/assets/models/PatternCache.cpp` | Path normalization, cache lifetime, import role and ASE bake settings. |
| `src/smLib3d/src/ImportVersion1.cpp` | Explicit little-endian FILE32 geometry, material, UV, collision-plane and light decoding. |
| `src/smLib3d/src/ImportAse.cpp` | ASE terrain coordinate/UV conversion, material scripts, collision normals and vertex-light baking. |
| `src/smLib3d/src/Library.cpp`, `Binary.cpp` | Asset lookup, migration publication, native chunk reader/writer and source cache checks. |
| `src/render/scene/AssetMesh.cpp` | Native stage mesh decoding and material/spatial batching. |
| `src/render/bridge/GameRenderDevice.cpp` | Stage upload/preload, camera/shadow submission and cache retirement. |
| `src/render/scene/RenderMath.cpp` | Shared viewport, projection-center and distance-color state used by retained geometry and projected effects. |
| `src/core/GameUnits.h`, `GameMath.cpp` | Q8 game units, fixed matrices, angle math and collision-plane construction. |

---

## Core Types and Structs

### Native terrain state (`src/game/world/Stage.h`)

| Member/API | Type and invariant |
| --- | --- |
| `Model()` | `shared_ptr<const smLib3d::Model>` with `AssetKind::Stage` for rendered content; null after successful collision-only construction. Immutable asset data can be shared; query state cannot. |
| `Directory()` | Resolved texture root from the existing asset cache. |
| `Ready()` | True after successful collision construction/publication in either content mode; independent of retained render data. |
| `MapRectangle()` | Signed Q8 `RECT`, using `authoredBounds + origin` when available, otherwise all rest-pose positions. It is independent of visible render bounds. |
| `Objects()` | Directly owned `StageObjects`, retaining prop insertion order and stable addresses. |
| `vertices_` | Q8 `POINT3D` positions produced by rest-pose skinning and checked `WorldToFixed` conversion (truncate toward zero). |
| `faces_` | Three native 64-bit indices, signed plane coefficients and `solid`, `water`, `ice` flags per triangle. |
| `cells_`, `cellFaces_` | 256 by 256 compressed cell ranges plus native face indices; counts are `size_t`, not FILE32 `WORD`. |
| `queryFaces_`, `faceEpoch_` | Instance-owned scratch and duplicate suppression. Epoch starts at one; wrap clears stamps and restarts at one. |
| `polyHeightCache_` | Lazily allocated per-face integer edge slopes, invalidated by complete stage reset. |
| `WaterHeight()` | Q8 result of the most recent ready `CheckNextMove`; `noHeight=-32767` if no water was found. |
| `stepHeight` | Process-role setting: default `10*fONE`, server initialization sets `20*fONE`. Acceptance uses strict `<`. |
| `OccupancyQuery` | `bool (*)(int,int,int)` supplied by actor movement. True means occupied. Terrain does not depend on character globals. |

Construction rejects a null/wrong-kind model, positions or lights outside the
game's signed fixed-point range, invalid transformed collision planes, and a
collision grid exceeding its element budget. Authored planes are inward Q15
coefficients stored as native doubles divided by 32768, not unit normals.
Rigid transforms use inverse-transpose coefficients without normalization;
authored planes with skinning or a singular rigid transform are rejected.
Absent planes are constructed from Q0-truncated vertex positions through
`SetNormal`. Rendering normals remain a separate outward, normalized stream.

`Reset` constructs a complete replacement before retiring the old GPU cache and
swapping CPU state; failure preserves the old ready stage and props. Destruction
retires stage resources before members release. The replacement's discarded
props run their own retirement callbacks. Queries and resets are game-thread
operations; instance-local scratch does not imply concurrent access to one
stage is supported (the fixed-point math also has shared `GeoResult_*` state).

### Source-era records at the FILE32 boundary

The following tables retain the meanings of old source fields for interpreting
existing files. They are not the members or ownership model of `World::Stage`.
The importer reads explicit offsets and converts to native arrays. Full byte
offsets and packing are specified in [SMD/SMB format](smd-smb-format.md).

### `smSTAGE_VERTEX` (`smType.h:300–311`)

Disk size: 28 bytes (`smSTAGE_VERTEX_FILE32` in `smFileFormat.h`). Runtime
`lpRendVertex` is a native pointer, so do not use native sizeof for disk I/O.

| Field | Type | Meaning |
|---|---|---|
| `sum` | `DWORD` | Frame-draw stamp; when `== SumCount` the vertex transform result is already cached in `lpRendVertex`. |
| `lpRendVertex` | `smRENDVERTEX*` | Pointer into the renderer's transformed-vertex pool; set during `InitStageMesh`. Serialized as a 32-bit value (ignored on load). |
| `x`, `y`, `z` | `int` | World-space fixed-point position. One unit = `1/fONE` = `1/256` of a game unit (`fONE = 256`, `FLOATNS = 8`, `smType.h:21-22`). |
| `sDef_Color[4]` | `short[4]` | Pre-baked vertex colour in RGBA order (indices: `SMC_B=0`, `SMC_G=1`, `SMC_R=2`, `SMC_A=3`). Set by `SetVertexShade()` and `AddVertexLightRound()`. Values may exceed 255 when point lights accumulate (clamped to 360 in `AddVertexLightRound`, `smStage3d.cpp:1355–1357`). |

**Initialization defaults** (`AddVertex`, `smStage3d.cpp:1055–1057`): R=G=B=A = 255.

### `smSTAGE_FACE` (`smType.h:315–325`)

Disk size: 28 bytes (`smSTAGE_FACE_FILE32`). Runtime `lpTexLink` is a native
pointer; its width is not the serialized width.

| Field | Type | Meaning |
|---|---|---|
| `sum` | `DWORD` | Frame-draw stamp; face is skipped by `RenderGeom` if `face->sum == SumCount`. |
| `CalcSum` | `int` | Separate stamp for collision-query deduplication (`MakeAreaFaceList`). Uses `CalcSumCount` rather than `SumCount`, allowing collision queries in the same frame without re-submitting faces. |
| `Vertex[4]` | `WORD[4]` | Indices into the `Vertex[]` array. `Vertex[0..2]` = triangle corners; `Vertex[3]` = material index into `smMaterial[]`. |
| `lpTexLink` | `smTEXLINK*` | Head of the UV/texture chain for this face (may be `NULL`). On save, stored as a raw pointer; on load, fixed up relative to the new `TexLink` base address (`smStage3d.cpp:2439–2446`). |
| `VectNormal[4]` | `short[4]` | Face normal (cross product of edges), scaled to ±32767. Components: `[0]=nx, [1]=ny, [2]=nz`. Set during `SetVertexShade()` via `SetNormal()`. Used by `GetPlaneProduct()` for plane-side tests. |

### `smTEXLINK` (`smType.h:178–182`)

Disk size: 32 bytes (`smTEXLINK_FILE32`). Runtime texture/next pointers are native.

| Field | Type | Meaning |
|---|---|---|
| `u[3]`, `v[3]` | `float` | UV coordinates for the three triangle vertices. **Stage V-convention**: stored as `v = -v_ase` (negated, NOT `1-v`; see `ase-to-smd-conversion.md:283`). |
| `hTexture` | `DWORD*` | Pointer to the D3D texture handle (runtime only; zero/ignored in files). |
| `NextTex` | `smTEXLINK*` | Linked-list pointer to additional UV/texture sets on the same face (multitexture). Patched on load. |

### `smLIGHT3D` (`smType.h:124–130`)

Size: 28 bytes (validated by `F_LIGHT3D` in `smd_format.h:299`).

| Field | Type | Meaning |
|---|---|---|
| `type` | `int` | Light type flags: `smLIGHT_TYPE_DYNAMIC (0x80000)`, `smLIGHT_TYPE_NIGHT (0x00001)`, `smLIGHT_TYPE_LENS (0x00002)`, `smLIGHT_TYPE_PULSE2 (0x00004)`, `SMLIGHT_TYPE_OBJ (0x00008)`. |
| `x`, `y`, `z` | `int` | World-space position (fixed-point `* fONE`). |
| `Range` | `int` | Influence radius (fixed-point). |
| `r`, `g`, `b` | `short` | Light colour components 0–255. |

Dynamic lights (type & `smLIGHT_TYPE_DYNAMIC`) are stored via `InitDynLight` / `AddDynLight`. Static lights are baked into vertex colours during load via `AddVertexLightRound`.

### `smSTAGE3D` (`smStage3d.h:12–167`)

The source-era serialized class record; active terrain ownership is described above.

| Field | Type | Meaning |
|---|---|---|
| `Head` | `DWORD` | Validity flag. Must be `TRUE` before `DrawStage` or `CheckNextMove` will execute. Set to `FALSE` at start of `SaveFile`; set to `TRUE` by callers after `LoadFile` or `smSTAGE3D_ReadASE` returns. |
| `StageArea[256][256]` | `WORD*[256][256]` | Spatial index: each entry is a pointer into `lpwAreaBuff`, or `NULL`. `StageArea[x][z][0]` = face count; `StageArea[x][z][1..n]` = face indices into `Face[]`. Cells are 64 world units per axis (`64*fONE = 16384` Q8 units). |
| `AreaList` | `POINT*` | Temporary scratch buffer of cell coordinates used during `SetupPolyAreas()`. Allocated and deleted internally; not persisted. |
| `AreaListCnt` | `int` | Count of entries currently in `AreaList`. |
| `MemMode` | `int` | Memory mode flag (lighting). Currently always 0. |
| `SumCount` | `DWORD` | Render-frame stamp, incremented at start of each `DrawStage` call. Used to skip already-submitted faces and vertices. |
| `CalcSumCount` | `int` | Separate collision-query stamp, incremented after each `MakeAreaFaceList` call. |
| `Vertex` | `smSTAGE_VERTEX*` | Flat vertex array, `nVertex` elements. |
| `Face` | `smSTAGE_FACE*` | Flat face array, `nFace` elements. |
| `TexLink` | `smTEXLINK*` | Flat UV-link array, `nTexLink` elements (up to `nFace * 4` allocated). |
| `smLight` | `smLIGHT3D*` | Dynamic light array, `nLight` elements. |
| `smMaterialGroup` | `smMATERIAL_GROUP*` | Owns the material table for this stage. |
| `StageObject` | `smSTAGE_OBJECT*` | Historical heap-owned prop container; this pointer is not reconstructed by native import. |
| `smMaterial` | `smMATERIAL*` | Shortcut pointer `== smMaterialGroup->smMaterial`. |
| `nVertex`, `nFace`, `nTexLink`, `nLight` | `int` | Array sizes. |
| `nVertColor` | `int` | Count of vertices with explicit colour input (tracking only). |
| `Contrast` | `int` | Contrast divisor used in `SetVertexShade()`. Default `DEFAULT_CONTRAST = 300` (`smType.h:40`). |
| `Bright` | `int` | Brightness addend used in `SetVertexShade()`. Default `DEFAULT_BRIGHT = 160` (`smType.h:41`). |
| `VectLight` | `POINT3D` | Directional light vector for baked shading. Default `(fONE, -fONE, fONE/2)` i.e. `(256, -256, 128)` (`smStage3d.cpp:365–367`). |
| `lpwAreaBuff` | `WORD*` | Flat backing buffer for all `StageArea` cell arrays. One contiguous allocation; individual `StageArea[x][z]` pointers point into this buffer. |
| `wAreaSize` | `int` | Total element count of `lpwAreaBuff`. |
| `StageMapRect` | `RECT` | Axis-aligned bounding rectangle of the stage in fixed-point world space (left=minX, right=maxX, top=minZ, bottom=maxZ). Computed incrementally in `AddVertex`. Used for early-out in `DrawStage`. |

**Constructor defaults** (`smStage3d.cpp:362–379`):

```
VectLight = (fONE=256, -fONE=-256, fONE/2=128)
Bright    = 160      (DEFAULT_BRIGHT)
Contrast  = 300      (DEFAULT_CONTRAST)
Head      = FALSE
smLight   = NULL, nLight = 0
MemMode   = 0
```

### Native prop state (`src/game/world/StageObjects.h`)

`Priston::World::StageObject` is noncopyable and owns the following runtime state;
none of these native C++ records is serialized directly.

| Field/API | Type | Contract |
| --- | --- | --- |
| `Model()` | `shared_ptr<const smLib3d::Model>` | Validated immutable geometry, embedded hierarchy/animation, materials and textures. Shared references do not share pose evaluation. |
| `pose_` | `smLib3d::Pose` | Per-instance animation evaluation and skinning state; authored Y-up world units. |
| `Directory()` | `filesystem::path` | Texture root returned by the existing asset loader; not re-derived from a material filename. |
| `Anchor()` | `POINT3D` | Authored reference point plus asset origin, converted to signed Q8 game coordinates. Used for render scaling and light/shadow anchoring, not added to every mesh. |
| `frameTicks` | `int` | Mutable 4800-tick/s asset timeline. Elapsed-time stage playback advances two ticks/ms. |
| `DurationTicks()` | `int` | `ceil(firstClip.duration * 4800)`, zero without an animation. Durations exceeding signed game range are rejected. |
| `lastUpdate_` | `uint32_t` | Previous draw timestamp in milliseconds; subtraction preserves clock wrap. |

`Priston::World::StageObjects` owns a vector of unique instances, limited to
`capacity = 1024`. `Objects()` exposes a const collection for ordered traversal;
each instance remains mutable for playback. Insertion preserves object order and
stable instance addresses. There is no prop spatial hash, linked-cell list or
serialized pointer table. Render batch bounds provide visibility separately from
the terrain collision grid. `LoadStageObject` remains with field loading in
`field.cpp`, while this runtime representation compiles with the shared engine.

### Projection state and historical camera scanlines

`RenderMath.h/.cpp` owns `MidX`, `MidY`, `viewdistZ`, `ViewPointLen`,
`ccDistZMin`, `ccBackColor`, `smBackColor` and the direct-screen `AddDepthZ`.
Viewport extent (`smViewportWidth/Height`, initially 640/480) is independent of
the movable projection center. `smSetViewportSize` accepts only positive extents.
Both retained and projected geometry consume this shared state. Integer angle
wrapping (`GetRadian`) belongs to `core/GameMath` and remains `Rad & ANGLE_MASK`.

The former `smMap3d.cpp/.h` and its scanline/corner-ray tables have been removed.
The definitions below record the old table layout and constants for the
historical visibility algorithm; only the projection/color variables listed
above remain runtime state. Native terrain batches use bounds/clip-volume tests:

```cpp
// smMap3d.cpp:5-8
int MidX    = 640/2;    // screen centre X (pixels)
int MidY    = 480/2;    // screen centre Y (pixels)
int viewdistZ = 640/2;  // perspective divisor
int ZDivision = 640/4;

// smMap3d.cpp:44-45
int ViewPointLen = 38*SizeMAPCELL;              // far-clip distance = 38*64 = 2432 world units
int ccDistZMin   = ViewPointLen - 20*SizeMAPCELL; // fog start = 1152 world units

int CameraX, CameraY, CameraZ;           // camera position in integer (not fixed-point) world units
int CameraAngX, CameraAngY, CameraAngZ;  // camera angles (engine units, 0–4095)

// Frustum corner projections (cell coordinates), 256-entry per row/column
int MapPosiLeft[256];
int MapPosiRight[256];
int MapPosiTop;
int MapPosiBot;

// Four corner rays of the view frustum
int VRad_X[4] = { RAYCLIP_ANGLE, RAYCLIP_ANGLE, -RAYCLIP_ANGLE, -RAYCLIP_ANGLE };
int VRad_Y[4] = { RAYCLIP_ANGLE, -RAYCLIP_ANGLE, -RAYCLIP_ANGLE, RAYCLIP_ANGLE };
```

`RAYCLIP_ANGLE = ANGLE_45 + ANGLE_1 = 512 + 11 = 523` (engine angle units where `ANGLE_360 = 4096`,
so `ANGLE_45 = 512`, `ANGLE_1 = 4096/360 ≈ 11`). This defines the half-angle of the frustum.
`RAYCLIP_ADD = 5` (extra cell margin applied after projection, `smMap3d.cpp:203`).

`SizeMAPCELL = 64` (`smType.h:31`) — each spatial cell is 64 integer world units on a side. Integer
world units are the fixed-point values divided by `fONE = 256`.

### `smLINE3D` (`smType.h:155–158`)

```cpp
struct smLINE3D {
    POINT3D sp;  // start point
    POINT3D ep;  // end point
};
```

Used by `CheckNextMove` to pass the set of probing rays for wall collision.

---

## Stage File Formats and Decoding

The native chunk format and its independent reader/writer contracts are defined
in [native SMD/SMB format](smd-smb-v2-format.md). Native writers serialize counts,
indices and numeric fields explicitly; they do not write `Stage`, `Model` or
native pointer layouts. The game loader can publish converted native SMD and
texture files under its configured migration policy.

FILE32 stage input accepts the `SMD Stage data Ver 0.72` and `0.73` signatures.
The old layout is little-endian with fixed source sizes:

```
smDFILE_HEADER             556 bytes, including the 24-byte signature
smSTAGE3D_FILE32         262260 bytes, including the 256*256*4-byte cell markers
material group/table       present according to header material count
stage vertices             nVertex * 28 bytes
stage faces                nFace * 28 bytes
texture links              nTexLink * 32 bytes
lights                     nLight * 28 bytes
optional source cell data  per populated cell: int32 length, uint16[length]
```

`ImportVersion1::ReadStage` bounds-checks the consumed geometry/material/UV/light
records and face indices. Saved UV addresses are translated relative to the
saved TexLink base to obtain validated link indices; native arrays contain no
relocated raw pointers. Saved cell pointers, runtime stamps and `Head` do not
control runtime validity. Trailing source cell data is not consumed or validated;
the game reconstructs the grid from geometry. Do not claim validation of that
unused tail from a successful native import.

Positions are signed Q8 divided by 256. Face normals are signed I16 coefficients
at face offsets 20/22/24 divided by 32768, preserved separately from outward
shading normals. Vertex BGRA signed I16 fields become native RGBA divided by 255;
negative and overbright source values remain representable. Authored minimap
rectangle fields at stage offsets 262244/262248/262252/262256 are divided by 256;
Y bounds include all source vertices, including unreferenced vertices. Material
index is the fourth U16 of the source face, not a fourth corner.

Light positions are Q8; RGB values are signed I16 divided by 255. The stored
I32 `Range` is represented as `native.range = Range/65536`. Game light submission
reconstructs `Range` with `WorldToFixed(native.range*256)`; changing this to a
single factor of 256 changes the original lamp behavior. For source-light tags,
ASE range tokens and baking formulas see the native format reference.

---

## Stage Load Pipeline

### Asset lookup, import and cache

`Priston::World::LoadStage(stage, path, lighting)` in `field.cpp` requests
`Assets::LoadModel(..., ImportRole::Stage, lighting)`, then calls `Stage::Reset`.
It catches decode/construction errors, logs them and returns false. An existing
stage retains its former state if replacement fails; a new stage stays unready.

`PatternCache` serializes its weak immutable-model cache with its existing mutex,
normalizes paths through `Platform::NormalizeAssetPath`, supplies the current
working directory as content root and forwards `AseStageLighting`. Cache keys
include role, path, skeleton and the five stage bake inputs. The game requests
`MigrationPolicy::Upgrade`, no source backup and preservation of missing texture
references. A successful game load can therefore rewrite old asset/cache files;
read-only tooling must explicitly select `MigrationPolicy::ReadOnly` and disable
texture migration when required.

`smLib3d::Load` resolves sibling SMD for ASE requests, identifies native or FILE32
bytes, or parses ASE when source import is needed. Native ASE cache freshness
includes the bake revision and direction XYZ, brightness and contrast. Binary
assets retain their stored vertex lighting rather than being rebaked with the
caller settings. Exact signatures, cache dependency hashes, backup/publication
ordering and failure effects belong to [the native format reference](smd-smb-v2-format.md).

### ASE geometry and lighting

Stage source positions use `x=trunc(ASE.x*256)/256`,
`y=trunc(ASE.z*256)/256`, `z=trunc(ASE.y*256)/256`. Mesh positions are already in
world space; stage import does not apply `NODE_TM` a second time or filter a
nonempty geometry node merely because its name begins with `Bip`. Stage V is
`-sourceV`, whereas model V uses `1-sourceV`. UV seams and corner normals split
render vertices only after source-topology color/normal baking.

`ImportAse` owns material scripts, inward collision planes, directional color,
transparency and static point-light baking. Untagged static lights bake into
vertex colors; dynamic-tagged lights remain runtime records. The detailed
integer formulas, global lightmap bypass, intensity quantization and range-token
scales are specified in [ASE stage baking](smd-smb-v2-format.md). Defaults are
direction `(256,-256,128)`, brightness 160 and contrast 300.

### Client and server integration

`AddLoaderStage` in `ActorLoading.cpp` fills the existing loader slot and calls
`CreateLoaderThread`; that function currently invokes `smLoaderThreadProc`
synchronously (the thread-creation branch is commented). The load branch passes
`smConfig` bake inputs, preloads texture images when a device exists and sets the
slot result on CPU-load success. `AddLoaderStage` returns the queue sequence,
not a success boolean. Field callers use `Ready()` to detect load failure.

`LoadStageFromField` and `LoadStageFromField2` in `app/playmain.cpp` preserve the
two field slots (`smGameStage[2]`), existing field reuse/retirement order and
subsequent ordered prop loads. They preload again after props are attached.
A neighbouring field approached through a gate is not loaded in the game loop:
`RequestStageFromField` builds its stage (`LoadStage` with the same bake inputs,
then its props) on a job, one at a time; a request for another field waits for
and drops the previous one. `FieldMain` calls `MainPendingStage(false)` every
frame, which on the game thread reads the new textures (`ReadTextures`), asks
the device for them (`PreloadStage(stage, false)`) and publishes the stage into
its slot (`PublishStage`) only once they are resident. `LoadStageFromField` of
a requested field waits for its job and its textures instead of loading it
again; a stage whose reference field left the slots meanwhile is released. A
stage without a model (still on its job) never calls the renderer's release.
Opening and login loaders use default bake settings; opening also attaches its
camera and prop resources. Server `STG_AREA::LoadStage` uses the same native CPU
loader with defaults, then performs its existing spawn/configuration loading;
it does not need a GPU device. Runtime paths remain relative to the client or
server asset directory.

---

## `Stage::BuildCells()` — Spatial Index Construction

The game rebuilds a 256 by 256 grid from rest-pose collision triangles. For each
face, compute the inclusive XZ vertex AABB in Q8 and shift each bound by 14:

```
left = min(x0,x1,x2) >> (FLOATNS+6); right = max(x0,x1,x2) >> 14
top  = min(z0,z1,z2) >> (FLOATNS+6); bottom = max(z0,z1,z2) >> 14
cell = (z & 255)*256 + (x & 255)
```

One cell is `64*fONE=16384` Q8 units, or 64 world units. Enumerate X first, then
Z, both inclusive. The source per-face limit of 65536 cell visits is retained,
including duplicate wrapped incidences when a face spans more than one grid
period. The total incidence array is bounded by `smLib3d::Limits{}.elements`
(64 million); exceeding it fails stage construction.

Construction enumerates the same visits twice without an intermediate list:
the first pass counts each cell's incidences, a prefix sum turns the counts
into `Cell::first`, and the second pass fills `cellFaces_` in source
face/insertion order using per-cell cursors. Vertex and face arrays are
reserved to their exact totals before the rest-pose projection. It never uses a pointer as a count or truncates a face index
to U16. No triangle/cell overlap refinement is applied beyond the AABB.

Masking wraps at 256 cells (16384 world units). This is address aliasing, not a
world-position wrap: stored vertices retain their original signed coordinates.
Queries subsequently apply the original height/intersection tests. Render
visibility uses separate native batch bounds, not this grid or `MapPosi*`.

---

## Historical Software Visibility Math — `MakeMapTable()`

`MakeMapTable()` (`smMap3d.cpp:192–373`) computes the set of visible spatial cells from the current
camera, storing results in `MapPosiLeft[256]`, `MapPosiRight[256]`, `MapPosiTop`, `MapPosiBot`.
They were the iteration range for software terrain/prop rendering. The active
modern path uses neither this function nor its tables, which have been removed;
GPU camera/light batch clipping is described above.

### Algorithm

The camera frustum is approximated by four corner rays offset from the camera direction by
`±RAYCLIP_ANGLE` in both X and Y. For each of the four corners:

1. `GetMapPoint(i)` (`smMap3d.cpp:143`) computes the cell coordinate where corner ray `i`
   intersects the terrain plane (y = 0). It uses the camera pitch (`CameraAngX`), yaw (`CameraAngY`),
   and the view distance `ViewPointLen`. If the ray is below the horizon
   (`|SideLen| > ViewLength` or `SideLen < 0`), it clips to the far plane.
2. Results are stored in `ViewPosi_X[4]` and `ViewPosi_Y[4]`.
3. Corner swapping: if exactly two adjacent corners project behind the camera (`ViewLenFlag2 == 2`),
   those two corners are swapped to maintain convex ordering.
4. An inward margin of `RAYCLIP_ADD = 5` cells is subtracted from the near side and added to the
   far side in both X and Z directions, using the camera's forward and side vectors.

### Left/Right Table Construction

Corners are sorted by `ViewPosi_Y` (Z-axis, ascending). The sorted order defines the scan-line
traversal. Two boundary walks (left and right) trace the quadrilateral edges in opposite winding
orders, writing `MapPosiLeft[z & 0xFF]` and `MapPosiRight[z & 0xFF]` for each integer Z row
between `MapPosiTop` and `MapPosiBot`.

The result is a scan-line coverage table in **cell space**, indexed modulo 256 (the cell index
wraps). Rows are valid only for `z` in `[MapPosiTop, MapPosiBot)`.

### Camera Height Adjustment (`DrawStage`, `smStage3d.cpp:2117–2118`)

Before calling `SetViewLength()` / `SetViewRadian()` / `MakeMapTable()`, the camera Y is adjusted:

```cpp
CameraY = (y >> FLOATNS) - 1500;   // = integer_y - 1500
if (CameraY < 400) CameraY = 400;
```

This lowers the effective camera height for map table calculations by 1500 integer units (≈ 375000
fixed-point units), clamped to a minimum of 400. The effect is to tilt the projected frustum
footprint slightly forward, increasing visible area ahead of the camera.

### Camera Angle Clamping (`DrawStage`, `smStage3d.cpp:2126–2128`)

```cpp
if (CameraAngX > ANGLE_90)
    CameraAngX = ANGLE_360 - CameraAngX;
```

Downward camera angles (`CameraAngX > ANGLE_90`, i.e. pointing below horizontal) are reflected
back into the upward half. This prevents the map table from computing degenerate projections when
the camera pitches down steeply.

### View Distance

`ViewPointLen = 38 * SizeMAPCELL = 38 * 64 = 2432` world units (integer space). The far clip for
fog begins at `ccDistZMin = ViewPointLen - 20 * SizeMAPCELL = 1152` world units.

These values can be extended by `smRENDER3D::SetGameFieldViewStep` (in `smRend3d.cpp:353`):
```cpp
ViewPointLen = (38 + step) * SizeMAPCELL;
ccDistZMin   = ViewPointLen - (20 + step/4) * SizeMAPCELL;
```

---

## Legacy Software Stage Rendering Reference

The following algorithm describes the earlier CPU geometry path. Current
DrawStage/DrawStage2 are bridge methods with the contracts stated above; do not
restore this traversal as a prerequisite for modern stage props.

### `DrawStage(x, y, z, angX, angY, angZ, eRotMatrix)` (`smStage3d.cpp:2099`)

Entry point for rendering the stage each frame.

1. Guard: `if (!Head) return 0` — silently no-ops if stage not ready.
2. `SumCount++` — advance frame stamp.
3. **Coarse bounds check** (`smStage3d.cpp:2107–2110`): if the camera position is outside the
   stage's `StageMapRect` extended by `STAGE_RECT_LIMIT = 30*64*fONE`, skip entirely
   (constant defined at `smStage3d.cpp:2096`):
   ```cpp
   #define STAGE_RECT_LIMIT  (30*64*fONE)   // = 30 * 64 * 256 = 491520 fixed-point units
   ```
4. Compute integer camera position and angles; apply Y adjustment and angle clamping (above).
5. `SetViewLength()` → copies `ViewPointLen` to `ViewLength[4]`.
6. `SetViewRadian()` → sets `ViewRad_X[4]` and `ViewRad_Y[4]` corner angles.
7. `MakeMapTable()` → builds `MapPosiLeft`, `MapPosiRight`, `MapPosiTop`, `MapPosiBot`.
8. If `MakeMapTable` succeeds: set camera in `smRender` (either with `eRotMatrix` or euler angles),
   call `RenderGeom()` then `smRender.RenderD3D()`.
9. Call `StageObject->Draw(x, y, z, angX, angY, angZ)`.

`DrawStage2` (`smStage3d.cpp:2171`) is identical but has an additional tighter bounds check
(`STAGE_RECT_LIMIT2 = 240*64*fONE`) and does **not** call `StageObject->Draw()` — it renders
geometry only, for secondary/wall stages.

`DrawOpeningStage` (`smStage3d.cpp:2238`) is used for cut-scene/opening sequences; it calls
`StageObject->DrawOpening(x, y, z, angX, angY, angZ, FrameStep)` instead of normal draw.

### `RenderGeom()` (`smStage3d.cpp:2037`)

Iterates the visible cell range and submits faces to the renderer:

```cpp
smRender.InitStageMesh(Vertex, SumCount);   // initialise vertex transform pool

for (h = MapPosiTop; h < MapPosiBot; h++) {
    x1 = MapPosiLeft[h & 0xFF];
    x2 = MapPosiRight[h & 0xFF];
    // swap if needed
    for (w = x1; w < x2; w++) {
        if (StageArea[w & 0xFF][h & 0xFF]) {
            for each face index in StageArea[w&0xFF][h&0xFF]:
                if (face->sum != SumCount)
                    smRender.AddStageFace(face);
        }
    }
}
smRender.ClipRendFace();   // clip all submitted faces
smRender.GeomVertex2D();   // project clipped vertices to screen space
```

The `face->sum != SumCount` check prevents a face from being submitted more than once per frame
(faces often span multiple cells). Faces previously flagged for special handling (`CheckFace`)
were formerly excluded here but this guard is now removed (commented out).

If `smMaterialGroup` is present, `smRender.SetMaterialGroup(smMaterialGroup)` is called first to
configure the material table.

---

## Stage Lighting

### Baked Directional Light — `SetVertexShade(isSetLight)` (`smStage3d.cpp:1192`)

Computes and stores per-vertex RGBA in `sDef_Color[4]`. Called once after loading, before saving
the `.smd` cache.

**Equation** (`smStage3d.cpp:1262–1276`):

```
For each vertex:
    averaged_normal = sum of face normals / face_count    (unweighted average)
    gShade = dot(averaged_normal, VectLight) >> FLOATNS
    gShade /= Contrast      // (DEFAULT_CONTRAST = 300)
    gShade += Bright        // (DEFAULT_BRIGHT = 160)

    R = (vertex.R * gShade) >> 8
    G = (vertex.G * gShade) >> 8
    B = (vertex.B * gShade) >> 8
    A = 255
```

`VectLight` defaults to `(256, -256, 128)` in fixed-point. The dot product is in fixed-point space;
`>> FLOATNS` (= `>> 8`) normalises it to integer range. The result `gShade` acts as a multiplier:
`gShade = 160` at a 90° face gives full vertex colour; `gShade < 160` darkens, `gShade > 160`
brightens (capped by `sDef_Color` field range which can hold values > 255).

When `isSetLight = FALSE` (light-mapped stages, `s_bLightMapStage = TRUE`), the shading step is
skipped and vertex colours from the ASE vertex colour map are preserved unmodified.

**Transparency pass** (`smStage3d.cpp:1282–1293`): after shading, for each face whose material has
`Transparency > 0`, all three of its vertices get:
```
vertex.A = 255 - (BYTE)(Transparency * 255)
```
This modifies the alpha stored in `sDef_Color[SMC_A]`.

### Static Point Lights — `AddVertexLightRound(LightPos, r, g, b, Range)` (`smStage3d.cpp:1303`)

Adds a point light contribution to all vertices within `Range`.

```
dRange = ((Range/256) * 72) >> FLOATNS   // effective squared range in integer units
dRange = dRange * dRange

for each vertex:
    dx = (LightPos.x - vertex.x) >> FLOATNS   // integer difference
    (similarly dy, dz)
    ddist = dx*dx + dy*dy + dz*dz
    if ddist < dRange:
        dist = sqrt(ddist)
        eLight = (Range >> FLOATNS) - dist           // remaining range as integer
        eLight = fONE - (eLight << FLOATNS) / dRange  // integer coefficient, not clamped
        dr = (r * eLight) >> FLOATNS
        dg = (g * eLight) >> FLOATNS
        db = (b * eLight) >> FLOATNS
        vertex.R += dr;  if > 360: clamp to 360
        vertex.G += dg;  if > 360: clamp to 360
        vertex.B += db;  if > 360: clamp to 360
```

Vertex colour components can accumulate beyond 255 (up to 360) when multiple lights overlap. The
`>> 8` shift in `sDef_Color` path of the renderer will still produce correct overbright results
(values > 255 in `short sDef_Color[4]` map to saturated colours after the `BYTE` cast by the
renderer).

### Dynamic Lights — `AddDynLight` / `InitDynLight`

`InitDynLight(nl)` allocates `smLight = new smLIGHT3D[nl]` and resets `nLight = 0`.
`AddDynLight(type, pos, r, g, b, range)` appends to `smLight[]`.

The historical commented-out DrawStage light-registration block is not the
active producer. `app/playmain.cpp::SetStageDynLight` registers nearby lights
before world draws; the bridge captures them and the modern shaders apply
dynamic terms to the appropriate receivers as described above. Object-only
emitters are excluded from static stage draws; the baked base is unchanged.

---

## Collision Geometry and Queries

Solid-surface queries use `CollisionFace::solid`, derived from native
`Material::surfaceFlags & SurfaceSolid` (`0x00000001`). Faces without this bit are transparent to movement
collision (but may still affect height queries in `GetAreaHeight2` which checks all faces).

Native surface flags preserve FILE32 `MeshState` bits and the ASE material scripts.
The `wall:` token sets `sMATS_SCRIPT_NOTVIEW = 0x0400` in `UseState` (via `ScriptState`) and also
controls rendering exclusion (`dwMatDispMask`). `SMMAT_STAT_CHECK_FACE = 0x01` in `MeshState` is
set during material registration for walkable/solid surfaces. See `smRead3d.h:44–78` for all
`sMATS_SCRIPT_*` values.

### `MakeAreaFaceList(x, z, width, height, top, bottom)`

Temporary collision work-list builder. Populates the instance-owned `queryFaces_`
vector in cell traversal order. It does not truncate the candidate list at 1000
faces. Face count is constrained to signed-int query capacity at construction.

```
sx = (x >> (FLOATNS+6)) & 255; sz = (z >> (FLOATNS+6)) & 255
wx = sx + (width >> 14); wz = sz + (height >> 14)
clear queryFaces_; advance epoch
for cntX in [sx,wx), then cntZ in [sz,wz):
    for each face index in the wrapped cell, in insertion order:
        if its epoch differs:
            stamp it with the current epoch
            if any vertex satisfies bottom < vertex.y < top:
                append its address to queryFaces_
advance epoch; return candidate count
```

Per-instance epoch deduplication prevents a face appearing twice (when it spans
multiple cells). The Y-range filter `(y1 < top && y1 > bottom)` uses a coarse height test per
vertex: the face is included if **any** vertex falls in the height band. This may include faces
that are geometrically above or below the query — `GetPolyHeight` filters those with `CLIP_OUT`.

Callers request `±fONE*64` around the entity. The query visits every 64-unit cell that rectangle
touches (three per axis unless it is cell-aligned), so a step never leaves the searched area. It
previously visited only two cells from `x - 64`, which could leave as little as one unit ahead of
the position and missed floors built from triangles smaller than a cell.

### `GetPolyHeight(face, x, z)` → `int`

Returns the interpolated Y height of face `face` at world XZ position `(x, z)`, or `CLIP_OUT =
-32767` if the point is outside the triangle's XZ projection.

Algorithm:

1. Sort the three vertices by Z coordinate (top = min Z, bot = max Z, mid = remaining).
2. If query `z` is outside `[ptop->z, pbot->z]`: return `CLIP_OUT`.
3. Compute integer slope `lx = (pbot->x - ptop->x) * fONE / lz` (long edge gradient in X/Z).
4. Compute the X interval `[x1, x2]` at the query Z, using the long edge and whichever short
   edge contains `z`.
5. If query `x` is outside `[x1, x2]`: return `CLIP_OUT`.
6. Linearly interpolate Y between the two endpoints:
   ```
   xe = x2 - x1;  ye = y2 - y1
   yl = (ye * fONE) / xe   (if xe != 0)
   return ((yl * (x - x1)) >> FLOATNS) + y1
   ```

All arithmetic is in fixed-point. Division by zero is guarded by `if (xe != 0)`.

**Artifact**: the algorithm sorts vertices by Z only and uses a single-edge scan. For nearly
horizontal triangles (small Z extent), `lz` can be 0, forcing the corresponding edge slopes to zero, producing a
degenerate result. In practice terrain triangles avoid this by having sufficient Z span.

### `GetAreaHeight(ax, az, x, z)`

Single-cell height query: iterates only the range `cells_[(az&255)*256+(ax&255)]` (no AABB scan). Returns the
maximum `GetPolyHeight` result for faces with `SMMAT_STAT_CHECK_FACE`. Initial value
`height = -200 * fONE`.

### `GetHeight(x, z)`

Converts `(x, z)` fixed-point to cell indices `(lx, lz) = (x >> 14, z >> 14)`, calls
`GetAreaHeight(lx, lz, x, z)`, advances the per-instance epoch. The caller gets back the interpolated
floor height in fixed-point, or `-200 * fONE` if no face covers that point.

**Usage** (client): `smGameStage[0]->GetHeight(pX * fONE, pZ * fONE)` — position must be
multiplied by `fONE` to convert game-coordinate integers to engine fixed-point.

### `GetHeight2(x, z)`

Same as `GetHeight` but calls `GetAreaHeight2` which ignores `SMMAT_STAT_CHECK_FACE` (tests all
faces). Returns the highest face height regardless of material flags.

### `GetFloorHeight(x, y, z, ObjHeight)`

Broader search: calls `MakeAreaFaceList` with `±fONE*64` AABB, then returns the highest
`GetPolyHeight` result among `SMMAT_STAT_CHECK_FACE` faces where `(height - y) < 10 * fONE`
(must be within 10 game units above the query point). Initial value `height = CLIP_OUT`.

### `GetFloorHeight2(x, y, z, ObjHeight)`

Scans heights more than `10*fONE` above the query, but updates only when
`height > candidate` starting from `height=noHeight=-32767`. Consequently it
normally retains the sentinel for positive ceilings; it is not a general
minimum-ceiling query. This integer behavior is preserved.

### `GetEmptyHeight(x, y, z, ObjHeight)`

Finds the highest floor in the AABB; additionally counts faces that overlap the vertical range
`[y, y + ObjHeight]`. Returns 0 when candidates exist but none intersects the strict span
`y < height < y+ObjHeight`; returns `noHeight` when there are no candidates,
otherwise the highest floor height.

### `CheckFloorFaceHeight(x, y, z, hSize)`

Returns 0 if any `SMMAT_STAT_CHECK_FACE` face has a height within `hSize` of `y`; otherwise
returns the minimum absolute distance to any such face, or `CLIP_OUT` if none exist.

### `CheckSolid(sx, sy, sz, dx, dy, dz)` → bool

Tests whether the line segment `(sx,sy,sz)→(dx,dy,dz)` intersects any solid face. Checks the
cells at both the source and destination XZ coordinates:

```
For cell at (dx, dz):
    for each face with SMMAT_STAT_CHECK_FACE:
        if SegmentTriangleImpact(p1, p2, p3, &sp, &dp): return TRUE
For cell at (sx, sz):
    (same test)
return FALSE
```

`SegmentTriangleImpact` tests whether the segment `sp→ep` crosses the
triangle's plane and (if so) whether the crossing point is inside the triangle. It uses
`PlaneProduct` for both tests.

### `PlaneProduct(p1, p2, p3, p)` → int

Returns the signed distance (plane product) of point `p` from the plane defined by `(p1, p2, p3)`.
All vectors are right-shifted by 6 to prevent overflow during cross product computation, then
shifted right by 2 for the normal components and by 6 again for the dot product:

```
ux = (p2-p1) >> 6;  vx = (p3-p1) >> 6
nx = (uy*vz - uz*vy) >> 2    (cross product, further scaled)
result = (nx*((p.x-p1.x)>>6) + ny*... + nz*...) (dot product)
```

Sign of result: positive = point is on the same side as the outward normal; negative = opposite.

### `SegmentTriangleImpact(p1, p2, p3, sp, ep)` → bool

1. If `c1 = PlaneProduct(p1,p2,p3, sp)` and `c2 = PlaneProduct(p1,p2,p3, ep)` have the
   same sign (both ≤ 0 or both > 0): segment does not cross the plane → return FALSE.
2. Shift the triangle by `(ep - sp) << 4` to create three "shifted" vertices.
3. Perform three plane-product tests (one per edge `p1-p2`, `p2-p3`, `p3-p1`) against the
   shifted triangle. All three must be negative for the endpoint to be "inside" the triangle
   → return TRUE.

This is an approximate inside-test: using the shifted triangle edges rather than computing the
exact barycentric coordinates of the plane intersection. The `<< 4` shift scales the direction
vector for numerical stability but introduces approximation for segments that nearly graze triangle
edges.

### `GetPlaneProduct(face, p)`

Member function version: uses preserved `CollisionFace::normal` coefficients
rather than recomputing the cross product. Formula:

```
result = (VectNormal[0] >> 4) * ((p.x - v0.x) >> 4)
       + (VectNormal[1] >> 4) * ((p.y - v0.y) >> 4)
       + (VectNormal[2] >> 4) * ((p.z - v0.z) >> 4)
```

The `>> 4` shifts prevent overflow; `v0` is `vertices_[face->vertices[0]]`.

### `CheckNextMove(Posi, Angle, MovePosi, dist, ObjWidth, ObjHeight, occupied)`

High-level movement validation. Returns non-zero on success with new position written to `MovePosi`.

The function probes three facing angles: `Angle.y`, `Angle.y - 768`, `Angle.y + 768` (the primary
direction and two 67.5° divergences, since `ANGLE_360/4 * 0.75 ≈ 768`). For each angle (`ccnt` in
0..2):

1. Reuse the `MakeAreaFaceList` result obtained once before the three probes with a `±fONE*64` XZ AABB.
2. Build probing rays via `MovementLines(Posi, &zAngle[ccnt], dist, ObjWidth, ObjHeight, Lines, &ep)`,
   producing 4 line segments that model the character's movement cone.
3. Scan all faces in the face list:
   - If `SMMAT_STAT_CHECK_FACE`: call `GetPolyHeight(face, ep.x, ep.z)` to find floor height.
     If within `Stage::stepHeight = 10 * fONE` of the character's current Y, accept as new floor.
     Retain the highest accepted height across all three probes.
   - For non-solid faces only, if `SurfaceWater` is set or a classic (Priston) material has `1-material.baseColor.w > 0.1`, accumulate `WaterHeight`.
4. If a valid floor was found, check `GetTriangleImact` against all solid faces. If no
   intersection found, write the new position and return `ccnt + 1` (1 = primary, 2 = left
   slide, 3 = right slide).
5. On first attempt failure (`ccnt == 0`), halve `dist` for subsequent angle probes.

`WaterHeight()` is reset at ready-query entry and updated whenever a floor is
available, even if a later wall/occupancy test rejects that attempt. It can thus
be populated on a failed move. The water-band veto is strict:
`floor+ObjHeight/2+10*fONE < water < floor+ObjHeight/2+15*fONE`.

With a non-null occupancy predicate, only `ccnt>0` can succeed and the predicate
must report false. Primary motion does not call it or succeed in this mode.
Actor movement supplies the existing `CheckOtherPlayPosi` predicate only while
`OverLapPosi2` is true. Destination writes, side-probe order and distance halving
retain the source semantics.

`Stage::stepHeight` defaults to `10*fONE=2560`; server initialization sets
`20*fONE=5120`. The height comparison is strictly less than this setting.

#### Movement probing segments

`MovementLines` builds 4 probing segments arranged as a forward cone:
- Segment 0: bottom of character (Y = `fONE*12`) forward to `dist + fONE*12`.
- Segment 1: top of character (Y = `ObjHeight - ObjHeight/4`) forward to same.
- Segments 2–3: lateral (left/right by `ObjWidth/4`) at bottom and top at the destination.

The source also defined an unused six-segment X-shaped alternative. Active
movement uses only the four segments above. Floor lookup uses the center
endpoint at `dist`; forward wall rays extend to `dist+12*fONE`.

`GetMoveLocation(x, y, z, angX, angY, angZ)` (from `core/GameMath.cpp`) computes the rotated offset
vector and stores results in globals `GeoResult_X/Y/Z`.

### `CheckVecImpact(Posi, Angle, dist)` → bool

Line-of-sight check. Constructs a single segment from `Posi` to `Posi + dist * forward`, tests
against all solid faces in `±fONE*64` AABB. When candidates exist, moves `Posi` to the endpoint whether blocked or clear.
With no candidates it returns TRUE before changing `Posi`. Returns TRUE if clear.

### `CheckVecImpact2(sx,sy,sz, ex,ey,ez)` → bool

Same but with explicit endpoints and a larger vertical band `±fONE*128` (XZ remains `±fONE*64`). Does not move any pointer.
Returns TRUE if the segment is clear.

### `CheckFaceIceFoot(Pos, Angle, CheckHeight)`

Detects ice surfaces. Finds the highest `SMMAT_STAT_CHECK_FACE && sMATS_SCRIPT_CHECK_ICE` face
beneath `Pos`, within `fONE*16384 + CheckHeight` vertical range. If found:
- Sets `Angle.x` and `Angle.z` from the face's stored normal using `GetRadian2D`.
- Sets `Pos.y` to `faceheight + fONE`.
The selected candidate index zero is treated as no contact, even when that
candidate is ice; this source quirk is retained. Returns 1 on other accepted ice
contacts and 0 otherwise.

### Historical `GetThroughPlane(face, sp, ep)`

This is not a native `Stage` API or an active movement call. The source routine
delegated to global `smGetThroughPlane`, scaling all coordinates right by 5 (`>> 5`) before
calling. Returns TRUE if the segment `sp→ep` crosses the face's plane and the crossing parameter
`t` is in `[0, 8]` (where `t = 8` corresponds to the endpoint). Note: the original `smGetThroughPlane`
uses `t` in units where `fONE = 8` (see `smStage3d.cpp:87`), not `[0, 1]` as the floating-point
reference implementation would use.

---

## Native Stage Objects

### Loading and authored placement

`Priston::World::LoadStageObject(objects, path, skeleton)` in `field.cpp` uses
`Assets::LoadModel`, the same CPU asset cache used by actors/effects. The optional
skeleton is embedded into the native model; there is no separately borrowed bone
pattern. Path normalization uses the platform asset resolver. Loading uses the
runtime Upgrade policy, no source backup, and missing-texture reference retention.
Exceptions are logged with the model path and return false. Empty paths and full
collections fail before loading; failed construction leaves the collection intact.
`StageObjects::Add(model, directory, now)` accepts an already validated model and
does no file I/O, so callers such as read-only inspection tools can control policy.

The first exported object's original pivot is asset metadata, independent of
whether that node has faces or is classified as a joint. FILE32 imports preserve
its original Tm translation after Y/Z exchange and division by 256. ASE Model
imports use the first GEOMOBJECT whose name does not start with literal `Bip`,
truncating its translation to Q8 before storing world units. Metadata schema 4
retains this reference point across native reloads. Native authors and earlier
schemas without a reference point fall back to the first non-joint node's bind
world translation, or zero if none exists. They cannot recover an omitted source
pivot. Asset origin is added once. Non-finite or out-of-range fixed anchors fail
construction.

Pose evaluation preserves every mesh's authored placement. It applies no extra
translation from the first node and no game yaw rotation. This is the actual
fixed-placement behavior previously supplied by SetFixPosi, which overwrote the
pattern-level position/angle before evaluation. A render scale multiplies geometry
around the fixed reference point. Since Pose adds asset.origin after deformation,
the root translation is `(anchor/256 - asset.origin) * (1-scale)`. Authored transforms,
skin weights, UV streams, materials and hierarchy remain in the shared Model.

### Clock, submission and resource lifetime

`StageObjects::Draw(x,y,z,ax,ay,az)` visits each instance once in insertion order.
It computes `uint32_t elapsed = now - lastUpdate`, stores now and advances a signed
64-bit intermediate `frameTicks + 2*elapsed`. With a positive duration:

1. Wrap only when frame is **greater than** duration; equality is retained.
2. Subtract duration once. If the result is still at least duration, reset to 160.
3. If the result is less than 160, add 160. This is not modulo playback.
4. If the result exceeds signed-int range, reset to 160.

Without a positive duration the timeline stays at zero; animated textures still
use the independent render timestamp. Each instance has its own clock even when
several props share one Model. Pose sampling uses `frameTicks / 4800.0`, loop=false.
A negative explicitly supplied opening frame retains the previous pose.

The client installs draw/release callbacks during render-device initialization
and clears them on shutdown. Draw advances animation even if no callback exists.
The callback receives that instance, the current camera/angle and timestamp; no
MapPosi scanline or terrain cell list gates submission. The bounded linear visit
does not imply zero CPU cost for animated props outside the camera frustum.

The existing render bridge caches ActorFrameMesh topology and backend ActorResources
per instance address. It evaluates/uploads deformation only when frame, render
scale or current light direction changes; unchanged props still resolve animated textures. Captured color and
shadow frames retain immutable buffer versions and texture pins. Object destruction
releases its bridge entry before the model/pose die. GPU resources remain client
owned; the shared prop representation contains no backend handles.

Submission includes the object-light pool and uses independent camera/light-view
batch bounds. Off-camera props may cast visible shadows. `DrawStage` includes props;
`DrawStage2` submits terrain only, and its game caller explicitly draws props after
the lens-sprite pass. Opening submission instead sets each frame to
`min(frameStep, duration-1)` for a positive duration, or frameStep otherwise, and
draws without advancing the elapsed-time clock again.

---

## Projection and Distance Color (`render/scene/RenderMath.cpp`)

`smInitColorZClip(r, g, b)` retains the input components and packs their low bytes:
```cpp
ccBackColor = { r, g, b };
smBackColor = (255u << 24) | ((r & 255u) << 16) | ((g & 255u) << 8) | (b & 255u);
```
Sets the background/fog colour. Called by `DrawStage` callers (e.g. field code) to set the sky
colour before rendering.

`smConvZ3D(z)`:
```cpp
rz = (z + AddDepthZ) / 4096.f;   // AddDepthZ = 0 by default
clamp to [0, 1]
```
Legacy software renderer Z-buffer conversion. `AddDepthZ` (`smMap3d.cpp:19`, default 0) allows a
global Z offset.

The following two helpers were removed with the scanline tables:

`SetViewLength()` (historical `smMap3d.cpp:120`): copied `ViewPointLen` into `ViewLength[4]`.

`SetViewRadian()` (`smMap3d.cpp:128`): for each of the 4 corners, `ViewRad_X[i] = GetRadian(CameraAngX + VRad_X[i])` and `ViewRad_Y[i] = GetRadian(CameraAngY + VRad_Y[i])`. Clamps if `> ANGLE_180`.

`GetRadian(Rad)` (`smMap3d.cpp:390`): `return Rad & ANGCLIP` (= `Rad & (ANGLE_360 - 1) = Rad & 4095`).

`SetNormal(p1, p2, p3, normal)` (`smMap3d.cpp:93`): computes the float cross product of
`(p2-p1)×(p3-p1)`, normalises to length 1, scales to `32767`, stores as `int`. Used in
`SetVertexShade`.

---

## Native Stage vs. Model Geometry

| Property | Terrain (`World::Stage`) | Model (`smLib3d::Model` / `Pose`) |
|---|---|---|
| Coordinate space | Rest-pose world coordinates; ASE terrain is already world-space | Authored nodes and per-instance root transform |
| Bone animation | Terrain is sampled at rest; props own independent poses | Per-instance clips, hierarchy and weighted skinning |
| Spatial index | Q8 collision grid, 256 by 256 cells; render batches have separate bounds | Per-batch render/shadow bounds |
| Vertex colors | Authored/baked colors plus eligible frame lights | Authored streams and Priston endpoint/vector lighting, or native unlit/PBR shading |
| Collision | `surfaceFlags & SurfaceSolid` projection | Character dimensions come from model metadata; terrain queries use `World::Stage` |
| ASE texture UVs | V-negated (`-sourceV`) | V-flipped (`1-sourceV`); GLB follows its own importer contract |
| File format | Native chunks with Stage kind; import of FILE32 0.72/0.73 stages | Native chunks; explicit FILE32 model/skeleton, ASE and GLB import |

For model geometry internals, see [`docs/engine/smlib3d-overview.md`](smlib3d-overview.md) and
[`docs/engine/smd-smb-format.md`](smd-smb-format.md).

---

## Map/Minimap Data (`smMap3d.cpp`, `smMap3d.h`)

`smMap3d.cpp` does **not** implement a minimap subsystem. It provides the camera-space globals and
projection tables described above. The "map" in its name refers to the spatial extent of the stage
(the `StageArea` grid), not a UI map.

The `smMAP3D_ReadASE` function referenced in documentation (`smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)) is
declared as `int smMAP3D_ReadASE(char *file)` but its implementation was **not found** in
`smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) (3332 lines searched). It may have existed in an earlier version or in
a library-only build. The architecture overview (`docs/architecture/00-system-overview.md:593`)
states the server uses `smMAP3D_ReadASE` for map data loading, but no call site was found in
`src/`. UNVERIFIED — the function declaration exists in `smRead3d.h:35` but no definition or call
site is present in the `src/smLib3d/` sources.

The in-game minimap UI is implemented in `src/FullZoomMap.*` (world map zoom) and draws from
2D image files, not from the 3D stage mesh. See `docs/engine/ui-camera-forms.md` for the UI layer.

`MAP_SIZE = 256` (`smStage3d.h:6` and `smType.h:2`): the grid dimension used for both
`StageArea[256][256]`. Native props use a bounded linear collection instead. This constant appears in
headers independently.

---

## Important Implicit Behaviors and Artifacts

### Toroidal Cell Grid

The `& 0xFF` masking on terrain cell index accesses means `StageArea` wraps at
cell 256. Native props have no cell map. A stage that extends beyond 16384 integer world units (= 256 * 64) in any axis will
have its outer faces silently collide with inner-area cells. In practice, stages fit within this
budget.

### Stage Readiness and Replacement

Native `Stage::Ready()` follows successful immutable model/collision publication.
No caller sets a serialized `Head` bit. `Reset` invalidates the renderer only
after replacement construction succeeds; load failures leave existing CPU state
available. Queries on a default stage retain their documented sentinel/false
returns.

### Signed and Overbright Source Color

FILE32 `sDef_Color` contains signed I16 channels. ASE static-light accumulation
retains signed-short intermediate behavior and an upper clamp of 360. Native
color streams divide by 255 without wrapping to bytes. Asset mesh vertex lighting
uses the render path's explicit game-color conversion; do not infer byte casts
from the FILE32 record layout. The exact bake formulas are documented in
[native SMD/SMB format](smd-smb-v2-format.md).

### Collision Y-Range Filter in `MakeAreaFaceList`

The Y-range test (`y1 < top && y1 > bottom`) uses **any single vertex** of the face, not all
three. A large slanted face may have one vertex outside the band while the rest are in range;
it will be included in the face list and may spuriously collide at heights where the face does
not geometrically exist. `GetPolyHeight` mitigates this by returning `CLIP_OUT` when the XZ
point is outside the triangle, but `smGetTriangleImact` (used in `CheckNextMove`) may still
produce false positives for segments that cross the plane outside the triangle bounds — this is
the known approximate nature of `smGetTriangleImact`.

### Transparency / Water Detection

In `CheckNextMove`, faces are classified as water if:
```cpp
smMaterial[face->Vertex[3]].Transparency > 0.1 || smMaterial[face->Vertex[3]].MeshState & sMATS_SCRIPT_ORG_WATER
```
This source condition is projected to the native per-face `water` flag and
applied only in the non-solid branch. The transparency test applies to classic
(Priston) materials only; GLB materials set `SurfaceWater` explicitly. Each stage retains its own `WaterHeight()`;
`ActorMovement.cpp` reads the queried slot after that slot's successful move,
before applying the existing field-level and height-selection rules.

### Material Index Packed into `Face->Vertex[3]`

The `Vertex[4]` field of `smSTAGE_FACE` stores the material index (not a vertex index) at
position `[3]`. This is the same layout as `smFACE` in model objects. The material index is
decoded into native `Primitive::material`; native triangle indices contain only
geometry corners. Collision flags are projected once at stage construction.

### `szFileModel = "smd"` Extension for Stage Cache

The binary cache extension for stage files is `"smd"` — the same extension used for model
binary caches. The distinction is made by the magic string in the file header: models use
`"SMD Model data Ver 0.62"` while stages use `"SMD Stage data Ver 0.72"`. Native files use their asset kind and the requested Stage role; wrong-kind
models are rejected before game-stage publication.

---

## Cross-References

- [`docs/engine/smd-smb-format.md`](smd-smb-format.md) — full binary layout of the `.smd` stage
  file, coordinate conventions, pointer fixup details, `static_assert` validation.
- [`docs/engine/ase-to-smd-conversion.md`](ase-to-smd-conversion.md) — ASE parse pipeline for
  stages, V-negation convention, material script token reference.
- [`docs/engine/smlib3d-overview.md`](smlib3d-overview.md) — renderer internals, `smRENDER3D`,
  `smMATERIAL` blend modes, vertex colour flow.
- [`docs/gameplay/maps-fields.md`](../gameplay/maps-fields.md) — field/stage structure at the
  gameplay layer: `STG_AREA`, spawn files (`.spp`, `.spc`, `.spm`), server-side collision use.
- [`docs/engine/particles-and-shadows.md`](particles-and-shadows.md) — effect systems layered on
  top of the stage.
