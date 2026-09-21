# Character and Model Asset Files

## Purpose

This document describes every on-disk file that makes up a playable character, monster, NPC, flag
object, or weapon in Priston Tale Classic. It explains:

- What each file extension means and how it is read by the engine.
- The directory layout for client and server.
- How player appearance is assembled at runtime from separate body, head, skeleton, and armor
  index files.
- How monsters and NPCs reference their own model bundles.
- The runtime load chain — which functions load which files, and in which order.

Related documents:
- [docs/engine/smd-smb-format.md](../engine/smd-smb-format.md) — binary layout of `.smd` / `.smb` files.
- [docs/data/inx-and-model-index-format.md](inx-and-model-index-format.md) — `.inx` binary cache format (if it exists; see also the INX Cache section below).
- [docs/gameplay/character-system.md](../gameplay/character-system.md) — stats, job codes, class progression.
- [docs/data/monster-inf-format.md](monster-inf-format.md) — `.inf` monster/NPC definition file format.
- [docs/gameplay/items.md](../gameplay/items.md) — item codes, weapon codes, and equipment system.

---

## File-Extension Glossary

| Extension | Full Name | Role |
|-----------|-----------|------|
| `.smd` | SMD Model data | Binary geometry: vertices, faces, UV coordinates, material references. Used for character body parts, monster meshes, weapon meshes, flags, props. Magic string at byte 0: `SMD Model data Ver 0.62`. |
| `.smb` | SMD Motion/Bone | Identical binary layout to `.smd`; the extension signals that all objects are Biped skeleton nodes (names begin with `Bip01`). Loaded alongside a skinned `.smd` to animate it via physique weighting. Also used for motion-clip files (`M1-motion1.smb`, etc.). |
| `.inx` | Model Index (compiled binary cache) | Filename/motion-keyword-obfuscated fixed-layout model index (declared in `src/smLib3d/smType.h`). Written by `smModelDecode()` / `AddModelDecode()` in `src/app/config/fileread.cpp` the first time a model `.ini` / `.inf` is parsed; re-read on subsequent loads when its size matches one of ModelIndex's supported layouts. Stores the path to the source ASE/SMD file, the motion file path, and the full motion table. |
| `.inf` | Info / Config text file (model INI) | Plain-text key-value file used in two distinct contexts: (1) as a **head-slot descriptor** in `char/tmABCD/` — contains a few lines pointing to an ASE mesh and naming texture groups; (2) as a **monster/NPC definition** in `GameServer/monster/` — the full stat + AI + loot definition parsed by `smCharDecode()`. See [docs/data/monster-inf-format.md](monster-inf-format.md). |
| `.ini` | Model ini (armor slot descriptor) | Plain-text file pointed to by `szArmorNumFile[][]` in `src/game/actors/playmodel.h`. One file per armor tier per class; lists the body-mesh ASE path, texture group names, and the Bip link file (e.g. `M1Bip.in`). Parsed by `AddModelDecode()` in `src/app/config/fileread.cpp`. The compiled result is cached as a same-name `.inx`. |
| `.ASE` / `.ase` | 3ds Max ASE scene | ASCII source mesh exported from 3ds Max. Loaded at runtime by `smASE_Read()` / `smASE_ReadBone()` / `smASE_MergeBone()` in `src/smLib3d/smRead3d.cpp`. The engine can compile these to binary `.smd` / `.smb` on first load; in production assets the `.smd`/`.smb` companions usually exist instead. |
| `.bmp` / `.tga` / `.jpg` | Texture maps | 2-D colour / alpha textures. Loaded by `smTexture.cpp`. Referenced by name inside ASE `BITMAP` blocks or by material slot within `.smd` faces. |

---

## Directory Layout

```
bin/
├── Client/
│   ├── char/
│   │   ├── tmABCD/          # All player character assets (ALL 8 classes share this folder)
│   │   ├── monster/
│   │   │   └── <MonName>/   # One subdirectory per monster type
│   │   ├── npc/
│   │   │   └── <NpcName>/   # One subdirectory per NPC
│   │   └── Flag/            # Clan / guild flag object
│   ├── weapons/             # Special weapon overlays (arrow, crown, shields)
│   └── image/
│       └── Sinimage/
│           └── Items/
│               └── DropItem/ # Item-on-ground 3-D models (*.ASE / *.smd) + 2-D icons (*.bmp / *.tga)
└── Server/
    ├── char/
    │   ├── tmABCD/          # Player skeleton + motion files only (no textures)
    │   ├── monster/
    │   │   └── <MonName>/   # Monster skeleton + .inx (no textures)
    │   ├── npc/
    │   │   └── <NpcName>/   # NPC skeleton + .inx (no textures)
    │   └── Flag/            # Flag skeleton + .inx only
    └── GameServer/
        └── monster/         # Monster/NPC definition .inf files (stats, AI, loot)
```

### Client vs. Server Differences

The server `char/` tree mirrors the client tree in structure but **omits all texture files**
(`.bmp`, `.tga`, `.jpg`). Both sides carry `.inx`, `.smb`, `.smd`, and `.ASE` files because the
server needs bone/collision geometry for hit detection and path-finding. The server does not render.

File counts (verified):

| Directory | Client files | Server files | Notes |
|-----------|-------------|-------------|-------|
| `char/tmABCD/` | 2 664 | 2 201 | Diff is texture files (`.tga`/`.bmp`) absent from server |
| `char/monster/<name>/` | varies | varies | Same pattern: server has no textures |
| `char/npc/<name>/` | varies | varies | Same |
| `char/Flag/` | 4 | 2 | Client: `flag.inx`, `wow.smd`, `wow.bmp`, `wow01.bmp`; Server: `flag.inx`, `wow.smd` |

---

## Player Character System

### Overview of `char/tmABCD/`

All eight playable classes share a single directory: `bin/Client/char/tmABCD/`. The name
`tmABCD` is an abbreviation for the four Tempskron male classes (A = Mechanician, B = Fighter,
C = Pikeman, D = Archer) that were present in early development; Morayion classes (Knight,
Atalanta, Priestess, Magician) and female variants were added later into the same folder.

The directory contains **2 664 files** on the client (2 201 on the server) covering:

| Extension | Count (client) | Purpose |
|-----------|---------------|---------|
| `.inx` | 879 | Compiled armor/body model index (one per armor tier, see below) |
| `.smd` | 776 | Body and head mesh geometry |
| `.smb` | 48 | Skeleton + motion-clip files |
| `.inf` | 491 | Head-slot descriptors (one per face variant × job × face slot) |
| `.ASE` | 6 | Source 3ds Max meshes kept for a handful of entries |
| `.tga` / `.TGA` | ~276 | Body and face textures |
| `.bmp` / `.BMP` | ~170 | Body and face textures |

### Class Letter Codes

The `szArmorNumFile` table defined in `src/game/actors/ActorModelCatalog.cpp` and
declared in `src/game/actors/playmodel.h` maps the eight playable class rows to letter
prefixes used for all armor `.ini` / `.inx` filenames. `MAX_JOBNUM = 8`
(`src/game/actors/playmodel.h` — actually declared in a build-time macro; confirmed from the 8-row table).

| Row index | Letter prefix | Class (English name) | JOB_CODE constant | Skeleton Bip group |
|-----------|--------------|----------------------|------------------|-------------------|
| 0 | `A` / `Ca` | Mechanician | `JOB_CODE_MECHANICIAN` `0x00000001` | M1 (`m1.smb`) |
| 1 | `B` / `Cb` | Fighter | `JOB_CODE_FIGHTER` `0x00000002` | M1 (`m1.smb`) |
| 2 | `C` / `Cc` | Pikeman | `JOB_CODE_PIKEMAN` `0x00000004` | M4 (`m4.smb`) |
| 3 | `D` / `Cd` | Archer | `JOB_CODE_ARCHER` `0x00000008` | M2 (`m2.smb`) |
| 4 | `mA` / `Cma` | Knight | `JOB_CODE_KNIGHT` `0x00010000` | M1 (`m1.smb`) |
| 5 | `mB` / `Cmb` | Atalanta | `JOB_CODE_ATALANTA` `0x00020000` | M2 (`m2.smb`) |
| 6 | `mC` / `Cmc` | Priestess | `JOB_CODE_PRIEST` `0x00040000` | M5 (`m5.smb`) |
| 7 | `mD` / `Cmd` | Magician | `JOB_CODE_MAGICIAN` `0x00080000` | M3 (`m3.smb`) |

The `C`-prefixed variants (`Ca`, `Cb`, …, `Cma`, …) are **costume** (event/premium) armor sets
introduced later. They share the same skeleton Bip group as the base class.

Brood groups (BROOD_CODE): Mechanician / Fighter / Pikeman / Archer → `BROOD_CODE_TEMPSKRON = 1`;
Knight / Atalanta / Priestess / Magician → `BROOD_CODE_MORAYION = 2`.

### Armor `.ini` / `.inx` Naming Scheme

Each armor tier for each class has one `.ini` text descriptor and one compiled `.inx` cache:

```
char/tmABCD/
    A001.inx   ← Mechanician, armor tier 1 (default/naked)
    A002.inx   ← Mechanician, armor tier 2
    …
    A024.inx   ← Mechanician, armor tier 24
    Ca001.inx  ← Mechanician, costume tier 1
    …
    Ca012.inx  ← Mechanician, costume tier 12
    B001.inx   ← Fighter, tier 1
    …
    mD024.inx  ← Magician, tier 24
    Cmd012.inx ← Magician, costume tier 12
```

The mapping from the player's current armor item to the correct `.ini` / `.inx` is the
`szArmorNumFile[jobRow][armorIndex]` table (`src/game/actors/ActorModelCatalog.cpp`). Each entry is a bare
filename string (no path); the engine prepends `char\tmABCD\` at load time.

These are body-table slots, not positions in the item catalogue. The local
equipment path derives a slot from the equipped CODE; the remote path receives
a runtime `sItem` index and obtains the CODE first. Both use
`(CODE & sinITEM_MASK3) >> 8` directly, including the reserved interval between
`sin25` and `sin26`, then `ArmorJobNum` maps
numeric actor `JOBCODE_*` values to the rows above. The `JOB_CODE_*` constants
in the table are specialization bit masks, not those numeric actor job values.
`ActorAppearance.cpp` selects the comic table for `0x1000 < SizeLevel <= 0x1002`.

For Dragon Armor (DA122, `sinDA1 | sin22`), slot 22 in armor rows 0–5 selects
`<prefix>022.ini` in both normal and comic tables. Priestess/Magician robe rows
are independent. Do not derive all other filenames arithmetically from the item
ordinal or shift neighbors when fixing one entry. See
[catalogue and appearance contracts](../gameplay/items.md#catalogue-indices-and-equipped-appearance)
for cache/refresh and request-acceptance behavior. A `.ini` lookup can load its
existing `.inx` cache; absence of the text `.ini` alone is not a missing-model
diagnosis.

The table has 75 slots (`ARMOR_FILE_MAX = (sin58 >> 8) + 1`). New armor/robe
ordinals `sin26`–`sin30`, `sin56`–`sin58` select descriptor numbers 025–032 in
their respective class rows, at encoded slots 42–46 and 72–74. Existing costume
descriptors retain their normal/comic mappings at slots 47–71. These are explicit
table entries, not a rule for inferring future item filenames. The current
Dragon/Phoenix mapping shares descriptor 022 and remains a known appearance
ambiguity; descriptor 023 is already assigned to Frenzy, so shifting Phoenix
there does not establish its correct visual identity.

The `t` suffix on some `.inx` files (e.g. `A001t.inx`, `B003t.inx`) marks a **two-tone /
alternate-texture variant** of the same armor mesh (used for dyed or upgraded equipment
appearances).

### Contents of an Armor `.inx`

Reading `A001.inx` and `B001.inx` with `strings` confirms the structure stored in the
`smMODELINFO` struct:

```
char\tmABCD\tmbA01.ASE   ← szModelFile: the body mesh (ASE source or compiled SMD companion)
TAHA01                   ← HighModel.szModelName[0]
TBHA01                   ← HighModel.szModelName[1]
TLHA01                   ← HighModel.szModelName[2]
TAMA01                   ← DefaultModel.szModelName[0]
…
char\tmABCD\M1Bip.in     ← szLinkFile: Biped skeleton link (resolves to M1Bip.inx)
```

The three model-name groups (`HighModel`, `DefaultModel`, `LowModel`) correspond to LOD levels
(high / default / low detail), storing the texture-group names embedded in the ASE material.

### Head-Slot `.inf` Files

Separate from armor, each class has a set of face/head descriptors in `char/tmABCD/*.inf`. These
are referenced by the `szModel_*FaceName` arrays in `src/game/actors/playmodel.h` (Fighter through
Magician). There are `FACE_MODEL_MAX = 7` face model variants and `HEAREPOTION_MAX = 13` hair
potion tint levels for each.

Example for Fighter: `src/game/actors/playmodel.h`

```c
char *szModel_FighterFaceName[FACE_MODEL_MAX][HEAREPOTION_MAX] = {
    { "char\\tmABCD\\tmh-b01.inf", … "char\\tmABCD\\tmh-b13.inf" },  // [0] full face
    { "char\\tmABCD\\tmh-b01a.inf", … },   // [1] variant a
    { "char\\tmABCD\\tmh_b01b.inf", … },   // [2] variant b
    { "char\\tmABCD\\tmh-b01c.inf", … },   // [3] variant c
    { "char\\tmABCD\\tmh-b01b.inf", … },   // [4] mask/costume face-1
    { "char\\tmABCD\\tmh-b01t.inf", … },   // [5] mask/costume face-2
    { "char\\tmABCD\\TmhB-18t.inf", … },   // [6] 2010 World Cup event soccer ball head
};
```

Class-to-prefix mapping for `.inf` head files:

| Class | Prefix pattern | Example |
|-------|---------------|---------|
| Fighter | `tmh-b##` / `tmh_b##b` / `tmh-b##t` | `tmh-b01.inf`, `tmh-b01a.inf` |
| Mechanician | `tmh-a##` / `tmh_a##b` | `tmh-a01.inf` |
| Archer | `tfh-D##` / `tfh_d##b` | `tfh-D01.inf`, `tfh_D01b.inf` |
| Pikeman | `tmh-c##` / `tmh_c##b` / `tmhC-##c` | `tmh-c01.inf` |
| Knight | `Mmh-A##` / `Mmh_A##b` | `Mmh-A01.inf` |
| Atalanta | `Mfh-B##` / `Mfh_B##b` | `Mfh-B01.inf`, `Mfh-B01a.inf` |
| Priestess | `Mfh-C##` / `Mfh_C##b` | `Mfh-C01.inf` |
| Magician | `Mmh-D##` / `Mmh_D##b` | `Mmh-D01.inf` |

Each `.inf` head file contains only a few lines:

```
    MfhB01.ASE          ← source mesh filename (ASE)
    "MfhhB01"           ← high-detail texture group
    "MfhmB01"           ← medium-detail texture group
    "MfhlB01"           ← low-detail texture group
    M2bip.in            ← Bip skeleton link (M2 = Atalanta/Archer group)
```

(Example: `bin/Client/char/tmABCD/Mfh-B01.inf`, verified.)

### Skeleton Bip Link Files

Five `M#Bip.inx` files in `char/tmABCD/` act as skeleton-link manifests. They are referenced
from both body `.inx` and head `.inf` files via `szLinkFile`:

| File | Skeleton SMB | Associated classes |
|------|-------------|-------------------|
| `M1Bip.inx` | `m1.smb` (29 MB, full motion bank) | Mechanician, Fighter, Knight |
| `M2Bip.inx` | `m2.smb` | Archer, Atalanta |
| `M3Bip.inx` | `m3.smb` | Magician |
| `M4Bip.inx` | `m4.smb` | Pikeman |
| `M5Bip.inx` | `m5.smb` | Priestess |

The `m#.smb` files contain the full Biped hierarchy (`Bip01 Spine`, `Bip01 L UpperArm`, etc.)
with all motion keyframes baked in. Each per-class skeleton also has separate per-garment SMB
files (e.g. `tmbA01.smb`, `MfbC01.smb`) that carry the garment-specific bone animation used
when blending armor on top of the base skeleton.

Motion clips reside alongside the base skeletons:

```
char/tmABCD/
    m1.smb              ← base skeleton (all keyframes for M1 group)
    M1-motion1.smb      ← additional motion clip 1
    M1-motion2.smb      ← additional motion clip 2
    …
    M1-motion11.smb     ← additional motion clip 11
    m2.smb, M2-motion1.smb … M2-motion9.smb
    m3.smb, M3-motion1.smb … M3-motion6.smb
    m4.smb, M4-motion1.smb … M4-motion6.smb
    m5.smb, M5-motion1.smb … M5-motion6.smb
```

### Player Appearance Composition (Runtime)

At runtime, a player's visual model is assembled from three independent slots:

1. **Body slot** — driven by the equipped armor item CODE, converted to a body-table slot as described above.
   `szArmorNumFile[jobRow][armorIndex]` (`src/game/actors/ActorModelCatalog.cpp`) supplies the `.ini` filename. That
   file (or its `.inx` cache) gives `szModelFile` (the body ASE/SMD path) and `szLinkFile` (the
   Bip link). `AddModelDecode()` in `src/app/config/fileread.cpp` parses the `.ini` and calls
   `smASE_MergeBone()` to merge the motion clips into the skeleton pattern.

2. **Head/face slot** — driven by the player's face index and hair-potion tint. The client selects
   from `szModel_*FaceName[faceVariant][hairTintIndex]` (`src/game/actors/playmodel.h` ff.) to get an `.inf`
   filename. That `.inf` file names the head ASE mesh and its texture groups.

3. **Weapon slot** — the equipped weapon item's `DorpItem` code is used to build a path
   `Image\sinImage\Items\DropItem\it<code>.ASE`. For special-effect weapons (arrows, shields,
   crown), hardcoded paths are loaded at startup (`src/app/playmain.cpp`):
   ```
   PatArrow        = smASE_Read("weapons\\arrow.ase")
   PatEffectShield = smASE_Read("weapons\\Test8.ASE")
   PatSparkShield  = smASE_Read("weapons\\Mc3_sparkShield.ASE")
   PatDivineShield = smASE_Read("weapons\\Nt3_DivineI.ASE")
   PatGodlyShield  = smASE_Read("weapons\\Godly_Shield.ASE")
   PatCrown        = smASE_Read("weapons\\Crown.ASE")
   ```

   All three slots are fed to `AddLoaderPattern()` in `src/app/playmain.cpp` which dispatches to
   `smASE_Read()` / `smModelDecode()` as appropriate.

### Per-Class File Table

| Class | Body `.inx` prefix | Head `.inf` prefix | Skeleton SMB | Example body inx | Example head inf |
|-------|--------------------|--------------------|-------------|-----------------|-----------------|
| Mechanician | `A###`, `Ca###` | `tmh-A##` | `m1.smb` | `char/tmABCD/A001.inx` | `char/tmABCD/tmh-A01.inf` ✓ |
| Fighter | `B###`, `Cb###` | `tmh-B##` | `m1.smb` | `char/tmABCD/B001.inx` | `char/tmABCD/tmh-B01.inf` ✓ |
| Pikeman | `C###`, `Cc###` | `tmh-C##` | `m4.smb` | `char/tmABCD/C001.inx` | `char/tmABCD/tmh-C01.inf` ✓ |
| Archer | `D###`, `Cd###` | `tfh-D##` | `m2.smb` | `char/tmABCD/D001.inx` | `char/tmABCD/tfh-D01.inf` ✓ |
| Knight | `mA###`, `Cma###` | `Mmh-A##` | `m1.smb` | `char/tmABCD/mA001.inx` | `char/tmABCD/Mmh-A01.inf` ✓ |
| Atalanta | `mB###`, `Cmb###` | `Mfh-B##` | `m2.smb` | `char/tmABCD/mB001.inx` | `char/tmABCD/Mfh-B01.inf` ✓ |
| Priestess | `mC###`, `Cmc###` | `Mfh-C##` | `m5.smb` | `char/tmABCD/mC001.inx` | `char/tmABCD/Mfh-C01.inf` ✓ |
| Magician | `mD###`, `Cmd###` | `Mmh-D##` | `m3.smb` | `char/tmABCD/mD001.inx` | `char/tmABCD/Mmh-D01.inf` ✓ |

Note: Head `.inf` files use the `.inf` extension (not `.ini`). Body descriptors use `.ini`
(cached as `.inx`). All eight head `.inf` files confirmed present in `bin/Client/char/tmABCD/`.
Note that the first-pass docs listed the old-world class heads as lowercase (e.g. `tmh-a01.inf`);
on disk they are capitalised (`tmh-A01.inf`, `tmh-B01.inf`, `tmh-C01.inf`). The naming pattern
matches the `szModel_*FaceName` arrays in `src/game/actors/playmodel.h`.

---

## Monster Assets

### Directory Structure

Each monster has its own subdirectory under `char/monster/`:

```
bin/Client/char/monster/
    Beetle/
        beetle.inx      ← compiled model index (body + motion table)
        beetle.smd      ← body mesh geometry
        beetle.smb      ← skeleton/bone file
        mbeetle.smb     ← alternate motion SMB
        beetle.TGA      ← skin texture
    Golem/
        golem.inx
        golem-skin.smd
        golem-skin.smb
        golem-ani-01.smb … golem-ani-05.smb   ← motion clips
        Golem.bmp, Golem#2.bmp                ← textures
```

There are **187** monster subdirectories in `char/monster/` (client side, confirmed).

### Naming Conventions

The `.inx` file is usually named after the folder (e.g. `beetle.inx`, `golem.inx`). Some
monsters have multiple `.inx` files for variant LODs (e.g. `golem.inx`, `golem-01.inx`). The
`beetle.inx` binary reveals the referenced ASE paths and texture group names:

```
Char\Monster\Beetle\beetle.ASE     ← body mesh source
Char\Monster\Beetle\mbeetle.ASE   ← alternate/motion mesh
body-h                             ← high-detail texture group
leg_h
eye-h
arm-h
```

### Link from Monster `.inf` to Model Files

The monster stat definition file (in `bin/Server/GameServer/monster/*.inf`) contains the key:

```
*모양파일   "char\monster\Beetle\Beetle.INI"
```

This is the `lpCharInfo->szModelName` field set by `smCharDecode()` in `src/app/config/fileread.cpp` (line
4440-4446 per `docs/data/monster-inf-format.md`). The client reads that string and calls
`smModelDecode("char\\monster\\Beetle\\Beetle.INI", &modelInfo)`. `smModelDecode()` immediately
tries `smFindFile(szFile, "inx", &dwFileLen)` — i.e. it looks for `beetle.inx` in the same
directory. If found and ModelIndex::IsSupportedFileSize(dwFileLen), the reader converts the matching fixed disk layout.
Otherwise it falls back to parsing the `.INI` text form (see INX Cache section below).

### Dungeon / Dummy Monsters

Some monster directories (`d_fi/`, `d_ar/`, `d_atal/`, `d_kn/`, `d_meca/`, `d_pa/`, `d_pr/`,
`d_magi/`) hold copies of player-class models used as dummy targets or event objects. They follow
the same file layout as regular monsters.

---

## NPC Assets

NPCs follow the same pattern as monsters, one subdirectory per NPC under `char/npc/`:

```
bin/Client/char/npc/
    Ahin/
        Ahin.inx        ← body model index
        Ahin.smd        ← body mesh
        Ahin.smb        ← body skeleton
        Ahinf.inx       ← facial/secondary model index
        Ahinf.smb       ← facial skeleton
        Ahin-body.tga   ← body texture
        Ahin-head.tga   ← head texture
    Hunter/
        hunter.inx
        Hunter.smd
        Hunter.smb
        Hunter.tga
        Hunterf.tga     ← face texture variant
        mHunter.smb     ← motion skeleton
```

The `Ahin.inx` binary reveals:

```
char\npc\Ahin\Ahin.ASE    ← body mesh source
char\npc\Ahin\Ahin.ASE    ← (repeated — body + alternate entry)
Ahin_h                    ← high-detail texture group
Ahin_m                    ← medium-detail texture group
char\npc\Ahin\Ahinf.in    ← link to facial motion file
```

There are **84** NPC subdirectories on the client (counted from the directory listing). NPC
models are loaded client-side by `smCharDecode()` called from `src/app/playmain.cpp` (line 1452
per existing docs), passing the `.npc` file path; the `*모양파일` key inside that file gives the
model INI path which then resolves to the `.inx` cache as described above.

---

## Flag Asset

The clan/guild flag is a single object under `char/Flag/`:

```
bin/Client/char/Flag/
    flag.inx       ← compiled model index
    wow.smd        ← flag mesh geometry
    wow.bmp        ← default flag texture
    wow01.bmp      ← alternate flag texture

bin/Server/char/Flag/
    flag.inx
    wow.smd
```

The server retains `wow.smd` for collision/flag-capture hit detection. Textures are client-only.

---

## Weapon Assets

Special-effect weapon overlays are stored in `bin/Client/weapons/`:

```
bin/Client/weapons/
    arrow.smd          ← projectile arrow mesh
    arrow.tga          ← arrow texture
    Crown.smd          ← Crown of Tempskron model
    crown.tga          ← crown texture
    Godly_Shield.smd   ← Godly Shield overlay
    Godlysheild.bmp
    Mc3_sparkShield.smd ← Spark Shield (Mechanician skill)
    Mc3_sparkShield.bmp
    Nt3_DivineI.smd    ← Divine Shield (Priestess skill)
    Nt3_DivineI.bmp
    Test8.smd          ← generic shield effect mesh
    ds103-2x2.tga
    bang2.bmp          ← bang/hit splash sprite
```

All files in `weapons/` are loaded at startup via hardcoded `smASE_Read()` calls in
`src/app/playmain.cpp` (confirmed from strings extraction). There is no runtime index file;
the weapons directory is purely client-side.

Regular equipped weapons (swords, bows, wands, etc.) are not in `weapons/`; they are part of the
item system and their 3-D models live in
`bin/Client/image/Sinimage/Items/DropItem/it<code>.ASE` / `it<code>.smd`
(590 model files in that directory, confirmed). The path is built at runtime in `src/game/world/playsub.cpp`
as `"Image\\sinImage\\Items\\DropItem\\it%s.ASE"` using the item's `DorpItem` code string.

---

## Runtime Load Chain

### Step 1 — Monster/NPC identification

The server calls `smCharDecode(path, &lpCharInfo, &lpMonInfo, 0)` in `src/app/config/fileread.cpp` to load
a `.inf` or `.npc` file. This sets `lpCharInfo->szModelName` to the value of the `*모양파일` key
(e.g. `"char\\monster\\Beetle\\Beetle.INI"`).

### Step 2 — Model INX cache lookup (`smModelDecode`)

```
smModelDecode(szModelName, &modelInfo)         ← src/app/config/fileread.cpp
    szFile = ChangeFileExt(szModelName, "inx") ← swap extension
    lpFile = smFindFile(szFile, "inx", &dwFileLen)
    if (lpFile && ModelIndex::IsSupportedFileSize(dwFileLen))
        ModelIndex::Read(lpFile, dwFileLen, smModelInfo) ← convert and validate
        NormalizeImportedAnimationSkills(...)            ← compatible imported catalogs only
        ModelKeyWordDecode(dwCode, &smModelInfo)          ← XOR-decode
        return &smModelInfo                               ← done, skip .INI parse
    else
        AddModelDecode(szModelName, &modelInfo)           ← parse text .INI
```

### Step 3 — Text `.INI` parse (`AddModelDecode`)

`AddModelDecode()` in `src/app/config/fileread.cpp` reads the text `.ini` file line by line:

- Sets `Info->szModelFile` to the ASE/SMD mesh path (e.g. `char\tmABCD\tmbA01.ASE`).
- Collects motion-file list into `szMotionFileList[]`.
- Calls `smASE_MergeBone(Info->szMotionFile, szMotionFileList, count)` to build the combined
  skeleton + motion pattern (`smPAT3D*`).
- On success, writes back `fwrite(Info, sizeof(smMODELINFO), 1, fp)` to create the `.inx` cache
  for next time.

### Step 4 — Mesh load (`smASE_Read` / `smASE_ReadBone`)

`DinaPat[Num].Pat = smASE_ReadBone(szFileName)` (for skeleton `.smb` files) or
`smASE_Read(modelInfo.szModelFile)` (for body/mesh `.smd` / `.ASE` files) — called from
`src/game/actors/character.cpp` — loads the binary or ASCII geometry into the runtime `smPAT3D` scene graph.

### Step 5 — Player body reassembly

When a player equips armor, the client:

1. Converts the equipped CODE into a body-table slot, selects the class row via
   `ArmorJobNum`, and looks up the normal or comic filename in
   `src/game/actors/ActorModelCatalog.cpp` (e.g. `"A005.ini"`).
2. Prepends `szArmorDirectory` (`"char\\tmABCD\\"`) and sets `PatLoading`.
3. Calls `AddLoaderPattern(actor, szBodyFile, actor->smCharInfo.szModelName2)`
   in `src/game/actors/ActorLoading.cpp`. This queues the body and existing head
   together; it does not independently choose a new face or hair.
4. `CreateLoaderThread()` currently executes `smLoaderThreadProc()` synchronously.
   The loader calls `smPattern.LoadCharactor()` for the body; the model decoder
   can satisfy a text descriptor path through its existing INX cache. An embedded
   `szSubModelFile` takes precedence over the requested secondary head. Otherwise
   it loads the supplied head, attaches both patterns and clears `PatLoading`.
   The appearance setters report request acceptance, not the loader's result.
5. Weapon attachment is a separate path: the item's `DorpItem` code resolves a
   ground/equipment model path consumed by `smASE_Read()`.

### Summary Table

| Entity type | Key → path function | Loader function | Primary files |
|-------------|--------------------|-----------------|----|
| Player body | CODE → body-table slot → normal/comic class row → `char\tmABCD\<X###>.ini` → `.inx` | `smModelDecode()` / `AddModelDecode()` | `<X###>.inx`, `<body>.smd`, linked skeleton `.smb` |
| Player head | `szModel_*FaceName[face][hair]` → `char\tmABCD\<X##>.inf` | `smModelDecode()` | `<head>.smd`, `<head>.smb` |
| Player skeleton | From `.ini` / `.inf` `szLinkFile` → `char\tmABCD\M#Bip.inx` | `smASE_ReadBone()` | `m#.smb`, `M#-motion#.smb` |
| Monster | `*모양파일` in `.inf` → `char\monster\<Name>\<Name>.INI` → `.inx` | `smModelDecode()` | `<name>.inx`, `<name>.smd`, `<name>.smb` |
| NPC | `*모양파일` in `.npc` → `char\npc\<Name>\<Name>.INI` → `.inx` | `smModelDecode()` | `<name>.inx`, `<name>.smd`, `<name>.smb` |
| Flag | hardcoded path `char\Flag\flag.inx` | `smModelDecode()` | `flag.inx`, `wow.smd` |
| Weapon overlay | hardcoded `smASE_Read("weapons\\<name>.ASE")` | `smASE_Read()` | `<weapon>.smd` / `.ASE` |
| Equip weapon | `DorpItem` code → `Image\sinImage\Items\DropItem\it<code>.ASE` | `smASE_Read()` | `it<code>.ASE` / `.smd` |

---

## INX Cache Details

The `.inx` file is a raw binary dump of `struct smMODELINFO` (defined in
`src/smLib3d/smType.h`, original disk size 67,084 or extended disk size 95,268 bytes; native smMODELINFO currently matches the extended layout). Fields include:

| Field | Type | Meaning |
|-------|------|---------|
| `szModelFile[64]` | char[] | Relative path to the body ASE/SMD mesh |
| `szMotionFile[64]` | char[] | Relative path to the primary skeleton/motion SMB |
| `szSubModelFile[64]` | char[] | Relative path to a secondary sub-mesh (optional) |
| `HighModel` | `_MODELGROUP` | Up to 4 texture-group names for high-detail LOD |
| `DefaultModel` | `_MODELGROUP` | Up to 4 texture-group names for default LOD |
| `LowModel` | `_MODELGROUP` | Up to 4 texture-group names for low-detail LOD |
| `MotionInfo[512]` | `smMOTIONINFO[]` | Per-motion table (start frame, end frame, event frames, job mask) |
| `MotionCount` | DWORD | Number of valid entries in `MotionInfo` |
| `szLinkFile[64]` | char[] | Path to the Bip skeleton link file (e.g. `char\tmABCD\M1Bip.in`) |
| `szTalkLinkFile[64]` | char[] | Path to a secondary talk-motion link file |
| `szTalkMotionFile[64]` | char[] | Path to a talk/idle motion SMB |
| `TalkMotionInfo[30]` | `smMOTIONINFO[]` | Talk motion table |
| `NpcMotionRate[]` | int[] | Per-motion idle-rate weights for NPCs |

Selected motion fields use a filename-keyed byte permutation/mask operation
(`ModelKeyWordDecode()` and `MotionKeyWordDecode()` in
`src/app/config/fileread.cpp`), not whole-file XOR encryption. If the `.inx` exists but its file size does not exactly equal
a supported ModelIndex disk size, it is ignored and the source `.ini` is re-parsed and a new `.inx` written.

For both complete INX layouts and conversion checks, see
[INX model index](inx-and-model-index-format.md) and `src/smLib3d/ModelIndex.cpp`.
Mesh/bone serialization is a separate family documented in
[SMD/SMB](../engine/smd-smb-format.md); the former smtoase header is not present
in this checkout.

### Current INX compatibility and failure boundary

ModelIndex accepts both 120-byte and 172-byte motion-entry layouts; the latter
stores 52 uint16 item codes, not 104 entries. Its structural validation happens
after destination conversion. Keyword decoding is separate: smModelDecode
returns failure on a keyword mismatch rather than taking the raw-read fallback.
AddModelDecode currently writes the extended native layout, pinned by assertions.
The complete field offsets, validation limits, imported skill-index normalization
and failure semantics are in [the INX reference](inx-and-model-index-format.md).
