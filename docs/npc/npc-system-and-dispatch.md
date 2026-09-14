# NPC System & Dispatch

## Purpose

This document describes the NPC object model, runtime lifecycle, interaction dispatch, and packet flow for Priston Tale Classic. Every interactive NPC — merchants, warehouse keepers, skill masters, teleporters, quest givers, event NPCs — is represented as an `smCHAR` instance with `ActionPattern = 12` and `smCharInfo.State = smCHAR_STATE_NPC (= 0)`. The NPC's service type is encoded in `smCharInfo.wPlayClass[0]` (the field originally designed for monster boss class; values ≥ 1001 are repurposed as NPC quest-dispatch codes). The file-format details (`.npc` script keys, parser reference) are in [../data/npc-script-format.md](../data/npc-script-format.md). Quest-state machines and reward tables are in [../gameplay/quests-and-npc.md](../gameplay/quests-and-npc.md). The `smCHAR` class and all field definitions are in [../gameplay/character-system.md](../gameplay/character-system.md).

---

## Key Files

| File | Role |
|---|---|
| `src/shared/character.h` | `smCHAR` class declaration; `ActionPattern` field; `CHRMOTION_STATE_*` constants. |
| `src/shared/character.cpp` | `smCHAR::Main()` `case 12:` (lines 6188–6359): NPC think loop — motion, wander, idle; `SetTransPlayerInfo()` (line 9730); `SetMotionFromCode()` (line 2302). Also `case 12:` reassignment at line 5421 (arena boss reverts to NPC after defeating player in job-change quest). |
| `src/shared/smPacket.h` | `smCHAR_INFO` (line 644): `State`, `wPlayClass[2]`; `smCHAR_MONSTER_INFO` (line 547): all NPC service flags; `smTRNAS_PLAYERINFO` (line 1863): NPC spawn packet. `MONSTER_CLASS_BOSS=1` (line 2759). `JOBCODE_*` constants (lines 2735–2742). All `smTRANSCODE_*` packet codes (lines 14–495). |
| `src/shared/fileread.cpp` | `smCharDecode()` (line 4279): sole parser for `.npc` and `.inf` files; `wPlayClass[0]` written at line 4648–4650; `wPlayClass[1]` (model scale) at line 4655–4659. |
| `src/server/OnSever.cpp` | `STG_AREA::OpenNpc()` (line 6472): spawns NPC into `chrAutoPlayer[]`; `STG_AREA::LoadStage()` (line 7745): loads `.spc` → triggers `OpenNpc()`; `srLinkNpcItem()` (line 2155): resolves item codes to `sDEF_ITEMINFO*` pointers; `Server_AllocMemory()` (line 1367): allocates `chrAutoPlayer[AUTOPLAYER_MAX=2048]`; `smTRANSCODE_ADD_NPC` handler (line 21302); `smTRANSCODE_DEL_NPC` handler (line 21314). Path variable `szNpcInfoPath = "GameServer\\npc\\"` (line 773). |
| `src/server/onserver.h` | `AUTOPLAYER_MAX = 2048` (line 4); `FIX_CHAR_MAX = 100` (line 123); `STG_AREA` class (line 130) with `TransCharFixed[FIX_CHAR_MAX]` (line 155). |
| `src/server/Svr_Damge.cpp` | `rsRecvAttackData_Old()` (line 96): handles all NPC clicks arriving as attack packets; NPC dispatch block at lines 471–691. |
| `src/shared/netplay.cpp` | `SendAdd_Npc()` (line 7088): admin tool — packs and sends `smTRANSCODE_ADD_NPC`; `SendDelete_Npc()` (line 7124): sends `smTRANSCODE_DEL_NPC`; `smTRANSCODE_WHISPERMESSAGE` handler (line 2215): receives NPC dialog and activates talk animation/sound; `smTRANSCODE_WING_NPC` handler (line 3864): routes to teleport/quest functions; `smTRANSCODE_OPEN_WAREHOUSE` (line 3165), `smTRANSCODE_OPEN_MIXITEM` (line 3179), `smTRANSCODE_SKILL_MENU` (line 2685), `smTRANSCODE_OPEN_AGING` (line 3221), `smTRANSCODE_OPEN_SMELTING` (line 3229), `smTRANSCODE_OPEN_MANUFACTURE` (line 3238). |
| `src/shared/playmain.cpp` | `wPlayClass[0]` switch block (line 2456–2497): client NPC click dispatches sinQuest functions; `HaCheckQuestNpc()` call (line 2500); 5-second cooldown `dwClassDelayTime` (line 2502); admin NPC preview `SetNpcFileList()` (line 1397). |
| `src/shared/Damage.cpp` | `dm_SendTransDamage()` (line 202): client-side NPC "click" encoded as `smTRANSCODE_ATTACK_DAMAGE`; `case smCHAR_STATE_NPC:` at line 263 sets `AttackState = Resistance` (encodes quest code). |
| `src/client/sinbaram/HaQuest.cpp` | `HaCheckQuestNpc(int NpcCount)` (line 587): free function maps NPC codes 1014–1022 to `cHaQuest::HaCheckQuestElementary()`. |
| `bin/Server/GameServer/Field/*.spc` | Binary fixed-character placement files. Each entry is an `smTRNAS_PLAYERINFO` with `szModelName2` holding the NPC file path (e.g., `GameServer\npc\phillay-store.npc`). |
| `bin/Server/GameServer/NPC/*.npc` | NPC definition text files (EUC-KR). |

---

## The NPC as `smCHAR`: Fields That Identify an NPC

The same `smCHAR` class represents every in-world entity. Three fields distinguish an NPC from a player or monster:

### 1. `ActionPattern` (in `smCHAR`, `src/shared/character.h`)

Assigned by the server in `STG_AREA::OpenNpc()` at `src/server/OnSever.cpp:6516`:

```cpp
lpChar->ActionPattern = 12;
```

The `smCHAR::Main()` switch dispatches `case 12:` twice:
- `src/shared/character.cpp:6188`: NPCs with an **extended motion table** (`smMotionInfo->NpcMotionRate[CHRMOTION_EXT] != 0`) — handles walking, random motion selection from a weighted table.
- `src/shared/character.cpp:6267` (the `else` branch of the same `case 12:`): **plain NPCs** — stand, occasionally wander within `DistAroundDbl`, random idle animation.

Both paths share the same `case 12:` label. When a server-side arena boss NPC is defeated in a job-change quest it reverts to `ActionPattern = 12` at `src/shared/character.cpp:5421`.

`ActionPattern` values for non-NPC entities:
| Value | Role |
|---|---|
| `0` | Local player |
| `5` | Server-side monster / auto player |
| `10`/`11` | Wandering animal (shares with case 11) |
| `12` | **NPC** (both stationary and wandering) |
| `99` | Remote player (replays buffered motion) |
| `101` | Trade/party preview |

### 2. `smCHAR_INFO.State` (`src/shared/smPacket.h:654`)

```
smCHAR_STATE_NPC   = 0   // (smPacket.h:~500) non-hostile; set by *속성 NPC
smCHAR_STATE_ENEMY = 1   // hostile monster; set by *속성 적
smCHAR_STATE_USER  = 0x80 // player
```

Set by `smCharDecode()` at `src/shared/fileread.cpp:4590–4598`. In `rsRecvAttackData_Old()`, the branch `if (lpChar->smCharInfo.State)` at line 223 routes to monster damage logic; the `else` branch at line 471 is the **NPC service dispatch**. Any NPC that mistakenly has `State = 1` will be treated as a damageable enemy.

### 3. `smCHAR_INFO.wPlayClass[0]` (`src/shared/smPacket.h:729`)

```cpp
WORD  wPlayClass[2];   // [0] = NPC quest/service code; [1] = model scale
```

Comment in source: `계급 ( 몬스터의 보스설정 )` ("rank/class — monster boss setting"). For NPCs the field is repurposed:
- Values **1–999**: monster class codes (`MONSTER_CLASS_BOSS = 1` at `smPacket.h:2759`; `MONSTER_CLASS_HAMMER = 200`; `MONSTER_CLASS_GHOST = 300`).
- Values **1001–1022**: NPC quest-dispatch codes (see the dispatch table below).
- Value **0**: no quest trigger (most service-only NPCs like pure warehouse keepers).

Parsed from `.npc` file directive `*계급` at `src/shared/fileread.cpp:4648–4651`:
```cpp
if ( !NextFlag && lstrcmp( decode , "*계급" )==0 ) {
    p=GetWord(strBuff,p);
    lpCharInfo->wPlayClass[0] = atoi(strBuff);
    NextFlag = TRUE;
}
```

The keyword `*두목` (not `*보스`) hard-codes `wPlayClass[0] = MONSTER_CLASS_BOSS = 1` at `src/shared/fileread.cpp:4642–4645`.

`wPlayClass[1]` holds the model scale from `*모델크기` at line 4655–4659. Scale `1.0` (i.e., `(short)(atof*fONE) == fONE`) is remapped to `0` (no scale override).

### 4. `smCHAR_INFO.lpMonInfo` / `smCHAR::smMonsterInfo`

On the client, `smCHAR_INFO.lpMonInfo` points to an `smCHAR_MONSTER_INFO` instance for monsters and NPCs. On the server, the struct is embedded directly as `smCHAR::smMonsterInfo` (not via pointer); `lpMonInfo` in the wire-format `smCHAR_INFO` is sent as 0 (the client does not receive NPC service flags over the wire). The NPC's service flags are loaded server-side from the `.npc` file via `smCharDecode()`.

### 5. `smCHAR_INFO.szModelName` and `szModelName2`

- `szModelName[64]`: path to the 3D body model `.INI` file (from `*모양파일`). Loaded by `SetLoadPattern()` at `src/server/OnSever.cpp:6545`.
- `szModelName2[60]`: **repurposed** as the NPC `.npc` file path. In `STG_AREA::OpenNpc()` at line 6520, `lpFileName = lpChar->smCharInfo.szModelName2` and then `smCharDecode(lpFileName, ...)` is called to parse the `.npc` script. In `SendAdd_Npc()` (admin tool, `netplay.cpp:7099`), the selected `.npc` path is stored in `szModelName2` before transmission.

---

## NPC Spawn/Placement: From `.spc` to `chrAutoPlayer[]`

### Data chain

```
bin/Server/GameServer/Field/<field>.spc
  ↓ binary array of smTRNAS_PLAYERINFO (FIX_CHAR_MAX=100 entries per file)
  ↓ each entry has szModelName2 = "GameServer\npc\<name>.npc"
STG_AREA::LoadStage() (OnSever.cpp:7745)
  ↓ SetFieldInfoPath(szCharFixedFile, szFile, "spc")  (line 7760)
  ↓ LoadCharInfoFixed(szCharFixedFile)  (line 7761)
    ↓ fread(TransCharFixed, sizeof(smTRNAS_PLAYERINFO)*FIX_CHAR_MAX, 1, fp)  (line 6449)
  ↓ for each TransCharFixed[cnt] where .code != 0:
    OpenNpc(&TransCharFixed[cnt])  (line 7764)
```

### `STG_AREA::OpenNpc()` (`OnSever.cpp:6473`)

```cpp
int STG_AREA::OpenNpc( smTRNAS_PLAYERINFO *lpTransPlayerInfo )
```

Steps:
1. Duplicate-position guard (lines 6481–6491): scan `chrAutoPlayer[]` for an existing NPC at the same `(x,y,z)`. If found, return `FALSE`.
2. `srFindEmptyChar()` (line 6496): find a free slot in `chrAutoPlayer[AUTOPLAYER_MAX=2048]`.
3. `lpChar->Init()` (line 6498): zero all `smCHAR` fields.
4. Assign `lpChar->ActionPattern = 12` (line 6516).
5. `memcpy(&lpChar->smCharInfo, &lpTransPlayerInfo->smCharInfo, sizeof(smCHAR_INFO))` (line 6517).
6. Extract `.npc` file path from `smCharInfo.szModelName2` (line 6520).
7. If path non-empty: `smCharDecode(lpFileName, &lpChar->smCharInfo, &lpChar->smMonsterInfo, lpChar->szChatMessage)` (line 6525). This re-fills `smCharInfo` fields and populates `smMonsterInfo` with all service flags.
8. Random-position filtering (`rsOpenNPC_RandomPos`): if `OpenCount[1] != 0` and `(rsOpenNPC_RandomPos % OpenCount[1]) != OpenCount[0]`, the NPC is skipped (line 6527–6532). This is the `*출현간격` mechanism for selective NPC appearance.
9. Locale name override: if `smMonsterInfo.szName[0]` is non-null (set by `*E_NAME` in `.zhoon`), copy it over `smCharInfo.szName` (line 6535–6537) and clear `smMonsterInfo.szName`.
10. `srLinkNpcItem(lpChar)` (line 6539): resolve shop item codes from DWORD → `sDEF_ITEMINFO*`.
11. `MoveRange` → `DistAroundDbl` (line 6541–6542): controls wander radius.
12. `SetLoadPattern(szModelName)` (line 6545): queue async model load.
13. If no walk motion exists, set `MoveSpeed = 0` (stationary NPC) (line 6548–6551).

### `srLinkNpcItem()` (`OnSever.cpp:2155`)

Iterates `SellAttackItem[]`, `SellDefenceItem[]`, `SellEtcItem[]`. Each slot was stored as `(void*)(DWORD item code)` by the parser. It scans `DefaultItems[DefaultItemCount]` for a matching `CODE` and replaces the slot with a `sDEF_ITEMINFO*` pointer. If no match is found the slot is `NULL` and that item is silently dropped from the shop.

### Admin NPC placement

GM-only (`AdminMode >= 3`). Client picks a `.npc` from `char\npc\*.npc` via `SetNpcFileList()` (`playmain.cpp:1397`), sends `smTRANSCODE_ADD_NPC` via `SendAdd_Npc()` (`netplay.cpp:7088`). Server calls `STG_AREA::AddCharInfoFixed()` (`OnSever.cpp:6401`) which calls `OpenNpc()` and saves updated `.spc` via `SaveCharInfoFixed()`.

---

## `smCHAR_MONSTER_INFO`: NPC Runtime Descriptor

Defined at `src/shared/smPacket.h:547`. Populated by `smCharDecode()` from the `.npc` file. On the server, embedded directly as `smCHAR::smMonsterInfo` (not a pointer).

NPC-relevant fields (for full field list including monster combat fields see [../gameplay/character-system.md](../gameplay/character-system.md)):

```cpp
// Shop inventory (void* storing DWORD item codes, resolved to sDEF_ITEMINFO* by srLinkNpcItem)
int    SellAttackItemCount;          // *무기판매
void  *SellAttackItem[32];
int    SellDefenceItemCount;         // *방어구판매
void  *SellDefenceItem[32];
int    SellEtcItemCount;             // *잡화판매
void  *SellEtcItem[32];

// Service flags
int    SkillMaster;                  // *스킬수련 = TRUE
int    SkillChangeJob;               // *직업전환 N (2=Tempskron, 3=Morayion)
int    WareHouseMaster;              // *아이템보관 = TRUE
int    ItemMix;                      // *아이템조합=1, *아이템연금=200
int    ItemAging;                    // *아이템에이징 = TRUE
int    CollectMoney;                 // *모금함 = TRUE
int    GiftExpress;                  // *경품배달 = TRUE
int    EventGift;                    // *경품추첨 = TRUE
int    Smelting;                     // *아이템제련 = TRUE
int    Manufacture;                  // *아이템제작 = TRUE
int    MixtureReset;                 // *믹스처리셋 = TRUE
#ifdef _LANGUAGE_VEITNAM
int    WowEvent;                     // *꽝이지롱 = TRUE
#endif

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
char  *lpNpcMessage[NPC_MESSAGE_MAX]; // *대화 / *E_CHAT etc.
int    NpcMsgCount;
```

`NPC_MESSAGE_MAX = 20` (`src/shared/smPacket.h:542`).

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

**Codes 1014–1022** are handled exclusively by `HaCheckQuestNpc()` (`src/client/sinbaram/HaQuest.cpp:587`), which is called unconditionally after the `switch`. The `switch` has no cases for these values, so they fall through silently.

**JOBCODE constants** (`src/shared/smPacket.h:2735`):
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

`src/shared/Damage.cpp:263–269`:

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
| 10 | `WowEvent` (Vietnam only, `#ifdef _LANGUAGE_VEITNAM`) | Vietnam event | Sends captor whisper, calls `lpChar->Close()`, `return TRUE` |
| 11 | `EventGift` | Open prize lottery | `SendOpenEventGift(lpsmSock)` → `smTRANSCODE_OPEN_EVENTGIFT` (`0x4847004F`) |
| 12 | `GiftExpress` | Item delivery | Sends `smTRANSCODE_ITEM_EXPRESS` (`0x48478A80`) |
| 13 | `WingQuestNpc` | Wing/quest event | Sends `smTRANSCODE_WING_NPC` (`0x4847005D`) with `WParam=WingQuestNpc`, `LParam=0` |
| 14 | `TelePortNpc` | Teleport | Sends `smTRANSCODE_WING_NPC` with `WParam=(TelePortNpc==3 ? -1 : 0)`, `LParam=TelePortNpc` |
| 15 | `StarPointNpc && player.Level >= StarPointNpc` | Star point shop | Sends `smTRANSCODE_OPEN_STARPOINT` (`0x48478A10`) |
| 16 | `GiveMoneyNpc` | Money donation | Sends `smTRANSCODE_OPEN_GIVEMONEY` (`0x48478A14`) |
| 17a | `EventNPC == 5` | SOD ticket booth | Sends `smTRANSCODE_OPEN_COLLECT` (`0x4847004A`) with `WParam=5` |
| 17b | `EventNPC != 0 && EventNPC != 5` | Other event NPC | `SendOpenEvent(lpChar, lpPlayInfo, EventNPC)` |
| 17c | `EventNPC != 0` (any) | Attack animation | `lpChar->SetMotionFromCode(CHRMOTION_STATE_ATTACK)` if `MotionInfo->State < 0x100` |
| 18 | `ItemAging` | Item aging/enchant | `SendOpenAgingItem(lpsmSock)` → `smTRANSCODE_OPEN_AGING` (`0x4847004D`) |
| 19 | `ClanNPC` | Clan menu | `SendOpenClanMenu(lpsmSock)` → `smTRANSCODE_OPEN_CLANMENU` (`0x48478A00`) |
| 20 | `BlessCastleNPC` | Bless Castle management | `rsSendBlessCastInfo(lpPlayInfo, BlessCastleNPC)` |
| 21 | `PollingNpc` | Survey | Sends `smTRANSCODE_PUBLIC_POLLING` (`0x50320A70`) with `WParam=PollingNpc` |
| 22 | `szMediaPlayNPC_Title && szMediaPlayNPC_Path` | Video stream NPC | Sends `smTRANSCODE_MEDIA_NPC` (`0x4847005F`): `szMessage` = path + `\0` + title |
| 23 | `MixtureReset` | Mixture reset | `SendOpenMixtureItemReset(lpsmSock)` → `smTRANSCODE_OPEN_MIXTURE_RESET` (`0x484700A6`) |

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
    case 3: TeleportDungeon();             // Lost Tower / Pluto dungeon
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

NPCs are broadcast to nearby players like any other world entity via `smTRANSCODE_PLAYERINFO` packets. The area server finds players in range and sends each one the NPC's `smTRNAS_PLAYERINFO` with `State = 0` (`smCHAR_STATE_NPC`). The client's `RecvPlayData()` / `SetTransPlayerInfo()` handler at `character.cpp:9730` populates the local `smCHAR` instance:

```cpp
int smCHAR::SetTransPlayerInfo( smTRNAS_PLAYERINFO *lpTransPlayerInfo ) {
    memcpy( &smCharInfo, &lpTransPlayerInfo->smCharInfo, sizeof(smCHAR_INFO) );
    // loads 3D model from szModelName (NOT szModelName2 - that's server-only)
    if ( !PatLoading )
        AddLoaderPattern( (smCHAR*)&Head, smCharInfo.szModelName, smCharInfo.szModelName2 );
    pX = lpTransPlayerInfo->x; pY = ...; pZ = ...;
    FormSetPlayerInfo();
    ...
}
```

The client does NOT call `smCharDecode()` on the `.npc` file from `szModelName2`. The client has no knowledge of the NPC's services at model-load time — it learns them only when the server sends service-specific packets in response to a click.

Exception: admin NPC preview mode (`AdminCharMode = 1`, `playmain.cpp:1446`) does call `smCharDecode()` client-side for the admin to preview NPC appearance, but with `lpMonInfo = 0` so no service flags are loaded.

---

## Monster vs NPC: Key Distinctions

| Aspect | Monster | NPC |
|---|---|---|
| `smCharInfo.State` | `smCHAR_STATE_ENEMY = 1` | `smCHAR_STATE_NPC = 0` |
| `ActionPattern` | `5` (server monster AI) | `12` (idle/wander) |
| `smCharInfo.lpMonInfo` | non-null (pointer to combat stats) | non-null (pointer to service flags) |
| `.npc` vs `.inf` file | `bin/Server/GameServer/monster/*.inf` | `bin/Server/GameServer/NPC/*.npc` |
| Click behavior | Damage dealt, can die | Service opened, invulnerable |
| `wPlayClass[0]` | `MONSTER_CLASS_BOSS=1` or `0` | 0 or 1001–1022 (quest codes) |
| Loaded by | `InitMonster()` via `FindFirstFile("*.inf")` | `STG_AREA::OpenNpc()` via `.spc` entries |
| Death handling | Full drop/exp logic | Not applicable (NPCs have no combat stats) |

Note: Some `.npc` files define "NPC monsters" (e.g., `bronzWolverin.npc`, `goldenWolverin.npc`, `fury.npc`) with `*속성 NPC` (State=0) but also event codes and model references used for event battles. These are spawned by the event system, not by `.spc`.

---

## `smCHAR_INFO.wPlayClass` Field Layout

`src/shared/smPacket.h:729`:
```cpp
WORD  wPlayClass[2];   // 계급 (몬스터의 보스설정)
```

| Index | Set by | Meaning |
|---|---|---|
| `[0]` | `*계급 N` in `.npc` → `fileread.cpp:4648–4651` | NPC quest/service dispatch code (0 = none; 1 = boss; 1001–1022 = quest NPC codes). Also used for monster boss class (`MONSTER_CLASS_BOSS=1`). |
| `[1]` | `*모델크기 F` in `.npc` → `fileread.cpp:4655–4659` | Model scale as `(short)(atof * fONE)`. `fONE = 256`. Value `0` = no scale. Value `256` (1.0×) is remapped to `0`. Used in admin NPC preview at `playmain.cpp:4653–4682` (temporarily zeroed for rendering, then restored). |

---

## Packet Code Quick Reference for NPC Operations

All codes are `DWORD` constants from `src/shared/smPacket.h`:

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

6. **NPC service flags are server-side only.** The client does not parse `.npc` files for service flags at runtime (except admin preview with `lpMonInfo=NULL`). The client opens service windows only when the server explicitly sends the corresponding packet. If you add a new `.npc` with a service flag but forget to call the corresponding `Send*()` function server-side, the client will never open that window.

7. **Multiple services fire simultaneously.** A single NPC click can result in the server sending 5+ packets (dialog + shop + skill menu + warehouse etc.). All conditions are checked sequentially; there is no early-exit except for `rsProcessQuest()` returning `TRUE` at step 1.

8. **`MouseItem.Flag` prevents NPC clicks.** If the player is holding an item on their cursor (`MouseItem.Flag == TRUE`), `dm_SendTransDamage()` returns `FALSE` for NPC targets at `Damage.cpp:265`. The click is silently ignored.

9. **`szModelName2` dual use.** The `smCHAR_INFO.szModelName2[60]` field normally holds the secondary (head) model file. For NPCs, the server overwrites it with the `.npc` file path before calling `smCharDecode()` in `OpenNpc()`, and then `smCharDecode()` populates `szModelName` (the correct model) back into `smCharInfo.szModelName`. When the NPC's `smCHAR_INFO` is sent to clients as part of `smTRANSCODE_PLAYERINFO`, `szModelName2` may still contain the `.npc` path — the client's `SetTransPlayerInfo()` passes it to `AddLoaderPattern()`, but the client-side pattern loader presumably ignores a `.npc` extension (UNVERIFIED: the client may silently fail to load a model from a `.npc` path and use only `szModelName`).

10. **`FIX_CHAR_MAX = 100` per area.** Each `STG_AREA` has `TransCharFixed[100]`. A single map/field cannot have more than 100 NPC placements from its `.spc` file. This is separate from `AUTOPLAYER_MAX = 2048` (the total server-wide slot pool for all live NPCs + monsters + summons).

11. **The `*두목` keyword (not `*보스`).** The boss-class keyword parsed in `fileread.cpp` is `*두목` (line 4642), not `*보스`. `*보스` does not appear as an NPC script keyword. This is counterintuitive given the Korean word `보스` means "boss."

12. **Shop items use `void*` to store `DWORD` codes (32-bit assumption).** `SellAttackItem[32]` is `void*[]` but stores integer item codes cast to `void*`. `srLinkNpcItem()` casts them back to `DWORD` to look up in `DefaultItems[]`. This is a 32-bit-only pattern (`sizeof(void*) == sizeof(DWORD) == 4`).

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
