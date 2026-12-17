# Quests & NPCs

## Purpose

This document describes the complete quest system and NPC interaction pipeline for Priston Tale Classic. The codebase supports two distinct quest subsystems — "sinQuest" (job-change and level milestone quests, endgame) and "HaQuest" (tutorial/elementary quests for levels 1–39, plus the 100LV Fury of Phantom quest) — both driven from entirely client-side state machines. The server plays a narrowly scoped role: it validates the client's quest state, issues item rewards, and spawns boss NPCs for arena battles. NPCs are defined by `.npc` script files loaded at server startup; the `wPlayClass[0]` field in those scripts is repurposed as a quest-dispatch code that the client and server both use to route NPC interactions to the correct quest handler.

---

## Key Files

| File | Role |
|---|---|
| `src/game/quests/sinQuest.h` | Struct definitions, monster ID constants, quest code defines, and extern declarations for the sinQuest subsystem |
| `src/game/quests/sinQuest.cpp` | Client-side state machines: `sinLoadQuest`, `sinSaveQuest`, `sinCheckLevelQuest*`, `sinBattleNpcResult`, `sinCompleteChangeJob4` |
| `src/game/quests/HaQuest.h` | Struct definitions and constants for the HaQuest subsystem (elementary + Fury of Phantom); defines `cHaQuest` class |
| `src/game/quests/HaQuest.cpp` | `cHaQuest` class methods: elementary state machines A–G, Fury of Phantom 13-state machine; free function `HaCheckQuestNpc()` at line 587 |
| `src/game/quests/HaQuestBoard.h` | Quest board UI: `SetQuestBoard()` populates active and completed quest UI entries |
| `src/game/quests/sinHaQuest.h` / `src/game/quests/sinHaQuest.cpp` | Near-empty stub class; do not confuse with `src/sinbaram/HaQuest.*` — all logic is in the sinbaram directory |
| `src/server/svrHaQuest.h` | **Not a real header.** A raw switch-case code fragment `#include`d inside `rsGetQuestCommand()` in `OnSever.cpp:13093`. Issues item and money rewards for every Ha-quest step. |
| `src/server/OnSever.cpp` | `rsProcessQuest()` (line 13023), `rsGetQuestCommand()` (line 13059), `OpenMonster_QuestArena()` (line 3712), `rsPutItem()` (line 18079), `srLinkNpcItem()` (line 2155); dispatcher at line 25675 |
| `src/server/Svr_Damge.cpp` | `rsRecvAttackData_Old()` (line 96): handles the NPC "click-attack" on the server; dispatches to `rsProcessQuest()` and every other NPC service |
| `src/app/playmain.cpp` | Client NPC click handler (~line 2456): switch on `wPlayClass[0]` dispatches to sinQuest functions; then always calls `HaCheckQuestNpc(wPlayClass[0])` at line 2500 |
| `src/network/dispatch/netplay.cpp` | `SendQuestCommandToServer()` (line 12336), `Start_QuestArena()` (line 12367), `smTRANSCODE_QUEST_MESSAGE` handler (line 3710) |
| `src/network/protocol/smPacket.h` | `smCHAR_MONSTER_INFO`, `smTRANS_COMMAND`, quest packet codes |
| `src/persistence/characters/record.h` / `src/persistence/characters/record.cpp` | `sGAME_SAVE_INFO`, `sQUEST_INFO`, `sLAST_QUEST_INFO`, skill-point calculation from quest bitmasks |
| `src/server/onserver.h` | `QUEST_ARENA_FIELD=32`, `QUEST_ARENA_NPC_POS_X=22091*fONE`, `QUEST_ARENA_NPC_POS_Z=9673*fONE` |
| `bin/Server/GameServer/NPC/*.npc` | NPC script data files (81 total, EUC-KR encoded) |
| `docs/data/npc-script-format.md` | **Cross-reference**: comprehensive field-by-field coverage of the `.npc` file format and parser |

---

## Two Quest Subsystems

### sinQuest: Job-Change and Level Milestone Quests

Defined in `src/game/quests/sinQuest.h`. Covers:

- **Job-change quests** for 2nd, 3rd, and 4th job transitions
- **Level milestone quests** at levels 30, 55 (two branches), 70, 80, 85, 90, and secondary chains at 80 and 90

Quest codes (verified from `src/game/quests/sinQuest.h:85-102`):

```
SIN_QUEST_CODE_CHANGEJOB        = 0x0001   // 2nd job (Tempskron branch, first NPC contact)
SIN_QUEST_CODE_CHANGEJOB2_NPC_M = 0x0002   // 2nd job (Morayion branch NPC)
SIN_QUEST_CODE_CHANGEJOB2_NPC_D = 0x0003   // 2nd job (Tempskron branch NPC)
SIN_QUEST_CODE_CHANGEJOB3       = 0x0004   // 3rd job
SIN_QUEST_CODE_CHANGEJOB4       = 0x0010   // 4th job (boss battle)
SIN_QUEST_CODE_CHANGEJOB5       = 0x0030   // 5th job, server-authoritative (see "Tier-5 Job Change Quest")
SIN_QUEST_CODE_LEVEL30          = 0x0005
SIN_QUEST_CODE_LEVEL55          = 0x0006
SIN_QUEST_CODE_LEVEL55_2        = 0x0007   // Morayion branch of 55 quest
SIN_QUEST_CODE_LEVEL70          = 0x0008
SIN_QUEST_CODE_LEVEL80          = 0x0009
SIN_QUEST_CODE_LEVEL85          = 0x000A
SIN_QUEST_CODE_LEVEL90          = 0x000B
SIN_QUEST_CODE_LEVEL80_2        = 0x000C   // secondary 80 quest ("+7 item" chain)
SIN_QUEST_CODE_LEVEL90_2        = 0x000D   // secondary 90 quest
```

Completion bitmask flags stored in `sGAME_SAVE_INFO.dwLevelQuestLog` (verified from `src/game/quests/sinQuest.h:71-78`):

```
QUESTBIT_LEVEL_30   = 1
QUESTBIT_LEVEL_55   = 2
QUESTBIT_LEVEL_70   = 4
QUESTBIT_LEVEL_80   = 8
QUESTBIT_LEVEL_85   = 16
QUESTBIT_LEVEL_90   = 32
QUESTBIT_LEVEL_80_2 = 64
QUESTBIT_LEVEL_90_2 = 128
```

**Important**: There is NO `QUESTBIT_LEVEL_85_2` define. The earlier version of this document listed it as undefined. It simply does not exist. The two secondary chains are `LEVEL80_2` and `LEVEL90_2` only.

### HaQuest: Elementary and Fury of Phantom Quests

Defined in `src/game/quests/HaQuest.h`. Covers:

- **Elementary quests A–G**: seven tutorial quests for characters level ≤39
- **Fury of Phantom**: special 100LV quest with a 13-state boss-battle machine

Ha-quest codes (verified from `src/game/quests/HaQuest.h:22-31`):

```
HAQUEST_CODE_ELEMENTARY_A = 0x0020
HAQUEST_CODE_ELEMENTARY_B = 0x0021
HAQUEST_CODE_ELEMENTARY_C = 0x0022
HAQUEST_CODE_ELEMENTARY_D = 0x0023
HAQUEST_CODE_ELEMENTARY_E = 0x0024
HAQUEST_CODE_ELEMENTARY_F = 0x0025
HAQUEST_CODE_ELEMENTARY_G = 0x0026
HAQUEST_CODE_ELEMENTARY_X = 0x0027   // "level over" message popup (not a real quest step; shown when player > LV39 talks to Ha NPC)
HAQUEST_CODE_FURYOFPHANTOM= 0x0028
```

Completion bitmask flags stored in `sGAME_SAVE_INFO.dwElementaryQuestLog` (verified from `src/game/quests/HaQuest.h:11-19`):

```
QUESTBIT_ELEMENTARY_A  = 1
QUESTBIT_ELEMENTARY_B  = 2
QUESTBIT_ELEMENTARY_C  = 4
QUESTBIT_ELEMENTARY_D  = 8
QUESTBIT_ELEMENTARY_E  = 16
QUESTBIT_ELEMENTARY_F  = 32
QUESTBIT_ELEMENTARY_G  = 64
QUESTBIT_FURYOFPHANTOM = 128
```

---

## Key Structs and Classes

### `sQUEST_CHANGEJOB` (`src/game/quests/sinQuest.h:112-118`)

Active quest state for 2nd-job quests:

```cpp
struct sQUEST_CHANGEJOB {
    DWORD CODE;       // active quest code (SIN_QUEST_CODE_*)
    DWORD BackUpCode; // backup for recovery
    int   Kind;       // character class/job index
    int   State;      // current step within the quest
};
```

Global instances: `sinQuest_ChangeJob` (Tempskron 2nd-job), `sinQuest_ChangeJob2` (Morayion 2nd-job).

### `sQUEST_CHANGEJOB3` (`src/game/quests/sinQuest.h:120-129`)

Extends the base layout for 3rd-job, 4th-job, and all level milestone quests. Additional fields:

```cpp
struct sQUEST_CHANGEJOB3 {
    DWORD CODE;
    DWORD BackUpCode;
    int   Kind;         // monster ID constant (see MONSTER_* defines below)
    int   State;        // current step / kill count
    short Monster[0];   // target monster ID
    short Monster[1];   // kill count required (max kills)
    int   StartLevel;   // level at which quest was accepted (also reused for CheckTime in timers)
    int   AgingCount;   // item enhancement count; also reused for UseTime in timers
};
```

Global instances: `sinQuest_ChangeJob3`, `sinQuest_ChangeJob4`, `sinQuest_Level30`, `sinQuest_Level55`, `sinQuest_Level55_2`, `sinQuest_Level70`, `sinQuest_Level80`, `sinQuest_Level85`, `sinQuest_Level90`, `sinQuest_Level80_2`, `sinQuest_Level90_2`.

### Monster ID Constants (`src/game/quests/sinQuest.h:9-64`)

These constants map quest monster targets to integer IDs:

| Constant | Value | Name |
|---|---|---|
| `MONSTER_BAGON` | 1 | Bagon |
| `MONSTER_HOPY` | 41 | Hopy |
| `MONSTER_RABIE` | 42 | Rabie |
| `MONSTER_NORTHGOBLIN` | 43 | North Goblin |
| `MONSTER_HOBGOBLIN` | 44 | Hobgoblin |
| `MONSTER_CORRUPT` | 45 | Corrupt |
| `MONSTER_SKELETON` | 46 | Skeleton (Cyclops) |
| `MONSTER_CYCLOPS` | 47 | Cyclops |
| `MONSTER_FERRUMHEART` | 48 | Ferrumheart (100LV quest) |
| `MONSTER_ICE` | 49 | Ice Cyclops (100LV quest) |

Used in `sQUEST_CHANGEJOB3.Kind` and `sQUEST_ELEMENTARY.Kind` to identify the target monster for kill-type quests.

### `sQUEST_ELEMENTARY` (`src/game/quests/HaQuest.h:45-51`)

Active state for each elementary Ha-quest slot:

```cpp
struct sQUEST_ELEMENTARY {
    DWORD CODE;        // HAQUEST_CODE_ELEMENTARY_* for this slot, or HAQUEST_CODE_FURYOFPHANTOM
    DWORD BackUpCode;
    int   Kind;        // MONSTER_* constant: which monster to kill
    int   State;       // current step; 100 = transient completion sentinel (see Gotcha #4)
    short Monster[0];  // current kill count (incremented on kill)
    short Monster[1];  // total kills required
};
```

`State==100` is a transient sentinel written by the client when a quest completes. When the save data is re-read from the server on next login, the client detects `State==100` and immediately resets `State` to the expected final value for that quest type (e.g., `State=3` for quests B, D, E, F). **Do not persist `State==100` as a stable value.**

`Kind` holds the `MONSTER_*` constant for kill-type quests. For quests that do not require kills (like Quest A which only requires item delivery), the kill tracking fields may be unused.

### `cHaQuest` (`src/game/quests/HaQuest.h:55-113`)

The main class managing all Ha-quests. Key members (verified):

```cpp
class cHaQuest {
public:
    sQUEST_ELEMENTARY sHaQuestElementary[8];  // slots for elementary quests A–G (8 slots, 7 used)
    char szQuestMonsterName[64];              // display name of current kill target
    int  iJob_Index;    // 1 = Tempskron (JOB_CODE < 5), 2 = Morayion (JOB_CODE >= 5)
    int  QuestKeyCode;  // count of completed elementary quests (0-6); determines which quest is active
    int  KindClanIndex; // clan index passed from HaCheckQuestNpc; used to match player to NPC branch

    // Fury of Phantom section:
    sQUEST_ELEMENTARY sHaQuest100LV;
    bool              bFuryQuestFlag;
    int               iFuryQuestIndex[2];  // [0] unused; [1] = item selection index (1–8)
    char              cItemName[32];
    bool              FuryBattleFlag;
    DIRECTDRAWSURFACE lpQuestItemImage[8];    // Fury reward weapon images
    DIRECTDRAWSURFACE lpQuestButtonImage[4];  // navigation arrow buttons

    int HaCheckQuestElementary(int npcNum, int QuestKey=0, int KindClan=0);
    int HaLoadQuest(int CODE, void *Buff);
    int HaSaveQuest(void *Buff);
    int haSetQuestTimer(sQUEST_ELEMENTARY *pQuest);
    int haQuestCheck();
    int haElementaryQuest_A(int npcNum=0);
    int haElementaryQuest_B();
    int haElementaryQuest_C(int npcNum=0);
    int haElementaryQuest_D(int npcNum=0);
    int haElementaryQuest_E(int npcNum=0);
    int haElementaryQuest_F();
    int haElementaryQuest_G(int npcNum=0);
    int showFuryQuest();
    int showFuryQuestItem(int Kind=0);
    int RecvBattleNpcResult(int flag);
    int Recv100LVItem();
};

extern cHaQuest chaQuest;
extern DWORD    haElementaryQuestLog;  // mirrors sGAME_SAVE_INFO.dwElementaryQuestLog
```

### `sQUEST_WINGITEM` (`src/game/quests/sinQuest.h:146-151`)

State for wing-item quests (distinct from elementary and level quests):

```cpp
struct sQUEST_WINGITEM {
    DWORD CODE;
    int Kind;
    int State;
};
```

### `sQUEST_INFO` (`src/persistence/characters/record.h:43`)

Per-character quest save record (30 bytes):

```cpp
struct sQUEST_INFO {
    WORD  wQuestCode[2];  // [0] = active quest code; [1] unused
    DWORD Data[7];        // opaque: serialized sQUEST_CHANGEJOB / sQUEST_CHANGEJOB3 / sQUEST_ELEMENTARY
};
```

### `sLAST_QUEST_INFO` (`src/persistence/characters/record.h:52`)

Ring buffer of recently completed quests:

```cpp
struct sLAST_QUEST_INFO {
    WORD wLastQuest[32];  // LAST_QUEST_MAX = 32
    int  LastQuestCount;
};
#define LAST_QUEST_MASK  31  // index = (LastQuestCount++) & LAST_QUEST_MASK
```

### `sGAME_SAVE_INFO` (`src/persistence/characters/record.h:61`)

Per-character persistent state. Quest-relevant fields:

```cpp
    DWORD            dwLevelQuestLog;       // bitmask of completed sinQuest level quests (QUESTBIT_LEVEL_*)
    DWORD            dwElementaryQuestLog;  // bitmask of completed HaQuest elementary quests (QUESTBIT_ELEMENTARY_*)
    sQUEST_INFO      QuestInfo;             // currently active quest serialized state
    sLAST_QUEST_INFO LastQuestInfo;         // ring buffer of completed quest codes
```

### `smCHAR_MONSTER_INFO` (`src/network/protocol/smPacket.h`)

The NPC runtime descriptor, populated from `.npc` file fields. Quest-relevant members:

```cpp
    DWORD  QuestCode;        // from *퀘스트코드 — used in rsProcessQuest server-side
    int    QuestParam;       // from *퀘스트파라미터
    int    WingQuestNpc;     // from *퀘스트이벤트 — sends smTRANSCODE_QUEST_MESSAGE to client
    int    SkillMaster;      // from *스킬수련
    int    SkillChangeJob;   // from *직업전환
    int    WareHouseMaster;  // from *창고
    int    TelePortNpc;      // from *텔레포트
    int    EventNPC;         // general event code
    TCHAR* lpNpcMessage[20]; // from *대화 lines
    int    NpcMsgCount;
    WORD   wPlayClass[8];    // wPlayClass[0] = NPC type code (1001-1022 for quest NPCs)
    // ... shop lists, item aging, alchemy, etc.
```

### `smTRANS_COMMAND` (`src/network/protocol/smPacket.h`)

The generic command packet used for quest communications:

```cpp
struct smTRANS_COMMAND {
    int size;
    int code;    // smTRANSCODE_QUEST_COMMAND or smTRANSCODE_QUEST_MESSAGE
    int LParam;  // multipurpose: quest step / arena field number
    int WParam;  // quest code (SIN_QUEST_CODE_* or HAQUEST_CODE_*)
    int SParam;  // secondary parameter (e.g., weapon choice for Fury of Phantom reward)
    int EParam;  // extra parameter
};
```

---

## NPC Quest Dispatch: `wPlayClass[0]` as NPC Type Code

The `.npc` field `*계급` (Korean for "rank/class") is parsed by `fileread.cpp` into `smCHAR_MONSTER_INFO.wPlayClass[0]`. In normal monster files this is the monster class. For quest-related NPCs, the engine repurposes this field as a type code in the range 1001–1022. The client reads `wPlayClass[0]` from the clicked target and dispatches it in `playmain.cpp` (~line 2456):

| `wPlayClass[0]` | NPC Role | Client Function Called |
|---|---|---|
| 1001 | Level-quest NPC (Tempskron branch, fighters: `JOB_CODE <= 8`) | `sinCheckLevelQuest30()` |
| 1002 | Level-quest NPC (Morayion branch, mages: `JOB_CODE > 4`) | `sinCheckLevelQuest30()` |
| 1003 | Level-quest NPC (Tempskron, LV 55, `JOB_CODE <= 4`) | `sinCheckLevelQuest55()` |
| 1004 | Level-quest NPC (Morayion, LV 55, `JOB_CODE > 4`) | `sinCheckLevelQuest55_2()` |
| 1005 | Level-quest NPC (LV 70 / 80 / 85 combined) | `sinCheckLevelQuest70()`, `sinCheckLevelQuest80()`, `sinCheckLevelQuest85()` |
| 1006 | Level-quest NPC (LV 90) | `sinCheckLevelQuest90()` |
| 1010 | Level-quest NPC (LV 80 chain 2, branch 0) | `sinCheckLevelQuest80_2(0)` |
| 1011 | Level-quest NPC (LV 80 chain 2, branch 1) | `sinCheckLevelQuest80_2(1)` |
| 1012 | Level-quest NPC (LV 80 chain 2 / LV 90 chain 2) | `sinCheckLevelQuest80_2(0)`, `sinCheckLevelQuest90_2(0)` |
| 1013 | Level-quest NPC (LV 90 chain 2) + Fury of Phantom entry | `sinCheckLevelQuest90_2(1)`, `chaQuest.showFuryQuest()` |
| 2100 | Elder Hosean (`Hosean.npc`; field 27 Railway of Chaos, and the arena copy) | `ChangeJob5QuestAtHosean()` |
| 1006, 1012, 1013, 2200, 2201, 2300, 2301 | Elite quest NPCs (Force Master, Derik, Ray, Salon, Newter, Wandering Soul, Celina) | `EliteQuestAtNpc()` when no other quest opened a box |
| 1014 | Ha main NPC ("Ha") | `HaCheckQuestNpc(1014)` |
| 1015 | Labyrinth NPC / Tempskron | `HaCheckQuestNpc(1015)` |
| 1016 | Labyrinth NPC / Morayion | `HaCheckQuestNpc(1016)` |
| 1017 | Smith NPC / Morayion | `HaCheckQuestNpc(1017)` |
| 1018 | Smith NPC / Tempskron | `HaCheckQuestNpc(1018)` |
| 1019 | Master NPC / Tempskron | `HaCheckQuestNpc(1019)` |
| 1020 | Master NPC / Morayion | `HaCheckQuestNpc(1020)` |
| 1021 | Craft shop NPC | `HaCheckQuestNpc(1021)` |
| 1022 | Sword NPC | `HaCheckQuestNpc(1022)` |

After the sinQuest dispatch switch block, the code **unconditionally** calls `HaCheckQuestNpc(lpCharMsTrace->smCharInfo.wPlayClass[0])` at `playmain.cpp:2500`. `HaCheckQuestNpc` is a no-op for values outside 1014–1022, so there is no double-dispatch problem for the sinQuest codes.

**Note on `*계급 1010`**: The dispatch case `case 1010: sinCheckLevelQuest80_2(0)` exists in `playmain.cpp:2483`, but **no .npc file in the repository uses `*계급 1010`**. All 111 `.npc`/`.NPC` files in `bin/Server/GameServer/NPC/` were scanned; none contains the string `1010`. The 1010 case is dead code relative to the shipped data set. (The same check for 1011 does have a shipped user: `navisko-civilian2.npc`.)

In `.npc` files, the quest NPC type is set with:

```
*계급    1014
```

For the `*속성` (attribute) field, NPC characters use the value `NPC` which maps to `State = FALSE` (i.e., `smCHAR_STATE_NPC = 0`). Enemy monsters use `적` which maps to `State = TRUE` (`smCHAR_STATE_ENEMY = 1`). The `smCHAR_STATE_NPC=0` sentinel is simply the value 0 — it means "not hostile."

---

## `HaCheckQuestNpc` and `HaCheckQuestElementary`: Dispatch and Parameter Sources

`HaCheckQuestNpc` is a **free (non-member) function** defined at `src/game/quests/HaQuest.cpp:587`. It directly maps each NPC number to a hardcoded call to `chaQuest.HaCheckQuestElementary()` with fixed parameters:

```cpp
void HaCheckQuestNpc(int NpcCount) {            // HaQuest.cpp:587
    switch (NpcCount) {
        case 1014:  // Ha (main quest NPC)
            chaQuest.HaCheckQuestElementary(0);
            break;
        case 1015:  // Labyrinth / Tempskron
            chaQuest.HaCheckQuestElementary(1, 1, 1);  // npcNum=1, QuestKey=1, KindClan=1
            break;
        case 1016:  // Labyrinth / Morayion
            chaQuest.HaCheckQuestElementary(1, 1, 2);  // npcNum=1, QuestKey=1, KindClan=2
            break;
        case 1017:  // Smith / Morayion
            chaQuest.HaCheckQuestElementary(1, 3, 2);  // npcNum=1, QuestKey=3, KindClan=2
            break;
        case 1018:  // Smith / Tempskron
            chaQuest.HaCheckQuestElementary(1, 3, 1);  // npcNum=1, QuestKey=3, KindClan=1
            break;
        case 1019:  // Master / Tempskron
            chaQuest.HaCheckQuestElementary(1, 4, 1);  // npcNum=1, QuestKey=4, KindClan=1
            break;
        case 1020:  // Master / Morayion
            chaQuest.HaCheckQuestElementary(1, 4, 2);  // npcNum=1, QuestKey=4, KindClan=2
            break;
        case 1021:  // Craft shop NPC
            chaQuest.HaCheckQuestElementary(1, 5);     // npcNum=1, QuestKey=5, KindClan=0
            break;
        case 1022:  // Sword NPC
            chaQuest.HaCheckQuestElementary(1, 7);     // npcNum=1, QuestKey=7, KindClan=0
            break;
    }
}
```

**Parameter semantics** in `cHaQuest::HaCheckQuestElementary(int npcNum, int QuestKey=0, int KindClan=0)` (`HaQuest.cpp:108`):

- **`npcNum`**: `0` = Ha (main NPC, triggers quest introduction or state advance for quests that use Ha); `1` = branch/smith/master NPC (triggers item submission or kill confirmation).
- **`QuestKey`**: Expected value of `QuestKeyCode` (= count of already-completed quests). If `QuestKey != 0` and `QuestKey != cnt+1`, the function returns early — this prevents an out-of-order NPC from responding. The Ha NPC (case 1014) passes `QuestKey=0`, which bypasses this check entirely.
- **`KindClan`**: Branch identifier — `1` = Tempskron, `2` = Morayion. Stored in `KindClanIndex` and used by individual quest functions to check `if (KindClanIndex != iJob_Index) return FALSE;` to prevent the wrong-clan NPC from reacting. `0` means branch-agnostic.

**`iJob_Index`** is computed from the player's job code (`sinChar->JOB_CODE`): values 0–4 → `iJob_Index=1` (Tempskron); values 5+ → `iJob_Index=2` (Morayion).

**`kindClan` and `questKey` are entirely compile-time constants** baked into `HaCheckQuestNpc`. They do NOT come from the `.npc` file or from any runtime config. If NPC assignments change, `HaCheckQuestNpc` must be recompiled.

---

## Quest State Machines

### Elementary Quest State Machine (A–G)

Each `haElementaryQuest_X()` function manages a small state machine stored in `sQUEST_ELEMENTARY.State` of the appropriate slot (indexed by the `eQuestKind` enum: `Quest_A=0` through `Quest_G=6`):

**Quest A (Window opening — "Beginner's window"):**
- State 0: Show intro help popup (`haQuestFilePathA[0]`).
- State 1: Quest accepted (item delivery pending). Show progress popup.
- State 2: Item `sinQT1|sin15` in inventory → delete it, set State=100, show completion popup.

**Quest B (Labyrinth battle — "Monster hunt"):**
- State 0: Show intro. Tempskron → `haQuestFilePathB[1]`; Morayion → `haQuestFilePathB[0]`.
- State 1: Activate kill timer; set `Kind = MONSTER_HOPY` (Tempskron) or `MONSTER_RABIE` (Morayion); `Monster[1] = 5` kills required; advance to State 2.
- State 2: In-progress. Show kill-progress popup.
- State 3: All kills done. Set State=100, show completion popup.

**Quests C, D, E** follow the same pattern: intro → activate timer and set kill targets → in-progress → State=100.

**Quest F (Dungeon battle — no clan branching):**
- Kill target: `MONSTER_CYCLOPS`, `Monster[1] = 10` kills. Single dialog path.

**Quest G (Hammer Craft):**
- State 0: Intro dialog (`haQuesthammer_Gstart.sin`). State 1: Item-delivery in progress (`haQuesthammer_Gpass.sin`). State 2: Item received; show completion dialog (`haQuesthammer_Gend.sin`); `State=100` written.
- Quest G is purely an **item-delivery quest** — it checks for `sinQT1|sin16` in the player's inventory via `cInvenTory.SearchItemCode()` (`HaQuest.cpp:546`). The `Kind` field in `sQUEST_ELEMENTARY` is **never set** by `haElementaryQuest_G`; there is no monster kill target for this quest. `MONSTER_FERRUMHEART` is used only in `sHaQuest100LV` (Fury of Phantom, `HaQuest.cpp:775`).

**Transient completion sentinel**: When a quest function sets `State=100`, it also calls `sinShowHelp()` to display a popup. `SaveGameData()` is **not** called immediately at that point. Instead, `SaveGameData()` is called from the `sinHelp.cpp` "dialog close" callback (e.g., `sinHelp.cpp:1261` for Quest A, `sinHelp.cpp:1304` for B, `sinHelp.cpp:1504` for G) — i.e., save happens when the player dismisses the completion popup. On the server side, `sinLoadQuest` resets `State=100` to the stable final value only for quests B/D/E/F (`State=3`); for quests A, C, G the `State=100` load path does not reset — the quest is identified as complete by `CODE=0` (cleared by `EndQuest_Code`) and by the `haElementaryQuestLog` bitmask, not by `State`.

### Quest Timer (`haSetQuestTimer`, `HaQuest.cpp:565`)

The quest timer is a continue-skill UI element:

```cpp
TempSkill.CODE    = CHANGE_ELEMENTARY_QUEST;
TempSkill.UseTime = 70*70;  // = 4900 ticks (display time)
TempSkill.Point   = 1;
TempSkill.MatIcon = MatQuestTimer;  // image\Sinimage\skill\keep\QuestTimer.tga
```

`sinContinueSkillSet(&TempSkill)` installs it as a running countdown in the skill bar.

### Fury of Phantom (100LV) State Machine (`cHaQuest::showFuryQuest`, `HaQuest.cpp:758`)

Entry condition: `sinChar->Level >= 100` and `QUESTBIT_FURYOFPHANTOM` not yet set.

State machine with 13 states (0–12), keyed on `sHaQuest100LV.State`:

| State | Action |
|---|---|
| 0 | Intro help: `100LVQuest_1Start.sin` |
| 1 | Kill timer active; `Kind=MONSTER_FERRUMHEART`, `Monster[1]=50`; show `100LVQuest_2Start.sin`; `SaveGameData()` |
| 2 | In-progress popup: `100LVQuest_2pass.sin` |
| 3 | Cancel timer; show `100LVQuest_3Start.sin`; `SaveGameData()` |
| 4 | Show `100LVQuest_3Pass.sin` |
| 5 | Show `100LVQuest_4Start.sin` |
| 6 | Kill timer active; `Kind=MONSTER_ICE`, `Monster[1]=100`; advance to State 7; `SaveGameData()` |
| 7 | Show `100LVQuest_4Pass.sin` |
| 8 | Cancel timer; show `100LVQuest_5Start.sin`; `SaveGameData()` |
| 9 | Show `100LVQuest_5Pass.sin` |
| 10 | Show `100LVQuest_6Start.sin` |
| 11 | Show `100LVQuest_6Pass.sin`; `SaveGameData()` |
| 12 | Show `100LVQuest_7End.sin` (quest completion) |

**Arena entry path**: `Start_QuestArena(HAQUEST_CODE_FURYOFPHANTOM, phase, 0)` is called from `sinMessageBox.cpp:2277`, inside the `MESSAGE_QUEST_100LVBATTLEOK` handler. The `phase` parameter equals `sHaQuest100LV.State / 5 + 1`, giving phase 1 (State 4), phase 2 (State 9), or phase 3 (State 11). The state is pre-incremented from 3→4, 8→9, or 10→11 before the division. `showFuryQuest()` itself does **not** call `Start_QuestArena` — that is a `sinHelp.cpp` button-dismiss action which fires `ShowMessage3(MESSAGE_QUEST_100LVBATTLEOK, ...)` → `sinMessageBox.cpp:2272`.

Battle result is handled in `cHaQuest::RecvBattleNpcResult(int flag)` (`HaQuest.cpp:887`):
- Only acts when `sHaQuest100LV.State == 4`, `9`, or `11`.
- `flag=1` (win) → sets `FuryBattleFlag=true` and shows victory popup (`100LVQuest_Victory.sin`).
- `flag=0` (loss) → shows `MESSAGE_100LVBATTLELOSE` message box.

**Weapon selection UI** (`cHaQuest::LButtonDown`, `HaQuest.cpp:706`): When `sHaQuest100LV.State == 13`, left/right arrow buttons change `iFuryQuestIndex[1]` (1–`FuryOfPhantomQuest::CHOICES` = 11), cycling through the weapon reward options (images `itw?12?.bmp` drawn at their own size, texts `haQuestFuryItem1..11.sin`, list `100LVQuest_7End.sin`). This index corresponds to the `SParam` sent to the server in the reward packet.

### Tier-3 Job Change Quest (`SIN_QUEST_CODE_CHANGEJOB3`)

The per-class rules are in `src/game/quests/ChangeJob3Quest.h` (from the ePT client), shared by client and server:

| Class | Quest weapon (`Weapon`) | Group (`GroupOfJob`) | Name (`Quest3ItemName[WeaponNameIndex]`) |
|---|---|---|---|
| Fighter | `sinWA1|sin08` | melee | Demon Hunter |
| Mechanician | `sinWC1|sin08` | melee | Ancient Revenge |
| Archer | `sinWS1|sin10` | ranged | Mist |
| Pikeman | `sinWP1|sin09` | melee | Devil Side |
| Atalanta | `sinWT1|sin09` | ranged | Anaconda |
| Knight | `sinWS2|sin10` | melee | Plated Sword |
| Magician, Priestess | `sinWM1|sin09` | magic | Ghost |
| Assassin | `sinWD1|sin09` | melee | Platinum Dagger |
| Shaman | `sinWN1|sin09` | magic | Tatanka |
| Martial Artist | `sinWV1|sin09` | melee | Evil Vambrace |

- The server crafts the weapon from three `sinQT1|sin06` in `sinWingItemQuestServer` and builds it from the
  `*유니크 2` entry of that code (`2_W??1??.txt`).
- `SetChangeJob3QuestItem` levels the weapon by its family: melee (`WA1/WC1/WP1/WS2/WD1/WV1`) hunts
  `QuestMonsterCount[0..2]`, ranged (`WS1/WT1`) `[3..5]`, magic (`WM1/WN1`) `[6..8]`.
- `CheckChangeJob3QuestItem` counts a kill for melee and ranged when the monster is the weapon's target, and for
  magic when the kill happens in field 8, 10 or 13 for weapon steps 1, 2, 3.
- The quest board (`HaQuestBoard.h`) shows `mgQuestName[5 + 3*group ..]`; the lost-weapon notice shows the
  weapon and the ring of `Ring` (the ring the server gave at the 1→2 change).
- The weapon names of the new classes are the server item data's; the ePT client calls them Skull Phantom
  and Kako Vambrace.

### sinQuest 4th Job State Machine (`sinBattleNpcResult`, `sinCompleteChangeJob4`)

The 4th job quest (`SIN_QUEST_CODE_CHANGEJOB4`) uses a battle-in-arena approach:

- `OpenMonster_QuestArena` (`src/Server/OnSever.cpp`) strengthens the fighter by the player's level: with
  `p = max(0, Level-60)*3/2` (integer steps), life and attack damage grow by `p` percent (saturated to the int range,
  with no other ceiling) and skill damage by the same percent.

- `sinBattleNpcResult(WinFlag)` (`sinQuest.cpp:2091`): win → `State=8`; loss → `State=4` (retry).
- `sinCompleteChangeJob4(Index)` (`sinQuest.cpp:2107`): sets specific sub-stages within the 4th job quest flow.

### Elite Skill-Point Quests (106 / 110 / 114)

Three chains from the v3215 client and server (21 quests, ids `0x100`–`0x114`), owned by the server like the tier-5
quest. The rules are the table in `src/game/quests/EliteQuest.cpp`; the server side is `src/Server/EliteQuestServer.cpp`,
the client side `src/game/quests/EliteQuestClient.cpp`. Reverse-engineering notes: `notes/re/t5/elite-quests-spec.md`.

| Chain | Level | Quests | Last reward |
|---|---|---|---|
| 106 | 106 | Force Master (1006) and Royal Mage Ray (1013): 20 Cold Eye in Ice 1, Chaos Cara within 30 minutes (Cursed Ring), the ring to Ray, Mine Golem crystal (5.1% per kill), the engagement ring to the Force Master, Valento | Elite +2 |
| 110 | 110 | Derik (1012), Salon (2200), Newter (2201): Lab Engineer document, documents to Salon and back, 60 invaders in the Secret Lab, Newter, Tulla's crystal, the bomb to Derik, the bomb used in the mechanical room and Draxos | Elite +3 |
| 114 | 114 | Wandering Soul (2300), Celina (2301), Derik: 50 Nihil in the Ancient Weapon, the soul aggregation to Celina, four demon soul crystals (Dragon Crystal reward), the aggregation used at the weapon's centre (+10 state points from level 114), Celina, Greedy, the secret document to Derik | Elite +3 |

- **Progress** (`Priston::EliteQuest::Progress`: Quest, State, Kills, Flags, SecondsLeft) lives in
  `rsPLAYINFO::spEliteQuest` and `sGAME_SAVE_INFO::EliteQuest`. Completed quests are the bits `0x800 << (id - 0x100)`
  of `dwElementaryQuestLog` (mask `0xFFFFF800`); the 114 state points are bit `0x10000000` of `dwLevelQuestLog`
  (`GetStatePoint_LevelQuest`). The server writes all three on every save, so a client cannot set them.
- **Steps** (`smTRANSCODE_ELITE_QUEST`): accept at the giver, report at the reporter (both within 300 units of an NPC
  with that `*계급`), use the quest item inside its area. One elite quest at a time; the chains are independent.
  Deliveries are reportable at once. Kills count for the killer from the monster's `ClassCode` (v3215 values,
  added to our `.inf` files), in the quest's field when it names one. Drops and crystals roll 51 in 1000 per kill.
- **Rewards** on report: the quest's experience, a percent of the cost of the chain's level (`Quest::ExpPercent`:
  1% at 106 and 110, 2% at 114, as the v3215 amounts were of its table; added to `spEXP_Out` and sent in the reply,
  the client `AddExp`s it), the report items taken back, a reward item, elite points (from the log) or the state-point bit.
- **Time limit**: the Chaos Cara quest has 1800 s (icon `CHANGE_ELEMENTARY_QUEST`); when it runs out the quest is
  dropped and can be accepted again (the original made the player abandon it in the log first).
- **Client**: an NPC shows the Start, Path or End text (`image\Sinimage\Quest\<lv>LVQuest_<n>_<Start|Path|End>.sin`,
  help kind `SIN_HELP_KIND_ELITEQUEST`); closing a Start text asks `MESSAGE_ELITE_QUEST`, closing an End text
  reports. The quest log rows are `mgQuestName[40..60]` with `HaQuest\<lv>LVQuest_<n>.msg`. The quest items are
  `QT127`–`QT133`, `QT136`–`QT143` and `GP141`.
- **Not yet**: using the Dragon Crystal (`GP141`) summons nothing; its summon belongs to the v3215 crystal list
  beyond `GP120`, which our server does not have yet (the item is handed back).

### Tier-5 Job Change Quest ("4th Rank-Up Test", `SIN_QUEST_CODE_CHANGEJOB5`)

Unlike the older quests, the server owns this one. The rules and tables are in `src/game/quests/ChangeJob5Quest.h`;
the server side is `src/Server/ChangeJob5QuestServer.cpp`, the client side `src/game/quests/ChangeJob5QuestClient.cpp`.
Values come from the ePT and v3215 executables (analysis in `notes/re/t5/quest.md`, `quest-ui.md`).

**Progress** (`Priston::ChangeJob5Quest::Progress`: State, MonsterCode, Kills, SecondsLeft) lives in
`rsPLAYINFO::spChangeJob5Quest` on the connection that loaded the character record, and in
`sGAME_SAVE_INFO::ChangeJob5Quest`. On every save the server writes its own progress into the record
(`rsChangeJob5QuestSave`), so the client's copy is never trusted. On load `Restore()` turns a fight (State 8) into
State 7 and drops states it cannot continue. Hunt time only runs while the character is in the game.

| State | Meaning | Next step (client request → server check) |
|---|---|---|
| 0 | not started (or done: ChangeJob 4) | skill master, rank-up button → `ACTION_START`: ChangeJob 3, Level ≥ 80, slots 1-16 learned, near a skill master |
| 1 / 3 / 5 | hunt 1 / 2 / 3: 40 kills of one monster drawn from its hunt's three, 105 minutes | the server counts the kills it credits (`rsOpen_MonsterItemExp`); master → `ACTION_REPORT_HUNT`: 40 kills, time left → Moon Stone (QT125) |
| 2 / 4 | hunt done | master → `ACTION_NEXT_STEP` starts the next hunt |
| 6 | third stone | master → `ACTION_NEXT_STEP` sends the player to Hosean |
| 7 | find Elder Hosean | Hosean → `ACTION_ENTER_ARENA`: arena free (one fighter at a time) → arena Hosean opened, client warps to field 32 |
| 8 | in the arena, 7 minutes | arena Hosean → `ACTION_SUMMON_HESTIAN` → Hestian (level 100) via `OpenMonster_QuestArena`; her death → State 9 |
| 9 | won | Hosean → `ACTION_TAKE_GEM`: stones removed from the server inventory, Gem of Hestian (QT126) given |
| 10 | gem | master → `ACTION_RANK_UP`: gem removed, `ChangeJob` 4 and `spChangeJob_Granted` 4 |

Hunt monsters (ClassCode): hunt 1 Iron Guard 24 / Chain Golem 35 / Spidertrooper 60; hunt 2 Dead Zone 84 / Goblin Shaman 85 /
Hyper Machine 88; hunt 3 Grotesque 11 / Dark Specter 36 / Ratoo 10. A hunt that runs out (even with 40 kills not yet reported)
steps back one state (`EVENT_HUNT_EXPIRED`). The fight is lost when its time ends, the player leaves field 32 after reaching it,
dies there (`ACTION_RETREAT`, no experience loss) or disconnects; the state goes back to 7. Every request is answered with
`smTRANSCODE_CHANGEJOB5_QUEST_STATE` carrying the event and the whole progress; a refused request resyncs the client.

Steps happen at their NPC: the server checks the player stands within 300 units of a skill master
(`smMonsterInfo.SkillMaster`) or of Hosean (`wPlayClass[0]` 2100). The progress is the proof of each step; the Moon
Stones (QT125) and the Gem of Hestian (QT126, both 2x2 rows in `SpecialItems.cpp`) follow it as tokens. The original
client showed the Hosean and rank-up boxes only with exactly 3 stones or 1 gem; here a token lost to a crash between a
grant and the next save cannot lock the quest, since the server takes from `rsPLAYINFO::InvenItemInfo` whatever tokens
are there. The client deletes the same items when the reply arrives, and a copy it keeps fails the logout item check.

The progress, the kills, the arena and the inventory list must be on one server connection: the client sends the
requests on its data-server socket, and only the connection that loaded the record holds the progress. A deployment
that splits the data server from the game or area server of the hunting fields and field 32 cannot run this quest.

Client dialogs: the skill master shows the rank-up button when its `*직업전환` value is 4 (`CheckQuestButtonShow4`), the
character is tier 4 and every T1-T4 slot has a point; the button is active at Level ≥ 80 with no quest running. The
server sends every player, game masters included, the master's own value (`SendSkillMenu`). Value 4
(both hometown masters) also offers the tier 2-4 quests by the character's tier, as the ePT client does; before, this
client had no case 4, so those masters showed no rank-up button.
Boxes (`image\Sinimage\Quest\ChangeJob5_*.sin`, help kind `SIN_HELP_KIND_CHANGEJOB5`): 1Start (then
`MESSAGE_CHANGE_JOB5`), 1/2/3Pass while hunting, 2Start/3Start/3End after each stone, 4Start and 4Cheer at Hosean,
5Start for the gem, 5End (then `MESSAGE_CHANGE_JOB5_2` with the tier-5 title). The master skips States 7-9 and opens
the skill window. The time limit shows as the continue-skill icon `CHANGE_JOB5_QUEST` (ePT code 0x09010020). The quest
log rows are `mgQuestName[34..39]` ("4th Rank-Up Test[1]".."[6]", Quest5\ChangeJob5_1..5.Msg).

Hestian (`100_Hestian.inf`, sound `snCHAR_SOUND_HESTIAN` 0x2470) fights like ChaosCara with Valento-style lives: three
lives (its potion count; the arena adds 3 potions), and at the even counts two level-117 Xetans, linked to the fighter so
the arena shows them. Her non-'J' skill is the vampiric ChaosCara skill (`SKILL_PLAY_CHAOSCARA_VAMP`, mana drain on
the client); her 'H' attack shows HulkHit1; she does ×8 damage to summoned monsters. A death in the arena follows the
tier-4 path (no experience loss, no `smTRANSCODE_DEAD_USER`), so her extra life on a player kill (v3215 server
`DEAD_USER` case) never applies.

The original quest window's give-up button (ePT/v3215) is not in this client's quest window, so the quest cannot be
dropped.

### sinCheckLevelQuest Functions (`sinQuest.cpp`)

Each level-milestone function (`sinCheckLevelQuest30()` through `sinCheckLevelQuest90_2()`) follows the same pattern:

1. Check `player.Level >= threshold` (30, 55, 70, 80, 85, 90).
2. Check the appropriate `QUESTBIT_*` is NOT set in `dwLevelQuestLog`.
3. Dispatch on `sQUEST_CHANGEJOB3.State` to show the correct help popup.
4. When complete, set the bitmask bit and call `sinSaveQuest()`.

The `sinCheckLevelQuest55()` / `sinCheckLevelQuest55_2()` split is for Tempskron vs Morayion branches of the same level requirement.

`sinCheckLevelQuest85()` sends `SIN_QUEST_CODE_LEVEL85` to the server via `SendQuestCommandToServer`. Server responds by giving item `sinQT1|sin08` if `Level >= 85` (`OnSever.cpp:13066-13069`).

`sinCheckLevelQuest90()` sends `SIN_QUEST_CODE_LEVEL90` similarly; server gives `sinQT1|sin07` if `Level >= 90` (`OnSever.cpp:13071-13074`).

---

## `sinSaveQuest` and `sinLoadQuest`: Quest Persistence Protocol

### `sinSaveQuest(void* Buff)` (`sinQuest.cpp:414`)

Returns the `CODE` of the currently active quest. Only ONE quest can be active at a time (serialized into the single `QuestInfo.Data` buffer). Priority ordering (highest wins):

1. 4th job quest (`SIN_QUEST_CODE_CHANGEJOB4`)
2. 3rd job quest (`SIN_QUEST_CODE_CHANGEJOB3`)
3. Tempskron 2nd job (`SIN_QUEST_CODE_CHANGEJOB`)
4. Morayion 2nd job (`SIN_QUEST_CODE_CHANGEJOB2_NPC_M/D`)
5. Level 30 quest
6. Level 55 quest
7. Level 55 chain 2 quest
8. Level 70 quest
9. Level 80 quest
10. Level 85 quest
11. Level 90 quest
12. Level 80 chain 2
13. Level 90 chain 2
14. Ha Elementary A → G (in order)
15. Fury of Phantom

The active quest's state struct is serialized via `memcpy` into `Buff`. The returned `CODE` is stored in `sQUEST_INFO.wQuestCode[0]`.

### `sinLoadQuest(int CODE, void* Buff)` (`sinQuest.cpp:278`)

Called on character load. Dispatches by `CODE` to `memcpy` the saved data back into the appropriate global struct. After restore:
- For quests B, D, E, F: if `State==100`, resets `State=3` (the stable in-progress state).
- If the quest has an active kill timer (State 2 or 3), restores the timer via `haSetQuestTimer()` and sets `szQuestMonsterName` from the hardcoded `haQuestMonsterName[]` array.
- For the 4th-job quest with `AgingCount != 0`: restores the timer using `sinSetQuestTimer`.

### Save Call Site (`src/persistence/characters/record.cpp:856`)

```cpp
sinSaveQuest(&QuestInfo.Data);
QuestInfo.wQuestCode[0] = CODE;    // returned by sinSaveQuest
lpGameSaveInfo->QuestInfo = QuestInfo;
lpGameSaveInfo->dwLevelQuestLog      = dwLevelQuestLog;
lpGameSaveInfo->dwElementaryQuestLog = haElementaryQuestLog;
// LastQuestInfo ring buffer also copied
```

### Skill Points from Quest Log (`src/persistence/characters/record.cpp:598`)

`GetSkillPoint_LevelQuest(int Level, DWORD dwLevelQuestLog)` awards bonus skill points based on completed quests:

| Quest completed | Bonus skill points |
|---|---|
| `QUESTBIT_LEVEL_30` | +1 |
| `QUESTBIT_LEVEL_55` | +1 |
| `QUESTBIT_LEVEL_70` | +1 |
| `QUESTBIT_LEVEL_80` | +2 |

These points are permanent character stat bonuses, recalculated on every load from the bitmask.

---

## Network Packet Flow

### Packet Codes

```
smTRANSCODE_QUEST_COMMAND  = (hex value in smPacket.h)  // client → server: quest action
smTRANSCODE_QUEST_MESSAGE  = (hex value in smPacket.h)  // server → client: completion/reward signal
```

(The numeric constants for `smTRANSCODE_QUEST_COMMAND` and `smTRANSCODE_QUEST_MESSAGE` appear in `smPacket.h` but are EUC-KR encoded in comments. The functional behavior is confirmed from `netplay.cpp:12344` and `OnSever.cpp:13029`.)

### Client → Server: Sending a Quest Command

`SendQuestCommandToServer(DWORD dwQuestCode, int Param1, int Param2, int Param3)` (`netplay.cpp:12336`):

```
smTRANS_COMMAND.code   = smTRANSCODE_QUEST_COMMAND
smTRANS_COMMAND.WParam = dwQuestCode
smTRANS_COMMAND.LParam = Param1
smTRANS_COMMAND.SParam = Param2
smTRANS_COMMAND.EParam = Param3
```

**Socket routing** — critical gotcha (`netplay.cpp:12350-12357`):

- Ha-quest codes in range `HAQUEST_CODE_ELEMENTARY_A` (0x0020) through `HAQUEST_CODE_FURYOFPHANTOM` (0x0028) are sent on **`smWsockDataServer`** (the data channel).
- All other quest codes (sinQuest level/job codes) are sent on **`smWsockServer`** (the primary game channel).

If you add a new quest code in the range 0x0020–0x0028 without awareness of this routing, packets may be silently dropped or misrouted.

### Client Arena Warp (`netplay.cpp:12367`)

`Start_QuestArena(DWORD dwQuestCode, int Param1, int Param2)`:

1. Fills `smTRANS_COMMAND` with `LParam = QUEST_ARENA_FIELD` (= 32), `SParam = Param1`, `EParam = Param2`.
2. Sends the packet on `GetAreaServerSock()` (NOT `smWsockServer` — this goes to the area server).
3. On success, calls `WarpField2(QUEST_ARENA_FIELD)` to teleport the player to field 32.

### Server → Client: Quest Message Reception (`netplay.cpp:3710`)

Handles inbound `smTRANSCODE_QUEST_MESSAGE`:

- `WParam == SIN_QUEST_CODE_CHANGEJOB4`: cancel attack, open auto-player, call `sinBattleNpcResult(1)` (win signal for 4th job arena).
- `WParam == HAQUEST_CODE_FURYOFPHANTOM`: call `chaQuest.RecvBattleNpcResult(1)` (Fury of Phantom arena win).
- Otherwise: call `sinMorayionNpcChangeJob_Two()` — handles 2nd-job quest NPC interactions and item checks.

---

## Server-Side Quest Processing

### NPC Click → `rsRecvAttackData_Old` (`Svr_Damge.cpp:96`)

All NPC interactions arrive as attack packets from the client. The server checks `lpChar->smCharInfo.State == smCHAR_STATE_NPC` (= 0). For NPC targets, the server does NOT deal damage but instead dispatches all NPC services:

1. **Quest trigger** (~line 478):
   ```cpp
   if (lpChar->smMonsterInfo.QuestCode &&
       lpChar->smMonsterInfo.QuestCode == (lpTransAttackData->AttackState >> 16)) {
       rsProcessQuest(lpPlayInfo, lpChar, QuestCode, QuestParam);
   }
   ```
   The client encodes `QuestCode` into the upper 16 bits of `AttackState`, and `QuestParam` into the lower 16 bits.

2. **Chat message** (~line 484): random NPC dialog from `lpNpcMessage[]`.
3. **Shop open** (~line 507): sell items if sell lists are populated.
4. **Skill master** (~line 515): open skill menu.
5. **Warehouse** (~line 524): open warehouse UI.
6. **WingQuestNpc** (~line 578): sends `smTRANSCODE_QUEST_MESSAGE` with `WParam = WingQuestNpc` value.
7. **TelePortNpc** (~line 587): sends teleport message (special case for `TelePortNpc==3` skips quest message).
8. **EventNPC**, **ItemAging**, **ClanNPC**, **PollingNpc**, etc. follow.

### `rsProcessQuest` (`OnSever.cpp:13023`)

Sends `smTRANSCODE_QUEST_MESSAGE` back to client. Key logic:

```cpp
smTransCommand.WParam = lpChar->smMonsterInfo.QuestCode;
smTransCommand.LParam = lpChar->smMonsterInfo.QuestParam;
switch (QuestCode) {
    case SIN_QUEST_CODE_CHANGEJOB2_NPC_M:
    case SIN_QUEST_CODE_CHANGEJOB2_NPC_D:
        if (QuestParam == 1)
            smTransCommand.SParam = rsPutItem(lpPlayInfo, sinMA1|sin01);  // gives 2nd-job start item
        break;
    case SIN_QUEST_CODE_CHANGEJOB4:
    case HAQUEST_CODE_FURYOFPHANTOM:
        smTransCommand.WParam = QuestCode;
        smTransCommand.LParam = QuestParam;
        break;
}
```

For `CHANGEJOB2` with `QuestParam=1`, the server places item `sinMA1|sin01` into the player's inventory and sends the item count back in `SParam` (`OnSever.cpp:13042`). `sinMA1` is category `0x09010000` (`sinItem.h:185`) and `sinMA1|sin01` resolves to the "유리병" (glass bottle) quest item, model `MA101`, class `ITEM_CLASS_QUEST` (`sinItem.cpp:996`).

### `rsGetQuestCommand` (`OnSever.cpp:13059`)

Handles inbound `smTRANSCODE_QUEST_COMMAND` from the client. Dispatched from line 25675. Key logic:

```cpp
switch (lpTransCommand->WParam) {
    case SIN_QUEST_CODE_LEVEL85:
        if (lpPlayInfo->smCharInfo.Level >= 85)
            rsPutItem(lpPlayInfo, sinQT1|sin08);   // Level 85 quest item
        break;
    case SIN_QUEST_CODE_LEVEL90:
        if (lpPlayInfo->smCharInfo.Level >= 90)
            rsPutItem(lpPlayInfo, sinQT1|sin07);   // Level 90 quest item
        break;
    case SIN_QUEST_CODE_CHANGEJOB4:
        if (lpPlayInfo->smCharInfo.Level >= 49 && lpTransCommand->LParam == QUEST_ARENA_FIELD)
            OpenMonster_QuestArena(lpPlayInfo, SIN_QUEST_CODE_CHANGEJOB4);
        break;
    case HAQUEST_CODE_FURYOFPHANTOM:
        if (lpPlayInfo->smCharInfo.Level >= 99 && lpTransCommand->LParam == QUEST_ARENA_FIELD)
            OpenMonster_QuestArena(lpPlayInfo, HAQUEST_CODE_FURYOFPHANTOM, lpTransCommand->SParam);
        break;
}
#include "svrHaQuest.h"    // verbatim code paste at OnSever.cpp:13093
```

`svrHaQuest.h` contains a second `switch (lpTransCommand->WParam)` over all `HAQUEST_CODE_*` values (see next section).

**Each reward once.** The command is the client's word, so before the switch `rsQuestRewardIndex(WParam, LParam)` names the reward a command can deliver (the level 85 and 90 items, each tutorial quest's reward steps and the Fury of Phantom weapon), one bit each. A reward whose bit is set in `rsPLAYINFO::spQuestRewardLog` is refused; otherwise the bit is set (for the level rewards only once the level is reached) and the reward is delivered. The log is loaded from and written to the save's `sGAME_SAVE_INFO::QuestRewardLog` by the server, like the tier-5 and elite quest progress.

**Item code notation**: `sinQT1|sin08` is a C++ bitwise-OR of two `#define` constants — `sinQT1` is a category prefix mask (for quest items) and `sin08` is an item index. These are resolved at compile time to a single `DWORD` item code. They are NOT string identifiers.

### `svrHaQuest.h`: Server Ha-Quest Reward Table

Included verbatim inside `rsGetQuestCommand()` (`OnSever.cpp:13093`). Contains a `switch (lpTransCommand->WParam)` with one case per `HAQUEST_CODE_*`. **This is the ground truth for all Ha-quest item rewards.**

| Quest | `LParam` | Reward(s) |
|---|---|---|
| Elementary A | 1 | `sinQT1|sin15` (quest item: "Ha" related) |
| Elementary A | 2 | Job-specific weapon: `sinWC1|sin02` (Mech), `sinWA1|sin02` (Fighter), `sinWP1|sin02` (Pikeman), `sinWS1|sin02` (Archer), `sinWS2|sin02` (Knight), `sinWT1|sin02` (Atalanta), `sinWM1|sin01` (Priestess/Magician), `sinWD1|sin02` (Assassin), `sinWN1|sin01` (Shaman), `sinWV1|sin02` (Martial Artist); also `#ifdef _BEGINNER_EVENT` extra armor. The v3215 server gives every class its family's `sin04`; the new classes keep this table's older step (melee `sin02`, casters `sin01`) |
| Elementary B | 2 | `sinOA2|sin02` (accessory, job-coded); `#ifdef _BEGINNER_EVENT`: potions L/M/S × 10 each + 1000 gold |
| Elementary C | 1 | `sinQT1|sin14` (quest item) |
| Elementary C | 2 | Potions: `sinPL1|sin01` ×10, `sinPS1|sin01` ×10, `sinPM1|sin01` ×10; `#ifdef _BEGINNER_EVENT`: 2× `sinGP1|sin17` (Gray Crystal) |
| Elementary D | 2 | `sinOA1|sin06` (armor, job-coded), `sinOR1|sin06` ×2 (ring, job-coded); `#ifdef _BEGINNER_EVENT`: job-specific weapon at rank 6 |
| Elementary E | 2 | `sinFO1|sin04` ×2 (force orb); `#ifdef _BEGINNER_EVENT`: 5× `sinGP1|sin17` |
| Elementary F | 2 | Potions: `sinPL1|sin03` ×20, `sinPS1|sin03` ×20, `sinPM1|sin03` ×20; `#ifdef _BEGINNER_EVENT`: `sinBI2|sin01` (belt item, 3-hour) |
| Elementary G | 2 | `sinFO1|sin06` ×2 (force orb); `#ifdef _BEGINNER_EVENT`: `sinBI1|sin13` + job-specific weapon at rank 11 |
| Fury of Phantom | 2 | `rsPutItemUnique` with `ITEM_UNIQUE_CODE_QUEST`, weapon chosen by `SParam` (1–11, `Priston::FuryOfPhantomQuest::Weapon`, `src/game/quests/FuryOfPhantomQuest.h`): `sinWA1|sin20` (axe), `sinWC1|sin20` (claw), `sinWH1|sin21` (hammer), `sinWP1|sin21` (scythe), `sinWS1|sin22` (bow), `sinWS2|sin23` (sword), `sinWT1|sin21` (javelin), `sinWM1|sin21` (staff), `sinWD1|sin21` (Enigma Dagger), `sinWN1|sin21` (Kahsehtha Phantom), `sinWV1|sin21` (Arina Vambrace); any other value gives nothing. The list and order are the v3215 server's and the ePT client's |

**`_BEGINNER_EVENT` macro**: When defined at compile time, extra beginner-event items are awarded alongside the base rewards. In the standard release build this macro is not defined. The rewards in that `#ifdef` block are conditional and will not be given unless the server is built with `_BEGINNER_EVENT`.

**Hardcoded item codes problem**: All item codes in `svrHaQuest.h` are compile-time constants (`sinXX1|sinYY`) with no cross-reference to the item database. If item category or index assignments change, the rewards silently break. There is no symbolic name or lookup table.

### `OpenMonster_QuestArena` (`OnSever.cpp:3712`)

Spawns the boss NPC for arena quests:

- Places boss at `QUEST_ARENA_NPC_POS_X = 22091*fONE`, `QUEST_ARENA_NPC_POS_Z = 9673*fONE` in field `QUEST_ARENA_FIELD` (32).
- For Fury of Phantom, `SParam` from the command packet is the arena **battle phase** (1, 2, or 3), not the weapon choice. It is used by `OpenMonster_QuestArena` (`OnSever.cpp:3733-3741`) to select the boss level: phase 1 → `OpenLevel=118`, phase 2 → `OpenLevel=119`, phase 3 → `OpenLevel=120`. The boss sound code is always `snCHAR_SOUND_FURY`; the boss **type** does not vary by weapon choice. The weapon reward choice (`iFuryQuestIndex[1]`, 1–11) is sent later in a separate `SendQuestCommandToServer(HAQUEST_CODE_FURYOFPHANTOM, 2, iFuryQuestIndex[1], 0)` call (`sinMessageBox.cpp:2254`), which `rsGetQuestCommand` handles to give the chosen weapon via `rsPutItemUnique`.

### Item Reward Functions (`OnSever.cpp`)

```cpp
// Standard item reward:
rsPutItem(rsPLAYINFO*, DWORD dwItemCode);                    // line 18079
rsPutItem(rsPLAYINFO*, DWORD dwItemCode, int spJobCode);     // job-specific variant

// Unique/quest-marked item (ITEM_UNIQUE_CODE_QUEST = 2 from smPacket.h):
rsPutItemUnique(rsPLAYINFO*, DWORD dwItemCode, int jobCode, int uniqueType);

// Money reward:
rsSendMoneyToUser(rsPLAYINFO*, int Money);
```

---

## NPC Script Files

NPC behavior is defined in `bin/Server/GameServer/NPC/*.npc` files (81 total). These are EUC-KR encoded text files. All parsing details and field-by-field reference are in [docs/data/npc-script-format.md](../data/npc-script-format.md).

The server load path for production NPC files is controlled by the GameServer config, not by the `szNpcInfoPath` variable in `OnSever.cpp:773` (`"GameServer\\npc\\"`) — that variable is only used for a GM preview feature in client builds.

### Quest-Relevant NPC Script Fields

The fields most important to the quest system (see `docs/data/npc-script-format.md` for full syntax):

| Field (Korean) | English meaning | Maps to |
|---|---|---|
| `*계급 N` | NPC type code | `wPlayClass[0]` → client quest dispatch (1001–1022) |
| `*속성 NPC` | Non-hostile character | `smCHAR_STATE_NPC = 0` |
| `*퀘스트파일 "path"` | Quest item definition file | `smCHAR_MONSTER_INFO.szQuestFile` |
| `*퀘스트이벤트 N` | Wing/event quest NPC code | `smCHAR_MONSTER_INFO.WingQuestNpc = N` |
| `*직업전환 N` | Job-change NPC type | `smCHAR_MONSTER_INFO.SkillChangeJob = N` |
| `*스킬수련` | Skill master NPC | `smCHAR_MONSTER_INFO.SkillMaster = TRUE` |
| `*텔레포트 N` | Teleport NPC code | `smCHAR_MONSTER_INFO.TelePortNpc = N` |
| `*자료트 N` | Alternate teleport code | parsed alongside `*텔레포트` |
| `*아이템에이징` | Item enhancement/aging NPC | `smCHAR_MONSTER_INFO.ItemAging = TRUE` |
| `*아이템연금` | Item alchemy NPC | `smCHAR_MONSTER_INFO.ItemMix` |
| `*대화 "text"` | NPC dialog line | appended to `lpNpcMessage[]` |
| `*퀘스트파라미터 N` | Quest parameter | `smCHAR_MONSTER_INFO.QuestParam` |

### Key NPC Files

| File | `*계급` | Role |
|---|---|---|
| `phillay-master.npc` | 1004 | Morayion master, 55LV 2nd-job quest |
| `phillay-store.npc` | 1002 | Ha-quest–related shop NPC |
| `ricarden-master.npc` | 1003 | Tempskron master, 55LV 2nd-job quest |
| `quest.npc` | — | Quest item NPC; uses `*퀘스트파일 "name\quest.zhoon"` |
| `7crystal.npc` | — | `*퀘스트이벤트 5` → WingQuestNpc=5 (sends QUEST_MESSAGE with code 5) |
| `BloodyBattle.npc` | — | `*퀘스트이벤트 18` (arena/Bloody Battle event) |
| `PRISTON.npc` | 0 | `*퀘스트이벤트 10`, `*계급 0` (Priston event NPC) |
| `milter.npc` | — | `*텔레포트 3` + `*자료트 3` with dialog; warp to Endless Tower 1F (field 40) |
| `phillay-imbue.npc` | — | `*아이템에이징` (item imbue/aging) |
| `Arad.npc` | — | `*아이템연금` (item alchemy) |
| `itempost.npc` | — | `*퀘스트파라미터` — mail/item delivery NPC |

---

## Complete Data Flow: NPC Click → Quest Reward

```
CLIENT                              NETWORK                     SERVER
------                              -------                     ------
Player clicks NPC
  playmain.cpp ~2456:
    State == smCHAR_STATE_NPC
    switch(wPlayClass[0]):
      1001-1013 → sinCheckLevelQuest*()
                  chaQuest.showFuryQuest()
      (fall-through always):
    HaCheckQuestNpc(wPlayClass[0])
      → chaQuest.HaCheckQuestElementary(npcNum, QuestKey, KindClan)
          checks Level <= 39, iJob_Index, QuestKeyCode
          → haElementaryQuest_X(npcNum)
              State machine advance

  Client also sends "click-attack" on NPC:
                                  →  TRANS_ATTACKDATA
                                        AttackState[31:16] = QuestCode
                                        AttackState[15:0]  = QuestParam

                                                          Svr_Damge.cpp:96
                                                          rsRecvAttackData_Old():
                                                            State == smCHAR_STATE_NPC (= 0)
                                                            → rsProcessQuest(QuestCode, QuestParam)
                                                              → sends QUEST_MESSAGE
                                                            → shop, skills, warehouse, etc.

                                  ←  smTRANSCODE_QUEST_MESSAGE
                                        WParam = quest code / NPC's QuestCode

  netplay.cpp:3710 handler:
    WParam == CHANGEJOB4     → sinBattleNpcResult(1)
    WParam == FURYOFPHANTOM  → chaQuest.RecvBattleNpcResult(1)
    else                     → sinMorayionNpcChangeJob_Two()

  -- Ha-quest reward path: --

  Quest state machine calls
  SendQuestCommandToServer(code, LParam, SParam, EParam)
    netplay.cpp:12336
    code in 0x0020-0x0028 → smWsockDataServer
    other codes           → smWsockServer
                                  →  smTRANSCODE_QUEST_COMMAND
                                        WParam = quest code
                                        LParam = step number

                                                          OnSever.cpp:25675
                                                          rsGetQuestCommand():
                                                            LEVEL85/90 → rsPutItem(reward)
                                                            CHANGEJOB4/FURYOFPHANTOM + arena flag
                                                              → OpenMonster_QuestArena()
                                                            #include "svrHaQuest.h"
                                                              switch(WParam):
                                                                case HAQUEST_CODE_*:
                                                                  check LParam (quest step)
                                                                  rsPutItem() / rsPutItemUnique()

  -- Arena battle path: --

  Start_QuestArena(code, Param1, Param2)
    netplay.cpp:12367
    sends on GetAreaServerSock() with LParam=QUEST_ARENA_FIELD(32)
    WarpField2(32) → teleport player
                                  →  smTRANSCODE_QUEST_COMMAND
                                        LParam = QUEST_ARENA_FIELD (32)

                                                          rsGetQuestCommand():
                                                            OpenMonster_QuestArena()
                                                              spawns boss at field 32
                                                              pos: (22091,9673)*fONE

  [Player fights boss in field 32]
  Boss defeated → server detects
                                  ←  smTRANSCODE_QUEST_MESSAGE
                                        WParam = CHANGEJOB4 or FURYOFPHANTOM

  netplay.cpp:3710:
    sinBattleNpcResult(1) or RecvBattleNpcResult(1)
```

---

## Quest Save/Load at Character Login

### Save (client → server)

1. `sinSaveQuest(&QuestInfo.Data)` serializes the currently active quest struct.
2. Returns the active quest's `CODE` → stored in `QuestInfo.wQuestCode[0]`.
3. `lpGameSaveInfo->QuestInfo = QuestInfo` (binary copy).
4. `lpGameSaveInfo->dwLevelQuestLog = dwLevelQuestLog` (bitmask of completed level quests).
5. `lpGameSaveInfo->dwElementaryQuestLog = haElementaryQuestLog` (bitmask of completed Ha quests).
6. `LastQuestInfo` ring buffer is also copied.

### Load (server → client)

1. Server sends `sGAME_SAVE_INFO` to client on login.
2. Client reads `wQuestCode[0]` from `QuestInfo` and calls `sinLoadQuest(CODE, &QuestInfo.Data)`.
3. `sinLoadQuest` dispatches by CODE to restore the correct global struct via `memcpy`.
4. If the restored quest has `State==100` (transient completion sentinel), the client immediately resets `State` to the stable final value (e.g., `State=3` for quests B, D, E, F).
5. `dwLevelQuestLog` and `dwElementaryQuestLog` bitmasks are restored to globals.
6. `GetSkillPoint_LevelQuest(Level, dwLevelQuestLog)` recalculates bonus skill points.

---

## Non-Obvious Conventions and Gotchas

1. **`svrHaQuest.h` is not a header.** It is raw C++ switch-case code `#include`d literally inside the function body of `rsGetQuestCommand()` in `OnSever.cpp:13093`. It has no include guards. It will break compilation if included anywhere else.

2. **`sinHaQuest.h/.cpp` vs `src/sinbaram/HaQuest.h/.cpp`**: The file `src/game/quests/sinHaQuest.cpp` is an almost-empty stub. All real Ha-quest logic is in `src/game/quests/HaQuest.cpp`. Do not edit the stub file expecting it to affect quest behavior.

3. **One active quest at a time.** `sinSaveQuest()` enforces a fixed priority ordering. If two quests are simultaneously in-progress (a bug state), the higher-priority one's data overwrites the lower one at save time, and the lower one's state is lost permanently.

4. **`State==100` is transient.** Writing `State=100` to a `sQUEST_ELEMENTARY` struct signals completion. On the next load from the server, the code detects this value and resets `State` to the stable final value. Never assume `State==100` is stable at rest.

5. **Ha-quest socket routing.** `SendQuestCommandToServer()` silently routes `HAQUEST_CODE_*` (0x0020–0x0028) to `smWsockDataServer` and everything else to `smWsockServer`. If you add quest codes in this range without awareness of this routing, packets may be silently dropped or misrouted.

6. **`*계급` repurposing.** For monsters this field is the monster class. For quest NPCs it is an arbitrary dispatch code in the range 1001–1022. The engine checks `wPlayClass[0]` directly; there is no separate "quest NPC" type field.

7. **NPC click is encoded as an attack.** The client sends a standard `TRANS_ATTACKDATA` packet when clicking an NPC. The server distinguishes NPCs from enemies by `smCharInfo.State == smCHAR_STATE_NPC` (= 0). The `AttackState` field is reused to encode `QuestCode` (upper 16 bits) and `QuestParam` (lower 16 bits).

8. **`*속성 NPC`** in `.npc` files means `State = FALSE` (= 0 = `smCHAR_STATE_NPC`). This is counterintuitive: the keyword `NPC` in the attribute field does not mean "this is an NPC type" in the OO sense — it just means "not an enemy." The value 0 is the NPC sentinel.

9. **EUC-KR encoding.** All `.npc` files and the Korean strings in source files are EUC-KR. Direct `grep` on Korean bytes in a UTF-8 terminal will fail. Use `LC_ALL=C grep` to search on raw bytes, or `iconv -f EUC-KR -t UTF-8 filename | grep pattern`.

10. **Quest arena is field 32.** `QUEST_ARENA_FIELD = 32` (`onserver.h:50`). The boss NPC is spawned at `QUEST_ARENA_NPC_POS_X/Z` (x=22091, z=9673, scaled by `fONE`). The player is warped there by `WarpField2(32)`. The arena warp packet goes on `GetAreaServerSock()`, NOT `smWsockServer` or `smWsockDataServer`.

11. **`HAQUEST_CODE_ELEMENTARY_X` (0x0027)** is used as the help code for the "level over" popup (`haQuestLevelOver` image), shown when a player > LV39 talks to the Ha NPC. It is not a real quest step; no server-side handler exists for this code.

12. **`QUESTBIT_LEVEL_85_2` does not exist.** The sinQuest bitmask only defines flags for `LEVEL_80_2` (64) and `LEVEL_90_2` (128). There is no separate bitmask for a "Level 85 chain 2" quest.

13. **Item codes are compile-time constants.** Expressions like `sinQT1|sin08` are C preprocessor macros that expand to hardcoded `DWORD` values. They are NOT looked up in any runtime item database. If the item category/index assignments in `sinbaram/sinMakeItem.h` (or equivalent) change, all reward logic in `svrHaQuest.h` and `rsGetQuestCommand` must be manually updated.

14. **`HaCheckQuestNpc` parameter sources are fully hardcoded.** The `QuestKey` and `KindClan` values passed to `HaCheckQuestElementary` come from compile-time constants in `HaCheckQuestNpc`, not from the `.npc` file or any runtime config. See the dispatch table in the "HaCheckQuestNpc" section above.

15. **5-second NPC interaction cooldown.** After any NPC interaction in `playmain.cpp`, `dwClassDelayTime = dwPlayTime + 1000*5` (line 2502) prevents repeated NPC dispatch for 5 seconds.

16. **GM preview NPC path.** `szNpcInfoPath = "GameServer\\npc\\"` at `OnSever.cpp:773` and the `SetNpcFileList()`/`szNpcFileList[]` variables in `playmain.cpp:1390` are used only by a GM-preview build feature. The production server loads NPC files via a separate config-driven path.

17. **`ITEM_UNIQUE_CODE_QUEST = 2`** (`smPacket.h`): quest items use unique-item infrastructure with this subtype code. `rsPutItemUnique()` marks the item accordingly.

18. **Fury of Phantom arena level check is `Level >= 99`**, not `Level >= 100`. The client `showFuryQuest()` checks `sinChar->Level < 100`, but the server guard is `lpPlayInfo->smCharInfo.Level >= 99`. A level-99 player can trigger the arena server-side even though the client won't show the quest at 99.

---

## Connections to Other Domains

- **Items** (`docs/gameplay/items.md`): `rsPutItem()` and `rsPutItemUnique()` are the primary mechanisms for quest item delivery. Item codes used in `svrHaQuest.h` switch-cases reference item category masks (`sinWC1`, `sinQT1`, etc.) combined with item indices (`sin01`–`sin23`).
- **Skills** (`docs/gameplay/skills.md`): `GetSkillPoint_LevelQuest()` awards bonus skill points from level quest completion. The quest timer UI is implemented as a continue-skill with code `CHANGE_ELEMENTARY_QUEST` and `UseTime = 4900`.
- **Characters/Classes** (`docs/gameplay/players-classes-stats.md`): Job-change quests gate character class advancement. `iJob_Index` (1=Tempskron, 2=Morayion) is derived from `sinChar->JOB_CODE`. `JOBCODE_MECHANICIAN`, `JOBCODE_FIGHTER`, etc. constants appear in `svrHaQuest.h` for job-specific item rewards.
- **Maps/Fields** (`docs/gameplay/maps-fields.md`): The quest arena is field 32 (`QUEST_ARENA_FIELD`). `WarpField2()` and `OpenMonster_QuestArena()` interact with the field system.
- **NPC Script Format** (`docs/data/npc-script-format.md`): All `.npc` file syntax, parser internals (`src/app/config/fileread.cpp`), the server load pipeline, and runtime dispatch are documented there. The current document focuses on quest mechanics and cross-links to that reference.
- **Combat/Damage** (`docs/gameplay/combat-damage.md`): `rsRecvAttackData_Old()` in `Svr_Damge.cpp` is the unified handler for both combat attacks and NPC interactions. NPC service dispatch lives inside that function.
