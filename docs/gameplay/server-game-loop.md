# Server Game Loop & Area Simulation

## Purpose

This document describes the authoritative server simulation in Priston Tale Classic.  Every element of game-state that matters — monster positions, HP, deaths, item drops, buffs, spawn schedules, boss timers — is decided on the server.  The client only predicts movement and plays animations; the server holds truth.

The same `src/` tree compiles both the client (`game.exe`) and the server (`ServerRelease.exe`).  Server-only code is gated on the `_W_SERVER` preprocessor symbol.  This document covers only the `_W_SERVER` path.

Cross-links:
- [docs/networking/server-architecture.md](../networking/server-architecture.md) — connection lifecycle, packet dispatch, billing, party, anti-cheat
- [docs/gameplay/monsters-ai.md](monsters-ai.md) — per-character AI (`srAutoCharMain` / `smCHAR::Main`)
- [docs/data/spawn-and-drop-formats.md](../data/spawn-and-drop-formats.md) — `.spm` / `.spp` / `.spc` / `.inf` file formats

---

## Key Files

| File | Lines | Role |
|------|-------|------|
| `src/server/OnSever.cpp` | ~36 450 | All server logic: main loop `srPlayMain`, area tick `STG_AREA::Main`, spawn `STG_AREA::OpenMonster`, boss spawn `rsOpenBossMonster`, event timers `EventMonsterTime`, stage loader `srReadStage`, hardcore-event init `rsInitHardCoreEvent`, entire WndProc |
| `src/server/onserver.h` | ~500 | Shared declarations: `STG_AREA`, `STG_CHAR_INFO`, `STG_ITEMS`, `rsSTG_MONSTER_LIST`, `sHCORE_MONSTER`, field constants, extern globals |
| `src/network/transport/AreaServer.h` / `src/network/transport/AreaServer.cpp` | 11 / 329 | **Client-side only**: `AreaServer_ControlThread` manages which GameServer IP the client connects to for the two loaded stage fields.  Irrelevant to the server binary. |
| `src/app/config/fileread.h` / `src/app/config/fileread.cpp` | — | `DecodeOpenMonster` (parses `.spm`), `rsSTG_MONSTER_LIST`, `sBOSS_MONSTER`, `rsSTG_MONSTER` |

---

## Core Data Structures

### `STG_AREA` (declared `src/server/onserver.h:130`, constructor `OnSever.cpp:6358`)

One instance per loaded field.  The global array `StageArea[STAGE_AREA_MAX]` (max 64 entries, `onserver.h:230`) is allocated in `InitAll()` at `OnSever.cpp:11127` with `new STG_AREA[STAGE_AREA_MAX]`.  Index into this array equals the field's `FieldCode`.

```cpp
class STG_AREA {
public:
    DWORD        Head;                    // guard word
    smSTAGE3D   *lpStage;                 // terrain mesh (NULL if field not loaded)
    sFIELD      *lpField;                 // field descriptor (name, gates, events)

    char  szStartPointFile[64];           // path to .spp file
    char  szCharFixedFile[64];            // path to .spc file
    char  szCharMonsterFile[64];          // path to .spm file

    STG_START_POINT StartPoint[STG_START_POINT_MAX];   // 200 spawn-point records
    int   StartPointNearPlay[STG_START_POINT_MAX];     // players near each point
    int   StartPointMonCount[STG_START_POINT_MAX];     // monsters from each point
    int   StartPointCnt;
    int   StartPointLastOpenCount;
    DWORD dwStartPoint_OpenTime[STG_START_POINT_MAX];
    int   StartPointOpenCount;
    int   StartPointActiveCount;

    STG_ITEMS    StgItems[STG_ITEM_MAX];  // 1024 ground-item slots

    STG_CHAR_INFO *lpStageCharInfo;
    smTRNAS_PLAYERINFO TransCharFixed[FIX_CHAR_MAX];  // 100 fixed NPC placements (.spc)

    rsSTG_MONSTER_LIST rsMonsterList;     // spawn table loaded from .spm

    int  StgCharInfoCnt;
    int  ItemSettingCount;
    int  MonsterSettingCount;
    int  Counter;                         // tick counter; incremented every srAutoPlayMain call

    DWORD FieldNightDay;                  // last night/day state; used to detect transitions

    smCHAR *lpCharMonster[STG_MONSTER_MAX]; // 256 live monster pointers for this field
    int    MonsterCount;                  // current number of live monsters
    int    MonsterLastPoint;              // highest occupied index in lpCharMonster[]

    int    EvnMonster;                    // if TRUE, next OpenMonster call marks the char as event

    DWORD  Event_dwMonsterTime;           // timed event: deadline (dwPlayServTime)
    smCHAR_INFO *Event_lpChrMonster;      // timed event: monster type to inject
    int    Event_MonsterPercentage;       // timed event: per-spawn-tick probability (0–1000)

    DWORD  dwActiveMode;                  // bitmask: 1=has .spm, 2=has .spc
};
```

**Key constants** (all in `onserver.h`):
- `STAGE_AREA_MAX = 64` (`onserver.h:230`)
- `STG_MONSTER_MAX = 256` (`onserver.h:125`) — monster slots per area
- `STG_START_POINT_MAX = 200` (`onserver.h:75`) — spawn points per area
- `STG_ITEM_MAX = 1024` (`onserver.h:93`) — ground items per area
- `FIX_CHAR_MAX = 100` (`onserver.h:123`) — fixed NPC slots
- `REOPEN_COUNT_NUM = 256` (`OnSever.cpp:715`) — sleep-countdown for idle monsters
- `AUTOPLAYER_MAX = 2048` (`OnSever.cpp:685`) — total monster/NPC slots server-wide

### `rsSTG_MONSTER_LIST` (declared `src/app/config/fileread.h:45`)

Populated by `DecodeOpenMonster` from the `.spm` file.  Governs automatic spawning from `STG_AREA::Main`.

```cpp
struct rsSTG_MONSTER_LIST {
    rsSTG_MONSTER rsMonster[rsSTG_MONSTER_MAX];  // 50 monster type entries
    int  PecetageCount;     // sum of all OpenPercentage weights
    int  Counter;           // number of valid entries in rsMonster[]
    int  LimitMax;          // max simultaneous monsters (*최대동시출현수)
    int  OpenInterval;      // spawn-tick bitmask: spawn when (Counter & OpenInterval)==0
    int  OpenLimit;         // max monsters per spawn point (*출현수)
    DWORD dwIntervalTime;   // per-spawn-point cooldown in ms (*출현간격, second value)

    sBOSS_MONSTER sBossMonsters[rsBOSS_MONSTER_MAX]; // 16 boss entries (*출연자두목)
    int  BossMonsterCount;  // number of valid boss entries
};
```

### `sHCORE_MONSTER` (declared `src/server/onserver.h:345`)

Used by the Bellatra SoD hardcore event.

```cpp
struct sHCORE_MONSTER {
    _sHCORE_MONSTER hCoreMonster1;    // round monsters 1-4, chosen by cumulative perCount
    _sHCORE_MONSTER hCoreMonster2;
    _sHCORE_MONSTER hCoreMonster3;
    _sHCORE_MONSTER hCoreMonster4;
    _sHCORE_MONSTER hCoreMonsterBoss; // boss monster for this round
    int  PerCount;      // not read
    int  StartHour;     // game hour at which the round starts
    int  State;         // score threshold: the round is skipped when the best arena score is below it
    int  MaxMonster;    // monster cap per arena room
    int  DelayTime;     // seconds before the round's monsters start to spawn
};
```

---

## The Tick Engine

### The Main Loop and the Timer

`ServerWinMain` runs `InitAll` (through `SetupDefWindow`), then loops: `rsServerTick` runs the ticks that are due, every
waiting window message is dispatched, and `Priston::Platform::WaitMessageUntil` sleeps until the next tick is due or a
message arrives (on Windows a high-resolution waitable timer with `MsgWaitForMultipleObjectsEx`, in the SDL layer the
emulated queue with at most 10 ms waits). Each tick therefore starts at its time; before, the ticks ran from a 100 ms
`WM_TIMER`, about seven back to back, each starting on average 54 ms late (p95 104 ms). With one player, the server's
`game.log` over 60 s shows 4,287 ticks (71.4 a second, the same rate) starting on average 0.46 ms late, p95 0.71 ms.

`rsServerTick` sets `dwPlayServTime` (`OnSever.cpp`, declared extern in `onserver.h`), a `DWORD` millisecond timestamp
from `GetCurrentTime()` (Win32 `GetTickCount`), shuts the server down on its 49.7-day wrap (`dwOldTime > 0xFFFF0000 &&
dwPlayServTime < 0xFFFF` → `rsShutDown`, `RecordShutdownLog(50000)`), and calls `srPlayMain`. `dwPlayServTime` is the
authoritative clock throughout the codebase.  **No tick code reads the wall clock directly — everything compares against `dwPlayServTime`.** `srAutoPlayMain` sets `dwPlayTime` (the actors' clock, whose low bits also vary a monster's walk) from `dwPlayServTime`, and `STG_AREA::OpenMonster` takes a new monster's facing from it; both read `GetCurrentTime()` before, which within the catch-up loop's burst of ticks gave the same value. The simulation is therefore a function of `dwPlayServTime` and the `rand()` sequence, which the `server-tick` test relies on. `srGetRandomItem` (gold or an item for a drop) still reads the wall clock: it runs on kill packets between ticks.

`InitAll` still sets a 100 ms timer (`SetTimer( hwnd , 0 , 100 , NULL )`) for the slower periodic work:

```
WM_TIMER (every 100 ms)
├── DispatchLogSqlCompletions()
├── if (dwTimeCounter & 0x1FF) == 0            // every ~512 WM_TIMER ticks (~51 s)
│   ├── CheckLostTransThread()
│   ├── recount PlayerCount
│   ├── DisplayMessage()
│   ├── EventMonsterTime()                     // boss / BlessedCastle / event timers
│   ├── time(&tServerTime)
│   └── if (dwTimeCounter & 0xFFF) == 0        // every ~4096 ticks (~6.8 min)
│       └── bSql_RecordCurrency()
├── if (dwTimeCounter & 0x7) == 0              // every ~8 ticks (800 ms)
│   ├── smCheckWaitMessage()
│   └── if (dwTimeCounter & 0x3F) == 0         // every ~64 ticks (~6.4 s)
│       └── rsTimeRecData()
└── dwTimeCounter++
```

### `srPlayMain()` — The Tick Schedule

`srPlayMain` enters `cSerSection` and runs the ticks `rsTickSchedule` (`Priston::TickSchedule`,
`src/Server/TickSchedule.h`) finds due on `std::chrono::steady_clock`: one every 1000/70 ms (14 ms) from the first; the
clock is read again before each tick, so a late wake catches up; past 141 ticks in one call the schedule starts over
from the clock's time (the former `cnt > 70*2` cut); `Quit` stops it. Each tick:

```cpp
if (AutoPlayServer) srAutoPlayMain();   // monster AI + area ticks
srAutoTransPlay();                      // player position broadcast
rsChangeJob5QuestUpdate();              // tier-5 quest timers and the arena fighter's area
rsEliteQuestUpdate();                   // elite quest time limit (scans once the earliest is due)
rsUpdateTalaria();                      // Talaria expiry, told to its players (same)
if (LoginServer) srBillingMain();       // billing period checks
```

The schedule used `GetCurrentTime()` before, whose 15.6 ms steps would have made a 14 ms wake run ticks in uneven
pairs. `server-tick-schedule` checks one tick a wake at its time, the eight ticks of a wake 100 ms late with their
delays, the cut after 141 ticks, the clock read before each tick and the stop request.

**Key facts:**
- Target tick rate: **70 fps** (14 ms/tick).
- All game-state mutation is wrapped in `cSerSection` (`EnterCriticalSection` / `LeaveCriticalSection`), the single global critical section.
- `AutoPlayServer` is set from `rsServerConfig.AutoPlayer` at `InitAll`.  When false, monster AI ticks do not run (pure relay-server mode).
- Every tick feeds `rsTickMetrics` (`Priston::ServerTickMetrics`, `src/Server/TickMetrics.h`): how late it started
  against its scheduled time, the whole tick, and `srAutoPlayMain` and `srAutoTransPlay` within it; the WndProc adds
  each `RecvMessage` (`SWM_RECVSUCCESS`), which runs between ticks on the same thread. Every 60 s
  (`kTickReportSeconds`) `game.log` gets `Server ticks over <s> s:` and one line per kind with the count, mean, p50,
  p95, p99 and max in milliseconds (nearest-rank percentiles), and the windows start over.

---

## Per-Tick Update Order

Within each iteration of the frame-skip loop, the order is:

### 1. `srAutoPlayMain()` — Monster AI & Area Ticks (`OnSever.cpp:9719`)

```cpp
int srAutoPlayMain()
{
    dwPlayTime = GetCurrentTime();                   // local timing reference

    if ((srAutoPlayCount & 3) == 0) {               // run AI every 4th tick (~17.5 ms)
        for (ChrCnt = 0; ChrCnt < AUTOPLAYER_MAX; ChrCnt++) {
            if (chrAutoPlayer[ChrCnt].Flag) {
                if (chrAutoPlayer[ChrCnt].NearPlayCount ||
                    chrAutoPlayer[ChrCnt].MotionInfo->State == CHRMOTION_STATE_DEAD ||
                    chrAutoPlayer[ChrCnt].smMonsterInfo.EventCode) {
                    srAutoCharMain(&chrAutoPlayer[ChrCnt]);   // AI tick
                    chrAutoPlayer[ChrCnt].NearPlayCount--;
                } else {
                    // idle monster: decrement ReopenCount; remove when ≤ 0
                    lpActiveChar->ReopenCount--;
                    if (lpActiveChar->ReopenCount <= 0) {
                        lpActiveChar->Close();
                        ((STG_AREA *)lpActiveChar->lpExt1)->MonsterCount--;
                        ((STG_AREA *)lpActiveChar->lpExt1)->DeleteMonTable(lpActiveChar);
                    }
                }
            }
        }
    }

    srAutoPlayCount++;

    for (cnt = 0; cnt < STAGE_AREA_MAX; cnt++) {     // area ticks every tick
        if (StageArea[cnt].lpStage) {
            StageArea[cnt].Main();
        }
    }

    if ((srAutoPlayCount & 0x3FF) == 0) {            // every 1024 AI ticks (~14 s)
        dwServ_GameTimeHour = GetGameTimeHour();
        dwServ_NightDay = (day/night check);
    }

    return TRUE;
}
```

**Monster AI gate**: `(srAutoPlayCount & 3) == 0` — AI runs every fourth game tick (approximately every 56 ms at 70 fps).  The `NearPlayCount` field on the `smCHAR` struct tracks whether any player is near the monster.  `srTransPlayData` sets `NearPlayCount = 256` for each monster it transmits; `srAutoPlayMain` decrements it each AI cycle, so monsters whose countdown reaches zero enter sleep mode after roughly 256 AI cycles with no nearby player.

**Area tick**: Every tick (not just every 4th), `StageArea[cnt].Main()` is called for each loaded area.  See below.

**Day/night recalculation**: Every 1024 AI-tick-group calls (`~14 seconds real time`) the in-game hour is recomputed from wall-clock time.

### 2. `srAutoTransPlay()` — Player State Broadcast (`OnSever.cpp:10298`)

Called every tick.  Iterates `rsPlayInfo[CONNECTMAX]` in interleaved stripes to spread load:

- **AutoPlayServer path** (monster server): stride 0x40 (64 slots), start = `srAutoTransCounter & 0x3F`.  Calls `srTransPlayData()` (sends nearby monster states) and `rsSendGameServerExp()` (at most every 60 s per player while `spEXP_Out > 0`, sends the masked 64-bit EXP total in a `TRANS_CHECK_EXPDATA` to the data server, relayed through the client; see [networking/packets-anticheat-control.md](../networking/packets-anticheat-control.md)).
- **UserPlayServer path** (relay server): stride 0x20 (32 slots), start = `srAutoTransCounter & 0x1F`.  Calls `srTransPlayUserData()` (sends nearby player states).

Players with `(dwPlayServTime - dwLastRecvTime) >= OVER_TRANS_TIME (1500 ms)` are skipped — their connection is timed out.

`srAutoTransCounter` is incremented each call, producing a rotating start offset that ensures all players are served evenly across 64 ticks (~910 ms).

### 3. `srBillingMain()` — Billing Period Check

Called only when `LoginServer == TRUE` (per configuration).  Checks play-time billing and disconnects expired sessions.

---

## Area Simulation: `STG_AREA::Main()` (`OnSever.cpp:7410`)

Called every game tick for each loaded area.  This is the area simulation heartbeat.  `Counter` is incremented at the top of each call.

### Step-by-step Logic

```
Counter++

if chrMonsterCnt > 0
   AND MonsterCount < rsMonsterList.LimitMax
   AND (Counter & rsMonsterList.OpenInterval) == 0
   AND (field is not a nightmare field OR it is currently night):
    → weighted random select from rsMonsterList
    → apply event-monster overrides (see event injection below)
    → OpenMonster(&StgCharInfo, gGroup)     // spawn 1–N monsters

switch (Counter & 0x1FF):
    case 0x80: SendStartPointFlag()         // refresh player-near-point counts every 512 ticks
    case 0xC0: SendStgItems()               // re-broadcast ground items every 512 ticks

ExpireItems(dwPlayServTime)  // once the earliest dwLoseTime is due: expire ground items up to ItemSlotsUsed

if Event_HardCore && lpField->FieldCode == rsSOD_FIELD (30)
   AND (Counter & 0x3F) == 0:
    → rsHardCoreEvent_OpenMonster(this, …)  // hardcore SoD event pulse

if lpField->FieldCode == rsCASTLE_FIELD (33):
    → rsMain_CombatCastle()                 // Bless Castle logic

if FieldNightDay != dwServ_NightDay:
    → handle nightmare-field NPC-to-monster or monster-to-NPC transformation
    FieldNightDay = dwServ_NightDay
```

### Spawn Interval Formula

The `.spm` field `*출현간격 N` encodes `OpenInterval = (1 << N) - 1`.  The check `(Counter & OpenInterval) == 0` fires when `Counter` is a multiple of `1 << N`.  Examples:

| N | OpenInterval | Spawn period (ticks) | Spawn period (real, ~70 fps) |
|---|-------------|----------------------|------------------------------|
| 0 | 0 | every tick | ~14 ms |
| 1 | 1 | every 2 ticks | ~28 ms |
| 5 | 31 | every 32 ticks | ~457 ms |
| 7 | 127 | every 128 ticks | ~1.8 s (default) |

(See `src/app/config/fileread.cpp:5477` and `docs/data/spawn-and-drop-formats.md` for full parser details.)

Default `OpenInterval = 0x7F` (127) is set before parsing (`fileread.cpp:5396`).

### Event-Monster Injection (Inside `STG_AREA::Main`)

After selecting the base monster type from the `.spm` table, the code checks a series of server-config event flags in priority order.  Each check has a per-1000-tick probability:

| Config field | Sound code matched | Priority |
|---|---|---|
| `Event_dwMonsterTime > dwPlayServTime && Event_MonsterPercentage` | `Event_lpChrMonster` | 1st — timed area event |
| `rsServerConfig.Event_Child` | `snCHAR_SOUND_HOBGOBLIN` (forests) or random hammer monster | 2nd |
| `rsServerConfig.Event_MorifSheltom` | `snCHAR_SOUND_NPC_MORIF`, Level 60 | 3rd |
| `rsServerConfig.Event_WorldCup` | `snCHAR_SOUND_WORLDCUP` | 4th |
| `rsServerConfig.Event_MollyWolf` | `snCHAR_SOUND_NPC_MOLLYWOLF` | 5th |
| `rsServerConfig.Event_Ghost` | `snCHAR_SOUND_MRGHOST`, `MONSTER_CLASS_GHOST` | 6th |
| `rsServerConfig.Event_SantaGoblin` | `snCHAR_SOUND_HOBGOBLIN`, Level 60 | 7th |
| `rsServerConfig.Event_SummerChicken` | `snCHAR_SOUND_RABIE`, Level ≥ 10 | 8th |
| `rsServerConfig.Event_WarerMelonMonster` | `snCHAR_SOUND_WATERMELON` | 9th (per 10 000) |
| `rsServerConfig.Event_Chichen_Day` | `snCHAR_SOUND_BEBECHICK` | 10th |

The first match overwrites `StgCharInfo.smCharInfo` with the event monster's data and sets `gGroup = 1`.

---

## Monster Spawn Lifecycle: `STG_AREA::OpenMonster` (`OnSever.cpp:7143`)

**Caller:** `STG_AREA::Main()`, `rsOpenBossMonster()`, `rsHardCoreEvent_OpenMonster()`, the kill-triggered summons (`rsOpenKilledMonsterSummons()`), skill-summoned monsters, event monsters.

**Signature:**
```cpp
smCHAR *STG_AREA::OpenMonster( STG_CHAR_INFO *lpStgCharInfo, int gGroup );
```
`gGroup` is the group size (1 to N, from `smCHAR_MONSTER_INFO::GenerateGroup`); first monster is placed at a free spawn point, additional group members are placed nearby.

**Sequence:**

1. `srFindEmptyChar()` — scan `chrAutoPlayer[AUTOPLAYER_MAX]` for a slot with `Flag == 0`.  Returns NULL if all 2048 slots are full.
2. `SetStartPosChar(lpChar)` — find a free spawn point in `StartPoint[]` that does not already have `StartPointMonCount >= OpenLimit`.  Sets `lpChar->pX/pY/pZ` from the spawn-point coordinates.  Returns FALSE if no point available.
3. Copy `smCharInfo` and `smMonsterInfo` from `lpStgCharInfo`.
4. Set `lpChar->lpExt1 = &Head` (back-pointer to the owning `STG_AREA`).
5. Set `lpChar->ActionPattern = 5` (monster AI pattern).
6. Set `lpChar->dwObjectSerial = GetNewObjectSerial()`.
7. Set `lpChar->DistAroundDbl = (64*20)^2` — the monster's aggro radius.
8. **ReopenCount** init:
   - If `lprsFixedPoint != NULL` (boss fixed-position spawn): `ReopenCount = REOPEN_COUNT_NUM * 32` = 8192
   - Otherwise: `ReopenCount = REOPEN_COUNT_NUM` = 256
   - When the counter reaches zero in `srAutoPlayMain`, the idle monster is removed from the world.
9. `lpChar->dwLastTransTime = dwPlayServTime` — prevents immediate stale timeout.
10. `AddMonTable(lpChar)` — writes the pointer into `lpCharMonster[]` and increments `MonsterLastPoint`.
11. Apply damage/defense event modifiers (damage off event, defense off event) by scaling `Attack_Damage` and `Defence` at spawn time.
12. For boss monsters (`snCHAR_SOUND_DEATHKNIGHT`, `snCHAR_SOUND_KELVEZU`, `snCHAR_SOUND_MOKOVA`): set `UseObject_VirtualLife` from `PotionCount` (virtual HP bar segments).
13. Set `lpChar->SetMotionFromCode(CHRMOTION_STATE_WALK)` and `TargetMoveCount = 2`.
14. `MonsterCount++`
15. For `gGroup > 1`: repeat steps 1–14 for each additional group member using `SetStartPosNearChar` for positioning.

**Monster death / despawn loop (in `srAutoPlayMain`):**
When `ReopenCount <= 0` and the monster is alive but has no nearby players:
```cpp
lpActiveChar->Close();
((STG_AREA *)lpActiveChar->lpExt1)->MonsterCount--;
((STG_AREA *)lpActiveChar->lpExt1)->DeleteMonTable(lpActiveChar);
```
When a monster dies (CHRMOTION_STATE_DEAD), the dead-body countdown is managed by `smCHAR::Main` in the character AI (`FrameCounter > 128`).  After death the slot is reclaimed by setting `Flag = 0` in `smCHAR::Close`.

---

## Boss Monster Timer: `EventMonsterTime()` (`OnSever.cpp:6036`)

Called every ~51 seconds (every 512 `WM_TIMER` cycles) from the `WM_TIMER` handler at `OnSever.cpp:26626`.

**Purpose:** Time-of-day boss spawning for each area's boss entries (`sBossMonsters[]` from `.spm` `*출연자두목` lines).

**Boss window:**
- `OpenBossTimeMin` is set randomly to a minute in `[1, 46]` each day at midnight (`rand()%45 + 1`, `OnSever.cpp:6306`).
- Boss check fires when `st.wMinute == OpenBossTimeMin` AND the cooldown `(dwEventBossMonterTime + 60000*10) < dwPlayServTime` (10-minute minimum gap).
- For each loaded area, for each `sBossMonster` entry, if the current wall-clock `wHour` matches any entry in `bOpenTime[]`, `rsOpenBossMonster(&StageArea[cnt], &sBossMonsters[cnt2])` is called.
- `EventBossMonsterFlag` prevents re-triggering within the same minute.
- At the next `EventMonsterTime` call where `st.wMinute != OpenBossTimeMin`, the flag resets.

**Additional responsibilities in `EventMonsterTime`:**
- Compute `rsHardCoreEventMode` (SoD / Bellatra event on/off window): always `TRUE` when `rsServerConfig.Event_HardCore == 2`; otherwise `TRUE` only while the server's local hour is 00–05 or 12–17.
- Compute `rsDamgeOffEvent`, `rsDamgeOffEvent1/2`, `rsDefenseOffEvent` from server config.
- Handle `rsBLESSCASTLE_TAX_TIME` hour transition for castle tax.
- Trigger Bless Castle start if `rsServerConfig.BlessCastleMode` and time matches.

---

## Boss Spawn: `rsOpenBossMonster()` (`OnSever.cpp:17495`)

```cpp
int rsOpenBossMonster( STG_AREA *lpStgArea, sBOSS_MONSTER *lpBossMonster )
```

Special cases by `MasterMonster->dwCharSoundCode`:

| Sound code | Field check | Behaviour |
|---|---|---|
| `snCHAR_SOUND_BABEL` | `rsBABEL_FIELD=27` or secondary field | Fixed position (50172, 13193) for area 27, (37086, 26425) for others; `BabelPlayField` = FieldCode; existing monsters stunned 8 s (`PlayStunCount = 16*8`); `dwBabelPlayTime` gate checked — returns FALSE if already active |
| `snCHAR_SOUND_DEATHKNIGHT` | field 31 | Fixed position (34042, 36709) |
| `snCHAR_SOUND_KELVEZU` | `rsKELVEZU_FIELD=36` | Fixed position (33023, 52608) |
| `snCHAR_SOUND_MOKOVA` | `rsMOKOVA_FIELD=38` | Fixed position (-12057, 13225) |
| `snCHAR_SOUND_FURY` | field 42 (Dun-6a, Cursed Temple 3F) | Fixed position (-872, -45168) |

After setting `lprsFixedPoint`, calls `lpStgArea->OpenMonster(&StgCharInfo, 0)` for the master, then `OpenMonster` with `SlaveCount` for slaves.  The master `smCHAR` receives `lpAttackDamageList` (an `ATTACK_DAMAGE_LIST[ATTACK_DAMAGE_LIST_MAX]` array) for damage tracking.

**`BabelPlayField` anti-duplicate guard (`OnSever.cpp:17507`):**
```cpp
if (dwBabelPlayTime > dwPlayServTime) return FALSE;
```
`dwBabelPlayTime` is set externally (when Babel dies or times out).  While it exceeds `dwPlayServTime`, no second Babel may spawn.  Clients in `lpPlayInfo->Position.Area == BabelPlayField` also receive the Babel field code via a special packet (`OnSever.cpp:9931`).

---

## Hardcore / SoD Event: `rsInitHardCoreEvent()` (`OnSever.cpp:4337`)

Called once from `InitMonster()` (`OnSever.cpp:1633`).

Walks three hardcoded `sHCORE_MONSTER` arrays (`sHCoreEvent1`, `sHCoreEvent2`, `sHCoreEvent3` — the three SoD round types), resolving monster name strings against `chrMonsterList[]` to populate `lpCharInfo` pointers.  Accumulates cumulative `perCount` for weighted random selection.  Also initialises SoD scoring structures and the `rsSoD_StartCode` value.

After server start, `rsOpen_SODConfig()` (`OnSever.cpp:4506`) may reload these from `Bellatra/bellatra.ini`, overriding the hardcoded arrays.

The `rsHardCoreEvent_OpenMonster` function called inside `STG_AREA::Main` (for field 30 every 64 area ticks, `OnSever.cpp:6632`) spawns waves from the current SoD round's monster table.

---

## Area Partitioning and Field Mapping

### `srReadStage()` (`OnSever.cpp:8098`)

Called from `InitAll()` at `OnSever.cpp:11128`.  Iterates `sField[0..FIELD_MAX-1]` in order; for each non-empty `sField[cnt].szName`, calls `StageArea[cnt].LoadStage(sField[cnt].szName)` and sets `StageArea[cnt].lpField = &sField[cnt]`.  The loop stops at the first `sField[cnt].szName[0] == 0`.  `cnt` is the array index which equals the field's `FieldCode`.

### `STG_AREA::LoadStage()` (`OnSever.cpp:7745`)

1. `new smSTAGE3D` + `smSTAGE3D_ReadASE(szFile, lpStage)` — loads terrain mesh.
2. `SetFieldInfoPath(szStartPointFile, szFile, "spp")` + `LoadStartPoint(szStartPointFile)` — reads binary array of `STG_START_POINT` records.
3. `SetFieldInfoPath(szCharFixedFile, szFile, "spc")` + `LoadCharInfoFixed(szCharFixedFile)` — reads `smTRNAS_PLAYERINFO[FIX_CHAR_MAX]`, then `OpenNpc()` for each entry.  Sets `dwActiveMode |= 2`.
4. `SetFieldInfoPath(szCharMonsterFile, szFile, "spm")` + `DecodeOpenMonster(szCharMonsterFile, &rsMonsterList, chrMonsterList, chrMonsterCnt)` — fills `rsMonsterList` from the text spawn-config file.
5. If `rsMonsterList.LimitMax == 0`, forces it to 10.

### `FindStageField(int x, int z)` (`OnSever.cpp:8079`)

Linear scan of `StageArea[0..63]`.  For each area with `lpStage != NULL`, calls `lpStage->GetHeight(x, z)`.  Returns the first area whose terrain mesh returns a positive height at the given XZ coordinate.  This is O(64) and called frequently when routing packets (kill events, item drops, etc.).

**Gotcha:** If two field meshes overlap at the same XZ coordinate, the lower-indexed field wins.  This is the server-side field boundary mechanism; there is no explicit region-of-interest table.

---

## Ground-Item Expiry

Managed inside `STG_AREA::Main()`.  Two expiry windows (`OnSever.cpp:6625–6632`):

- `STG_ITEM_WAIT_TIME = 1000 * 60 * 3` (3 minutes) — default for most items.
- `STG_ITEM_WAIT_TIME_LOW = 1000 * 90` (90 seconds) — potions (`sinGG1`, `sinPL1`, `sinPS1`).

Both are set in `STG_AREA::AddItem()` (`OnSever.cpp:6621–6634`).  `STG_AREA::ExpireItems()`, called from `Main()`, zeroes `StgItems[cnt].state` when `dwLoseTime < dwPlayServTime`;
it runs only once the earliest `dwLoseTime` is due and scans only the slots up to `ItemSlotsUsed`.

`rsEliteQuestUpdate()` and `rsUpdateTalaria()` work the same way: each keeps the earliest pending deadline in a
`Priston::NextDeadline` (`src/Server/NextDeadline.h`), fed where the deadline is set (`SetDeadline` in
`EliteQuestServer.cpp`, the Talaria cast in `rsRecvProcessSkill`), and scans the players only when it is due, taking
the next earliest from the scan. `rsChangeJob5QuestUpdate()` still visits every player each tick: the arena fight is
lost as soon as the fighter leaves the arena field, which is watched every tick.

---

## Day/Night Transition

Inside `srAutoPlayMain`, every 1024 AI ticks (~14 s), `GetGameTimeHour()` computes the in-game hour and updates `dwServ_GameTimeHour` and `dwServ_NightDay` (`OnSever.cpp:9767–9773`).

Inside `STG_AREA::Main()`, when `FieldNightDay != dwServ_NightDay`:
- **Nightmare fields** (`FIELD_EVENT_NIGHTMARE` flag on `sFIELD::FieldEvent`): at night, NPC characters transform into monsters by overwriting their `smCharInfo` with `chrNpcMonsterInfo` and setting `ActionPattern = 5`.  At dawn, the reverse: event monsters are killed, NPCs are re-opened from `TransCharFixed[]`.
- **Village field 3**: calls `rsCloseEventMonster(100)` / `rsOpenEventMonster(100, ...)` at night, reverses at dawn.
- `FieldNightDay` is updated to match `dwServ_NightDay` after handling.

---

## Load Distribution

### Per-tick cost estimate

| Phase | Per-tick work | Frequency |
|-------|---------------|-----------|
| Monster AI (`srAutoCharMain`) | O(active monsters) | 1 in 4 game ticks |
| Area ticks (`STG_AREA::Main`) | O(64) areas, each O(1) + `OpenMonster` occasionally | Every tick |
| Player broadcast (`srAutoTransPlay`) | O(1024/64) = 16 players per tick | Every tick |
| Item expiry | O(1024 items × 64 areas) amortized | Inside area tick |

### Critical-section pressure

`cSerSection` wraps the entire `srPlayMain()` call, including all monster AI, area ticks, and player broadcasts.  Network receives (`RecvPlayData` in `netplay.cpp`) also enter `cSerSection` when dispatching to game-state handlers.  There is no finer-grained locking: the server is effectively single-threaded for game logic.  The SQL logging thread uses its own `cLogSqlSection`.

### Why the simulation stays on one thread

The game logic draws from the C runtime's `rand()`: about 105 calls in `OnSever.cpp` and others in 21 more server and
game files (spawn choice and position, drops, damage and skill rolls, monster AI). What a tick produces depends on the
order in which these calls take their draws, and that order is part of the frozen gameplay rules: `server-tick` hashes
the next draws after its ticks. Spreading areas or monsters over threads would change which draw each one gets; and
the MSVC runtime keeps `rand()`'s state per thread, seeded only on the thread that calls `srand` (the main one, at
start), so a worker would draw from its own stream starting at the default seed every time it is created. Running the
simulation in parallel would first need random streams of its own for each area, which changes the outcomes and is a
gameplay decision, not an optimization. The cost does not ask for it either: in `server-tick`'s larger case (300
players, 768 monsters) the AI pass is about 0.6 Mcycles a tick, a fraction of the 14 ms tick. Work that draws nothing
and shares no game state runs off the main thread instead: the transport's workers, the login checks, the file and
SQL writes.

### Occupied slots

The full scans of the player and monster arrays visit only occupied slots, in slot order, through the bitmaps
`rsPlayerSlots` (players with a socket) and `rsMonsterSlots` (monsters with a `Flag`) (`ActorSlots`,
[character system](character-system.md)). A scan is converted only when the slot's socket or `Flag` is a condition of
every effect in its body; scans that also act on free slots (the connection's free-slot search, the Talaria expiry, the
shutdown notices, initialization) keep visiting every slot. The broadcast rings of `srTransPlayData` (monsters) and
`srTransPlayUserData` (players), which resume from each player's cursor and wrap, walk the occupied slots around the
ring (`NextRingSlot`); the player ring also stops at position `CONNECTMAX`, where a lap's packet count is rolled over
whatever that slot holds, and both leave the cursor where the full walk would.

`server-tick` (`tests/ServerTickTests.cpp`, in `PristonServerItemUseTests --server-tick`, working directory
`tests/assets_test/Server`) runs the fore-3 field with 8 players and 90 monsters, and three copies of it with 300 players
and 768 monsters, for 900 ticks of `srAutoPlayMain` and `srAutoTransPlay` with the server clock advancing 14 ms a tick,
the players walking between spawn points; it requires the hash of every monster's position, motion, life, target and
wake counter, every player's broadcast cursors and target, and the next `rand()` draws that the code gave before the
bitmaps. `--benchmark` prints each case's mean per tick. In the larger case the minimum of five runs took the broadcast
from 66.6 to 27.0 Mcycles over the 1,800 ticks and the target search from 45.7 to 42.4 (its cost is the occupied
players, not the free slots). The AI pass itself (about 1,100 Mcycles) is the monsters' `Main`: about two thirds
`Stage::CheckNextMove` against the field's faces and a fifth `Serv_CheckOtherPlayPosi`, the scan of the area's monster
table for overlap (one cache miss per `smCHAR`, about 1 microsecond a call). A spatial grid for the target search would
save at most its 4% of the pass; prefetching the table's monsters eight ahead stayed within the noise (minimum 141
against 156 Mcycles); and a mirror of the monsters' positions for the overlap scan must follow every write of `pX`,
`pY` and `pZ` (about 74 sites shared with the client) to keep the first monster it finds, a game rule, exactly the same,
so none of them is in place.

`srFindCharFromSerial` (a monster by serial, on every attack packet) first tries the slot the serial was last found in,
checked against that slot's `Flag` and serial: a live monster's serial is its own (`GetNewObjectSerial`'s 28-bit count;
`rsCharChanger` and the nightmare NPC change keep a monster's serial in its slot), so a slot that still holds it is the
one the scan would find. A serial no live monster holds still costs the scan. With 768 monsters and a quarter of the
serials missing, a lookup went from 3.3-4.9 to 0.87 microseconds; `server-tick` checks every live monster's lookup,
twice, against a scan, and that a monster that left its slot is no longer found. Player lookups by serial or name keep
their scans (0.68 microseconds with 300 players): two connected slots can share a serial (a reconnection copies the
session before the old socket closes, and a client reports its own serial), and the scan returns the lower one.
Free-slot searches take the lowest free slot from the bitmap (`NextFree`).

### AutoPlayer slots

`AUTOPLAYER_MAX = 2048` (`OnSever.cpp:685`).  Monsters and NPC are all stored in `chrAutoPlayer[]`.  If all 2048 slots are occupied, `srFindEmptyChar()` returns NULL and `OpenMonster` silently fails to spawn.  Operators should tune `LimitMax` in `.spm` files to stay well below this ceiling accounting for all loaded areas.

---

## Anti-cheat and Edge-case Notes

- **REOPEN_COUNT_NUM guard**: Monsters not near any player are given `ReopenCount = 256` ticks of grace.  If still idle after 256 AI cycles (~14 seconds), they self-remove.  Boss-fixed-position monsters get `ReopenCount * 32 = 8192` (~7.5 minutes).  This prevents dead-zone monster accumulation.
- **Babel duplicate guard**: `dwBabelPlayTime > dwPlayServTime` at `OnSever.cpp:17507` ensures only one Babel is alive at a time globally.  A bug where `dwBabelPlayTime` is set to a past time would allow duplicate Babel spawns.
- **`STG_AREA::Main` nightmare-guard**: Monsters only spawn if `lpField->FieldEvent != FIELD_EVENT_NIGHTMARE || FieldNightDay`.  Without the OR, monsters would spawn on nightmare fields even during daytime when only NPCs should exist.
- **Boss minute randomisation**: `OpenBossTimeMin = (rand()%45)+1` resets at midnight.  Since `EventMonsterTime` runs every ~51 seconds and checks `st.wMinute == OpenBossTimeMin`, the boss spawns within approximately one minute of `OpenBossTimeMin`.  The 10-minute cooldown (`dwEventBossMonterTime + 60*1000*10`) prevents back-to-back spawns from different boss entries in the same area triggering multiple times within a short window.
- **Timer overflow shutdown**: If `dwOldTime > 0xFFFF0000` and `dwPlayServTime < 0xFFFF` (32-bit millisecond rollover after ~49.7 days), `rsShutDown()` is called automatically (`OnSever.cpp:26596`).
- **`FindStageField` height check**: Uses `lpStage->GetHeight(x, z) > 0` as the area-membership test.  Areas with entirely flat zero-height terrain (e.g., underground zones) would always fail this check.  Use the `lpField->FieldCode` index directly when the area is already known.
- **Item slot overflow**: `STG_AREA::AddItem` has a two-pass fallback: first pass looks for an empty slot (`state == 0`); second pass evicts the lowest-priority item (`Level == 0`, i.e., non-priority).  If both passes fail, `rsItemBuffOverCount++` is incremented (an observable debug counter) and `NULL` is returned — the item is silently lost.  This can happen if 1024 items accumulate without players picking them up.

---

## Cross-links

- [docs/networking/server-architecture.md](../networking/server-architecture.md) — timer setup, `srPlayMain`, connection lifecycle, `cSerSection`, party, anti-cheat
- [docs/gameplay/monsters-ai.md](monsters-ai.md) — `srAutoCharMain` / `smCHAR::Main` per-character AI (aggro, movement, attack, death)
- [docs/data/spawn-and-drop-formats.md](../data/spawn-and-drop-formats.md) — `.spm`/`.spp`/`.spc` file formats, `DecodeOpenMonster`, drop-table encoding
- [docs/gameplay/combat-damage.md](combat-damage.md) — `rsRecvAttackData`, damage packets, `dwBabelPlayTime` interaction
- [docs/gameplay/skills.md](skills.md) — `OpenMonsterFromSkill` which also calls `STG_AREA::OpenMonster`
- [docs/gameplay/character-system.md](character-system.md) — `smCHAR` struct, `ActionPattern`, `ReopenCount`, `NearPlayCount`, `lpExt1`
