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

The common model loader preserves the mesh/motion split for players, NPCs,
monsters and other externally skinned objects. Native SMDs reference their SMB
by a relative path and bone names; they do not embed that SMB's hierarchy or
animation keys. INX motion selection remains authoritative, including composed
source ranges. Replacing a body/head mesh can reuse the same cached immutable
SMB while each actor retains its own pose. Self-contained models retain their
own hierarchy and local animation. See the [native binding contract](../engine/smd-smb-v2-format.md#external-smb-binding-metadata-version-6).

| Extension | Full Name | Role |
|-----------|-----------|------|
| `.smd` | SMD Model data | Binary geometry, UVs, materials and optional animation. The native version-2 container is described in [SMD/SMB V2](../engine/smd-smb-v2-format.md). Original `SMD Model data Ver 0.62` records are also decoded; signature, not extension alone, selects the decoder. |
| `.smb` | SMD Motion/Bone | Skeleton and motion assets using the same versioned container family as `.smd`. Original files commonly contain Biped nodes; the native API does not restrict names to `Bip01`. Loaded alongside a skinned mesh, including composed motion lists and their source range table. |
| `.inx` | Model Index (compiled binary cache) | Filename/motion-keyword-obfuscated fixed-layout model index (declared in `src/assets/models/ModelMetadata.h`). Written by `smModelDecode()` / `AddModelDecode()` in `src/app/config/fileread.cpp` the first time a model `.ini` / `.inf` is parsed; re-read on subsequent loads when its size matches one of ModelIndex's supported layouts. Stores the path to the source ASE/SMD file, the motion file path, and the full motion table. |
| `.inf` | Info / Config text file (model INI) | Plain-text key-value file used in two distinct contexts: (1) as a **head-slot descriptor** in `char/tmABCD/` — contains a few lines pointing to an ASE mesh and naming texture groups; (2) as a **monster/NPC definition** in `GameServer/monster/` — the full stat + AI + loot definition parsed by `smCharDecode()`. See [docs/data/monster-inf-format.md](monster-inf-format.md). |
| `.ini` | Model ini (armor slot descriptor) | Plain-text file pointed to by `szArmorNumFile[][]` in `src/game/actors/playmodel.h`. One file per armor tier per class; lists the body-mesh ASE path, texture group names, and the Bip link file (e.g. `M1Bip.in`). Parsed by `AddModelDecode()` in `src/app/config/fileread.cpp`. The compiled result is cached as a same-name `.inx`. |
| `.ASE` / `.ase` | 3ds Max ASE scene | Source geometry, materials, hierarchy and animation imported by `smLib3d::Load` through `ImportAse.cpp`. Game loading uses the native cache/publication policy; tools can select `ReadOnly`. A valid SMD/SMB companion can satisfy a source path without requiring the ASE file. |
| `.bmp` / `.tga` / `.jpg` / `.png` | Texture maps | Material images imported by native `ImageCodec.cpp`; effect/UI references use `EffectMaterials.cpp`. GPU image loading reuses the shared image decoder and backend texture caches. |

---

## Directory Layout

```
bin/
├── Client/
│   ├── char/
│   │   ├── tmABCD/          # All player character assets (all 11 classes share this folder)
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

All eleven playable classes share a single directory: `bin/Client/char/tmABCD/`. The name
`tmABCD` is an abbreviation for the four Tempskron male classes (A = Mechanician, B = Fighter,
C = Pikeman, D = Archer) that were present in early development; Morayion classes (Knight,
Atalanta, Priestess, Magician), female variants and the Assassin, Shaman and Martial Artist
were added later into the same folder.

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
declared in `src/game/actors/playmodel.h` has one row per class (`MAX_JOBNUM = 11`,
`src/network/protocol/smPacket.h`); `ArmorJobNum[JOB_CODE]` (`src/game/actors/ActorAppearance.cpp`)
picks the row. The letter prefixes name every armor `.ini` / `.inx` file; the three newer classes
ship only the compiled `.inx` descriptors, which the `.ini` names in the table resolve to.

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
| 8 | `e` / `Ce` | Assassin | `JOB_CODE_ASSASSIN` `0x00000010` | M6 (`m6.smb`) |
| 9 | `me` / `Cme` | Shaman | `JOB_CODE_SHAMAN` `0x00100000` | M7 (`m7.smb`) |
| 10 | `f` / `Cf` | Martial Artist | `JOB_CODE_MARTIALARTIST` `0x00000020` | M8 (`m8.smb`) |

The `C`-prefixed variants (`Ca`, `Cb`, …, `Cma`, …) are **costume** (event/premium) armor sets
introduced later. They share the same skeleton Bip group as the base class. The rows of the
three newer classes follow the Archer row's ordinal layout; the Martial Artist costumes `Cf007`
and `Cf009` exist in no client, so those two slots show the plain `f001` body.

Brood groups (BROOD_CODE): Mechanician / Fighter / Pikeman / Archer / Assassin / Martial Artist →
`BROOD_CODE_TEMPSKRON = 1`; Knight / Atalanta / Priestess / Magician / Shaman →
`BROOD_CODE_MORAYION = 2`.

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
are referenced by the `szModel_*FaceName` arrays in `src/game/actors/playmodel.h`, one per class;
`GetJobFaceTable(jobCode)` returns the array of a class, and the head lookups, the job-change
face swap and the server's `CheckUserModel` all go through it. There are `FACE_MODEL_MAX = 7` face model variants and `HEAREPOTION_MAX = 13` hair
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
| Assassin | `Tfh-E##` / `Tfh-E##a`…`c` | `Tfh-E01.inf` |
| Shaman | `Mmh-E##` / `Mmh-E##a`…`c` | `Mmh-E01.inf` |
| Martial Artist | `tfh-f##` / `tfh-f##a`…`c` | `tfh-f01.inf` |

The three newer classes have tier faces (`a`, `b`, `c`) only for the faces `01`–`03`; tinted
faces `04`–`13` exist only untiered, so their tier rows reuse the untiered tinted face. Their
event rows use `##18t`.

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

Eight `M#Bip.inx` files in `char/tmABCD/` are the class rig manifests. Each names a base body
mesh, the class motion file and the full motion table, and links to itself; every armor index
and head descriptor of the class links to it through `szLinkFile`, so bodies and heads swap
while the rig stays (counts of linking indexes in the original client):

| File | Rig SMB | Base body | Linked from (armor rows / head prefixes) |
|------|---------|-----------|-------------------------------------------|
| `M1Bip.inx` | `m1.smb` (116 MB) | `tmbA11` | `A`, `B`, `mA`, `Ca`, `Cb`, `Cma`; `tmh-A`, `tmh-B`, `Mmh-A` |
| `M2Bip.inx` | `m2.smb` | `tfbD01` | `D`, `mB`, `Cd`, `Cmb`; `tfh-D`, `Mfh-B` |
| `M3Bip.inx` | `m3.smb` | `MmbD01` | `mD`, `Cmd`; `Mmh-D` |
| `M4Bip.inx` | `m4.smb` | `tmbC11` | `C`, `Cc`; `tmh-C` |
| `M5Bip.inx` | `m5.smb` | `MfbC01` | `mC`, `Cmc`; `Mfh-C` |
| `M6bip.inx` | `m6.smb` | `TfbE02` | `e`, `Ce`; `tfh-E` |
| `M7Bip.inx` | `m7.smb` | `MmbE01` | `me`, `Cme`; `Mmh-E` |
| `M8Bip.inx` | `m8.smb` | `TfbF27` | `f`, `Cf`; `tfh-F` |

Each `m#.smb` is the merged class timeline: the Biped hierarchy with every motion on one
timeline and its source range table (`sourceMotionRanges`), which the linked indexes' motion
tables address. The `M#-motion#.smb` files are the separate motion sources it was merged from
(`AddModelDecode` merges them only when the `m#.smb` target is absent); the game loads only
`m#.smb`. Body meshes that have a same-stem SMB of their own (`tmbA01.smb`, `MfbC01.smb`, ...)
are nevertheless bound to the linked class rig: no index names those SMB files and the loader
never reads them.

```
char/tmABCD/
    m1.smb              ← class rig and merged timeline (loaded)
    M1-motion1.smb … M1-motion14.smb   ← merge sources (not loaded)
    m2.smb … m8.smb, M#-motion#.smb    ← likewise per class
```

### Player Appearance Composition (Runtime)

At runtime, a player's visual model is assembled from three independent slots:

1. **Body slot** — driven by the equipped armor item CODE, converted to a body-table slot as described above.
   `szArmorNumFile[jobRow][armorIndex]` (`src/game/actors/ActorModelCatalog.cpp`) supplies the `.ini` filename. That
   file (or its `.inx` cache) gives `szModelFile` (the body ASE/SMD path) and `szLinkFile` (the
   Bip link). `AddModelDecode()` in `src/app/config/fileread.cpp` parses the `.ini` and calls
   native `MergeSkeletons` with `FirstSourceReference` to create an absent SMB.
   The first occurrence of each joint supplies its reference data; later files
   contribute channels and source ranges in declaration order.

2. **Head/face slot** — driven by the player's face index and hair-potion tint. The client selects
   from `szModel_*FaceName[faceVariant][hairTintIndex]` (`src/game/actors/playmodel.h` ff.) to get an `.inf`
   filename. That `.inf` file names the head ASE mesh and its texture groups.

3. **Weapon slot** — the equipped weapon item's `DorpItem` code is used to build a path
   `Image\sinImage\Items\DropItem\it<code>.ASE`. For special-effect weapons (arrows, shields,
   crown), hardcoded paths are loaded at startup (`src/app/playmain.cpp`):
   ```
   PatArrow        = loadEquipment("weapons\\arrow.ase")
   PatEffectShield = loadEquipment("weapons\\Test8.ASE")
   PatSparkShield  = loadEquipment("weapons\\Mc3_sparkShield.ASE")
   PatDivineShield = loadEquipment("weapons\\Nt3_DivineI.ASE")
   PatGodlyShield  = loadEquipment("weapons\\Godly_Shield.ASE")
   PatCrown        = loadEquipment("weapons\\Crown.ASE")
   ```

   Body and head use `AddLoaderPattern()` in `src/game/actors/ActorLoading.cpp`.
   It loads immutable `CharacterModel` resources and installs independent actor
   poses through `SetModels`. Equipment resources use `LoadCharacterModel`
   separately and retain their own attachment state. `loadEquipment` is the
   startup-local load/error boundary; the crown also supplies `szClowImage` as
   its material override.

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
| Assassin | `e###`, `Ce###` | `Tfh-E##` | `m6.smb` | `char/tmABCD/e001.inx` | `char/tmABCD/Tfh-E01.inf` ✓ |
| Shaman | `me###`, `Cme###` | `Mmh-E##` | `m7.smb` | `char/tmABCD/me001.inx` | `char/tmABCD/Mmh-E01.inf` ✓ |
| Martial Artist | `f###`, `Cf###` | `tfh-f##` | `m8.smb` | `char/tmABCD/f001.inx` | `char/tmABCD/tfh-f01.inf` ✓ |

Note: Head `.inf` files use the `.inf` extension (not `.ini`). Body descriptors use `.ini`
(cached as `.inx`). All eleven head `.inf` files confirmed present in `bin/Client/char/tmABCD/`.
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

There are **84** NPC subdirectories on the client (counted from the directory listing). The
client never reads `.npc` files. Only the server parses them (`STG_AREA::OpenNpc()` →
`smCharDecode()`, `src/Server/OnSever.cpp:6527`), where the `*모양파일` key sets
`smCharInfo.szModelName` to the model INI path. The server loads that model itself, then
broadcasts the NPC's `smCHAR_INFO` in `smTRNAS_PLAYERINFO`. The client takes the model path from
the received `szModelName` and loads it with `AddLoaderPattern()`
(`src/network/protocol/ActorInfoMessages.cpp:289–296`); the INI then resolves to the `.inx` cache
as described above. `szModelName2` arrives empty for NPCs because `smCharDecode()` clears it
(`src/app/config/fileread.cpp:4356`). The only client-side `smCharDecode()` call for an `.npc` is
the debug admin preview `SetNextNpcPattern()` (`src/app/playmain.cpp:1293–1322`); its file list is
filled only in `_W_SERVER` builds (`playmain.cpp:1586–1589`), from `GameServer\npc\`.

NPC bodies may also be self-contained glTF binaries: the NPC `.ini` names a `.glb` with a bare
`*모양파일` token and declares no `*동작파일`/`*동작모음`. A GLB mesh can instead keep the NPC's
original SMB: then the `.ini` keeps its `*동작파일` and the GLB is bound to it by joint names, as
player armor GLBs are bound to the class rig (see
[GLB authoring, section 10](../engine/glb-authoring.md#10-stage-objects-and-model-animation)). The native loader converts it to an `.smd`
(plus `smTextures/*.png` on the client) on first load. The full procedure, including `.inx`
distribution, scale and animation mapping, is in
[Adding an NPC with a glTF (.glb) model](../npc/npc-system-and-dispatch.md#adding-an-npc-with-a-gltf-glb-model).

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

The listed special equipment models are requested by `loadEquipment` in
`src/app/playmain.cpp`, using `Priston::Assets::LoadCharacterModel`. This is an
explicit path list, not an enumeration of every file in `weapons/` or a separate
runtime index. Missing resources are logged at that boundary.

Regular equipped weapons (swords, bows, wands, etc.) are not in `weapons/`; they are part of the
item system and their 3-D models live in
`bin/Client/image/Sinimage/Items/DropItem/it<code>.ASE` / `it<code>.smd`
(590 model files in that directory, confirmed). The path is built at runtime in `src/game/world/playsub.cpp`
as `"Image\\sinImage\\Items\\DropItem\\it%s.ASE"` using the item's `DorpItem` code string.

---

## Runtime Load Chain

### Step 1 — Monster/NPC identification

The server calls `smCharDecode(path, &lpCharInfo, &lpMonInfo, 0)` in `src/app/config/fileread.cpp` to load
a `.inf` file (`src/Server/OnSever.cpp:1623`); `OpenNpc()` loads a `.npc` with the NPC's
`szChatMessage` as the fourth argument (`OnSever.cpp:6527`). This sets `lpCharInfo->szModelName` to the value of the `*모양파일` key
(e.g. `"char\\monster\\Beetle\\Beetle.INI"`). Clients receive that string in the actor's
`smCHAR_INFO`; they do not parse `.inf` or `.npc` files.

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
- For each absent body/talk SMB target, loads the declared motion sources in
  order with native `Skeleton` or `Talk` import roles. `MergeSkeletons` with
  `FirstSourceReference` preserves each joint's first reference and emits
  `sourceMotionRanges`; `Save` publishes the native SMB. Existing SMB files are
  left for the native loader to decode and validate. Composition failure is
  logged and causes metadata loading to fail.
- The existing role/debug policy controls INX writing: a non-server client with
  debug mode disabled sets the global `quit` flag and returns after
  parsing/merging (`src/app/config/fileread.cpp:973–978`), so such a client
  shuts down instead of writing the `.inx`; ship the server-generated `.inx`
  with the client. Otherwise the writer
  applies the filename/motion keyword encodings and writes the extended
  95,268-byte `smMODELINFO` layout. This remains an independent fixed-width
  metadata boundary; native model objects are never serialized this way.

### Step 4 — Native mesh and skeleton load

`Priston::Assets::LoadCharacterModel` in `src/assets/models/PatternCache.cpp`
decodes INI/INX metadata, passes the mesh path and optional skeleton dependency
to `smLib3d::Load`, and owns the result as `shared_ptr<const smLib3d::Model>`.
The native loader selects V1, V2, ASE or GLB decoding, resolves the skeleton
and applies its upgrade policy. Cache identity includes the normalized model
and skeleton paths and import role. Cache entries are weak; live resources
retain ownership. Each actor has independent poses, motion state and group
selection. One-based INX `MotionFrame` selectors are checked against source
ranges and offset once; they are not independent clip indices.

Loads and builds run outside the cache lock and in parallel: the game's INI
reader keeps its line scratch per thread and writes a compiled INX under another
name before renaming it, a model another load published meanwhile is taken
instead of a second copy, and a character model being built is waited for by a
second request (which runs its job when it is still queued).
`PreloadCharacterModel` decodes and builds the model on a background job.

The world's often-used models (`StartOftenModelPreloads`: armor, faces, items,
NPCs, about 1,380 loads) are preloads, one per name, started when the opening
(login and character choice) starts; entering the world finds them building or
built. 32 armor models load in 2.3-2.6 s one after another and build in
0.67-0.74 s this way, for 0.7 ms on the calling thread. The model caches
outlive a return to the character choice (`ClosePat3D`); `ClosePatterns`,
when the client or server closes, waits for outstanding preloads and clears
them.

`FieldModels` (`src/assets/models/FieldModels.{h,cpp}`) learns the models each
field shows: every actor model the loader loads joins the list of the field the
player stands in (`cache/field-models/<field>.txt`, a name a line), and
`LoadStageFromField` preloads a field's list, so its monsters and NPCs spawn
from the cache (a monster that loaded in 6 to 147 ms on the game thread takes
0.02 ms). The two most recently loaded fields keep their preloads; an older
field's are retired.

A client keeps retired character models (`RetireCharacterModel`, monsters that
die or leave) most recently retired first while their estimated bytes fit a
budget (`SetRetainedCharacterBudget`, 256 MB), instead of draining a ring of 33
retirements, so a respawn finds its model loaded.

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
   The loader calls `LoadCharacterModel()` for the body; the model decoder
   can satisfy a text descriptor path through its existing INX cache. An embedded
   `szSubModelFile` takes precedence over the requested secondary head. Otherwise
   it loads the supplied head, installs the models and clears `PatLoading`.
   `AddLoaderPattern` returns the completed synchronous request's `Result`.
   A secondary model failure is logged; a successfully loaded body can still
   be installed without it. A body load failure retains the previous models.
5. Weapon attachment is a separate path: the item's `DorpItem` code resolves a
   ground/equipment model path consumed by the native model loader.

### Summary Table

| Entity type | Key → path function | Loader function | Primary files |
|-------------|--------------------|-----------------|----|
| Player body | CODE → body-table slot → normal/comic class row → `char\tmABCD\<X###>.ini` → `.inx` | `smModelDecode()` / `AddModelDecode()` | `<X###>.inx`, `<body>.smd`, linked skeleton `.smb` |
| Player head | `szModel_*FaceName[face][hair]` → `char\tmABCD\<X##>.inf` | `smModelDecode()` | `<head>.smd`, `<head>.smb` |
| Player skeleton | From `.ini` / `.inf` `szLinkFile` → `char\tmABCD\M#Bip.inx` | `smLib3d::Load` skeleton dependency / `MergeSkeletons` for an absent target | `m#.smb`, `M#-motion#.smb` |
| Monster | `*모양파일` in `.inf` → `char\monster\<Name>\<Name>.INI` → `.inx` | `smModelDecode()` | `<name>.inx`, `<name>.smd`, `<name>.smb` |
| NPC | `*모양파일` in `.npc` → `char\npc\<Name>\<Name>.INI` → `.inx` | `smModelDecode()` | `<name>.inx`, `<name>.smd`, `<name>.smb` |
| Flag | hardcoded path `char\Flag\flag.inx` | `smModelDecode()` | `flag.inx`, `wow.smd` |
| Weapon overlay | hardcoded `LoadCharacterModel("weapons\\<name>.ASE")` | `LoadCharacterModel()` | `<weapon>.smd` / `.ASE` |
| Equip weapon | `DorpItem` code → `Image\sinImage\Items\DropItem\it<code>.ASE` | `LoadCharacterModel()` | `it<code>.ASE` / `.smd` |

---

## INX Cache Details

The `.inx` file is a raw binary dump of `struct smMODELINFO` (defined in
`src/assets/models/ModelMetadata.h`, original disk size 67,084 or extended disk size 95,268 bytes; native smMODELINFO currently matches the extended layout). Fields include:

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
a supported ModelIndex disk size, it is ignored and the source `.ini` is re-parsed; a new `.inx` is
written only by the server or a DebugMode client (see Step 3 above).

For both complete INX layouts and conversion checks, see
[INX model index](inx-and-model-index-format.md) and `src/assets/models/ModelIndex.cpp`.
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
