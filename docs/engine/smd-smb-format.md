# SMD / SMB Binary File Format

## Purpose

This document describes the original 0.62/0.72/0.73 formats and their decoding
boundaries. The portable codec uses a separate
[version-2 format](smd-smb-v2-format.md), with 64-bit indices and explicit chunks.
The extensions are shared; select the decoder by signature, not extension or
runtime pointer width. Game models, skeletons, materials and terrain use the
portable loader. The old model, terrain and material readers/writers have been
removed. Their class layouts and writer quirks below are historical format
evidence. Native decoding uses `src/smLib3d/src/ImportVersion1.cpp`; it produces
owned `Asset` values without registering textures in a process-global pool.

The `.smd` and `.smb` files are the **primary binary asset format** for the Priston Tale smLib3d
engine, storing all 3D geometry, materials, UV coordinates, animation keyframes, and level
geometry. Their disk ABI derives from the original 32-bit layouts, but the current
64-bit runtime decodes explicit little-endian fields at frozen byte offsets.
The `*_FILE32` records in `tests/LegacyModelFixtures.h`, under `#pragma pack(4)`, remain layout references and fixture
definitions, not the native runtime representation or a production writer.
Four-byte pointer slots are discarded, interpreted as presence flags, or relocated;
they are never valid host addresses. Fields are little-endian on the supported
platforms; the portable reader reconstructs integers explicitly from bytes.
A 24-byte `szHeader` at byte 0 distinguishes the families:

| Magic (bytes 0-23) | File type | Used for |
|---|---|---|
| `SMD Model data Ver 0.62` | **Model** (`.smd` / `.smb`) | Characters, monsters, objects, prop animations, bone skeletons |
| `SMD Stage data Ver 0.72` or `0.73` | **Stage** (`.smd`) | Field maps — fused geometry, materials, point lights |

The `.smb` extension is **not** a separate format; it is a Model-format file whose objects are
Bip skeleton nodes (names start with `Bip`). It is loaded alongside a skinned `.smd` to provide
bone transforms for single-bone-per-vertex physique deformation.

The production reader and the fixture helper `LegacyFormat::IsModel` accept the first 23 bytes of the model text signature
or this exact alternative 24-byte signature:

```text
A5 82 AC 58 15 98 29 8C 85 9F 12 C8 84 1F 74 8C
8F 42 8F A8 1B 84 AA 00
```

`LegacyFormat::IsStage` compares the first 23 bytes of either stage text signature.
The binary model signature does not select a different object layout. Extension
alone cannot distinguish a model from a stage.

---

## Key Files

| Path | Role |
|---|---|
| `tests/LegacyModelFixtures.h` | FILE32 fixture declarations, accepted signatures, packing, size and offset assertions. Not a runtime model header. |
| `src/smLib3d/src/ImportSupport.h` | Bounded byte views, little-endian scalar decoding and import allocation budgets. |
| `src/assets/models/PatternCache.cpp` | Immutable model cache and per-request loading; the former global importer context is removed. |
| `tests/LegacyAssetCompatibilityTests.cpp`, `tests/LegacyPatternTests.cpp` | Synthetic signatures/layouts and real material compatibility fixtures; registration depends on CMake conditions. |
| `src/core/GameUnits.h`, `src/render/scene/ProjectedGeometry.h`, `src/render/materials/EffectMaterials.h` | Current game/procedural runtime types; not the FILE32 serialization boundary. |
| `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) (removed) | Historical `smOBJ3D` (per-mesh node) and `smPAT3D` (container) class declarations. |
| `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) | `smOBJ3D::SaveFile` / `LoadFile`, `smPAT3D::SaveFile` / `LoadFile`, `smOBJ3D::WorldForm` (skinning), `smPAT3D::LinkObject` (hierarchy). |
| `src/smLib3d/src/ImportVersion1.cpp` | Active explicit byte decoder for FILE32 models and stages; no old runtime class dependency. |
| `src/game/world/Stage.h`, `Stage.cpp` | Native stage ownership and game collision projection, separate from the serialized layout. |
| `smTexture.h` (removed; now `src/render/materials/EffectMaterials.h`) (removed) | Historical `smMATERIAL`, `smMATERIAL_GROUP`, `smTEXTUREHANDLE` declarations. |
| `smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`) | `smMATERIAL_GROUP::GetSaveSize`, `SaveFile`, `LoadFile` — full string-table I/O. |
| `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) | ASE loader (`smASE_Read`, `smASE_ReadBone`, `smSTAGE3D_ReadASE`); material script parsing. |
| `smmatrix.cpp` (removed; now `src/core/GameMath.cpp`) | `D3DMath_QuaternionSlerp`, `smFMatrixFromQuaternion`, matrix utilities. |

---

## Fixed-Point Conventions

Mesh vertex coordinates in the binary files use integer fixed-point with `fONE = 256` (i.e. 8
fractional bits, `FLOATNS = 8`). A stored value of `256` represents `1.0` world unit.

```
// `smType.h` (removed; now `src/core/GameUnits.h`)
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
[smMATERIAL_GROUP_FILE32]         88 bytes (if MatCounter > 0)
    repeat MaterialCount times:
        [smMATERIAL_FILE32]      320 bytes
        [name length + names]    variable, only when this material's InUse != 0
[smOBJ3D blob * ObjCounter]       variable; each addressed by ObjFilePoint
```

The header is read at offset 0. The `ObjInfo` table immediately follows it.
`MatFilePoint` in the header records the byte offset of the material group (immediately after
the ObjInfo table). The current loader reads materials sequentially after that table,
then **seeks to every selected object's ObjFilePoint**, including full-model loads.
Length bounds the declared blob. Padding between blobs is possible; do not assume
the next object's start is the previous reader position.

**Source**: `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (`smPAT3D::LoadFile`),
`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (`smPAT3D::SaveFile`).

### `smDFILE_HEADER` — 556 bytes

| Offset | Type | Field | Meaning |
|---|---|---|---|
| 0 | `char[24]` | `szHeader` | Magic: `"SMD Model data Ver 0.62"` (null-padded to 24). Validated by LegacyFormat::IsModel; see accepted signatures above. |
| 24 | `int32_t` | `ObjCounter` | Number of mesh/bone objects in this file. |
| 28 | `int32_t` | `MatCounter` | Number of materials (0 = no material block). |
| 32 | `int32_t` | `MatFilePoint` | Byte offset of `smMATERIAL_GROUP` within the file. For models this is `sizeof(smDFILE_HEADER) + sizeof(smDFILE_OBJINFO) * ObjCounter`. **Note**: stage files set this incorrectly (see Gotcha #3). |
| 36 | `int32_t` | `First_ObjInfoPoint` | Byte offset of the first object blob. Informational; object descriptors supply the offsets used by the reader. |
| 40 | `int32_t` | `TmFrameCounter` | Number of valid entries in the `TmFrame` array. |
| 44 | `smFRAME_POS[32]` | `TmFrame` | Frame-search acceleration table (512 bytes) — maps frame ranges to positions in animation arrays. |

Layout size: `smDFILE_HEADER = 556 bytes` — `smFileFormat.h` (removed; now `src/smLib3d/src/ImportVersion1.cpp`).

### `smDFILE_OBJINFO` — 40 bytes

Follows immediately after `smDFILE_HEADER`.

| Offset | Type | Field | Meaning |
|---|---|---|---|
| 0 | `char[32]` | `szNodeName` | Name of this object node. |
| 32 | `int32_t` | `Length` | Declared object range; at least 2236 bytes, bounded against file length and actual consumption. |
| 36 | `int32_t` | `ObjFilePoint` | Absolute byte offset of the `smOBJ3D` struct within the file. Used for both full and named-node loads. |

Layout size: `smDFILE_OBJINFO = 40 bytes` — `smFileFormat.h` (removed; now `src/smLib3d/src/ImportVersion1.cpp`).

### `smFRAME_POS` — 16 bytes

Used in both `smDFILE_HEADER` and inside each `smOBJ3D` to build per-channel
(rotation / position / scale) acceleration tables for frame binary-search.

| Field | Type | Meaning |
|---|---|---|
| `StartFrame` | `int32_t` | Start tick of this channel search range (not an array index). |
| `EndFrame` | `int32_t` | End tick used by channel range selection; inspect GetTmFrameRot/Pos/Scale for comparisons. |
| `PosNum` | `int32_t` | Array index into `TmRot[]` / `TmPos[]` / `TmScale[]` for `StartFrame`. |
| `PosCnt` | `int32_t` | Number of keyframes from `PosNum` to end of this slot. |

Up to 32 of these structs are stored per channel (`OBJ_FRAME_SEARCH_MAX = 32`,
`smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)).

---

### Material Block

#### `smMATERIAL_GROUP` / `smMATERIAL_GROUP_FILE32` — 88 bytes

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `Head` | `uint32_t` | Object sanity marker (value not externally checked). |
| 4 | `smMaterial` | `uint32_t` (ptr) | Runtime pointer, ignored on load. |
| 8 | `MaterialCount` | `uint32_t` | Number of `smMATERIAL` records that follow. |
| 12 | `ReformTexture` | `int32_t` | Flag: any material uses UV projection? |
| 16 | `MaxMaterial` | `int32_t` | Maximum capacity (runtime only). |
| 20 | `LastSearchMaterial` | `int32_t` | Cache for last-searched material index (runtime). |
| 24 | `szLastSearchName[64]` | `char[64]` | Cache for last-searched name (runtime). |

`static_assert(sizeof(smMATERIAL_GROUP_FILE32) == 88)` — `smFileFormat.h` (removed; now `src/smLib3d/src/ImportVersion1.cpp`).

`GetSaveSize()` includes `sizeof(smMATERIAL_GROUP_FILE32)` (88) + per-material
`sizeof(smMATERIAL_FILE32)` (320) + per
`InUse` material: `sizeof(int)` (the `strLen` prefix) + sum of all filename string lengths
(null-terminators included) for both diffuse/opacity pairs and anim texture pairs.
**Source**: `smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`) (`smMATERIAL_GROUP::GetSaveSize`).

#### `smMATERIAL` / `smMATERIAL_FILE32` — 320 bytes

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
| 132 | `Diffuse` | `smFCOLOR` (12 bytes) | Diffuse RGB as floats. |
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

`static_assert(sizeof(smMATERIAL_FILE32) == 320)` — `smFileFormat.h` (removed; now `src/smLib3d/src/ImportVersion1.cpp`).

#### Material String Table (variable length)

For each material where `InUse != 0`, immediately following the `smMATERIAL` struct is:

```
[int32_t strLen]              total byte length of the concatenated null-terminated strings below
[char* TextureCounter * 2]    TextureCounter pairs: szBitmap\0 + szOpacity\0
[char* AnimTexCounter * 2]    AnimTexCounter pairs: szAnimBitmap\0 + szAnimAlpha\0
```

Each string is a null-terminated path (typically just a filename). On load, the bitmap name is
passed to `smTexture.Add()` to create/lookup a `smTEXTUREHANDLE`.

The removed writer's `GetSaveSize()` counted the `sizeof(int)` prefix plus every `lstrlen(Name)+1` and
`lstrlen(NameA)+1` for each texture and anim-texture slot.
`SaveFile()` wrote the total byte count as `int` then all strings sequentially.
Its `LoadFile()` bounded the signed length to 0..4096, read a vector, and parsed
exactly TextureCounter + AnimTexCounter name pairs. Each ordinary name must have
a NUL terminator and fewer than TEXFILENAME_SIZE bytes. Ordinary parsing requires
full consumption of the blob, not just a prefix.

The production reader is now `ImportVersion1.cpp::ReadMaterials`. Its unsigned
length is bounded to 1 MiB before slicing the input; a negative legacy length
therefore fails the bound. Each decoded name remains limited to 63 bytes, and
the complete pair grammar below must consume the blob. Material count must
match the enclosing header and fit the configured import budget. Texture and
animation counts are limited to 8 and 32 respectively. No version-1 material
writer remains; publication uses the explicit version-2 material/texture chunks.

---

### Material name compatibility and load ownership

The ordinary string grammar is an exact concatenation of pairs:

```text
for each ordinary texture: diffuseName NUL opacityName NUL
for each animated texture: animatedName NUL animatedOpacityName NUL
```

An empty opacity name is represented by a single NUL, not an omitted field.
Names are byte strings, not UTF-16, and the signed length counts every terminator.
Unused materials have no length prefix or names at all. A zero length can only
satisfy ordinary parsing when no pairs are required.

`ReadTextureNames` has a deliberately narrow recovery path for **one pair only**:

1. The diffuse name must be nonempty and terminated.
2. Zero padding after it is skipped.
3. If an alpha name follows and is terminated, its length is bounded and any
   remaining bytes must all be zero.
4. If the final alpha name has no terminator, it is accepted only when it equals
   the diffuse name with exactly its final byte omitted; the full diffuse name
   is substituted. This handles the MPThell/RPThell asset convention.
5. Multiple-pair blobs do not receive this recovery, because padding could be
   confused with an empty alpha name or the next diffuse entry.

The original reader (`smMATERIAL_GROUP::LoadFile` in PTClassic `smTexture.cpp`)
read the declared length, then took the pairs in sequence with `lstrlen` and
never looked at the rest of the block. `ReadTextureNames` does the same when
every sequential pair names a diffuse texture and neither exact form above
applies: stale bytes after the last pair are ignored. The DA397/DA497 dragon
armor bodies (`char/tmABCD/DA397_*.smd`, `DA497_*.smd`) depend on this; their
blocks end `..._TGA1.tga NUL ..._TGA1.tga NUL _01.tga NUL`, left over by the tool
that wrote them. Rejecting that tail made those armors fail to load. A declared
length of zero names no texture: the material is drawn untextured.

`image/Sinimage/Items/DropItem/itda266`-`itda270` remain unreadable: a
different writer put 38 extra bytes before the object and an object offset one
byte past it, so the original sequential reader was misaligned there as well.

The native reader appends owned materials and texture references to the local
`Asset` being imported. It rejects malformed names with `smLib3d::Error`; an
unsuccessful import returns no partially populated asset and publishes no binary.
An opacity string beginning with byte 1 denotes an absent opacity reference.
After decoding, `AddTexture` normalizes path separators, deduplicates by the
base/opacity pair and color space, and preserves alpha-coverage metadata. The
FILE32 search cache, pointers and allocation fields are not runtime state.
GPU residency belongs to the renderer; client and server decoding no longer
select different behavior through `smSetMaterialTextureLoadMode`.

Historically the removed group loader used a temporary group, a 5000-material
limit and 4096-byte name-blob limit. Successful parsing closed/replaced its
destination and reset the search cache. Its texture registration affected the
global pool and was not a transaction over every cache. Those limits and side
effects describe that removed loader, not the portable decoder.

### Object Blob Layout (per `smOBJ3D`)

Each object's arrays are sequential within its blob. The pattern reader seeks to
that blob's descriptor offset before invoking smOBJ3D::LoadFile, whether loading
all objects or a named node.

The data is written in this order:

```
[smOBJ3D_FILE32]              2236 bytes  (fixed disk record, not native class)
[smVERTEX * nVertex]           24 bytes each
[smFACE   * nFace]             36 bytes each
[smTEXLINK * nTexLink]         32 bytes each
[smTM_ROT  * TmRotCnt]         20 bytes each
[smTM_POS  * TmPosCnt]         16 bytes each
[smTM_SCALE * TmScaleCnt]      16 bytes each
[smFMATRIX * TmRotCnt]         64 bytes each  (TmPrevRot — float matrices)
[char[32]  * nVertex]          only present if Physique != 0 — bone name per vertex
```

**Source**: `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (`GetSaveSize`),
`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (`SaveFile`),
`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (`LoadFile`).

#### `smOBJ3D` / `smOBJ3D_FILE32` — 2236 bytes

> **Disk ABI**: The table describes smOBJ3D_FILE32, not sizeof(smOBJ3D).
> There is no vtable in the serialized record. Head starts at offset zero.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `Head` | `uint32_t` | Object magic = `0x41424344` (`'ABCD'`). Bit 31 (`0x80000000`) set = new-normal mode (normals transformed by `mWorld`; clear = normals by `mLocal`). |
| 4 | `Vertex` | `uint32_t` (ptr) | Legacy pointer slot; current writer leaves it zero, reader allocates Vertex[]. |
| 8 | `Face` | `uint32_t` (ptr) | Legacy pointer slot; current writer leaves it zero, reader allocates Face[]. |
| 12 | `TexLink` | `uint32_t` (ptr) | Relocation base; current writer uses 0x10000000 when links exist. **Critical for pointer fixup** — stored offsets in `Face[].lpTexLink` and `TexLink[].NextTex` are deltas from this. |
| 16 | `Physique` | `uint32_t` (ptr) | Non-zero = mesh has per-vertex bone bindings; the bone-name table is appended after the keyframe arrays. |
| 20 | `ZeroVertex` | `smVERTEX` (24 bytes) | Center-of-mass vertex used for bounding sphere center. |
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
| 240 | `Tm` | `smMATRIX` (64 bytes) | Bind-pose (static) transformation matrix, fixed-point * 256, row-major. Translation in row 4 (`_41/_42/_43`). |
| 304 | `TmInvert` | `smMATRIX` (64 bytes) | Inverse of `Tm`, for transforming from world to object space. |
| 368 | `TmResult` | `smFMATRIX` (64 bytes) | **Animated result matrix** — float, updated each frame by `TmAnimation()`. |
| 432 | `TmRotate` | `smMATRIX` (64 bytes) | Base rotation-only matrix (no translation). Used when keyframe is out of range. |
| 496 | `mWorld` | `smMATRIX` (64 bytes) | Combined world transform (set by `TmAnimation()`). |
| 560 | `mLocal` | `smMATRIX` (64 bytes) | Local transform for normal transformation when `OBJ_HEAD_TYPE_NEW_NORMAL` is clear. |
| 624 | `lFrame` | `int32_t` | Last animated frame number (used for caching). |
| 628 | `qx,qy,qz,qw` | `float[4]` | Base rotation quaternion (16 bytes). |
| 644 | `sx,sy,sz` | `int32_t[3]` | Base scale (fixed-point * 256). |
| 656 | `px,py,pz` | `int32_t[3]` | Base translation (fixed-point * 256). Used as fallback when no position keyframes. |
| 668 | `TmRot` | `uint32_t` (ptr) | Runtime pointer to `smTM_ROT[]`; count in `TmRotCnt`. |
| 672 | `TmPos` | `uint32_t` (ptr) | Runtime pointer to `smTM_POS[]`; count in `TmPosCnt`. |
| 676 | `TmScale` | `uint32_t` (ptr) | Runtime pointer to `smTM_SCALE[]`; count in `TmScaleCnt`. |
| 680 | `TmPrevRot` | `uint32_t` (ptr) | Runtime pointer to `smFMATRIX[]`; one per `TmRotCnt`. Stores **pre-computed cumulative rotation matrices** for SLERP interpolation (see Animation section). Current read/write uses sizeof(smFMATRIX); GetSaveSize still counts sizeof(smMATRIX), also 64 bytes. |
| 684 | `TmRotCnt` | `int32_t` | Number of rotation keyframes. |
| 688 | `TmPosCnt` | `int32_t` | Number of position keyframes. |
| 692 | `TmScaleCnt` | `int32_t` | Number of scale keyframes. |
| 696 | `TmRotFrame[32]` | `smFRAME_POS[32]` (512 bytes) | Frame-range search table for rotation. |
| 1208 | `TmPosFrame[32]` | `smFRAME_POS[32]` (512 bytes) | Frame-range search table for position. |
| 1720 | `TmScaleFrame[32]` | `smFRAME_POS[32]` (512 bytes) | Frame-range search table for scale. |
| 2232 | `TmFrameCnt` | `int32_t` | Number of active search-range entries in each channel table, from 0 through 32. |

`static_assert(sizeof(smOBJ3D_FILE32) == 2236)` — `smFileFormat.h` (removed; now `src/smLib3d/src/ImportVersion1.cpp`).

---

### Vertex — `smVERTEX` — 24 bytes

| Field | Type | Meaning |
|---|---|---|
| `x, y, z` | `int32_t[3]` | Position in **object space** (fixed-point * 256). |
| `nx, ny, nz` | `int32_t[3]` | Offset-encoded normal endpoints. Subtract the position to obtain the direction before normal transformation; do not treat the stored components as normalized floats. |

Normal transformation in `WorldForm()` (`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)):
- If `Head & OBJ_HEAD_TYPE_NEW_NORMAL`: transform normal by `mWorld` (same matrix as position).
- Otherwise: transform normal by `mLocal` (rotation-only, no translation component).

Layout size: `smVERTEX = 24 bytes`.

---

### Face — `smFACE` / `smFACE_FILE32` — 36 bytes

| Field | Type | Meaning |
|---|---|---|
| `v[0]` | `uint16_t` | Vertex index A. |
| `v[1]` | `uint16_t` | Vertex index B. |
| `v[2]` | `uint16_t` | Vertex index C. |
| `v[3]` | `uint16_t` | Material index (which `smMATERIAL` slot this face uses). |
| `t[3]` | `smFTPOINT[3]` (24 bytes) | **Dead UV fields** — 3 `(float u, float v)` pairs. Present in the struct but the runtime engine ignores them; all UV data comes from the `TexLink` chain. These appear to be vestiges of an earlier pre-TexLink format. |
| `lpTexLink` | `uint32_t` (ptr) | Pointer to `smTEXLINK` entry. Stored as a 32-bit relocation value; resolved as TexLink + (stored - diskBase)/32 after validation. Value 0 = no texture. |

`static_assert(sizeof(smFACE_FILE32) == 36)`.

---

### UV / Texture Link — `smTEXLINK` / `smTEXLINK_FILE32` — 32 bytes

| Field | Type | Meaning |
|---|---|---|
| `u[3]` | `float[3]` | U coordinate for each vertex of the face (A, B, C). |
| `v[3]` | `float[3]` | V coordinate. Convention differs by file type (see Coordinate System section). |
| `hTexture` | `uint32_t` (ptr) | Runtime texture handle pointer, ignored on load. Actual texture comes from the `smMATERIAL`. |
| `NextTex` | `uint32_t` (ptr) | Pointer to the next `smTEXLINK` for multi-texture layers. NULL = single texture. Pointer fixup is identical to `lpTexLink` in `smFACE`. |

`static_assert(sizeof(smTEXLINK_FILE32) == 32)`.

---

### Matrices — `smMATRIX` and `smFMATRIX` — 64 bytes each

Both types are 4x4 matrices stored in **row-major** order (`m[0..15]` = `_11, _12, _13, _14,
_21, ...`). The engine multiplies as `v' = v * M` (row vectors on the left).

- `smMATRIX`: elements are `int32_t`, fixed-point * 256. Used for `Tm`, `TmInvert`, `TmRotate`, `mWorld`, `mLocal`.
- `smFMATRIX`: elements are `float`. Used for `TmResult` (animated) and `TmPrevRot` (SLERP cache).

Translation is in row 4: `_41 = tx`, `_42 = ty`, `_43 = tz`, `_44 = 1*256` (or `1.0f`).

`smPAT3D::SetFixPosi()` accesses `obj3d[0]->Tm._41/_42/_43` for the world-position pivot —
note `_41 = x`, `_42 = z_engine`, `_43 = y_engine` (engine Y and Z axes are swapped relative
to typical conventions). See `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`).

Layout size: `smMATRIX = 64 bytes` and Layout size: `smFMATRIX = 64 bytes`.

---

### Animation Keyframes

#### Rotation — `smTM_ROT` — 20 bytes

| Field | Type | Meaning |
|---|---|---|
| `frame` | `int32_t` | Keyframe tick. Engine uses 160 ticks/frame (3ds Max ASE standard). |
| `x, y, z, w` | `float[4]` | **Differential quaternion** `(x, y, z, w)`. This is NOT the absolute rotation at this keyframe — it is the rotation delta from the previous keyframe. The pre-multiplied matrix up to this keyframe is stored in `TmPrevRot[i]`. |

Layout size: `smTM_ROT = 20 bytes`.

#### Position — `smTM_POS` — 16 bytes

| Field | Type | Meaning |
|---|---|---|
| `frame` | `int32_t` | Keyframe tick. |
| `x, y, z` | `float[3]` | World-space position in ASE units (not fixed-point). |

Layout size: `smTM_POS = 16 bytes`.

#### Scale — `smTM_SCALE` — 16 bytes

| Field | Type | Meaning |
|---|---|---|
| `frame` | `int32_t` | Keyframe tick. |
| `x, y, z` | `int32_t[3]` | Scale factors, fixed-point * 256 (i.e. `256` = uniform scale 1.0). |

Layout size: `smTM_SCALE = 16 bytes`.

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

**Source**: `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (save/load of physique data, pointer fixup,
and `GetObjectFromName` resolution), `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (`WorldForm`).

---

## Skeleton File (`.smb`)

A `.smb` file is **identical to a Model SMD** (same header magic `"SMD Model data Ver 0.62"`,
same format). Its objects are the skeleton bones — each `smOBJ3D` has a `NodeName` starting
with `Bip` (e.g. `Bip01`, `Bip01 Spine`, `Bip01 L Thigh`). The bones have no geometry
(`nVertex = 0`, `nFace = 0`) but carry full TM animation keyframe tracks.

Usage:

1. `smASE_ReadBone(file)` or `smPAT3D::LoadFile(smbPath)` loads the skeleton as a `smPAT3D`.
2. `smASE_SetPhysique(pat3d)` stores it globally so subsequent `smPAT3D::LoadFile` calls
   (`smASE_GetPhysique()` return value at `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)) resolve physique
   vertex-to-bone bindings against this skeleton.
3. `smPAT3D::LinkParentObject(bonePat)` links the mesh's `TmParent` to the bone pattern so
   animation updates propagate: `smPAT3D::SetFrame` checks `TmParent != NULL` and calls
   `TmParent->TmAnimation(frame, ...)` first, then uses `Physique[v]->mWorld`.

**Source**: `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`), `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`).

---

## Stage Format (`SMD Stage data Ver 0.72`)

### Top-Level Binary Layout

```
[smDFILE_HEADER]                  556 bytes
[smSTAGE3D_FILE32]               262260 bytes  (fixed disk record)
[smMATERIAL_GROUP + string table] (if MatCounter > 0)
[smSTAGE_VERTEX * nVertex]        28 bytes each
[smSTAGE_FACE   * nFace]          28 bytes each
[smTEXLINK      * nTexLink]       32 bytes each
[smLIGHT3D      * nLight]         28 bytes each (if nLight > 0)
[area data]                       variable (grid of face lists per 64x64 zone cell)
```

**Key difference from Model**: there is no ObjInfo table; the class struct is written directly
after the header. The material block comes after `smSTAGE3D` at byte offset
`sizeof(smDFILE_HEADER) + sizeof(smSTAGE3D_FILE32)` = 556 + 262260 = 262816 — the loader reads
sequentially (it does NOT use `MatFilePoint`, which is set to a wrong value in `SaveFile`).
`nVertex`, `nFace`, `nTexLink`, and `nLight` are read from the `smSTAGE3D` struct itself.

**Source**: `smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`) (`SaveFile`),
`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`) (`LoadFile`).
Magic string: `static char *szSMDFileHeader = "SMD Stage data Ver 0.72"` at
`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`).

### `smSTAGE3D` / `smSTAGE3D_FILE32` — 262260 bytes

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `Head` | `uint32_t` | Set to `FALSE` (0) when saving. Overwritten after load by re-init. |
| 4 | `StageArea[256][256]` | `uint32_t[256][256]` | 262144-byte pointer grid — one `WORD*` per 64x64-unit zone cell. Old files contain pointer markers; the current writer zeroes this grid and the loader rebuilds it from geometry. |
| 262148 | `AreaList` | `uint32_t` (ptr) | Runtime pointer, ignored. |
| 262152 | `AreaListCnt` | `int32_t` | Count of populated area cells. |
| 262156 | `MemMode` | `int32_t` | Memory allocation mode. |
| 262160 | `SumCount` | `uint32_t` | Visibility check counter. |
| 262164 | `CalcSumCount` | `int32_t` | Frame sum counter for deferred updates. |
| 262168 | `Vertex` | `uint32_t` (ptr) | Legacy vertex pointer slot, ignored. It is NOT the texture relocation base. |
| 262172 | `Face` | `uint32_t` (ptr) | Original base of `smSTAGE_FACE[]`. |
| 262176 | `TexLink` | `uint32_t` (ptr) | **Original base of `smTEXLINK[]`** — essential for pointer fixup of `lpTexLink` in faces. |
| 262180 | `smLight` | `uint32_t` (ptr) | Original base of `smLIGHT3D[]`. |
| 262184 | `smMaterialGroup` | `uint32_t` (ptr) | Ignored on load. |
| 262188 | `StageObject` | `uint32_t` (ptr) | Ignored on load; the historical `LoadFile` allocated `new smSTAGE_OBJECT`. Native import does not construct game props. |
| 262192 | `smMaterial` | `uint32_t` (ptr) | Ignored on load; set to `smMaterialGroup->smMaterial` after load. |
| 262196 | `nVertex` | `int32_t` | Vertex count — **determines array sizes read from file**. |
| 262200 | `nFace` | `int32_t` | Face count. |
| 262204 | `nTexLink` | `int32_t` | TexLink count. |
| 262208 | `nLight` | `int32_t` | Light count. |
| 262212 | `nVertColor` | `int32_t` | Number of per-vertex colour inputs. |
| 262216 | `Contrast` | `int32_t` | Global lighting contrast (default 300, `smType.h` (removed; now `src/core/GameUnits.h`)). |
| 262220 | `Bright` | `int32_t` | Global lighting brightness (default 160, `smType.h` (removed; now `src/core/GameUnits.h`)). |
| 262224 | `VectLight` | `POINT3D` (12 bytes) | Directional light vector for vertex shading. |
| 262236 | `lpwAreaBuff` | `uint32_t` (ptr) | Legacy area-buffer pointer slot, ignored; SetupPolyAreas builds a native int buffer. |
| 262240 | `wAreaSize` | `int32_t` | Serialized legacy area size; the current loader recomputes runtime area storage. |
| 262244 | `StageMapRect[4]` | `int32_t[4]` | RECT (left, top, right, bottom) bounding the stage in world units. Copied into the runtime stage bounds. |

`static_assert(sizeof(smSTAGE3D_FILE32) == 262260)` — `smFileFormat.h` (removed; now `src/smLib3d/src/ImportVersion1.cpp`).

### Stage Vertex — `smSTAGE_VERTEX` / `smSTAGE_VERTEX_FILE32` — 28 bytes

| Field | Type | Meaning |
|---|---|---|
| `sum` | `uint32_t` | Visibility/culling checksum; updated per frame. |
| `lpRendVertex` | `uint32_t` (ptr) | Runtime render vertex pointer, ignored on load. |
| `x, y, z` | `int32_t[3]` | World position (fixed-point * 256). **Y and Z are swapped** vs. the original ASE file: `engine_y = ase_z`, `engine_z = ase_y`. |
| `sDef_Color[4]` | `int16_t[4]` | Base RGBA vertex colour as 16-bit signed integers. |

`static_assert(sizeof(smSTAGE_VERTEX_FILE32) == 28)`.

### Stage Face — `smSTAGE_FACE` / `smSTAGE_FACE_FILE32` — 28 bytes

| Field | Type | Meaning |
|---|---|---|
| `sum` | `uint32_t` | Per-face visibility checksum. |
| `CalcSum` | `int32_t` | Computed sum for deferred shading. |
| `Vertex[0..2]` | `uint16_t[3]` | Vertex indices A, B, C. |
| `Vertex[3]` | `uint16_t` | Material index (same material-slot scheme as model faces). |
| `lpTexLink` | `uint32_t` (ptr) | Pointer to `smTEXLINK`. Fixed up using `TexLink - smSTAGE3D_FILE32.TexLink` delta. |
| `VectNormal[4]` | `int16_t[4]` | Precomputed face normal `(nx, ny, nz, unused)`. Copied to runtime stage faces. |

`static_assert(sizeof(smSTAGE_FACE_FILE32) == 28)`.

### Stage Light — `smLIGHT3D` — 28 bytes

| Field | Type | Meaning |
|---|---|---|
| `type` | `int32_t` | Light type flags: `smLIGHT_TYPE_NIGHT (0x1)`, `smLIGHT_TYPE_LENS (0x2)`, `smLIGHT_TYPE_PULSE2 (0x4)`, `SMLIGHT_TYPE_OBJ (0x8)`, `smLIGHT_TYPE_DYNAMIC (0x80000)`. |
| `x, y, z` | `int32_t[3]` | World position (fixed-point * 256, Y/Z swapped as with vertices). |
| `Range` | `int32_t` | Attenuation radius (fixed-point * 256). |
| `r, g, b` | `int16_t[3]` | RGB colour as 16-bit values (0-255 range typical). |

Layout size: `smLIGHT3D = 28 bytes`.

**Note**: `smLIGHT3D` is only 26 bytes of data (4+12+4+6) but the struct is 28 due to
2 bytes of padding after `b`. Verify alignment with `static_assert`.

### Area / Zone Data (Stage Only)

After the lights, the stage file contains a sparse grid of face lists. The
`smSTAGE3D::StageArea[256][256]` grid partitions the map into 64x64-unit cells (each cell
index is `world_coord >> 6`). For each non-null cell `StageArea[x][z]`:

```
[int32_t slen]          number of WORD entries in the face list (count field + indices)
[WORD * slen]           face index list; WORD[0] is the face count, WORD[1..] are indices
```

The current loader does **not consume this trailer**. It clears StageArea and
calls SetupPolyAreas after loading vertices, faces, links and lights. Runtime
area lists use int entries, not WORD entries. The serialized pointer grid is
never dereferenced and current SaveFile initializes it to zero.

The writer still emits a legacy trailer by iterating z (cnt2) outside x (cnt),
writing only non-null runtime cells. It converts the count and face indices to
WORD and saturates values above 65535 to 65535. Thus this trailer is not a
lossless representation of a large current runtime grid. Loading reconstructs
the grid from geometry instead of relying on that lossy trailer.

The current writer's zero pointer grid also means an external old reader cannot
assume the old nonzero-cell markers describe the following trailer. This is a
compatibility boundary, not an invitation to copy runtime pointers back to disk.

**Source**: smSTAGE3D::SaveFile, LoadFile and SetupPolyAreas in
`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`).

---

## Coordinate System and Axis Conventions

Gameplay uses Y as height. ASE stage import exchanges the second and third
coordinates; model transformation also has explicit axis exchanges. Preserve the
actual mappings below instead of inferring an axis convention from an extension:

```
// ASE (x, y_ase, z_ase)  →  engine stores (x, z_ase, y_ase)
// i.e. engine.y = ase.z (height), engine.z = ase.y (depth)
```

When reading back stage vertices for rendering or conversion:

```cpp
// Inverse axis mapping for an external stage exporter
v.x / fONE,   // ASE x  = engine x
v.z / fONE,   // ASE y  = engine z
v.y / fONE    // ASE z  = engine y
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
// Recover the source texture coordinate using the same model convention.
```

---

## Pointer Fixup on Load

Both object and stage readers use FileTexLinkIndex on four-byte values from
the disk record. Native smTEXLINK contains host pointers and may have a different
stride; its sizeof must never appear in the disk relocation calculation.

```text
if stored == 0 or base == 0 or stored < base: unresolved
byteOffset = stored - base
if byteOffset % 32 != 0: unresolved
index = byteOffset / 32
if index >= nTexLink: unresolved
otherwise: runtimePointer = runtimeTexLinks + index
```

Unresolved references become null; these cases do not themselves reject the
entire file. Both face.lpTexLink and link.NextTex use this rule. hTexture is
cleared and material texture registration supplies runtime texture state.

Current writers use kFileTexLinkBase = 0x10000000 and encode a non-null link as:

```text
diskPointer = 0x10000000 + runtimeElementIndex * 32
```

For example, link index 2 is encoded as 0x10000040. With a three-link array,
0x10000040 resolves to index 2, 0x10000060 is out of range, 0x10000001 is
misaligned, and zero is null. Older actual-address bases remain readable if
their differences satisfy the same index rules.

The writer computes the index by subtracting native pointers belonging to the
same array. It assumes its runtime inputs are valid; it is not an untrusted
pointer validator. Reader range checks do not detect linked-list cycles, so a
successfully relocated cycle is not proof of safe downstream traversal.

Other disk pointer slots are not treated as generic relocations. Parent pointers
are rebuilt by node names, physique entries by skeleton name lookup, arrays by
allocation, and stage spatial cells by SetupPolyAreas.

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
| `LoadFile` | `int LoadFile(char *szFile, char *szNodeName=0)` | Opens the SMD, reads header and ObjInfo table, loads materials, then calls `smOBJ3D::LoadFile` for each object. Both modes seek descriptor offsets. Named mode loads the first case-insensitive match without LinkObject; full mode calls LinkObject at the end. Sets `TmParent = smASE_GetPhysique()`. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `SaveFile` | `int SaveFile(char *szFile)` | Computes sizes, builds ObjInfo table, writes header + ObjInfo + materials + all object blobs sequentially. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `LinkObject` | `int LinkObject()` | Resolves `NodeParent` strings to `pParent` pointers (case-insensitive), then rebuilds `TmSort[]` as topological order (root objects first, then children breadth-first). `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `SetFrame` | `int SetFrame(int frame, SMotionStEndInfo *lpFrameInfo)` | If `TmParent` is set: calls `TmParent->TmAnimation(frame, ...)` for the bone skeleton, then copies parent `mWorld` to child objects. Otherwise calls own `TmAnimation`. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `TmAnimation` | `int TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo*)` | Walks `TmSort` order calling `smOBJ3D::TmAnimation` on each. Caches last frame/angle for skip. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `ReformTM` | `int ReformTM()` | Called after ASE import; applies `Tm` to each vertex so vertices are in bind-pose world space. Calls `SetGNormals()` first. |
| `ReformPhysique` | `int ReformPhysique()` | Applies bone `Tm` to skinned mesh vertices. Sets `MaxFrame = TmParent->MaxFrame`. |
| `LinkParentObject` | `int LinkParentObject(smPAT3D *patParent, smOBJ3D *objParent=0)` | Sets `TmParent` and sets `pParent` on all child objects to `objParent`. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |

### `smOBJ3D`

Represents a single mesh node.

| Method | Signature | Behavior |
|---|---|---|
| `GetSaveSize` | `int GetSaveSize()` | Returns total blob size: `sizeof(smOBJ3D_FILE32) + 24*nVertex + 36*nFace + 32*nTexLink + 20*TmRotCnt + 16*TmPosCnt + 16*TmScaleCnt + 64*TmRotCnt + (Physique ? 32*nVertex : 0)`. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `LoadFile` | `int LoadFile(HANDLE hFile, smPAT3D *PatPhysique)` | Reads smOBJ3D_FILE32 (retains its TexLink relocation base), allocates and reads all arrays, performs pointer fixup, resolves bone names if `Physique && PatPhysique`. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `TmAnimation` | `int TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo*)` | Looks up keyframes using `GetTmFrameRot/Pos/Scale`, interpolates via `GetRotFrame`/`GetPosFrame`/`GetScaleFrame`, builds `TmResult` (float matrix). Then computes `mWorld`/`mLocal` by concatenating with parent. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `WorldForm` | `int WorldForm()` | Transforms all vertices using `Physique[v]->mWorld` (skinned) or `mWorld` (rigid), outputting to `smWorldVertex[]`. Note engine Y/Z swap in output. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `GetRotFrame` | `int GetRotFrame(smFMATRIX &gmat, smFMATRIX *PrevRot, smTM_ROT *tmRot, int frame, SMotionStEndInfo*)` | SLERP rotation interpolation. See Animation section below. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `GetPosFrame` | `int GetPosFrame(float &x, float &y, float &z, smTM_POS *tmPos, int frame)` | Linear interpolation of position. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |
| `GetScaleFrame` | `int GetScaleFrame(int &x, int &y, int &z, smTM_SCALE *tmScale, int frame)` | Fixed-point linear interpolation of scale. `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`). |

### `smSTAGE3D`

Map geometry container.

| Method | Signature | Behavior |
|---|---|---|
| `LoadFile` | `int LoadFile(char *szFile)` | Reads header, 262260-byte class struct, materials, then four arrays sequentially, performs disk-stride TexLink relocation, then rebuilds the area grid. `smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`). |
| `SaveFile` | `int SaveFile(char *szFile)` | Writes header with incorrect `MatFilePoint`, then FILE32 record, then materials, then geometry arrays, then area grid. `smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`). |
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
// `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) (GetRotFrame)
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

`D3DMath_QuaternionSlerp` is defined in `smmatrix.cpp` (removed; now `src/core/GameMath.cpp`). It is true SLERP
(spherical linear interpolation with `acos`-based theta computation).

This means `TmRot[i].x/y/z/w` stores the **delta quaternion** for the rotation change from
the preceding key to key `i`, NOT an independent absolute rotation. The interval beginning at cnt uses the delta at cnt+1. `TmPrevRot[i]` stores the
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
produce its own `TmResult`. See `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`).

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

**Source**: `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`).

---

## Client vs. Server Differences (`#ifdef`)

The SMD/SMB loading code is **shared between client and server** and compiled with no
`#ifdef _W_SERVER` guards in the parser path itself. The primary difference is the texture limit:

```cpp
// `smType.h` (removed; now `src/core/GameUnits.h`)
#ifdef _W_SERVER
#define MAX_TEXTURE  8000
#else
#define MAX_TEXTURE  5000
#endif
```

Material loading has an explicit smMATERIAL_TEXTURE_LOAD_MODE. In RenderResources
mode it registers texture handles; other modes still parse and validate filename
blobs but return null texture handles. This separates headless geometry loading
from render resource creation. Stage geometry remains needed for collision
queries (GetHeight, CheckSolid, CheckNextMove). GPU rendering is provided by the
Vulkan backend, not by serialized DirectDraw resources.

---

## Non-Obvious Gotchas

1. **Disk size is not native size.** The FILE32 records fix four-byte pointer
   slots even on x64. TmPrevRot is read and written as float matrices; GetSaveSize
   counts smMATRIX bytes, which happens to equal smFMATRIX (64). This equal byte
   count does not make integer and float matrix values interchangeable.

2. **Skeleton naming is a lookup convention, not a new disk format.** Bip-prefixed
   names are common, but physique loading resolves the recorded name through
   GetObjectFromName. A missing name can leave a null binding; the loader does
   not require every name lookup to succeed.

3. **`smDFILE_HEADER.MatFilePoint` is wrong in stage files.** `smSTAGE3D::SaveFile` sets
   `MatFilePoint = sizeof(smDFILE_HEADER) = 556`, but then writes `smSTAGE3D` (262260 bytes)
   before the material block. The actual material byte offset is 262816.
   `smSTAGE3D::LoadFile` ignores `MatFilePoint` entirely, reading the material block
   sequentially after the class struct. (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`) sets the bad
   value; `smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`) reads sequentially.)

4. **`smOBJ3D.Head` must be `0x41424344` before `SaveFile`**, OR-ed with
   `OBJ_HEAD_TYPE_NEW_NORMAL (0x80000000)`. `SaveFile` hardcodes this
   (`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)). Old files without the `0x80000000` flag use
   `mLocal` for normals; new files use `mWorld`.

5. **The `smFACE.t[3]` UV fields are dead weight.** The runtime engine never reads them;
   all UV data comes from the `TexLink` chain. They appear to be a vestige of an earlier
   pre-TexLink format. They occupy bytes 8-31 of each `smFACE_FILE32` struct (24 bytes of padding
   essentially).

6. **Max 128 objects per `smPAT3D`** (`obj3d[128]` array, `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)).
   `AddObject` returns `FALSE` when `nObj3d >= 128`. The current pattern loader rejects an ObjCounter outside 0..128 before
   reading descriptors.

7. **`smPAT3D::TmSort[128]` is `BYTE`, not `int`**. Initialized to `{0,1,2,...,127}` by
   `Init()`. `LinkObject()` rebuilds it. If `LoadFile` loads a single named node
   (`szNodeName` param non-null), `LinkObject()` is **not** called; `TmSort` stays as
   `{0,1,...}` with only one valid entry. This matters for skinned characters.

8. **The stage area grid uses `StageArea[col][row]`**, indexed as `StageArea[x >> 6][z >> 6]`.
   The writer loop order is `cnt2` (outer, row/z) then `cnt` (inner, col/x):
   `StageArea[cnt][cnt2]`. The pointer values stored in the file are never valid on load;
   SetupPolyAreas rebuilds the current grid from loaded faces.

9. **`GetRotFrame` uses SLERP from `(0,0,0,0)` not from the previous keyframe's quaternion.**
   The "from" quaternion is always zero. The semantic meaning is: the interval `[TmRot[i].frame, TmRot[i+1].frame]` uses the delta quaternion
   stored in TmRot[i+1].
   `TmPrevRot[i]` pre-computes the cumulative absolute rotation at keyframe `i`. The
   interpolated result is `PrevRot[cnt] * matFromQuat(SLERP(0, delta, alpha))`.

10. **Full-model loads honor every object descriptor offset.** Length is checked
    against the remaining file and consumption is checked against the declared
    object range. The reader does not require descriptors to be sorted or
    non-overlapping and does not require consumption to equal Length.

11. **Material records and name blobs are interleaved.** Reading all 320-byte
    material records first and all names afterward desynchronizes the stream.

12. **Stage trailers are not authoritative.** The active reader succeeds without
    restoring the serialized area grid; an external tool should rebuild it or
    explicitly support the relevant legacy writer convention.

---

## Reader validation, failure effects, and writer limitations

### Historical bounded file access

The following helper and group/object/stage sequences describe the removed
readers. The current reader is `ImportVersion1.cpp`, using `detail::Bytes`
and `ImportBudget` from `ImportSupport.h`: each slice checks offset and remaining
size before access, scalars decode little-endian bytes explicitly, and the
shared budget checks element counts and accumulated allocation claims.
`FileIO.cpp` bounds input file size according to `Limits` before reading.
Native readers construct a local asset, validate it and return it by value;
failure throws `smLib3d::Error`. They do not mutate existing runtime models.
Current publication and its independent failure/backup semantics are specified
in [the V2 loading reference](smd-smb-v2-format.md).

LegacyBinaryReader records the complete file length and restores the original
file position when constructed. It rejects invalid handles and files above
1 GiB. Read requires the requested byte count to fit in the remaining file and
requires the underlying ReadFile call to return exactly that many bytes. A
zero-byte read is permitted. Seek rejects offsets beyond EOF.

Array<T> limits count to 1 GiB / sizeof(T), checks multiplication against the
remaining bytes before allocation, then reads the complete array. This is a
per-array/file budget, not a cumulative process-memory guarantee. Native arrays
plus temporary FILE32 vectors can coexist during conversion.

Errors are exceptions inside the helper. Public model/material/stage readers
catch exceptions, log context and return their respective failure values.
LegacyFileHandle closes a valid file on scope exit.

### Pattern reader sequence

1. Acquire the recursive LegacyLoadMutex, close the previous pattern and Init.
2. Read the 556-byte header and validate the model signature.
3. Check ObjCounter in 0..128, TmFrameCounter in 0..32 and MatCounter in 0..5000.
4. Read the object descriptor array and copy frame tables.
5. When MatCounter is nonzero, load a material group immediately after the
   descriptors. The group's own MaterialCount drives that block; header/group
   count equality is not explicitly required here.
6. Remember the end of this metadata/material section as firstObject.
7. For each visited descriptor, require a terminated 32-byte name, an offset
   at or after firstObject, Length >= 2236, and a file-bounded range.
8. Seek the descriptor offset. In named mode, skip nonmatching bodies; descriptor
   validation still happens for descriptors visited before the selected one.
9. Load the selected object using the global physique pattern. Require success,
   consumption no greater than ObjFilePoint + Length, and material indices in
   range when a material group exists.
10. Transfer object ownership into the pattern. Named mode stops after the first
    case-insensitive match; absent requested names fail.
11. Full mode links the object hierarchy; named mode does not. Set TmParent to
    the physique pattern and return TRUE.

The object is temporarily owned by unique_ptr until accepted. Pattern failure
calls Close and Init again, so it does not retain either a partial result or the
previous successful pattern. Loading is not a transactional replacement.

### Object checks and unresolved data

| Input | Implemented condition or effect |
| --- | --- |
| Vertex, face, texture-link and each key count | Signed count must be 0..8,000,000 |
| TmFrameCnt | 0..32 |
| NodeName and NodeParent | NUL required within each 32-byte array |
| Active channel range | PosCnt >= 0; either empty with PosNum=-1, or nonnegative PosNum with PosNum+PosCnt inside the corresponding key array |
| Face corner indices | All three must be less than nVertex |
| Material index | Checked by enclosing pattern loader when a material group exists |
| TexLink references | Invalid base, alignment or index becomes null |
| Physique names | Every 32-byte entry must be terminated, even without a supplied skeleton |
| Missing skeleton | Consume the name table, but do not allocate native Physique pointers |
| Missing bone within a supplied skeleton | Lookup can return null; no explicit rejection at this point |
| Serialized capacities | Runtime MaxVertex/MaxFace become actual loaded counts |
| Serialized parent/array pointers | Not dereferenced; rebuilt or allocated |

smOBJ3D::LoadFile returns 1 on success and -1 on a caught failure. It can have
partially assigned/allocated state when it fails; the enclosing pattern's
temporary ownership is important for cleanup. It is not a "leave destination
unchanged" API.

The checks do not establish that float values are finite, key ticks are strictly
ordered, parent relationships are acyclic, or TexLink chains are acyclic.
Do not document those as guarantees without adding corresponding validation.

### Native stage reader and writer

`ImportVersion1.cpp::ReadStage` consumes the 556-byte file header and the
262260-byte stage record, then materials and the vertex, face, texture-link and
light streams sequentially. It ignores the historically incorrect
`MatFilePoint`. Counts at record offsets 262196/262200/262204/262208 select
28/28/32/28-byte records respectively. Bounded byte slices reject truncation;
import allocation budgets and final `Validate` apply independently of the
historical 8-million-count guard. Texture links use the recorded 32-bit base
and disk stride, with bounds and chain validation. No serialized pointer is
dereferenced and no old runtime stage is instantiated.

The decoder expands corners into native indexed geometry, preserves signed
vertex colors, and stores inward Q15 face planes separately from normalized
outward shading normals. The stage rectangle comes from offsets
262244/262248/262252/262256; its Y bounds include all source vertices, even
unreferenced ones. Material references must be in range when a material table
exists; an absent table produces `NoIndex` material bindings. Serialized area
markers/tail lists are not the runtime grid and are not required or validated
after the consumed light stream. The game reconstructs its grid from geometry.

Decoding returns an owned `Asset` or throws `smLib3d::Error`; publication into a
game `Stage` occurs only after collision construction succeeds. A failed reset
preserves the previous stage. The writer is the version-2 encoder and atomic
file publication API; there is no active writer for old stage 0.72/0.73 files.
See [version-2 format](smd-smb-v2-format.md) for its separate field order,
versions, bounds, ownership and publication failure semantics.

### Historical stage reader sequence

The stage reader takes the same recursive load lock and closes previous stage
state before attempting the read. It checks the stage signature and header
material count, then consumes the 262260-byte fixed record. Each of nVertex,
nFace, nTexLink, nLight and nVertColor must be in 0..8,000,000.

Materials precede geometry. Vertex render pointers are cleared; face corners are
checked against nVertex. Every stage face requires a material group and a
material index below its count (unlike the conditional model-material check).
Texture links are relocated using the frozen disk stride, lights are read, and
a new smSTAGE_OBJECT was allocated. SetupPolyAreas constructed runtime spatial
indices, then CalcSumCount increments.

Failure calls Close and returns FALSE; success returns TRUE. Old stage state is
not preserved. Header object/frame metadata is not a model descriptor table in
this family. The reader does not require exact EOF after the light array.

### Writer behavior and compatibility

Current writers construct zero-initialized FILE32 records and explicitly copy
scalar/array fields. Unused pointer slots are zero; texture-link base and
references use the synthetic base, and object Physique is a presence flag.
SaveFile forces the object's Head normal-mode flag.

The file APIs use OPEN_ALWAYS, not an atomic replace protocol. Existing longer
files can retain trailing bytes after a shorter rewrite. Stage header fields
not explicitly assigned are not a canonical zero-filled metadata contract.
Object/material save return values accumulate WriteFile success values rather
than reporting the sum of bytes transferred; the enclosing pattern/stage writers
do not provide comprehensive short-write rollback.

A tool producing assets should write to a separate output, verify byte counts
and reload it before replacing a valuable original. Do not infer writer safety
or old-client compatibility merely because the current reader accepts a file.

## Exact offsets for array element records

Offsets below are relative to one element, not the beginning of the file.
The 2236-byte object and 262260-byte stage tables above describe their headers.

| Record | Offset | Width | Field |
| --- | ---: | ---: | --- |
| smVERTEX | 0 | 12 | x, y, z: three int32 |
| smVERTEX | 12 | 12 | nx, ny, nz: three int32 normal endpoints |
| smFACE_FILE32 | 0 | 6 | v[0..2]: three uint16 vertex indices |
| smFACE_FILE32 | 6 | 2 | v[3]: uint16 material index |
| smFACE_FILE32 | 8 | 24 | t[3]: three pairs of float32 |
| smFACE_FILE32 | 32 | 4 | lpTexLink relocation |
| smTEXLINK_FILE32 | 0 | 12 | u[3]: float32 |
| smTEXLINK_FILE32 | 12 | 12 | v[3]: float32 |
| smTEXLINK_FILE32 | 24 | 4 | hTexture placeholder |
| smTEXLINK_FILE32 | 28 | 4 | NextTex relocation |
| smSTAGE_VERTEX_FILE32 | 0 | 4 | sum |
| smSTAGE_VERTEX_FILE32 | 4 | 4 | lpRendVertex placeholder |
| smSTAGE_VERTEX_FILE32 | 8 | 12 | x, y, z: int32 |
| smSTAGE_VERTEX_FILE32 | 20 | 8 | sDef_Color[4]: int16 |
| smSTAGE_FACE_FILE32 | 0 | 4 | sum |
| smSTAGE_FACE_FILE32 | 4 | 4 | CalcSum |
| smSTAGE_FACE_FILE32 | 8 | 6 | Vertex[0..2]: uint16 |
| smSTAGE_FACE_FILE32 | 14 | 2 | Vertex[3]: uint16 material index |
| smSTAGE_FACE_FILE32 | 16 | 4 | lpTexLink relocation |
| smSTAGE_FACE_FILE32 | 20 | 8 | VectNormal[4]: int16 |
| smLIGHT3D | 0 | 4 | type |
| smLIGHT3D | 4 | 12 | x, y, z: int32 |
| smLIGHT3D | 16 | 4 | Range |
| smLIGHT3D | 20 | 6 | r, g, b: int16 |
| smLIGHT3D | 26 | 2 | alignment padding |
| smTM_ROT | 0 | 4 | frame: int32 |
| smTM_ROT | 4 | 16 | x, y, z, w: float32 |
| smTM_POS | 0 | 4 | frame: int32 |
| smTM_POS | 4 | 12 | x, y, z: float32 |
| smTM_SCALE | 0 | 4 | frame: int32 |
| smTM_SCALE | 4 | 12 | x, y, z: int32 |
| smFRAME_POS | 0 | 4 | StartFrame |
| smFRAME_POS | 4 | 4 | EndFrame |
| smFRAME_POS | 8 | 4 | PosNum |
| smFRAME_POS | 12 | 4 | PosCnt |

### Worked size example

For an object with 3 vertices, 1 face, 1 texture link, 2 rotation keys, no
position/scale keys, and a physique name for each vertex:

```text
2236 + 3*24 + 1*36 + 1*32 + 2*20 + 0*16 + 0*16 + 2*64 + 3*32
= 2640 bytes
```

This is the object descriptor Length for a tightly serialized body, independent
of host pointer size. The material section and 556-byte file header are not part
of that object Length.

### Verification targets for format changes

Inspect the registered tests and their fixtures rather than assuming every test
source is enabled on every platform. Relevant sources include
LegacyAssetCompatibilityTests.cpp, LegacyPatternTests.cpp and MaterialOwnershipTests.cpp.

A format change should cover text/binary signatures; truncated headers/arrays;
negative/excessive counts; named and full offset-based loads; invalid, misaligned
and cyclic links; empty/unterminated material names; one-pair compatibility cases;
missing skeleton/bone names; float/keyframe edge cases; stage area rebuilding;
and load-save-load preservation of each semantic field. Cases not rejected by
the current implementation must be identified as limitations, not silently
reported as tested protections.

## Cross-References

- For the ASE import pipeline that **produces** SMD files: `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) —
  `smASE_Read`, `smASE_ReadBone`, `smSTAGE3D_ReadASE`.
- For the rendering pipeline that **consumes** SMD data: `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`),
  `smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)::DrawStage`.
- For fixed disk records and supported signatures: `smFileFormat.h` (removed; now `src/smLib3d/src/ImportVersion1.cpp`).
- For bounded reads and allocation budgets: `src/smLib3d/src/ImportSupport.h`, `src/smLib3d/src/FileIO.cpp`.
- Removed smtoase/smrender trees are not the current build or format authority.
- For game-level usage of models (character loading, motion system): `src/game/actors/character.cpp` and
  `src/assets/models/ModelMetadata.h` (`smMODELINFO`, `smMOTIONINFO`).
- For material script decoding and stage object props: `src/smLib3d/src/ImportAse.cpp`,
  `src/game/world/StageObjects.h`.
- For matrix math utilities (SLERP, quaternion-to-matrix, fixed/float conversions):
  `src/core/GameMath.cpp`, `src/core/GameMath.h`.
