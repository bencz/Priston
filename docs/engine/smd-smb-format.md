# SMD / SMB Binary File Format

## Purpose

The `.smd` and `.smb` files are the **primary binary asset format** for the Priston Tale smLib3d
engine, storing all 3D geometry, materials, UV coordinates, animation keyframes, and level
geometry. They are raw C++ class dumps written by a 32-bit Visual C++ (debug) build; every
pointer field is serialized as a 4-byte value representing its original runtime address and must
be fixed up on load. A single `szHeader` string at byte 0 distinguishes two distinct layouts:

| Magic (bytes 0-23) | File type | Used for |
|---|---|---|
| `SMD Model data Ver 0.62` | **Model** (`.smd` / `.smb`) | Characters, monsters, objects, prop animations, bone skeletons |
| `SMD Stage data Ver 0.72` | **Stage** (`.smd`) | Field maps — fused geometry, materials, point lights |

The `.smb` extension is **not** a separate format; it is a Model-format file whose objects are
Bip skeleton nodes (names start with `Bip`). It is loaded alongside a skinned `.smd` to provide
bone transforms for physique-weighted mesh deformation.

---

## Key Files

| Path | Role |
|---|---|
| `src/smtoase/smd_format.h` | **Authoritative struct definitions** with `static_assert` validating every size against real files. Use as ground truth. |
| `src/smtoase/smtoase.cpp` | SMD/SMB → ASE converter; most file-parsing logic lives here. |
| `src/smtoase/README.md` | Usage, limitations, and format overview of the converter. |
| `smrender/README.md` | Viewer built on smLib3d; documents DirectX8 / x86 requirements. |
| `src/shared/smLib3d/smType.h` | Runtime types: `smVERTEX`, `smFACE`, `smTEXLINK`, `smMATRIX`, `smFMATRIX`, `smTM_ROT/POS/SCALE`, `smMATERIAL`, etc. |
| `src/shared/smLib3d/smObj3d.h` | `smOBJ3D` (per-mesh node) and `smPAT3D` (container) class declarations. |
| `src/shared/smLib3d/smObj3d.cpp` | `smOBJ3D::SaveFile` / `LoadFile`, `smPAT3D::SaveFile` / `LoadFile`, `smOBJ3D::WorldForm` (skinning), `smPAT3D::LinkObject` (hierarchy). |
| `src/shared/smLib3d/smStage3d.h` | `smSTAGE3D` class declaration (map/field). |
| `src/shared/smLib3d/smStage3d.cpp` | `smSTAGE3D::SaveFile` / `LoadFile`; magic `"SMD Stage data Ver 0.72"`. |
| `src/shared/smLib3d/smTexture.h` | `smMATERIAL`, `smMATERIAL_GROUP`, `smTEXTUREHANDLE` declarations. |
| `src/shared/smLib3d/smTexture.cpp` | `smMATERIAL_GROUP::GetSaveSize`, `SaveFile`, `LoadFile` — full string-table I/O. |
| `src/shared/smLib3d/smRead3d.cpp` | ASE loader (`smASE_Read`, `smASE_ReadBone`, `smSTAGE3D_ReadASE`); material script parsing. |
| `src/shared/smLib3d/smmatrix.cpp` | `D3DMath_QuaternionSlerp`, `smFMatrixFromQuaternion`, matrix utilities. |

---

## Fixed-Point Conventions

All spatial values in the binary files use integer fixed-point with `fONE = 256` (i.e. 8
fractional bits, `FLOATNS = 8`). A stored value of `256` represents `1.0` world unit.

```
// src/shared/smLib3d/smType.h:21-23
#define fONE    256
#define FLOATNS 8
```

Conversion: `float_value = stored_int / 256.0`

Matrices (`smMATRIX`) use the same fixed-point scale, so each element is `int32_t` where
`256 == 1.0`. `smFMATRIX` stores the same layout as 32-bit floats and is used for
animation result matrices (`TmResult`, `TmPrevRot`). Rotation animation quaternion fields
(`smTM_ROT::x/y/z/w`) are raw `float`.

Scale keyframes (`smTM_SCALE::x/y/z`) are integer fixed-point `* 256`.

Position keyframes (`smTM_POS::x/y/z`) are raw `float` (world units, not fixed-point).

---

## Model Format (`SMD Model data Ver 0.62`)

### Top-Level Binary Layout

```
[smDFILE_HEADER]                  556 bytes
[smDFILE_OBJINFO * ObjCounter]    40 bytes each — offset table
[smMATERIAL_GROUP]                88 bytes (if MatCounter > 0)
    [smMATERIAL * MaterialCount]  320 bytes each
    [string table per material]   variable (only for InUse != 0 entries)
[smOBJ3D blob * ObjCounter]       variable; each addressed by ObjFilePoint
```

The header is read at offset 0. The `ObjInfo` table immediately follows it.
`MatFilePoint` in the header records the byte offset of the material group (immediately after
the ObjInfo table). Object blobs follow the material group and are read **sequentially** in
the "load all" path; `SetFilePointer` to `FileObjInfo[i].ObjFilePoint` is used **only** in
the "load single named node" path (`szNodeName` non-null).

**Source**: `src/shared/smLib3d/smObj3d.cpp:2937-3011` (`smPAT3D::LoadFile`),
`src/shared/smLib3d/smObj3d.cpp:2856-2934` (`smPAT3D::SaveFile`).

### `smDFILE_HEADER` / `F_DFILE_HEADER` — 556 bytes

| Offset | Type | Field | Meaning |
|---|---|---|---|
| 0 | `char[24]` | `szHeader` | Magic: `"SMD Model data Ver 0.62"` (null-padded to 24). Validated by exact strcmp. |
| 24 | `int32_t` | `ObjCounter` | Number of mesh/bone objects in this file. |
| 28 | `int32_t` | `MatCounter` | Number of materials (0 = no material block). |
| 32 | `int32_t` | `MatFilePoint` | Byte offset of `smMATERIAL_GROUP` within the file. For models this is `sizeof(smDFILE_HEADER) + sizeof(smDFILE_OBJINFO) * ObjCounter`. **Note**: stage files set this incorrectly (see Gotcha #3). |
| 36 | `int32_t` | `First_ObjInfoPoint` | Byte offset of the first object blob. Informational; the "load all" path reads sequentially. |
| 40 | `int32_t` | `TmFrameCounter` | Number of valid entries in the `TmFrame` array. |
| 44 | `smFRAME_POS[32]` | `TmFrame` | Frame-search acceleration table (512 bytes) — maps frame ranges to positions in animation arrays. |

`static_assert(sizeof(F_DFILE_HEADER) == 556)` — `src/smtoase/smd_format.h:292`.

### `smDFILE_OBJINFO` / `F_DFILE_OBJINFO` — 40 bytes

Follows immediately after `smDFILE_HEADER`.

| Offset | Type | Field | Meaning |
|---|---|---|---|
| 0 | `char[32]` | `szNodeName` | Name of this object node. |
| 32 | `int32_t` | `Length` | Byte size of the object blob (informational). |
| 36 | `int32_t` | `ObjFilePoint` | Absolute byte offset of the `smOBJ3D` struct within the file. Used for random-access single-node loads only. |

`static_assert(sizeof(F_DFILE_OBJINFO) == 40)` — `src/smtoase/smd_format.h:293`.

### `smFRAME_POS` — 16 bytes

Used in both `smDFILE_HEADER` and inside each `smOBJ3D` to build per-channel
(rotation / position / scale) acceleration tables for frame binary-search.

| Field | Type | Meaning |
|---|---|---|
| `StartFrame` | `int32_t` | First keyframe index covered by this search-slot. |
| `EndFrame` | `int32_t` | Last keyframe index covered (inclusive). |
| `PosNum` | `int32_t` | Array index into `TmRot[]` / `TmPos[]` / `TmScale[]` for `StartFrame`. |
| `PosCnt` | `int32_t` | Number of keyframes from `PosNum` to end of this slot. |

Up to 32 of these structs are stored per channel (`OBJ_FRAME_SEARCH_MAX = 32`,
`src/shared/smLib3d/smObj3d.h`).

---

### Material Block

#### `smMATERIAL_GROUP` / `F_MATERIAL_GROUP` — 88 bytes

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `Head` | `uint32_t` | Object sanity marker (value not externally checked). |
| 4 | `smMaterial` | `uint32_t` (ptr) | Runtime pointer, ignored on load. |
| 8 | `MaterialCount` | `uint32_t` | Number of `smMATERIAL` records that follow. |
| 12 | `ReformTexture` | `int32_t` | Flag: any material uses UV projection? |
| 16 | `MaxMaterial` | `int32_t` | Maximum capacity (runtime only). |
| 20 | `LastSearchMaterial` | `int32_t` | Cache for last-searched material index (runtime). |
| 24 | `szLastSearchName[64]` | `char[64]` | Cache for last-searched name (runtime). |

`static_assert(sizeof(F_MATERIAL_GROUP) == 88)` — `src/smtoase/smd_format.h:294`.

`GetSaveSize()` includes `sizeof(smMATERIAL_GROUP)` + per-material `sizeof(smMATERIAL)` + per
`InUse` material: `sizeof(int)` (the `strLen` prefix) + sum of all filename string lengths
(null-terminators included) for both diffuse/opacity pairs and anim texture pairs.
**Source**: `src/shared/smLib3d/smTexture.cpp` (`smMATERIAL_GROUP::GetSaveSize`).

#### `smMATERIAL` / `F_MATERIAL` — 320 bytes

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `InUse` | `uint32_t` | 0 = slot unused; non-zero = number of faces using this material. If 0, no string table entry is written/read. |
| 4 | `TextureCounter` | `uint32_t` | Number of diffuse+opacity texture pairs (up to 8). |
| 8 | `smTexture[8]` | `uint32_t[8]` | Runtime `smTEXTUREHANDLE*` pointers, ignored on load. |
| 40 | `TextureStageState[8]` | `uint32_t[8]` | D3D texture stage state per slot (blend op, maps to `D3DTOP_*`). |
| 72 | `TextureFormState[8]` | `uint32_t[8]` | UV projection mode per slot (`smTEXSTATE_FS_*` enum). |
| 104 | `ReformTexture` | `int32_t` | Non-zero if this material needs UV recalculation each frame. |
| 108 | `MapOpacity` | `int32_t` | Non-zero if an opacity (alpha) map is present. |
| 112 | `TextureType` | `uint32_t` | `SMTEX_TYPE_MULTIMIX` (0) or `SMTEX_TYPE_ANIMATION` (1). |
| 116 | `BlendType` | `uint32_t` | Blend mode: 0=none, 1=alpha, 2=color, 3=shadow, 4=lamp, 5=addcolor, 6=invshadow. |
| 120 | `Shade` | `uint32_t` | Shading model (0=flat, 1=Gouraud). |
| 124 | `TwoSide` | `uint32_t` | Non-zero = render both faces. |
| 128 | `SerialNum` | `uint32_t` | Unique serial for material identification. |
| 132 | `Diffuse` | `F_FCOLOR` (12 bytes) | Diffuse RGB as floats. |
| 144 | `Transparency` | `float` | Transparency (0.0=opaque, 1.0=fully transparent). |
| 148 | `SelfIllum` | `float` | Self-illumination factor. |
| 152 | `TextureSwap` | `int32_t` | Texture swap mode. |
| 156 | `MatFrame` | `int32_t` | Animation frame counter for animated textures. |
| 160 | `TextureClip` | `int32_t` | Non-zero = enable texture clipping. |
| 164 | `UseState` | `int32_t` | Usage flags (purpose-specific state). |
| 168 | `MeshState` | `int32_t` | Mesh-specific state flags (e.g. `SMMAT_STAT_CHECK_FACE = 0x01`). |
| 172 | `WindMeshBottom` | `int32_t` | Bottom reference height for wind-animation meshes. |
| 176 | `smAnimTexture[32]` | `uint32_t[32]` | Runtime animation texture pointers (128 bytes), ignored. |
| 304 | `AnimTexCounter` | `uint32_t` | Number of animation frames. |
| 308 | `FrameMask` | `uint32_t` | Bitmask applied to frame counter. |
| 312 | `Shift_FrameSpeed` | `uint32_t` | Right-shift applied to frame counter for animation speed. |
| 316 | `AnimationFrame` | `uint32_t` | Current frame index or `SMTEX_AUTOANIMATION (0x100)` for auto. |

`static_assert(sizeof(F_MATERIAL) == 320)` — `src/smtoase/smd_format.h:295`.

#### Material String Table (variable length)

For each material where `InUse != 0`, immediately following the `smMATERIAL` struct is:

```
[int32_t strLen]              total byte length of the concatenated null-terminated strings below
[char* TextureCounter * 2]    TextureCounter pairs: szBitmap\0 + szOpacity\0
[char* AnimTexCounter * 2]    AnimTexCounter pairs: szAnimBitmap\0 + szAnimAlpha\0
```

Each string is a null-terminated path (typically just a filename). On load, the bitmap name is
passed to `smTexture.Add()` to create/lookup a `smTEXTUREHANDLE`.

`GetSaveSize()` counts the `sizeof(int)` prefix plus every `lstrlen(Name)+1` and
`lstrlen(NameA)+1` for each texture and anim-texture slot.
`SaveFile()` writes the total byte count as `int` then writes all strings sequentially.
`LoadFile()` reads `strLen` bytes into a 4096-byte local buffer then parses them with pointer
arithmetic.

**Source**: `src/shared/smLib3d/smTexture.cpp` (`smMATERIAL_GROUP::GetSaveSize`, `SaveFile`,
`LoadFile`); also `src/smtoase/smtoase.cpp:185-237` (`parseMaterialGroup`).

---

### Object Blob Layout (per `smOBJ3D`)

Each object blob is written/read sequentially. In the "load all" path the file position after
the material block is used directly. In the "load single node" path, `SetFilePointer` seeks to
`FileObjInfo[i].ObjFilePoint` before reading (`src/shared/smLib3d/smObj3d.cpp:2984`).

The data is written in this order:

```
[smOBJ3D struct]               2236 bytes  (the class itself, without vtable)
[smVERTEX * nVertex]           24 bytes each
[smFACE   * nFace]             36 bytes each
[smTEXLINK * nTexLink]         32 bytes each
[smTM_ROT  * TmRotCnt]         20 bytes each
[smTM_POS  * TmPosCnt]         16 bytes each
[smTM_SCALE * TmScaleCnt]      16 bytes each
[smMATRIX  * TmRotCnt]         64 bytes each  (TmPrevRot — saved as smMATRIX, loaded as smFMATRIX)
[char[32]  * nVertex]          only present if Physique != 0 — bone name per vertex
```

**Source**: `src/shared/smLib3d/smObj3d.cpp:2089-2107` (`GetSaveSize`),
`src/shared/smLib3d/smObj3d.cpp:2110-2143` (`SaveFile`),
`src/shared/smLib3d/smObj3d.cpp:2146-2217` (`LoadFile`).

#### `smOBJ3D` / `F_OBJ3D` — 2236 bytes

> **Note**: This is a C++ class **without a virtual function table** at the start. The `Head`
> field is the first member and occupies offset 0.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `Head` | `uint32_t` | Object magic = `0x41424344` (`'ABCD'`). Bit 31 (`0x80000000`) set = new-normal mode (normals transformed by `mWorld`; clear = normals by `mLocal`). |
| 4 | `Vertex` | `uint32_t` (ptr) | Original runtime base address of `Vertex[]`. |
| 8 | `Face` | `uint32_t` (ptr) | Original runtime base of `Face[]`. |
| 12 | `TexLink` | `uint32_t` (ptr) | Original runtime base of `TexLink[]`. **Critical for pointer fixup** — stored offsets in `Face[].lpTexLink` and `TexLink[].NextTex` are deltas from this. |
| 16 | `Physique` | `uint32_t` (ptr) | Non-zero = mesh has per-vertex bone bindings; the bone-name table is appended after the keyframe arrays. |
| 20 | `ZeroVertex` | `F_VERTEX` (24 bytes) | Center-of-mass vertex used for bounding sphere center. |
| 44 | `maxZ` | `int32_t` | Bounding box max Z (fixed-point * 256). |
| 48 | `minZ` | `int32_t` | Bounding box min Z. |
| 52 | `maxY` | `int32_t` | Bounding box max Y. |
| 56 | `minY` | `int32_t` | Bounding box min Y. |
| 60 | `maxX` | `int32_t` | Bounding box max X. |
| 64 | `minX` | `int32_t` | Bounding box min X. |
| 68 | `dBound` | `int32_t` | Bounding sphere radius squared. |
| 72 | `Bound` | `int32_t` | Bounding sphere radius. |
| 76 | `MaxVertex` | `int32_t` | Allocated array capacity for `Vertex[]`. |
| 80 | `MaxFace` | `int32_t` | Allocated array capacity for `Face[]`. |
| 84 | `nVertex` | `int32_t` | Actual vertex count. |
| 88 | `nFace` | `int32_t` | Actual face count. |
| 92 | `nTexLink` | `int32_t` | Actual TexLink count. |
| 96 | `ColorEffect` | `int32_t` | Per-object color effect flag. |
| 100 | `ClipStates` | `uint32_t` | Clip mask for viewport culling (`SMCLIP_*` bits from `smType.h`). |
| 104 | `Posi` | `POINT3D` (12 bytes) | Object world position (fixed-point). |
| 116 | `CameraPosi` | `POINT3D` (12 bytes) | Camera-relative position (set at runtime). |
| 128 | `Angle` | `POINT3D` (12 bytes) | Object rotation angles. |
| 140 | `Trig[8]` | `int32_t[8]` | Cached trigonometric values. |
| 172 | `NodeName[32]` | `char[32]` | Node name (matches `smDFILE_OBJINFO.szNodeName`). Bone nodes start with `Bip`. |
| 204 | `NodeParent[32]` | `char[32]` | Parent node name (empty = root). Used by `LinkObject()` to build hierarchy. |
| 236 | `pParent` | `uint32_t` (ptr) | Runtime pointer to parent `smOBJ3D`, ignored on load; rebuilt by `LinkObject()`. |
| 240 | `Tm` | `F_MATRIX` (64 bytes) | Bind-pose (static) transformation matrix, fixed-point * 256, row-major. Translation in row 4 (`_41/_42/_43`). |
| 304 | `TmInvert` | `F_MATRIX` (64 bytes) | Inverse of `Tm`, for transforming from world to object space. |
| 368 | `TmResult` | `F_FMATRIX` (64 bytes) | **Animated result matrix** — float, updated each frame by `TmAnimation()`. |
| 432 | `TmRotate` | `F_MATRIX` (64 bytes) | Base rotation-only matrix (no translation). Used when keyframe is out of range. |
| 496 | `mWorld` | `F_MATRIX` (64 bytes) | Combined world transform (set by `TmAnimation()`). |
| 560 | `mLocal` | `F_MATRIX` (64 bytes) | Local transform for normal transformation when `OBJ_HEAD_TYPE_NEW_NORMAL` is clear. |
| 624 | `lFrame` | `int32_t` | Last animated frame number (used for caching). |
| 628 | `qx,qy,qz,qw` | `float[4]` | Base rotation quaternion (16 bytes). |
| 644 | `sx,sy,sz` | `int32_t[3]` | Base scale (fixed-point * 256). |
| 656 | `px,py,pz` | `int32_t[3]` | Base translation (fixed-point * 256). Used as fallback when no position keyframes. |
| 668 | `TmRot` | `uint32_t` (ptr) | Runtime pointer to `smTM_ROT[]`; count in `TmRotCnt`. |
| 672 | `TmPos` | `uint32_t` (ptr) | Runtime pointer to `smTM_POS[]`; count in `TmPosCnt`. |
| 676 | `TmScale` | `uint32_t` (ptr) | Runtime pointer to `smTM_SCALE[]`; count in `TmScaleCnt`. |
| 680 | `TmPrevRot` | `uint32_t` (ptr) | Runtime pointer to `smFMATRIX[]`; one per `TmRotCnt`. Stores **pre-computed cumulative rotation matrices** for SLERP interpolation (see Animation section). Saved as `sizeof(smMATRIX) * TmRotCnt`, loaded as `sizeof(smFMATRIX) * TmRotCnt` — both are 64 bytes each. |
| 684 | `TmRotCnt` | `int32_t` | Number of rotation keyframes. |
| 688 | `TmPosCnt` | `int32_t` | Number of position keyframes. |
| 692 | `TmScaleCnt` | `int32_t` | Number of scale keyframes. |
| 696 | `TmRotFrame[32]` | `F_FRAME_POS[32]` (512 bytes) | Frame-range search table for rotation. |
| 1208 | `TmPosFrame[32]` | `F_FRAME_POS[32]` (512 bytes) | Frame-range search table for position. |
| 1720 | `TmScaleFrame[32]` | `F_FRAME_POS[32]` (512 bytes) | Frame-range search table for scale. |
| 2232 | `TmFrameCnt` | `int32_t` | Total number of distinct frames across all channels. |

`static_assert(sizeof(F_OBJ3D) == 2236)` — `src/smtoase/smd_format.h:296`.

---

### Vertex — `smVERTEX` / `F_VERTEX` — 24 bytes

| Field | Type | Meaning |
|---|---|---|
| `x, y, z` | `int32_t[3]` | Position in **object space** (fixed-point * 256). |
| `nx, ny, nz` | `int32_t[3]` | Normal vector components. Used for lighting calculations in `WorldForm()`. |

Normal transformation in `WorldForm()` (`src/shared/smLib3d/smObj3d.cpp:1882-1902`):
- If `Head & OBJ_HEAD_TYPE_NEW_NORMAL`: transform normal by `mWorld` (same matrix as position).
- Otherwise: transform normal by `mLocal` (rotation-only, no translation component).

`static_assert(sizeof(F_VERTEX) == 24)`.

---

### Face — `smFACE` / `F_FACE` — 36 bytes

| Field | Type | Meaning |
|---|---|---|
| `v[0]` | `uint16_t` | Vertex index A. |
| `v[1]` | `uint16_t` | Vertex index B. |
| `v[2]` | `uint16_t` | Vertex index C. |
| `v[3]` | `uint16_t` | Material index (which `smMATERIAL` slot this face uses). |
| `t[3]` | `F_FTPOINT[3]` (24 bytes) | **Dead UV fields** — 3 `(float u, float v)` pairs. Present in the struct but the runtime engine ignores them; all UV data comes from the `TexLink` chain. These appear to be vestiges of an earlier pre-TexLink format. |
| `lpTexLink` | `uint32_t` (ptr) | Pointer to `smTEXLINK` entry. Stored as the **original runtime address**; on load it is fixed up to `TexLink + (stored - lpOldTexLink)`. Value 0 = no texture. |

`static_assert(sizeof(F_FACE) == 36)`.

---

### UV / Texture Link — `smTEXLINK` / `F_TEXLINK` — 32 bytes

| Field | Type | Meaning |
|---|---|---|
| `u[3]` | `float[3]` | U coordinate for each vertex of the face (A, B, C). |
| `v[3]` | `float[3]` | V coordinate. Convention differs by file type (see Coordinate System section). |
| `hTexture` | `uint32_t` (ptr) | Runtime texture handle pointer, ignored on load. Actual texture comes from the `smMATERIAL`. |
| `NextTex` | `uint32_t` (ptr) | Pointer to the next `smTEXLINK` for multi-texture layers. NULL = single texture. Pointer fixup is identical to `lpTexLink` in `smFACE`. |

`static_assert(sizeof(F_TEXLINK) == 32)`.

---

### Matrices — `smMATRIX` / `F_MATRIX` and `smFMATRIX` / `F_FMATRIX` — 64 bytes each

Both types are 4x4 matrices stored in **row-major** order (`m[0..15]` = `_11, _12, _13, _14,
_21, ...`). The engine multiplies as `v' = v * M` (row vectors on the left).

- `smMATRIX`: elements are `int32_t`, fixed-point * 256. Used for `Tm`, `TmInvert`, `TmRotate`, `mWorld`, `mLocal`.
- `smFMATRIX`: elements are `float`. Used for `TmResult` (animated) and `TmPrevRot` (SLERP cache).

Translation is in row 4: `_41 = tx`, `_42 = ty`, `_43 = tz`, `_44 = 1*256` (or `1.0f`).

`smPAT3D::SetFixPosi()` accesses `obj3d[0]->Tm._41/_42/_43` for the world-position pivot —
note `_41 = x`, `_42 = z_engine`, `_43 = y_engine` (engine Y and Z axes are swapped relative
to typical conventions). See `src/shared/smLib3d/smObj3d.cpp:2433-2435`.

`static_assert(sizeof(F_MATRIX) == 64)` and `static_assert(sizeof(F_FMATRIX) == 64)`.

---

### Animation Keyframes

#### Rotation — `smTM_ROT` / `F_TM_ROT` — 20 bytes

| Field | Type | Meaning |
|---|---|---|
| `frame` | `int32_t` | Keyframe tick. Engine uses 160 ticks/frame (3ds Max ASE standard). |
| `x, y, z, w` | `float[4]` | **Differential quaternion** `(x, y, z, w)`. This is NOT the absolute rotation at this keyframe — it is the rotation delta from the previous keyframe. The pre-multiplied matrix up to this keyframe is stored in `TmPrevRot[i]`. |

`static_assert(sizeof(F_TM_ROT) == 20)`.

#### Position — `smTM_POS` / `F_TM_POS` — 16 bytes

| Field | Type | Meaning |
|---|---|---|
| `frame` | `int32_t` | Keyframe tick. |
| `x, y, z` | `float[3]` | World-space position in ASE units (not fixed-point). |

`static_assert(sizeof(F_TM_POS) == 16)`.

#### Scale — `smTM_SCALE` / `F_TM_SCALE` — 16 bytes

| Field | Type | Meaning |
|---|---|---|
| `frame` | `int32_t` | Keyframe tick. |
| `x, y, z` | `int32_t[3]` | Scale factors, fixed-point * 256 (i.e. `256` = uniform scale 1.0). |

`static_assert(sizeof(F_TM_SCALE) == 16)`.

---

### Physique (Skinning) — Bone-Name Table

When `Physique != 0` in an `smOBJ3D`, immediately after the `TmPrevRot` array the file
contains `nVertex` null-padded 32-byte bone names:

```
char[32] * nVertex   // bone NodeName for each vertex (e.g. "Bip01 L Thigh")
```

On load, for each vertex, `PatPhysique->GetObjectFromName(szBuff + v*32)` resolves the name
to an `smOBJ3D*` pointer from the bone model. The `Physique[]` pointer array is then allocated
as `smOBJ3D*[nVertex]`. Skinning is **rigid** (each vertex belongs to exactly one bone,
implicit weight 1.0). No blend weights are stored.

During rendering, `smOBJ3D::WorldForm()` uses `Physique[cnt]->mWorld` for vertex position and
either `mWorld` or `mLocal` (from the bone) for normals, depending on `OBJ_HEAD_TYPE_NEW_NORMAL`.

The output world vertex position in `WorldForm` is:
```cpp
smWorldVertex[cnt].x = (rx>>FLOATNS) + mMat->_41;
smWorldVertex[cnt].z = (ry>>FLOATNS) + mMat->_42;  // note y/z swap in world vertex layout
smWorldVertex[cnt].y = (rz>>FLOATNS) + mMat->_43;
```

**Source**: `src/shared/smLib3d/smObj3d.cpp:2134-2214` (save/load of physique data, pointer fixup,
and `GetObjectFromName` resolution), `src/shared/smLib3d/smObj3d.cpp:1857-1905` (`WorldForm`).

---

## Skeleton File (`.smb`)

A `.smb` file is **identical to a Model SMD** (same header magic `"SMD Model data Ver 0.62"`,
same format). Its objects are the skeleton bones — each `smOBJ3D` has a `NodeName` starting
with `Bip` (e.g. `Bip01`, `Bip01 Spine`, `Bip01 L Thigh`). The bones have no geometry
(`nVertex = 0`, `nFace = 0`) but carry full TM animation keyframe tracks.

Usage:

1. `smASE_ReadBone(file)` or `smPAT3D::LoadFile(smbPath)` loads the skeleton as a `smPAT3D`.
2. `smASE_SetPhysique(pat3d)` stores it globally so subsequent `smPAT3D::LoadFile` calls
   (`smASE_GetPhysique()` return value at `src/shared/smLib3d/smObj3d.cpp:2951`) resolve physique
   vertex-to-bone bindings against this skeleton.
3. `smPAT3D::LinkParentObject(bonePat)` links the mesh's `TmParent` to the bone pattern so
   animation updates propagate: `smPAT3D::SetFrame` checks `TmParent != NULL` and calls
   `TmParent->TmAnimation(frame, ...)` first, then uses `Physique[v]->mWorld`.

**Source**: `src/shared/smLib3d/smRead3d.h:21-31`, `src/shared/smLib3d/smObj3d.cpp:2937-3011`.

---

## Stage Format (`SMD Stage data Ver 0.72`)

### Top-Level Binary Layout

```
[smDFILE_HEADER]                  556 bytes
[smSTAGE3D struct]                262260 bytes  (full class dump, no vtable)
[smMATERIAL_GROUP + string table] (if MatCounter > 0)
[smSTAGE_VERTEX * nVertex]        28 bytes each
[smSTAGE_FACE   * nFace]          28 bytes each
[smTEXLINK      * nTexLink]       32 bytes each
[smLIGHT3D      * nLight]         28 bytes each (if nLight > 0)
[area data]                       variable (grid of face lists per 64x64 zone cell)
```

**Key difference from Model**: there is no ObjInfo table; the class struct is written directly
after the header. The material block comes after `smSTAGE3D` at byte offset
`sizeof(smDFILE_HEADER) + sizeof(smSTAGE3D)` = 556 + 262260 = 262816 — the loader reads
sequentially (it does NOT use `MatFilePoint`, which is set to a wrong value in `SaveFile`).
`nVertex`, `nFace`, `nTexLink`, and `nLight` are read from the `smSTAGE3D` struct itself.

**Source**: `src/shared/smLib3d/smStage3d.cpp:2291-2358` (`SaveFile`),
`src/shared/smLib3d/smStage3d.cpp:2362-2477` (`LoadFile`).
Magic string: `static char *szSMDFileHeader = "SMD Stage data Ver 0.72"` at
`src/shared/smLib3d/smStage3d.cpp:2288`.

### `smSTAGE3D` / `F_STAGE3D` — 262260 bytes

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `Head` | `uint32_t` | Set to `FALSE` (0) when saving. Overwritten after load by re-init. |
| 4 | `StageArea[256][256]` | `uint32_t[256][256]` | 262144-byte pointer grid — one `WORD*` per 64x64-unit zone cell. Values are original runtime pointers, invalid on load; area data re-populates them. |
| 262148 | `AreaList` | `uint32_t` (ptr) | Runtime pointer, ignored. |
| 262152 | `AreaListCnt` | `int32_t` | Count of populated area cells. |
| 262156 | `MemMode` | `int32_t` | Memory allocation mode. |
| 262160 | `SumCount` | `uint32_t` | Visibility check counter. |
| 262164 | `CalcSumCount` | `int32_t` | Frame sum counter for deferred updates. |
| 262168 | `Vertex` | `uint32_t` (ptr) | Original base address of `smSTAGE_VERTEX[]` — used as `lpOldTexLink` base for pointer fixup. |
| 262172 | `Face` | `uint32_t` (ptr) | Original base of `smSTAGE_FACE[]`. |
| 262176 | `TexLink` | `uint32_t` (ptr) | **Original base of `smTEXLINK[]`** — essential for pointer fixup of `lpTexLink` in faces. |
| 262180 | `smLight` | `uint32_t` (ptr) | Original base of `smLIGHT3D[]`. |
| 262184 | `smMaterialGroup` | `uint32_t` (ptr) | Ignored on load. |
| 262188 | `StageObject` | `uint32_t` (ptr) | Ignored on load; `LoadFile` allocates `new smSTAGE_OBJECT` at runtime. |
| 262192 | `smMaterial` | `uint32_t` (ptr) | Ignored on load; set to `smMaterialGroup->smMaterial` after load. |
| 262196 | `nVertex` | `int32_t` | Vertex count — **determines array sizes read from file**. |
| 262200 | `nFace` | `int32_t` | Face count. |
| 262204 | `nTexLink` | `int32_t` | TexLink count. |
| 262208 | `nLight` | `int32_t` | Light count. |
| 262212 | `nVertColor` | `int32_t` | Number of per-vertex colour inputs. |
| 262216 | `Contrast` | `int32_t` | Global lighting contrast (default 300, `src/shared/smLib3d/smType.h:40`). |
| 262220 | `Bright` | `int32_t` | Global lighting brightness (default 160, `src/shared/smLib3d/smType.h:41`). |
| 262224 | `VectLight` | `POINT3D` (12 bytes) | Directional light vector for vertex shading. |
| 262236 | `lpwAreaBuff` | `uint32_t` (ptr) | Runtime area buffer. Reallocated on load to `new WORD[wAreaSize]`. |
| 262240 | `wAreaSize` | `int32_t` | Total number of `WORD` elements in the area buffer. |
| 262244 | `StageMapRect[4]` | `int32_t[4]` | RECT (left, top, right, bottom) bounding the stage in world units. Used by smrender to center the camera. |

`static_assert(sizeof(F_STAGE3D) == 262260)` — `src/smtoase/smd_format.h:300`.

### Stage Vertex — `smSTAGE_VERTEX` / `F_STAGE_VERTEX` — 28 bytes

| Field | Type | Meaning |
|---|---|---|
| `sum` | `uint32_t` | Visibility/culling checksum; updated per frame. |
| `lpRendVertex` | `uint32_t` (ptr) | Runtime render vertex pointer, ignored on load. |
| `x, y, z` | `int32_t[3]` | World position (fixed-point * 256). **Y and Z are swapped** vs. the original ASE file: `engine_y = ase_z`, `engine_z = ase_y`. |
| `sDef_Color[4]` | `int16_t[4]` | Base RGBA vertex colour as 16-bit signed integers. |

`static_assert(sizeof(F_STAGE_VERTEX) == 28)`.

### Stage Face — `smSTAGE_FACE` / `F_STAGE_FACE` — 28 bytes

| Field | Type | Meaning |
|---|---|---|
| `sum` | `uint32_t` | Per-face visibility checksum. |
| `CalcSum` | `int32_t` | Computed sum for deferred shading. |
| `Vertex[0..2]` | `uint16_t[3]` | Vertex indices A, B, C. |
| `Vertex[3]` | `uint16_t` | Material index (same material-slot scheme as model faces). |
| `lpTexLink` | `uint32_t` (ptr) | Pointer to `smTEXLINK`. Fixed up using `TexLink - F_STAGE3D.TexLink` delta. |
| `VectNormal[4]` | `int16_t[4]` | Precomputed face normal `(nx, ny, nz, unused)`. Not used by the converter. |

`static_assert(sizeof(F_STAGE_FACE) == 28)`.

### Stage Light — `smLIGHT3D` / `F_LIGHT3D` — 28 bytes

| Field | Type | Meaning |
|---|---|---|
| `type` | `int32_t` | Light type flags: `smLIGHT_TYPE_NIGHT (0x1)`, `smLIGHT_TYPE_LENS (0x2)`, `smLIGHT_TYPE_PULSE2 (0x4)`, `SMLIGHT_TYPE_OBJ (0x8)`, `smLIGHT_TYPE_DYNAMIC (0x80000)`. |
| `x, y, z` | `int32_t[3]` | World position (fixed-point * 256, Y/Z swapped as with vertices). |
| `Range` | `int32_t` | Attenuation radius (fixed-point * 256). |
| `r, g, b` | `int16_t[3]` | RGB colour as 16-bit values (0-255 range typical). |

`static_assert(sizeof(F_LIGHT3D) == 28)`.

**Note**: `F_LIGHT3D` is only 26 bytes of data (4+12+4+6) but the struct is 28 due to
2 bytes of padding after `b`. Verify alignment with `static_assert`.

### Area / Zone Data (Stage Only)

After the lights, the stage file contains a sparse grid of face lists. The
`smSTAGE3D::StageArea[256][256]` grid partitions the map into 64x64-unit cells (each cell
index is `world_coord >> 6`). For each non-null cell `StageArea[x][z]`:

```
[int32_t slen]          number of WORD entries in the face list (count field + indices)
[WORD * slen]           face index list; WORD[0] is the face count, WORD[1..] are indices
```

On load (`src/shared/smLib3d/smStage3d.cpp:2457-2468`), each non-null cell is re-pointed into a flat
`WORD lpwAreaBuff[wAreaSize]` buffer. `wbCnt` tracks offset within the buffer.
The converter (`smtoase.cpp`) ignores this data entirely.

**Write order in SaveFile**: iterates `cnt2=0..255` (outer = column?) then `cnt=0..255` (inner),
writing only non-null cells. Load order is identical.

**Source**: `src/shared/smLib3d/smStage3d.cpp:2345-2353` (save), `src/shared/smLib3d/smStage3d.cpp:2457-2468` (load).

---

## Coordinate System and Axis Conventions

The engine uses a **right-handed Y-up** coordinate system internally. The SMD file stores
coordinates as they come from the 3ds Max ASE exporter (also Y-up, where Z is depth and Y is
height). When the ASE is imported by `smSTAGE3D_ReadASE`, the engine **swaps Y and Z**:

```
// ASE (x, y_ase, z_ase)  →  engine stores (x, z_ase, y_ase)
// i.e. engine.y = ase.z (height), engine.z = ase.y (depth)
```

When reading back stage vertices for rendering or conversion:

```cpp
// smtoase.cpp:588-590 (stage vertex export)
v.x / SM_FONE,   // ASE x  = engine x
v.z / SM_FONE,   // ASE y  = engine z
v.y / SM_FONE    // ASE z  = engine y
```

UV V-coordinate conventions differ between file types:

For **stage** geometry (from `smSTAGE3D_ReadASE`):
```
stored_v = -v_ase
// to recover: v_ase = -stored_v
```

For **model** meshes (from `smASE_Read`):
```
stored_v = 1 - v_ase
// to recover: v_ase = 1 - stored_v
// smtoase.cpp: v = 1.0f - obj.texlinks[tl].v[k]
```

---

## Pointer Fixup on Load

Because pointers are serialized as 32-bit runtime addresses, both `smOBJ3D::LoadFile` and
`smSTAGE3D::LoadFile` perform a linear relocation pass after reading the arrays.

After reading arrays, `lpOldTexLink` holds the **original runtime base** (taken from
`F_OBJ3D.TexLink` or `F_STAGE3D.TexLink` respectively, captured before array allocation):

```cpp
// Model (smObj3d.cpp:2186-2200)
// SubTexLink is computed per-element as a byte-offset delta:
for (each TexLink) {
    if (TexLink[i].NextTex) {
        SubTexLink = TexLink[i].NextTex - lpOldTexLink;  // element delta
        TexLink[i].NextTex = TexLink + SubTexLink;       // new pointer
    }
}
for (each Face) {
    if (Face[i].lpTexLink) {
        SubTexLink = Face[i].lpTexLink - lpOldTexLink;
        Face[i].lpTexLink = TexLink + SubTexLink;
    }
}
```

**Important subtlety**: `SubTexLink` is computed as a **pointer arithmetic delta** (counting
elements, not bytes) when the LHS is `smTEXLINK*`. The stored value in the file is a byte
address, but `lpOldTexLink` is also a byte address cast to `smTEXLINK*`. Pointer subtraction
in C++ gives element count. So `SubTexLink` = `(stored_addr - old_base) / sizeof(smTEXLINK)`.
This correctly indexes into the new `TexLink[]` array.

The same pattern is used in `smSTAGE3D::LoadFile` at `src/shared/smLib3d/smStage3d.cpp:2429-2446`.

---

## Important Classes and Lifecycle

### `smPAT3D`

Container for a complete model (up to 128 `smOBJ3D` objects).

| Field | Type | Meaning |
|---|---|---|
| `obj3d[128]` | `smOBJ3D*[128]` | Array of mesh/bone node pointers. |
| `TmSort[128]` | `BYTE[128]` | Animation traversal order (parent-before-child). Rebuilt by `LinkObject()`. Initialized to `{0,1,2,...,127}`. |
| `TmParent` | `smPAT3D*` | Pointer to the bone skeleton pattern (for skinned meshes). |
| `smMaterialGroup` | `smMATERIAL_GROUP*` | Material group for this model. |
| `MaxFrame` | `int` | Maximum keyframe tick across all nodes. |
| `TmFrame[32]` | `smFRAME_POS[32]` | File-level frame search table. |

| Method | Signature | Behavior |
|---|---|---|
| `LoadFile` | `int LoadFile(char *szFile, char *szNodeName=0)` | Opens the SMD, reads header and ObjInfo table, loads materials, then calls `smOBJ3D::LoadFile` for each object. If `szNodeName` non-null: uses `SetFilePointer` to seek to that node only (`LinkObject()` NOT called). If null: reads sequentially, calls `LinkObject()` at end. Sets `TmParent = smASE_GetPhysique()`. `src/shared/smLib3d/smObj3d.cpp:2937`. |
| `SaveFile` | `int SaveFile(char *szFile)` | Computes sizes, builds ObjInfo table, writes header + ObjInfo + materials + all object blobs sequentially. `src/shared/smLib3d/smObj3d.cpp:2856`. |
| `LinkObject` | `int LinkObject()` | Resolves `NodeParent` strings to `pParent` pointers (case-insensitive), then rebuilds `TmSort[]` as topological order (root objects first, then children breadth-first). `src/shared/smLib3d/smObj3d.cpp:2340`. |
| `SetFrame` | `int SetFrame(int frame, SMotionStEndInfo *lpFrameInfo)` | If `TmParent` is set: calls `TmParent->TmAnimation(frame, ...)` for the bone skeleton, then copies parent `mWorld` to child objects. Otherwise calls own `TmAnimation`. `src/shared/smLib3d/smObj3d.cpp:2790`. |
| `TmAnimation` | `int TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo*)` | Walks `TmSort` order calling `smOBJ3D::TmAnimation` on each. Caches last frame/angle for skip. `src/shared/smLib3d/smObj3d.cpp:2811`. |
| `ReformTM` | `int ReformTM()` | Called after ASE import; applies `Tm` to each vertex so vertices are in bind-pose world space. Calls `SetGNormals()` first. |
| `ReformPhysique` | `int ReformPhysique()` | Applies bone `Tm` to skinned mesh vertices. Sets `MaxFrame = TmParent->MaxFrame`. |
| `LinkParentObject` | `int LinkParentObject(smPAT3D *patParent, smOBJ3D *objParent=0)` | Sets `TmParent` and sets `pParent` on all child objects to `objParent`. `src/shared/smLib3d/smObj3d.cpp:2834`. |

### `smOBJ3D`

Represents a single mesh node.

| Method | Signature | Behavior |
|---|---|---|
| `GetSaveSize` | `int GetSaveSize()` | Returns total blob size: `sizeof(smOBJ3D) + 24*nVertex + 36*nFace + 32*nTexLink + 20*TmRotCnt + 16*TmPosCnt + 16*TmScaleCnt + 64*TmRotCnt + (Physique ? 32*nVertex : 0)`. `src/shared/smLib3d/smObj3d.cpp:2089`. |
| `LoadFile` | `int LoadFile(HANDLE hFile, smPAT3D *PatPhysique)` | Reads `smOBJ3D` struct (saves `TexLink` as `lpOldTexLink`), allocates and reads all arrays, performs pointer fixup, resolves bone names if `Physique && PatPhysique`. `src/shared/smLib3d/smObj3d.cpp:2146`. |
| `TmAnimation` | `int TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo*)` | Looks up keyframes using `GetTmFrameRot/Pos/Scale`, interpolates via `GetRotFrame`/`GetPosFrame`/`GetScaleFrame`, builds `TmResult` (float matrix). Then computes `mWorld`/`mLocal` by concatenating with parent. `src/shared/smLib3d/smObj3d.cpp:~1400`. |
| `WorldForm` | `int WorldForm()` | Transforms all vertices using `Physique[v]->mWorld` (skinned) or `mWorld` (rigid), outputting to `smWorldVertex[]`. Note engine Y/Z swap in output. `src/shared/smLib3d/smObj3d.cpp:1849`. |
| `GetRotFrame` | `int GetRotFrame(smFMATRIX &gmat, smFMATRIX *PrevRot, smTM_ROT *tmRot, int frame, SMotionStEndInfo*)` | SLERP rotation interpolation. See Animation section below. `src/shared/smLib3d/smObj3d.cpp`. |
| `GetPosFrame` | `int GetPosFrame(float &x, float &y, float &z, smTM_POS *tmPos, int frame)` | Linear interpolation of position. `src/shared/smLib3d/smObj3d.cpp`. |
| `GetScaleFrame` | `int GetScaleFrame(int &x, int &y, int &z, smTM_SCALE *tmScale, int frame)` | Fixed-point linear interpolation of scale. `src/shared/smLib3d/smObj3d.cpp`. |

### `smSTAGE3D`

Map geometry container.

| Method | Signature | Behavior |
|---|---|---|
| `LoadFile` | `int LoadFile(char *szFile)` | Reads header, 262260-byte class struct, materials, then four arrays sequentially, performs pointer fixup for TexLink, reads area grid. `src/shared/smLib3d/smStage3d.cpp:2362`. |
| `SaveFile` | `int SaveFile(char *szFile)` | Writes header with incorrect `MatFilePoint`, then class struct, then materials, then geometry arrays, then area grid. `src/shared/smLib3d/smStage3d.cpp:2291`. |
| `GetHeight` | (various) | Collision height query — looks up cells in `StageArea` grid, tests face polygons, returns Y. |

---

## Animation System — TM Animation

Animation is stored as per-node keyframe tracks (rotation as differential quaternion, position
as float xyz, scale as fixed-point). The `TmFramePos` acceleration table allows O(1)/O(n)
frame lookup: `GetTmFrameRot/Pos/Scale(frame)` searches `TmRotFrame[]`/etc. to find the
starting array index `PosNum` for the slot covering `frame`.

### Rotation Interpolation (`GetRotFrame`) — **SLERP**

The rotation keyframe system uses **differential quaternions** + pre-computed cumulative
matrices (`TmPrevRot`):

```cpp
// src/shared/smLib3d/smObj3d.cpp (GetRotFrame)
// Find bracket [cnt, cnt+1] such that tmRot[cnt].frame <= frame < tmRot[cnt+1].frame
// alpha = (frame - s) / (e - s)   (float in [0,1))
// Interpolate: SLERP from (0,0,0,0) to next delta quaternion
D3DMath_QuaternionSlerp( qx,qy,qz,qw,
                         0,0,0,0,             // "from" = zero (delta basis)
                         bx,by,bz,bw,         // "to"   = delta quaternion at tmRot[cnt+1]
                         alpha );
smFMatrixFromQuaternion( gmat, qx, qy, qz, qw );
smFMatrixMult( gmat, PrevRot[cnt], gmat );    // apply cumulative pre-rotation
```

`D3DMath_QuaternionSlerp` is defined in `src/shared/smLib3d/smmatrix.cpp`. It is true SLERP
(spherical linear interpolation with `acos`-based theta computation).

This means `TmRot[i].x/y/z/w` stores the **delta quaternion** for the rotation change from
frame `i` to frame `i+1`, NOT the absolute rotation at frame `i`. `TmPrevRot[i]` stores the
pre-multiplied absolute rotation matrix at keyframe `i`.

The interpolated result is: `PrevRot[cnt] * quaternion_to_matrix(SLERP(0, delta_quat, alpha))`.

### Position Interpolation (`GetPosFrame`) — **Linear (LERP)**

```cpp
alpha = float(frame - s) / float(e - s);
x = tmPos[cnt].x + (tmPos[cnt+1].x - tmPos[cnt].x) * alpha;
// same for y, z
```

### Scale Interpolation (`GetScaleFrame`) — **Fixed-Point Linear (LERP)**

```cpp
alpha = (sh << 8) / ch;    // integer fixed-point alpha (256 = 1.0)
x = tmScale[cnt].x + (((tmScale[cnt+1].x - tmScale[cnt].x) * alpha) >> 8);
```

### Tick Rate

`1 frame = 160 ticks` (inherited from 3ds Max ASE format). Keyframe `.frame` fields hold
raw ticks. `smPAT3D::MaxFrame` stores the highest tick across all nodes.

### Hierarchy Traversal

Bone hierarchy traversal order is determined by `TmSort[BYTE[128]]` (rebuilt by `LinkObject`):
- First pass: all root nodes (no parent) are added to `TmSort`.
- Second pass: iterates existing `TmSort` entries, finding direct children of each.
- This produces a breadth-first parent-before-child ordering.

`TmAnimation` iterates `TmSort[0..nObj3d-1]` calling `smOBJ3D::TmAnimation` on each object.
Each object's `TmAnimation` multiplies its local animated matrix with `pParent->TmResult` to
produce its own `TmResult`. See `src/shared/smLib3d/smObj3d.cpp:1796-1810`.

---

## Material Script Flags

Material names in the original ASE files encode behaviours as prefixes or suffixes
(parsed at import time by `smRead3d.cpp`). These `ScriptState` flags are stored in
`ASE_MATERIAL::ScriptState` but are **not preserved** in the SMD binary (only `BlendType` and
derived flags survive).

| Script token | `sMATS_SCRIPT_*` bit | Meaning |
|---|---|---|
| `wind:` | `0x0001` | Wind-animated mesh (leaves, banners). |
| `anim2:` | `0x0002` | 2-frame texture animation. |
| `anim4:` | `0x0004` | 4-frame animation. |
| `anim8:` | `0x0008` | 8-frame animation. |
| `anim16:` | `0x0010` | 16-frame animation. |
| `WINDZ1:/WINDZ2:` | `0x0020/0x0040` | Wind along Z axis variants. |
| `WINDX1:/WINDX2:` | `0x0080/0x0100` | Wind along X axis variants. |
| `water:` | `0x0200` | Water surface. |
| `NOTVIEW:` | `0x0400` | Hidden from normal render (used for collision meshes). |
| `PASS:` | `0x0800` | Passable (no collision). |
| `NOTPASS:` | `0x1000` | Non-passable (wall/cliff). |
| `RENDLATTER:` | `0x2000` | Render in second pass (for alpha). |
| `BLINK_COLOR:` | `0x4000` | Blinking color effect. |
| `CHECK_ICE:` | `0x8000` | Ice-surface detection flag. |
| `ORG_WATER:` | `0x10000` | Original water effect. |

**Source**: `src/shared/smLib3d/smRead3d.h:44-78`.

---

## Client vs. Server Differences (`#ifdef`)

The SMD/SMB loading code is **shared between client and server** and compiled with no
`#ifdef _W_SERVER` guards in the parser path itself. The primary difference is the texture limit:

```cpp
// src/shared/smLib3d/smType.h:72-76
#ifdef _W_SERVER
#define MAX_TEXTURE  8000
#else
#define MAX_TEXTURE  5000
#endif
```

On the server, `smTexture.Add()` is called but the `LoadDibSurface` call that actually creates
a DirectDraw surface is a no-op stub (the server has no display). Stage geometry is still
loaded for collision queries (`GetHeight`, `CheckSolid`, `CheckNextMove`).

---

## Non-Obvious Gotchas

1. **`SaveFile` writes `sizeof(smMATRIX)` for `TmPrevRot`, but `LoadFile` reads
   `sizeof(smFMATRIX)`.**
   (`src/shared/smLib3d/smObj3d.cpp:2132` vs `2181`.) Both types are 64 bytes (16 × 4-byte fields)
   so the sizes match in practice. However, `smMATRIX` uses `int32_t[16]` and `smFMATRIX` uses
   `float[16]`, so the data is bitwise reinterpreted. At runtime `TmPrevRot` holds float
   matrices (from `smFMatrixMult`), which are saved correctly; only the `sizeof()` call is wrong.

2. **Bone naming determines physique eligibility**: `MeshObject::isBone()` in smtoase checks
   `NodeName[0..2] == "Bip"`. Any node whose name doesn't start with `Bip` is treated as
   mesh geometry, not a skeleton bone, even inside a `.smb` file.

3. **`F_DFILE_HEADER.MatFilePoint` is wrong in stage files.** `smSTAGE3D::SaveFile` sets
   `MatFilePoint = sizeof(smDFILE_HEADER) = 556`, but then writes `smSTAGE3D` (262260 bytes)
   before the material block. The actual material byte offset is 262816.
   `smSTAGE3D::LoadFile` ignores `MatFilePoint` entirely, reading the material block
   sequentially after the class struct. (`src/shared/smLib3d/smStage3d.cpp:2314-2316` sets the bad
   value; `src/shared/smLib3d/smStage3d.cpp:2389-2409` reads sequentially.)

4. **`smOBJ3D.Head` must be `0x41424344` before `SaveFile`**, OR-ed with
   `OBJ_HEAD_TYPE_NEW_NORMAL (0x80000000)`. `SaveFile` hardcodes this
   (`src/shared/smLib3d/smObj3d.cpp:2117-2122`). Old files without the `0x80000000` flag use
   `mLocal` for normals; new files use `mWorld`.

5. **The `smFACE.t[3]` UV fields are dead weight.** The runtime engine never reads them;
   all UV data comes from the `TexLink` chain. They appear to be a vestige of an earlier
   pre-TexLink format. They occupy bytes 8-31 of each `F_FACE` struct (24 bytes of padding
   essentially).

6. **Max 128 objects per `smPAT3D`** (`obj3d[128]` array, `src/shared/smLib3d/smObj3d.h:251`).
   `AddObject` returns `FALSE` when `nObj3d >= 128`. No error is reported to the caller
   in `LoadFile`.

7. **`smPAT3D::TmSort[128]` is `BYTE`, not `int`**. Initialized to `{0,1,2,...,127}` by
   `Init()`. `LinkObject()` rebuilds it. If `LoadFile` loads a single named node
   (`szNodeName` param non-null), `LinkObject()` is **not** called; `TmSort` stays as
   `{0,1,...}` with only one valid entry. This matters for skinned characters.

8. **The stage area grid uses `StageArea[col][row]`**, indexed as `StageArea[x >> 6][z >> 6]`.
   The save/load loop order is `cnt2` (outer, row/z) then `cnt` (inner, col/x):
   `StageArea[cnt][cnt2]`. The pointer values stored in the file are never valid on load;
   the area data section re-populates them.

9. **`GetRotFrame` uses SLERP from `(0,0,0,0)` not from the previous keyframe's quaternion.**
   The "from" quaternion is always zero. The semantic meaning is: `TmRot[i]` stores a delta
   quaternion for the rotation increment in the interval `[TmRot[i].frame, TmRot[i+1].frame]`.
   `TmPrevRot[i]` pre-computes the cumulative absolute rotation at keyframe `i`. The
   interpolated result is `PrevRot[cnt] * matFromQuat(SLERP(0, delta, alpha))`.

10. **The "load all" path in `smPAT3D::LoadFile` reads objects sequentially**, NOT by
    `SetFilePointer`. The `ObjFilePoint` offsets in `FileObjInfo` are only used when loading
    a single named node. (`src/shared/smLib3d/smObj3d.cpp:2992-3001` vs `2980-2990`.)

---

## Cross-References

- For the ASE import pipeline that **produces** SMD files: `src/shared/smLib3d/smRead3d.cpp` —
  `smASE_Read`, `smASE_ReadBone`, `smSTAGE3D_ReadASE`.
- For the rendering pipeline that **consumes** SMD data: `src/shared/smLib3d/smRend3d.cpp`,
  `src/shared/smLib3d/smStage3d.cpp::DrawStage`.
- For the stand-alone viewer: `smrender/main.cpp`, `smrender/README.md`.
- For the stand-alone converter (SMD → ASE): `src/smtoase/smtoase.cpp`, `src/smtoase/README.md`.
- For game-level usage of models (character loading, motion system): `src/shared/character.cpp` and
  `src/shared/smLib3d/smRead3d.h` (`smMODELINFO`, `smMOTIONINFO`).
- For material script flags and stage object props: `src/shared/smLib3d/smRead3d.h:44-78`,
  `src/shared/smLib3d/smStgObj.h`.
- For matrix math utilities (SLERP, quaternion-to-matrix, fixed/float conversions):
  `src/shared/smLib3d/smmatrix.cpp`, `src/shared/smLib3d/smmatrix.h`.
