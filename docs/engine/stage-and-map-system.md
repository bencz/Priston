# Stage and Map System

## Purpose

The stage system is the engine's representation of the game world: terrain geometry, surface materials,
spatial partitioning for visibility and collision, baked and dynamic lighting, prop/dressing objects
(stage objects), and the camera-space visibility tables (`smMap3d`). Together these subsystems answer
three classes of queries at runtime:

1. **Rendering**: material/spatial batches submitted to the modern OpenGL or D3D11
   renderer, with independent camera and shadow visibility.
2. **Collision / movement**: given a character's current and desired position, what is the floor
   height, and does the move path intersect a solid wall face?
3. **Prop animation**: advancing dressing objects (`smSTAGE_OBJECT`) and submitting
   their `smPAT3D` poses to camera and shadow passes.

The stage world is distinct from character and monster models: it is a single large mesh (not
bone-animated), loaded from a binary `.smd` file (magic string `"SMD Stage data Ver 0.72"`) or
compiled from an ASE text file at first load.

## Active stage-rendering contract

The active client entry points `smSTAGE3D::DrawStage`, `DrawStage2` and
`DrawOpeningStage` are implemented in `src/render/bridge/GameRenderDevice.cpp`.
The shared stage representation, loaders and collision code remain in
`src/smLib3d`. Older software-renderer algorithms retained later in this
reference explain the asset/spatial representation; they do not describe the
active GPU submission path. Historical `src/shared/smLib3d` paths map to
`src/smLib3d`; frozen disk layouts are now `smFileFormat.h`, not runtime pointer
sizes or the removed smtoase declarations.

### Geometry, visibility and ownership

`DrawModernStage` rejects missing/unready geometry or an unavailable render
device, then rejects cameras outside StageMapRect expanded by `30*64*fONE`.
The bridge caches StageMesh and backend resources by stage pointer, source
vertex/face pointers, counts and hidden-material mask. Stage release invalidates
that entry through a callback. Uploads do not transfer ownership of the source
stage arrays; captured frame resources retain their own required GPU versions.

`StageMesh::BuildFromStage(stage, hiddenMaterialMask)` validates triangle vertex
indices and filters each face's material `UseState` against the supplied mask.
The default mask is `sMATS_SCRIPT_NOTVIEW = 0x0400`, produced by the ASE `wall:`
material-name script. The client initializes `smRender.dwMatDispMask` to that
value. A debug mask of zero includes the otherwise hidden geometry, and a mask
change invalidates the cached GPU mesh. This is **not** a texture-name filter.
Collision keeps all original faces and the independent
`MeshState & SMMAT_STAT_CHECK_FACE` flag. Normal hidden walls therefore neither
draw colored/checkerboard planes nor cast invisible wall shadows, while still
blocking movement according to their collision flags.

Depth-writing surfaces authored as `SMMAT_BLEND_NONE` or `SMMAT_BLEND_ALPHA`,
with zero Transparency and no render-latter flag, use 512-world-unit XZ cells
in addition to their material batch key. The key divides the sum of the three
fixed-point corner coordinates by `3*512*fONE` using signed integer division
(truncation toward zero). A triangle belongs to one centroid cell; it is not
subdivided and its bounds still include all three corners. Other blend/late
surfaces preserve material grouping. The shared batch bounds drive camera
clipping, light selection and shadow clipping. In particular, ALPHA does not
mean a terrain surface is geometrically transparent: it is also a common
default material code for opaque floors.

`DrawStage` submits the static mesh and stage objects; `DrawStage2` submits only
the static mesh. The game calls the latter, draws lens sprites, then explicitly
calls `StageObject->Draw`. Opening stages use explicit frame-step submission.
Stage-object submission must not depend on `MapPosi*`: modern terrain rendering
does not populate those software scanlines. See the prop lifecycle below.

### Static stage versus model lighting

The bridge preserves fixed-point authored vertex light but performs local-light
selection and shadow visibility in `src/render`. Ordinary dynamic emitters add
light. `DYNAMIC | OBJ` entries are model lights paired with already-lit stage
geometry: models receive the positive term, while the static stage excludes
the object-light pool. Baked vertex illumination is neither added again nor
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

| Path | Lines | Role |
|---|---|---|
| `src/shared/smLib3d/smStage3d.h` | 169 | `smSTAGE3D` class declaration, constants (`ADD_TEMPFACE`, `MAP_SIZE`, `ADD_TEMPVERTEX`). |
| `src/shared/smLib3d/smStage3d.cpp` | 2478 | `smSTAGE3D` implementation: load/save, spatial partitioning, collision queries, rendering dispatch, lighting. |
| `src/shared/smLib3d/smStgObj.h` | 51 | `smSTAGE_OBJ3D` struct and `smSTAGE_OBJECT` class declaration. |
| `src/shared/smLib3d/smStgObj.cpp` | 395 | `smSTAGE_OBJECT` implementation: object placement grid, draw dispatch. |
| `src/shared/smLib3d/smMap3d.h` | 41 | Extern declarations for camera-space globals used by both stage and model rendering. |
| `src/shared/smLib3d/smMap3d.cpp` | 394 | Camera-space globals, `MakeMapTable()`, `SetViewLength()`, `SetViewRadian()`, `GetMapPoint()`, `smInitColorZClip()`, `smConvZ3D()`. |
| `src/shared/smLib3d/smRead3d.cpp` | 3332 | `smSTAGE3D_ReadASE()`, `smReadStage()`, material script parsing (`sMATS_SCRIPT_*`). |
| `src/shared/smLib3d/smRead3d.h` | 80 | `sMATS_SCRIPT_*` constant definitions, loader function declarations. |
| `src/shared/smLib3d/smType.h` | 688 | Core type definitions: `smSTAGE_VERTEX`, `smSTAGE_FACE`, `smTEXLINK`, `smLIGHT3D`, `smMATERIAL`, constants. |
| `src/smtoase/smd_format.h` | 302 | Binary layout documentation and `static_assert` validation for the `.smd` stage file format (`F_STAGE3D`, `F_STAGE_VERTEX`, `F_STAGE_FACE`, `F_LIGHT3D`). |

---

## Core Types and Structs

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

The owner of all stage geometry.

| Field | Type | Meaning |
|---|---|---|
| `Head` | `DWORD` | Validity flag. Must be `TRUE` before `DrawStage` or `CheckNextMove` will execute. Set to `FALSE` at start of `SaveFile`; set to `TRUE` by callers after `LoadFile` or `smSTAGE3D_ReadASE` returns. |
| `StageArea[256][256]` | `WORD*[256][256]` | Spatial index: each entry is a pointer into `lpwAreaBuff`, or `NULL`. `StageArea[x][z][0]` = face count; `StageArea[x][z][1..n]` = face indices into `Face[]`. Cells are 64×64 integer units (i.e. `64/fONE * fONE = 64` fixed-point units = one `SizeMAPCELL`). |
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
| `StageObject` | `smSTAGE_OBJECT*` | Dressing prop manager (heap allocated). |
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

### `smSTAGE_OBJ3D` (`smStgObj.h:6–17`)

One dressing object instance.

| Field | Type | Meaning |
|---|---|---|
| `BipPattern` | `smPAT3D*` | Bone pattern (optional; loaded via `smASE_ReadBone`). |
| `Pattern` | `smPAT3D*` | Mesh pattern (model). |
| `Posi` | `POINT3D` | World-space position (fixed-point). |
| `Angle` | `POINT3D` | World-space rotation angles (engine angle units, 0–4095 for 360°). |
| `LinkObj` | `smSTAGE_OBJ3D*` | Next object in the same spatial cell's linked list. |
| `sum` | `int` | Draw-frame stamp; prevents double-drawing within one frame. |
| `LastDrawTime` | `int` | `GetCurrentTime()` value at last draw; used to compute elapsed time for frame advancement. |

### `smSTAGE_OBJECT` (`smStgObj.h:20–50`)

Container for all dressing objects in a stage.

| Field | Type | Meaning |
|---|---|---|
| `ObjectMap[256][256]` | `smSTAGE_OBJ3D*[256][256]` | Spatial index identical in structure to `StageArea`: each cell is the head of a linked list via `LinkObj`. |
| `mObj[MAX_STAGEOBJ]` | `smSTAGE_OBJ3D[1024]` | Flat object pool. `MAX_STAGEOBJ = 1024` (`smStgObj.h:3`). |
| `nObj` | `int` | Count of active objects. |
| `Camera`, `CameraAngle` | `POINT3D` | Camera position/angle passed from the last `Draw()` call; used by inner draw methods. |
| `SumCnt` | `int` | Frame counter incremented at end of each `Draw()` to detect same-frame duplicates via `mobj->sum`. |

### Camera-Space Globals (`smMap3d.cpp`, `smMap3d.h`)

These are file-static or extern globals used by both the stage renderer and the object draw system:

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

## Stage File Format (.smd, magic `"SMD Stage data Ver 0.72"`)

The binary `.smd` stage file is a verbatim memory dump of the `smSTAGE3D` class and its arrays,
produced by `smSTAGE3D::SaveFile` and consumed by `smSTAGE3D::LoadFile`. The file layout is:

```
[smDFILE_HEADER]          556 bytes — magic "SMD Stage data Ver 0.72", MatCounter,
                                       MatFilePoint, First_ObjInfoPoint
[smSTAGE3D class dump]    262260 bytes — raw sizeof(smSTAGE3D) including the 256×256 pointer grid
[smMATERIAL_GROUP]        if MatCounter > 0 — owns smMATERIAL[] array
[smSTAGE_VERTEX * nVertex]
[smSTAGE_FACE   * nFace]
[smTEXLINK      * nTexLink]
[smLIGHT3D      * nLight]  only if nLight > 0
[area data]               one per non-NULL StageArea cell:
                            int32 slen (= face_count + 1)
                            WORD[slen] (first element = face_count; rest = face indices)
```

The class dump includes the `StageArea[256][256]` pointer grid (256×256×4 = 262144 bytes), which
serializes the original runtime addresses as 32-bit values. On load, these are re-used only to
detect non-NULL cells (any non-zero value signals a populated cell); the actual pointers are
re-allocated from a fresh `lpwAreaBuff`.

**Pointer fixup** (`smStage3d.cpp:2429–2446`): after loading `TexLink[]` and `Face[]`, the loader
recomputes all intra-array pointers as element-index offsets relative to the saved `TexLink` base,
then adds the new base. The saved base is stored in `F_STAGE3D.TexLink`
(captured before the new allocation, `smStage3d.cpp:2390`).

**`Head` field**: `SaveFile` sets `Head = FALSE` before writing (`smStage3d.cpp:2304`). The
deserialized class therefore always has `Head = FALSE`. The caller must set `Head = TRUE` after
`LoadFile` returns for `DrawStage` and collision functions to operate. Example:
`src/client/HoBaram/HoLogin.cpp:783` does `Stage->Head = TRUE` immediately after load.

For the full binary layout with `static_assert` size validation, see
[`docs/engine/smd-smb-format.md`](smd-smb-format.md).

---

## Stage Load Pipeline

### 1. Binary Cache Lookup (`.smd`)

`smSTAGE3D_ReadASE(file, smStagep)` (`smRead3d.cpp:3123`):

```
smSTAGE3D_ReadASE("Field/fore-1.ase", NULL)
│
├─ smFindFile(file, "smd")               ← look for "fore-1.smd" alongside the .ase
│   └─ if found: smReadStage(szFile, smStagep)
│           └─ smSTAGE3D::LoadFile(szFile)   ← deserialize binary
│                   ├─ compare magic "SMD Stage data Ver 0.72"
│                   ├─ read smSTAGE3D class dump (captures nVertex/nFace/nTexLink/nLight)
│                   ├─ smMATERIAL_GROUP::LoadFile(hFile)
│                   ├─ alloc & read Vertex[], Face[], TexLink[], smLight[]
│                   ├─ fixup TexLink NextTex pointers
│                   ├─ fixup Face lpTexLink pointers
│                   ├─ new smSTAGE_OBJECT
│                   ├─ alloc lpwAreaBuff[wAreaSize], read area data
│                   └─ return (caller must set Head = TRUE)
│
└─ if no .smd (or smMeshReload == FALSE):
    open .ase text file
    pass 1: count *GEOMOBJECT vertex/face totals
    alloc smSTAGE3D(nVertex, nFace)
    pass 2: parse *MATERIAL_LIST → smMATERIAL_GROUP
    pass 2: parse *LIGHTOBJECT  → smAseLight[256]
    pass 2: parse *GEOMOBJECT   → smSTAGE3D_ReadASE_GEOMOBJECT() for each
    SetupPolyAreas()
    SetVertexShade(!s_bLightMapStage)
    bake static lights: AddVertexLightRound() per non-dynamic ASE light
    store dynamic lights: InitDynLight() + AddDynLight()
    if smMeshReload || smMeshSave: SaveFile("fore-1.smd")   ← write cache
    return smStage (caller must set Head = TRUE)
```

`szFileModel = "smd"` (`smRead3d.cpp`, found at byte 45073). `smFindFile` searches the same
directory as the `.ase` for a file with the `.smd` extension.

`smReadStage` (`smRead3d.cpp`): wraps `smSTAGE3D::LoadFile`, returns `NULL` on failure (and calls
`smStage->Init(0,0)` + `delete` to clean up).

### 2. ASE Vertex Import — Y/Z Swap and V-Negation

Stage vertices are stored in a Y-up coordinate system where `engine.y` = vertical (height) and
`engine.z` = depth (the third ASE column). 3ds Max exports Y as depth and Z as height, so the
parser (`smread3d.cpp:2453–2460`) swaps the second and third columns:

```cpp
x = (int)(atof(strBuff) * fONE);   // ASE column 1 → engine X
z = (int)(atof(strBuff) * fONE);   // ASE column 2 → engine Z  (depth)
y = (int)(atof(strBuff) * fONE);   // ASE column 3 → engine Y  (height)
smStage->AddVertex(x, y, z);
```

Stage UV V-coordinates are stored as `stored_v = -v_ase` (negated), NOT `1 - v_ase` as with
character models. This is applied during `smSTAGE3D_ReadASE_GEOMOBJECT` UV parsing and is NOT
repeated at `TexLink` write time (`smread3d.cpp:2663`). See `ase-to-smd-conversion.md:280–293`.

### 3. Client Async Loading (`character.cpp`)

The game client loads stages asynchronously. `AddLoaderStage(lpStage, szName)` enqueues a load
request in `smLoader[DATALOADER_MAX]` and calls `CreateLoaderThread()`. The worker thread
(`smLoaderThreadProc`) calls `smSTAGE3D_ReadASE(szLoadName, lpStage)` on the stage object.
After completion, the caller sets `Head = TRUE`.

`LoadStageFromField(lpField, lpSecondField)` in `src/shared/playmain.cpp`:

1. Checks `StageField[0]` / `StageField[1]` — if the field is already loaded, returns the cached
   pointer from `smGameStage[0/1]`.
2. Otherwise allocates a new `smSTAGE3D`, copies `VectLight`/`Bright`/`Contrast` from `smConfig`.
3. Calls `AddLoaderStage(lpstg, szStageFile)` to load asynchronously.

`smGameStage[2]` (declared in `src/shared/playmain.h`) is the client's array of the at-most-two
concurrently loaded field stages.

### 4. Server Loading (`src/server/OnSever.cpp`)

The server calls `smSTAGE3D_ReadASE` directly in `STG_AREA::LoadStage` for collision geometry only
(no rendering). See [`docs/gameplay/maps-fields.md`](../gameplay/maps-fields.md) for spawn pipeline
details.

---

## `SetupPolyAreas()` — Spatial Index Construction

Called immediately after all faces are added (from either `smSTAGE3D_ReadASE` or at runtime). Two
passes over all faces (`smStage3d.cpp:1914–2033`):

**Pass 1 — count faces per cell:**

For each face, call `getPolyAreas(p0, p1, p2)` which computes the 2D AABB of the triangle in the
XZ plane, divides by `fONE*SizeMAPCELL` (= 64×64 integer units) to get cell coordinates, and
enumerates all overlapping cells into `AreaList[]`. Increment `StageArea[x][z]` for each cell hit
(using the pointer as a counter at this stage).

**Allocation:**

Compute total `wbCnt = sum over cells of (face_count + 1)`. Allocate
`lpwAreaBuff = new WORD[wbCnt]`. Assign `StageArea[x][z]` pointers into the buffer, initialise
`StageArea[x][z][0] = 0`.

**Pass 2 — fill face indices:**

Repeat `getPolyAreas` per face. For each cell, append the face index:
```
StageArea[x][z][0]++;         // increment count
StageArea[x][z][ count ] = face_index;
```

**Cell coordinate mapping** (`smStage3d.cpp:1498–1499`):

```cpp
sx = (x >> (FLOATNS + 6)) & 0xFF;  // = (x >> 14) & 0xFF, where FLOATNS=8
sz = (z >> (FLOATNS + 6)) & 0xFF;  // maps fixed-point world coord to cell [0..255]
```

The `& 0xFF` wraps the grid, so the 256×256 grid is toroidal in address (coordinates that exceed
256 cells wrap around). In practice, stages are smaller than 256×64 = 16384 units in any axis.

The `getPolyAreas` helper (`smStage3d.cpp:1865–1911`) shifts vertex coordinates right by 6 (i.e.
divides by `fONE/4 = 64`) to get integer cell indices, then enumerates the AABB:

```cpp
left >>= 6; right >>= 6; top >>= 6; bottom >>= 6;
right++; bottom++;   // inclusive → exclusive
for (cntX = left; cntX < right; cntX++)
    for (cntY = top; cntY < bottom; cntY++)
        AreaList[AreaListCnt++] = { cntX & 0xFF, cntY & 0xFF };
```

Note: `getPolyAreas` uses vertex coordinates already right-shifted by `FLOATNS` (the caller divides
by `fONE` before calling), so the input to `getPolyAreas` is already in integer world units.
The additional `>>= 6` divides by 64 to obtain cell indices.

**`clearStageArea()`** (`smStage3d.cpp:1853–1861`): zeroes the `StageArea` pointer array (sets all
256×256 pointers to `NULL`).

---

## Retained Software Visibility Math — `MakeMapTable()`

`MakeMapTable()` (`smMap3d.cpp:192–373`) computes the set of visible spatial cells from the current
camera, storing results in `MapPosiLeft[256]`, `MapPosiRight[256]`, `MapPosiTop`, `MapPosiBot`.
They were the iteration range for software terrain/prop rendering. The active
modern path does not call this function and stage objects do not consume its
tables; GPU camera/light batch clipping is described above.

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
        eLight = fONE - (eLight << FLOATNS) / dRange  // normalised 0..fONE falloff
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

All collision queries filter faces by the `SMMAT_STAT_CHECK_FACE = 0x00000001` bit of
`smMaterial[face->Vertex[3]].MeshState`. Faces without this bit are transparent to movement
collision (but may still affect height queries in `GetAreaHeight2` which checks all faces).

Material `MeshState` bits are set from ASE material name script tokens during `smSTAGE3D_ReadASE`.
The `wall:` token sets `sMATS_SCRIPT_NOTVIEW = 0x0400` in `UseState` (via `ScriptState`) and also
controls rendering exclusion (`dwMatDispMask`). `SMMAT_STAT_CHECK_FACE = 0x01` in `MeshState` is
set during material registration for walkable/solid surfaces. See `smRead3d.h:44–78` for all
`sMATS_SCRIPT_*` values.

### `MakeAreaFaceList(x, z, width, height, top, bottom)` (`smStage3d.cpp:1480`)

Temporary collision work-list builder. Populates the global `smFaceList[SMSFACE_MAX]`
(max 1000 faces, `smStage3d.cpp:4`) with pointers to faces overlapping the given AABB.

```
sx = (x >> (FLOATNS+6)) & 0xFF      // cell grid start
sz = (z >> (FLOATNS+6)) & 0xFF
wx = sx + (width >> (FLOATNS+6))
wz = sz + (height >> (FLOATNS+6))

for cntX in [sx, wx):
    for cntZ in [sz, wz):
        if StageArea[cntX&0xFF][cntZ&0xFF]:
            for each face index in cell:
                if face->CalcSum != CalcSum:
                    face->CalcSum = CalcSum
                    if any vertex y in (bottom, top):
                        smFaceList[smFaceListCnt++] = face
CalcSumCount++ (twice; once before loop, once after)
return smFaceListCnt
```

The `face->CalcSum != CalcSum` deduplication prevents a face appearing twice (when it spans
multiple cells). The Y-range filter `(y1 < top && y1 > bottom)` uses a coarse height test per
vertex: the face is included if **any** vertex falls in the height band. This may include faces
that are geometrically above or below the query — `GetPolyHeight` filters those with `CLIP_OUT`.

The AABB queried is typically `±fONE*64` (= ±16384 fixed-point units = ±64 integer units) around
the entity position in all callers.

### `GetPolyHeight(face, x, z)` → `int` (`smStage3d.cpp:1540`)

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
   return (yl * (x - x1)) >> FLOATNS + y1
   ```

All arithmetic is in fixed-point. Division by zero is guarded by `if (xe != 0)`.

**Artifact**: the algorithm sorts vertices by Z only and uses a single-edge scan. For nearly
horizontal triangles (small Z extent), `lz` can be 0, forcing `lx = lx = bx = 0`, producing a
degenerate result. In practice terrain triangles avoid this by having sufficient Z span.

### `GetAreaHeight(ax, az, x, z)` (`smStage3d.cpp:1643`)

Single-cell height query: iterates only `StageArea[ax&0xFF][az&0xFF]` (no AABB scan). Returns the
maximum `GetPolyHeight` result for faces with `SMMAT_STAT_CHECK_FACE`. Initial value
`height = -200 * fONE`.

### `GetHeight(x, z)` (`smStage3d.cpp:1720`)

Converts `(x, z)` fixed-point to cell indices `(lx, lz) = (x >> 14, z >> 14)`, calls
`GetAreaHeight(lx, lz, x, z)`, increments `CalcSumCount`. The caller gets back the interpolated
floor height in fixed-point, or `-200 * fONE` if no face covers that point.

**Usage** (client): `smGameStage[0]->GetHeight(pX * fONE, pZ * fONE)` — position must be
multiplied by `fONE` to convert game-coordinate integers to engine fixed-point.

### `GetHeight2(x, z)` (`smStage3d.cpp:1737`)

Same as `GetHeight` but calls `GetAreaHeight2` which ignores `SMMAT_STAT_CHECK_FACE` (tests all
faces). Returns the highest face height regardless of material flags.

### `GetFloorHeight(x, y, z, ObjHeight)` (`smStage3d.cpp:726`)

Broader search: calls `MakeAreaFaceList` with `±fONE*64` AABB, then returns the highest
`GetPolyHeight` result among `SMMAT_STAT_CHECK_FACE` faces where `(height - y) < 10 * fONE`
(must be within 10 game units above the query point). Initial value `height = CLIP_OUT`.

### `GetFloorHeight2(x, y, z, ObjHeight)` (`smStage3d.cpp:766`)

Same but returns the **lowest** height that is more than `10 * fONE` above the query point.
Initial value `height = CLIP_OUT`. Used for ceiling detection.

### `GetEmptyHeight(x, y, z, ObjHeight)` (`smStage3d.cpp:806`)

Finds the highest floor in the AABB; additionally counts faces that overlap the vertical range
`[y, y + ObjHeight]`. Returns `NULL` (0) if no face intersects the object's height span, or the
highest floor height otherwise.

### `CheckFloorFaceHeight(x, y, z, hSize)` (`smStage3d.cpp:850`)

Returns 0 if any `SMMAT_STAT_CHECK_FACE` face has a height within `hSize` of `y`; otherwise
returns the minimum absolute distance to any such face, or `CLIP_OUT` if none exist.

### `CheckSolid(sx, sy, sz, dx, dy, dz)` → bool (`smStage3d.cpp:1756`)

Tests whether the line segment `(sx,sy,sz)→(dx,dy,dz)` intersects any solid face. Checks the
cells at both the source and destination XZ coordinates:

```
For cell at (dx, dz):
    for each face with SMMAT_STAT_CHECK_FACE:
        if smGetTriangleImact(p1, p2, p3, &sp, &dp): return TRUE
For cell at (sx, sz):
    (same test)
return FALSE
```

`smGetTriangleImact` (`smStage3d.cpp:146`) tests whether the segment `sp→ep` crosses the
triangle's plane and (if so) whether the crossing point is inside the triangle. It uses
`smGetPlaneProduct` for both tests.

### `smGetPlaneProduct(p1, p2, p3, p)` → int (`smStage3d.cpp:20`)

Returns the signed distance (plane product) of point `p` from the plane defined by `(p1, p2, p3)`.
All vectors are right-shifted by 6 to prevent overflow during cross product computation, then
shifted right by 2 for the normal components and by 6 again for the dot product:

```
ux = (p2-p1) >> 6;  vx = (p3-p1) >> 6
nx = (uy*vz - uz*vy) >> 2    (cross product, further scaled)
result = (nx*((p.x-p1.x)>>6) + ny*... + nz*...) (dot product)
```

Sign of result: positive = point is on the same side as the outward normal; negative = opposite.

### `smGetTriangleImact(p1, p2, p3, sp, ep)` → bool (`smStage3d.cpp:146`)

1. If `c1 = smGetPlaneProduct(p1,p2,p3, sp)` and `c2 = smGetPlaneProduct(p1,p2,p3, ep)` have the
   same sign (both ≤ 0 or both > 0): segment does not cross the plane → return FALSE.
2. Shift the triangle by `(ep - sp) << 4` to create three "shifted" vertices.
3. Perform three plane-product tests (one per edge `p1-p2`, `p2-p3`, `p3-p1`) against the
   shifted triangle. All three must be negative for the endpoint to be "inside" the triangle
   → return TRUE.

This is an approximate inside-test: using the shifted triangle edges rather than computing the
exact barycentric coordinates of the plane intersection. The `<< 4` shift scales the direction
vector for numerical stability but introduces approximation for segments that nearly graze triangle
edges.

### `GetPlaneProduct(face, p)` (`smStage3d.cpp:407`)

Member function version: uses the pre-computed `face->VectNormal` (set during `SetVertexShade`)
rather than recomputing the cross product. Formula:

```
result = (VectNormal[0] >> 4) * ((p.x - v0.x) >> 4)
       + (VectNormal[1] >> 4) * ((p.y - v0.y) >> 4)
       + (VectNormal[2] >> 4) * ((p.z - v0.z) >> 4)
```

The `>> 4` shifts prevent overflow; `v0` is `Vertex[face->Vertex[0]]`.

### `CheckNextMove(Posi, Angle, MovePosi, dist, ObjWidth, ObjHeight, CheckOverLap)` (`smStage3d.cpp:584`)

High-level movement validation. Returns non-zero on success with new position written to `MovePosi`.

The function probes three facing angles: `Angle.y`, `Angle.y - 768`, `Angle.y + 768` (the primary
direction and two 67.5° divergences, since `ANGLE_360/4 * 0.75 ≈ 768`). For each angle (`ccnt` in
0..2):

1. Call `MakeAreaFaceList` with `±fONE*64` AABB.
2. Build probing rays via `smMakeTLine(Posi, &zAngle[ccnt], dist, ObjWidth, ObjHeight, Lines, &ep)`,
   producing 4 line segments that model the character's movement cone.
3. Scan all faces in the face list:
   - If `SMMAT_STAT_CHECK_FACE`: call `GetPolyHeight(face, ep.x, ep.z)` to find floor height.
     If within `Stage_StepHeight = 10 * fONE` of the character's current Y, accept as new floor.
     Set global `CheckFace`.
   - If `Transparency > 0.1 || sMATS_SCRIPT_ORG_WATER`: accumulate `WaterHeight`.
4. If a valid floor was found, check `GetTriangleImact` against all solid faces. If no
   intersection found, write the new position and return `ccnt + 1` (1 = primary, 2 = left
   slide, 3 = right slide).
5. On first attempt failure (`ccnt == 0`), halve `dist` for subsequent angle probes.

Global `smStage_WaterChk` is set to `WaterHeight` when a floor is found, so callers can detect
water.

`Stage_StepHeight = 10 * fONE = 2560` (`smStage3d.cpp:11`) — the maximum height step a character
can automatically climb.

#### `smMakeTLine` and `smMakeXLine`

`smMakeTLine` (`smStage3d.cpp:229`): builds 4 probing segments arranged as a forward cone:
- Segment 0: bottom of character (Y = `fONE*12`) forward to `dist + fONE*12`.
- Segment 1: top of character (Y = `ObjHeight - ObjHeight/4`) forward to same.
- Segments 2–3: lateral (left/right by `ObjWidth/4`) at bottom and top at the destination.

`smMakeXLine` (`smStage3d.cpp:288`): similar but adds diagonal segments at the destination for
X-directional checks. Returns 6 segments. Currently this variant is commented out in favour of
`smMakeTLine`.

`GetMoveLocation(x, y, z, angX, angY, angZ)` (from `smgeosub.cpp`) computes the rotated offset
vector and stores results in globals `GeoResult_X/Y/Z`.

### `CheckVecImpact(Posi, Angle, dist)` → bool (`smStage3d.cpp:879`)

Line-of-sight check. Constructs a single segment from `Posi` to `Posi + dist * forward`, tests
against all solid faces in `±fONE*64` AABB. Moves `Posi` to the endpoint (whether or not a
collision occurred). Returns TRUE if clear.

### `CheckVecImpact2(sx,sy,sz, ex,ey,ez)` → bool (`smStage3d.cpp:923`)

Same but with explicit endpoints and a larger search radius `±fONE*128`. Does not move any pointer.
Returns TRUE if the segment is clear.

### `CheckFaceIceFoot(Pos, Angle, CheckHeight)` (`smStage3d.cpp:1404`)

Detects ice surfaces. Finds the highest `SMMAT_STAT_CHECK_FACE && sMATS_SCRIPT_CHECK_ICE` face
beneath `Pos`, within `fONE*16384 + CheckHeight` vertical range. If found:
- Sets `Angle.x` and `Angle.z` from the face's stored normal using `GetRadian2D`.
- Sets `Pos.y` to `faceheight + fONE`.
Returns 1 on ice contact, 0 otherwise.

### `GetThroughPlane(face, sp, ep)` (`smStage3d.cpp:420`)

Delegates to global `smGetThroughPlane`, scaling all coordinates right by 5 (`>> 5`) before
calling. Returns TRUE if the segment `sp→ep` crosses the face's plane and the crossing parameter
`t` is in `[0, 8]` (where `t = 8` corresponds to the endpoint). Note: the original `smGetThroughPlane`
uses `t` in units where `fONE = 8` (see `smStage3d.cpp:87`), not `[0, 1]` as the floating-point
reference implementation would use.

---

## Stage Objects — `smSTAGE_OBJECT`

### Placement — `AddObject`

Two overloads at `smStgObj.cpp:29` and `71`:

**`AddObject(smPAT3D*, x, y, z, angX, angY, angZ)`**: explicit position.

**`AddObject(smPAT3D*)` (implicit position)**: reads position from the pattern's first object's
transformation matrix: `x = Pat->obj3d[0]->Tm._41`, `y = Pat->obj3d[0]->Tm._43`,
`z = Pat->obj3d[0]->Tm._42`. Note the swapped `_42`/`_43` column indices reflect the Y↔Z swap
convention used for objects imported into the stage.

**`AddObjectFile(szFile, szBipFile)` (`smStgObj.cpp:119`)**: loads the pattern from an ASE file
via `smASE_Read` / `smASE_ReadBone`, then calls the implicit-position overload.

Cell index for placement (`smStgObj.cpp:50–51`):
```cpp
w = (x >> (6 + FLOATNS)) & 0xFF;   // x / (64 * 256) mod 256
h = (z >> (6 + FLOATNS)) & 0xFF;   // z / (64 * 256) mod 256
```
Same formula as `StageArea`. Objects are chained via `LinkObj` within each cell.

`MAX_STAGEOBJ = 1024` is the hard limit; `AddObject` returns FALSE if exceeded.

### Drawing — `smSTAGE_OBJECT::Draw`

**`Draw(smSTAGE_OBJ3D* mobj)`** is a shared-engine dispatch without native GPU
objects. The client installs draw/release callbacks when the render device is
initialized and clears them on shutdown. A null object/pattern or absent draw
callback returns FALSE. For a valid object:

1. Compute elapsed time `tm = GetCurrentTime() - mobj->LastDrawTime`.
2. Advance frame: `Frame = mobj->Pattern->Frame + (tm << 1)` (two frame steps per millisecond).
3. Wrap to `MaxFrame` (from `TmParent->MaxFrame` or `Pattern->MaxFrame`); if over by a full cycle,
   reset to 160 (a hardcoded "idle" frame).
4. With `MaxFrame <= 0`, keep Frame at zero; texture animation still uses the
   separate render timestamp. Static geometry therefore does not acquire a new
   deformation every frame merely because time advanced.
5. Store `LastDrawTime = now`, stamp `mobj->sum = SumCnt`, and invoke the draw
   callback with the object, current Camera/CameraAngle and timestamp.
6. The bridge prepares shared ActorResources. `ActorFrameMesh::BuildFromStageObject`
   sets pattern position, applies `SetFixPosi`, invalidates the pattern or
   TmParent's last-frame cache, and calls `SetFrame`. Per-node `WorldForm`
   supplies the current world vertices and normals; material/UV grouping is
   preserved. Fixed placement uses each node's authored matrix, not only the
   first node's pivot.
7. The bridge captures ordinary model illumination including object lights and
   submits the pose. The color and shadow traversals independently test its
   animated batch bounds; an off-camera prop can still be a light-view caster.

**`Draw(x, y, z, ax, ay, az)`** stores Camera/CameraAngle and visits the bounded
`mObj[0..nObj)` array exactly once:

```cpp
for (int index = 0; index < nObj; ++index)
    Draw(&mObj[index]);
SumCnt++;
```

ObjectMap and LinkObj still describe placement but are not a visibility source.
No stale/empty MapPosi table may suppress a model. The linear visit is bounded
by MAX_STAGEOBJ; animated CPU deformation happens before view-specific batch
rejection, so this is not an assertion that off-camera props have zero CPU cost.

There is no active smSTAGE_OBJECT::Draw2 scanline-rebuilding API. DrawStage2's
caller explicitly invokes the same bulk Draw when props are required.

**`smSTAGE3D::DrawOpeningStage(..., frameStep)`** submits the static mesh and
iterates `mObj[0..nObj)`, setting Frame to `min(frameStep, MaxFrame-1)` when a
positive maximum exists (otherwise frameStep), then invokes the modern prop
draw callback. It does not advance each prop again through elapsed-time Draw.

---

## Camera Globals and Fog (`smMap3d.cpp`)

`smInitColorZClip(r, g, b)` (`smMap3d.cpp:51`):
```cpp
ccBackColor = { r, g, b };
smBackColor = RGBA_MAKE(r, g, b, 0);
```
Sets the background/fog colour. Called by `DrawStage` callers (e.g. field code) to set the sky
colour before rendering.

`smConvZ3D(z)` (`smMap3d.cpp:377`):
```cpp
rz = (z + AddDepthZ) / 4096.f;   // AddDepthZ = 0 by default
clamp to [0, 1]
```
Legacy software renderer Z-buffer conversion. `AddDepthZ` (`smMap3d.cpp:19`, default 0) allows a
global Z offset.

`SetViewLength()` (`smMap3d.cpp:120`): copies `ViewPointLen` into `ViewLength[4]`.

`SetViewRadian()` (`smMap3d.cpp:128`): for each of the 4 corners, `ViewRad_X[i] = GetRadian(CameraAngX + VRad_X[i])` and `ViewRad_Y[i] = GetRadian(CameraAngY + VRad_Y[i])`. Clamps if `> ANGLE_180`.

`GetRadian(Rad)` (`smMap3d.cpp:390`): `return Rad & ANGCLIP` (= `Rad & (ANGLE_360 - 1) = Rad & 4095`).

`SetNormal(p1, p2, p3, normal)` (`smMap3d.cpp:93`): computes the float cross product of
`(p2-p1)×(p3-p1)`, normalises to length 1, scales to `32767`, stores as `int`. Used in
`SetVertexShade`.

---

## Stage vs. Model Geometry

| Property | Stage (`smSTAGE3D`) | Model (`smOBJ3D` / `smPAT3D`) |
|---|---|---|
| Coordinate space | World space (vertices already transformed at load) | Local object space (transformed by `TmResult` at render time) |
| Bone animation | None | Full skeleton + physique skinning |
| Spatial index | `StageArea[256][256]` grid | `Bound`/AABB sphere per object |
| Vertex colours | Pre-baked (directional + point lights) | Set per draw from `pLight` and dynamic lights in `smRend3d` |
| Collision | `MeshState & SMMAT_STAT_CHECK_FACE` faces | No collision; characters use `smSTAGE3D` for collision |
| Texture UVs | V-negated (`stored_v = -v_ase`) | V-flipped (`stored_v = 1 - v_ase`) |
| File format | `"SMD Stage data Ver 0.72"`, `smSTAGE_VERTEX`/`smSTAGE_FACE` | `"SMD Model data Ver 0.62"`, `smOBJ3D`/`smVERTEX`/`smFACE` |

For model geometry internals, see [`docs/engine/smlib3d-overview.md`](smlib3d-overview.md) and
[`docs/engine/smd-smb-format.md`](smd-smb-format.md).

---

## Map/Minimap Data (`smMap3d.cpp`, `smMap3d.h`)

`smMap3d.cpp` does **not** implement a minimap subsystem. It provides the camera-space globals and
projection tables described above. The "map" in its name refers to the spatial extent of the stage
(the `StageArea` grid), not a UI map.

The `smMAP3D_ReadASE` function referenced in documentation (`src/shared/smLib3d/smRead3d.h:35`) is
declared as `int smMAP3D_ReadASE(char *file)` but its implementation was **not found** in
`src/shared/smLib3d/smRead3d.cpp` (3332 lines searched). It may have existed in an earlier version or in
a library-only build. The architecture overview (`docs/architecture/00-system-overview.md:593`)
states the server uses `smMAP3D_ReadASE` for map data loading, but no call site was found in
`src/`. UNVERIFIED — the function declaration exists in `smRead3d.h:35` but no definition or call
site is present in the `src/smLib3d/` sources.

The in-game minimap UI is implemented in `src/FullZoomMap.*` (world map zoom) and draws from
2D image files, not from the 3D stage mesh. See `docs/engine/ui-camera-forms.md` for the UI layer.

`MAP_SIZE = 256` (`smStage3d.h:6` and `smType.h:2`): the grid dimension used for both
`StageArea[256][256]` and `smSTAGE_OBJECT::ObjectMap[256][256]`. This constant appears in both
headers independently.

---

## Important Implicit Behaviors and Artifacts

### Toroidal Cell Grid

The `& 0xFF` masking on all cell index accesses means both `StageArea` and `ObjectMap` wrap at
cell 256. A stage that extends beyond 16384 integer world units (= 256 * 64) in any axis will
have its outer faces silently collide with inner-area cells. In practice, stages fit within this
budget.

### `Head` Field Must Be Set After Load

`SaveFile` forces `Head = FALSE` (`smStage3d.cpp:2304`). Any code that loads a stage from the
binary cache must set `Head = TRUE` after `LoadFile` / `smSTAGE3D_ReadASE` returns, or all
`DrawStage`, `CheckNextMove`, `CheckSolid`, `GetFloorHeight`, `CheckVecImpact`, etc. calls will
silently return 0 / `CLIP_OUT`.

### `sDef_Color` Overflow

`sDef_Color` is `short[4]`, allowing values > 255. `AddVertexLightRound` clamps to 360.
When the renderer reads vertex colours via `bCol[]` (which expects `BYTE`), the conversion from
the `short` `sDef_Color` field truncates the low 8 bits. Values 256–360 map to 0–104 —
**this is an overbright corruption** for heavily lit vertices. The `smRend3d` code casts the
`sDef_Color` short to `int` then clamps to `[0, 255]` in practice (UNVERIFIED — depends on
`InitStageMesh` path).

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
(`smStage3d.cpp:667`). The water height is stored in `smStage_WaterChk` (extern, declared
`smStage3d.cpp:13`). The caller reads this after `CheckNextMove` returns to determine if the
character is swimming.

### Material Index Packed into `Face->Vertex[3]`

The `Vertex[4]` field of `smSTAGE_FACE` stores the material index (not a vertex index) at
position `[3]`. This is the same layout as `smFACE` in model objects. The material index is
used to look up `smMaterial[face->Vertex[3]]` throughout the collision and rendering code.

### `szFileModel = "smd"` Extension for Stage Cache

The binary cache extension for stage files is `"smd"` — the same extension used for model
binary caches. The distinction is made by the magic string in the file header: models use
`"SMD Model data Ver 0.62"` while stages use `"SMD Stage data Ver 0.72"`. Loading the wrong
file type will be detected by the magic string check in `LoadFile` (`smStage3d.cpp:2381–2386`).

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
