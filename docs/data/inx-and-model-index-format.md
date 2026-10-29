# `.inx` Model-Index Format and Character `.ini` Config

## Purpose

Every renderable character, NPC, monster, and prop in PTClassic is described by a pair of
files:

1. **`<name>.ini`** — a human-readable text config (EUC-KR Korean encoding) that lists the
   source ASE file, motion ASE files, LOD mesh-node names, and per-motion frame ranges.
2. **`<name>.inx`** — a binary serialisation of the fully-parsed `smMODELINFO` struct
   produced by reading the `.ini` and (optionally) compiling the referenced ASE files.

The `.inx` is the compiled cache; the engine checks for it first.  If the `.inx` is absent
or has the wrong size the engine falls back to re-parsing the `.ini` (which in turn may need
to re-parse the `.ase` and regenerate `.smd`/`.smb` files).  The binary reader converts either supported disk layout into smMODELINFO. ASE
parsing remains available when a required binary mesh/skeleton cache is absent;
cache availability, not a universal no-text-at-runtime guarantee, selects the path.

---

## Key Files

| File | Role | Source ref |
|------|------|-----------|
| `src/app/config/fileread.cpp` | Parses `.ini` (`AddModelDecode`), reads/writes `.inx` (`smModelDecode`) | primary |
| `src/assets/models/ModelMetadata.h` | Defines `smMODELINFO`, `smMOTIONINFO`, `_MODELGROUP` | struct defs |
| `src/smLib3d/src/ImportAse.cpp`, `Animation.cpp`, `Library.cpp` | Native ASE import, skeleton composition and SMD/SMB publication | ASE→smd/smb |
| `src/platform/common/AssetPath.cpp` | Logical path helpers `smFindFile`, `ChangeFileExt`, `SetDirectoryFromFile`, and platform asset opens | |
| `src/core/text/ScriptTokens.cpp` | Byte-oriented quoted/word script fields, preserving regional token bytes | |
| `src/assets/models/PatternCache.cpp` | `LoadCharacterModel` — immutable model/metadata cache and one-time motion offsets | |
| `src/game/actors/character.h` | `CHRMOTION_*` constants and per-actor native model/pose ownership | |
| `src/assets/models/ModelPreload.cpp` | `LoadOftenNpc`, `LoadFolder_Ini`, `Make_CharAll_SMD` — batch loaders | |
| `bin/Client/char/tmABCD/A001.inx` | Typical PC-model `.inx` (67 084 bytes) | asset-pack example |
| `bin/Client/char/tmABCD/M1Bip.inx` | Motion-only linked index; layout depends on the installed asset pack | fixture-dependent |
| `bin/Client/char/monster/ArmBeetle/ArmBeetle.inx` | Monster `.inx` with LOD node names | asset-pack example |
| `bin/Client/char/Flag/flag.inx` | Simplest prop `.inx` (single model, no motions) | asset-pack example |
| `bin/Client/char/npc/ji_woo/ji_woo.ini` | Example source `.ini` when supplied by the local asset pack | asset-pack example |

---

> `src/assets/models/ModelIndex.cpp` decodes the original 67,084-byte layout and the extended 95,268-byte variant field by field.
> The tables below describe the original format. See [64-bit migration](../architecture/cmake-migration.md) for the runtime conversion and its validation.

Logical path strings retain their separator bytes while computing INX keyword
checksums. `ChangeFileExt` returns thread-local scratch and preserves those bytes;
actual opens resolve separators/case through the platform filesystem. Do not
substitute a normalized path into a keyword calculation. `SetDirectoryFromFile`
retains a shared 128-byte directory buffer; metadata parsing remains serialized
by the model cache. Script `GetWord` splits space/tab/colon and stops at CR/LF/NUL;
`GetString` extracts a quoted byte sequence and also stops at CR/LF/NUL. Neither
function transcodes regional data. A missing quote returns an empty token at NUL.

The client startup option `/reload=0` sets native model reimport before loading
content. Existing published models remain immutable; changing this policy drops
weak cache entries. Reimport requires an ASE/GLB authoring source, bypasses a
matching generated cache, and follows the configured publication policy. Ordinary
binary loads continue using their persisted native data. This option does not
change INX motion selection or gameplay event dispatch.

## Binary `.inx` Layout

The supported on-disk layouts occupy 67,084 or 95,268 bytes; file size selects
the layout. Neither contains a dedicated version header. The reader validates
counts, bounded paths and motion metadata, after converting fields into the runtime
structure independently of native pointer size. Two filename-derived obfuscation keyword
fields are embedded in the data (see [Obfuscation Fields](#obfuscation-fields)).

LOD groups reserve four 16-byte name slots. Selection first matches the bounded
slot against actual SMD object names. For compatibility with legacy writers,
only the last active name may extend into unused slots, with a NUL terminator
inside the group's 64-byte name storage. It cannot consume another active name
or cross the group boundary, and the complete name must match an SMD object.
`ModelIndex::MatchesGroupName` owns that bounded matching rule for native mesh
selection and retained pattern consumers. Failed transactional pattern selection
preserves its previous selection. The native character cache resolves each LOD
group into immutable mesh indices; zero names select all meshes, while an explicit
group with no matching mesh yields no draw.

### `smMODELINFO` — top-level struct

Disk templates are in ModelIndex.cpp; the table below describes the original
LegacyModelInfo52 layout, not the current native smMODELINFO size.

| Offset (dec) | Offset (hex) | Size (bytes) | C++ field | Type | Notes |
|---|---|---|---|---|---|
| 0 | 0x00000 | 64 | `szModelFile` | `char[64]` | Path to the ASE mesh file, e.g. `char\tmABCD\tmbA01.ASE`. Null-padded. This is the value from `*모양파일` in the `.ini`. |
| 64 | 0x00040 | 64 | `szMotionFile` | `char[64]` | Path to the master bone/motion ASE file (`*동작파일`). Empty for prop-only models. |
| 128 | 0x00080 | 64 | `szSubModelFile` | `char[64]` | Path to an optional secondary mesh (`*보조동작파일`). |
| 192 | 0x000C0 | 68 | `HighModel` | `_MODELGROUP` | LOD group: mesh node names used when camera is close. |
| 260 | 0x00104 | 68 | `DefaultModel` | `_MODELGROUP` | LOD group: mesh node names used at mid distance (default). |
| 328 | 0x00148 | 68 | `LowModel` | `_MODELGROUP` | LOD group: mesh node names used at far distance. |
| 396 | 0x0018C | 61 440 | `MotionInfo[512]` | `smMOTIONINFO[512]` | Animation descriptors (512 × 120 bytes). Entries 0–9 are fixed reserved slots (all zero in practice). Dynamic motions start at index 10 (`CHRMOTION_EXT`). |
| 61 836 | 0x0F18C | 4 | `MotionCount` | `DWORD` | Number of valid entries in `MotionInfo[]`. Text parsing starts dynamic entries at 10 (CHRMOTION_EXT); ModelIndex::Read does not enforce a minimum count. |
| 61 840 | 0x0F190 | 4 | `FileTypeKeyWord` | `DWORD` | Integrity/obfuscation check word derived from the `.inx` filename hash. |
| 61 844 | 0x0F194 | 4 | `LinkFileKeyWord` | `DWORD` | Second integrity word; non-zero only when `szLinkFile` is present. |
| 61 848 | 0x0F198 | 64 | `szLinkFile` | `char[64]` | Optional path to a linked motion `.in` or `.ini` file (`*파일연결`). When set, the engine loads a second `.inx` for motions. |
| 61 912 | 0x0F1D8 | 64 | `szTalkLinkFile` | `char[64]` | Optional path to a linked facial expression file (`*표정파일연결`). |
| 61 976 | 0x0F218 | 64 | `szTalkMotionFile` | `char[64]` | Path to the facial/talk bone motion ASE (`*표정파일`). |
| 62 040 | 0x0F258 | 3 600 | `TalkMotionInfo[30]` | `smMOTIONINFO[30]` | Facial expression animation descriptors (30 × 120 bytes). |
| 65 640 | 0x10068 | 4 | `TalkMotionCount` | `DWORD` | Number of valid entries in `TalkMotionInfo[]`. |
| 65 644 | 0x1006C | 120 | `NpcMotionRate[30]` | `int[30]` | Per-motion play probability weights for NPCs (0–100, sum normalised to 100). |
| 65 764 | 0x100E4 | 400 | `NpcMotionRateCnt[100]` | `int[100]` | Flattened probability table: each element is a `MotionInfo[]` index, repeated proportionally. Used for O(1) random motion lookup. |
| 66 164 | 0x10274 | 120 | `TalkMotionRate[30]` | `int[30]` | Per-talk-motion play probability weights. |
| 66 284 | 0x102EC | 800 | `TalkMotionRateCnt[2][100]` | `int[2][100]` | Flattened probability table for talk motions, split by file index (`TALK_MOTION_FILE`=0 vs `FACIAL_MOTION_FILE`=1). |
| **67 084** | **0x1060C** | — | *(end)* | | Original layout size; the extended layout is 95,268 bytes. |

### `_MODELGROUP` sub-struct (68 bytes)

Defined in `src/assets/models/ModelMetadata.h`.

| Offset within group | Size | C++ field | Notes |
|---|---|---|---|
| 0 | 4 | `ModelNameCnt` | `int`, number of valid entries in `szModelName[]`, 0–4. |
| 4 | 64 | `szModelName[4][16]` | Up to four ASE mesh node names (16 bytes each, null-padded). These are matched against `smOBJ3D.NodeName` during rendering. Example from `A001.inx`: `HighModel` = `["TAHA01","TBHA01","TLHA01",""]`, `DefaultModel` = `["TAMA01","TBMA01","TLMA01",""]`, `LowModel` = `["TALA01","TBLA01","TLLA01",""]`. |

LOD selection logic is in `src/presentation/actors/ActorRender.cpp`: `HighModel` is used when
`dDist < VIEW_HIGH_DIST`, `LowModel` when `dDist > VIEW_MID_DIST`, `DefaultModel` otherwise.
If `ModelNameCnt == 0` all mesh objects in the pattern are rendered (no filtering).

### Original motion record — LegacyMotionInfo52 (120 bytes)

The runtime smMOTIONINFO uses the extended 172-byte layout. The original disk
record below is converted field by field.

| Offset within entry | Size | C++ field | Type | Notes |
|---|---|---|---|---|
| +0 | 4 | `State` | `DWORD` | `0` = unused slot; non-zero = active entry. Value is one of the `CHRMOTION_STATE_*` constants (see table below). |
| +4 | 4 | `MotionKeyWord_1` | `DWORD` | XOR obfuscation key for `StartFrame`. Non-zero when `StartFrame` is encoded. Zeroed after decode. |
| +8 | 4 | `StartFrame` | `DWORD` | First animation frame index (stored obfuscated on disk, clear after `MotionKeyWordDecode`). |
| +12 | 4 | `MotionKeyWord_2` | `DWORD` | XOR obfuscation key for `EndFrame`. |
| +16 | 4 | `EndFrame` | `DWORD` | Last animation frame index (obfuscated on disk). Note: for `CHRMOTION_STATE_DEAD` entries the engine subtracts 8 from `EndFrame` at parse time (`fileread.cpp`). |
| +20 | 16 | `EventFrame[4]` | `DWORD[4]` | Up to four in-animation event trigger points, in units of `(frame - StartFrame) * 160`. Zero = unused. |
| +36 | 4 | `ItemCodeCount` | `int` | Number of valid entries in `ItemCodeList[]`. The reader accepts -1 through 52; the selector treats 0 as unrestricted, positive counts as filters, and does not match -1 as a wildcard. |
| +40 | 52 | `ItemCodeList[52]` | `BYTE[52]` | Indices into the author's item catalogue, not category masks (`MOTION_TOOL_MAX = 52`). The byte value 255 denotes unarmed. |
| +92 | 4 | `dwJobCodeBit` | `DWORD` | Bitmask of applicable character classes (Fighter=0x0001, Mechanician=0x0002, Archer=0x0004, Pikeman=0x0008, Atalanta=0x0010, Knight=0x0020, Magician=0x0040, Priest=0x0080, Assassin=0x0100, Shaman=0x0200, MartialArtist=0x0400; `BitMaskJobNames[]`). `0` = all classes. |
| +96 | 8 | `SkillCodeList[8]` | `BYTE[8]` | Skill codes that trigger this motion when `State == CHRMOTION_STATE_SKILL`. Terminated by `0`. |
| +104 | 4 | `MapPosition` | `int` | Presentation-area mask: 1 = village, 2 = non-village field (including dungeons), 3 = both; 0 is unrestricted. Without a stage, the client uses 1 in GameMode 1 and 3 otherwise; the server uses 3. |
| +108 | 4 | `Repeat` | `DWORD` | `1` = loop animation; `0` = play once. |
| +112 | 1+3 | `KeyCode` + padding | `CHAR` | Single ASCII hotkey associated with this motion (for tool/debug use). 3 bytes compiler padding follow. |
| +116 | 4 | `MotionFrame` | `int` | 1-based index into the motion file list (`szMotionFileList[]`) that holds this motion's bone data. `0` = no bone file. After `smPATTERN::LoadCharactor` this is adjusted to add the base frame offset from `AnimPat->TmFrame[]`. |

### Extended layout — LegacyModelInfo104 (95,268 bytes)

The suffix 104 describes **104 bytes of item codes**, not 104 elements.
Both layouts have 52 ItemCodeList entries. Original entries are uint8; extended
entries are uint16. Each extended motion therefore grows by 52 bytes:
120 + 52 = 172. Both ordinary (512) and talk (30) motion arrays grow:

```text
67084 + (512 + 30) * 52 = 95268
```

The extended top-level offsets are:

| Offset (decimal) | Offset (hex) | Bytes | Field |
| ---: | --- | ---: | --- |
| 0 | 0x00000 | 64 | `szModelFile` |
| 64 | 0x00040 | 64 | `szMotionFile` |
| 128 | 0x00080 | 64 | `szSubModelFile` |
| 192 | 0x000C0 | 68 | `HighModel` |
| 260 | 0x00104 | 68 | `DefaultModel` |
| 328 | 0x00148 | 68 | `LowModel` |
| 396 | 0x0018C | 88064 | `MotionInfo[512]` |
| 88460 | 0x1598C | 4 | `MotionCount` |
| 88464 | 0x15990 | 4 | `FileTypeKeyWord` |
| 88468 | 0x15994 | 4 | `LinkFileKeyWord` |
| 88472 | 0x15998 | 64 | `szLinkFile` |
| 88536 | 0x159D8 | 64 | `szTalkLinkFile` |
| 88600 | 0x15A18 | 64 | `szTalkMotionFile` |
| 88664 | 0x15A58 | 5160 | `TalkMotionInfo[30]` |
| 93824 | 0x16E80 | 4 | `TalkMotionCount` |
| 93828 | 0x16E84 | 120 | `NpcMotionRate[30]` |
| 93948 | 0x16EFC | 400 | `NpcMotionRateCnt[100]` |
| 94348 | 0x1708C | 120 | `TalkMotionRate[30]` |
| 94468 | 0x17104 | 800 | `TalkMotionRateCnt[2][100]` |
| 95268 | 0x17424 | — | end |

The first 40 bytes of each motion entry are unchanged. Subsequent offsets are:

| Original offset | Extended offset | Extended width | Field |
| ---: | ---: | ---: | --- |
| 40 | 40 | 104 | ItemCodeList[52], little-endian uint16 |
| 92 | 144 | 4 | dwJobCodeBit |
| 96 | 148 | 8 | SkillCodeList |
| 104 | 156 | 4 | MapPosition |
| 108 | 160 | 4 | Repeat |
| 112 | 164 | 1 | KeyCode |
| 113 | 165 | 3 | padding |
| 116 | 168 | 4 | MotionFrame |
| 120 | 172 | — | end |

Widening item codes must not truncate values above 255. CopyMotion widens original
bytes and canonicalizes their unarmed value 255 to 65535; it preserves all extended
words, including index 255. SkillCodeList remains byte-sized in both layouts; it
is a different index domain.

### ModelIndex API and validation contract

```cpp
bool IsSupportedFileSize(std::size_t fileSize);
bool Read(const char* path, std::size_t fileSize, smMODELINFO& modelInfo);
```

IsSupportedFileSize accepts exactly 67084 or 95268. Read opens the supplied path in
binary mode and reads one corresponding fixed record. The caller supplies the
size: Read does not stat the file independently or reject trailing bytes after
the selected record. A truncated fread fails.

Conversion clears the destination and copies all fixed arrays, including inactive
motion entries, before IsValid runs. Therefore:

- Null path, unsupported size, open failure or short read returns false before
  conversion and leaves the destination unchanged.
- A structural validation failure returns false **after replacing destination
  data**. The caller must not treat that object as validated or expect rollback.
- Successful conversion does not decode filename/motion keywords, normalize
  imported skill catalogs, resolve bone files or select mesh objects.

IsValid checks MotionCount <= 512 and TalkMotionCount <= 30; a NUL in each of the
six 64-byte path fields; group counts in 0..4; and ItemCodeCount in -1..52 for
active ordinary and talk motions. It does not validate every state enum, probability,
frame ordering, filename keyword, item index or skill mapping. Group-name
termination and exact object matching are deferred to model selection.

The original 120-byte and extended 172-byte motion sizes, both complete file
sizes, and the current native extended runtime sizes are compile-time assertions.
Changing smMODELINFO or smMOTIONINFO requires revisiting both the conversion and
the cache-writing path.

### Imported animation catalog normalization

smModelDecode calls NormalizeImportedAnimationSkills after a successful raw
read and before filename/motion keyword decoding. The implementation is in
`src/game/skills/AnimationSkillCatalog.cpp`.

It only considers the extended layout and basenames m1bip.inx through m8bip.inx
(case-insensitive ASCII). Filename alone is insufficient; the following
distinctive ordinary-motion skill patterns must also be present:

| Catalog | Recognition condition |
| --- | --- |
| m1bip.inx | One motion contains both 12 and 15 |
| m2bip.inx | One motion contains both 69 and 72 |
| m3bip.inx | A motion contains a code in 143..162 |
| m4bip.inx | One motion contains both 41 and 50 |
| m5bip.inx | A motion contains a code in 123..142 |
| m6bip.inx | A motion contains a code in 163..182 |
| m7bip.inx | A motion contains a code in 183..202 |
| m8bip.inx | A motion contains a code in 203..214 (normalized tables reach the tier-5 names from 215) |

Imported asset indices are mapped by explicit skill names to the local
SkillDataCode table. Each active ordinary motion is scanned until its first
zero code, supported mappings are compacted in place, and the remainder is
zero-filled. Every class's T1-T5 skills are mapped; unmapped asset ids are not
invented as local skills. TalkMotionInfo is not transformed by this loop.
MotionSupportsSkill subsequently resolves local indices to dwPlaySkillCode;
asset indices must not be compared directly to network SKILL_PLAY values.

### Player weapon-reference binding

The runtime selector still consumes indices into `sItem[]`. A supplied player
INX, however, refers to the item order used to author that asset, not the order
of the executable's current catalogue. Client/server sharing of the current
catalogue does not make these on-disk references interchangeable.

`game/actors/AnimationItems.cpp::BindAnimationItems` runs in `smModelDecode`
immediately after a successful raw read, before skill normalization and before
linked motion tables are copied to their owning model. It binds ordinary motion
weapon references in memory only. It does not write files or change the INX
layout, states, frame ranges, events, job masks, map masks, repeat flags, skill
indices, motion-file indices, filter counts, or talk motions. The function is
called once per fresh raw read; a bound model must not be submitted again.

The supplied `M1Bip.inx` through `M8Bip.inx` are recognized case-insensitively by
basename, extended record size and a weapon-filter signature. The signature
starts at 2166136261 and appends 32-bit integer words with
`hash = (hash ^ word) * 16777619` modulo 2^32: ordinary motion count, then each
active motion's signed item count cast to uint32, followed by its active uint16
item references widened to uint32. This is an accidental-layout-change guard,
not an authentication hash. Matching the filename or byte length alone is not
enough. An unrecognized player layout returns false without changing the model;
`smModelDecode` returns failure rather than writing a replacement cache. Other
basenames are left untouched.

The supported regular-weapon ranges occupy two family-ordered blocks. Content
ordinals continue from the first block into the regular prefix of the second.
Some second-block families have unidentified trailing references; these consume
asset indices but do **not** advance the regular content ordinal:

| Content prefix | First-block references | Second-block regular references | Unidentified tail | Last bound content |
| --- | --- | --- | --- | --- |
| WA1 | 0–14 | 129–144 | None | WA131 |
| WC1 | 15–29 | 145–159 | None | WC130 |
| WH1 | 30–45 | 160–175 | None | WH132 |
| WM1 | 46–61 | 176–191 | None | WM132 |
| WP1 | 62–77 | 192–206 | 207 | WP131 |
| WS1 | 78–94 | 208–222 | 223 | WS132 |
| WS2 | 95–112 | 224–239 | 240–241 | WS234 |
| WT1 | 113–128 | 242–256 | None | WT131 |

References 257–307 are a third, unidentified block of the older families. They
must not be assigned subsequent regular item names by arithmetic. In the supplied filters,
240 occurs with one-hand swords and 275 with one-hand wands; they cannot identify
the two-hand WS235 and WM133. A valid filter signature proves the asset layout
is recognized, not that every reference has a known item identity.

The resulting content names are resolved by scanning `sItem[].LastCategory`
case-insensitively, not by recreating the item catalogue or assuming contiguous
numeric `sinNN` values. Numeric weapon identities use `GetSinItemNumFromCode`.
For example, reference 17 resolves `WC103`; reference 185 resolves `WM126`,
whose numeric identity uses `sin26`, not the arithmetic value `26 << 8`.
The three newer families follow whole, ordinals 01–37 each: 308–344 phantoms
(`WN101`–`WN137`), 345–381 daggers, 382–418 vambraces. The M7/M6/M8 rigs reference
exactly these ranges for the Shaman, Assassin and Martial Artist motions. The
419-entry runtime lookup includes the unavailable tail slots and the third block. It is generated once from the static shared catalogue and reused by
subsequent model loads. Do not populate it from uninitialized catalogue storage.

Unidentified tails, missing content and references outside these blocks become
`UnavailableMotionItem` (65534), an out-of-catalogue nonmatch. They do not become
unarmed, index zero, or a zero-length unrestricted filter. `UnarmedMotionItem`
(65535) is preserved. The `M6`/`M7`/`M8` filters resolve only through the
ranges above; their skill references are a separate binding. Supporting a different supplied
filter layout requires verifying its references before extending the binding;
do not merely accept a new signature with an assumed item order.

`AnimationWeaponCode` resolves presentation identity before motion selection.
It first applies a registered `DorpItem` model alias only when family, `Class`
and `WeaponClass` agree. If that identity is bound above, it remains unchanged.
Otherwise it selects the greatest lower CODE among bound weapons with identical
family, `Class`, `WeaponClass` and `SetModelPosi`. This selects the preceding
compatible authored tier, independently of `sItem[]` position and without assuming
contiguous `sinNN` values. With no such tier, the resolved CODE is returned
unchanged for the existing selector to handle. For example, WM133 uses WM132's
animation identity; it still equips WM133's model and occupies two hand slots.
WC131 uses WC130's normal claw clips, not the distinct WC105/WC108 attack subtype.
Exact authored subtypes and temporary model aliases retain their own selection.
This substitution does not change equipped/network CODEs, stats, models, INX
files, frame/event metadata or motion filter counts.

### Cache writer and linked-load behavior

AddModelDecode writes sizeof(smMODELINFO), currently asserted to the extended
95,268-byte layout. The raw reader is version-compatible even though this writer
uses the current native pointer-free model-index type. Changing runtime fields
without preserving this assertion changes the writer's file contract.

smModelDecode initializes counts to CHRMOTION_EXT, handles a direct .ase path
without reading INX, then considers the requested file, its linked motion file,
and its talk link in three passes. Missing/unsupported caches or raw-reader
failure invoke AddModelDecode; keyword failure returns FALSE directly.

The normal link can replace szMotionFile, MotionInfo, MotionCount and NPC motion
probability tables. The talk link supplies the talk paths, motions and probability
tables. These are selective merges, not three independent full-object replacements.
No successful return promises that every referenced mesh, skeleton or texture
will load later.

A talk (face) index such as `char\npc\TN-003\TN-003f.inx` is only ever reached as
the talk link of its body index (`TN-003.inx` names it in `szTalkLinkFile`). It
is recognised by its own `szTalkMotionFile`, which body indexes leave empty
(46 of the 214 NPC indexes). Decoded on its own it fails: its body motions
carry no keywords, so `MotionKeyWordDecode` rejects them. The server's
`LoadOftenNpc` preload scans every `Char\Npc\*\*.inx`, and it skips talk indexes
(`Priston::ModelIndex::IsTalkModelFile`). Before that, each server start logged
46 "Model preload failed ... Cannot decode character metadata" errors for
models the server never uses. The client loads faces through the talk link and
was never affected. `npc-talk-index` checks the TN-003 pair from the test
fixture. `Char\Npc\MapleTree\MapleTree.inx` still fails: it was copied from
`char\monster\MapleTree`, and its keywords hash that original path.

### Motion State Constants (`CHRMOTION_STATE_*`)

Defined in `src/game/actors/character.h`.

| Constant | Value (hex) | Description |
|---|---|---|
| `CHRMOTION_STATE_STAND` | 0x40 | Standing/idle; `Repeat=TRUE` forced |
| `CHRMOTION_STATE_WALK` | 0x50 | Walk; `Repeat=TRUE` forced |
| `CHRMOTION_STATE_RUN` | 0x60 | Run/sprint; `Repeat=TRUE` forced |
| `CHRMOTION_STATE_FALLDOWN` | 0x80 | Falling |
| `CHRMOTION_STATE_ATTACK` | 0x100 | Attack |
| `CHRMOTION_STATE_DAMAGE` | 0x110 | Hit/damage taken |
| `CHRMOTION_STATE_DEAD` | 0x120 | Death; `EndFrame -= 8` at parse time |
| `CHRMOTION_STATE_SOMETIME` | 0x130 | Idle variation/occasional |
| `CHRMOTION_STATE_EAT` | 0x140 | Eat/consume item |
| `CHRMOTION_STATE_SKILL` | 0x150 | Skill cast |
| `CHRMOTION_STATE_FALLSTAND` | 0x170 | Small landing |
| `CHRMOTION_STATE_FALLDAMAGE` | 0x180 | Large landing / crash damage |
| `CHRMOTION_STATE_RESTART` | 0x200 | Respawn |
| `CHRMOTION_STATE_WARP` | 0x210 | Warp |
| `CHRMOTION_STATE_YAHOO` | 0x220 | Celebrate/cheer |
| `CHRMOTION_STATE_HAMMER` | 0x300 | Sound-only discriminator |
| `CHRMOTION_STATE_TALK_AR` | 0x400 | Facial: "ah" mouth |
| `CHRMOTION_STATE_TALK_E` | 0x410 | Facial: "ee" mouth |
| `CHRMOTION_STATE_TALK_OH` | 0x420 | Facial: "oh" mouth |
| `CHRMOTION_STATE_TALK_EYE` | 0x430 | Facial: eye blink |
| `CHRMOTION_STATE_TALK_BLANK` | 0x0 | Facial: no expression (disabled in parser) |
| `CHRMOTION_STATE_TALK_SMILE` | 0x440 | Facial: smile |
| `CHRMOTION_STATE_TALK_GRUMBLE` | 0x450 | Facial: anger |
| `CHRMOTION_STATE_TALK_SORROW` | 0x460 | Facial: sorrow |
| `CHRMOTION_STATE_TALK_STARTLED` | 0x470 | Facial: startled |
| `CHRMOTION_STATE_TALK_NATURE` | 0x480 | Facial: natural/neutral |
| `CHRMOTION_STATE_TALK_SPECIAL` | 0x490 | Facial: special |

### Obfuscation Fields

The engine uses byte shuffling and bitwise mask/OR operations to detect if an `.inx` was generated for a
different filename It is an obfuscation/compatibility check, not cryptographic authentication.

**File integrity (`FileTypeKeyWord` / `LinkFileKeyWord`)** — `fileread.cpp`:
- On encode: `dwCode = GetSpeedSum(szFile)` (checksum of the `.inx` path).  Four byte-wide
  fragments of `dwCode` (and optionally `dwLinkCode`) are shuffled and interleaved into the
  two keyword DWORDs.
- On decode: the check is reversed; if either word fails to reconstruct `dwCode` the load
  returns FALSE from smModelDecode; this keyword-failure branch does not invoke
the text fallback. A ModelIndex::Read failure takes a different fallback branch.

**Motion frame obfuscation (`MotionKeyWord_1` / `MotionKeyWord_2`)** — `fileread.cpp`:
- Only applies to entries at index ≥ `CHRMOTION_EXT` (10) in `MotionInfo[]`.
- `StartFrame` and `EndFrame` are byte-shuffled with fragments of `dwCode` stored in the
  adjacent `MotionKeyWord_*` fields.
- After `MotionKeyWordDecode` the keyword fields are zeroed and the plain frame values are
  restored.

**Illustrative original-layout bytes** — first 32 bytes of an A001-style index:

```
000000 63 68 61 72 5c 74 6d 41 42 43 44 5c 74 6d 62 41  char\tmABCD\tmbA
000010 30 31 2e 41 53 45 00 00 00 00 00 00 00 00 00 00  01.ASE..........
```

Bytes 0–21 = `char\tmABCD\tmbA01.ASE` (the `szModelFile`), bytes 22–63 = null padding.

Bytes 192–259 (`HighModel._MODELGROUP`):

```
0000c0 03 00 00 00 54 41 48 41 30 31 00 00 00 00 00 00  ....TAHA01......
0000d0 00 00 00 00 54 42 48 41 30 31 00 00 00 00 00 00  ....TBHA01......
0000e0 00 00 00 00 54 4c 48 41 30 31 00 00 00 00 00 00  ....TLHA01......
0000f0 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00  ................
```

`ModelNameCnt = 3` (little-endian DWORD `03 00 00 00`), followed by three 16-byte slots
containing `TAHA01`, `TBHA01`, `TLHA01` (High-detail mesh node names for the fighter model
set A, revision 01).

---

## Per-Character `.ini` Format

### File Overview

`.ini` files live under `bin/Client/char/<category>/<name>/<name>.ini` (EUC-KR encoding,
Windows line endings).  The grammar contains Korean keywords as well as comments. Preserve the byte
encoding expected by the parser rather than assuming only comments are non-ASCII.

The parser is `AddModelDecode` in `src/app/config/fileread.cpp`.  It reads each line with `fgets`,
calls `GetWord` to extract the first token as a keyword, then dispatches on either the fixed
command array `szIniCommand[]` (`fileread.cpp`) or a dynamic keyword scan for tokens
containing `동작` (motion).

The sentinel keyword `*끝` (literally "end") does not appear in `szIniCommand[]` and simply
stops being matched, so the parser reaches `feof` normally — `*끝` is a convention in the
files, not a parsed stop marker.

### Fixed Command Table

The array `szIniCommand[]` (`fileread.cpp`) maps keyword index to `switch(CmdNum)`
case handlers.

| Index | Korean keyword | Romanisation | English meaning | C++ field filled | `fileread.cpp` case |
|---|---|---|---|---|---|
| 0 | `*동작파일` | *dongjak-pail* | Motion/bone file (main bone ASE) | `smMODELINFO.szMotionFile` | case 0 (line 499) |
| 1 | `*동작모음` | *dongjak-moum* | Motion collection (animation ASE added to list) | `szMotionFileList[MotionFileListCnt++]` | case 1 (line 514) |
| 2 | `*모양파일` | *moyang-pail* | Shape file (mesh ASE) | `smMODELINFO.szModelFile` | case 2 (line 527) |
| 3 | `*모양이름` | *moyang-ireum* | Shape name (quoted node name, currently unused) | — (commented out) | case 3 (line 534) |
| 4 | `*파일연결` | *pail-yeongyeol* | File link (path to a linked motion `.in`/`.ini`) | `smMODELINFO.szLinkFile` | case 4 (line 545) |
| 5 | `*보조동작파일` | *bojo-dongjak-pail* | Auxiliary motion file / sub-model file | `smMODELINFO.szSubModelFile` | case 5 (line 555) |
| 6 | `*정밀모양` | *jeongmil-moyang* | High-precision (close LOD) mesh node names | `smMODELINFO.HighModel.szModelName[]` | case 6 (line 577) |
| 7 | `*보통모양` | *botong-moyang* | Normal/medium LOD mesh node names | `smMODELINFO.DefaultModel.szModelName[]` | case 7 (line 577) |
| 8 | `*저질모양` | *jeojil-moyang* | Low-quality/far LOD mesh node names | `smMODELINFO.LowModel.szModelName[]` | case 8 (line 577) |
| 9 | `*XX걷는동작` | *XX-geodneun-dongjak* | Walk motion — **disabled** (body commented out) | — | case 9 (line 601) |
| 10 | `*XX서있기동작` | *XX-seo-itgi-dongjak* | Stand/idle motion — **disabled** | — | case 10 (line 606) |
| 11 | `*착용무기` | *chagyong-mugi* | Equipped weapon filter for previous motion | `MotionInfo[last].ItemCodeList` | case 11 (line 626) |
| 12 | `*적용직업` | *jeogyong-jigeop* | Applicable character class(es) | `MotionInfo[last].dwJobCodeBit` | case 12 (line 666) |
| 13 | `*해당위치` | *haedang-wichi* | Map location filter (field / dungeon) | `MotionInfo[last].MapPosition` | case 13 (line 685) |
| 14 | `*적용기술` | *jeogyong-gisul* | Applicable skill codes | `MotionInfo[last].SkillCodeList` | case 14 (line 713) |
| 15 | `*표정파일연결` | *pyojeong-pail-yeongyeol* | Facial expression linked file | `smMODELINFO.szTalkLinkFile` | case 15 (line 738) |
| 16 | `*표정파일` | *pyojeong-pail* | Facial/talk motion bone file | `smMODELINFO.szTalkMotionFile` | case 16 (line 751) |
| 17 | `*표정모음` | *pyojeong-moum* | Facial animation collection (same as `*동작모음` but for talk) | `szMotionFileList[MotionFileListCnt++]` | case 17 (aliased to case 1, line 511) |

### Dynamic Motion Lines

Any keyword beginning with `*` and containing the substring `동작` (motion) but not matching
the fixed table above is parsed as a **motion descriptor line** (`fileread.cpp`).
These are the gameplay animation entries.

Format:

```
*<prefix>동작    <startFrame>  <endFrame>  [<eventFrame1> ...]  [반복]  [(rate)]
```

- `<prefix>` determines the motion `State` value by substring matching.
- `<startFrame>` / `<endFrame>` — integer frame numbers stored in `smMOTIONINFO.StartFrame`
  and `.EndFrame`.
- Optional numeric tokens before a non-numeric word are stored in `EventFrame[]` as
  `(frame - StartFrame) * 160`.
- `반복` (repeat) sets `smMOTIONINFO.Repeat = TRUE`.
- `(N)` — an integer in parentheses sets `NpcMotionRate[motionIndex] = N` (play probability
  weight, 0–100).

**Motion keyword → State mapping** (`fileread.cpp`):

| Korean substring | English | `CHRMOTION_STATE_*` constant | Extra effect |
|---|---|---|---|
| `뛰는` | run/sprint | `RUN` (0x60) | `Repeat=TRUE` forced |
| `공격` | attack | `ATTACK` (0x100) | |
| `죽기` or `죽는` | death | `DEAD` (0x120) | `EndFrame -= 8` at parse time |
| `타격` or `데미지` or `막기` | damage/hit/block | `DAMAGE` (0x110) | |
| `가끔` | occasional | `SOMETIME` (0x130) | |
| `떨어` | fall down | `FALLDOWN` (0x80) | |
| `큰착지` | large landing | `FALLDAMAGE` (0x180) | |
| `작은착지` | small landing | `FALLSTAND` (0x170) | |
| `*서있기` or `*정지` | stand/idle | `STAND` (0x40) | `Repeat=TRUE` forced |
| `*걷는` | walk | `WALK` (0x50) | `Repeat=TRUE` forced |
| `다시시작` | respawn/restart | `RESTART` (0x200) | |
| `먹기` | eat/consume | `EAT` (0x140) | |
| `기술` | skill | `SKILL` (0x150) | `SkillCodeList[0]=0` (must be followed by `*적용기술`) |
| `울기` or `워프` | warp | `WARP` (0x210) | |
| `만세` | yahoo/celebrate | `YAHOO` (0x220) | |
| *(no special prefix)* | generic, defaults to `TRUE` (1) | — | State = 1 if none of the above match |

### Facial Expression Motion Lines

Lines whose keyword begins with `*` and contains `표정` (expression) are parsed as
`TalkMotionInfo[]` entries (`fileread.cpp`).  The state is set by a further set of
sub-word checks (e.g. `아표정`→`TALK_AR`, `눈깜빡표정`→`TALK_EYE`, etc.).

### Annotated Example

From `bin/Client/char/npc/ji_woo/ji_woo.ini`:

```
// 캐릭터 주인공 설정값         ← Korean comment: "Character protagonist settings"

*모양파일     ji_woo.ASE        ← Mesh .ASE → szModelFile

*정밀모양     "ji_woo"          ← High-LOD node name → HighModel.szModelName[0]
//*보통모양  "ji_woo"           ← (commented out) would set DefaultModel

*동작파일     ji_woo.ASE        ← Bone ASE → szMotionFile

*동작모음     "ji_woo.ASE"      ← Animation ASE → szMotionFileList[0]

*걷는동작     10    52   반복   ← State=WALK(0x50), frames 10–52, repeat
                                   fills MotionInfo[10]: StartFrame=10, EndFrame=52,
                                   Repeat=TRUE, MotionFrame=1

*서있기동작   70    340  반복   ← State=STAND(0x40), frames 70–340, repeat
                                   fills MotionInfo[11]: StartFrame=70, EndFrame=340,
                                   Repeat=TRUE, MotionFrame=1

*끝                              ← End marker (convention only, not parsed)
```

---

## Full Load Chain

```
smPATTERN::LoadCharactor(szFileName)        character.cpp
  └─ smModelDecode(iniFile, &modelInfo)     fileread.cpp
       ├─ smFindFile(iniFile, "inx")        smRead3d.cpp
       │    ├─ [INX found & correct size]
       │    │   └─ ModelIndex::Read (fixed-layout conversion)
       │    │        └─ NormalizeImportedAnimationSkills        fileread.cpp
       │    │        └─ ModelKeyWordDecode  fileread.cpp  (integrity check)
       │    │             └─ MotionKeyWordDecode  fileread.cpp  (decode frames)
       │    └─ [INX absent/wrong size]
       │         └─ AddModelDecode(iniFile) fileread.cpp
       │              ├─ parse .ini line-by-line → fill smMODELINFO fields
       │              ├─ smASE_MergeBone()  smRead3d.cpp  (merge multi-ASE motions → .smb)
       │              ├─ ModelKeyWordEncode fileread.cpp
       │              ├─ MotionKeyWordEncode fileread.cpp
       │              └─ fwrite smMODELINFO → <name>.inx   fileread.cpp
       │
       ├─ [szLinkFile set] → repeat smModelDecode for linked file, merge motions
       ├─ [szTalkLinkFile set] → repeat for talk/facial motions
       │
       └─ return smMODELINFO to LoadCharactor
            └─ smASE_SetPhysique(BipPattern)  (set bone rig from .smb)
            └─ smASE_Read(modelInfo.szModelFile)  smRead3d.cpp
                 ├─ smFindFile(file, "smd")   (check for cached .smd)
                 │    ├─ [smd found] → smReadModel()   (deserialise mesh)
                 │    └─ [smd absent] → parse .ASE text → smPAT3D → SaveFile(.smd)
                 └─ return smPAT3D* → stored in smDPAT.Pat
```

**Batch loading** is done by `LoadFolder_Ini` (`playsub.cpp`) which walks
`Char\Npc\*\*.ini` (or `*.inx`) and calls `LoadOftenMeshPattern` / `smPattern.LoadCharactor`
for each entry.  The server-side build tool (`Make_CharAll_SMD`, `playsub.cpp`) scans
`Char\Npc` and `Char\Monster` with `*.ini` to regenerate all `.smd`/`.smb`/`.inx` files in
one pass.

---

## Relationship Between Files During Startup

For a typical character with separate body mesh and motion rigs:

```
char/tmABCD/A001.ini
  *모양파일    tmbA01.ASE   →  char/tmABCD/tmbA01.smd   (mesh cache)
  *동작파일    (none)
  *파일연결    M1Bip.in     →  char/tmABCD/M1Bip.inx
                                  szMotionFile = char/tmABCD/m1.ase
                                  → char/tmABCD/m1.smb  (bone cache)
  *정밀모양   "TAHA01" "TBHA01" "TLHA01"
  *보통모양   "TAMA01" "TBMA01" "TLMA01"
  *저질모양   "TALA01" "TBLA01" "TLLA01"
→  char/tmABCD/A001.inx   (original 67,084-byte or extended 95,268-byte disk layout)
```

The mesh node-name prefixes in `.inx` files follow a confirmed LOD naming scheme (verified by
inspecting the raw strings in `bin/Client/char/tmABCD/A001.inx` and `mA001.inx`):

- `T` / `M` = faction prefix: `T` = Tempskron (classes A–D), `M` = Morayion (classes mA–mD)
- Middle letter (`A`/`a`, `B`/`b`, `L`/`l`) = body section: arm (`A`/`a`), body (`B`/`b`), leg (`L`/`l`)
- LOD suffix letter (`H`/`h`, `M`/`m`, `L`/`l`) = Level Of Detail: High, Medium, Low
- Trailing code (`A01`, `B01`, etc.) = class letter + armour set number

Each armour set therefore stores 9 mesh objects (3 body sections × 3 LOD levels). Example for
Mechanician set 01 (`A001.inx`): `TAHA01` (Tempskron/Arm/High/A01), `TBHA01` (…/Body/High…),
`TLHA01` (…/Leg/High…), then Medium and Low variants. The ASE source is listed first:
`char\tmABCD\tmbA01.ASE`.

---

## Cross-links

- [docs/engine/smd-smb-format.md](../engine/smd-smb-format.md) — binary `.smd` (mesh) and `.smb` (bone animation) cache formats; read by `smReadModel` and `smReadModel_Bip` in `smRead3d.cpp`.
- [docs/engine/ase-to-smd-conversion.md](../engine/ase-to-smd-conversion.md) — how `smASE_Read` and `smASE_ReadBone` parse 3ds Max ASE text and serialise to `.smd`/`.smb`.
- [docs/data/character-model-files.md](character-model-files.md) — inventory of all character model directories, naming conventions, and texture files.
- [docs/gameplay/character-system.md](../gameplay/character-system.md) — how `smPATTERN`, `smDPAT`, and `smCHARACTER` consume the loaded `smMODELINFO` to drive animation playback and LOD switching.
