# ASE ↔ SMD/SMB Conversion Pipeline

## Purpose

This document covers the full round-trip between 3ds Max ASCII Scene Export (`.ase`) files and the Priston Tale engine's binary model formats (`.smd`/`.smb`). It describes:

1. **ASE → SMD/SMB import** — how the live engine (`smLib3d`) reads `.ase` text files, applies coordinate-space transforms, bakes UV parameters, and writes binary `.smd`/`.smb` caches.
2. **SMD/SMB → ASE export** (`smtoase` tool) — the reverse converter that reconstructs `.ase` from the binary dump, reverting all engine-side transforms.
3. **smrender viewer** — a standalone Win32 viewer that reuses `smLib3d` to load and render `.smd`/`.smb` files directly.

The original disk ABI originates in 32-bit VC++ layouts. The current engine
decodes their fixed-width fields explicitly and converts them to native assets;
it writes the portable version-2 format instead of native C++ object layouts.
See [SMD/SMB format](smd-smb-format.md) for every disk offset and validation rule.

### Current versus historical tool scope

The live importer is in `src/smLib3d/`. The former `src/smtoase/` and
`smrender/` directories are not present in this checkout. Their detailed
export algorithms, command-line options and viewer behavior remain below as
**historical interoperability references**, not installed tools or current
build targets. Do not assume a prebuilt smtoase executable or a copied viewer
engine exists, and do not use a former viewer copy to establish current parser
behavior.

| Current source | Contract |
|---|---|
| `src/smLib3d/src/ImportAse.cpp` | Active native ASE parsing, mesh/UV/material import, hierarchy and animation |
| `src/smLib3d/src/ImportVersion1.cpp` | Explicit byte decoding of original SMD/SMB into native assets |
| `src/smLib3d/src/Library.cpp` | Import roles, dependency resolution, native cache validation and atomic publication |
| `src/smLib3d/src/Animation.cpp` | Native skeleton composition, first-source authoring references and source motion ranges |
| `tests/LegacyModelFixtures.h` | Frozen FILE32 object/material/stage records used to construct compatibility fixtures; not a runtime serialization dependency |
| `src/smLib3d/src/ImportSupport.h` | Bounded little-endian byte views and import allocation budgets |
| `src/smLib3d/src/Pose.cpp` | Native immutable model ownership, per-instance hierarchy/animation evaluation and skinning |
| `src/game/world/Stage.cpp` | Native stage ownership and Q8 spatial/collision projection |
| `src/presentation/effects/controllers/HoEffectResMgr.cpp` | Effect mesh/bone load integration |

The native APIs, V2 byte layout, UV stream count rules and publication behavior
are detailed in [the version-2 reference](smd-smb-v2-format.md). Game model and
stage loading uses the native path. The old `smRead3d.cpp`/`smObj3d.cpp`,
`smOBJ3D`/`smPAT3D` and shared physique state are removed. Their source algorithms
below remain historical decoding/evaluation references, not callable APIs.

INI-driven composition uses the native `FirstSourceReference` policy: the first
occurrence of a joint supplies its reference data and subsequent source files
contribute motion channels in declaration order. This differs from general
`MatchingBind` merging, which rejects incompatible parents and bind matrices.
The [motion-list contract](smd-smb-v2-format.md#priston-motion-list-composition)
specifies static-source durations, one-based INX selection, short-channel
bracketing and the independent version-1 decoding rule. `smModelDecode` creates
and saves the target native SMB only when that target is absent; body loading
then consumes its hierarchy, animation and source range table.

For an external skeleton, both ASE and FILE32 import keep mesh-owned data in
the SMD and bone hierarchy/shared motion in the SMB. The native writer records
a relative SMB path and bone-name palette, not a copy of its animation keys.
Import-time inverse-bind rebasing uses the resolved SMB; reload binds by name
through the same native loader. Combined self-contained ASE and GLB assets keep
their own rigs. This contract is common to players, NPCs, monsters and effects;
it does not change INX motion selection or startup preload membership.

The `F_*` names below are historical converter aliases. Their specified byte
sizes describe the original disk family, not `sizeof(smLib3d::Asset)` or the
removed `smOBJ3D`/`smSTAGE3D` runtime classes.

---

## Historical Key Files

| Path | Role |
|---|---|
| `smtoase.cpp` (removed) | SMD/SMB → ASE converter (standalone tool, ~1156 lines) |
| `smd_format.h` (removed) | Binary layout structs with `static_assert` size validation |
| `src/smtoase/README.md` | smtoase user guide (Portuguese) |
| `src/smtoase/build.bat` | Visual Studio build script (x86/x64, release/debug) |
| `src/smtoase/smtoase.exe` | Pre-built converter binary |
| `src/smtoase/jiwoo.skin.ms` | Example generated MAXScript Skin assignment for `jiwoo` character |
| `src/smtoase/ArmBeetle.ase` | Example ASE (monster) |
| `src/smtoase/dk.ase` | Example ASE (character) |
| `src/smtoase/itor122_meu.ase` | Example ASE (character) |
| `src/smtoase/jiwoo.ase` | Example ASE (character) |
| `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) | **Engine ASE import** — `smASE_Read`, `smASE_ReadBone`, `smSTAGE3D_ReadASE`, material parser (3332 lines) |
| `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | Declarations for `smASE_Read`, `smASE_SetPhysique`, `smSTAGE3D_ReadASE`, script constants |
| `smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`) | `smOBJ3D::ReformTM`, `smOBJ3D::ReformPhysique`, `smPAT3D::SaveFile/LoadFile` (3047 lines) |
| `smObj3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`) | `smOBJ3D`, `smPAT3D` class declarations |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Core types: `smMATRIX`, `smVERTEX`, `smFACE`, `smTEXLINK`, `smTM_ROT`, etc. Fixed-point constants |
| `smmatrix.cpp` (removed; now `src/core/GameMath.cpp`) | Matrix math implementations: `smMatrixInvert`, `smMatrixMult`, quaternion converters (978 lines) |
| `smmatrix.h` (removed; now `src/core/GameMath.h`) | Matrix math declarations |
| `smrender/main.cpp` | smrender Win32 viewer: loads SMD/SMB via engine, orbit camera, stage support (491 lines) |
| `smrender/glue.cpp` | Stub symbols the engine expects from the game (window handle, key buffer, etc.) |
| `smrender/README.md` | smrender build and usage guide (note: roadmap section is outdated vs. actual code) |
| `src/presentation/effects/controllers/HoEffectResMgr.cpp` | Effect system calling `smASE_SetPhysique`/`smASE_ReadBone`/`smASE_Read` |

The former smrender copy is historical only; parser equivalence with that copy
must not be assumed for the current engine. The preceding tool-path rows retain
the original package layout for interoperability context.

---

## Fixed-Point Arithmetic Convention

All engine integer coordinates and matrices use **fixed-point with scale factor 256** (`fONE = 256`, `FLOATNS = 8`), meaning the real-world value is `stored_int / 256`. This applies to:

- `smVERTEX.x/y/z` — position components
- `smVERTEX.nx/ny/nz` — normal components (same scale after `ReformTM`)
- `smMATRIX._ij` — ALL matrix cells including both rotation rows AND translation row (`_41/_42/_43`)
- `smTM_SCALE.x/y/z`
- `F_MATRIX.m[i]` in `smd_format.h`

Corresponding constant in `smd_format.h`: `SM_FONE = 256.0` (used by `smtoase` for conversion to float).

The matrix layout is row-major, row-vector convention (`v * M`):
- `_11/_12/_13/_14` = row 0 (first basis vector / X-axis)
- `_21/_22/_23/_24` = row 1 (second basis vector / Y-axis)
- `_31/_32/_33/_34` = row 2 (third basis vector / Z-axis)
- `_41/_42/_43/_44` = row 3 (translation)

---

## Binary Format Overview (smd_format.h)

Both file families start with a 24-byte signature field. The usual signatures
are ASCII; an additional exact binary model signature is accepted by the live
reader (see the format reference). Frozen 32-bit pointer fields are placeholders
or relocation values, never usable process addresses. Older files contain
original address-like values; the current writer uses a synthetic TexLink base
and clears unused pointer slots. Current native objects are not written verbatim.

| Magic (first 24 bytes) | Type | File extension(s) |
|---|---|---|
| `SMD Model data Ver 0.62` | Character/object model | `.smd`, `.smb` |
| `SMD Stage data Ver 0.72` / `0.73` | Map/terrain stage; current writer emits 0.72 | Commonly `.smd`; signature determines family |

### Model (`SMD Model data`) Layout

```
[F_DFILE_HEADER]           — 556 bytes
[F_DFILE_OBJINFO * n]      — 40 bytes each; n = ObjCounter
[F_MATERIAL_GROUP]         — 88 bytes, at offset MatFilePoint
repeat MaterialCount times:
    [F_MATERIAL]           — 320 bytes
    [int32 strLen]         — byte count of this material's string block
    [string block]         — (diffuse_path, alpha_path) pairs for static textures,
                             then animation pairs; each string is NUL-terminated
[F_OBJ3D * n]              — 2236 bytes each; offset given by F_DFILE_OBJINFO.ObjFilePoint
  [F_VERTEX * nVertex]     — 24 bytes each
  [F_FACE * nFace]         — 36 bytes each
  [F_TEXLINK * nTexLink]   — 32 bytes each
  [F_TM_ROT * TmRotCnt]    — 20 bytes each (quaternion keyframes)
  [F_TM_POS * TmPosCnt]    — 16 bytes each (position keyframes)
  [F_TM_SCALE * TmScaleCnt] — 16 bytes each (scale keyframes, fixed-point * 256)
  [smFMATRIX * TmRotCnt]   — 64 bytes each (cumulative rotation matrices, "TmPrevRot")
  [char[32] * nVertex]     — bone name per vertex, ONLY when F_OBJ3D.Physique != 0
```

### Stage (`SMD Stage data`) Layout

```
[F_DFILE_HEADER]           — 556 bytes
[F_STAGE3D]                — 262260 bytes (includes 256×256 pointer grid = 256 KB)
[F_MATERIAL_GROUP + materials] — same as model; sequential after F_STAGE3D (NOT at MatFilePoint)
[F_STAGE_VERTEX * nVertex] — 28 bytes each
[F_STAGE_FACE * nFace]     — 28 bytes each
[F_TEXLINK * nTexLink]     — 32 bytes each
[F_LIGHT3D * nLight]       — 28 bytes each
[area data]                — zone/collision grid; ignored by smtoase
```

The stage layout difference is critical: the model loader uses `MatFilePoint` to seek to the material group, while the stage loader reads everything sequentially.

### Key Struct Fields

**`F_OBJ3D`** (2236 bytes, `smd_format.h` (removed)):

| Field | Type | Meaning |
|---|---|---|
| `Head` | `uint32_t` | Magic `0x41424344`; OR `0x80000000` (`OBJ_HEAD_TYPE_NEW_NORMAL`) if "new normal" mode |
| `Vertex/Face/TexLink` | `uint32_t` | Frozen pointer placeholders; TexLink is the base for relocation arithmetic, not a native allocation address |
| `Physique` | `uint32_t` | != 0 means mesh has per-vertex bone assignments |
| `nVertex/nFace/nTexLink` | `int32_t` | Actual element counts |
| `NodeName[32]` | `char[]` | Object name; bone detection: `NodeName[0..2] == "Bip"` |
| `NodeParent[32]` | `char[]` | Parent object name (empty = root) |
| `Tm` | `F_MATRIX` | Node TM in fixed-point * 256 (bind pose / world transform) |
| `TmInvert` | `F_MATRIX` | `inv(Tm)` — filled by `ReformTM()` |
| `TmResult` | `F_FMATRIX` | Float matrix built during animation |
| `TmRotate` | `F_MATRIX` | Rotation-only part of Tm |
| `qx,qy,qz,qw` | `float` | Base rotation quaternion (from `*TM_ROTAXIS`/`*TM_ROTANGLE` in ASE) |
| `sx,sy,sz` | `int32_t` | Scale, fixed-point * 256 (from `*TM_SCALE` in ASE) |
| `px,py,pz` | `int32_t` | Position, fixed-point * 256 (from `*TM_POS` in ASE) |
| `TmRotCnt/TmPosCnt/TmScaleCnt` | `int32_t` | Animation keyframe counts |

**`F_TEXLINK`** (32 bytes, `smd_format.h` (removed)):

Stores 3 UV coordinates per face corner (u[3], v[3]) plus a runtime texture pointer and a `NextTex` pointer for multi-texture chains. When the file is loaded, the pointer difference `face.lpTexLink - hdr.TexLink` (dividing by `sizeof(F_TEXLINK)`) gives the index into the `TexLink[]` array.

**`F_FACE`** (36 bytes, `smd_format.h` (removed)):

`v[0..2]` = vertex indices A, B, C; `v[3]` = material index. `lpTexLink` = 32-bit runtime pointer into TexLink array (0 = no texture). Note: `F_FACE` also contains `t[3]` (three `F_FTPOINT` UVs) but these are not used in practice; the actual UV data lives in the `TexLink[]` array.

The original renderer read only linked UVs. `ImportVersion1` falls back to this inline cache for faces without links, and reads a non-finite inline value as 0. `char\npc\dailyquest\dailymodel.smd` stores `0xffffffff` there on the 18 faces of its untextured material. Before that rule, the whole model failed with "Source contains a non-finite float", and the NPC "Craft" (`Aventureiro03.NPC`, `atlantis-cabelo.NPC`) had no model. `dailyquest-model` loads the original file from the test fixture.

---

## ASE Import (Engine Side)

### Entry Points

Declared in `smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`):

```cpp
smPAT3D *smASE_Read(char *file, char *szModelName = 0);       // non-bone objects -> .smd
smPAT3D *smASE_ReadBone(char *file);                          // Bip* objects -> .smb
smPAT3D *smASE_TalkReadBone(char *file);                      // NPC/talk-bone variant
smPAT3D *smASE_MergeBone(char *szMeshFile, char **FileList, int FileCnt, int ReadType = 1);
smSTAGE3D *smSTAGE3D_ReadASE(char *file, smSTAGE3D *smStagep = NULL);
void smASE_SetPhysique(smPAT3D *p);                           // set global physique bone model
smPAT3D *smASE_GetPhysique();
```

Implementations: `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) (Set/GetPhysique), `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) (smASE_Read), `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) (smASE_ReadBone), `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) (smASE_MergeBone), `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) (smSTAGE3D_ReadASE).

### Cache Check: ASE or SMD?

`smASE_Read` and `smASE_ReadBone` implement a caching strategy:

1. If `smMeshReload` is true (initialized `TRUE` at `smRead3d.cpp:7`), call `smFindFile(file, "smd")` (or `"smb"` for bones) at `smRead3d.cpp:1713`.
2. `smFindFile` checks whether the requested compiled companion exists and returns its path; it does **not** compare ASE/cache timestamps. Source timestamps are packaging metadata, not runtime invalidation.
3. If a valid cache exists, call `smReadModel` (which calls `smPAT3D::LoadFile`) at line 1765 to load the binary directly and return early — **no ASE parsing**.
4. If no usable companion loads, try the ASE source path. An existing but invalid binary companion can therefore fall back only when a source-text path was supplied; direct binary inputs use the dedicated binary route.

This means **in production the engine almost never re-reads `.ase` files** — they exist only to (re)generate caches. The game ships with pre-generated `.smd`/`.smb` files.

`smSetMeshReload(int flag, int MeshSave)` sets two global flags under the recursive
load mutex. Explicit conversion uses `smSetMeshReload(0, 1)`. This is not a
universal no-write toggle: the text-model and text-bone import paths call
SaveFile unconditionally after successful parsing; the stage text path writes
only when smMeshReload or smMeshSave is true.

Before cache lookup or text parsing, smASE_Read, smASE_ReadBone and
smSTAGE3D_ReadASE recognize .smd/.smb extensions case-insensitively and call the
binary reader directly. A malformed direct binary never falls into fgets/ASE
parsing or automatic cache rewrite. smASE_TalkReadBone is a separate entry point;
do not assume all wrappers have identical direct-extension routing.

### ASE Parsing — Model (`smASE_Read`)

`smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`):

```
1. SetDirectoryFromFile(file)   — record directory for bitmap path resolution
2. When *MATERIAL_LIST token seen:
       ReadASE_LIGHTMAP_MATERIAL(fp, &lpMaterialGroup)  [line 1851]
       → fills pat->smMaterialGroup; sets global smMatPattern
3. For each *GEOMOBJECT:
   - Allocate smOBJ3D
   - Call ReadASE_GEOMOBJECT(fp, obj)  [line 1871]
   - If NodeName starts with "Bip" → delete obj (bones go in SMB)  [line 1875]
   - Else: obj->SortVertex() → pat->AddObject(obj)
4. pat->TmParent = smPhysique  (physique global set by smASE_SetPhysique before calling smASE_Read)
5. If smPhysique: pat->ReformPhysique()
   Else:          pat->LinkObject() → pat->ReformTM()
6. pat->SaveFile(ChangeFileExt(file, "smd"))
7. delete pat; pat = smReadModel(szFile, szName)  — reload from the just-written cache
8. return pat
```

After text conversion, `smASE_Read` deletes the temporary pattern and reloads the
written binary (step 7). Direct-binary and successful-cache early returns do not
perform this conversion sequence. SaveFile's return is not checked here; reload
can fail and return null. Do not describe conversion as a transactional round trip.

### ASE Parsing — Bone (`smASE_ReadBone`)

`smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`):

Same overall structure but inverted filter: only objects where `NodeName[0..2] == "Bip"` are kept (line 1969). After parsing:

```
pat->LinkObject()
pat->ReformTM()
smPhysique = pat       ← sets the GLOBAL physique (line 1981)
pat->SaveFile(ChangeFileExt(file, "smb"))
return pat             ← returns in-memory pat directly (NO delete+reload)
```

Key difference from `smASE_Read`: `smASE_ReadBone` returns the in-memory `pat` directly without deleting and reloading from disk. The global `smPhysique = pat` is set BEFORE `SaveFile`, making it available immediately.

### `ReadASE_GEOMOBJECT` — Per-Object Parsing

`smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`):

Key parsing steps (in order of encounter in the ASE file):

| ASE token | Action |
|---|---|
| `*NODE_NAME "..."` | `obj->NodeName` (truncated to 31 chars) |
| `*NODE_PARENT "..."` | `obj->NodeParent` |
| `*MESH_NUMVERTEX n` | Record nVertex; when both nVertex and nFace known, call `obj->Init(nVertex, nFace, physFlag)` |
| `*MESH_NUMFACES n` | Record nFace; triggers Init as above |
| `*TM_ROW0..3 x y z` | Fill `obj->Tm._11.._43`; values multiplied by `fONE` (256) → stored fixed-point |
| `*TM_POS x y z` | `obj->px/py/pz` (fixed-point * 256) |
| `*TM_ROTAXIS x y z` + `*TM_ROTANGLE w` | Sets `obj->qx..qw`; calls `smQuaternionFromAxis` (converts axis-angle to quat) then `smMatrixFromQuaternion` → `obj->TmRotate` |
| `*TM_SCALE x y z` | `obj->sx/sy/sz` (fixed-point * 256) |
| `*MESH_VERTEX i x y z` | `obj->AddVertex(x*256, y*256, z*256)` |
| `*MESH_FACE i A:a B:b C:c ... *MESH_MTLID m` | `obj->AddFace(a,b,c)`; records material ID in `FaceMatrial[]` |
| `*MESH_NUMTVERTEX n` | Allocates `tPoint[n]` and `tFace[nFace]` UV arrays |
| `*MESH_TVERT i u v` | `tPoint[i].u = u; tPoint[i].v = v` (raw float, NOT yet negated) |
| `*MESH_TFACE i a b c` | `tFace[i].t[0..2] = a,b,c` |
| `*MATERIAL_REF n` | Records material reference index |
| `*CONTROL_ROT_SAMPLE frame ax ay az angle` | Records axis-angle keyframe in `TmDRot[]`, converts and stores in `TmRot[]` |
| `*CONTROL_POS_SAMPLE frame x y z` | Records position keyframe in `TmPos[]` |
| `*CONTROL_SCALE_SAMPLE frame x y z` | Records scale keyframe in `TmScale[]` (multiplied by fONE) |
| `*PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE vi "BoneName"` | `obj->Physique[vi] = smPhysique->GetObjectFromName(boneName)` |

After the `}` closes, UV data is post-processed and `AddTexLink` is called for each face:

```
`smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`)
for each face:
    fmat = resolve submaterial index (aseMaterial[MatrialRef].SubPoint + FaceMatrial[cnt])
    mNum = aseMaterial[fmat].RegistNum
    smMatPattern[mNum].InUse++
    for each texture layer tcnt:
        apply UVW_U_OFFSET, UVW_V_OFFSET, UVW_U_TILING, UVW_V_TILING, UVW_ANGLE transforms:
            fU = tPoint[tFace[cnt].t[corner]].u - 0.5
            fV = tPoint[tFace[cnt].t[corner]].v - 0.5
            rotate by fAngle (using GetSin/GetCos LUT)
            subtract offset, multiply tiling
            add 0.5
            ftpoint[corner].v = 1 - fv      ← V-flip: stored as (1 - ASE_v)  [line 1548]
        obj->AddTexLink(cnt, &smMatPattern[mNum].smTexture[tcnt], ...)
    obj->SetFaceMaterial(cnt, mNum)
```

The `v = 1 - fv` line (`smread3d.cpp:1548`) is the **model V-flip**. The stored `TexLink.v[i]` values are `1 - original_v` after all UVW transforms.

### Stage ASE Parsing (`smSTAGE3D_ReadASE_GEOMOBJECT`)

`smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`):

The stage variant differs in the vertex reading:

```cpp
// smRead3d.cpp:2453-2460
p = GetWord(strBuff, p);
x = (int)(atof(strBuff) * fONE);   // X from ASE column 1
p = GetWord(strBuff, p);
z = (int)(atof(strBuff) * fONE);   // Z = ASE column 2   ← Y↔Z swap
p = GetWord(strBuff, p);
y = (int)(atof(strBuff) * fONE);   // Y = ASE column 3   ← Y↔Z swap
smStage->AddVertex(x, y, z);
```

**Y↔Z axis swap**: In 3ds Max, Z is up. The engine uses Y as up. For stages, the parser swaps the second and third ASE vertex coordinate columns so that `engine_y = ase_z` and `engine_z = ase_y`.

For stage UV coordinates (`smread3d.cpp:2507-2509`):
```cpp
lpTexVertex[TVertexCnt].u = (float)atof(strBuff);
lpTexVertex[TVertexCnt].v = -(float)atof(strBuff);   // V-negation (not 1-v!)
```

**Stage V-negation**: Stage UVs negate V (`stored_v = -ase_v`), unlike models which do `stored_v = 1 - ase_v`. This is a distinct difference.

Stage UV transform code (`smread3d.cpp:2645-2663`) does NOT apply a `1-fv` flip when writing to the TexLink:
```cpp
ftpoint[cnt2].u = fu;
ftpoint[cnt2].v = fv;   // stage: no 1-v flip at TexLink creation (line 2663)
```
The negation already applied during vertex reading handles the coordinate flip.

### Material Script Parsing

`ReadASE_LIGHTMAP_MATERIAL` at `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) handles the `*MATERIAL_LIST` block for both `smASE_Read` and `smSTAGE3D_ReadASE`. It fills the global `aseMaterial[]` array.

Material names in ASE files carry embedded script tokens (detected in `*MATERIAL_NAME`). These control runtime behavior. Defined in `smread3d.h` and implemented in `MaterialFormScript[]` at `smread3d.cpp:201`:

| Script token in name | Flag set (`ScriptState`) | Meaning |
|---|---|---|
| `wind:` | `sMATS_SCRIPT_WIND` (0x0001) | Wind-waving geometry |
| `anim2:` | `sMATS_SCRIPT_ANIM2` (0x0002) | 2-frame animated texture |
| `anim4:` | `sMATS_SCRIPT_ANIM4` (0x0004) | 4-frame animated texture |
| `anim8:` | `sMATS_SCRIPT_ANIM8` (0x0008) | 8-frame animated texture |
| `anim16:` | `sMATS_SCRIPT_ANIM16` (0x0010) | 16-frame animated texture |
| `wind_z1:` | `sMATS_SCRIPT_WINDZ1` (0x0020) | Wind Z-direction variant 1 |
| `wind_z2:` | `sMATS_SCRIPT_WINDZ2` (0x0040) | Wind Z-direction variant 2 |
| `wind_x1:` | `sMATS_SCRIPT_WINDX1` (0x0080) | Wind X-direction variant 1 |
| `wind_x2:` | `sMATS_SCRIPT_WINDX2` (0x0100) | Wind X-direction variant 2 |
| `water:` | `sMATS_SCRIPT_WATER` (0x0200) | Water surface shader |
| `wall:` | `sMATS_SCRIPT_NOTVIEW` (0x0400) | Invisible collision wall |
| `pass:` | `sMATS_SCRIPT_PASS` (0x0800) | Passable surface |
| `notpass:` | `sMATS_SCRIPT_NOTPASS` (0x1000) | Non-passable surface |
| `render_latter:` | `sMATS_SCRIPT_RENDLATTER` (0x2000) | Render after opaque pass |
| `BLINK_COLOR:` | `sMATS_SCRIPT_BLINK_COLOR` (0x4000) | Blinking color effect |
| `ice:` | `sMATS_SCRIPT_CHECK_ICE` (0x8000) | Ice surface |
| `orgwater:` | `sMATS_SCRIPT_ORG_WATER` (0x10000) | Original water variant |

Blend type tokens (in material name), implemented in `MaterialFormBlend[]` at `smread3d.cpp:240`:

| Token | `BlendType` value | Meaning |
|---|---|---|
| `BLEND_ALPHA:` | `SMMAT_BLEND_ALPHA` | Alpha blending |
| `BLEND_COLOR:` | `SMMAT_BLEND_COLOR` | Color blending |
| `BLEND_ADDCOLOR:` | `SMMAT_BLEND_ADDCOLOR` | Additive color blend |
| `BLEND_SHADOW:` | `SMMAT_BLEND_SHADOW` | Shadow projection |
| `BLEND_LAMP:` | `SMMAT_BLEND_LAMP` | Lamp/light source |

Stage-specific blend-stage tokens (in `*MAP_NAME`), implemented in `szMapStageScript[]` at `smread3d.cpp:125`:

`BS_MODULATE:`, `BS_MODULATE2X:`, `BS_MODULATE4X:`, `BS_ADD:`, `BS_ADDSIGNED:`, `BS_ADDSIGNED2X:`, `BS_SUBTRACT:` — map to Direct3D `D3DTOP_*` enum values via `BsStageScript[]` at `smread3d.cpp:138`.

UV form-state tokens (also in `*MAP_NAME`), implemented in `szMapFormScript[]` at `smread3d.cpp:156`:

`FS_NONE:`, `FS_FORMX:`, `FS_FORMY:`, `FS_FORMZ:`, `FS_SCROLL:`, `FS_REFLEX:`, `FS_SCROLL2:` through `FS_SCROLL10:`, `FS_SCROLLSLOW1:` through `FS_SCROLLSLOW4:` — control UV animation type. `FS_SCRIPT_MAX = 19`.

**CRITICAL**: `smtoase` does NOT reconstruct these script tokens in the exported ASE. The raw `ScriptState` bits are not stored in the SMD/SMB binary — only `BlendType` and some derived flags survive. Any round-trip through `smtoase` loses material script behavior. This is the primary known limitation.

### `ReformTM` — The Inv(TM) Transform

After all objects are parsed, `smPAT3D::ReformTM` is called (`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)):

```cpp
int smPAT3D::ReformTM() {
    for (cnt = 0; cnt < nObj3d; cnt++) {
        obj3d[cnt]->SetGNormals();
        obj3d[cnt]->ReformTM();
    }
}
```

`smOBJ3D::ReformTM` (`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)):

```
1. If root object (no parent): normalize Tm rotation rows by scale (sx+sy+sz)/3
   If child: normalize by parent's average scale  [lines 928-963]
2. smMatrixInvert(q, Tm)    → q = inv(Tm)  [line 965]
3. TmInvert = q             → saved as memcpy  [line 966]
4. For each vertex v[i]:                         [lines 969-1005]
       x = v[i].x*q._11 + v[i].y*q._21 + v[i].z*q._31
       y = v[i].x*q._12 + v[i].y*q._22 + v[i].z*q._32
       z = v[i].x*q._13 + v[i].y*q._23 + v[i].z*q._33
       v[i].x = (x>>8) + q._41      ← rotation result normalized + translation
       v[i].y = (y>>8) + q._42
       v[i].z = (z>>8) + q._43
       (same for normals nx/ny/nz — see GOTCHA below)
```

**This is the core transform**: vertices are converted from world-space (as given in ASE) to **local object space** by multiplying by `inv(Tm)`. At render time, the engine multiplies by `Tm` (or the animated `TmResult`) to transform back to world space. The formula is:

```
world_vert = local_vert × Tm
local_vert = world_vert × inv(Tm)
```

#### Translation Row Precision (RESOLVED)

The fixed-point matrix multiplication uses `>>FLOATNS` (right-shift by 8) to normalize the rotation product:
```cpp
Vertex[cnt].x = (x>>FLOATNS) + q._41;   // smObj3d.cpp:983
```

`q._41` is the translation row of the inverted matrix computed by `smMatrixInvert` (`smmatrix.cpp:178`):
```cpp
q._41 = -(( a._41 * q._11 + a._42 * q._21 + a._43 * q._31 ) >> FLOATNS);
```

Since `a._41`, `q._11`, etc. are all fixed-point * 256, their product is * 65536. After `>>FLOATNS` (shift 8), `q._41` is in **fixed-point * 256 units** — the same scale as `(x>>FLOATNS)`. The addition is therefore consistent. No extra shift is needed. This question is now fully resolved.

#### GOTCHA: Translation Applied to Normals

`ReformTM` applies `q._41/_42/_43` (translation) to VERTEX NORMALS at `smObj3d.cpp:1001-1003`:
```cpp
Vertex[cnt].nx = (x>>FLOATNS) + q._41;   // BUG/QUIRK: translation added to normal!
```

This is technically wrong for normals (a translation should not affect direction vectors). The `OBJ_HEAD_TYPE_NEW_NORMAL` flag was introduced to work around related normal-space issues. In practice the engine recomputes normals from world-space geometry in many rendering paths, so the stored normal values are often recalculated at render time.

### `ReformPhysique` — Skinned Mesh Transform

`smOBJ3D::ReformPhysique` (`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)):

For skinned meshes (Physique != null), each vertex is transformed by `inv(Tm)` of its **bone** (not the mesh's own TM):

```cpp
for each vertex v[i]:
    pBone = Physique[i]          (pointer to bone smOBJ3D)
    smMatrixInvert(q, pBone->Tm)
    v[i].x = (v[i].x*q._11 + v[i].y*q._21 + v[i].z*q._31)>>8 + q._41
    v[i].y = ...
    v[i].z = ...
```
(`smmatrix.cpp:1020-1037`)

At render time, `WorldForm` (`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`)) applies `Physique[i]->mWorld` (the animated bone world matrix) to each vertex.

---

## SMD/SMB → ASE Export (smtoase)

### Overview

`smtoase.cpp` (removed) is a self-contained C++17 command-line tool (~1156 lines). It reads the binary SMD/SMB files using `smd_format.h` structs (with `#pragma pack(push, 4)` and `uint32_t` placeholders for pointers to handle both x86 and x64 compilation).

```
smtoase <file.smd> [output.ase] [options]
  --smb <file.smb>    specify skeleton file for skinned meshes
  --no-smb            ignore SMB
  --bones             export skeleton bones as GEOMOBJECT nodes
  --no-bones          suppress skeleton export
  --quiet             suppress log output
```

By default, the skeleton is exported only if it has animation keyframes (`animBones > 0`). Use `--bones` to force export regardless.

### Detection and Dispatch

`main()` at `smtoase.cpp:1004` reads the first 14 bytes:
- `"SMD Model data"` → model path
- `"SMD Stage data"` → stage path

### Stage Export

`AseWriter::stageGeomObject` (`smtoase.cpp:563`):

1. NODE_TM = identity (vertices already in world space)
2. Vertices: undo Y↔Z swap: `ASE(x, y, z) = (stored_x/256, stored_z/256, stored_y/256)` (`smtoase.cpp:590`)
3. UV: undo negation: `v_ase = -stored_v` (`smtoase.cpp:613`)
4. Normals: recomputed from world-space geometry (cross product)
5. Lights: `stageLights()` (`smtoase.cpp:654`) exports each `F_LIGHT3D` as a `*LIGHTOBJECT Omni` with position also Y↔Z swapped

### Model Export

`AseWriter::geomObject` (`smtoase.cpp:465`):

The core is `mesh()` (`smtoase.cpp:835`):

```
for each vertex v[i]:
    if physique:
        tm = bones[physBones[i]].Tm    (bone's TM from boneTm map)
    else:
        tm = obj.hdr.Tm                (object's TM)
    world[i] = transformVertex(tm, v[i])
```

`transformVertex` (`smtoase.cpp:396`):
```cpp
// Row-vector transform (engine convention: v * M, not M * v)
w.x = lx*r11 + ly*r21 + lz*r31 + t1;
w.y = lx*r12 + ly*r22 + lz*r32 + t2;
w.z = lx*r13 + ly*r23 + lz*r33 + t3;
```
Where `r11 = tm.m[0]/256`, `t1 = tm.m[12]/256`, etc. This reverses `ReformTM`'s `inv(Tm)` application: `world = local × Tm`.

UV export (`smtoase.cpp:882-889`):
```cpp
u = obj.texlinks[tl].u[k];
v = 1.0f - obj.texlinks[tl].v[k];   // undo the "1-v" model V-flip
```

### Material Export

`AseWriter::materialList` (`smtoase.cpp:441`) emits one `Multi/Sub-Object` material containing all `F_MATERIAL` entries as `*SUBMATERIAL` blocks. Each submaterial emits:
- `*MATERIAL_DIFFUSE` / `*MATERIAL_AMBIENT` from `F_MATERIAL.Diffuse`
- `*MATERIAL_TRANSPARENCY` from `F_MATERIAL.Transparency`
- `*MATERIAL_SELFILLUM` from `F_MATERIAL.SelfIllum`
- `*MATERIAL_TWOSIDED` if `F_MATERIAL.TwoSide != 0`
- `*MAP_DIFFUSE` / `*MAP_OPACITY` blocks with `*BITMAP` paths

UVW offset/tiling/angle are emitted as `0.0`/`1.0`/`0.0` (no offset, unit tiling, zero angle) because the UVW transforms are already baked into the stored `TexLink.u/v` values during ASE import. See `mapBlock()` at `smtoase.cpp:716`.

### Animation Export

`AseWriter::tmAnimation` (`smtoase.cpp:778`):

```
*TM_ANIMATION {
    *NODE_NAME "..."
    *CONTROL_POS_TRACK { *CONTROL_POS_SAMPLE frame x y z }
    *CONTROL_ROT_TRACK { *CONTROL_ROT_SAMPLE frame ax ay az angle }
    *CONTROL_SCALE_TRACK { *CONTROL_SCALE_SAMPLE frame x/256 y/256 z/256 }
}
```

Position keyframes are stored as raw floats (not fixed-point) in `F_TM_POS.x/y/z` — no division needed.

Rotation conversion (quaternion → axis-angle, `smtoase.cpp:795-804`):
```cpp
angle = 2.0 * acos(qw)
s = sqrt(1 - qw*qw)
if s < 1e-6: axis = (0,0,1), angle = 0
else:        axis = (qx/s, qy/s, qz/s)
```

The `SCENE_TICKSPERFRAME = 160` constant (defined at `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`)) means animation frames in the ASE are stored in ticks. `smtoase` converts at `smtoase.cpp:1108`: `SCENE_LASTFRAME = maxTick / 160`.

### Physique Block and Skin MAXScript

`AseWriter::physiqueBlock` (`smtoase.cpp:821`) emits:
```
*PHYSIQUE {
    *PHYSIQUE_NUMVERTEXASSIGNMENT n
    *PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE vi "BoneName"
    ...
}
```

Because the standard 3ds Max ASE importer ignores `*PHYSIQUE`, `smtoase` also generates a companion MAXScript `.skin.ms` file (`writeSkinScript`, `smtoase.cpp:932`) that uses the `Skin` modifier API to apply weights after import. Example in `src/smtoase/jiwoo.skin.ms`.

The `.skin.ms` file is only generated when `doBones` is true (skeleton was exported). It collects the unique bone names for each skinned mesh, adds those bones to a Skin modifier via `skinOps.addBone`, and assigns per-vertex weights via `skinOps.ReplaceVertexWeights`.

### Bone Export

When `--bones` is specified (or the skeleton has animation), `AseWriter::boneObject` (`smtoase.cpp:501`) exports each bone as a `GEOMOBJECT` with a small proxy box geometry (8 vertices, 12 triangles, box size ~0.75 units = 192 fixed-point units) rotated by the bone's TM, plus a `*TM_ANIMATION` block.

### `nodeTM` — How NODE_TM is Written for Models

`AseWriter::nodeTM` (`smtoase.cpp:744`) writes the `*NODE_TM` block using the raw `F_OBJ3D.Tm` matrix (divided by 256.0). The `*TM_SCALE` is computed as the length of each rotation row of `Tm`. `*TM_ROTAXIS` and `*TM_ROTANGLE` are emitted as zero (the rotation is fully in the `TM_ROW` lines). This matches the original PT ASE format.

---

## smrender Viewer

`smrender/main.cpp` is a Win32 GUI (windowed, x86-only) that reuses `smLib3d` to load and render models/stages.

### Initialization

`WinMain` (`smrender/main.cpp:450`):
1. Create 1024×768 window with `WS_OVERLAPPEDWINDOW` style, client area exactly 1024×768
2. `InitD3D()` (`main.cpp:316`) — creates DirectDraw4 + Direct3D Immediate Mode device via `renderDevice.CreateD3D()` and `SetDisplayMode`
3. `smRender.CreateRenderBuff(0)` — allocates engine vertex/face buffers (0 = normal field view)
4. `SetDxProjection(PI/4.4, 1024, 768, 20, 4000)` — perspective projection
5. Message loop with `PeekMessage` / `RenderFrame`

### Loading

`LoadSMD` (`smrender/main.cpp:242`) detects file type by 24-byte magic and routes to:

- **`LoadStageFile`** (`main.cpp:147`): `new smSTAGE3D`, `smSTAGE3D::LoadFile(path)`, set `g_stage->Head = TRUE` (SaveFile stores `Head=FALSE`; `DrawStage` early-exits if `Head==FALSE`), call `ReadTextures()`, call `FrameStage()`.

- **`LoadModel`** (`main.cpp:169`): optionally load SMB via `smPAT3D::LoadFile` + `smASE_SetPhysique(g_bip)`, then load SMD via `smPAT3D::LoadFile`, call `ReadTextures()`, `ComputeWorldBounds`, `FrameModel`.

Both use `SetDirectoryFromFile` to tell the texture loader where to find bitmap files.

### Bounding Box Computation

`ComputeWorldBounds` (`smrender/main.cpp:70`) applies the same `Tm` transform the `smtoase` converter uses, iterating all vertices and accumulating min/max. For skinned meshes, it uses `Physique[v]->Tm` rather than `obj->Tm` for each vertex. The exact transform:

```cpp
X = (vv.x*tm->_11 + vv.y*tm->_21 + vv.z*tm->_31) >> 8;
wx = (double)X + tm->_41;
```

Camera distance is set to `g_radius * 3.2` (`main.cpp:109`).

### Rendering Loop

`RenderFrame` (`smrender/main.cpp:250`):
- **Stage**: Computes heading (`any`) and tilt (`anx`) angles in 4096-step units, uses `GetMoveLocation` to position camera relative to `g_center`, calls `smSTAGE3D::DrawStage(cam.x, cam.y, cam.z, anx, any, 0)`.
- **Model**: Computes orbit camera position from yaw/pitch/dist using trig, calls `MakeTraceMatrix` to get look-at angles, advances `g_frame += 80` per frame (0.5 frame/render at 30fps), calls `smPAT3D::RenderD3D(&cam, &ang)`.

### glue.cpp Stubs

`smrender/glue.cpp` provides symbols the engine requires from the game host:

| Symbol | Type | Purpose |
|---|---|---|
| `hwnd` | `HWND` | Main window (used by DirectX) |
| `hFocusWnd` | `HWND` | Focus window |
| `ParkPlaying` | `int` | AVI player flag (always 0) |
| `ParkPlayRect` | `RECT` | AVI player rectangle (zeroed) |
| `dwPlayTime` | `DWORD` | Frame timestamp (updated per frame) |
| `VRKeyBuff[256]` | `BYTE[]` | Keyboard state (zeroed) |
| `MouseW/MouseH` | `int` | Mouse position (unused) |
| `smPlayWindowMessage()` | `int()` | Message pump stub (no-op) |
| `GetSpeedSum(char*)` | `ulong(char*)` | Texture animation speed (returns 0) |
| `CheckOtherPlayPosi(int,int,int)` | `smCHAR*()` | Collision stub (returns NULL) |

---

## Coordinate Space Summary

This table resolves the coordinate-space confusion across all three subsystems:

| Data location | X | Y (engine up) | Z |
|---|---|---|---|
| ASE model file | X | Y (up) | Z |
| Engine stored (model) | X | Y | Z (same axes; transforms done via Tm) |
| ASE stage file | X | Y_ase (height) | Z_ase |
| Engine stored (stage) | X | Z_ase (height stored as y) | Y_ase |
| smtoase output (model) | X | Y | Z (restored by × Tm) |
| smtoase output (stage) | X | stored_z/256 | stored_y/256 |

**Model V-flip** (model UVs only): `stored_v = 1 - ase_v` (after UVW transforms). Reversed in smtoase: `ase_v = 1 - stored_v`.

**Stage V-flip** (stage UVs only): `stored_v = -ase_v`. Reversed in smtoase: `ase_v = -stored_v`.

---

## Data Flow Diagrams

### ASE → SMD/SMB (Import)

```
.ase text file
    │
    ▼
smASE_Read / smASE_ReadBone
    │
    ├─ ReadASE_LIGHTMAP_MATERIAL (smread3d.cpp:575)
    │      parses *MATERIAL_LIST, *BITMAP, *MAP_OPACITY, UVW params, script tokens
    │      fills aseMaterial[] global
    │
    ├─ ReadASE_GEOMOBJECT (smread3d.cpp:1031) per *GEOMOBJECT
    │      parses vertex/face/UV/TM/animation/physique
    │      UV V-flip: stored_v = 1 - (UVW-transformed v)  [line 1548]
    │      creates smOBJ3D via obj->AddVertex, AddFace, AddTexLink
    │
    ├─ (bone filter: Bip* → SMB, non-Bip → SMD)
    │
    ├─ pat->LinkObject()     — resolves NodeParent → pParent pointers, builds TmSort[]
    │
    ├─ pat->ReformTM()       — per object: smMatrixInvert(Tm) → TmInvert
    │                           apply inv(Tm) to all vertices → local space
    │                           [NOTE: translation also applied to normals — gotcha]
    │                           save TmInvert for animation use
    │
    ├─ pat->SaveFile()       → .smd / .smb binary
    │       writes F_DFILE_HEADER + F_DFILE_OBJINFO[] + material block + per-object blobs
    │
    └─ smASE_Read: delete pat; return smReadModel() — reload from cache
       smASE_ReadBone: smPhysique = pat; return pat — in-memory, no reload
```

### SMD/SMB → ASE (smtoase)

```
.smd/.smb binary
    │
    ▼
parseFile / parseStage (smtoase.cpp)
    │  reads F_DFILE_HEADER, F_MATERIAL_GROUP, F_OBJ3D/F_STAGE3D + arrays
    │
    ▼
AseWriter::materialList
    │  emits Multi/Sub-Object material with per-texture bitmap paths
    │
    ▼
AseWriter::geomObject / stageGeomObject
    │  for each vertex:
    │      model: world[i] = local[i] × Tm  (or bone Tm for physique)
    │      stage: x_ase=x/256, y_ase=z/256, z_ase=y/256  (swap back)
    │  for each UV:
    │      model: v_ase = 1 - stored_v
    │      stage: v_ase = -stored_v
    │  emits *NODE_TM, *MESH, *PHYSIQUE, *TM_ANIMATION
    │
    ├─ (optional) boneObject  — per SMB bone: proxy box + TM_ANIMATION
    │
    └─ writeSkinScript → .skin.ms  (if physique + bones exported)
```

### SMD/SMB Loading (smrender / game engine)

```
smPAT3D::LoadFile(path)  [smObj3d.cpp:2937]
    │
    ├─ reads F_DFILE_HEADER
    ├─ reads F_DFILE_OBJINFO[]
    ├─ smMaterialGroup->LoadFile → loads F_MATERIAL_GROUP + F_MATERIAL[]
    │      then calls ReadTextures to create D3D texture handles
    │
    └─ per F_DFILE_OBJINFO:
           smOBJ3D::LoadFile(hFile, PatPhysique)  [smObj3d.cpp:2146]
               reads smOBJ3D struct (TM, counts, NodeName, etc.)
               allocates new Vertex[], Face[], TexLink[], TmRot[], etc.
               fixes up TexLink pointer offsets (ptr arithmetic using orig base)
               fixes up Face[].lpTexLink pointer offsets
               if Physique: reads 32-byte bone names, resolves to smOBJ3D* via GetObjectFromName
```

---

## Non-Obvious Conventions and Gotchas

### Pointer Offset Arithmetic in Binary Files

The persisted values are four-byte relocation encodings. The live FILE32
conversion uses the frozen **32-byte disk TexLink stride**, independent of
sizeof(native smTEXLINK):

```text
if value == 0: no link
if value < savedBase: invalid link
byteDelta = value - savedBase
if byteDelta % 32 != 0: invalid link
index = byteDelta / 32
if index >= nTexLink: invalid link
otherwise: nativeLink = nativeTexLinks + index
```

Invalid texture references become null in the current reader. A zero stored
reference means null even if the saved base is zero. Current writers use
synthetic base 0x10000000, so index 2 is stored as 0x10000040. Do not subtract
native pointers originating from unrelated allocations or divide by a 64-bit
native structure size.

The historical converter expresses the same disk-unit calculation as:

```cpp
uint32_t diff = fc.lpTexLink - hdr.TexLink;
uint32_t idx = diff / sizeof(F_TEXLINK); // historical F_TEXLINK is exactly 32 bytes
```

That arithmetic needs underflow/alignment/range validation before dereferencing;
a formula alone is not a complete safe decoder.

### Bone Detection by Name Prefix

The engine identifies bone objects purely by name: `NodeName[0]=='B' && NodeName[1]=='i' && NodeName[2]=='p'`. This check appears at:
- `smASE_Read` line 1875 (discard Bip objects from SMD)
- `smASE_ReadBone` line 1969 (keep only Bip objects for SMB)
- `smtoase.cpp:127` (isBone() method for export logic)

Bone objects go to the `.smb` file; mesh objects go to `.smd`.

### SMB Head=FALSE / Head=TRUE

`smSTAGE3D::SaveFile` writes `Head=FALSE` in the serialized `F_STAGE3D.Head` field. `DrawStage` early-exits if `Head==FALSE`. After `LoadFile`, the caller must set `Head = TRUE` before calling `DrawStage`. The smrender viewer does this explicitly at `smrender/main.cpp:157`:

```cpp
g_stage->Head = TRUE;   // SaveFile() stored Head=FALSE; DrawStage() no-ops unless TRUE
```

Current stage-load completion sets Head=TRUE in `src/game/actors/ActorLoading.cpp`
and the synchronous stage-opening path in `src/app/playmain.cpp`. This is caller
activation after loading; LoadFile itself copies the serialized Head value.

For model objects, `smOBJ3D::SaveFile` at `smObj3d.cpp:2110` writes `Head = 0x41424344 | OBJ_HEAD_TYPE_NEW_NORMAL`.

### `OBJ_HEAD_TYPE_NEW_NORMAL` (0x80000000)

When this flag is ORed into `F_OBJ3D.Head`, vertex normals are in "new" (world-space) format and the engine uses `mWorld` rather than `mLocal` for normal transforms in `WorldForm`. The flag is always set by modern `SaveFile` (`smObj3d.cpp:2121`). `smtoase` validates that `(Head & ~OBJ_HEAD_TYPE_NEW_NORMAL) == OBJ_HEAD_MAGIC` at `smtoase.cpp:244`.

### Animation Tick Units

All keyframe `.frame` fields are in **ticks** where 1 frame = 160 ticks (`SCENE_TICKSPERFRAME = 160`, `smread3d.cpp:1028`). `SCENE_LASTFRAME` in the ASE `*SCENE` block is in **frames**, so `smtoase` divides at `smtoase.cpp:1108`: `lastFrame = maxTick / 160`.

### Material Deduplication

During ASE import, `ReadASE_MATERIAL` computes a checksum of each `ASE_MATERIAL` struct and detects duplicates. Duplicate materials are assigned the same `RegistNum` (pointing to the existing registered material). The deduplication test also compares `BITMAP[0]` strings for a secondary check (`smRead3d.cpp:506`).

### Lightmap Materials

`ReadASE_LIGHTMAP_MATERIAL` (`smread3d.cpp:575`) handles a special nested material format for lightmapped stages. It reorganizes the submaterial tree so the lightmap texture is appended to each base submaterial's texture list. This is only relevant for lightmapped stage files and is not relevant to character/object models.

### `smASE_MergeBone` for Multi-Motion Characters

`smASE_MergeBone` (`smread3d.cpp:2084`) loads multiple `.ase` bone files and concatenates their animation tracks into a single SMB with `TmFrame` entries tracking each motion segment's start/end frame. Used for characters that have separate idle/walk/attack animation files merged into one bone file.

### smtoase UVW Parameter Loss

The `UVW_U_OFFSET`, `UVW_V_OFFSET`, `UVW_U_TILING`, `UVW_V_TILING`, `UVW_ANGLE` per-material parameters are baked into the `TexLink.u[]/v[]` values during import. `smtoase` emits these material parameters as `0.0` / `1.0` / `0.0` (no offset, unit tiling, zero angle) because the baked values in TexLink already have the transforms applied. See `mapBlock()` at `smtoase.cpp:726-729`.

### Stage Head Flag Reset

`smSTAGE3D::SaveFile`, not LoadFile, sets Head=FALSE before serializing it and also
changes the source object's Head. LoadFile copies the stored field. Activation
is performed by ActorLoading.cpp or playmain.cpp as described above. The stage
reader rebuilds its runtime spatial grid from faces; persisted area markers are
not native pointers and the old trailer is not its source of runtime ownership.

### Historical smrender x86 constraint versus current runtime

The engine uses 32-bit pointer-sized members in its serialized structs. `smd_format.h` uses `uint32_t` to represent them portably, but the original binary files were written by 32-bit VC++ processes. `smrender` itself must be compiled as **x86** (Win32) because it uses the 32-bit DirectX8 `ddraw.lib`/`dxguid.lib` from `Dependency/DirectX8/DXSDK/`. `smtoase` can compile as x86 or x64 since it uses `uint32_t` for all pointer fields.

### Historical smrender README versus its described implementation

The `smrender/README.md` Roadmap section says Phases 2 and 3 are not yet implemented. The historical `smrender/main.cpp` described by this reference implements stage detection and rendering (via `IsStageFile`, `LoadStageFile`, `FrameStage`, and `DrawStage`). The README is outdated. Trust the code, not the roadmap.

### Complete ASE File List

The complete list of ASE files originally used to generate `.smd`/`.smb` caches for the full game is not present in this repository. The former converter package contained four examples: `ArmBeetle.ase`, `dk.ase`,
`itor122_meu.ase`, `jiwoo.ase`. Its `src/smtoase/` directory is absent here; do not
use that historical list as an inventory of available source assets. The game's asset `.smd`/`.smb` files are the canonical source.

---

## Connection to Other Subsystems

- **`docs/engine/smd-smb-format.md`** — authoritative binary format reference. The structs in `smd_format.h` exactly mirror those described there.
- **Effect system** (`src/presentation/effects/controllers/HoEffectResMgr.cpp:51-95`) uses `smASE_SetPhysique`, `smASE_ReadBone`, and `smASE_Read` to load effect mesh models. Same pipeline as character loading. Effect materials have `BlendType` forced to `SMMAT_BLEND_LAMP` after loading (`HoEffectResMgr.cpp:63-68`).
- **Stage rendering** (`smStage3d.cpp` (removed; now `src/game/world/Stage.cpp`)) — the `smSTAGE3D` class's `DrawStage` method is what smrender calls; the stage binary format is described in `smd_format.h:F_STAGE3D`.
- **Texture system** (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`)) — `ReadTextures()` is called after `LoadFile` to create D3D texture objects from the material bitmap paths stored in the SMD.
- **Character animation** (`smObj3d.cpp` (removed; now `src/smLib3d/src/Asset.cpp`), `TmAnimation`) — uses `TmInvert` (computed during `ReformTM`) to compute child-relative transforms during skeletal animation playback.

---

## Cross-Reference: Transform Steps by Format Type

| Step | Model (non-skinned) | Model (physique/skinned) | Stage |
|---|---|---|---|
| Coord axes | No swap needed (Tm handles) | No swap needed | Y↔Z swap (`ase_y→z, ase_z→y`) |
| UV V direction | `stored_v = 1 - ase_v` (after UVW) | `stored_v = 1 - ase_v` | `stored_v = -ase_v` |
| Vertex space | World→Local via `× inv(Tm)` | World→Bone-local via `× inv(bone.Tm)` | World (no per-vertex TM) |
| Normal space | GOTCHA: translation `q._41` also applied | Same gotcha | Recomputed by smtoase |
| Animation TM | Per-object `Tm` / `TmRot/Pos/Scale` | Per-bone `Tm` via `Physique[]` | None (static) |
| smtoase reversal | `× Tm` per vertex | `× bone.Tm` per vertex | `x=x/256, y=z/256, z=y/256` |
| smtoase UV reversal | `1 - stored_v` | `1 - stored_v` | `-stored_v` |

## Current importer failure and ownership contract

All three primary import entry points acquire the shared recursive legacy-load
mutex. They use shared parser state (directory, material selection, physique
pattern and parser buffers); the mutex makes nested loads possible but does
not give independently executing parsers separate contexts. Keep setup/use of
global physique state within the intended serialized load operation.

LegacyLoadScope acquires that mutex, saves the previous physique binding, sets
the selected binding, and restores the previous value on destruction while
still holding the lock. Hold it across the complete select-skeleton/read-body/
read-head sequence, not just one subcall. Do not join a loading worker while
holding the scope: that worker may need the same mutex.

smReadModel and smReadModel_Bip allocate a new pattern, call LoadFile, delete the
allocation on failure and return null; on success the caller owns the pattern.
smReadStage accepts an optional caller-owned stage. On failure it deletes only
an internally allocated stage. The supplied stage is not deleted by the helper,
but its LoadFile operation has already closed previous contents, so failure is
not a rollback to the old stage.

Text-model conversion allocates a pattern and individual objects. A failed
geometry parse deletes the unfinished object and pattern and returns null.
Mesh import discards Bip-prefixed objects; bone import discards non-Bip objects.
For mesh import, the physique global selects ReformPhysique; without it,
LinkObject then ReformTM establish the hierarchy/bind transforms.

Text-bone import links/reforms the pattern, assigns smPhysique to it, saves a
.smb and returns the in-memory object without a reload. The caller must not
free a pattern while later loads still rely on that global reference. Also,
the fast binary/cache return in smASE_ReadBone does not execute the text path's
smPhysique assignment; consumers must explicitly establish the intended
physique model rather than relying on a side effect common to every path.

The writer limitations in [SMD/SMB](smd-smb-format.md) still apply to automatic
ASE cache generation: OPEN_ALWAYS is not atomic replacement and does not
truncate a formerly longer file. The text parser's successful processing does
not prove the cache write completed. Preserve valuable source/binary inputs
when using conversion tooling.

ASE and binary transformations are not generally information-preserving:
material script tokens, original UVW parameters after baking, authoring intent,
and unsupported exporter metadata cannot all be reconstructed from final
geometry. The detailed transformation/UVW/script sections above remain necessary
when implementing an independent exporter.
