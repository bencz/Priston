# Geometry, Models, and Skinning

## Purpose

The active renderer uses native GPU vertex/index buffers and skinning in
`src/render`, through either OpenGL or D3D11. The object, loader, fixed-point and
normal-encoding details below remain relevant to its input. Descriptions of
software rasterization, `src/shared/smLib3d` paths and old line numbers in the
detailed reference are historical; current engine sources are `src/smLib3d`.
Use [render pipeline](../architecture/render-pipeline.md) for active submission
and immutable snapshot ownership, not an obsolete device API.

This document describes how 3D character and object models are represented in memory, how the
node hierarchy is built and animated, how physique (vertex skinning) transforms skinned meshes
at runtime, and how transformed geometry is submitted to the software rasterizer. The system
covers two runtime classes (`smOBJ3D` and `smPAT3D`) and the loader code that fills them from
binary `.smd`/`.smb` files or from raw `.ase` ASCII source.

## Active GPU normals, shading and model detail

`render/scene/RenderMesh.cpp::BuildSkinnedMeshSource` creates immutable geometry
for a PatternObjectSelection (128-bit object mask) and a palette of at most 128
single-influence bones. Vertices keep bone-local positions and normals; frame
snapshots capture the corresponding pose and legacy lighting coefficients.
Palette overflow rejects this GPU source and permits the existing CPU-deformed
path; it does not silently drop bones or lower the model LOD.

Actor batch construction also records whether each face supplies a second UV
link. A run splits when material or secondary-UV availability changes; this
applies to GPU-skinned, CPU-deformed, fixed-pattern and stage-object actor
builders. Vertex records and serialized assets do not change. The runtime-only
`MeshBatch::hasSecondaryUv` lets an equipment overlay choose UV0 when UV1 is
absent, without duplicating meshes or changing other materials' UVs. The choice
is draw-uniform in both vertex programs. See
[equipment material capture](materials-and-blend-modes.md#equipment-overlay-capture)
for material/texture ownership and scrolling.

Both active vertex records are 96 bytes, native floats/shorts, not SMD disk records:

| Offset | WorldVertex | SkinnedVertex |
|---:|---|---|
| 0 | float3 world position | float3 bone-local position |
| 12 | float3 world shading normal | float4 normal: xyz decoded direction/256, w endpoint-encoding flag |
| 24 | four signed short legacy RGBA light values | last float of the normal above |
| 28 | remaining light bytes | float bone palette index |
| 32 | eight float2 UV pairs | eight float2 UV pairs |

The WorldVertex normal attribute uses D3D NORMAL and GL location 10; position,
light and eight UV pairs occupy GL 0, 1, 2..9. Skinned input remains GL position 0,
normal 1, bone index 2, UVs 3..10. BuildActorVertexNormal subtracts source position
only when HasNormalEndpoints is true, converts xyz by 1/256, and writes w=1;
older direction-only normals are scaled without subtraction and use w=0.
This representation also feeds the existing legacy per-bone lighting formula;
changing its magnitude or encoding would alter base brightness.

The skinned color vertex shader derives a normalized world shading direction
from the endpoint normal using the palette's linear inverse-transpose. Cofactors
avoid uploading another matrix palette; determinant sign handles mirrored Y/Z
coordinates, and the transform supports nonuniform scale. It neither translates
normals nor subtracts position a second time. Determinant magnitude <=1e-12,
zero normals and old non-endpoint inputs fall back to geometric fragment normals.
CPU-deformed meshes decode transformed endpoint normals where available, with
face normals as fallback; no averaging across authored hard edges is invented.

Illumination interpolates these shading normals across triangles, then normalizes
and orients them to the camera-facing geometric hemisphere for two-sided content.
Only incidence uses the smooth normal. Shadow receiver-plane depth slopes remain
geometric derivatives, for directional and local maps alike. The complete formulas
and zero-length behavior are in [lighting and shadows](lighting-and-shadows.md#smooth-shading-normals-versus-geometric-shadow-planes).
Smoothing lighting cannot round a polygonal silhouette, change topology or add
texture/normal-map detail absent from the asset.

`presentation/actors/ActorRender.cpp` chooses model groups using squared 3D
camera-to-actor distance in integer world units (XYZ differences shifted by
FLOATNS before squaring): high when dDist <36864 (192 squared) and a HighModel
group exists; low when dDist >102400 (320 squared) and a LowModel exists;
otherwise default. Equality uses default. The body and secondary/head pattern
are checked independently against their own group availability. Group names
select up to four objects without mutating shared pattern geometry. This policy
is independent of `ptReg.rgx` Graphic/TextureQuality; that setting controls
texture-quality state and some weather/effect detail, not character topology.
World illumination and UI portraits have separate environment/shadow scopes, so
a brightness/shading difference alone is not proof that different LODs were used.

---

## Key Files

| Path | Role |
|---|---|
| `src/shared/smLib3d/smObj3d.h` | Declarations for `smOBJ3D`, `smPAT3D`, `smFRAME_POS`, `smDFILE_HEADER`, `smDFILE_OBJINFO`, `SMotionStEndInfo`. |
| `src/shared/smLib3d/smObj3d.cpp` | All `smOBJ3D` and `smPAT3D` method implementations: hierarchy linking, TM animation, skinned world-space transform, frustum cull, render submission. 3048 lines. |
| `src/shared/smLib3d/smRead3d.h` | Declarations for `smASE_Read`, `smASE_ReadBone`, `smASE_MergeBone`, `smASE_TalkReadBone`, `smFindFile`. |
| `src/shared/smLib3d/smRead3d.cpp` | ASE text parser (material list, geometry objects, physique assignments, TM keyframes). Binary cache writers/readers via `smPAT3D::SaveFile`/`LoadFile`. 3332 lines. |
| `src/shared/smLib3d/smgeosub.cpp` | Geometric utility functions: `GetMoveLocation`, `MakeTraceMatrix`, angle/distance helpers. 822 lines. |
| `src/shared/smLib3d/smGeosub.h` | Declarations for geometry utilities. |
| `src/shared/smLib3d/smmatrix.cpp` | Matrix and quaternion math: `smMatrixMult`, `smMatrixInvert`, `D3DMath_QuaternionSlerp`, `smFMatrixFromQuaternion`, conversion functions. 977 lines. |
| `src/shared/smLib3d/smType.h` | Core data types: `smVERTEX`, `smFACE`, `smTEXLINK`, `smMATRIX`, `smFMATRIX`, `smTM_ROT`, `smTM_POS`, `smTM_SCALE`, `smRENDVERTEX`, `smRENDFACE`. 688 lines. |
| `src/shared/smLib3d/smTexture.h` | `smMATERIAL_GROUP` class; `MATRIAL_MAX` (5000). |
| `src/shared/smLib3d/smrend3d.h` | `RENDER_VERTEX_MAX` (20000), `smRENDER3D` class with `AddObjectVertex`/`AddObjectFace`. |
| `docs/engine/smd-smb-format.md` | Binary file layout for `.smd`/`.smb` (ground truth for on-disk representation). |
| `docs/engine/software-render-pipeline.md` | What happens after `BeginRender()` — clip, project, rasterize. |
| `docs/engine/math-matrix-fixedpoint.md` | Fixed-point constants, matrix types, quaternion math. |
| `docs/data/inx-and-model-index-format.md` | How `.inx` files reference model files. |

---

## Fixed-Point and Scale Conventions

All spatial coordinates throughout this subsystem use **8-bit fractional fixed-point**:

```
// src/shared/smLib3d/smType.h:21-23
#define fONE    256     // 1.0 world unit = 256
#define FLOATNS 8       // right-shift to convert fixed-point product back to fONE scale
#define FLOATDS 8       // right-shift when reading from look-up tables (sin/cos)
```

A vertex stored as `x = 512` means 2.0 world units. Matrix rotation elements with value 256
represent 1.0. When two fixed-point numbers are multiplied the product must be shifted right by
`FLOATNS` (8) to return to the same scale. The `smMATRIX` identity has `256` on the diagonal
(`src/shared/smLib3d/smmatrix.cpp:13-17`). The `smFMATRIX` identity uses native `float` `1.0f`
(`smmatrix.cpp:655-659`).

The animation keyframe position track (`smTM_POS`) stores float world coordinates in units
where `1.0f == 1 / fONE` world unit; when written into the matrix translation row they are
used directly as floats (`smObj3d.cpp:1217-1219`). Scale keyframes (`smTM_SCALE`) use the
`fONE`-scaled integer representation (`smRead3d.cpp:1334-1338`).

---

## Core Data Structures

### smVERTEX — Per-Vertex Geometry and Normal

```cpp
// src/shared/smLib3d/smType.h:184-187
struct smVERTEX {
    int x, y, z;      // object-space position, fONE-scaled fixed-point
    int nx, ny, nz;   // vertex normal (set by SetGNormals; after ReformTM/ReformPhysique these
                       // hold absolute world-pointing vectors, not pure direction vectors)
};
```

**Normal encoding detail (important):** After `smOBJ3D::SetGNormals` computes averaged face
normals, it immediately adds the vertex position to the normal:

```cpp
// src/shared/smLib3d/smObj3d.cpp:792-794
Vertex[cnt].nx += Vertex[cnt].x;
Vertex[cnt].ny += Vertex[cnt].y;
Vertex[cnt].nz += Vertex[cnt].z;
```

The result is that `nx/ny/nz` is a world-space point offset from the origin along the normal
direction rather than a pure direction vector. This is a consequence of the flag
`OBJ_HEAD_TYPE_NEW_NORMAL (0x80000000)`: when that flag is set on the node `Head` field, the
`WorldForm` function applies the full `mWorld` matrix (including translation row) to the
normal. When the flag is clear it applies only the rotational `mLocal` part. Objects saved
from the ASE pipeline always set this flag (`smObj3d.cpp:2121`).

### smFACE — Triangle

```cpp
// src/shared/smLib3d/smType.h:189-195
struct smFACE {
    WORD v[4];            // v[0..2] = vertex indices into smOBJ3D::Vertex[]
                          // v[3]    = material index (registered smMATERIAL slot number)
    smFTPOINT t[3];       // unused in the ASE path; actual UV stored in lpTexLink
    smTEXLINK *lpTexLink; // singly-linked list of texture-layer UV records (one per material layer)
};
```

`v[3]` holds the resolved `smMATERIAL` index in the global or per-pattern `smMATERIAL_GROUP`
array, written by `smOBJ3D::SetFaceMaterial` after the ASE loader resolves each face's
material reference (`smRead3d.cpp:1505-1593`).

### smTEXLINK — Per-Face UV Coordinate Set

```cpp
// src/shared/smLib3d/smType.h:178-182
struct smTEXLINK {
    float u[3], v[3];     // UV coordinates for the three triangle vertices, one set per texture layer
    DWORD *hTexture;      // pointer to the smMATERIAL::smTexture[n] slot (pointer to pointer)
    smTEXLINK *NextTex;   // next texture layer for this face (multi-texture chain)
};
```

Each face may reference up to eight texture layers (one per material texture slot) via the
`NextTex` linked list. At most eight iterations are searched when appending a new layer
(`smObj3d.cpp:614`). The UV values are `float` in `[0, 1]` range after the ASE tiling and
rotation transforms are applied (`smRead3d.cpp:1530-1548`). The V axis is flipped:
`ftpoint[cnt2].v = 1 - fv` (`smRead3d.cpp:1548`).

### smTM_ROT, smTM_POS, smTM_SCALE — Animation Keyframes

```cpp
// src/shared/smLib3d/smType.h:197-217
struct smTM_ROT {
    int   frame;       // absolute timeline tick (SCENE_TICKSPERFRAME = 160 ticks per frame)
    float x, y, z, w; // quaternion axis components (incremental rotation quaternion)
};

struct smTM_POS {
    int   frame;       // absolute timeline tick
    float x, y, z;    // world position in float units (NOT fONE-scaled)
};

struct smTM_SCALE {
    int   frame;       // absolute timeline tick
    int   x, y, z;    // scale, fONE-scaled (256 = 1.0)
};
```

**Important rotation encoding:** The ASE exporter stores each keyframe as an **incremental
axis-angle** quaternion (delta from the previous keyframe), not an absolute orientation. The
loader converts this on import: it accumulates all deltas into `TmPrevRot`, a pre-built array
of absolute `smFMATRIX` rotation matrices (one per keyframe). `GetRotFrame` then SLERPs from
zero rotation toward the next keyframe's incremental delta, then multiplies by `TmPrevRot[cnt]`
to produce the absolute rotation (`smObj3d.cpp:1182-1183`):

```cpp
smFMatrixFromQuaternion( gmat , qx,qy,qz,qw );   // delta quaternion -> matrix
smFMatrixMult( gmat , PrevRot[cnt], gmat );        // compose: absolute = prev_absolute * delta
```

This two-step accumulation is done in double precision at load time (`smRead3d.cpp:1649-1671`)
to avoid cumulative fixed-point error, then converted to `smFMATRIX` (float).

### smFRAME_POS — Animation Segment Descriptor

```cpp
// src/shared/smLib3d/smObj3d.h:44-49
struct smFRAME_POS {
    int StartFrame;  // first tick of this animation segment
    int EndFrame;    // last tick + 1 of this animation segment
    int PosNum;      // index into TmRot[]/TmPos[]/TmScale[] where this segment begins
    int PosCnt;      // number of keyframes in this segment (0 = no data for this segment)
};
```

Up to `OBJ_FRAME_SEARCH_MAX = 32` segments per track are supported
(`smObj3d.h:6`). When a merged bone file is built by `smASE_MergeBone`, each source animation
file becomes one segment (`smRead3d.cpp:2204-2206`).

### smOBJ3D — Single Mesh Node

The central runtime object for one named node in the scene hierarchy.

```cpp
// src/shared/smLib3d/smObj3d.h:76-246
class smOBJ3D {
    DWORD Head;                  // magic 0x41424344 ('ABCD') | OBJ_HEAD_TYPE_NEW_NORMAL flag

public:
    smVERTEX  *Vertex;           // heap array of nVertex vertices
    smFACE    *Face;             // heap array of nFace triangles
    smTEXLINK *TexLink;          // flat pool for smTEXLINK records; Faces point into it

    smOBJ3D **Physique;          // [nVertex] array: for each vertex, the bone smOBJ3D* that owns it
                                 // NULL if not a skinned mesh

    smVERTEX   ZeroVertex;       // zero-position vertex used as origin for frustum tests

    int maxZ, minZ;              // object-space bounding box (y/z naming is swapped)
    int maxY, minY;
    int maxX, minX;

    int dBound;                  // squared bounding radius (object-space, >>FLOATNS units)
    int Bound;                   // bounding sphere radius (sqrt(dBound)), used for frustum cull

    int MaxVertex, MaxFace;      // allocated capacity
    int nVertex, nFace;          // actual counts
    int nTexLink;                // number of used smTEXLINK slots

    int ColorEffect;             // TRUE = pass vertex colors to renderer (default TRUE)
    DWORD ClipStates;            // bitmask of active clip planes (SMCLIP_* flags)

    POINT3D Posi;                // world position set by SetPosi (fONE-scaled)
    POINT3D CameraPosi;          // camera-relative position (computed during render)
    POINT3D Angle;               // world angle set by SetPosi

    int Trig[8];                 // cached sin/cos for current camera angle

    char NodeName[32];           // scene graph node name (e.g. "Bip01 R Thigh")
    char NodeParent[32];         // parent node name; empty string if root
    smOBJ3D *pParent;            // resolved pointer after LinkObject()

    smMATRIX  Tm;                // bind-pose world TM (fONE-scaled), read from *TM_ROW0..3
    smMATRIX  TmInvert;          // inverse of Tm, computed by ReformTM()/ReformPhysique()
    smFMATRIX TmResult;          // current animated transform (float), output of TmAnimation()
    smMATRIX  TmRotate;          // bind-pose rotation only (from TM_ROTAXIS/ROTANGLE)

    smMATRIX  mWorld;            // world matrix used by WorldForm() to transform vertices
    smMATRIX  mLocal;            // rotation-only part of TmResult (no translation)

    int lFrame;                  // (unused; was intended for frame caching)

    float qx, qy, qz, qw;       // bind-pose rotation quaternion (raw axis-angle before conversion)
    int   sx, sy, sz;            // bind-pose scale (fONE-scaled)
    int   px, py, pz;            // bind-pose translation (fONE-scaled)

    smTM_ROT   *TmRot;           // rotation keyframe array
    smTM_POS   *TmPos;           // position keyframe array
    smTM_SCALE *TmScale;         // scale keyframe array
    smFMATRIX  *TmPrevRot;       // pre-accumulated absolute rotation matrices (one per rot keyframe)

    int TmRotCnt;                // number of rotation keyframes
    int TmPosCnt;                // number of position keyframes
    int TmScaleCnt;              // number of scale keyframes

    smFRAME_POS TmRotFrame[OBJ_FRAME_SEARCH_MAX];   // segment tables for multi-motion rot
    smFRAME_POS TmPosFrame[OBJ_FRAME_SEARCH_MAX];   // segment tables for multi-motion pos
    smFRAME_POS TmScaleFrame[OBJ_FRAME_SEARCH_MAX]; // segment tables for multi-motion scale
    int TmFrameCnt;              // number of segments (0 = single contiguous motion)
};
```

### smPAT3D — Pattern Container (Multi-Node Scene)

A pattern holds up to 128 `smOBJ3D` nodes that form a complete character or prop model.

```cpp
// src/shared/smLib3d/smObj3d.h:248-341
class smPAT3D {
    DWORD Head;
public:
    smOBJ3D *obj3d[128];          // node array; maximum 128 objects per pattern
    BYTE TmSort[128];             // topologically sorted node indices (roots first)

    smPAT3D *TmParent;            // skeleton smPAT3D driving a skinned mesh smPAT3D

    smMATERIAL_GROUP *smMaterialGroup; // per-pattern material table (owns materials)

    int MaxFrame;                 // total animation length in ticks
    int Frame;                    // current animation tick (set by caller before RenderD3D)

    int SizeWidth, SizeHeight;    // bounding box dimensions (x, y)
    int nObj3d;                   // number of active nodes
    DRZTEXTURE2 *hD3DTexture;     // (currently unused)

    POINT3D Posi;                 // world position of the pattern
    POINT3D Angle;                // world orientation
    POINT3D CameraPosi;           // camera position relative to pattern

    int dBound, Bound;            // bounding sphere (inherited from largest child object)

    smFRAME_POS TmFrame[OBJ_FRAME_SEARCH_MAX]; // segment descriptors (copy of merged keyframe ranges)
    int TmFrameCnt;               // number of segments

    int TmLastFrame;              // cached last frame to skip redundant TmAnimation calls
    POINT3D TmLastAngle;          // cached last angle to skip redundant TmAnimation calls
};
```

---

## ASE Loading Pipeline

### Entry Points

| Function | Source | Purpose |
|---|---|---|
| `smASE_ReadBone(char *file)` | `smRead3d.cpp:1913` | Load a bone skeleton (`.ase` → `.smb`). Accepts only nodes whose `NodeName` starts with `"Bip"`. |
| `smASE_TalkReadBone(char *file)` | `smRead3d.cpp:1992` | Load a facial/talk bone skeleton. Like `ReadBone` but additionally accepts the `"Head"` node even without animation data. |
| `smASE_Read(char *file, char *szModelName)` | `smRead3d.cpp:1803` | Load a skinned or rigid mesh (`.ase` → `.smd`). Skips any node starting with `"Bip"`. If `smPhysique` is set, links physique assignments. |
| `smASE_MergeBone(char *szMeshFile, char **FileList, int FileCnt, int ReadType)` | `smRead3d.cpp:2084` | Merge `FileCnt` separate bone animation files into one concatenated skeleton. |

### Caching Protocol

All loaders first check whether a binary cache file (`.smd` or `.smb`) exists and is newer
than the `.ase` source:

```cpp
// smRead3d.cpp:1818-1820
if ( smMeshReload && (szFile=smFindFile( file , szFileModel )) ) {
    pat = smReadModel( szFile , szName );
    if ( pat ) return pat;
}
```

`smFindFile` (`smRead3d.cpp:1713`) compares last-write timestamps: if the `.smd` is newer
than the `.ase` it returns the `.smd` path; otherwise it returns false. When the `.ase` is
loaded fresh, the binary cache is always written at the end (`smRead3d.cpp:1897-1898`).

### ASE Material Reading (`ReadASE_MATERIAL` / `ReadASE_LIGHTMAP_MATERIAL`)

The material reader (`smRead3d.cpp:258`) parses `*MATERIAL`, `*SUBMATERIAL`,
`*MATERIAL_NAME`, `*BITMAP`, `*MAP_OPACITY`, `*UVW_*`, `*MATERIAL_DIFFUSE`, etc. Key facts:

- **Blend type** is encoded in the material name string, detected by substring search against
  `MaterialFormBlend[]`: `BLEND_ALPHA:` → `SMMAT_BLEND_ALPHA`, `BLEND_ADDCOLOR:` →
  `SMMAT_BLEND_ADDCOLOR`, etc. (`smRead3d.cpp:241-246`, `348-353`).
- **Texture form scripts** (UV generation modes) are also embedded in the material name:
  `FS_FORMX:`, `FS_SCROLL:`, `FS_REFLEX:`, etc. (`smRead3d.cpp:156-181`).
- **Material deduplication** uses a byte-weighted checksum plus BITMAP[0] name comparison. Two
  materials with the same checksum and same first bitmap path share one `smMATERIAL` slot
  (`smRead3d.cpp:485-550`).
- The lightmap reader (`ReadASE_LIGHTMAP_MATERIAL`, `smRead3d.cpp:575`) additionally handles
  `*LM_` prefix materials (multi-channel lightmapping) by splicing the lightmap texture into
  the secondary texture slot of each sub-material.

### ASE Geometry Object Reading (`ReadASE_GEOMOBJECT`)

Called for each `*GEOMOBJECT` block. Key parsing steps (`smRead3d.cpp:1031-1693`):

1. `*NODE_NAME` → `obj->NodeName` (truncated to 31 chars)
2. `*NODE_PARENT` → `obj->NodeParent`
3. `*MESH_NUMVERTEX` / `*MESH_NUMFACES` → calls `obj->Init(nVertex, nFace, pFlag)` once both
   are known; `pFlag = 1` if `smPhysique` is set (allocates `Physique[]` array).
4. `*TM_ROW0..3` → `obj->Tm._11.._43` (bind-pose world matrix, fONE-scaled)
5. `*TM_POS` → `obj->px/py/pz` (bind-pose translation, fONE-scaled)
6. `*TM_ROTAXIS` + `*TM_ROTANGLE` → `obj->qx/qy/qz/qw`; immediately calls
   `smQuaternionFromAxis` (converts axis-angle to quaternion) and `smMatrixFromQuaternion`
   (fills `obj->TmRotate`).
7. `*TM_SCALE` → `obj->sx/sy/sz`
8. `*MESH_VERTEX` → `obj->AddVertex(x, y, z)` (fONE-scaled)
9. `*MESH_FACE` → `obj->AddFace(a, b, c)` plus `FaceMatrial[mCount++]` for material index
10. `*MESH_TVERT` / `*MESH_TFACE` → UV tables (or lightmap UV if channel 2 active)
11. `*CONTROL_ROT_SAMPLE` / `*CONTROL_TCB_ROT_KEY` → rot keyframes accumulated in local
    `TmDRot[]` (double precision)
12. `*CONTROL_POS_SAMPLE` / `*CONTROL_TCB_POS_KEY` / `*CONTROL_BEZIER_POS_KEY` → pos keyframes
13. `*CONTROL_SCALE_SAMPLE` / `*CONTROL_TCB_SCALE_KEY` / `*CONTROL_BEZIER_SCALE_KEY` → scale keyframes
14. **Physique assignments**: `*PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE` reads vertex
    index and bone name, resolves to `smPhysique->GetObjectFromName(name)`, stores in
    `obj->Physique[pNum]`. Blended-type uses the first-weight bone only (`smRead3d.cpp:1455-1468`).

**UV transform:** After face iteration, for each face-material combination, UVs are rotated,
offset, and tiled:

```cpp
// smRead3d.cpp:1532-1548
fU = tPoint[ tFace[cnt].t[cnt2] ].u - 0.5;
fV = tPoint[ tFace[cnt].t[cnt2] ].v - 0.5;
fu = (fU * fCos) + (fV * fSin);   // rotation
fv = (fV * fCos) - (fU * fSin);
fu -= fOffset_u;
fv -= fOffset_v;
fu *= fTiling_u;
fv *= fTiling_v;
fu += 0.5;
fv += 0.5;
ftpoint[cnt2].u = fu;
ftpoint[cnt2].v = 1 - fv;         // V-flip (DirectDraw convention)
```

**Rotation keyframe pre-accumulation:** After vertex/face parsing, if rotation keyframes are
present, each incremental delta quaternion is accumulated in double precision:

```cpp
// smRead3d.cpp:1662-1670
smDQuaternionFromAxis( tRot.x, tRot.y, tRot.z, tRot.w );   // axis-angle -> unit quat
smDMatrixFromQuaternion( dtmat, tRot.x, tRot.y, tRot.z, tRot.w );
smDMatrixMult( dPrevMat, dPrevMat, dtmat );                  // cumulate
smFMatrixFromDMatrix( obj->TmPrevRot[cnt], dPrevMat );       // store as float
```

Then all incremental quaternion components are converted to quaternions (not matrices) and
stored in `obj->TmRot[]` for use at runtime.

**Keyframe sentinel extension:** If the last keyframe's frame number is less than
`AseSceneLastFrame` (= `*SCENE_LASTFRAME * 160`), a duplicate sentinel keyframe is appended
at `AseSceneLastFrame` (`smRead3d.cpp:1617-1635`). This ensures the binary search loop in
`GetRotFrame`/`GetPosFrame`/`GetScaleFrame` always finds a valid bracket.

### smASE_MergeBone — Multi-Animation Concatenation

`smASE_MergeBone` (`smRead3d.cpp:2084`) loads `FileCnt` separate bone ASE files (using
either `smASE_ReadBone` or `smASE_TalkReadBone`), then concatenates their keyframe tracks
into one `smPAT3D`. Process:

1. For each file, load into `PatList[cnt]`.
2. For each node in each PatList, find or create the corresponding node in the merged `Pat3d`.
   Copy bind-pose data (Tm, TmRotate, px/py/pz, sx/sy/sz, qx..qw) from first encounter only.
3. Record the per-file keyframe block range in each node's `TmRotFrame[cnt]`,
   `TmPosFrame[cnt]`, `TmScaleFrame[cnt]` — `PosNum` = offset into the merged array,
   `PosCnt` = count from this file.
4. Set `TmFrame[cnt].StartFrame` = cumulative `NextFrame`; `NextFrame += PatList[cnt]->MaxFrame`.
5. After all files: allocate merged `TmRot[]`, `TmPos[]`, `TmScale[]`, `TmPrevRot[]` arrays.
6. Copy keyframe data from each PatList object into the merged arrays, adding
   `TmFrame[cnt].StartFrame` to each keyframe's `.frame` field to remap it to the merged
   timeline (`smRead3d.cpp:2258, 2269, 2279`).
7. Save merged skeleton as `.smb`.

The resulting `TmFrameCnt` equals `FileCnt`; segment lookup at runtime uses
`GetTmFrameRot/Pos/Scale(frame)` which searches `TmRotFrame[0..TmFrameCnt-1]` for the segment
containing `frame`.

---

## Bind-Pose Processing

After loading, before the binary cache is written, each node tree undergoes bind-pose
conversion:

### For Rigid (Non-Skinned) Models: `smPAT3D::ReformTM`

```cpp
// smObj3d.cpp:2313-2323
for (cnt = 0; cnt < nObj3d; cnt++) {
    obj3d[cnt]->SetGNormals();
    obj3d[cnt]->ReformTM();
}
```

`smOBJ3D::ReformTM` (`smObj3d.cpp:920`):
1. **Scale normalization:** divides the 3x3 rotation sub-block of `Tm` by the average scale
   `(sx+sy+sz)/3` — this removes the baked scale from the bind-pose matrix. If the node has a
   parent, the parent's scale is used instead.
2. **Invert:** calls `smMatrixInvert(TmInvert, Tm)` to produce the inverse bind-pose.
3. **Transform all vertices:** each vertex position and normal is transformed by `TmInvert`,
   bringing them from world-space bind pose into bone-local space.

The result is that after `ReformTM`, `Vertex[i].x/y/z` are in the bone's local coordinate
frame relative to its bind pose.

### For Skinned Models: `smPAT3D::ReformPhysique`

```cpp
// smObj3d.cpp:2326-2337
for (cnt = 0; cnt < nObj3d; cnt++) {
    obj3d[cnt]->SetGNormals();
    obj3d[cnt]->ReformPhysique();
}
```

`smOBJ3D::ReformPhysique` (`smObj3d.cpp:1009`):
- For each vertex, looks up `pBone = Physique[cnt]` (the assigned bone node).
- Computes `smMatrixInvert(q, pBone->Tm)` — the bone's world-to-local inverse.
- Transforms the vertex position and normal by `q`, placing them in that bone's local space.

**No scale normalization** is applied in `ReformPhysique`; scale is expected to be identity or
already normalized on the bone skeleton before skinning.

### Hierarchy Linking: `smPAT3D::LinkObject`

```cpp
// smObj3d.cpp:2340-2380
```

1. For each node, searches all other nodes for a match on `NodeParent` and sets `pParent`.
2. Builds `TmSort[]` — a topological ordering where roots come first, then their children.
   This is computed by breadth-first expansion: first pass collects all root nodes (where
   `pParent == 0`), then for each already-sorted node it appends nodes whose parent matches.
3. `TmSort` is used in all `TmAnimation` calls to guarantee parents are processed before
   children.

---

## Animation Playback

### TmAnimation — Per-Node Per-Frame

`smOBJ3D::TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo *lpFrameInfo)`
(`smObj3d.cpp:1634`):

**Step 1: Determine active keyframe segments**

```cpp
NumTmRot   = GetTmFrameRot(frame);    // returns segment index, or -1 if no data
NumTmPos   = GetTmFramePos(frame);
NumTmScale = GetTmFrameScale(frame);
```

`GetTmFrameRot/Pos/Scale` (`smObj3d.cpp:1251, 1272, 1291`) scan `TmRotFrame[0..TmFrameCnt-1]`
for the first entry where `StartFrame <= frame < EndFrame` and `PosCnt > 0`.

**Step 2: Compute local TM (qmat)**

If `TmFrameCnt > 0` (multi-motion merged skeleton):
  - Rotation: calls `GetRotFrame(qmat, &TmPrevRot[NumTmRot], &TmRot[NumTmRot], frame, lpFrameInfo)`.
    Falls back to `TmRotate` matrix if no rotation keyframes for this segment.
  - Scale: if present, builds identity matrix, calls `GetScaleFrame`, converts to float, multiplies into `qmat`.
  - Translation: calls `GetPosFrame` to fill `qmat._41/_42/_43`. Falls back to `float(px/py/pz) / fONE`.

If `TmFrameCnt == 0` (single motion, no segment table):
  - Same logic but reads from global `TmRot`/`TmPos`/`TmScale` arrays directly.
  - Only processes keyframes if the last keyframe's frame number is greater than `frame`
    (i.e., animation hasn't ended).

If no animation data at all:
  - If the node has a parent: `qmat = Tm * pParent->TmInvert` (relative bind pose).
  - If root: `qmat = Tm` (absolute bind pose as float).

**Step 3: Concatenate parent TmResult**

```cpp
// smObj3d.cpp:1796-1810
if (pParent)
    smFMatrixMult(TmResult, qmat, pParent->TmResult);
else
    TmResult = qmat;
```

`TmResult` accumulates the full world-space transform from root to this node.

**Step 4: Compute mWorld and mLocal**

If `ax == ay == az == 0` (no extra rotation):
```cpp
smIdentityMatrix(mLocal);
smMatrixFromFMatrix(mWorld, TmResult);  // float -> fONE-scaled int
```

If extra world rotation angles are provided:
```cpp
// Rotation order depends on smRender.m_dwRenderType:
if (m_dwRenderType)
    mLocal = rY * rX * rZ;   // "new" order (smObj3d.cpp:1616-1617)
else
    mLocal = rZ * rX * rY;   // "old" order (smObj3d.cpp:1620-1622)
mWorld = float_to_int(TmResult) * mLocal;
```

`mLocal` carries only the rotation component (no translation), `mWorld` is the full
world matrix used in `WorldForm()`.

### GetRotFrame — Quaternion Keyframe Interpolation

`smOBJ3D::GetRotFrame(smFMATRIX &gmat, smFMATRIX *PrevRot, smTM_ROT *tmRot, int frame, SMotionStEndInfo *lpFrameInfo)`
(`smObj3d.cpp:1130`):

1. Binary-linear scan for the bracketing keyframes `[s, e)` where `tmRot[cnt].frame <= frame < tmRot[cnt+1].frame`.
2. Compute `alpha = (frame - s) / (e - s)` as float.
3. If `lpFrameInfo` is non-null and the next keyframe `e` is past `lpFrameInfo->EndFrame`, returns the previous accumulated matrix `PrevRot[cnt]` unchanged (motion clamping).
4. Interpolate the **incremental** quaternion between zero `(0,0,0,0)` and `tmRot[cnt+1]` using SLERP:

```cpp
// smObj3d.cpp:1178
D3DMath_QuaternionSlerp(qx,qy,qz,qw, 0,0,0,0, bx,by,bz,bw, alpha);
```

5. Convert result to matrix and pre-multiply by `PrevRot[cnt]`:

```cpp
smFMatrixFromQuaternion(gmat, qx,qy,qz,qw);
smFMatrixMult(gmat, PrevRot[cnt], gmat);
```

**SLERP bug:** In `D3DMath_QuaternionSlerp` (`smmatrix.cpp:284`), the flip branch when
`fCosTheta < 0` has a typo: `Ax = -Az` instead of `Az = -Az`:

```cpp
// smmatrix.cpp:296
Ax = -Ax; Ay = -Ay; Ax = -Az; Aw = -Aw;  // second assignment overwrites Ax again; Az is not negated
```

This causes incorrect quaternion flipping when the dot product between two keyframe
quaternions is negative. The practical effect is that interpolation for such keyframes will
arc through the wrong hemisphere, producing a visible rotation artifact (the limb briefly
swings the wrong way and snaps back).

### GetPosFrame — Linear Position Interpolation

`smOBJ3D::GetPosFrame(float &x, float &y, float &z, smTM_POS *tmPos, int frame)`
(`smObj3d.cpp:1191`):

Finds the bracketing keyframes and linearly interpolates:

```cpp
alpha = float(sh) / float(ch);
x = tmPos[cnt].x + ((tmPos[cnt+1].x - tmPos[cnt].x) * alpha);
y = tmPos[cnt].y + ((tmPos[cnt+1].y - tmPos[cnt].y) * alpha);
z = tmPos[cnt].z + ((tmPos[cnt+1].z - tmPos[cnt].z) * alpha);
```

Position is stored and interpolated as native `float` (not fONE-scaled).

### GetScaleFrame — Fixed-Point Scale Interpolation

`smOBJ3D::GetScaleFrame(int &x, int &y, int &z, smTM_SCALE *tmScale, int frame)`
(`smObj3d.cpp:1226`):

Uses integer arithmetic with an 8-bit fraction for alpha:

```cpp
alpha = (sh << 8) / ch;
x = tmScale[cnt].x + (((tmScale[cnt+1].x - tmScale[cnt].x) * alpha) >> 8);
```

Scale values are fONE-scaled; `256` = 1.0.

### smPAT3D::TmAnimation — Pattern-Level Dispatch

```cpp
// smObj3d.cpp:2811-2831
for (cnt = 0; cnt < nObj3d; cnt++)
    obj3d[TmSort[cnt]]->TmAnimation(frame, ax, ay, az, lpFrameInfo);
```

Processes nodes in topological order (`TmSort`). Caches `(TmLastFrame, TmLastAngle)` and
returns immediately if the frame and angles are identical to the last call, avoiding
redundant recomputation (`smObj3d.cpp:2815-2816`).

### SetFrame — Skeleton + Pattern Frame Coordination

When a pattern has a `TmParent` (a separate skeleton driving it):

```cpp
// smObj3d.cpp:2796-2803
TmParent->TmAnimation(frame, Angle.x, Angle.y, Angle.z, lpFrameInfo);
for (cnt = 0; cnt < nObj3d; cnt++) {
    if (obj3d[cnt]->pParent)
        memcpy(&obj3d[cnt]->mWorld, &obj3d[cnt]->pParent->mWorld, sizeof(smMATRIX));
}
```

After the skeleton animates, skinned mesh nodes directly inherit their parent bone's `mWorld`
without calling `TmAnimation` on themselves (their transforms come purely from physique).

When `TalkPattern` is provided (face overlay), `TmAnimation` first checks if the node name
exists in `TalkPattern->obj3d[]`. If found, it copies `TalkPattern->obj3d[i]->TmResult`
directly as this node's local transform (`smObj3d.cpp:1431-1438, 1578`).

---

## Physique Skinning

### WorldForm — Skinned Vertex Transform

`smOBJ3D::WorldForm()` (`smObj3d.cpp:1849`):

When `Physique != NULL` (skinned mesh):

```cpp
// smObj3d.cpp:1858-1905
for (cnt = 0; cnt < nVertex; cnt++) {
    pV   = &Vertex[cnt];
    mMat = &Physique[cnt]->mWorld;   // bone's current world matrix

    // Position transform (fONE integer fixed-point)
    rx = pV->x * mMat->_11 + pV->y * mMat->_21 + pV->z * mMat->_31;
    ry = pV->x * mMat->_12 + pV->y * mMat->_22 + pV->z * mMat->_32;
    rz = pV->x * mMat->_13 + pV->y * mMat->_23 + pV->z * mMat->_33;

    smWorldVertex[cnt].x = (rx >> FLOATNS) + mMat->_41;
    smWorldVertex[cnt].z = (ry >> FLOATNS) + mMat->_42;   // NOTE: y/z axes swapped here
    smWorldVertex[cnt].y = (rz >> FLOATNS) + mMat->_43;

    // Normal transform: uses mWorld if OBJ_HEAD_TYPE_NEW_NORMAL is set, mLocal otherwise
    if (Head & OBJ_HEAD_TYPE_NEW_NORMAL)
        mMat = &Physique[cnt]->mWorld;
    else
        mMat = &Physique[cnt]->mLocal;

    rx = pV->nx * mMat->_11 + pV->ny * mMat->_21 + pV->nz * mMat->_31;
    ry = pV->nx * mMat->_12 + pV->ny * mMat->_22 + pV->nz * mMat->_32;
    rz = pV->nx * mMat->_13 + pV->ny * mMat->_23 + pV->nz * mMat->_33;

    smWorldVertex[cnt].nx = (rx >> FLOATNS) + mMat->_41;
    smWorldVertex[cnt].nz = (ry >> FLOATNS) + mMat->_42;
    smWorldVertex[cnt].ny = (rz >> FLOATNS) + mMat->_43;
}
```

**Axis swap:** The output writes `smWorldVertex[cnt].z = (ry >> FLOATNS) + mMat->_42` and
`smWorldVertex[cnt].y = (rz >> FLOATNS) + mMat->_43`, swapping the Y and Z components of the
world-space result. This swap is the same for both skinned and rigid paths. The engine's world
coordinate system places the Y axis vertically and Z horizontally (or vice versa depending on
viewpoint), and the swap reconciles the ASE exporter convention.

**Single-bone assignment only:** Each vertex is assigned to exactly one bone (`Physique[cnt]`
is a single pointer). The engine does not support weighted blending between multiple bones.
The `*PHYSIQUE_VERTEXASSIGNMENT_BLENDED_RIGIDTYPE` block is parsed to get the vertex index
(`pNum`) but only the first-listed bone (`x == 0` in `*PHYSIQUE_VERTEXASSIGNMENT_NODE`) is
used (`smRead3d.cpp:1460-1468`).

For rigid (non-skinned) meshes, `WorldForm` uses the single `mWorld` for all vertices:

```cpp
// smObj3d.cpp:1908-1953 (rigid path)
rx = pV->x * mWorld._11 + pV->y * mWorld._21 + pV->z * mWorld._31;
...
smWorldVertex[cnt].x = (rx >> FLOATNS) + mWorld._41;
```

### smWorldVertex — Shared Global Buffer

```cpp
// smObj3d.cpp:34
smVERTEX smWorldVertex[RENDER_VERTEX_MAX];   // RENDER_VERTEX_MAX = 20000 (smrend3d.h:45)
```

This is a single static global array shared by all objects rendered in one frame. `WorldForm()`
writes transformed vertices here; `BeginRender()` then submits them to the renderer.
`nVertex > RENDER_VERTEX_MAX` causes `BeginRender` to return FALSE (`smObj3d.cpp:1113`).

---

## Frustum Culling

### TestRotate / TestScreenView

`smOBJ3D::TestRotate(int x, int y, int z, POINT3D *LocalAngle, POINT3D *GlobalAngle)`
(`smObj3d.cpp:1065`):

1. Negates camera angles and creates fixed-point sin/cos table from `GetSin`/`GetCos`.
2. Creates a test vertex at `(x, y, z)` (camera-relative object origin, in integer world units).
3. Calls `GlobalRotate(Trig)` which applies Y-then-X-then-Z rotation in camera space,
   then calls `xform2d()` to project to 2D screen.
4. Tests depth: `(pz + Bound) > 0 && pz < ViewPointLen`.
5. Tests screen extents: `(x2d + bounds) > 0 && (x2d - bounds) < screen_width`, same for Y.

`bounds` is the screen-projected bounding radius: `(Bound * viewdistZ) / pz`.

The `smPAT3D::RenderD3D` path calls the free function `TestScreenView` (`smObj3d.cpp:268`)
which is an identical frustum test operating on a temporary `smPOINT3D` and `smVERTEX`.

**Consequence:** Culling is based on a bounding sphere that is the maximum of all child
objects' `Bound` values (`smPAT3D::AddObject`, `smobj3d.cpp:2300-2302`). All nodes in the
pattern are either all rendered or all culled together. If any individual node has unusual
extents (e.g., a weapon attachment at a large offset), the combined `Bound` may be very large,
making culling less effective.

---

## Geometry Submission to Renderer

### BeginRender

`smOBJ3D::BeginRender()` (`smObj3d.cpp:1109`):

```cpp
for (cnt = 0; cnt < nVertex; cnt++)
    smRender.AddObjectVertex(&smWorldVertex[cnt], Head);  // Head carries OBJ_HEAD_TYPE_NEW_NORMAL flag

for (cnt = 0; cnt < nFace; cnt++)
    smRender.AddObjectFace(&Face[cnt]);
```

This populates the `smRENDER3D` internal `RendVertex[]` and `RendFace[]` lists.

### ActionRenderD3D

`smOBJ3D::ActionRenderD3D()` (`smObj3d.cpp:2007`):

```cpp
smRender.Init();                         // reset internal face/vertex lists
BeginRender();                           // push vertices and faces
smRender.SetClipStates(ClipStates);      // set which clip planes are active
smRender.ClipRendFace();                 // clip triangles against active planes
smRender.GeomVertex2D(ColorEffect);      // project vertices to 2D + compute lighting
smRender.RenderD3D();                    // rasterize via D3D7 immediate mode
```

Default `ClipStates` for a freshly initialized node has all six planes active:
`SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM`
(`smObj3d.cpp:496`).

### Full Per-Object Render Path (RenderD3D)

`smOBJ3D::RenderD3D(POINT3D *camera, POINT3D *angle)` (`smObj3d.cpp:2021`):

1. Compute camera-relative offset: `x = (Posi.x - camera->x) >> FLOATNS`, etc.
2. Call `TestRotate` — returns FALSE if off-screen (culled).
3. Compute `CameraPosi`: either camera position (if `smObjFixPos != 0`) or camera-minus-object.
4. Call `WorldForm()` — transform all vertices to world space.
5. Call `smRender.SetCameraPosi(...)` — set camera position for the render pipeline.
6. Call `ActionRenderD3D()` — clip, project, rasterize.

`smObjFixPos` (`smObj3d.h:343`, set externally) controls whether the camera position is
absolute or relative to the object. When non-zero, the object is treated as fixed in world
space (used for scene objects anchored to a world location rather than carried with the character).

### Pattern-Level Render (smPAT3D::RenderD3D)

`smPAT3D::RenderD3D(POINT3D *camera, POINT3D *angle, SMotionStEndInfo *lpFrameInfo)`
(`smObj3d.cpp:2592`):

1. Compute pattern-level camera-relative offset.
2. Check for `smMaterialGroup->ReformTexture` — if any material uses procedural UV generation
   (scroll, world-projection), calls `obj3d[cnt]->ReformTexture(...)` for each object and
   material before rendering.
3. Call `TestScreenView` on the whole pattern using `Bound`.
4. If visible: call `SetFrame(Frame, lpFrameInfo)` to animate, then for each node:
   call `obj3d[cnt]->RenderD3D(camera, angle)`.

Degenerate case: `smPAT3D::RenderD3dOpening` (`smObj3d.cpp:2716`) skips the frustum test and
always renders (used for opening cinematic sequences).

---

## Binary Save and Load

### smPAT3D::SaveFile / LoadFile

`SaveFile` (`smObj3d.cpp:2856`):

1. Write `smDFILE_HEADER` (24-byte `"SMD Model data Ver 0.62"` magic + counts + file offsets).
2. Write `smDFILE_OBJINFO[nObj3d]` (node name + file offset per node).
3. Write `smMATERIAL_GROUP` data.
4. For each node: write `smOBJ3D` struct (header), then `Vertex`, `Face`, `TexLink`, `TmRot`,
   `TmPos`, `TmScale`, `TmPrevRot` arrays. If `Physique` is set, write bone name strings
   (32 bytes each) for each vertex.

`LoadFile` (`smObj3d.cpp:2937`):

1. Reads header, validates `szHeader` against `"SMD Model data Ver 0.62"`.
2. Optionally loads only one named node (`szNodeName` parameter).
3. Reads `smMATERIAL_GROUP` from the material file offset.
4. For each node: calls `smOBJ3D::LoadFile(hFile, BipPat)`. Immediately calls `LinkObject()`.
5. Sets `TmParent = BipPat` where `BipPat = smASE_GetPhysique()` (the previously-loaded skeleton).

### smOBJ3D::LoadFile — Pointer Fixup

`smOBJ3D::LoadFile` (`smObj3d.cpp:2146`):

1. Reads the smOBJ3D struct block into `this` (overwrites all member values).
2. Allocates new arrays and reads data.
3. Fixes up `TexLink[i].NextTex` pointers: the saved pointer values are addresses from when
   the file was originally written. The fixup computes the delta between the old base address
   and the new one:

```cpp
// smObj3d.cpp:2186-2199
SubTexLink = TexLink - lpOldTexLink;   // difference between new and old base
for (cnt = 0; cnt < nTexLink; cnt++) {
    if (TexLink[cnt].NextTex)
        TexLink[cnt].NextTex = TexLink + (TexLink[cnt].NextTex - lpOldTexLink);
}
for (cnt = 0; cnt < nFace; cnt++) {
    if (Face[cnt].lpTexLink)
        Face[cnt].lpTexLink = TexLink + (Face[cnt].lpTexLink - lpOldTexLink);
}
```

4. Resolves physique bone names: for each vertex, looks up the bone by name in `PatPhysique`:
   `Physique[cnt] = PatPhysique->GetObjectFromName(szBuff + cnt * 32)`.

---

## Bounding Volume Calculation

`smOBJ3D::AddVertex` (`smObj3d.cpp:531`):

```cpp
mx = x >> FLOATNS;
my = y >> FLOATNS;
mz = z >> FLOATNS;
bound = abs((mx * mx) + (my * my) + (mz * mz));
if (dBound < bound) dBound = bound;
// After last vertex:
Bound = (int)sqrt((long double)dBound);
```

`dBound` is the maximum squared distance from the origin in integer world units (after
dividing by fONE). `Bound` is its square root — the bounding sphere radius in integer world
units. This is used for frustum culling without scaling. Any vertex that is far from the
mesh's local origin inflates `Bound` even if that vertex is not visible from the front.

---

## Vertex Normal Generation: SetGNormals

`smOBJ3D::SetGNormals()` (`smObj3d.cpp:738`):

1. For each face, computes the face normal via cross product of two edge vectors.
2. Normalizes to magnitude `32767` (roughly fitting in a 16-bit range but stored as `int`).
3. Accumulates into each of the three vertices and counts contributions.
4. Averages normals by dividing by `VNormalCnt[i]`.
5. **Adds the vertex position to the normal** (as described in the smVERTEX section above).
6. Sets flag `OBJ_HEAD_TYPE_NEW_NORMAL` in `Head` to tell `WorldForm` to use the full `mWorld`
   matrix for normal transformation.

The final normal stored in `nx/ny/nz` is therefore `averaged_direction * 32767 + vertex_position`,
where `vertex_position` is in bind-pose fONE-scaled coordinates. This is unusual and means
the normal cannot be used as a pure direction vector without subtracting the vertex position.
The significance for lighting is that normals passed to the renderer carry both direction and
position information, which is only meaningful within the renderer's lighting equations.

---

## Material Sorting: SortMatrial

`smOBJ3D::SortMatrial()` (`smObj3d.cpp:816`):

A simple O(n²) insertion sort that reorders `Face[]` by `v[3]` (material index) ascending.
This groups faces by material so the renderer can issue consecutive draw calls with the same
material state without changing state per-face. No corresponding reordering of `TexLink[]`
is needed because each `smFACE::lpTexLink` is a pointer into the `TexLink` pool.

---

## Vertex Deduplication: SortVertex

`smOBJ3D::SortVertex()` (`smObj3d.cpp:836`):

Two passes:
1. Find and merge duplicate vertices (same integer x, y, z). Updates all face index references
   to point to the surviving vertex. Shifts `Physique[]` array alongside `Vertex[]`.
2. Remove unreferenced vertices (no face uses this index). Same update and shift.

This is called from `smASE_Read` after each `*GEOMOBJECT` is parsed (`smRead3d.cpp:1879`).
It is not called for bone objects or merged skeletons.

---

## Surprising Behaviors and Artifacts

**Y/Z axis swap in WorldForm:** `smWorldVertex[cnt].z = (ry >> FLOATNS) + mMat->_42` and
`smWorldVertex[cnt].y = (rz >> FLOATNS) + mMat->_43`. The matrix row 2 (`_12/_22/_32/_42`)
feeds the output Z channel, and row 3 (`_13/_23/_33/_43`) feeds Y. This is applied consistently
in both the skinned and rigid paths, and corresponds to a coordinate system where the scene
Y-up convention is handled by this swap at the world-form stage.

**Normal = direction + position:** After `SetGNormals`, vertex normals are not pure unit
direction vectors. Code that reads `smWorldVertex[cnt].nx/ny/nz` and interprets them as
directions without accounting for the embedded position offset will produce wrong results for
directional lighting or environment mapping. The renderer's lighting code in `smRend3d.cpp`
is aware of this convention.

**Single-weight skinning only:** The physique system assigns each vertex to exactly one bone.
Vertices near joint boundaries (shoulders, knees) will exhibit "candy-wrapper" twisting since
no blending occurs. This is a fundamental limitation of the engine's physique implementation.

**Degenerate SLERP quaternion flip:** The bug in `D3DMath_QuaternionSlerp` (`smmatrix.cpp:296`)
means the quaternion is not correctly flipped when `fCosTheta < 0`. Animations with keyframe
pairs that require hemisphere flipping will interpolate through the "long way around," causing
sudden rotation artifacts. This is most visible in fast rotations of limbs.

**Animation segment table limitation:** `OBJ_FRAME_SEARCH_MAX = 32` segments maximum per node.
If `smASE_MergeBone` is called with more than 32 animation files the segment tables overflow
silently (array bounds are not checked in the merge loop at `smRead3d.cpp:2190`).

**Motion clamping via SMotionStEndInfo:** The `lpFrameInfo` parameter allows callers to specify
`StartFrame`/`EndFrame` tick bounds for looping. Inside `GetRotFrame`, if the next keyframe's
tick exceeds `lpFrameInfo->EndFrame`, the current accumulated rotation matrix is returned and
no interpolation is performed (smObj3d.cpp:1169-1173). This means the animation freezes at the
last valid keyframe rather than clamping or looping. The position and scale tracks do not
implement this clamping (only rotation does).

---

## Cross-References

- Binary file layout and struct sizes: [smd-smb-format.md](smd-smb-format.md)
- How geometry is clipped, projected, lit, and rasterized after `BeginRender()`:
  [software-render-pipeline.md](software-render-pipeline.md)
- Fixed-point constants, matrix types, quaternion math in detail:
  [math-matrix-fixedpoint.md](math-matrix-fixedpoint.md)
- How model files are indexed and referenced by the game:
  [../data/inx-and-model-index-format.md](../data/inx-and-model-index-format.md)
