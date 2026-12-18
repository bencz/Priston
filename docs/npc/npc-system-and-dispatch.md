# NPC System & Dispatch

## Purpose

This document describes the NPC object model, runtime lifecycle, interaction dispatch, and packet flow for Priston Tale Classic. Every interactive NPC — merchants, warehouse keepers, skill masters, teleporters, quest givers, event NPCs — is represented as an `smCHAR` instance with `ActionPattern = 12` and `smCharInfo.State = smCHAR_STATE_NPC (= 0)`. The NPC's service type is encoded in `smCharInfo.wPlayClass[0]` (the field originally designed for monster boss class; values ≥ 1001 are repurposed as NPC quest-dispatch codes). The file-format details (`.npc` script keys, parser reference) are in [../data/npc-script-format.md](../data/npc-script-format.md). Quest-state machines and reward tables are in [../gameplay/quests-and-npc.md](../gameplay/quests-and-npc.md). The `smCHAR` class and all field definitions are in [../gameplay/character-system.md](../gameplay/character-system.md).

---

## Key Files

| File | Role |
|---|---|
| `src/game/actors/character.h` | `smCHAR` class declaration; `ActionPattern` field; `CHRMOTION_STATE_*` constants. |
| `src/game/actors/character.cpp` | `smCHAR::Main()` `case 12:` (lines 6188–6359): NPC think loop — motion, wander, idle; `SetTransPlayerInfo()` (line 9730); `SetMotionFromCode()` (line 2302). Also `case 12:` reassignment at line 5421 (arena boss reverts to NPC after defeating player in job-change quest). |
| `src/network/protocol/smPacket.h` | `smCHAR_INFO` (line 644): `State`, `wPlayClass[2]`; `smCHAR_MONSTER_INFO` (line 547): all NPC service flags; `smTRNAS_PLAYERINFO` (line 1863): NPC spawn packet. `MONSTER_CLASS_BOSS=1` (line 2759). `JOBCODE_*` constants (lines 2735–2742). All `smTRANSCODE_*` packet codes (lines 14–495). |
| `src/app/config/fileread.cpp` | `smCharDecode()` (line 4279): sole parser for `.npc` and `.inf` files; `wPlayClass[0]` written at line 4648–4650; `wPlayClass[1]` (model scale) at line 4655–4659. |
| `src/server/OnSever.cpp` | `STG_AREA::OpenNpc()` (line 6472): spawns NPC into `chrAutoPlayer[]`; `STG_AREA::LoadStage()` (line 7745): loads `.spc` → triggers `OpenNpc()`; `srLinkNpcItem()` (line 2155): resolves item codes to `sDEF_ITEMINFO*` pointers; `Server_AllocMemory()` (line 1367): allocates `chrAutoPlayer[AUTOPLAYER_MAX=2048]`; `smTRANSCODE_ADD_NPC` handler (line 21302); `smTRANSCODE_DEL_NPC` handler (line 21314). Path variable `szNpcInfoPath = "GameServer\\npc\\"` (line 773). |
| `src/server/onserver.h` | `AUTOPLAYER_MAX = 2048` (line 4); `FIX_CHAR_MAX = 100` (line 123); `STG_AREA` class (line 130) with `TransCharFixed[FIX_CHAR_MAX]` (line 155). |
| `src/server/Svr_Damge.cpp` | `rsRecvAttackData_Old()` (line 96): handles all NPC clicks arriving as attack packets; NPC dispatch block at lines 471–691. |
| `src/network/dispatch/netplay.cpp` | `SendAdd_Npc()` (line 7088): admin tool — packs and sends `smTRANSCODE_ADD_NPC`; `SendDelete_Npc()` (line 7124): sends `smTRANSCODE_DEL_NPC`; `smTRANSCODE_WHISPERMESSAGE` handler (line 2215): receives NPC dialog and activates talk animation/sound; `smTRANSCODE_WING_NPC` handler (line 3864): routes to teleport/quest functions; `smTRANSCODE_OPEN_WAREHOUSE` (line 3165), `smTRANSCODE_OPEN_MIXITEM` (line 3179), `smTRANSCODE_SKILL_MENU` (line 2685), `smTRANSCODE_OPEN_AGING` (line 3221), `smTRANSCODE_OPEN_SMELTING` (line 3229), `smTRANSCODE_OPEN_MANUFACTURE` (line 3238). |
| `src/app/playmain.cpp` | `wPlayClass[0]` switch block (line 2456–2497): client NPC click dispatches sinQuest functions; `HaCheckQuestNpc()` call (line 2500); 5-second cooldown `dwClassDelayTime` (line 2502); admin NPC preview `SetNpcFileList()` (line 1397). |
| `src/game/combat/Damage.cpp` | `dm_SendTransDamage()` (line 202): client-side NPC "click" encoded as `smTRANSCODE_ATTACK_DAMAGE`; `case smCHAR_STATE_NPC:` at line 263 sets `AttackState = Resistance` (encodes quest code). |
| `src/game/quests/HaQuest.cpp` | `HaCheckQuestNpc(int NpcCount)` (line 587): free function maps NPC codes 1014–1022 to `cHaQuest::HaCheckQuestElementary()`. |
| `bin/Server/GameServer/Field/*.spc` | Binary fixed-character placement files. Each entry is an `smTRNAS_PLAYERINFO` with `szModelName2` holding the NPC file path (e.g., `GameServer\npc\phillay-store.npc`). |
| `bin/Server/GameServer/NPC/*.npc` | NPC definition text files (EUC-KR/CP949 bytes). |
| `src/Server/data/FixedNpcFile.cpp` | Current `.spc` codec: fixed 504-byte records, exact `FIX_CHAR_MAX*504` file size, NUL-termination validation of the three name strings of active records (`Load` lines 130–167, `IsValid` 66–77). |
| `src/network/protocol/ActorInfoMessages.cpp` | Client `smCHAR::SetTransPlayerInfo()` (lines 289–317): copies the received `smCHAR_INFO`, calls `AddLoaderPattern(szModelName, szModelName2)`, takes `x/y/z` as-is. `FormSetPlayerInfo()` (48–) logs `Mesh BodyModel Error` when the body model is missing. |
| `src/game/actors/ActorLoading.cpp` | Synchronous character loader (`AddLoaderPattern` 70–95, loader body 170–202). A client-side body load failure logs `Character model load failed` and sets `DisconnectFlag` (line 198). |
| `src/assets/models/PatternCache.cpp` | `LoadCharacterModel()` (178–292): INI/INX metadata → `smLib3d::Load` with `MigrationPolicy::Upgrade` and `preferCompiled` (88–102); motion-range offsets (228–242); LOD group selection (276–289). |
| `src/smLib3d/src/Library.cpp` | `smLib3d::Load()` (263–500): compiled-first selection, GLB import and publication of `.smd` plus content-addressed `smTextures/*.png`. |

---

## The NPC as `smCHAR`: Fields That Identify an NPC

The same `smCHAR` class represents every in-world entity. Three fields distinguish an NPC from a player or monster:

### 1. `ActionPattern` (in `smCHAR`, `src/game/actors/character.h`)

Assigned by the server in `STG_AREA::OpenNpc()` at `src/server/OnSever.cpp:6516`:

```cpp
lpChar->ActionPattern = 12;
```

The `smCHAR::Main()` switch dispatches `case 12:` twice:
- `src/game/actors/character.cpp:6188`: NPCs with an **extended motion table** (`smMotionInfo->NpcMotionRate[CHRMOTION_EXT] != 0`) — handles walking, random motion selection from a weighted table.
- `src/game/actors/character.cpp:6267` (the `else` branch of the same `case 12:`): **plain NPCs** — stand, occasionally wander within `DistAroundDbl`, random idle animation.

Both paths share the same `case 12:` label. When a server-side arena boss NPC is defeated in a job-change quest it reverts to `ActionPattern = 12` at `src/game/actors/character.cpp:5421`.

`ActionPattern` values for non-NPC entities:
| Value | Role |
|---|---|
| `0` | Local player |
| `5` | Server-side monster / auto player |
| `10`/`11` | Wandering animal (shares with case 11) |
| `12` | **NPC** (both stationary and wandering) |
| `99` | Remote player (replays buffered motion) |
| `101` | Trade/party preview |

### 2. `smCHAR_INFO.State` (`src/network/protocol/smPacket.h:654`)

```
smCHAR_STATE_NPC   = 0   // (smPacket.h:~500) non-hostile; set by *속성 NPC
smCHAR_STATE_ENEMY = 1   // hostile monster; set by *속성 적
smCHAR_STATE_USER  = 0x80 // player
```

Set by `smCharDecode()` at `src/app/config/fileread.cpp:4590–4598`. In `rsRecvAttackData_Old()`, the branch `if (lpChar->smCharInfo.State)` at line 223 routes to monster damage logic; the `else` branch at line 471 is the **NPC service dispatch**. Any NPC that mistakenly has `State = 1` will be treated as a damageable enemy.

### 3. `smCHAR_INFO.wPlayClass[0]` (`src/network/protocol/smPacket.h:729`)

```cpp
WORD  wPlayClass[2];   // [0] = NPC quest/service code; [1] = model scale
```

Comment in source: `계급 ( 몬스터의 보스설정 )` ("rank/class — monster boss setting"). For NPCs the field is repurposed:
- Values **1–999**: monster class codes (`MONSTER_CLASS_BOSS = 1` at `smPacket.h:2759`; `MONSTER_CLASS_HAMMER = 200`; `MONSTER_CLASS_GHOST = 300`).
- Values **1001–1022**: NPC quest-dispatch codes (see the dispatch table below).
- Value **0**: no quest trigger (most service-only NPCs like pure warehouse keepers).

Parsed from `.npc` file directive `*계급` at `src/app/config/fileread.cpp:4648–4651`:
```cpp
if ( !NextFlag && lstrcmp( decode , "*계급" )==0 ) {
    p=GetWord(strBuff,p);
    lpCharInfo->wPlayClass[0] = atoi(strBuff);
    NextFlag = TRUE;
}
```

(Current location: `src/app/config/fileread.cpp:4699–4703`; the parser uses `GetConfigWord`.) The keyword `*두목` (not `*보스`) hard-codes `wPlayClass[0] = MONSTER_CLASS_BOSS = 1` at `src/app/config/fileread.cpp:4693–4697`; no `*보스` literal exists in the source tree.

`smCharDecode` never resets `wPlayClass[0]`. An `.npc` without `*계급`/`*두목` keeps the value stored in its `.spc` record (copied by `OpenNpc`). Shipped records usually store 0, but not always: in `village-2.ase.spc` slot 18 (`ji_woo.npc`) stores 1014 and slot 20 (`salon.npc`) stores 2200, because the admin add tool snapshots the decoded preview character. Write `*계급 0` explicitly when a record cloned from another NPC must not inherit a quest code.

`wPlayClass[1]` holds the model scale from `*모델크기` (`src/app/config/fileread.cpp:4706–4711`): `(short)(atof(value)*fONE)`. `smCharDecode` resets it to 0 before parsing (line 4357), so it is never inherited from the record. Scale `1.0` (i.e., `(short)(atof*fONE) == fONE`) is remapped to `0` (no scale override).

### 4. `smCHAR::smMonsterInfo`

The server embeds an NPC's or monster's `smCHAR_MONSTER_INFO` in `smCHAR::smMonsterInfo`; `smCHAR_INFO` keeps no pointer to it (`MonsterDefinition` names the monster definition a spawned monster came from, and is 0 for NPCs). The client does not receive NPC service flags over the wire. The NPC's service flags are loaded server-side from the `.npc` file via `smCharDecode()`.

### 5. `smCHAR_INFO.szModelName` and `szModelName2`

- `szModelName[64]`: path to the 3D body model `.INI` file (from `*모양파일`). Loaded by `SetLoadPattern()` at `src/Server/OnSever.cpp:6551`. The same string reaches clients in `smTRNAS_PLAYERINFO`, and each client loads it through `AddLoaderPattern()` (`src/network/protocol/ActorInfoMessages.cpp:295–296`).
- `szModelName2[60]`: **repurposed** as the NPC `.npc` file path. In `STG_AREA::OpenNpc()` (`src/Server/OnSever.cpp:6522`), `lpFileName = lpChar->smCharInfo.szModelName2` and then `smCharDecode(lpFileName, ...)` is called to parse the `.npc` script. In `SendAdd_Npc()` (admin tool, `src/network/dispatch/netplay.cpp:6997`), the selected `.npc` path is stored in `szModelName2` before transmission. The path therefore must fit in 59 bytes plus NUL.
- The repurposing exists only in the `.spc` record and the server's `TransCharFixed[]` copy. `smCharDecode()` clears `lpCharInfo->szModelName2[0]` before it reads any key (`src/app/config/fileread.cpp:4356`), and the loader stores an empty secondary name when no head model is loaded (`src/game/actors/ActorLoading.cpp:190`). The live NPC's `smCharInfo.szModelName2` is therefore empty, and `rsSendCharInfo()` (`src/Server/OnSever.cpp:8183–8213`), which copies `lpChar->smCharInfo`, sends clients an empty `szModelName2`; clients never see the `.npc` path.

---

## NPC Spawn/Placement: From `.spc` to `chrAutoPlayer[]`

### Data chain

```
bin/Server/GameServer/Field/<field>.spc
  ↓ 100 fixed 504-byte records (FIX_CHAR_MAX=100), exactly 50,400 bytes
  ↓ each active entry has szModelName2 = "GameServer\npc\<name>.npc"
STG_AREA::LoadStage() (src/Server/OnSever.cpp:7776–7804)
  ↓ SetFieldInfoPath(szCharFixedFile, szFile, "spc")  (line 7789)
  ↓ LoadCharInfoFixed(szCharFixedFile)  (line 7790 → 6459–6463)
    ↓ Priston::Server::FixedNpcFile::Load(path, TransCharFixed, FIX_CHAR_MAX)
      (src/Server/data/FixedNpcFile.cpp:130–167: size check, decode, validate all, then copy)
  ↓ only if Load succeeded: for each TransCharFixed[cnt] where .code != 0:
    OpenNpc(&TransCharFixed[cnt])  (lines 7792–7797), then dwActiveMode |= 2
```

`SetFieldInfoPath()` (`src/Server/OnSever.cpp:1911–1924`) builds
`szFieldInfoPath` (`"GameServer\\Field\\"`, line 805) + the last path component of
the stage file (after `\` or `/`, extension retained) + `.spc`. Ricarten's stage
is `ricarten\village-2.ase` (`src/game/world/fields/Ricarten.cpp:8`), so its file
is `GameServer\Field\village-2.ase.spc`. A result longer than 63 bytes yields an
empty path.

If `FixedNpcFile::Load` fails (missing file, size other than 50,400 bytes, short
read, or an active record whose `szName`, `szModelName` or `szModelName2` has no
NUL inside its capacity), **no NPC of that field is opened** and nothing is
logged. See [../data/spawn-and-drop-formats.md](../data/spawn-and-drop-formats.md)
for the byte-level record layout.

### `STG_AREA::OpenNpc()` (`src/Server/OnSever.cpp:6475–6569`)

```cpp
int STG_AREA::OpenNpc( smTRNAS_PLAYERINFO *lpTransPlayerInfo )
```

Steps:
1. Duplicate-position guard (lines 6483–6494): scan `chrAutoPlayer[]` for a live NPC (`State == smCHAR_STATE_NPC`) whose `pX/pY/pZ` equal the record's `x/y/z` exactly. If found, return `FALSE` silently. A record cloned from another slot must therefore get a different position.
2. `srFindEmptyChar()` (line 6498): find a free slot in `chrAutoPlayer[AUTOPLAYER_MAX=2048]`.
3. `lpChar->Init()` (line 6500): zero all `smCHAR` fields.
4. Assign a fresh serial to the record (`lpTransPlayerInfo->dwObjectSerial = GetNewObjectSerial()`, line 6502); the serial stored on disk is not used for spawning. Copy `x/y/z` into `pX/pY/pZ` and `ax/ay/az` into `Angle` (6503–6508); `PosiAround` = spawn position (6510–6512); `DistAroundDbl = DIST_AROUND_NEAR` (6513).
5. Assign `lpChar->ActionPattern = 12` (line 6518).
6. `memcpy(&lpChar->smCharInfo, &lpTransPlayerInfo->smCharInfo, sizeof(smCHAR_INFO))` (line 6519). Every `smCHAR_INFO` field the `.npc` does not set keeps the `.spc` record's value (for example `SizeLevel`, `JOB_CODE`, `Life`, `ClassClan` and `wPlayClass[0]`).
7. Extract `.npc` file path from `smCharInfo.szModelName2` (line 6522).
8. If path non-empty: clear `szChatMessage` and `smMonsterInfo`, then `smCharDecode(lpFileName, &lpChar->smCharInfo, &lpChar->smMonsterInfo, lpChar->szChatMessage)` (line 6527). This overwrites the `smCharInfo` fields named by keys, clears `szModelName2[0]`, `wPlayClass[1]` and `ArrowPosi[0..1]` (`fileread.cpp:4356–4359`), and populates `smMonsterInfo` with all service flags. If the file cannot be opened, `error.log` receives `NPC definition could not be loaded: <path>`, the slot is released and the NPC is not spawned (6527–6531).
9. Random-position filtering (`rsOpenNPC_RandomPos`): if `rsOpenNPC_RandomPos != -1`, `OpenCount[1] != 0` and `(rsOpenNPC_RandomPos % OpenCount[1]) != OpenCount[0]`, the NPC is skipped (lines 6533–6538). This is the `*출현간격` mechanism for selective NPC appearance. `AddCharInfoFixed()` sets `rsOpenNPC_RandomPos = -1` so an admin-added NPC always opens.
10. Locale name override: if `smMonsterInfo.szName[0]` is non-null (set by `*E_NAME` in `.zhoon`), copy it over `smCharInfo.szName` (lines 6541–6544) and clear `smMonsterInfo.szName`.
11. `srLinkNpcItem(lpChar)` (line 6545): resolve shop item codes from DWORD → `sDEF_ITEMINFO*`.
12. `MoveRange` → `DistAroundDbl` (lines 6547–6548): `dist = MoveRange >> FLOATNS`, `DistAroundDbl = dist*dist`; controls wander radius. `smCharDecode` defaults `MoveRange` to `64*fONE`.
13. `SetLoadPattern(szModelName)` (line 6551): synchronous model load through `AddLoaderPattern` → `LoadCharacterModel`. If it fails or leaves `smMotionInfo` null, `error.log` receives `NPC model could not be loaded: <szModelName> (<szName>)`, the character is closed and `OpenNpc` returns `FALSE` (6551–6557). The underlying exception text is written to `DemoViewer.log` as `[ERROR] Character model load failed: <path>: <reason>` (`src/game/actors/ActorLoading.cpp:196`).
14. If no walk motion exists (`FindMotionCountFromCode(CHRMOTION_STATE_WALK) == 0`), set `MoveSpeed = 0` (stationary NPC) (lines 6560–6563).

### `srLinkNpcItem()` (`OnSever.cpp:2155`)

Iterates `SellAttackItemCode[]`, `SellDefenceItemCode[]`, `SellEtcItemCode[]`, the codes the parser stored. It looks each code up with `FindDefaultItem` (the first ordinary definition of that code, from the index
`rsIndexDefaultItems` builds) and stores the `sDEF_ITEMINFO*` in the same slot of `SellAttackItem[]` (and its siblings). If no match is found the slot is `NULL` and that item is silently dropped from the shop. The codes stay, so linking again gives the same list (`shop-purchases` links twice).

### Admin NPC placement

GM-only (`AdminMode >= 3`). The preview list is filled by `SetNpcFileList(szNpcInfoPath)` (`src/app/playmain.cpp:1254–1290`), which globs `GameServer\npc\*.npc` (at most 65 entries); that call is compiled only under `#ifdef _W_SERVER` (`playmain.cpp:1586–1589`), so in the PristonClient build the list stays empty. `SetNextNpcPattern()` (`playmain.cpp:1293–1322`, bound to Shift+F3 with `smConfig.DebugMode` under `_WINMODE_DEBUG`, lines 2534–2548) decodes the next file into the local player with `smCharDecode(..., 0)`, loads its model and records `NpcSelectedName`. In `AdminCharMode`, Ctrl+Insert calls `SendAdd_Npc()` (`src/app/WinMain.cpp:3808–3812`; `src/network/dispatch/netplay.cpp:6986–7020`), which sends the local player's `smCHAR_INFO`, position and angles with `code = smTRANSCODE_ADD_NPC` and `szModelName2 = NpcSelectedName`. The server handler (`src/Server/OnSever.cpp:20970–20982`) requires `dwTransSize == sizeof(smTRNAS_PLAYERINFO)` and `AdminMode >= 3`, finds the field with `FindStageField(x, z)` and calls `STG_AREA::AddCharInfoFixed()` (`OnSever.cpp:6417–6434`). That copies the packet into the first slot whose `code == 0`, calls `OpenNpc()` and rewrites the whole `.spc` via `SaveCharInfoFixed()`. This is why shipped records store `code = smTRANSCODE_ADD_NPC` (`0x48470070`) and a snapshot of the placing character's stats. `smTRANSCODE_DEL_NPC` (`OnSever.cpp:20984–20996`) clears the matching slot's `code`, closes the NPC and also rewrites the file.

Because the running server rewrites the entire `.spc` on these packets, edit `.spc` files offline with the server stopped. For a manual procedure, including models authored as glTF, see [Adding an NPC with a glTF (.glb) model](#adding-an-npc-with-a-gltf-glb-model).

---

## Adding an NPC with a glTF (.glb) model

This procedure adds a stationary NPC whose body is a self-contained glTF 2.0
binary (`.glb`) with its own skin and animation. It works without source changes:
the model `.ini` points at the `.glb`, the native loader converts it to the
version-2 `.smd` format on first use, and the NPC is placed through an offline
edit of the field's `.spc` file. The concrete example throughout is
**Mythcreature** in Ricarten (see the [worked example](#worked-example-mythcreature-in-ricarten)).

Everything below lives under `bin/`, which is git-ignored as a whole
(`.gitignore:288`, `/bin/`). These files are local runtime data: they are not
versioned with the source and must be copied to every server and client
installation that should show the NPC.

### Files, owners and encodings

| File | Server (`bin/Server/…`) | Client (`bin/Client/…`) | Encoding | Read by |
|---|---|---|---|---|
| `GameServer/NPC/<Name>.npc` | required | not used | CP949 (EUC-KR) text, no BOM, CRLF or LF | `smCharDecode()` in `OpenNpc()` (server only) |
| `char/npc/<Dir>/<Model>.ini` | required | recommended (parsed only when no valid `.inx` exists) | CP949 text | `AddModelDecode()` |
| `char/npc/<Dir>/<Model>.glb` | required until the `.smd` exists | required until the `.smd` exists | binary glTF 2.0 | `smLib3d::Load()` → `ImportGlb` |
| `char/npc/<Dir>/<Model>.inx` | generated at first server load | **copy from the server** | binary, 95,268 bytes | `smModelDecode()` → `ModelIndex::Read` |
| `char/npc/<Dir>/<Model>.smd` | generated (geometry and materials, no images) | generated (textures moved to PNG files) | binary SMD v2 | `smLib3d::Load()` |
| `char/npc/<Dir>/smTextures/<16 hex>.png` | not generated | generated | PNG | renderer texture cache |
| `GameServer/Field/<stage>.spc` | required | not used | binary, exactly 50,400 bytes | `FixedNpcFile::Load()` |

Encoding rules that are easy to break:

- `.npc` and model `.ini` keywords are compared byte-for-byte against CP949
  literals compiled into `fileread.cpp` (`lstrcmp(decode, "*이름")` etc.). A UTF-8
  file never matches any Korean keyword, and a UTF-8 BOM also corrupts the first
  keyword of the file. Mismatched keys are **silently ignored**: an NPC whose
  `.npc` is UTF-8 still spawns with the `.spc` record's name and model and no
  dialog. Write these files as CP949 (for example `iconv -f UTF-8 -t CP949`).
- Tokens are split on space and tab only (`GetConfigWord`,
  `src/app/config/fileread.cpp:105–124`). Quoted values are unquoted by
  `GetString` only where the parser calls it.

### Step 1: model `.ini`

Create `char\npc\<Dir>\<Model>.ini` on the server and the client. Minimal form:

```
*모양파일	<Model>.glb
*서있기동작	<start>	<end>	반복
*끝
```

- `*모양파일` (index 2 of `szIniCommand[]`, `fileread.cpp:127–155`) is handled by
  `AddModelDecode` case 2 (`fileread.cpp:550–555`): one `GetConfigWord` token is
  appended to the `.ini` directory (`SetDirectoryFromFile`). **Quotes are not
  stripped here** (unlike `*동작모음` or `*보조동작파일`), so write the file name
  bare, without spaces. The resulting `szModelFile` must fit in 63 bytes.
- **For a self-contained GLB, do not declare `*동작파일` or `*동작모음`.**
  `*동작파일` sets `szMotionFile`, which `LoadCharacterModel` passes as an
  external skeleton (`src/assets/models/PatternCache.cpp`); `smLib3d::Load` then
  binds the GLB mesh to that SMB by joint names (`BindSkeletonByName`) and ignores
  the GLB's own animation of those joints. Declare it only to keep the NPC's
  original SMB and swap just the mesh (see
  [GLB authoring, section 10](../engine/glb-authoring.md#10-stage-objects-and-model-animation)).
  `*동작모음` would also start the motion-list merge path (`fileread.cpp:934–969`).
- Omit `*정밀모양`, `*보통모양` and `*저질모양`. With a group name count of 0,
  every mesh of the model belongs to all three legacy LOD groups
  (`PatternCache.cpp:282–287`). The renderer then builds simplified levels
  automatically for eligible batches (opaque, depth-writing, at least 256
  triangles); see [Mesh level of detail](../architecture/render-pipeline.md#mesh-level-of-detail).
- `*끝` is a convention only; lines beginning with `//` or any unknown token are
  ignored.
- The `.ini` path used in the `.npc` must be shorter than 64 bytes: the metadata
  ABI keeps 64-byte game paths and `LoadCharacterModel` throws `Character metadata
  path exceeds the INX contract` otherwise (`PatternCache.cpp:202–203`).

### Step 2: map animation frames

Motion lines are any `*…동작` keyword not in the fixed table
(`fileread.cpp:345–462`). `SetIniMotionInfo` (`fileread.cpp:231–290`) reads
`StartFrame` and `EndFrame`, up to four event frames (stored as
`(frame - StartFrame) * 160`), then one non-numeric token (`반복` sets `Repeat`;
an ASCII character other than `(` becomes `KeyCode`), and only after that token
an optional `(N)` rate. A `(N)` placed directly after the frame numbers is
consumed as the non-numeric token and ignored.

| Rule | Evidence |
|---|---|
| Only **animation clip 0** of the model is evaluated for a character body; other glTF animations are imported but never played. | `EvaluateCharacterPose` passes clip index 0 (`src/game/actors/ActorAnimation.cpp:60–65`) |
| `.ini` frames are 30 frames/s: the runtime tick is `frame * 160` at 4800 ticks/s. | `ChangeMotion` (`ActorAnimation.cpp:205`, `221`); `/ 4800.0` at line 64 |
| GLB models have no `sourceMotionRanges`, so frame numbers are **absolute within clip 0** (frame 0 = clip time 0). ASE motion lists instead get a per-file offset. | `PatternCache.cpp:228–242` skips the offset when `sourceMotionRanges` is empty |
| A frame at or beyond the clip duration evaluates tick 80 (about frame 0.5) instead, so an out-of-range motion appears frozen. | `ActorAnimation.cpp:140`; `durationTicks` from the first clip, `PatternCache.cpp:274–275` |
| `*서있기동작` (or `*정지…동작`) → `CHRMOTION_STATE_STAND`, `Repeat` forced. Needed: the NPC think loop returns to STAND after every other motion, and without a STAND entry the actor stays on motion slot 0, which has no frames (`ChangeMotion(0)` fallback in `SetModels`, `ActorAnimation.cpp:97–108`). | `fileread.cpp:412–415` |
| `*걷는동작` → `CHRMOTION_STATE_WALK`, `Repeat` forced. Its presence keeps `MoveSpeed` non-zero, so the NPC wanders within `*이동범위` (default 64 units). | `fileread.cpp:417–420`; `OnSever.cpp:6560–6563` |
| Any other `*…동작` whose name contains none of the special substrings gets `State = TRUE` (1). At the end of a STAND loop the plain NPC branch selects one with probability 1/4, but on the next server tick the same branch replaces every non-walk motion whose state is below `0x100` and is not STAND with STAND. Such a line therefore shows at most its first frame; it is not a usable idle variation. | `fileread.cpp:359–360`; `character.cpp:2693–2695` (selection), `2658–2671` (replacement) |
| Several `*서있기동작` lines are the way to vary a plain NPC. Three of four STAND ends call `SetMotionFromCode(CHRMOTION_STATE_STAND)`, which picks one matching entry at random. In the other quarter no `State = TRUE` motion exists, so the NPC requests WALK when `DistAroundDbl` is non-zero (default `*이동범위`); without a walk motion that request fails and the entry that just wrapped repeats. The cut between entries does not blend, so every entry must start and end in the same pose. | `character.cpp:2693–2706`; `ActorAnimation.cpp:439–446`; `OnSever.cpp:6547–6548` |
| Avoid the `(N)` rate syntax on stationary NPCs. Any rate makes `NpcMotionRate[CHRMOTION_EXT]` non-zero and selects the weighted branch, which sets `Angle.y = rand() % ANGCLIP` after every non-walk motion, so the NPC keeps turning. Without rates and without a walk motion, `MoveSpeed == 0` preserves the placed facing. | `character.cpp:2568–2640` (random facing at 2635); `character.cpp:2695–2696` |

Choose loop frames whose first and last poses match; the loop wraps from
`EndFrame` to `StartFrame` without blending. Root translation inside the clip
is played as authored: the mesh moves away from the placement point, while the
click rectangle, collision and name stay at the placement.

Only `*…동작` lines are needed. The client plays the NPC from the motion index
and frame the server sends, so server and client must use the **same `.inx`**
(the motion table order must be identical).

### Step 3: choose the scale

The glTF importer applies no unit conversion: one glTF metre becomes one world
unit (`fONE = 256` fixed-point units, `src/core/GameUnits.h:6`). Priston
character models are roughly 44 world units tall; the click rectangle uses
`44*fONE` as its width and minimum height
(`src/presentation/actors/ActorRender.cpp:554–567`). A glTF creature authored
at real-world size in metres is therefore about 20 times too small.

`*모델크기 <factor>` in the `.npc` stores `(short)(atof(factor)*256)` in
`smCHAR_INFO.wPlayClass[1]` (`fileread.cpp:4706–4711`); 1.0 is stored as 0.

- The factor must stay below 128. `128*256` does not fit in the signed 16-bit
  intermediate; the field itself is a `WORD`.
- It scales the pose root transform (`ActorAnimation.cpp:136`), is passed to the
  renderer as the presentation scale for lighting normalization
  (`ActorRender.cpp:485–487`, `541–544`), and multiplies the click rectangle
  height (`ActorRender.cpp:557–560`).
- It does not scale the click rectangle width (fixed `44*fONE`, line 554),
  `PatHeight`/`PatWidth` (`src/game/actors/ActorEquipment.cpp:90–91`) or the
  movement collision radius (`src/game/actors/ActorMovement.cpp:222`). These use
  the unscaled model bounds (`PatternCache.cpp:261–271`).
- It is sent to clients inside `smCHAR_INFO`; clients do not read the `.npc`.

### Step 4: `.npc` definition

Create `bin\Server\GameServer\NPC\<Name>.npc` (CP949). The path written into the
`.spc` must fit in 59 bytes (`szModelName2[60]`). Keys commonly needed for a
decorative or dialog NPC (all in `smCharDecode`, `src/app/config/fileread.cpp:4330–5431`):

| Key | Effect | Line |
|---|---|---|
| `*속성 NPC` | Any value other than `적` gives `State = 0` (NPC) | 4641–4650 |
| `*이름 "<name>"` | `szName`; `lstrcpy` without a bound, so at most 31 bytes | 4381–4386 |
| `*E_NAME "<name>"` (or `*Name`) | English name; `*E_NAME` outranks `*Name` whatever the order and empty values are skipped. Stored in `smMonsterInfo.szName`, then copied over `szName` by `OpenNpc` | `smCharDecode` |
| `*모양파일 "<path>.ini"` | `szModelName` (quotes are stripped here); at most 63 bytes | 4491–4498 |
| `*대화 "<text>"` | Korean dialog line. Each line is interned with `SetNPCMsg` (up to `NPC_MESSAGE_MAX = 20` per NPC) and copied into `szChatMessage`. Kept only when the NPC has no `*E_CHAT` line | `smCharDecode` |
| `*E_CHAT "<text>"` | English dialog line, same list. The first `*E_CHAT` removes the `*대화` lines stored before it; later `*대화` lines are skipped | `smCharDecode` |
| `*레벨 <n>` | `Level` | 4686–4690 |
| `*크기 <word>` | `SizeLevel` from `szCharSizeCodeName[]` | 4653–4667 |
| `*두목` | `wPlayClass[0] = MONSTER_CLASS_BOSS` (the key `*보스` does not exist) | 4693–4697 |
| `*계급 <n>` | `wPlayClass[0]`: 0 = no client quest dispatch, 1–999 monster classes, 1001–1022 quest NPC codes. Omitted = keep the `.spc` record's value | 4699–4703 |
| `*모델크기 <f>` | `wPlayClass[1]` scale (Step 3) | 4706–4711 |
| `*이동범위 <f>` | `smMonsterInfo.MoveRange = f*fONE` (wander radius; only matters with a walk motion) | 4927–4931 |
| `*연결파일 "name\<x>.zhoon"` | Continue parsing another file relative to the `.npc` directory (locale sidecar) | 5405–5416 |

A single `*대화` line with English text is enough: with
`NpcMsgCount == 1` the server sends `szChatMessage` as the whisper; with more
lines it picks a random entry from `lpNpcMessage[]`
(`src/Server/Svr_Damge.cpp:503–523`). Shipped NPCs comment out their Korean
`*대화` lines and take English dialog from `*E_CHAT` in `.zhoon` sidecars; any
`*E_CHAT` line also discards the NPC's `*대화` lines. `*B_NAME`/`*B_CHAT` and the
other regional keys are not recognised and are ignored.

Service keys (shops, warehouse, teleport, quests) are documented in
[../data/npc-script-format.md](../data/npc-script-format.md).

### Step 5: add the placement record to the field's `.spc`

Stop the server first (it rewrites the file on admin add/delete). Determine the
file with `SetFieldInfoPath` as described in
[Data chain](#data-chain); Ricarten is `bin\Server\GameServer\Field\village-2.ase.spc`.
Pick a free slot (`code == 0`). The simplest correct record is a copy of an
active record from the same field with these fields replaced. Record `r` starts
at file offset `r * 504`; offsets below are relative to the record
(little-endian):

| Offset | Width | Field | What to write |
|---:|---:|---|---|
| 0 | 4 | `size` (int32) | keep 504 (only informational; the loader overwrites it) |
| 4 | 4 | `code` (int32) | non-zero marks the slot active; all 211 active records in the shipped `.spc` files use `0x48470070` (`smTRANSCODE_ADD_NPC`) |
| 8 | 32 | `smCharInfo.szName` | NUL-terminated CP949 name; overwritten by `*이름` |
| 40 | 64 | `smCharInfo.szModelName` | NUL-terminated `.ini` path; overwritten by `*모양파일` |
| 104 | 60 | `smCharInfo.szModelName2` | NUL-terminated `.npc` path, e.g. `GameServer\npc\<Name>.npc`; **the only field that selects the definition** |
| 176 | 4 | `smCharInfo.State` | 0; overwritten by `*속성` |
| 392 | 2 | `smCharInfo.wPlayClass[0]` | kept unless the `.npc` has `*계급`/`*두목`; check the donor's value |
| 394 | 2 | `smCharInfo.wPlayClass[1]` | ignored (reset by `smCharDecode`) |
| 472 | 4 | `dwObjectSerial` | any value; `OpenNpc` assigns a new serial (0 is fine) |
| 476, 480, 484 | 4 each | `x`, `y`, `z` (int32 fixed-point) | world position × 256 |
| 488, 492, 496 | 4 each | `ax`, `ay`, `az` (int32) | angles; `ANGLE_360 = 4096` (`src/core/AngleTables.h:21`) |
| 500 | 4 | `state` | 0 in shipped records |

Offsets 8–471 are the 464-byte legacy `smCHAR_INFO` image; within it,
character offset `c` is at record offset `8 + c` (the complete mapping and the
pointer-hole conversion are in
[../data/spawn-and-drop-formats.md](../data/spawn-and-drop-formats.md#exact-spc-disk-offsets-and-conversion)).
Any `smCHAR_INFO` field the `.npc` does not set keeps the donor's value.

Constraints enforced by `FixedNpcFile::Load` (`src/Server/data/FixedNpcFile.cpp:130–167`):
the file must remain exactly `100 * 504 = 50,400` bytes, and every active
record must have a NUL inside `szName`, `szModelName` and `szModelName2`. One bad
record makes the load fail and **no NPC of that field spawns**, with no log line.
Clear the unused bytes after each new string so donor text is not left behind.

Position and orientation:

- World coordinates are fixed-point with `fONE = 256`: `x = world_x * 256`.
- Pick `y` from a nearby NPC standing on the same floor. Neither side snaps an
  NPC to the terrain: `OpenNpc` copies `y` into `pY` (`OnSever.cpp:6504`), the
  client assigns the received `y` (`ActorInfoMessages.cpp:299`), and the floor
  probe for a received actor only selects `OnStageField` (lines 79–89). A wrong `y`
  leaves the NPC floating or sunk. On the Ricarten plaza Arent stores 52611
  (205.51 units) and Sod_05, salon and Arad store 52608 (205.5).
- `ay` is the heading in 4096ths of a turn; copying a neighbour's `ay` faces the
  NPC the same way. Keep values in 0–4095 (a few shipped records store larger
  values such as 8004).
- Do not reuse the exact `x/y/z` of another NPC: the duplicate guard rejects it
  silently (`OnSever.cpp:6483–6494`).

An offline edit that clones Ricarten slot 12 (Arent) into free slot 47:

```python
import struct
path = r"bin/Server/GameServer/Field/village-2.ase.spc"
R = 504
data = bytearray(open(path, "rb").read())
assert len(data) == 100 * R
assert struct.unpack_from("<i", data, 47 * R + 4)[0] == 0      # slot 47 is free
rec = bytearray(data[12 * R:13 * R])                           # donor: Arent

def put(offset, size, text):
    raw = text.encode("cp949")
    assert len(raw) < size
    rec[offset:offset + size] = raw + b"\0" * (size - len(raw))

put(8, 32, "Mythcreature")
put(40, 64, r"char\npc\Mythcreature_round_4\Mythcreature_round_4.ini")
put(104, 60, r"GameServer\npc\Mythcreature.npc")
struct.pack_into("<I", rec, 472, 0)
struct.pack_into("<iii", rec, 476, -35 * 256, 52608, -17533 * 256)
struct.pack_into("<iii", rec, 488, 0, 2120, 0)
data[47 * R:48 * R] = rec
open(path, "wb").write(data)
```

`tools/audit_ricarten_npc_assets.py` (Python 3.10 or newer) reports any `.npc`
referenced by `village-2.ase.spc` that is missing on the server.

### Step 6: first server start (`.inx` and server `.smd`)

On startup `LoadStage` → `OpenNpc` → `SetLoadPattern(szModelName)` →
`LoadCharacterModel(<ini>)` (`PatternCache.cpp:178–292`):

1. `smModelDecode` (`fileread.cpp:1011–1122`) looks for the sibling `.inx`
   (`smFindFile(szFile, "inx")`). Without one, `AddModelDecode` parses the `.ini`.
2. In the server build the `#ifndef _W_SERVER` quit branch
   (`fileread.cpp:973–978`) is absent, so `AddModelDecode` encodes the filename
   keywords and writes `sizeof(smMODELINFO)` = 95,268 bytes (the extended layout,
   `src/assets/models/ModelIndex.h:9`) to `<Model>.inx` (`fileread.cpp:980–997`).
3. `smLib3d::Load(<Model>.glb)` runs with `MigrationPolicy::Upgrade`,
   `preferCompiled = true`, `keepSourceBackup = false` and, on the server,
   `migrateTextures = false` and `keepEmbeddedImages = false`
   (`PatternCache.cpp:88–104`). No `.smd` exists yet, so the GLB is imported and
   published as the sibling `<Model>.smd`. The server copy holds geometry and
   materials without the embedded images (no `smTextures` directory); a server
   `.smd` written before this rule is rewritten without them on its next load.
4. If the model loads, the NPC spawns. On later starts the server also preloads
   every `Char\Npc\<dir>\*.inx` (requested by its `.ini` name) before fields
   load (`LoadOftenNpc()` at `src/Server/OnSever.cpp:10975`, before `srReadStage()`;
   `src/assets/models/ModelPreload.cpp:245–261`, folder walk from line 383). On the
   first start the `.inx` does not exist yet, so the model is loaded only by
   `OpenNpc`.

The `.inx` keyword check is tied to the exact request string. `ModelKeyWordEncode`
and `ModelKeyWordDecode` use `GetSpeedSum` of the `.inx` path as requested
(`fileread.cpp:982–984`, `1063–1065`; `src/game/actors/character.cpp:206–235`).
The sum folds `a–z` to upper case but depends on every other byte and on the
length, so `char\npc\X\X.ini` and `char/npc/X/X.ini` produce different keywords.
Keep the `*모양파일` spelling in the `.npc` fixed after the `.inx` exists. If it
changes, delete the `.inx` so it is regenerated. A mismatch makes
`smModelDecode` return `FALSE` (`Cannot decode character metadata: …`).

### Step 7: deploy to the client

Copy `<Model>.ini`, `<Model>.glb` and the **server-generated `<Model>.inx`** to
`bin\Client\char\npc\<Dir>\`.

- A client that finds only the `.ini` parses it and then, unless
  `smConfig.DebugMode` is set, sets the global `quit` flag and returns
  (`fileread.cpp:973–978`). The client exits as soon as the NPC comes into range.
  A DebugMode client (see [../data/ini-and-config.md](../data/ini-and-config.md))
  writes the `.inx` itself, because the writer is not role-gated.
- The client never reads the `.npc`. It builds the NPC from the
  `smTRNAS_PLAYERINFO` the server sends (`rsSendCharInfo`) and loads
  `smCharInfo.szModelName` (`ActorInfoMessages.cpp:289–296`). The name, level,
  size and `*모델크기` scale arrive in that record.
- On first sight the client converts the GLB to `<Model>.smd` and writes each
  embedded image as `smTextures/<FNV-1a-64 of the PNG bytes, 16 hex digits>.png`
  next to it (`Library.cpp:57–72`, `99–162`). Loading is synchronous
  (`AddLoaderPattern` → `CreateLoaderThread` → `smLoaderThreadProc`,
  `ActorLoading.cpp:70–95`), so the first encounter with a large GLB stalls the
  client until conversion finishes. Ship the client-generated `.smd` and
  `smTextures/` to avoid this. The server's `.smd` has no images and cannot be
  copied to a client.
- Once the `.smd` exists, the `.glb` is only needed for reimport. With
  `preferCompiled` a present `.smd` is always used (`Library.cpp:278–285`).

### Step 8: updating the model later

- The runtime never compares a present `.smd` against its `.glb`. After
  replacing the `.glb`, delete `<Model>.smd` on the server and on the clients, or
  start the executable with `/reload=0`, which sets
  `Priston::Assets::SetModelReimport(true)` (`src/app/WinMain.cpp:3354–3375`,
  parsed by the `WinMain` shared by both roles) and forces reimport from ASE/GLB
  sources. That switch reimports every model loaded during the run, not only the
  changed one.
- After editing the `.ini`, delete the server `.inx`, restart the server and copy
  the new `.inx` to the clients. `/reload=0` does not rebuild `.inx` files.
- Frame numbers in an `.inx` are not plain integers. When `MotionCount` exceeds
  `CHRMOTION_EXT` (10), which a single extended motion already does, the writer
  interleaves the non-zero `StartFrame`/`EndFrame` of motions 10 and above with
  bytes of `GetSpeedSum(<request>.inx)` in `MotionKeyWord_1`/`MotionKeyWord_2`
  (`MotionKeyWordEncode`, `fileread.cpp:6515–6551`). The reader rejects the file
  when the recovered keyword differs (`MotionKeyWordDecode`, `6554–6601`).
- Old `smTextures/*.png` files are content-addressed and are not deleted; they
  are harmless.

### GLB content accepted by the importer

`src/smLib3d/src/ImportGlb.cpp` rejects, with an `smLib3d::Error`: external
buffers or more than one buffer (line 526), non-embedded images or images other
than PNG/JPEG (118–119), non-triangle primitives, morph targets and Draco
compression (280), sparse index accessors (346), animated nodes that use a
matrix instead of TRS (376), and lights, cameras or GPU instancing (536). A
skinned mesh needs `JOINTS_0`/`WEIGHTS_0` with a non-zero total weight per vertex
(243–268). See [../engine/smd-smb-v2-format.md](../engine/smd-smb-v2-format.md#loading-publication-and-ownership)
for publication and migration rules.

### Failure symptoms

| Symptom | Cause | Where it is reported |
|---|---|---|
| No NPC of the whole field appears | `.spc` size is not 50,400 bytes, or an active record has an unterminated name string | nothing is logged; `FixedNpcFile::Load` returns false and `LoadStage` skips all NPCs |
| Only the new NPC is missing | `.npc` path in `szModelName2` cannot be opened | server `error.log`: `NPC definition could not be loaded: <path>` (`OnSever.cpp:6528`) |
| Only the new NPC is missing | Model cannot load (missing/quoted `*모양파일`, `*동작파일` with a GLB, path ≥ 64 bytes, `.inx` keyword mismatch, invalid GLB) | server `error.log`: `NPC model could not be loaded: <ini> (<name>)` (`OnSever.cpp:6553`); `bin/Server/DemoViewer.log`: `[ERROR] Character model load failed: <ini>: <reason>` (`ActorLoading.cpp:196`) |
| Error at server start for an existing `.inx` | Preload of `Char\Npc\<dir>\<file>.ini` failed | `DemoViewer.log`: `[ERROR] Model preload failed: <path>: <reason>` (`ModelPreload.cpp:85`) |
| Untextured parts | Texture reference could not be resolved | `DemoViewer.log`: `[ERROR] smLib3d: Missing texture: …` (`PatternCache.cpp:115–116`) |
| NPC missing without any log | Duplicate `x/y/z` of another NPC, or `*출현간격` filtering | none (`OnSever.cpp:6483–6494`, `6533–6538`) |
| Client closes when the NPC comes into range | `.inx` missing on the client and DebugMode off | none; `quit` flag (`fileread.cpp:973–978`) |
| Client disconnects when the NPC comes into range | Client-side model load failure (missing `.glb`/`.smd`, bad `.inx`) | client `DemoViewer.log`: `[ERROR] Character model load failed: …` and `DisconnectFlag` (`ActorLoading.cpp:196–198`); client `error.log`: `Mesh BodyModel Error [ <name> ] ( <ini> )` (`ActorInfoMessages.cpp:52–59`) |
| NPC is tiny | Missing `*모델크기` for a metre-scale glTF | — |
| NPC frozen in one pose | Motion frames beyond clip 0's duration, the wanted animation is not clip 0, or the STAND range covers a still part of the clip | — |
| NPC floats or is sunk | Wrong `y` | — |
| NPC keeps turning | `(N)` rate token on a motion line | — |
| Clicking opens a quest popup | `wPlayClass[0]` inherited from the donor record | — |
| Korean keys have no effect, name/model come from the `.spc` | `.npc` or `.ini` not saved as CP949, or has a BOM | — |

All log files are written to the process working directory (`bin/Server` or
`bin/Client`): `error.log` by `Utils_Log(LOG_ERROR, …)`
(`src/core/diagnostics/GameLog.cpp`), `DemoViewer.log` by `Log::output`
(`src/core/diagnostics/Log.cpp:33–36`). `error.log` and `debug.log` are deleted at
every start (`Utils_DeleteLogFiles()`, `src/app/WinMain.cpp:359`);
`DemoViewer.log` is appended across runs.

### Worked example: Mythcreature in Ricarten

**Source asset.** `Mythcreature_round_4.glb` (23,114,468 bytes) is a Sketchfab
export (glTF `asset.extras`: *Mythcreature round 4 - 3D Editor (with Sound)* by
Carl Damy, CC-BY-4.0; the license requires attribution). It holds 8 meshes
(47,129 triangles), one skin, 18 embedded PNG/JPEG images and one animation,
`Arachne`, lasting 33.33 s (1000 frames at 30 frames/s). Its POSITION bounds
span about 2.35 m vertically; posed it is about 2.15 units tall.

**Model `.ini`** (`bin\{Server,Client}\char\npc\Mythcreature_round_4\Mythcreature_round_4.ini`,
CP949, shown decoded):

```
// Mythcreature_round_4: GLB model with its own skeleton; clip 0 "Arachne" at 30 fps.

*모양파일	Mythcreature_round_4.glb

*서있기동작		0		999	반복

*끝
```

The STAND loop plays the whole clip. Frame 1000 repeats the pose of frame 0,
so the loop ends at 999 and wraps without a visible cut. The clip has root
motion: at `*모델크기 20` the creature rests about 56 units behind its placement
point, rises and advances onto it (frames 270–350), stands with upper-body
gestures and a strike (350–810), runs a circle reaching about 85 units from the
placement (810–880) and settles back into the rest pose (880–940). Its legs
move only during the rise, the strike, the run and the return; frames 0–270 are
an almost still rest pose. A loop limited to frames 0–75 therefore shows a
motionless NPC. There is no walk motion, so `MoveSpeed` becomes 0 and the NPC
keeps its placed heading. There is no `(N)` rate, so the plain NPC branch runs.

**Definition** (`bin\Server\GameServer\NPC\Mythcreature.npc`, CP949, CRLF, no BOM,
shown decoded):

```
*속성		NPC
*이름		"Mythcreature"
*모양파일	"char\npc\Mythcreature_round_4\Mythcreature_round_4.ini"
*레벨		100
*모델크기	20
*대화		"The ancient creature watches you in silence."
```

`*모델크기 20` stores 5120 in `wPlayClass[1]`, so the creature renders about
43 units tall. It has no `*계급` and inherits 0 from the donor record. It has no
`*연결파일`/`.zhoon`. With no `*E_NAME`/`*Name`, the server uses `*이름` as the display name and sends
the single `*대화` line on click.

**Placement** (`bin\Server\GameServer\Field\village-2.ase.spc`, slot 47, previously
all zero), cloned from slot 12 (Arent, `ricarden-warehouse.npc`):

| Field | Record offset | Value |
|---|---:|---|
| `size` / `code` | 0 / 4 | 504 / `0x48470070` (kept) |
| `szName` | 8 | `Mythcreature` |
| `szModelName` | 40 | `char\npc\Mythcreature_round_4\Mythcreature_round_4.ini` |
| `szModelName2` | 104 | `GameServer\npc\Mythcreature.npc` |
| `wPlayClass[0]` | 392 | 0 (inherited from Arent's record) |
| `dwObjectSerial` | 472 | 0 |
| `x`, `y`, `z` | 476, 480, 484 | −8960, 52608, −4488448 = world (−35, 205.5, −17533) |
| `ax`, `ay`, `az` | 488, 492, 496 | 0, 2120, 0 (same heading as Arent, about 186°) |

Arent stands at world (−101.1, 205.51, −17154.3), about 385 units away. The
file remains 50,400 bytes.

**Second placement** in Forest 1 (`bin\Server\GameServer\Field\fore-1.ase.spc`,
field index 2, `forest\fore-1.ase`), slot 1, previously all zero, cloned from
slot 0 (Stella, `Stella.npc`, `wPlayClass[0]` 0). The same `.npc` and model
serve both fields; only the placement differs:

| Field | Record offset | Value |
|---|---:|---|
| `szName` / `szModelName` / `szModelName2` | 8 / 40 / 104 | as in Ricarten |
| `dwObjectSerial` | 472 | 0 |
| `x`, `y`, `z` | 476, 480, 484 | 345856, 60406, −3539968 = world (1351, 235.96, −13828) |
| `ax`, `ay`, `az` | 488, 492, 496 | 0, 600, 0 (same heading as Stella) |

Stella stands at world (1681.6, 244.0, −13908.0), about 340 units east. The
`y` value is the terrain height sampled from the stage geometry of
`bin\backup\Server\Field\forest\fore-1.smd` (`SMD Stage data Ver 0.72`): the
ground is a flat surface at 235.96 within about 120 units of the placement,
enough for the circular run. Stella's own `y` matches the 244.32 top of the
platform she stands on, which confirms that this geometry matches the field.

**Generated files.** The first `PristonServer` start wrote
`bin\Server\char\npc\Mythcreature_round_4\Mythcreature_round_4.inx`
(95,268 bytes) and `Mythcreature_round_4.smd` (about 41 MB with the embedded
images, written before servers discarded them; the next server load rewrites it
without them).
The `.inx` was copied to `bin\Client\char\npc\Mythcreature_round_4\`. The client
writes its own `.smd` and `smTextures\*.png` there on first load. The later
change from `0 75` to `0 999` re-encoded motion 10's `EndFrame` with the same
path keyword, which changes only the two `EndFrame` bytes a regeneration would
change, and the server file was copied to the client again.

---

## `smCHAR_MONSTER_INFO`: NPC Runtime Descriptor

Defined at `src/network/protocol/smPacket.h:547`. Populated by `smCharDecode()` from the `.npc` file. On the server, embedded directly as `smCHAR::smMonsterInfo` (not a pointer).

NPC-relevant fields (for full field list including monster combat fields see [../gameplay/character-system.md](../gameplay/character-system.md)):

```cpp
// Shop inventory: item codes as loaded, and their definitions linked by srLinkNpcItem
int    SellAttackItemCount;          // *무기판매
DWORD  SellAttackItemCode[32];
sDEF_ITEMINFO *SellAttackItem[32];
int    SellDefenceItemCount;         // *방어구판매
DWORD  SellDefenceItemCode[32];
sDEF_ITEMINFO *SellDefenceItem[32];
int    SellEtcItemCount;             // *잡화판매
DWORD  SellEtcItemCode[32];
sDEF_ITEMINFO *SellEtcItem[32];

// Service flags
int    SkillMaster;                  // *스킬수련 = TRUE
int    SkillChangeJob;               // *직업전환 N: rank-up quests offered (1..4; 4 = up to tier 5)
int    WareHouseMaster;              // *아이템보관 = TRUE
int    ItemMix;                      // *아이템조합=1, *아이템연금=200
int    ItemAging;                    // *아이템에이징 = TRUE
int    CollectMoney;                 // *모금함 = TRUE
int    GiftExpress;                  // *경품배달 = TRUE
int    EventGift;                    // *경품추첨 = TRUE
int    Smelting;                     // *아이템제련 = TRUE
int    Manufacture;                  // *아이템제작 = TRUE
int    MixtureReset;                 // *믹스처리셋 = TRUE

// Quest/event flags
int    EventNPC;                     // *이벤트매표소 N
int    ClanNPC;                      // *클랜기능 = TRUE
int    WingQuestNpc;                 // *윙퀘스트=1, *퀘스트이벤트=N
int    StarPointNpc;                 // *별포인트적립 N (default 20)
int    GiveMoneyNpc;                 // *기부함 = TRUE
int    TelePortNpc;                  // *텔레포트 N (1, 2, or 3)
int    BlessCastleNPC;               // *블레스캐슬 N
int    PollingNpc;                   // *설문조사 N

// Media
char  *szMediaPlayNPC_Title;         // *동영상제목
char  *szMediaPlayNPC_Path;          // *동영상경로

// Quest hook
int    QuestCode;                    // *퀘스트코드 field 1
int    QuestParam;                   // *퀘스트코드 field 2

// Appearance interval
short  OpenCount[2];                 // *출현간격 [0]=sequence, [1]=random count

// Dialog
char  *lpNpcMessage[NPC_MESSAGE_MAX]; // *대화 / *E_CHAT
int    NpcMsgCount;
```

`NPC_MESSAGE_MAX = 20` (`src/network/protocol/smPacket.h:542`).

---

## The `wPlayClass[0]` Dispatch Table (1001–1022)

The `.npc` directive `*계급 N` places value `N` into `smCharInfo.wPlayClass[0]`. When the player clicks an NPC with `State == smCHAR_STATE_NPC` (line 2438 `playmain.cpp`), the client checks:

```cpp
// playmain.cpp:2454-2505 (inside cooldown guard: dwClassDelayTime < dwPlayTime)
if ( lpCharMsTrace->smCharInfo.wPlayClass[0] ) {
    switch( lpCharMsTrace->smCharInfo.wPlayClass[0] ) {
        // sinQuest dispatch ...
    }
    // ALWAYS called unconditionally for all non-zero codes:
    HaCheckQuestNpc( lpCharMsTrace->smCharInfo.wPlayClass[0] );
    dwClassDelayTime = dwPlayTime + 1000*5;  // 5-second cooldown
}
```

The 5-second cooldown at `playmain.cpp:2454` (`if (dwClassDelayTime < dwPlayTime)`) applies to the ENTIRE quest dispatch block. The cooldown is also separate from the server's 1.5-second rate limit (`Svr_Damge.cpp:474`).

### Full dispatch table

| Code | `switch` case in `playmain.cpp` | Job condition | Function called | `HaCheckQuestNpc` effect | Shipped `.npc` example |
|---|---|---|---|---|---|
| `0` | no case | — | none | not called (guard `if wPlayClass[0]`) | `Chocolate.npc`, `BloodyBattle.npc` |
| `1001` | `case 1001:` (line 2458) | `JOB_CODE <= 8` (ALL classes) | `sinCheckLevelQuest30()` | no case (silent) | `ricarden-store.NPC` (Allia) |
| `1002` | `case 1002:` (line 2462) | `JOB_CODE > 4` (Morayion only) | `sinCheckLevelQuest30()` | no case (silent) | `phillay-store.npc` (Pillia) |
| `1003` | `case 1003:` (line 2466) | `JOB_CODE <= 4` (Tempskron only) | `sinCheckLevelQuest55()` | no case (silent) | `ricarden-master.npc` (Berkan) |
| `1004` | `case 1004:` (line 2470) | `JOB_CODE > 4` (Morayion only) | `sinCheckLevelQuest55_2()` | no case (silent) | `phillay-master.npc` (Reymon) |
| `1005` | `case 1005:` (line 2474) | none | `sinCheckLevelQuest70()` + `sinCheckLevelQuest80()` + `sinCheckLevelQuest85()` | no case (silent) | `templer.npc` |
| `1006` | `case 1006:` (line 2479) | none | `sinCheckLevelQuest90()` | no case (silent) | `yura-Force-master.NPC` (Force Master) |
| `1007`–`1009` | no case | — | none | no case (silent) | No shipped `.npc` file |
| `1010` | `case 1010:` (line 2483) | none | `sinCheckLevelQuest80_2(0)` | no case (silent) | **No shipped `.npc` file** (dead code) |
| `1011` | `case 1011:` (line 2486) | none | `sinCheckLevelQuest80_2(1)` | no case (silent) | `navisko-civilian2.npc` (Minyuren) |
| `1012` | `case 1012:` (line 2489) | none | `sinCheckLevelQuest80_2(0)` + `sinCheckLevelQuest90_2(0)` | no case (silent) | `derik.NPC` (Knight Commander Derik) |
| `1013` | `case 1013:` (line 2493) | none | `sinCheckLevelQuest90_2(1)` + `chaQuest.showFuryQuest()` | no case (silent) | `ray.NPC` (Royal Mage Ray) |
| `1014` | no case | — | none | `chaQuest.HaCheckQuestElementary(0)` — Ha guide NPC | `ji_woo.npc` |
| `1015` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 1, 1)` — Ricarden warehouse | `ricarden-warehouse.npc` |
| `1016` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 1, 2)` — Phillay warehouse (Lavenda) | `phillay-warehouse.npc` |
| `1017` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 3, 2)` — Bartz (Phillay equip) | `phillay-equip1.npc` |
| `1018` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 3, 1)` — Goden (Ricarden equip) | `ricarden-equip1.NPC` |
| `1019` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 4, 1)` — Ricarden guard | `ricarden-guard1.npc` |
| `1020` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 4, 2)` — Phillay guard | `phillay-guard1.npc` |
| `1021` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 5)` — Ruiden equip shop | `ruiden-equip.npc` |
| `1022` | no case | — | none | `chaQuest.HaCheckQuestElementary(1, 7)` — Navisko equip shop | `navisko-equip.npc` |

**Critical: `wPlayClass[0] = 1001` is NOT Tempskron-only.** The guard at `playmain.cpp:2459` is `JOB_CODE <= 8`, which includes all 8 base job codes. Only `1002` (Morayion: `JOB_CODE > 4`) and `1003` (Tempskron: `JOB_CODE <= 4`) are clan-gated.

**Dead code note on `1010`:** `case 1010: sinCheckLevelQuest80_2(0)` exists at line 2483 in the compiled source but no `.npc` file in `bin/Server/GameServer/NPC/` uses `*계급 1010`. This is confirmed by exhaustive grep of all shipped NPC files.

**Codes 1014–1022** are handled exclusively by `HaCheckQuestNpc()` (`src/game/quests/HaQuest.cpp:587`), which is called unconditionally after the `switch`. The `switch` has no cases for these values, so they fall through silently.

**JOBCODE constants** (`src/network/protocol/smPacket.h:2735`):
- Tempskron (JOB_CODE 1–4): `JOBCODE_FIGHTER=1`, `JOBCODE_MECHANICIAN=2`, `JOBCODE_ARCHER=3`, `JOBCODE_PIKEMAN=4`
- Morayion (JOB_CODE 5–8): `JOBCODE_ATALANTA=5`, `JOBCODE_KNIGHT=6`, `JOBCODE_MAGICIAN=7`, `JOBCODE_PRIESTESS=8`

---

## Client → Server: The NPC "Click-Attack" Packet Flow

Clicking on an NPC does NOT send a dedicated "talk" packet. The client re-uses the standard attack packet `smTRANSCODE_ATTACK_DAMAGE`, with special encoding for quest codes.

### Step 1: Client prepares quest state and calls `dm_SendTransDamage()`

`playmain.cpp` (lines 2436–2513):

```cpp
// Check if quest state should be embedded:
attack_RegState = 0;
if ( lpCharMsTrace->smCharInfo.State == smCHAR_STATE_NPC ) {
    if (sinQuest_ChangeJob2.CODE) {
        // Quest code in upper 16 bits, param flag in lower 16 bits
        attack_RegState = (sinQuest_ChangeJob2.CODE << 16);
        if ( sinQuest_ChangeJob2.CODE==SIN_QUEST_CODE_CHANGEJOB2_NPC_M ||
             sinQuest_ChangeJob2.CODE==SIN_QUEST_CODE_CHANGEJOB2_NPC_D ) {
            if ( !cInvenTory.SearchItemCode(sinMA1|sin01) && ... )
                attack_RegState |= 1;   // param = 1 = "need item"
        }
    }
    // ... wPlayClass dispatch (quest callbacks)
    // Then send:
    AttackResult = dm_SendTransDamage(lpCharMsTrace, 0, 0, 0, attack_RegState, lpCurPlayer->AttackSkil, TRUE);
}
```

### Step 2: `dm_SendTransDamage()` handles `smCHAR_STATE_NPC`

`src/game/combat/Damage.cpp:263–269`:

```cpp
case smCHAR_STATE_NPC:
    if ( MouseItem.Flag ) return FALSE;   // cannot open NPC with an item held on cursor
    AttackState = Resistance;             // Resistance = attack_RegState = quest code encoded
    Resistance = 0;
    break;
```

The `AttackState` field in `TRANS_ATTACKDATA2` thus carries the quest code in upper 16 bits and parameter in lower 16 bits.

The packet sent is `smTRANSCODE_ATTACK_DAMAGE` (`0x50322000`), NOT `smTRANSCODE_ATTACKDATA` (`0x48470030`). The modern damage packet (`TRANS_ATTACKDATA2`, `smPacket.h:806`) is used. The socket is `GetServerSock(lpChar->ServerCode)`.

### Step 3: Server receives in `rsRecvAttackData_Old()` (`Svr_Damge.cpp:96`)

```cpp
// Line 128: distinguish NPC vs monster
if ( !lpChar || lpChar->smCharInfo.State != smCHAR_STATE_NPC ) {
    lpPlayInfo->AttackCount++;   // count toward anti-hack threshold
}
// ...
// Line 223: branch on State
if ( lpChar->smCharInfo.State ) {   // State != 0 → monster path (damage)
    ...
} else {                             // State == 0 → NPC service path
    // Lines 474–691: rate-limit + full service dispatch
}
```

---

## Server NPC Service Dispatch (`Svr_Damge.cpp:471–691`)

The rate-limit guard at line 474:
```cpp
if ( abs((long)lpPlayInfo->dwLastAttackTime - (long)dwTime) > 1500 )
```
Server enforces a **1.5-second minimum** between NPC service openings per player. If the guard fails the entire block is skipped silently.

When it passes, `lpPlayInfo->dwLastAttackTime = dwTime` is updated, then services are dispatched in this **fixed sequential order**:

| Step | Condition | Action | Packet / Function |
|---|---|---|---|
| 1 | `smMonsterInfo.QuestCode != 0 && QuestCode == (AttackState>>16)` | Quest NPC trigger | `rsProcessQuest(lpPlayInfo, lpChar, code, param)` — returns `TRUE` to early-exit on match |
| 2 | `szChatMessage[0] != 0 && (!EventNPC || EventNPC==5)` | Send random dialog | `smTRANSCODE_WHISPERMESSAGE` (`0x48471005`) with `dwObjectSerial`; random line from `lpNpcMessage[]` if `NpcMsgCount>1` |
| 3 | `SellAttackItemCount || SellDefenceItemCount || SellEtcItemCount` | Open shop | `SendShopItemList(lpsmSock, lpChar)` → `smTRANSCODE_SHOP_ITEMLIST` (`0x48470054`) |
| 4 | `SkillMaster` | Open skill master | `SendSkillMenu(lpsmSock, lpChar, SkillChangeJob)` → `smTRANSCODE_SKILL_MENU` (`0x48470045`); admin override: always passes `2` |
| 5 | `WareHouseMaster` | Open warehouse | `SendOpenWareHouse(lpsmSock)` → `smTRANSCODE_OPEN_WAREHOUSE` (`0x48470048`) |
| 6 | `ItemMix` | Open item mix or alchemy | `SendOpenMixItem(lpsmSock, ItemMix)` → `smTRANSCODE_OPEN_MIXITEM` (`0x48470049`) with `WParam=ItemMix` (1=craft, 200=alchemy) |
| 7 | `Smelting` | Open smelting | `SendOpenSmelting(lpsmSock)` → `smTRANSCODE_OPEN_SMELTING` (`0x50325000`) |
| 8 | `Manufacture` | Open crafting | `SendOpenManufacture(lpsmSock)` → `smTRANSCODE_OPEN_MANUFACTURE` (`0x50326000`) |
| 9 | `CollectMoney` | Open donation box | `SendOpenCollectMoney(lpsmSock)` |
| 10 | `EventGift` | Open prize lottery | `SendOpenEventGift(lpsmSock)` → `smTRANSCODE_OPEN_EVENTGIFT` (`0x4847004F`) |
| 11 | `GiftExpress` | Item delivery | Sends `smTRANSCODE_ITEM_EXPRESS` (`0x48478A80`) |
| 12 | `WingQuestNpc` | Wing/quest event | Sends `smTRANSCODE_WING_NPC` (`0x4847005D`) with `WParam=WingQuestNpc`, `LParam=0` |
| 13 | `TelePortNpc` | Teleport | Sends `smTRANSCODE_WING_NPC` with `WParam=(TelePortNpc==3 ? -1 : 0)`, `LParam=TelePortNpc` |
| 14 | `StarPointNpc && player.Level >= StarPointNpc` | Star point shop | Sends `smTRANSCODE_OPEN_STARPOINT` (`0x48478A10`) |
| 15 | `GiveMoneyNpc` | Money donation | Sends `smTRANSCODE_OPEN_GIVEMONEY` (`0x48478A14`) |
| 16a | `EventNPC == 5` | SOD ticket booth | Sends `smTRANSCODE_OPEN_COLLECT` (`0x4847004A`) with `WParam=5` |
| 16b | `EventNPC != 0 && EventNPC != 5` | Other event NPC | `SendOpenEvent(lpChar, lpPlayInfo, EventNPC)` |
| 16c | `EventNPC != 0` (any) | Attack animation | `lpChar->SetMotionFromCode(CHRMOTION_STATE_ATTACK)` if `MotionInfo->State < 0x100` |
| 17 | `ItemAging` | Item aging/enchant | `SendOpenAgingItem(lpsmSock)` → `smTRANSCODE_OPEN_AGING` (`0x4847004D`) |
| 18 | `ClanNPC` | Clan menu | `SendOpenClanMenu(lpsmSock)` → `smTRANSCODE_OPEN_CLANMENU` (`0x48478A00`) |
| 19 | `BlessCastleNPC` | Bless Castle management | `rsSendBlessCastInfo(lpPlayInfo, BlessCastleNPC)` |
| 20 | `PollingNpc` | Survey | Sends `smTRANSCODE_PUBLIC_POLLING` (`0x50320A70`) with `WParam=PollingNpc` |
| 21 | `szMediaPlayNPC_Title && szMediaPlayNPC_Path` | Video stream NPC | Sends `smTRANSCODE_MEDIA_NPC` (`0x4847005F`): `szMessage` = path + `\0` + title |
| 22 | `MixtureReset` | Mixture reset | `SendOpenMixtureItemReset(lpsmSock)` → `smTRANSCODE_OPEN_MIXTURE_RESET` (`0x484700A6`) |

Multiple services can fire on a single click; they are not mutually exclusive. The only early-exit is step 1 (`rsProcessQuest` returns `TRUE`).

---

## Client-Side Receive: NPC Service Responses

### `smTRANSCODE_WHISPERMESSAGE` (`0x48471005`) — `netplay.cpp:2215`

Received after clicking an NPC with dialog. The handler:
1. Calls `FindAutoPlayer(dwObjectSerial)` to get the client `smCHAR*` for the NPC.
2. Copies the message into `lpChar->szChatMessage` and sets `dwChatMessageTimer = dwPlayTime + 5000` (5-second display).
3. If `lpChar->smCharInfo.State == smCHAR_STATE_NPC` (line 2242): copies message to `chrEachPlayer.szChatMessage` and triggers talk sound via `FindTalkSound()`/`StopTalkSound()`.

The "NPC dialog bubble" appears above the NPC's head for 5 seconds.

### `smTRANSCODE_WING_NPC` (`0x4847005D`) — `netplay.cpp:3864`

This single packet handles both teleport and wing/quest event NPCs, distinguished by `LParam` (teleport destination) and `WParam` (quest/event type):

**Teleport dispatch** (if `LParam != 0`):
```cpp
switch( lpTransCommand->LParam ) {
    case 1: sinShowTeleportMap();          // standard teleport UI
    case 2: haShowCastleTeleportMap();     // Bless Island routes
    case 3: TeleportDungeon();             // Endless Tower 1F (WarpField2(40))
}
```

**Wing quest / event dispatch** (on `WParam`):
```cpp
switch( lpTransCommand->WParam ) {
    case 0:
    case 1: cInvenTory.sinWingQuestNpc();          // wing item quest
    case 2: cInvenTory.SendPuzzleNpc();            // puzzle event
    case 3: cInvenTory.CheckEventItem();           // Bloody Battle
    case 4: cInvenTory.CheckFoxEventItem();        // Fox event
    case 5: cInvenTory.CheckCristalEventItem();    // Crystal event
    case 8: cInvenTory.CheckWatermelonEventItem(); // watermelon event
    case 9: cInvenTory.CheckValentineEventItem();  // Valentine
    case 10: cInvenTory.CheckPristonAlphabetEventItem(); // alphabet event
    case 11: cInvenTory.CheckCandydaysEventItem(); // candy days
    case 12: cInvenTory.CheckMagicalGreenEventItem();
    case 13: cInvenTory.CheckTearOfKaraEventItem();
    case 14..16: investigator event variants
}
```

Note: `TelePortNpc == 3` sends `WParam = -1` to suppress quest events when teleport occurs (the `WParam` switch has no `case -1:` so it falls through harmlessly).

### `smTRANSCODE_OPEN_WAREHOUSE` (`0x48470048`) — `netplay.cpp:3165`

Checks weight (`Weight[0] > Weight[1]` → show "overweight" error). If OK, forwards the packet to `smWsockDataServer` to request warehouse data.

### `smTRANSCODE_OPEN_MIXITEM` (`0x48470049`) — `netplay.cpp:3179`

`WParam == 200`: alchemy mode — sets `cCraftItem.ForceFlag = 1` and opens `SIN_CRAFTITEM` UI.
Otherwise: craft/mix mode — opens `SIN_CRAFTITEM` UI normally.

### `smTRANSCODE_SKILL_MENU` (`0x48470045`) — `netplay.cpp:2685`

Only allows skill master to open if the player is in the correct field (field code 3 = Ricarden for Tempskron `JOB_CODE < 5`; field code 21 = Phillay for Morayion `JOB_CODE >= 5`). Calls `sinSkillMaster(WParam)`.

Quest delay guard: if `dwQuestDelayTime > dwPlayTime` (5-second cooldown from previous quest event), `WParam` is forced to `0` before `sinSkillMaster()` is called (`netplay.cpp:2691`). This prevents opening job-change sub-menus during the cooldown window while still opening the skill master UI in its default (non-job-change) mode. `dwQuestDelayTime` is reset to `dwPlayTime + 5000` after each skill master call (`netplay.cpp:2707`).

### `smTRANSCODE_SHOP_ITEMLIST` (`0x48470054`) — `netplay.cpp:2661`

Calls `sinRecvMessage(IPData[1], pData->Buff)` to populate the shop UI with the item list. Also calls `Send_GetBlessCastleTax()` for tax rate display.

---

## Client: How It Knows Which Window to Open

There is **no dedicated "open NPC window" mechanism** on the client. Instead:

1. The server sends multiple packets, one per service available from the NPC.
2. Each packet has a dedicated handler in `netplay.cpp` that opens the appropriate UI component.
3. Example: clicking Berkan (Tempskron skill master) causes the server to send both `smTRANSCODE_WHISPERMESSAGE` (dialog) and `smTRANSCODE_SKILL_MENU` (skill window). The client handles each independently.
4. The `wPlayClass[0]` value is used CLIENT-SIDE ONLY for quest function dispatch. The server never reads it; the server relies entirely on `smMonsterInfo` flags set from the `.npc` file.

The client receives the NPC's `smCHAR_INFO` (including `wPlayClass[0]`) when the area server sends a `smTRANSCODE_PLAYERINFO` / `PLAYDATAGROUP` packet. The client stores the `smCHAR` in `chrOtherPlayer[]` (for remote players) or the `chrAutoPlayer[]` segment tracked by `FindAutoPlayer()`. When the player clicks, `lpCharMsTrace` is the target `smCHAR*` and `wPlayClass[0]` is read from it directly.

---

## NPC Transmission to Client: Area Server Broadcast

NPCs are broadcast to nearby players like any other world entity via `smTRANSCODE_PLAYERINFO` packets. The area server finds players in range and sends each one the NPC's `smTRNAS_PLAYERINFO` with `State = 0` (`smCHAR_STATE_NPC`); `rsSendCharInfo()` (`src/Server/OnSever.cpp:8183–8213`) copies the live `lpChar->smCharInfo`, clears `lpMonInfo`, and sends `pX/pY/pZ` (non-admin receivers get placeholder `Attack_Damage` values). The client's `SetTransPlayerInfo()` handler (`src/network/protocol/ActorInfoMessages.cpp:289–317`) populates the local `smCHAR` instance:

```cpp
int smCHAR::SetTransPlayerInfo( smTRNAS_PLAYERINFO *lpTransPlayerInfo ) {
    memcpy( &smCharInfo, &lpTransPlayerInfo->smCharInfo, sizeof(smCHAR_INFO) );
    ResetAttackTrans();
    if ( !PatLoading )
        AddLoaderPattern( (smCHAR*)&Head, smCharInfo.szModelName, smCharInfo.szModelName2 );
    pX = lpTransPlayerInfo->x; pY = lpTransPlayerInfo->y; pZ = lpTransPlayerInfo->z;
    FormSetPlayerInfo();
    ...
}
```

For an NPC `szModelName2` is already empty (see [section 5](#5-smchar_infoszmodelname-and-szmodelname2)), so only the body model named by `szModelName` is loaded. The loader is synchronous. If the body model cannot be loaded, the client logs `[ERROR] Character model load failed: …` to `DemoViewer.log` and sets `DisconnectFlag` (`src/game/actors/ActorLoading.cpp:194–199`). The received `y` is used as-is; `FormSetPlayerInfo()` probes the floor only to choose `OnStageField` (`ActorInfoMessages.cpp:79–89`).

The client does NOT call `smCharDecode()` on the `.npc` file and never opens `GameServer\npc\`. The client has no knowledge of the NPC's services at model-load time — it learns them only when the server sends service-specific packets in response to a click.

The only client-side `smCharDecode()` call for an `.npc` is the debug admin preview `SetNextNpcPattern()` (`src/app/playmain.cpp:1293–1322`), which passes `lpMonInfo = 0` so no service flags are loaded. Its file list is populated only in `_W_SERVER` builds (`playmain.cpp:1586–1589`); see [Admin NPC placement](#admin-npc-placement).

---

## Monster vs NPC: Key Distinctions

| Aspect | Monster | NPC |
|---|---|---|
| `smCharInfo.State` | `smCHAR_STATE_ENEMY = 1` | `smCHAR_STATE_NPC = 0` |
| `ActionPattern` | `5` (server monster AI) | `12` (idle/wander) |
| `smMonsterInfo` | combat stats (and `smCharInfo.MonsterDefinition` names the definition) | service flags (`MonsterDefinition` 0) |
| `.npc` vs `.inf` file | `bin/Server/GameServer/monster/*.inf` | `bin/Server/GameServer/NPC/*.npc` |
| Click behavior | Damage dealt, can die | Service opened, invulnerable |
| `wPlayClass[0]` | `MONSTER_CLASS_BOSS=1` or `0` | 0 or 1001–1022 (quest codes) |
| Loaded by | `InitMonster()` via `FindFirstFile("*.inf")` | `STG_AREA::OpenNpc()` via `.spc` entries |
| Death handling | Full drop/exp logic | Not applicable (NPCs have no combat stats) |

Note: Some `.npc` files define "NPC monsters" (e.g., `bronzWolverin.npc`, `goldenWolverin.npc`, `fury.npc`) with `*속성 NPC` (State=0) but also event codes and model references used for event battles. The Wolverin files are placed through ordinary `.spc` records: Ricarten's `village-2.ase.spc` slots 9–11 reference `goldenWolverin.npc`, `bronzWolverin.npc` and `sillverWolverin.npc`.

---

## `smCHAR_INFO.wPlayClass` Field Layout

`src/network/protocol/smPacket.h:729`:
```cpp
WORD  wPlayClass[2];   // 계급 (몬스터의 보스설정)
```

| Index | Set by | Meaning |
|---|---|---|
| `[0]` | `*계급 N` in `.npc` → `fileread.cpp:4648–4651` (current tree: `src/app/config/fileread.cpp:4699–4703`); `*두목` → 1 (4693–4697) | NPC quest/service dispatch code (0 = none; 1 = boss; 1001–1022 = quest NPC codes). Also used for monster boss class (`MONSTER_CLASS_BOSS=1`). Not reset by `smCharDecode`; without either key the `.spc` record's value remains. |
| `[1]` | `*모델크기 F` in `.npc` → `fileread.cpp:4655–4659` (current tree: `src/app/config/fileread.cpp:4706–4711`) | Model scale as `(short)(atof * fONE)`. `fONE = 256`. Value `0` = no scale. Value `256` (1.0×) is remapped to `0`. Reset to 0 at the start of every `smCharDecode` (line 4357). F must stay below 128. Consumers: pose root scale (`src/game/actors/ActorAnimation.cpp:136`), renderer presentation scale (`src/presentation/actors/ActorRender.cpp:485–487`, `541–544`) and click-rectangle height (`ActorRender.cpp:557–560`); click width, `PatWidth`/`PatHeight` and movement collision use unscaled bounds. The target-portrait and talk-portrait draws temporarily zero it (`src/app/playmain.cpp:4513–4518`, `4535–4540`; `ActorRender.cpp:186–192`), so portraits show the model at its unscaled size. Some monster code rewrites it at runtime (`src/game/actors/character.cpp:3243–3257`). |

---

## Packet Code Quick Reference for NPC Operations

All codes are `DWORD` constants from `src/network/protocol/smPacket.h`:

| Packet Code | Value | Direction | Purpose |
|---|---|---|---|
| `smTRANSCODE_ATTACK_DAMAGE` | `0x50322000` | C→S | NPC click (encoded attack with quest state in AttackState) |
| `smTRANSCODE_WHISPERMESSAGE` | `0x48471005` | S→C | NPC dialog text |
| `smTRANSCODE_SHOP_ITEMLIST` | `0x48470054` | S→C | Shop inventory to display |
| `smTRANSCODE_SKILL_MENU` | `0x48470045` | S→C | Open skill master UI |
| `smTRANSCODE_OPEN_WAREHOUSE` | `0x48470048` | S→C | Open warehouse UI |
| `smTRANSCODE_OPEN_MIXITEM` | `0x48470049` | S→C | Open mix/alchemy UI (`WParam=1` or `200`) |
| `smTRANSCODE_OPEN_AGING` | `0x4847004D` | S→C | Open aging/enchant UI |
| `smTRANSCODE_OPEN_SMELTING` | `0x50325000` | S→C | Open smelting UI |
| `smTRANSCODE_OPEN_MANUFACTURE` | `0x50326000` | S→C | Open crafting UI |
| `smTRANSCODE_WING_NPC` | `0x4847005D` | S→C | Teleport or wing quest/event (`LParam`=dest, `WParam`=event code) |
| `smTRANSCODE_OPEN_STARPOINT` | `0x48478A10` | S→C | Open star-point shop |
| `smTRANSCODE_OPEN_GIVEMONEY` | `0x48478A14` | S→C | Open money donation UI |
| `smTRANSCODE_OPEN_COLLECT` | `0x4847004A` | S→C | Open SOD/collection UI (`WParam=5` for SOD) |
| `smTRANSCODE_OPEN_EVENTGIFT` | `0x4847004F` | S→C | Open prize lottery |
| `smTRANSCODE_ITEM_EXPRESS` | `0x48478A80` | S→C | Item delivery notification |
| `smTRANSCODE_OPEN_CLANMENU` | `0x48478A00` | S→C | Open clan menu |
| `smTRANSCODE_PUBLIC_POLLING` | `0x50320A70` | S→C | Open survey/poll UI |
| `smTRANSCODE_MEDIA_NPC` | `0x4847005F` | S→C | Play media stream (title+path) |
| `smTRANSCODE_OPEN_MIXTURE_RESET` | `0x484700A6` | S→C | Open mixture reset UI |
| `smTRANSCODE_PLAYERINFO` | `0x48470020` | S→C | Full NPC character info (initial spawn/enter range) |
| `smTRANSCODE_ADD_NPC` | `0x48470070` | C→S/S→client | Admin: add NPC at position |
| `smTRANSCODE_DEL_NPC` | `0x48470071` | C→S | Admin: remove NPC at position |
| `smTRANSCODE_QUEST_COMMAND` | `0x50320220` | C→S | Quest step command (sinQuest/HaQuest) |
| `smTRANSCODE_QUEST_MESSAGE` | `0x50320D00` | S→C | Quest result/reward signal |

---

## Complete Interaction Packet Flow Example

**Scenario: Player clicks the Phillay skill master (Reymon, `phillay-master.npc`, `*계급 1004`).**

```
CLIENT                                         SERVER
──────                                         ──────
Player left-clicks Reymon (smCHAR State=0)

playmain.cpp ~2438:
  State == smCHAR_STATE_NPC → enter NPC path

playmain.cpp ~2454:
  dwClassDelayTime < dwPlayTime → cooldown OK

playmain.cpp 2470:
  wPlayClass[0] == 1004:
    JOB_CODE > 4 (Morayion player) → sinCheckLevelQuest55_2()
    (if Tempskron player JOB_CODE<=4: nothing happens)

playmain.cpp 2500:
  HaCheckQuestNpc(1004) → no case, returns silently

playmain.cpp 2502:
  dwClassDelayTime = dwPlayTime + 5000

Damage.cpp 263-268:
  smCHAR_STATE_NPC case:
    AttackState = Resistance (= attack_RegState = quest_code<<16 | param)
    MouseItem.Flag check
  Packs TRANS_ATTACKDATA2 with:
    code = smTRANSCODE_ATTACK_DAMAGE (0x50322000)
    dwTarObjectSerial = Reymon.dwObjectSerial
    AttackState = quest code (if any active 2nd-job quest)
    Power[0..1] = player's weapon damage (irrelevant for NPC)

→ SEND smTRANSCODE_ATTACK_DAMAGE to GetServerSock(Reymon.ServerCode)

                                               rsRecvAttackData_Old():
                                               lpChar = srFindCharFromSerial(serial)
                                               lpChar->smCharInfo.State == 0 → NPC path

                                               Rate limit: |dwLastAttackTime - now| > 1500?
                                                 YES → proceed
                                                 NO  → silently return

                                               QuestCode check: smMonsterInfo.QuestCode==0 → skip

                                               NpcMsgCount > 0:
                                               → SEND smTRANSCODE_WHISPERMESSAGE
                                                 (random dialog from lpNpcMessage[])

                                               SellAttackItemCount == 0 → skip shop

                                               SkillMaster == TRUE:
                                               → SendSkillMenu(sock, lpChar, SkillChangeJob=3)
                                               → SEND smTRANSCODE_SKILL_MENU
                                                 WParam = 3 (Morayion group)

smTRANSCODE_WHISPERMESSAGE received:
  FindAutoPlayer(serial) = Reymon smCHAR*
  lpChar->szChatMessage = dialog text
  dwChatMessageTimer = now + 5000
  chrEachPlayer.szChatMessage = text
  (dialog bubble appears above Reymon for 5s)

smTRANSCODE_SKILL_MENU received (netplay.cpp:2685):
  StageField[OnStageField]->FieldCode == 21 (Phillay)?
  JOB_CODE >= 5 (Morayion)?
  → sinSkillMaster(WParam=3) → opens skill master window
```

---

## Gotchas and Non-obvious Behavior

1. **NPC click is an attack packet.** The server's `rsRecvAttackData_Old()` handles both monster damage AND NPC service opens. The branch is `if (lpChar->smCharInfo.State)` at `Svr_Damge.cpp:223`. State 0 = NPC, State 1 = monster. Attack count anti-hack only increments for non-NPC targets (line 128–130).

2. **Two separate cooldowns exist.** The CLIENT enforces a 5-second cooldown via `dwClassDelayTime` at `playmain.cpp:2454`. The SERVER enforces a 1.5-second cooldown via `abs(dwLastAttackTime - dwTime) > 1500` at `Svr_Damge.cpp:474`. Both must pass independently. Rapid double-clicks are silently ignored by the server even if the client sends the packet.

3. **The `wPlayClass[0]` dispatch fires BEFORE the attack packet is sent.** The client's quest callbacks (`sinCheckLevelQuest30()` etc.) run at `playmain.cpp:2459–2496`, then `HaCheckQuestNpc()` at line 2500, then the attack packet is sent at line 2510. Quest UI popups may appear before the server responds.

4. **`HaCheckQuestNpc()` is always called for non-zero codes.** For codes 1001–1013, `HaCheckQuestNpc()` is called but has no matching `case`, so it exits silently. For codes 1014–1022, it performs the actual HaQuest dispatch. This double-dispatch is by design.

5. **`wPlayClass[0]` values below 1000 are monster class codes.** Setting `*계급 1` makes the entity a `MONSTER_CLASS_BOSS` (the `*두목` keyword), NOT a quest NPC. Setting `*계급 200` = `MONSTER_CLASS_HAMMER` etc. Avoid values 1–999 in `.npc` files.

6. **NPC service flags are server-side only.** The client does not parse `.npc` files at runtime (the only client-side `.npc` decode is the debug admin preview with `lpMonInfo=NULL`, whose file list is populated only in `_W_SERVER` builds). The client opens service windows only when the server explicitly sends the corresponding packet. If you add a new `.npc` with a service flag but forget to call the corresponding `Send*()` function server-side, the client will never open that window.

7. **Multiple services fire simultaneously.** A single NPC click can result in the server sending 5+ packets (dialog + shop + skill menu + warehouse etc.). All conditions are checked sequentially; there is no early-exit except for `rsProcessQuest()` returning `TRUE` at step 1.

8. **`MouseItem.Flag` prevents NPC clicks.** If the player is holding an item on their cursor (`MouseItem.Flag == TRUE`), `dm_SendTransDamage()` returns `FALSE` for NPC targets at `Damage.cpp:265`. The click is silently ignored.

9. **`szModelName2` dual use.** The `smCHAR_INFO.szModelName2[60]` field normally holds the secondary (head) model file. For NPCs, the `.spc` record stores the `.npc` file path there; `OpenNpc()` copies the record and passes that field to `smCharDecode()`, which populates `szModelName` (the correct model) from `*모양파일`. `smCharDecode()` also clears `szModelName2[0]` before parsing (`src/app/config/fileread.cpp:4356`), and the loader keeps it empty because no head model is loaded (`src/game/actors/ActorLoading.cpp:190`). When the NPC's `smCHAR_INFO` is sent to clients as part of `smTRANSCODE_PLAYERINFO` (`rsSendCharInfo`, `src/Server/OnSever.cpp:8183–8213`), `szModelName2` is therefore empty. The client's `SetTransPlayerInfo()` passes that empty string to `AddLoaderPattern()`, so no secondary model is requested and the `.npc` path never reaches clients.

10. **`FIX_CHAR_MAX = 100` per area.** Each `STG_AREA` has `TransCharFixed[100]`. A single map/field cannot have more than 100 NPC placements from its `.spc` file. This is separate from `AUTOPLAYER_MAX = 2048` (the total server-wide slot pool for all live NPCs + monsters + summons).

11. **The `*두목` keyword (not `*보스`).** The boss-class keyword parsed in `fileread.cpp` is `*두목` (line 4642; current tree `src/app/config/fileread.cpp:4693`), not `*보스`. `*보스` does not appear as an NPC script keyword. This is counterintuitive given the Korean word `보스` means "boss."

12. **Shop codes and definitions are separate arrays.** The parser stores codes in `SellAttackItemCode[32]` and its siblings; `srLinkNpcItem()` stores their `DefaultItems[]` entries in `SellAttackItem[32]` and its siblings. One `void*[]` used to hold the codes cast to pointers and then the definitions over them.

13. **`TelePortNpc == 3` sends `WParam = -1`.** The server comment at `Svr_Damge.cpp:589` explains this suppresses the normal "message window" in favor of a Lost Tower-specific path. On the client, `WParam = -1` falls through the `WParam` switch in `netplay.cpp:3883` (no matching case), so no wing-quest function fires. Only the `LParam = 3` teleport dispatch (`TeleportDungeon()`) runs.

---

## Cross-References

- [../data/npc-script-format.md](../data/npc-script-format.md) — Complete `.npc` file format, all parser keys (`*속성`, `*계급`, `*모양파일`, shop directives etc.), `smCHAR_MONSTER_INFO` field-by-field reference, `.zhoon` sidecar locale system, and annotated NPC examples.
- [../gameplay/quests-and-npc.md](../gameplay/quests-and-npc.md) — The sinQuest and HaQuest state machines, `HaCheckQuestNpc()` full switch body, `rsProcessQuest()`, `rsGetQuestCommand()`, quest packet flow, item reward tables.
- [../gameplay/character-system.md](../gameplay/character-system.md) — `smCHAR` class full field reference, `smCHAR_INFO` wire-format layout, `ActionPattern` table, `smCHAR_MONSTER_INFO` full field list, `smPLAYBUFF`, `rsPLAYINFO`.
- [../gameplay/monsters-ai.md](../gameplay/monsters-ai.md) — The same `smCharDecode()` parser handles `.inf` monster files; monster-specific keys (`*공격력`, `*이동력`, `*낙하물`, etc.) are documented there.
- [../gameplay/maps-fields.md](../gameplay/maps-fields.md) — `.spc` NPC placement files, `.spm` monster spawn files, `.spp` spawn points; `STG_AREA::LoadStage()` field loading sequence.
- [../gameplay/trade-and-warehouse.md](../gameplay/trade-and-warehouse.md) — Warehouse NPC (`*아이템보관`) and shop NPC (`*무기판매` etc.) interaction details.
- [../gameplay/skills.md](../gameplay/skills.md) — Skill master NPC (`*스킬수련`, `*직업전환`) and its connection to `sinSkillMaster()` / `SendSkillMenu()`.
- [../data/spawn-and-drop-formats.md](../data/spawn-and-drop-formats.md) — Byte-level `.spc` record layout and `FixedNpcFile` conversion rules.
- [../data/character-model-files.md](../data/character-model-files.md) and [../data/inx-and-model-index-format.md](../data/inx-and-model-index-format.md) — Model `.ini` grammar, `.inx` cache layout, keyword obfuscation and the character model load chain.
- [../engine/smd-smb-v2-format.md](../engine/smd-smb-v2-format.md) — SMD v2 format and the `smLib3d::Load` import/publication rules used when a `.glb` is converted.
