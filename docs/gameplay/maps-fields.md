# Maps, Fields & Spawning

## Purpose

This document covers the entire world-map system in PTClassic: how individual `sFIELD` descriptors
define every named zone (field), how the client loads and transitions between `.ase` stage meshes,
the gate/warp-gate/start-point coordinate structures, server-side field instances (`STG_AREA`), and
the three data-file formats that drive monster spawning per stage — `.spm` (monster spawn table),
`.spp` (start-point binary), and `.spc` (fixed NPC/character binary). The event-spawn subsystem
(`rsEVENT_SPAWN`) for field 42 (Bellatra) and the SoD `sHCoreEvent*` second event system are also
documented.

Everything here is client+server shared, with server-only logic gated on `#ifdef _W_SERVER` or
runtime `if (ServerMode)`.

---

## Key Files

| Path | Role |
|------|------|
| `src/game/world/field.h` | Declares `sFIELD`, `sFGATE`, `sWARPGATE`, `sAMBIENT_POS`, all field-state constants (`FIELD_STATE_*`), and all free functions (`InitField`, `WarpField`, `WarpNextField`, etc.). |
| `src/game/world/field.cpp` | Implements `sFIELD` methods and the free warp functions; contains `InitField()` which hard-codes every field entry (0–44 + custom). The authoritative map of field index to zone name. |
| `src/app/playmain.cpp` | Client-side stage loading: `LoadStageFromField()`, `LoadStageFromField2()` (dead/unused), `LoadStage()`. Maintains the two-slot active stage array `smGameStage[2]`. |
| `src/app/playmain.h` | Declares `LoadStageFromField`, `LoadStageFromField2`, `StageField[2]`, `smGameStage[2]`. |
| `src/server/onserver.h` | Declares `class STG_AREA`, `STG_START_POINT`, `STG_ITEMS`, `STG_CHAR_INFO`, `STAGE_AREA_MAX=64`, `extern STG_AREA *StageArea`. Also declares `struct _sHCORE_MONSTER` and `struct sHCORE_MONSTER` (lines 339–358). |
| `src/server/OnSever.cpp` | Implements all `STG_AREA` methods: `LoadStage`, `LoadStartPoint`, `LoadCharInfoFixed`, `OpenNpc`, `OpenMonster`, `Main`, `AddItem`, `SetStartPosChar`, etc. Also defines `SetFieldInfoPath` (line 1894) and the global `szFieldInfoPath = "GameServer\\Field\\"` (line 774). SoD event tables `sHCoreEvent1/2/3[]` at lines 4202–4237. |
| `src/app/config/fileread.h` | Declares `DecodeOpenMonster`, `struct rsSTG_MONSTER`, `struct sBOSS_MONSTER`, `struct rsSTG_MONSTER_LIST`, `rsSTG_MONSTER_MAX=50`, `rsBOSS_MONSTER_MAX=16`. |
| `src/app/config/fileread.cpp` | Implements `DecodeOpenMonster` (line 5382): parses `.spm` text files. |
| `src/server/svrEventSpawn.h` | Declares `class rsEVENT_SPAWN`, `rsEVENT_SPAWN rsEventSpawn[STAGE_AREA_MAX]`, event flag constant `rsEVENT_CODE_SPAWN_FLAG=0x200`. |
| `src/server/svrEventSpawn.cpp` | Implements the event-spawn system for field 42; `#include "Set_EventSpawn.h"` pulls in locale-specific monster names. |
| `src/server/Set_EventSpawn.h` | Dispatcher to locale headers; for English builds, includes `Language/English/E_Set_EventSpawn.h`. |
| `src/Language/English/E_Set_EventSpawn.h` | English event spawn config: `EventSpawn_42_Posi`, `sHCore_EventSpawn42`, `sHCore_EventSpawn42_Boss[]`. |
| `src/network/protocol/smPacket.h` | Defines `smTRNAS_PLAYERINFO` (line 1863): the NPC placement record stored in `.spc` binary files. |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Fixed-point constants: `fONE=256`, `FLOATNS=8`, `SizeMAPCELL=64`. |
| `bin/Server/GameServer/Field/*.spm` | Monster spawn table (text, EUC-KR). One per field `.ase` file. |
| `bin/Server/GameServer/Field/*.spp` | Start-point binary. Raw array of `STG_START_POINT[STG_START_POINT_MAX]`. |
| `bin/Server/GameServer/Field/*.spc` | Fixed-character binary (NPCs). Raw array of `smTRNAS_PLAYERINFO[FIX_CHAR_MAX]`. |

---

## Fixed-Point Coordinate Convention

All world-space coordinates are stored as scaled integers: **1 world unit = `fONE` = 256** (= `1 << FLOATNS`).
Shifting right by `FLOATNS` (8 bits) converts to tile units. The cell (map tile) size on disk is 64
units (`SizeMAPCELL=64`). So `64 * fONE = 16384` raw units per map cell.

Source: `smType.h` (removed; now `src/core/GameUnits.h`).

When reading `field.cpp` coordinates like `sField[0].SetCenterPos(-16419, -7054)`, those are in
**non-scaled tile units**; internal storage converts with `*fONE` when needed. Warp gate and
ambient positions use the `<<FLOATNS` shift when stored:

```cpp
// src/game/world/field.cpp:161
WarpGate[n].x = x << FLOATNS;
// src/game/world/field.cpp:398
AmbientPos[n].x = x * fONE;   // same as x << FLOATNS
```

`StartPoint[]` tile coords in `sFIELD` are stored un-shifted (raw tile units); they are scaled
on retrieval in `GetStartPoint` (line 370) via `<< FLOATNS`.

**Gotcha**: The commented-out block in `smType.h` shows an old value `FLOATNS=9` / `fONE=512`.
Current active value is `FLOATNS=8` / `fONE=256`. All coordinate math uses the current definition.

---

## The `sFIELD` Class

**Declared** `src/game/world/field.h:117`. **Implemented** `src/game/world/field.cpp:48–422`.

Global array: `sFIELD sField[FIELD_MAX]` (`FIELD_MAX=256`), initialized to zero then populated by
`InitField()`. `extern sFIELD sField[FIELD_MAX]` declared at `src/game/world/field.h:212`.

### Fields

| Field | Type | Meaning |
|-------|------|---------|
| `head` | `DWORD` | First member; `(sFIELD *)&head == this`. Used as a `this`-pointer trick in `AddGate`. |
| `szName[64]` | `char[]` | Full path to the `.ase` stage file, e.g. `"field\forest\fore-3.ase"`. Built by `SetName()` prefixing `szFieldDirectory`. |
| `szNameMap[64]` | `char[]` | Path to minimap TGA image (`"field\map\<name>.tga"`). |
| `szNameTitle[64]` | `char[]` | Path to title overlay TGA (`"field\title\<name>t.tga"`). |
| `State` | `int` | Field biome/type (`FIELD_STATE_*` constants). |
| `BackImageCode[3]` | `int[3]` | Sky background codes for day (index 0), glow/dusk (index 1), night (index 2). Uses `FIELD_BACKIMAGE_*` constants. |
| `BackMusicCode` | `int` | BGM track code. |
| `FieldEvent` | `int` | Bitmask for special field events. `FIELD_EVENT_NIGHTMARE=0x01` prevents monster spawn except at night (`FieldNightDay != 0`). |
| `FieldCode` | `int` | Numeric field index (equals array position, set in `InitField` loop). |
| `ServerCode` | `int` | Which server handles this field: `PLAY_SERVER_CODE_MAIN`, `PLAY_SERVER_CODE_EXTEND`, or `PLAY_SERVER_CODE_USER`. |
| `LimitLevel` | `int` | Minimum player level to enter; checked via `FieldLimitLevel_Table[]`. |
| `FieldSight` | `int` | Non-zero enables limited sight/fog (used by ice fields). |
| `cX, cZ` | `int` | Center position in tile units (non-scaled), set by `SetCenterPos(x,z)`. |
| `GateCount` | `int` | Number of automatic walk-through gates. |
| `FieldGate[FILED_GATE_MAX]` | `sFGATE[]` | Gate positions and target field pointers. `FILED_GATE_MAX=12`. |
| `WarpGateCount` | `int` | Number of portal-style warp gates. |
| `WarpGateActiveNum` | `int` | Index of the most recently added warp gate (used during `InitField` construction by `AddWarpOutGate`). |
| `WarpGate[FILED_GATE_MAX]` | `sWARPGATE[]` | Portal gate definitions. |
| `PosWarpOut` | `POINT3D` | Default exit position when entering this field via a warp gate that targets `this`. Set by `AddWarpOutGate(this, ...)`. |
| `AmbientPos[FIELD_AMBENT_MAX]` | `sAMBIENT_POS[]` | Ambient sound source positions. `FIELD_AMBENT_MAX=80` (confirmed: `#define FIELD_AMBENT_MAX 80` at `src/game/world/field.h:3`; array declaration `sAMBIENT_POS AmbientPos[FIELD_AMBENT_MAX]` at `src/game/world/field.h:136`). |
| `AmbentCount` | `int` | Number of ambient positions loaded. |
| `lpStageObjectName[FIELD_STAGE_OBJ_MAX]` | `char*[]` | Animated sub-object names (raw pointers to string literals). `FIELD_STAGE_OBJ_MAX=50`. |
| `StgObjBip[FIELD_STAGE_OBJ_MAX]` | `DWORD[]` | Non-zero = use BIP animation for that object slot. |
| `StgObjCount` | `int` | Count of stage sub-objects registered. |
| `StartPoint[FIELD_START_POINT_MAX]` | `POINT[]` | Player safe start/respawn positions (tile units). `FIELD_START_POINT_MAX=8`. Note: `POINT.y` holds the Z coordinate (Korean naming convention). |
| `StartPointCnt` | `int` | Number of start points registered. |
| `ActionCamera` | `ACTION_FIELD_CAMERA` | Camera constraints for action-mode fields. |

### Key Methods

| Signature | Behavior |
|-----------|----------|
| `SetName(char *lpName, char *lpNameMap=0)` | Prefixes `szFieldDirectory` to build `szName`; builds map/title paths. `src/game/world/field.cpp:48`. |
| `SetCenterPos(int x, int z)` | Stores tile-unit center. `src/game/world/field.cpp:68`. |
| `AddStageObject(char *name, int BipAnimation=0)` | Appends an animated sub-mesh filename pointer. `src/game/world/field.cpp:76`. |
| `GetStageObjectName(int num, char *buf)` | Returns prefixed path in `buf`, returns `StgObjBip[num]`. `src/game/world/field.cpp:89`. |
| `AddGate(sFIELD *target, int x, int z, int y)` | Adds a walk-through gate. Also calls `target->AddGate2((sFIELD*)&head, x, z, y)` to register the reverse. `src/game/world/field.cpp:102`. The `(sFIELD*)&head` idiom is equivalent to `this` because `head` is the first struct member. |
| `AddGate2(sFIELD *source, int x, int z, int y)` | Adds a one-directional gate (reverse path). Does NOT recurse. `src/game/world/field.cpp:119`. |
| `AddWarpGate(int x, int z, int y, int size, int height)` | Adds a portal gate; stores coords pre-shifted by `FLOATNS`. Note: signature in `field.h:163` shows `(x, y, z, size, height)` but actual code at `field.cpp:154` uses them as `(x, z, y, size, height)`. `src/game/world/field.cpp:154`. |
| `AddWarpOutGate(sFIELD *target, int x, int z, int y)` | Adds an exit destination to the most recently created warp gate (`WarpGateActiveNum`). If `target==this`, also sets `PosWarpOut`. `src/game/world/field.cpp:175`. |
| `CheckWarpGate(int x, int y, int z)` | Client-only. Checks each frame if the player is inside any warp gate cylinder. Respects a cooldown (see Warp Cooldown note below). Triggers wing-warp override or normal warp. `src/game/world/field.cpp:203`. |
| `AddStartPoint(int x, int z)` | Appends a safe-spawn tile position. Stored in `StartPoint[n].x` and `StartPoint[n].y` (y holds Z). `src/game/world/field.cpp:326`. |
| `GetStartPoint(int x, int z, int *mx, int *mz)` | Returns the nearest start point to the given (scaled) coordinates, output in scaled units. Falls back to `cX/cZ * fONE` if no start points. `src/game/world/field.cpp:338`. |
| `CheckStartPoint(int x, int z)` | Returns TRUE if a player-size footprint (`24*fONE` radius on each axis) overlaps a start point. `src/game/world/field.cpp:376`. |
| `AddAmbientPos(int x, int y, int z, int round, int AmbCode)` | Registers a looping ambient sound emitter. Coordinates multiplied by `fONE`. `src/game/world/field.cpp:393`. |
| `PlayAmbient()` | Calls `esPlayObjectSound2` for each ambient entry; called periodically client-side. `src/game/world/field.cpp:410`. |

---

## Gate Types and Warp Logic

### Walk-Through Gates (`sFGATE` / `FieldGate[]`)

`struct sFGATE` (declared `src/game/world/field.h:8`):

| Field | Type | Meaning |
|-------|------|---------|
| `x, z, y` | `int` | Gate position in tile units (non-scaled) |
| `lpsField` | `sFIELD*` | Target field to load when proximity is detected |

`FieldMain()` (`src/game/world/field.cpp:2153`) increments `FieldCheckCount` every call. When
`(FieldCheckCount & 0x3F) == 0` (i.e., every 64 calls), it invokes
`PlayNearGateField(StageField[0], StageField[1], x, y, z)`.

`PlayNearGateField` (`src/game/world/field.cpp:1900`) scans both active fields' `FieldGate[]` arrays looking
for the nearest gate not already connected to the other loaded field. Logic:
- If both fields find a nearby gate (ambiguous), returns NULL — no action.
- If neither finds one, returns NULL — no action.
- If exactly one side finds a gate, calls `LoadStageFromField(nearField, thatSide)` to swap the
  adjacent slot.

Proximity distance constant: `DIST_TRANSLEVEL_CONNECT = 0x120000` (confirmed: `src/game/actors/character.h:31`; formula `((64*12)^2)*2 = 18874368 = 0x120000`). Additional guard: `abs(dx) < 16384` and
`abs(dz) < 16384`.

### Portal Warp Gates (`sWARPGATE` / `WarpGate[]`)

`struct sWARPGATE` (declared `src/game/world/field.h:14`):

| Field | Type | Meaning |
|-------|------|---------|
| `x, z, y` | `int` | Gate center position in scaled units (`<< FLOATNS`) |
| `height, size` | `int` | Height and radius of the cylindrical activation zone (scaled) |
| `OutGate[FILED_GATE_MAX]` | `sFGATE[]` | Possible exit destinations |
| `OutGateCount` | `int` | Number of valid exit gates |
| `LimitLevel` | `int` | Minimum character level required to enter |
| `SpecialEffect` | `int` | Effect mode (0=instant, 1=wing scroll, 2=teleport gate UI) |

Activated when `CheckWarpGate` (`src/game/world/field.cpp:203`) finds the player inside the portal's cylinder:
- `dist² = dx² + dz²` where `dx, dz = (gate.pos - player.pos) >> FLOATNS`
- Passes when `dist² < (size >> FLOATNS)²` and `dy < gate.height`

**Warp Cooldown** (`src/game/world/field.cpp:210-212`):
```cpp
if ( dwWarpDelayTime ) {
    if ( (dwWarpDelayTime+3000) > dwPlayTime ) return FALSE;
}
```
Normal warp sets `dwWarpDelayTime = dwPlayTime` (line 297) → 3-second block.
Wing-animation path sets `dwWarpDelayTime = dwPlayTime - 1000` (line 257) → 2-second effective block.

**`SpecialEffect` values**:
- `0` — normal instant warp: picks random `OutGate`, calls `LoadStageFromField`, sets `RestartPlayCount = 700`.
- `1` — wing scroll: fires `EFFECT_RETURN1` animation at player. Sets `dwNextWarpDelay`, `dwWarpDelayTime = dwPlayTime - 1000`. After delay, `CheckWarpGate` fires the actual warp.
- `2` — calls `cSinWarpGate.SerchUseWarpGate()` to open the teleport gate UI. Sets `dwWarpDelayTime = 0xFFFF0000` (effectively permanent until cleared).

When `WingWarpField >= 0` (set by `WingWarpGate_Field()`), `CheckWarpGate` calls
`WarpField(WingWarpField, &x, &z)` and places the player at `sField[WingWarpField].PosWarpOut`
instead of using the gate's `OutGate[]`.

Portal exit coordinates (`OutGate[]`) are selected randomly when `OutGateCount > 1`.

---

## Field State Constants (`FIELD_STATE_*`)

Defined in `src/game/world/field.h:29-47`.

| Constant | Value | Zone type |
|----------|-------|-----------|
| `FIELD_STATE_VILLAGE` | `0x100` | Town/village |
| `FIELD_STATE_FOREST` | `0x200` | Forest |
| `FIELD_STATE_DESERT` | `0x300` | Desert |
| `FIELD_STATE_RUIN` | `0x400` | Ruins |
| `FIELD_STATE_DUNGEON` | `0x500` | Dungeon (also `FIELD_STATE_QUEST_ARENA`) |
| `FIELD_STATE_IRON` | `0x600` | Iron Mine |
| `FIELD_STATE_ROOM` | `0x800` | Room/instance (Office) |
| `FIELD_STATE_ICE` | `0x900` | Ice/snow |
| `FIELD_STATE_CASTLE` | `0xA00` | Bless Castle siege |
| `FIELD_STATE_ACTION` | `0xB00` | Action field (Babel-style) |
| `FIELD_STATE_ALL` | `0x1000` | Applies everywhere |

---

## Complete Field Index Table

`InitField()` at `src/game/world/field.cpp:432` builds all entries. The `FieldCount` global (declared
`src/game/world/field.h:230`, defined `src/game/world/field.cpp:426`) is set to the last-registered index + 1.

| Index | Name (szName after prefix) | Zone / Common Name | State | ServerCode |
|-------|---------------------------|-------------------|-------|------------|
| 0 | `forest\fore-3.ase` | Forest 3 | FOREST | MAIN |
| 1 | `forest\fore-2.ase` | Forest 2 | FOREST | MAIN |
| 2 | `forest\fore-1.ase` | Forest 1 | FOREST | MAIN |
| 3 | `ricarten\village-2.ase` | Ricarten (town) | VILLAGE | MAIN |
| 4 | `Ruin\ruin-4.ase` | Ruin 4 | RUIN | MAIN |
| 5 | `Ruin\ruin-3.ase` | Ruin 3 | RUIN | MAIN |
| 6 | `Ruin\ruin-2.ase` | Ruin 2 | RUIN | MAIN |
| 7 | `Ruin\ruin-1.ase` | Ruin 1 | RUIN | MAIN |
| 8 | `desert\De-1.ase` | Desert 1 | DESERT | MAIN |
| 9 | `forest\village-1.ase` | Navisko (town) | DESERT | MAIN |
| 10 | `desert\De-2.ase` | Desert 2 | DESERT | MAIN |
| 11 | `desert\De-3.ase` | Desert 3 | DESERT | EXTEND |
| 12 | `desert\De-4.ase` | Desert 4 | DESERT | EXTEND |
| 13 | `dungeon\dun-1.ase` | Dungeon 1 | DUNGEON | EXTEND |
| 14 | `dungeon\dun-2.ase` | Dungeon 2 | DUNGEON | EXTEND |
| 15 | `dungeon\dun-3.ase` | Dungeon 3 | DUNGEON | EXTEND |
| 16 | `room\office.ase` | Office (admin room) | ROOM | MAIN |
| 17 | `forever-fall\forever-fall-04.ASE` | Forever Fall 4 | FOREST | EXTEND |
| 18 | `forever-fall\forever-fall-03.ASE` | Forever Fall 3 | FOREST | EXTEND |
| 19 | `forever-fall\forever-fall-02.ASE` | Forever Fall 2 | FOREST | EXTEND |
| 20 | `forever-fall\forever-fall-01.ASE` | Forever Fall 1 | FOREST | EXTEND |
| 21 | `forever-fall\pilai.ASE` | Pilai (town) | VILLAGE | MAIN |
| 22 | `dungeon\dun-4.ase` | Dungeon 4 | DUNGEON | EXTEND |
| 23 | `dungeon\dun-5.ase` | Dungeon 5 | DUNGEON | EXTEND |
| 24 | `cave\Tcave.ase` | Trieste Cave | DUNGEON | MAIN |
| 25 | `cave\Mcave.ase` | Misterio Cave | DUNGEON | MAIN |
| 26 | `cave\Dcave.ase` | Dragon Cave | DUNGEON | EXTEND |
| 27 | `Iron\iron-1.ASE` | Iron Mine 1 | IRON | EXTEND |
| 28 | `Iron\iron-2.ASE` | Iron Mine 2 | IRON | EXTEND |
| 29 | `Ice\ice_ura.ASE` | Ice Ura | ICE | EXTEND |
| 30 | `Sod\sod-1.ASE` | SoD 1 (Shrine of Destruction) | RUIN | EXTEND |
| 31 | `Ice\ice1.ASE` | Ice Field 1 | ICE | EXTEND |
| 32 | `quest\quest_IV.ASE` | Quest Arena | DUNGEON (=QUEST_ARENA) | EXTEND |
| 33 | `castle\castle.ase` | Bless Castle | CASTLE | EXTEND |
| 34 | `Greedy\Greedy.ase` | Greedy Cave | ICE | MAIN |
| 35 | `Ice\ice_2.ASE` | Ice Field 2 | ICE | EXTEND |
| 36 | `Boss\Boss.ASE` | Boss Field (Kelvezu) | DUNGEON | EXTEND |
| 37 | `lost\lostisland.ASE` | Lost Island (Priston Island) | RUIN | EXTEND |
| 38 | `Losttemple\lost_temple.ASE` | Lost Temple (Mokova) | RUIN | EXTEND |
| 39 | `endless\dun-7.ase` | Endless Tower 1 | DUNGEON | EXTEND |
| 40 | `endless\dun-8.ase` | Endless Tower 2 | DUNGEON | EXTEND |
| 41 | `dungeon\Dun-6a.ASE` | Dungeon 6a | DUNGEON | EXTEND |
| 42 | `endless\dun-9.ASE` | Bellatra (Endless Tower 3) | DUNGEON | EXTEND |
| 43 | `Mine\mine-1.ASE` | Mine 1 | DUNGEON | EXTEND |
| 44 | `Sod\sod-2.ASE` | SoD 2 | RUIN | EXTEND |
| 45 | (from `smConfig.szFile_Stage`) | Dev/custom test stage | varies | USER |

**Constants for special field numbers** (`src/game/world/field.h:106-109`):
- `START_FIELD_NUM = 3` — Ricarten (default start for jobs 1–4 and job 9)
- `START_FIELD_NEBISCO = 9` — Navisko
- `START_FIELD_MORYON = 21` — Pilai (start for jobs 5–8 and beyond; `JOB_CODE > 4 && JOB_CODE != 9`)
- `START_FIELD_CASTLE = 33` — Bless Castle

**Server field constants** (`src/server/onserver.h:40-47`):
- `rsSOD_FIELD = 30`, `rsSOD_VILLAGE = 9`, `rsBABEL_FIELD = 27`, `rsKELVEZU_FIELD = 36`
- `rsMOKOVA_FIELD = 38`, `rsCASTLE_FIELD = 33`, `rsACTION_FIELD = 39`
- `QUEST_ARENA_FIELD = 32` (with NPC position constants for that field)

---

## Field Level Restriction Table

`src/game/world/field.cpp:32-44` (compiled only under `#ifdef _LANGUAGE_ENGLISH_FIELDLEVEL`):

```cpp
int FieldLimitLevel_Table[] = {
    0,0,0,0,          // indices 0-3:  Forests 1-3 & Ricarten — no limit
    0,0,0,0,          // indices 4-7:  Ruins 1-4 — no limit
    0,0,0,            // indices 8-10: Desert 1, Navisko, Desert 2 — no limit
    55,55,40,50,60,   // indices 11-15: Desert 3/4, Dungeon 1/2/3
    1000,             // index 16: Office — effectively blocked (1000)
    0,0,0,0,0,        // indices 17-21: Forever Fall 1-4, Pilai
    70,75,            // indices 22-23: Dungeon 4/5
    55,55,65,         // indices 24-26: Trieste/Misterio/Dragon Cave
    80,85,90,0,90,0,  // indices 27-32: Iron 1/2, Ice Ura, SoD1 (90), Ice1 (90), Quest (0)
    0,70,90,90,       // indices 33-36: Castle (0), Greedy (70), Ice2 (90), Boss (90)
    95,100,1000,100,100 // indices 37-41: Lost Island, Lost Temple, Endless Tower1 (1000), Endless Tower2, Dungeon6a
};
```

Total: 42 entries (indices 0–41). The table covers all defined fields; field indices 42–44 (Bellatra,
Mine, SoD2) are not in the table. `WingWarpGate_Field` bounds-checks against this table
(`src/game/world/field.cpp:2177`): `if (FieldLimitLevel_Table[dwFieldCode] > lpCurPlayer->smCharInfo.Level) return FALSE`.

**Non-English builds**: The entire `FieldLimitLevel_Table` definition is wrapped in `#ifdef _LANGUAGE_ENGLISH_FIELDLEVEL` (`field.cpp:31-45`). For non-English builds this macro is not defined, so the table is absent. `WingWarpGate_Field` (`field.cpp:2177`) references it unconditionally — for non-English builds the feature either requires a separate table definition (not present in this repository) or the link would fail. The entry-to-field mapping shown above applies only to the English build.

---

## Prison / PK Coordinates

Declared at `src/game/world/field.cpp:2116-2121`:

```cpp
int  PrisonX    = 1746 * fONE;
int  PrisonZ    = -19756 * fONE;
RECT PrisonRect = { 1601*fONE, -19896*fONE, 1928*fONE, -19571*fONE };
```

`WarpPrisonField()` (`src/game/world/field.cpp:2124`) teleports to `START_FIELD_NUM` (Ricarten) at the prison
position. It calls `LoadStageFromField(&sField[3], 0)` and also loads the first gate's connected
field if available.

**Server call sites confirmed**: `src/network/dispatch/netplay.cpp:3274` contains the only reference to
`WarpPrisonField` — but it is **commented out** in a block starting at `smTRANSCODE_PLAYERKILLING`
(line 3268). There is no active server-side call to `WarpPrisonField` in this codebase; the prison
warp feature is disabled. `OnSever.cpp` does not call it.

---

## Client Stage Loading

### `LoadStageFromField` (`src/app/playmain.cpp:264`)

Called by the client to load a field's `.ase` mesh. Signature:
```cpp
smSTAGE3D *LoadStageFromField( sFIELD *lpField, sFIELD *lpSecondField );
```

Behavior:
1. If `lpField` is already `StageField[0]` or `StageField[1]`, returns the existing cached stage
   immediately — no reload.
2. Allocates a new `smSTAGE3D`, applies lighting from `smConfig` (`MapLightVector`, `MapBright`,
   `MapContrast`).
3. Calls `AddLoaderStage(lpstg, lpField->szName)` — asynchronous background loader. Checks
   `lpstg->StageObject` immediately after; if null, deletes the stage and returns NULL (with a
   client log entry).
4. After load, appends all `lpField->lpStageObjectName[]` sub-meshes via
   `lpstg->StageObject->AddObjectFile(…)`. If `StgObjBip[i] != 0`, the Bip animated form is used
   (two-argument call). After sub-meshes, calls `ReadTextures()` and
   `CheckMatreialTextureSwap()` if needed.
5. Determines which slot (`smGameStage[0]` or `[1]`) to occupy:
   - If `lpSecondField == StageField[0]`, the new stage goes into slot 1.
   - Otherwise it goes into slot 0 (covers `!lpSecondField` and `lpSecondField == StageField[1]`).
6. Calls `LoadFieldMap(slot, lpField, lpstg)` to load the minimap.
7. Updates `szGameStageName[0/1]` and resets area-server dead-lock timers.

**Two-stage rendering**: The client always has up to two stages loaded simultaneously
(`smGameStage[0]` and `smGameStage[1]`), allowing seamless zone transitions as the player walks
near gate boundaries. `StageField[0/1]` track which `sFIELD*` each slot corresponds to.
`PlayNearGateField()` (`src/game/world/field.cpp:1900`) manages swapping.

### `LoadStageFromField2` (`src/app/playmain.cpp:370`)

Defined in `playmain.cpp` and declared in `field.h:222`, but **never called from anywhere** in the
codebase. It is functionally identical to `LoadStageFromField` — same slot assignment logic, same
error handling. It is a dead function that can be safely ignored.

---

## `InitField()` — Map Bootstrap

`src/game/world/field.cpp:432`. Called once at startup (client-side from game initialization, server-side
from `InitAll`).

Steps:
1. Sets path prefixes: `szFieldDirectory = "field\\"`, `szMapDirectory = "field\\map\\"`,
   `szTitleDirectory = "field\\title\\"`.
2. `ZeroMemory` all 256 `sField[]` entries.
3. Sets `sField[cnt].FieldCode = cnt` for each.
4. Hard-codes every field entry (indices 0–44) with `SetName`, `State`, `BackImageCode`,
   `BackMusicCode`, `ServerCode`, `SetCenterPos`, `AddStartPoint`, `AddGate`, `AddWarpGate`,
   `AddWarpOutGate`, `AddStageObject`, `AddAmbientPos`, `LimitLevel` calls.
5. If `smConfig.szFile_Stage` is non-empty, adds a custom test field at index 45 with
   `ServerCode = PLAY_SERVER_CODE_USER` and center from `smConfig.Posi_Stage`.
6. Sets `FieldCount = cnt`.
7. **Extend-server merge** (`src/game/world/field.cpp:1885`): If the server is running in combined mode
   (`smWsockServer == smWsockExtendServer`), re-marks all `PLAY_SERVER_CODE_EXTEND` fields as
   `PLAY_SERVER_CODE_USER`. This means the single combined process treats its own extend fields
   as local ("user") rather than remote.

---

## Server-Side: `STG_AREA` Class

**Declared** `src/server/onserver.h:130`. **Implemented** `src/server/OnSever.cpp`.

Global array: `extern STG_AREA *StageArea;` (`src/server/onserver.h:232`). Maximum
`STAGE_AREA_MAX = 64` instances.

### Key Fields

| Field | Type | Meaning |
|-------|------|---------|
| `Head` | `DWORD` | Identifies this `STG_AREA` (used as `lpChar->lpExt1` pointer for monster-area association). |
| `lpStage` | `smSTAGE3D*` | Loaded 3D stage mesh used for collision queries (`GetFloorHeight`, `GetHeight`). |
| `lpField` | `sFIELD*` | Pointer to the field descriptor in `sField[]`. |
| `szStartPointFile[64]` | `char[]` | Path to this area's `.spp` file. |
| `szCharFixedFile[64]` | `char[]` | Path to this area's `.spc` file. |
| `szCharMonsterFile[64]` | `char[]` | Path to this area's `.spm` file. |
| `StartPoint[STG_START_POINT_MAX]` | `STG_START_POINT[]` | Monster spawn anchor points. `STG_START_POINT_MAX = 200`. |
| `StartPointNearPlay[STG_START_POINT_MAX]` | `int[]` | Whether a player is near each start point (refreshed each tick by `SendStartPos`). |
| `StartPointMonCount[STG_START_POINT_MAX]` | `int[]` | Count of monsters currently opened from each start point. |
| `dwStartPoint_OpenTime[STG_START_POINT_MAX]` | `DWORD[]` | Next allowed spawn time per start point (`dwPlayServTime` based). |
| `StartPointCnt` | `int` | Round-robin cursor through start points for sequential selection. |
| `StartPointLastOpenCount` | `int` | Index of the last start point used for spawning. |
| `StartPointOpenCount` | `int` | Total count of spawns since area init. |
| `StartPointActiveCount` | `int` | Count of currently active (player-proximate) start points. |
| `StgItems[STG_ITEM_MAX]` | `STG_ITEMS[]` | Items on the ground. `STG_ITEM_MAX = 1024`. |
| `lpStageCharInfo` | `STG_CHAR_INFO*` | Pointer to stage character info array. |
| `TransCharFixed[FIX_CHAR_MAX]` | `smTRNAS_PLAYERINFO[]` | NPC placement records from `.spc`. `FIX_CHAR_MAX = 100`. |
| `rsMonsterList` | `rsSTG_MONSTER_LIST` | Parsed monster spawn table from `.spm`. |
| `lpCharMonster[STG_MONSTER_MAX]` | `smCHAR*[]` | Active monster instances. `STG_MONSTER_MAX = 256`. |
| `MonsterCount` | `int` | Count of live monsters in this area. |
| `MonsterLastPoint` | `int` | Highest occupied index in `lpCharMonster[]`, used to bound iteration. |
| `EvnMonster` | `int` | Flag: allow spawning even at start points without a nearby player (`1` = event mode). Also temporarily set to 1 during event monster spawning. |
| `Event_dwMonsterTime` | `DWORD` | Time until which event monsters can spawn at elevated rate. |
| `Event_lpChrMonster` | `smCHAR_INFO*` | Monster template for event-boosted spawning. |
| `Event_MonsterPercentage` | `int` | Probability (0–1000) of spawning `Event_lpChrMonster` instead of normal monster. |
| `Counter` | `int` | Per-tick counter. Spawn logic fires when `(Counter & rsMonsterList.OpenInterval) == 0`. |
| `FieldNightDay` | `DWORD` | Night/day cycle timer; `FIELD_EVENT_NIGHTMARE` fields only spawn when nonzero. |
| `dwActiveMode` | `DWORD` | Bitmask: bit 0 = `.spp` loaded, bit 1 = `.spc` loaded. |

### Key Methods

| Method | Location | Behavior |
|--------|----------|----------|
| `LoadStage(char *szFile)` | `OnSever.cpp:7745` | Loads the `.ase` mesh via `smSTAGE3D_ReadASE`, then calls `LoadStartPoint` (`.spp`), `LoadCharInfoFixed` + `OpenNpc` loop (`.spc`), `DecodeOpenMonster` (`.spm`). Sets `rsMonsterList.LimitMax = 10` if unset. |
| `LoadStartPoint(char *szFile)` | `OnSever.cpp:7052` | `fread`s `STG_START_POINT[STG_START_POINT_MAX]` binary. Sets `dwActiveMode |= 1`. |
| `SaveStartPoint(char *szFile)` | `OnSever.cpp:7066` | `fwrite`s `StartPoint[]` back to disk (runtime mutation). Sets `dwActiveMode |= 1`. |
| `LoadCharInfoFixed(char *szFile)` | `OnSever.cpp:6443` | `fread`s `smTRNAS_PLAYERINFO[FIX_CHAR_MAX]` binary. Returns TRUE on success. |
| `OpenNpc(smTRNAS_PLAYERINFO*)` | `OnSever.cpp:6473` | Checks for duplicate NPC at same position by scanning `chrAutoPlayer[]`. Finds empty slot, copies position, calls `smCharDecode(szModelName2, …)` to load the `.npc` file. |
| `OpenMonster(STG_CHAR_INFO*, int gGroup)` | `OnSever.cpp:7143` | Calls `srFindEmptyChar()`, then `SetStartPosChar`. If position found: copies `smCHAR_INFO`, copies `smCHAR_MONSTER_INFO` from `lpMonInfo`, sets `ReopenCount = REOPEN_COUNT_NUM` (or `*32` for fixed-point spawns), adds to `lpCharMonster[]` via `AddMonTable`. |
| `Main()` | `OnSever.cpp:7410` | Called every server tick. Increments `Counter`. If `chrMonsterCnt > 0 && MonsterCount < LimitMax && (Counter & OpenInterval) == 0 && (no nightmare OR FieldNightDay)`: picks weighted random monster, handles event boost, calls `OpenMonster`. |
| `SetStartPosChar(smCHAR *lpChar)` | `OnSever.cpp:7862` | Round-robin through `StartPoint[]` picking entries where `state != 0 && StartPointNearPlay[i] != 0 && StartPointMonCount[i] < OpenLimit && dwStartPoint_OpenTime[i] < dwPlayServTime`. If `EvnMonster` is set, falls back to any active start point, then any state-active point. Sets `lpChar->pX/pZ`, `dwStartPoint_OpenTime[i] += dwIntervalTime`. |
| `AddItem(psITEM*, x, y, z, BeginMode)` | `OnSever.cpp:6577` (approx) | Finds empty `STG_ITEMS` slot; adjusts position slightly using `ptItemSettingPosi` offset table; sets `dwLoseTime`. |
| `SendStgItem(rsPLAYINFO*)` | `OnSever.cpp` | Sends all ground items in this area to a specific player. |
| `SendStgItems()` | `OnSever.cpp` | Broadcasts all ground items to all connected players. |

---

## `STG_ITEMS` and Item Lifetime

Defined `src/server/onserver.h:104`. Each item on the ground is one `STG_ITEMS`:

| Field | Type | Meaning |
|-------|------|---------|
| `state` | `int` | 0 = empty slot, nonzero = active |
| `x, y, z` | `int` | World position |
| `Item` | `psITEM` | The item struct (contains `sITEMINFO` and serial) |
| `dwCreateTime` | `DWORD` | Server time when placed |
| `dwLoseTime` | `DWORD` | Server time when auto-deleted |
| `Level` | `DWORD` | Priority visibility hint |
| `BeginMode` | `int` | Drop context flag |

Items are transmitted to the client via `SendStgItem` / `SendStgItems` (`smTRANSCODE_PLAYITEM`).
Deletion broadcasts `smTRANSCODE_DELITEM`.

---

## Spawn File Formats

All three spawn files use the same base filename as the `.ase` stage file (e.g., `fore-1.ase`) with
the extension replaced. The search path is hard-coded to `"GameServer\Field\"` (global
`szFieldInfoPath` at `src/server/OnSever.cpp:774`). `SetFieldInfoPath()` (`OnSever.cpp:1894`)
constructs the full path: strips directory, appends `szFieldInfoPath + basename + "." + ext`.

---

### `.spm` — Monster Spawn Table (Text, EUC-KR)

Parsed by `DecodeOpenMonster()` at `src/app/config/fileread.cpp:5382`.

The file is a line-by-line text format (opened in binary mode `"rb"` with `fgets(line, 255, fp)`).
Comments use `//` but these are not explicitly skipped — they simply fail keyword matching and are
ignored. Keywords begin with a Korean `*` token or have ASCII aliases.

#### Keys

| Korean Key | ASCII Alias | C++ Field | Meaning |
|-----------|-------------|-----------|---------|
| `*최대동시출현수` | `*MAX_ACTOR_POS` | `rsSTG_MONSTER_LIST::LimitMax` | Maximum total live monsters in the area. Default is 10 if file omits this (set post-parse by `LoadStage`). |
| `*출현간격` | `*DELAY` | `rsSTG_MONSTER_LIST::OpenInterval`, `dwIntervalTime` | Two integers. First: N → `OpenInterval = (1<<N)` then if `>1` subtract 1 (so `max(1, (1<<N)-1)`). Second (optional): per-start-point respawn cooldown in seconds → `dwIntervalTime = N*1000` ms. |
| `*생존한계` | `*MAX_ACTOR` | `rsSTG_MONSTER_LIST::OpenLimit` | Maximum monsters per start point. Default 3 (set before parsing). |
| `*기연자` | `*ACTOR` | `rsSTG_MONSTER[MonCnt].*` | Monster entry. Format: `*기연자 "MonsterName" Percentage`. Looks up the name in `chrMonsterList[]`. Accumulates `PercentCnt`. Repeats up to `rsSTG_MONSTER_MAX = 50` times. |
| `*기연자보스` | `*BOSS_ACTOR` | `sBOSS_MONSTER[BossMonsterCount].*` | Boss entry. Format: `*기연자보스 "MasterName" "SlaveName" SlaveCount Hour [Hour…]`. Spawn hours are system-clock hours (0–23). |

#### `OpenInterval` Formula (verified)

```
// src/app/config/fileread.cpp:5477-5478
lpStgMonList->OpenInterval = (1 << atoi(strBuff));
if (lpStgMonList->OpenInterval > 1) lpStgMonList->OpenInterval--;
```

Effective values: N=0 → 1, N=1 → 1, N=2 → 3, N=3 → 7, N=4 → 15, N=5 → 31 (0x1F), N=7 → 127 (0x7F, the default).
Spawn fires when `(Counter & OpenInterval) == 0`. For N=5 (mask 0x1F), fires every 32 ticks.

#### Parser Details (`src/app/config/fileread.cpp:5382`)

- `ZeroMemory` only the `rsSTG_MONSTER` portion (not the full struct), then sets `OpenInterval = 0x7F`, `OpenLimit = 3`.
- `GetWord` tokenizes; `GetString` handles quoted names.
- `rsMonster[i].NumOpenStart` = cumulative percentage threshold **before** this entry.
- `rsMonster[i].OpenPercentage` = this entry's percentage share.
- `rsSTG_MONSTER_LIST::PecetageCount` = sum of all percentages.
- `rsSTG_MONSTER_LIST::Counter` = count of valid monster entries (set to `MonCnt` at end).

#### Weighted Spawn Selection in `STG_AREA::Main()` (`OnSever.cpp:7432-7436`)

```cpp
rnd = rand() % rsMonsterList.PecetageCount;
for( cnt = 0; cnt < rsMonsterList.Counter; cnt++ )
    if ( rsMonsterList.rsMonster[cnt].NumOpenStart > rnd ) break;
// use rsMonster[cnt-1]
```

Since `NumOpenStart` stores the cumulative value **before** this entry, the loop finds the first
entry whose running total exceeds `rnd`, then uses the previous entry. This is a standard
linear-search weighted random.

#### Example (fore-1.ase.spm, annotated)

```
// Monster spawn config

*최대동시출현수    90       // max 90 live monsters
*출현간격          5   14   // OpenInterval = 31, respawn delay = 14000 ms
*생존한계          1        // max 1 monster per start point

// Name             %
*기연자  "호랑이"   35       // Tiger 35%  (NumOpenStart=0)
*기연자  "턱새"     12       // Tukse 12%  (NumOpenStart=35)
*기연자  "아모레"   20       // Amore 20%  (NumOpenStart=47)
*기연자  "바티키스" 25       // Vatikis 25% (NumOpenStart=67)
*기연자  "흑시험쥐" 8        // Black Test Mouse 8% (NumOpenStart=92)
// PecetageCount=100

// Boss: master slave  slaveCount  hours...
*기연자보스  "카프"  "호랑이 키퍼"  12  11 15 19 23 02
```

---

### `.spp` — Start Points Binary

Read by `STG_AREA::LoadStartPoint()` at `OnSever.cpp:7052`.

```cpp
fread(StartPoint, sizeof(STG_START_POINT) * STG_START_POINT_MAX, 1, fp);
```

`STG_START_POINT_MAX = 200` (from `src/server/onserver.h:75`).

#### `struct STG_START_POINT` (`src/server/onserver.h:88`)

| Field | Type | Meaning |
|-------|------|---------|
| `state` | `int` | 0 = inactive slot, nonzero = active spawn point |
| `x` | `int` | World X in tile units (non-scaled) |
| `z` | `int` | World Z in tile units (non-scaled) |

File layout: `200 × sizeof(STG_START_POINT)` = `200 × 12` bytes = **2400 bytes**, written raw with
no header. The server's admin commands (`AddStartPoint` / `DeleteStartPoint`) can overwrite this
file at runtime via `SaveStartPoint`.

In `SetStartPosChar`, coordinates are converted via `StartPoint[cnt].x * fONE` (multiply, not
shift), which equals `<< FLOATNS` since `fONE = 256 = 1 << 8 = 1 << FLOATNS`.

---

### `.spc` — Fixed Character Binary (NPCs)

Read by `STG_AREA::LoadCharInfoFixed()` at `OnSever.cpp:6443`.

```cpp
fread(TransCharFixed, sizeof(smTRNAS_PLAYERINFO) * FIX_CHAR_MAX, 1, fp);
```

`FIX_CHAR_MAX = 100` (`src/server/onserver.h:123`).

#### `struct smTRNAS_PLAYERINFO` (`src/network/protocol/smPacket.h:1863`)

Verified layout:

| Field | Type | Meaning |
|-------|------|---------|
| `size` | `int` | Packet size field |
| `code` | `int` | Packet opcode / NPC type code. `OpenNpc` checks `record.code != 0` to skip empty slots. |
| `smCharInfo` | `smCHAR_INFO` | Full character info including `szModelName2` (path to `.npc` file) |
| `dwObjectSerial` | `DWORD` | Object serial number |
| `x, y, z` | `int` | Position in world coordinates (scaled units) |
| `ax, ay, az` | `int` | Angle/facing |
| `state` | `int` | State attribute |

File layout: 100 fixed 504-byte legacy records (exactly 50,400 bytes), raw, no header. The disk
stride is not the native `sizeof(smTRNAS_PLAYERINFO)`; `src/Server/data/FixedNpcFile.cpp` converts
each record (see [`../data/spawn-and-drop-formats.md`](../data/spawn-and-drop-formats.md)). A wrong
file size or an unterminated name string in any active record makes the load fail, and then no NPC
of that field is opened.

The server iterates `TransCharFixed[0..FIX_CHAR_MAX-1]` and calls `OpenNpc(&record)` for each
entry where `record.code != 0` (`OnSever.cpp:7762-7764`).

The live server reads `.spc` at startup and also rewrites the whole file through
`SaveCharInfoFixed` whenever a GM adds or removes an NPC with `smTRANSCODE_ADD_NPC` /
`smTRANSCODE_DEL_NPC` (`STG_AREA::AddCharInfoFixed` / `DeleteCharInfoFixed`,
`src/Server/OnSever.cpp:6417–6455`). Edit `.spc` files by hand only while the server is stopped.
The manual procedure is in
[`../npc/npc-system-and-dispatch.md`](../npc/npc-system-and-dispatch.md#adding-an-npc-with-a-gltf-glb-model).

For the full `.npc` key reference see [`../data/npc-script-format.md`](../data/npc-script-format.md).

---

## Spawn Pipeline (Server)

```
ServerWinMain / InitAll
    └─ for each active field:
           STG_AREA::LoadStage(szFile)
               ├─ smSTAGE3D_ReadASE(szFile)             ← load 3D mesh for collision
               ├─ SetFieldInfoPath(..., "spp")
               │   └─ LoadStartPoint(szFile + ".spp")   ← binary start points
               ├─ SetFieldInfoPath(..., "spc")
               │   └─ LoadCharInfoFixed(szFile + ".spc") ← binary NPC placements
               │           └─ for each record where code != 0:
               │                  OpenNpc(&record)
               │                      └─ smCharDecode(szModelName2, …) ← parse .npc
               └─ SetFieldInfoPath(..., "spm")
                   └─ DecodeOpenMonster(szFile + ".spm", &rsMonsterList, chrMonsterList, cnt)
                           └─ populate rsMonsterList.rsMonster[], LimitMax, OpenInterval, etc.

Per server tick (every frame):
    └─ rsEventSpawn_Main(lpStgArea)   ← Bellatra/SoD event system
    └─ STG_AREA::Main()
           Counter++
           if chrMonsterCnt > 0 && MonsterCount < LimitMax &&
              (Counter & OpenInterval) == 0 &&
              (!NIGHTMARE_field || FieldNightDay):
               weighted-rand monster type from rsMonster[]
               optional event-boost override
               call OpenMonster(&StgCharInfo, gGroup)
                   └─ srFindEmptyChar()
                      SetStartPosChar(lpChar)         ← pick start point
                      copy smCHAR_INFO from template
                      copy smCHAR_MONSTER_INFO
                      AddMonTable(lpChar)
                      ReopenCount = REOPEN_COUNT_NUM (or *32 for fixed-point)
```

---

## `rsSTG_MONSTER_LIST` and Related Structs

Defined in `src/app/config/fileread.h:26-59`.

```cpp
struct rsSTG_MONSTER {
    char        szMonsterName[32];  // name used for chrMonsterList lookup
    int         OpenPercentage;     // this entry's % weight
    smCHAR_INFO *lpCharInfo;        // pointer into chrMonsterList[]
    int         NumOpenStart;       // cumulative % threshold BEFORE this entry
};

#define rsSTG_MONSTER_MAX  50
#define rsBOSS_MONSTER_MAX  16

struct sBOSS_MONSTER {
    smCHAR_INFO *MasterMonster;     // boss character template
    smCHAR_INFO *SlaveMonster;      // slave character template
    int         SlaveCount;         // how many slaves spawn
    BYTE        bOpenTime[32];      // system-clock hour values when boss spawns (0–23)
    int         OpenTimeCount;      // number of hour entries
};

struct rsSTG_MONSTER_LIST {
    rsSTG_MONSTER  rsMonster[50];
    int            PecetageCount;   // sum of all OpenPercentage values
    int            Counter;         // number of valid monster entries
    int            LimitMax;        // max total monsters (from *최대동시출현수)
    int            OpenInterval;    // spawn tick mask (from *출현간격 first arg)
    int            OpenLimit;       // per-start-point cap (from *생존한계)
    DWORD          dwIntervalTime;  // per-start-point respawn cooldown ms (from *출현간격 second arg)
    sBOSS_MONSTER  sBossMonsters[16];
    int            BossMonsterCount;
};
```

---

## Boss Monster Timed Spawns

If `sBossMonsters[i].OpenTimeCount > 0`, the server-tick loop at `OnSever.cpp:6321-6340` checks
the system minute against a random open minute (`OpenBossTimeMin = rand()%45 + 1`, randomized
daily), then matches the system hour against `bOpenTime[]`:

```cpp
// OnSever.cpp:6327
if ( st.wHour == StageArea[cnt].rsMonsterList.sBossMonsters[cnt2].bOpenTime[cnt3] )
    rsOpenBossMonster( &StageArea[cnt], &StageArea[cnt].rsMonsterList.sBossMonsters[cnt2] );
```

`rsOpenBossMonster` is a free function that instantiates master+slave monsters. The check is
guarded by `EventBossMonsterFlag` to prevent repeated triggers within the same minute.

---

## Event Spawn System (`rsEVENT_SPAWN`)

**Header**: `src/server/svrEventSpawn.h`
**Implementation**: `src/server/svrEventSpawn.cpp`

This subsystem handles a scripted arena event in field 42 (Bellatra), where players trigger a
wave-defense by sending a trigger keyword in chat near the event position.

### `class rsEVENT_SPAWN`

One instance per `STG_AREA` (`rsEVENT_SPAWN rsEventSpawn[STAGE_AREA_MAX]`).

| Field | Type | Meaning |
|-------|------|---------|
| `dwOpenTime` | `DWORD` | Server time when event is next allowed to start (cooldown timestamp). |
| `dwEventPlayTime` | `DWORD` | Server time when the current event run expires. |
| `dwSpawnTime` | `DWORD` | Next time to spawn a wave of monsters. |
| `dwBossTime` | `DWORD` | Time to spawn the boss wave. Set to `dwPlayServTime + StartHour*60*1000` (StartHour is in **minutes**, not hours, despite the name). |
| `EventFlag` | `int` | 1 when event is active. |
| `EventCondition` | `int` | Kill count since event started (drives boss tier selection). |
| `lpStageArea` | `STG_AREA*` | Owning stage area. |
| `FieldCode` | `int` | The `sFIELD::FieldCode` of this area. |

#### Initialization

`rsEventSpawn_Main` (`svrEventSpawn.cpp:487`) initializes all slots on first call (lazy init via
`rsEventSpawnInit` flag). For each `StageArea[cnt]` that has a loaded stage, sets
`rsEventSpawn[cnt].lpStageArea` and `.FieldCode = cnt`.

#### Key Methods

| Method | Behavior |
|--------|----------|
| `Main()` | Called from `rsEventSpawn_Main()` each tick. For field 42: if event active and not expired, spawn waves when `FindEnemyCount() < 10`; spawn boss tier when `dwBossTime` passes; kill all and broadcast FAIL on expiry. |
| `Order(rsPLAYINFO*, char *szText)` | Called when a player sends a chat message. Checks player is in area 42 and within `EventSpawn_42_Range` of `EventSpawn_42_Posi`. If text matches a trigger keyword in `szEventSpawn_Order42[]` and cooldown passed: starts event with 15-minute run time (`EVENTSPAWN_PLAYING_TIME=15`) and 60-minute cooldown (`EVENTSPAWN_OPEN_TIME=60`). Sets `dwBossTime = dwPlayServTime + StartHour*60*1000`. |
| `Event_KillMonster(rsPLAYINFO*, smCHAR*)` | Increments `EventCondition` when an event monster (`EventCode == rsEVENT_CODE_SPAWN_FLAG`) dies. Boss kill (`wPlayClass[0] == MONSTER_CLASS_BOSS`) calls `KillMonstersAll()`, sets `dwEventPlayTime = 0`, broadcasts CON font effect. |
| `InitCoreMonster(sHCORE_MONSTER*)` | Resolves monster-name strings to `chrMonsterList` pointers (guard: skips if `hCoreMonster1.lpCharInfo` already set). Computes `PerCount` as sum of the four non-boss `perCount` values. Then cumulates: `hCoreMonster2.perCount += hCoreMonster1.perCount`, etc. |
| `OpenCoreMonster(smCHAR_INFO*, x, z)` | Spawns one instance at position `(x*fONE, z*fONE)`. Sets `smMonsterInfo.EventCode = rsEVENT_CODE_SPAWN_FLAG`. Temporarily sets `EvnMonster = TRUE` to bypass player-proximity check for start points. |
| `OpenCoreMonsters(sHCORE_MONSTER*, x, z, range)` | Spawns `MaxMonster` instances using **hard-coded** probability: `rnd = rand()%100`: `rnd<45` → type1, `45<=rnd<50` → type4, `50<=rnd<80` → type2, `rnd>=80` → type3. **Important**: the `perCount` cumulation in `InitCoreMonster` is NOT used here; the commented-out code that would use it exists but is disabled. Positions randomized within `range` of center. |
| `OpenUserEffect(FontEffectType, x, z, range)` | Broadcasts `smTRANSCODE_SOD_INFOMATION / smCODE_SOD_EFFECT` with the font effect code to all players within `range` tiles. |

**Hard-coded probability distribution in `OpenCoreMonsters`** (verified `svrEventSpawn.cpp:158-167`):
- type1 (`hCoreMonster1`): 45%
- type2 (`hCoreMonster2`): 30%
- type3 (`hCoreMonster3`): 20%
- type4 (`hCoreMonster4`): 5%

---

## `sHCORE_MONSTER` / `_sHCORE_MONSTER` Structs

**Defined** `src/server/onserver.h:339-358` (verified):

```cpp
struct _sHCORE_MONSTER {
    char        szName[32];      // monster name for chrMonsterList lookup
    smCHAR_INFO *lpCharInfo;     // resolved pointer (null until InitCoreMonster)
    int         perCount;        // weight used for cumulative threshold in InitCoreMonster
                                 // (NOTE: OpenCoreMonsters uses hard-coded % instead)
};

struct sHCORE_MONSTER {
    _sHCORE_MONSTER hCoreMonster1;      // slot 1 (most common, 45%)
    _sHCORE_MONSTER hCoreMonster2;      // slot 2 (30%)
    _sHCORE_MONSTER hCoreMonster3;      // slot 3 (20%)
    _sHCORE_MONSTER hCoreMonster4;      // slot 4 (rare, 5%)
    _sHCORE_MONSTER hCoreMonsterBoss;   // boss slot
    int             PerCount;           // sum of 4 non-boss perCount values (computed by InitCoreMonster)
    int             StartHour;          // minutes (misleadingly named) until boss spawns after event start
    int             State;              // kill-count threshold for boss tier selection
    int             MaxMonster;         // monsters to spawn per wave call
    int             DelayTime;          // wave respawn interval in seconds
};
```

The struct is initialized as a brace-initializer in `E_Set_EventSpawn.h` (line 26-28):
```
{ monster1, monster2, monster3, monster4, boss, PerCount, StartHour, State, MaxMonster, DelayTime }
```

English build values for `sHCore_EventSpawn42`: `PerCount=100, StartHour=10, State=0, MaxMonster=3, DelayTime=10`.
The boss spawns 10 minutes after event start. Max 10 enemies alive at once. New wave every 10 seconds.

---

## SoD / Bellatra Second Event System (`sHCoreEvent*` tables)

A second, separate event mechanism is compiled directly into `OnSever.cpp` (lines 4202–4237) as
three `sHCORE_MONSTER[]` tables representing three difficulty variants for the Shrine of Destruction
(SoD) / Bellatra content:

| Table | Lines (python-decoded) | Description |
|-------|-------|-------------|
| `sHCoreEvent1[]` | 4202–4212 | First variant; 8 rounds + terminator |
| `sHCoreEvent2[]` | 4214–4224 | Second variant (default, `sHCoreEvent = sHCoreEvent2` at line 4286) |
| `sHCoreEvent3[]` | 4227–4237 | Third variant |

Each array has 9 entries (8 rounds + a zero-terminator `{ {"",0,0}, ... , 0, 3, 0, 0}`). Each
round corresponds to a game-hour range in `StartHour` (6, 8, 10, 12, 15, 18, 21, then 0 for the
final round). The terminator entry has `StartHour=3` and `MaxMonster=0`.

Supporting globals (`src/server/OnSever.cpp` lines 4285–4288, verified by Python decode):
```cpp
sHCORE_MONSTER  sHCoreEvent_Bellatra[3][hCORE_ROUND_MAX];  // hCORE_ROUND_MAX=9 (src/server/onserver.h:337)
sHCORE_MONSTER  *sHCoreEvent = sHCoreEvent2;               // active table pointer
_sHCORE_MONSTER  hCoreMonsters[5];                         // scratch buffer
TRANS_SOD_RESULT TransSodResult_Round;                      // per-round result record
```

### Round-Iteration Function: `rsInitHardCoreEvent()`

**Confirmed** at `src/server/OnSever.cpp:4337` (function definition, verified). This is the server
function that iterates across all rounds.

It performs three sequential passes (one per difficulty variant) — `sHCoreEvent1`, `sHCoreEvent2`,
`sHCoreEvent3` — each time:

1. Sets the global pointer `sHCoreEvent` to the table being processed (e.g. line 4346: `sHCoreEvent = sHCoreEvent1`).
2. Iterates with `cnt = 0` in a `while(1)` loop, breaking when `sHCoreEvent[cnt].hCoreMonster1.szName[0] == 0` (the zero-terminator entry).
3. For each non-terminator entry (i.e., each round), scans `chrMonsterList[]` (all loaded monsters) and resolves name strings to `smCHAR_INFO*` pointers for each of the five slots (`hCoreMonster1`..`hCoreMonsterBoss`).
4. Cumulates `perCount`: `hCoreMonster2.perCount += hCoreMonster1.perCount`, etc.

After all three variant passes, copies all three variants into `sHCoreEvent_Bellatra[0..2]` via `memcpy(..., hCORE_ROUND_MAX)` (lines 4470–4472).

The **active-round counter** is `rsHardCoreEvent_Count` (global `int`, line 4294). The per-tick
spawn function (`src/server/OnSever.cpp:5079`) uses:
```cpp
int SodRoundCount = rsHardCoreEvent_Count - 1;
if (SodRoundCount < 0 || SodRoundCount >= 8 || dwSoD_DelayTime > dwPlayServTime) return FALSE;
for (RndCnt = rsSod_RoundTable[SodRoundCount][0];
     RndCnt < rsSod_RoundTable[SodRoundCount][1]; RndCnt++) { ... }
```
`rsSod_RoundTable[8][2]` (line 4103) maps each of 8 rounds to a range of arena-room indices:
rounds 1–3 use rooms 0–3, rounds 4–6 use rooms 4–5, rounds 7–8 use rooms 6–7.

`rsHardCoreEvent_Count` is transmitted to clients as the round number (`SParam = rsHardCoreEvent_Count`
in `rsTransUpdateSod`, line 5232).

`rsInitHardCoreEvent()` is called at server startup via `InitAll()` → `rsInitHardCoreEvent()` at
`src/server/OnSever.cpp:1633`.

This system is distinct from `rsEVENT_SPAWN` (the `rsEventSpawn[]` array). The `rsEVENT_SPAWN`
class handles the field-42-specific chat-triggered wave event; the `sHCoreEvent*` tables drive
the SoD hardcore/round system via `rsInitHardCoreEvent()` and the per-tick spawn loop.

---

## Client vs. Server Differences

| Aspect | Client | Server |
|--------|--------|--------|
| `sFIELD` array | Populated by `InitField()`, used for warp/gate checks and stage loading. | Same `InitField()` call; `lpField` pointer in each `STG_AREA` references the same globals. |
| Stage loading | `LoadStageFromField()` in `playmain.cpp`. Loads mesh for rendering (via `AddLoaderStage`). | `STG_AREA::LoadStage()` in `OnSever.cpp`. Loads mesh via `smSTAGE3D_ReadASE` for collision only (`GetFloorHeight`, `GetHeight`). |
| `smGameStage[2]` | Used for all rendering and collision queries. | Not used. Server only uses `STG_AREA::lpStage`. |
| Start points | `sFIELD::StartPoint[8]` — player login/respawn positions (tile units). | `STG_AREA::StartPoint[200]` — monster spawn anchor grid loaded from `.spp`. Completely separate concept and array. |
| Monster spawning | Not applicable. | `STG_AREA::Main()` every tick. |
| Warp gate checks | `sFIELD::CheckWarpGate()` called client-side per frame. | Server only validates area transitions via network packets (`TRANS_SEVER_MAP`); `sFIELD` gates not checked server-side. |
| Event spawn | Not involved. | `rsEventSpawn_Main(STG_AREA*)` called each tick for each area. |
| Prison warp | `WarpPrisonField()` defined and declared. | Call in `netplay.cpp:3274` is commented out. Feature is disabled. |

---

## Warp Free Functions (`src/game/world/field.cpp`)

| Function | Line | Behavior |
|----------|------|----------|
| `InitField()` | 432 | One-time startup initialization. |
| `StartField()` | 1988 | Teleports newly logged-in character to their class's starting field (Ricarten for jobs 1-4/9, Pilai for jobs 5-8). Uses `WarpFieldNearPos`. |
| `WarpField(int FieldNum, int *mx, int *mz)` | 2040 | Loads primary + first-gate adjacent stages for field `FieldNum`; sets `*mx/*mz` to center (`cX/cZ * fONE`). |
| `WarpFieldNearPos(int FieldNum, int x, int z, int *mx, int *mz)` | 2063 | Like `WarpField` but calls `GetStartPoint(x,z,mx,mz)` instead of returning center. Also updates `lpCurPlayer->OnStageField`. |
| `WarpNextField(int *mx, int *mz)` | 2007 | Cycles through all fields in order (test/debug tool). |
| `WarpCustomField(int *mx, int *mz)` | 2022 | Warps to the custom test field (`sField[CustomField]`). Deletes both existing stages first. |
| `WarpStartField(int *mx, int *mz)` | 2091 | Warps to the character's starting field (same class logic as `StartField`). |
| `WarpStartField(int FieldNum, int *mx, int *mz)` | 2139 | Warps to a specific field's random start point. |
| `WarpPrisonField(int *mx, int *mz)` | 2124 | Warps to PK prison coordinates inside Ricarten. Currently unused (call sites commented out). |
| `WingWarpGate_Field(int dwFieldCode)` | 2167 | Arms wing-scroll warp to field `dwFieldCode`. Guards: `FieldLimitLevel_Table[dwFieldCode] <= Level`, player must be within `DIST_TRANSLEVEL_LOW` of `lpLastWarpField->PosWarpOut`. Plays `EFFECT_RETURN1`, sets `WingWarpField = dwFieldCode`, sets `dwWarpDelayTime = dwPlayTime - 1000` (effective 2-second cooldown). |
| `FieldMain(int x, int y, int z)` | 2153 | Called each client frame. Every 64 calls (`FieldCheckCount & 0x3F == 0`) calls `PlayNearGateField`. |
| `PlayNearGateField(sFIELD*, sFIELD*, int x, int y, int z)` | 1900 | Finds the nearest gate from either active stage and swaps an adjacent field into the free stage slot. Returns NULL if 0 or 2 candidates found. |
| `WarpField2(int Num)` | 2196 | Higher-level variant that also positions `lpCurPlayer`. For `FIELD_STATE_CASTLE` fields with start points, picks a random start point instead of center. |
| `WarpCastleField(int MasterClan, int *dx, int *dz)` | 2257 | Warps to Bless Castle (field 33). If `MasterClan` != 0, picks from `CastleMasterPos[11]` array; otherwise picks a random start point. |

After positioning the player, `WarpField2`, `WarpCastleField`, the wing-warp and
gate paths of `sFIELD::CheckWarpGate`, and the Bellatra warps in `SodScoreMain`
re-derive `OnStageField` from a floor probe. The same probe runs on game start
and restart (`playmain.cpp`), on revival and the periodic 64-tick check in
`character.cpp`, in the `netplay.cpp` warp/restart/position handlers and for a
newly received non-enemy actor (`ActorInfoMessages.cpp`, which also requires a
body model). Stage 1 is chosen only when stage 0 is loaded and reports
`CLIP_OUT` at the new position; with no stage 0 loaded, `OnStageField` stays -1
instead of depending on a stale or uninitialized probe result. `SodScoreMain` warps to a Hard Core room only when
`SodNextStageNum` indexes `rsHardCoreEventOpenPos` (rooms 0-6); other values do
not warp.

---

## Non-Obvious Conventions and Gotchas

1. **`AddGate` is bidirectional; `AddGate2` is not.** `AddGate(targetField, x,z,y)` calls
   `targetField->AddGate2((sFIELD*)&head, x,z,y)` to register the reverse. The `(sFIELD*)&head`
   idiom works because `head` is the first `DWORD` member of `sFIELD`, making `&head == this`.
   `AddGate2` does NOT recurse.

2. **`szName` holds the full prefixed path.** `sFIELD::szName` is e.g. `"field\forest\fore-3.ase"`.
   Server spawn files use only the basename; `SetFieldInfoPath` strips the directory prefix.

3. **`.spm` percentages are not normalized.** `rand() % PecetageCount` ranges over the raw sum.
   If entries total 85 instead of 100, only values 0–84 are possible. There is no normalization.

4. **`OpenInterval` formula has a special case for N=0 and N=1.** Both yield `OpenInterval=1`.
   For N>=2, `OpenInterval = (1<<N) - 1` (a bitmask). Spawn fires when `Counter & OpenInterval == 0`.
   Default before parsing: `0x7F` (every 128 ticks).

5. **`LimitMax` defaults to 10 post-parse.** `STG_AREA::LoadStage` at line 7773:
   `if (!rsMonsterList.LimitMax) rsMonsterList.LimitMax = 10;`. A `.spm` that sets
   `*최대동시출현수 0` still gets overridden to 10.

6. **`.spp` is mutable at runtime.** `SaveStartPoint` writes during runtime (e.g. admin
   `AddStartPoint`/`DeleteStartPoint` commands). Do not treat as purely read-only.

7. **`.spc` is read-only at runtime.** The live server only reads it at startup. `SaveCharInfoFixed`
   exists but is only invoked by the map editor.

8. **`WarpPrisonField` is currently disabled.** The only call site at `netplay.cpp:3274` is
   commented out. The prison warp feature does not fire in this build.

9. **`LoadStageFromField2` is a dead function.** Declared and defined, but never called from
   anywhere. Functionally identical to `LoadStageFromField`.

10. **`sHCORE_MONSTER::StartHour` is in minutes, not hours.** The field name is misleading.
    It is multiplied by `60*1000` ms (`svrEventSpawn.cpp:429`), making it a minute count.
    English config sets it to 10 → boss spawns 10 minutes after event start.

11. **`OpenCoreMonsters` ignores `InitCoreMonster`'s `perCount` cumulation.** The active spawn
    code uses hard-coded `rand()%100` thresholds (45/5/30/20). The `perCount` values in the
    `_sHCORE_MONSTER` structs and `InitCoreMonster`'s cumulation logic exist but are used only
    in the commented-out `OpenCoreMonsters` block (`svrEventSpawn.cpp:152-155`).

12. **`rsEVENT_CODE_SPAWN_FLAG = 0x200` tags event monsters.** Set in `smMonsterInfo.EventCode`.
    `FindEnemyCount()`, `FindBossCount()`, and `KillMonstersAll()` all filter by this flag.
    Boss identification additionally requires `wPlayClass[0] == MONSTER_CLASS_BOSS`.

13. **Start point semantics differ between client and server.** `sFIELD::StartPoint[]` (max 8
    entries, stored in `POINT.y` for Z) are player login/respawn positions. `STG_AREA::StartPoint[]`
    (max 200 entries, `STG_START_POINT.z` field) are monster spawn anchors from `.spp`. These
    are completely separate arrays with the same name; do not confuse them.

14. **Extend-server vs. main-server routing.** Fields with `PLAY_SERVER_CODE_EXTEND` are normally
    served by the "extend" process. `TRANS_SEVER_MAP` packets tell the client each field's server
    IP. When `smWsockServer == smWsockExtendServer` (single combined process), all EXTEND fields
    are re-tagged as USER at `InitField` time.

15. **`ReopenCount` countdown.** `REOPEN_COUNT_NUM = 256` ticks before a dead monster's slot is
    freed. Fixed-position spawns (`lprsFixedPoint != NULL`) use `256 * 32 = 8192` ticks before
    removal (much longer grace period).

16. **`AddWarpGate` signature note.** The declaration at `field.h:163` reads `(x, y, z, size, height)`
    but calling code and the implementation at `field.cpp:154` shows the second parameter is `z`
    (not `y`) in the gate position semantics. Coordinates are stored as `WarpGate[n].x`, `.y`, `.z`
    after `<< FLOATNS` shift.

---

## Cross-Links

- [`../data/npc-script-format.md`](../data/npc-script-format.md) — `.npc` file format; `.spc`
  binary records reference `.npc` files via `smCHAR_INFO::szModelName2`.
- [`../engine/smd-smb-format.md`](../engine/smd-smb-format.md) — Binary stage mesh format
  (`.smd`/`.smb`). The `.ase` files in `szName` are the raw stage geometry files read by
  `smSTAGE3D_ReadASE` (client) and `smSTAGE3D_ReadASE` (server for collision).
- [`../architecture/02-client-server-split.md`](../architecture/02-client-server-split.md) — Full
  `STG_AREA` field list, `rsPLAYINFO`, `TRANS_SEVER_MAP`, and build-configuration details.
- [`../data/spawn-and-drop-formats.md`](../data/spawn-and-drop-formats.md) — Drop table (`.zhoon`)
  format and item generation; complements the `.spm` monster configuration described here.
