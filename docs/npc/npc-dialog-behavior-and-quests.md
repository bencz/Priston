# NPC Dialog, Behavior & Quest Hooks

## Purpose

This document describes the runtime behavior of NPCs in Priston Tale Classic: how dialog text is stored and delivered, how NPC idle animation and wandering work on the server, how players trigger quest interactions through NPCs, how the client dispatches quest logic from NPC clicks, and how quest rewards are granted. This is a runtime-behavior reference for LLMs that will fix bugs or add features; it presumes knowledge of the data format documented in [`docs/data/npc-script-format.md`](../data/npc-script-format.md) and the full quest-system architecture in [`docs/gameplay/quests-and-npc.md`](../gameplay/quests-and-npc.md). Those documents must be cross-consulted; this document does not repeat their content but supplements it with precise runtime detail.

---

## Key Files

| File | Role |
|---|---|
| `src/app/config/fileread.cpp` | Sole NPC data parser. `smCharDecode()` at line 4279. Dialog string pool (`SetNPCMsg`, `szSvr_NpcMsgs`, `dwSvr_NpcMsgCode`) at lines 36–78. |
| `src/network/protocol/smPacket.h` | `smCHAR_MONSTER_INFO` (line 547): NPC runtime descriptor with `lpNpcMessage[]`, `NpcMsgCount`, `QuestCode`, `QuestParam`, service flags. `smCHAR_INFO` (line 644): base character data with `szName`, `State`, `wPlayClass[]`. `smCHAR_STATE_NPC=0`, `smCHAR_STATE_ENEMY=1`, `smCHAR_STATE_USER=0x80` at line 500. `NPC_MESSAGE_MAX=20` at line 542. |
| `src/game/actors/character.h` | `smCHAR` class declaration. `szChatMessage[256]` at line 503, `dwChatMessageTimer` at line 504. `ActionPattern` (integer field controlling AI mode). `lpTalkModelParent`, `lpTalkMotionInfo` (talk-animation state) at lines 547–548. |
| `src/game/actors/character.cpp` | NPC AI loops: `switch(ActionPattern)` at line 4075. `case 10` (Animal/wander) at line 6111. `case 11` (NPC basic) at line 6112. `case 12` (NPC advanced) at line 6188. Arena-boss NPC behavior (Fury of Phantom / 4th job) inside `case 5` at lines 5409–5470. |
| `src/app/playmain.cpp` | Client NPC click handler. `switch(wPlayClass[0])` at line 2456, `HaCheckQuestNpc(wPlayClass[0])` at line 2500, 5-second cooldown at line 2502. Attack-packet encoding at line 2441 (`attack_RegState`). |
| `src/network/dispatch/netplay.cpp` | `smTRANSCODE_WHISPERMESSAGE` handler at line 2215: writes `szChatMessage` into the target `smCHAR`; for NPC targets (`smCHAR_STATE_NPC`), copies to `chrEachPlayer.szChatMessage` and triggers talk-sound at line 2242. `SendQuestCommandToServer()` at line 12336. `Start_QuestArena()` at line 12367. |
| `src/server/Svr_Damge.cpp` | Server NPC service dispatch, `rsRecvAttackData_Old()` starting at line 471. NPC dialog selection at lines 484–505. Full service-dispatch sequence at lines 478–700. |
| `src/server/OnSever.cpp` | `rsProcessQuest()` at line 13023. `rsGetQuestCommand()` at line 13059. `OpenMonster_QuestArena()` at line 3712 (arena boss spawn). `szNpcInfoPath = "GameServer\\npc\\"` at line 773. |
| `src/server/svrHaQuest.h` | Switch-case fragment `#include`d inside `rsGetQuestCommand()` at `OnSever.cpp:13093`. All Ha-quest item reward logic. |
| `src/game/quests/HaQuest.h` | `cHaQuest` class definition and `HAQUEST_CODE_*` constants. |
| `src/game/quests/HaQuest.cpp` | `HaCheckQuestNpc()` at line 587. `cHaQuest::HaCheckQuestElementary()` at line 108. Elementary quest state machines `haElementaryQuest_A()` through `haElementaryQuest_G()`. `showFuryQuest()`, `RecvBattleNpcResult()`. |
| `src/game/quests/sinQuest.h` | `SIN_QUEST_CODE_*` constants, monster-ID constants, quest structs `sQUEST_CHANGEJOB` and `sQUEST_CHANGEJOB3`. |
| `src/game/quests/sinQuest.cpp` | Global quest state instances (`sinQuest_ChangeJob`, `sinQuest_Level30`, etc.). `sinLoadQuest()` at line 278. `sinCheckLevelQuest*()` functions. |
| `bin/Server/GameServer/NPC/*.npc` | NPC data files (81 total, EUC-KR encoded). |
| `bin/Server/GameServer/NPC/name/*.zhoon` | English/locale sidecar overlays (183 files). |

---

## NPC Identity: `smCHAR` with `State == smCHAR_STATE_NPC`

NPCs are instances of the same `smCHAR` class that is used for players and monsters. The distinguishing sentinel is `smCHAR_INFO.State == smCHAR_STATE_NPC (= 0)` (`src/network/protocol/smPacket.h:500`). Enemy monsters have `State == 1`; player characters have `State == 0x80`.

The NPC's service capabilities are stored in the embedded `smCHAR_MONSTER_INFO smMonsterInfo` sub-struct (accessed directly on server-side `smCHAR` objects, or via `lpMonInfo` pointer in the client's copy). Service flags are all integers initialized from `.npc` file parser keys.

The field `smCHAR_INFO.wPlayClass[0]` is repurposed for NPCs as a quest-dispatch code in the range 1001–1022. For monsters, the same field holds the monster class code (e.g., `MONSTER_CLASS_BOSS=1`). Do not confuse the two; values below 1000 in `.npc` files are monster-class codes, not NPC dispatch codes.

---

## Dialog Storage: `lpNpcMessage[]` and the String Pool

### Pool Architecture

All NPC dialog strings are interned at load time into a flat global array. Defined in `src/app/config/fileread.cpp:36-42`:

```cpp
// Server build (_W_SERVER defined):
#define SVR_NPC_MSG_MAX  1024
char  szSvr_NpcMsgs[SVR_NPC_MSG_MAX][256];   // 1024 strings, 256 bytes each
DWORD dwSvr_NpcMsgCode[SVR_NPC_MSG_MAX];      // parallel checksum array

// Client build (admin NPC-preview):
#define SVR_NPC_MSG_MAX  32
char  szSvr_NpcMsgs[SVR_NPC_MSG_MAX][128];   // 32 strings, 128 bytes each
DWORD dwSvr_NpcMsgCode[SVR_NPC_MSG_MAX];
```

`int NpcMsgCount = 0;` (`src/app/config/fileread.cpp:45`) tracks used slots.

### `SetNPCMsg(char* szMsg)` (`src/app/config/fileread.cpp:53`)

Called by the parser for every `*대화` / `*E_CHAT` / `*C_CHAT` etc. line. Logic:

1. If `NpcMsgCount >= SVR_NPC_MSG_MAX`: returns NULL (string silently dropped).
2. Computes `dwCode = GetSpeedSum(szMsg)` (a fast checksum).
3. Linearly scans `szSvr_NpcMsgs[0..NpcMsgCount-1]` for an entry whose checksum matches and whose `lstrcmp` also matches. If found, returns the existing pointer (deduplication).
4. Otherwise: writes the string at `szSvr_NpcMsgs[NpcMsgCount]`, increments `NpcMsgCount`, returns the pointer.

The returned pointer is then written into `smCHAR_MONSTER_INFO.lpNpcMessage[NpcMsgCount]` and `NpcMsgCount` is incremented on the NPC struct. Up to 20 dialog lines per NPC (`NPC_MESSAGE_MAX = 20`, `src/network/protocol/smPacket.h:542`).

### Dialog Parsing in `smCharDecode`

The `*대화` key parser (`src/app/config/fileread.cpp:4453`) calls `SetNPCMsg()` only when both `lpDialogMessage != NULL` (a caller-provided buffer that each dialog line overwrites) and `lpMonInfo != NULL` (server-side loading). The locale override keys (`*E_CHAT`, `*C_CHAT`, `*J_CHAT`, etc.) at `src/app/config/fileread.cpp:4582` follow the same rule. During client admin-mode loading, `lpMonInfo=0`, so service flags and pool entries are never populated.

### Single-Line Cache: `szChatMessage`

`OpenNpc()` passes `lpChar->szChatMessage` itself as `lpDialogMessage` (`src/Server/OnSever.cpp:6527`). Every dialog key (`*대화` and the compiled locale `*X_CHAT` key) `lstrcpy`s its line into that buffer (`src/app/config/fileread.cpp:4504–4549`), so after parsing `smCHAR.szChatMessage[256]` (declared at `src/game/actors/character.h:453`) holds the **last** dialog line parsed, not the first. This field is used by the server as the quick-access single-line message when `NpcMsgCount <= 1`; a non-empty `szChatMessage` is also the precondition for sending any dialog. When `NpcMsgCount > 1`, the server picks a random entry from `lpNpcMessage[]` instead (`src/Server/Svr_Damge.cpp:503–523`).

---

## Dialog Delivery at Runtime

### Server: Selecting and Sending a Dialog Line

Inside `rsRecvAttackData_Old()` in `src/server/Svr_Damge.cpp:484`, after confirming the target is a normal NPC (`smCHAR_STATE_NPC`) and the 1.5-second per-player rate limit has elapsed:

```cpp
if (lpChar->szChatMessage[0] &&
    (!lpChar->smMonsterInfo.EventNPC || lpChar->smMonsterInfo.EventNPC == 5)) {
    // Guard: EventNPC==5 (SOD booth) suppresses dialog; other EventNPC values are allowed.
    if (lpChar->smMonsterInfo.NpcMsgCount > 1) {
        // Multi-message: pick one at random
        lstrcpy(TransChatMessage.szMessage,
            lpChar->smMonsterInfo.lpNpcMessage[rand() % lpChar->smMonsterInfo.NpcMsgCount]);
    } else {
        // Single message: use the cached single-line copy
        lstrcpy(TransChatMessage.szMessage, lpChar->szChatMessage);
    }
    TransChatMessage.code = smTRANSCODE_WHISPERMESSAGE;
    TransChatMessage.dwIP = 0;
    TransChatMessage.dwObjectSerial = lpChar->dwObjectSerial;
    TransChatMessage.size = 32 + lstrlen(TransChatMessage.szMessage);
    lpsmSock->Send(&TransChatMessage, TransChatMessage.size, TRUE);
}
```

Selection is purely random (`rand() % NpcMsgCount`) — no ordering, no cooldown between specific lines. Each click draws one random line.

### Client: Receiving the Dialog (`src/network/dispatch/netplay.cpp:2215`)

The `smTRANSCODE_WHISPERMESSAGE` handler:

1. Finds the source `smCHAR` by `dwObjectSerial` via `FindAutoPlayer()`.
2. Copies the string into `lpChar->szChatMessage`.
3. Sets `lpChar->dwChatMessageTimer = dwPlayTime + 1000*5` (5-second display window).
4. **NPC-specific branch** (line 2242): when `lpChar->smCharInfo.State == smCHAR_STATE_NPC`:
   - Calls `FindTalkSound(lpChar->szChatMessage)` — if no existing sound playing for this text, calls `StopTalkSound()`, copies the global talk-sound name into `g_szPlayTalkSoundName`, and stores the checksum in `g_PlayTalkSoundSum`. This triggers ambient NPC voice/ambient sound.
   - Copies the message into `chrEachPlayer.szChatMessage` (the nearby-player companion buffer used for dialog bubble display).
   - Sets `chrEachPlayer.TalkSoundSum = g_TalkSoundSum`.

### Client: Rendering the Dialog Bubble

The dialog text from `chrEachPlayer.szChatMessage` is drawn in `src/app/playmain.cpp:4695`:

```cpp
if (chrEachPlayer.szChatMessage[0]) {
    dist = lstrlen(chrEachPlayer.szChatMessage);
    // ... calculate 2D screen position above NPC ...
    DrawMessage(MidX-dist, MidY-(h>>1)+h+8, chrEachPlayer.szChatMessage, 36, BOX_ONE);
}
// Fallback: if chrEachMaster has its own message, mirror to chrEachPlayer:
if (chrEachMaster->szChatMessage[0])
    lstrcpy(chrEachPlayer.szChatMessage, chrEachMaster->szChatMessage);
```

The bubble is displayed above the NPC for 5 seconds (timer in `dwChatMessageTimer`). There is no paged dialog window for NPC lines — the text appears as a floating overhead message in the 3D world.

### Conditional Dialog (Quest State)

There is **no conditional dialog** mechanism in the dialog system itself. The `.npc` format has no if/else branching, no quest-state checks within the message list. All lines in `lpNpcMessage[]` are eligible for random selection on every click, regardless of whether a quest is active or complete. Conditional behavior is implemented instead through the quest state machines: the client-side quest functions (`sinCheckLevelQuest*`, `haElementaryQuest_*`) show their own UI popups (`.sin` image dialogs) based on quest state, independently of the NPC's static dialog lines. The NPC text and the quest popup coexist on the same click.

---

## NPC Idle Behavior and Wandering

NPCs have no monster-AI combat logic. Their runtime `ActionPattern` integer (a field of `smCHAR`) selects the behavior mode. The switch is at `src/game/actors/character.cpp:4075`. Three values are used for NPC-type entities:

### ActionPattern 10: Animal / Wandering (`character.cpp:6111`)

Both case 10 and 11 share the same code block (fall-through):

- If currently `CHRMOTION_STATE_WALK`: advance position by `SERVER_CHAR_SKIP` units via `MoveAngle()`. If still walking after move, reset to walk.
- Otherwise: reset to `CHRMOTION_STATE_STAND`.
- Advance `frame += SERVER_CHAR_FRAME_STEP`. When the animation frame passes `EndFrame*160`:
  - Probability branch: `cnt = rand() % ANGCLIP`. If `((cnt >> 2) & 3) == 0` (~25% chance):
    - For ActionPattern **10** (Animal): tries `SetMotionFromCode(CHRMOTION_STATE_SOMETIME)`. If SOMETIME motion not found, sets a random `Angle.y` and transitions to `CHRMOTION_STATE_WALK`.
    - For ActionPattern **11** (NPC basic): tries `SetMotionFromCode(TRUE)` (a special-case call that picks any available motion). If that fails, sets random `Angle.y` and transitions to WALK.
  - Otherwise (~75% chance): sets random `Angle.y` and transitions to WALK.
  - Leash check on WALK: if `(pX - PosiAround.x)^2 + (pZ - PosiAround.z)^2 > DistAroundDbl`, calls `SetTargetPosi(PosiAround)` to walk back toward spawn point.
- Overlap avoidance (line 6174): if `OverLapPosi && lpCharOverLap`, turns away from the overlapping character and walks.

The key difference between 10 and 11 is that **ActionPattern 10** can play `CHRMOTION_STATE_SOMETIME` (idle expression animations defined in the model file), while **ActionPattern 11** does not — it uses any available motion via `SetMotionFromCode(TRUE)`.

### ActionPattern 12: NPC Advanced (`character.cpp:6188`)

This mode supports weighted random motion selection via the `smMODELINFO.NpcMotionRate[]` and `smMODELINFO.NpcMotionRateCnt[]` tables.

**Branch A — `NpcMotionRate[CHRMOTION_EXT]` is non-zero** (line 6192): The NPC has a motion-rate table.

- Handle WARP motion: if current state is `CHRMOTION_STATE_WARP`, advance frames and call `Close()` when complete (used for special-event NPC disappearance).
- On WALK: advance position. If position unchanged (stuck), pick a new `TalkCnt = rand() % 100` and look up `smMotionInfo->NpcMotionRateCnt[TalkCnt]`. If the next motion is also WALK, check leash distance. Otherwise, force `MotionInfo->State = CHRMOTION_STATE_STAND`.
- Advance `frame += SERVER_CHAR_FRAME_STEP`. When past EndFrame:
  - If WALK: loop (re-enter walk from StartFrame).
  - Otherwise (unless `dwCharSoundCode == snCHAR_SOUND_FURY`, i.e. the Fury of Phantom boss): pick `TalkCnt = rand() % 100`, look up `NpcMotionRateCnt[TalkCnt]`, call `ChangeMotion(TalkCnt)`. If new motion is WALK, check leash; else pick random `Angle.y`.
  - Fury boss exception: always transitions to `CHRMOTION_STATE_STAND` instead of the random table, because the Fury boss has combat logic that overrides idle.

**Branch B — `NpcMotionRate[CHRMOTION_EXT]` is zero** (line 6266): Same as ActionPattern 11 logic with WARP handling added.

### ActionPattern Assignment at Spawn

When `InitMonster()` spawns an NPC-type entity, the `ActionPattern` is set from the `.inf`/`.npc` file's `*행동패턴` (behavior-pattern) key if present, or defaults to a hardcoded value. Town NPCs are typically assigned 11 or 12 in their model files. The specific value determines which idle branch runs. Monster-type entities receive `ActionPattern = 5` (full monster AI).

The **arena boss NPCs** (`snCHAR_SOUND_NPC_SKILLMASTER` and `snCHAR_SOUND_NPC_MAGICMASTER` sound codes) start with `ActionPattern = 5` for combat, but transition to `ActionPattern = 12` when their HP drops to or below `smCharInfo.Life[1] >> 4` (6.25% of max HP): `character.cpp:5421`. At that point, they stop fighting and revert to NPC-idle behavior, notifying the linked player of the quest arena result via `rsProcessQuest()`.

### NPC Position and Leash

Each `smCHAR` has `PosiAround` (spawn point in world fixed-point) and `DistAroundDbl` (squared leash radius). When an NPC walks (ActionPattern 10, 11, or 12), after each animation cycle it checks whether `dist^2 > DistAroundDbl` and, if so, calls `SetTargetPosi(PosiAround)` to walk back. Leash radius is set at spawn time from `.spc` placement data.

### Talk Animation (`lpTalkModelParent`, `lpTalkMotionInfo`)

Fields declared at `src/game/actors/character.h:547-548`:

```cpp
smMODELINFO  *lpTalkModelParent;   // Model that owns the talk-animation sub-model
smMOTIONINFO *lpTalkMotionInfo;    // The specific talk-motion to blend/switch
```

These support the face/expression animation system documented in the model file format (`*표정모션파일`, `*표정애니`, etc. keywords parsed in `src/app/config/fileread.cpp:125-178`). When a model has a `lpTalkLink` attachment (a separate face/head model for lip-sync/expressions), the `DISP_MODE_PATTALK` display mode drives the talk animation separately from the body animation. The talk-animation model and motion pointers are populated by `smCharDecode` when the parent model has a `*표정모션파일` entry. The `ActionPattern 101` case (enlarged character display, `character.cpp:6918`) also maintains a separate `TalkFrame` counter.

UNVERIFIED: The exact conditions under which `lpTalkMotionInfo` is activated on NPC dialog receipt are not confirmed from source. The `DISP_MODE_PATTALK (= 4)` constant at `src/game/actors/character.h:111` exists, and `smDPAT.lpTalkLink` is declared at `src/game/actors/character.h:65`, but the rendering path from dialog-received to face-animation-start was not traced to a confirmed call site in the available source.

---

## NPC Click → Service Dispatch: The Full Sequence

### Client Side: Attack Packet Encoding (`src/app/playmain.cpp:2440-2511`)

When a player clicks an NPC, the client does two things:

1. **Quest dispatch** (if `dwClassDelayTime < dwPlayTime` and `wPlayClass[0] != 0`):
   - `switch(wPlayClass[0])` at line 2456 dispatches sinQuest level-quest functions for codes 1001–1013.
   - Unconditionally calls `HaCheckQuestNpc(wPlayClass[0])` at line 2500 for Ha-quest dispatch (codes 1014–1022).
   - Sets `dwClassDelayTime = dwPlayTime + 1000*5` (5-second cooldown).

2. **Attack packet** (always): calls `dm_SendTransDamage()` with `attack_RegState` encoding quest info in `AttackState`:
   - `AttackState[31:16]` = active quest code (from `sinQuest_ChangeJob2.CODE << 16`).
   - `AttackState[15:0]` = quest parameter (e.g., whether a quest item is in inventory).
   - This reaches the server as a `TRANS_ATTACKDATA` packet.

### Server Side: `rsRecvAttackData_Old()` (`Svr_Damge.cpp:471`)

Rate-limited by 1.5-second per-player cooldown (`abs(dwLastAttackTime - dwTime) > 1500`). The full sequential dispatch:

1. **Quest code check** (line 478): if `lpChar->smMonsterInfo.QuestCode != 0` and `QuestCode == (AttackState >> 16)`, calls `rsProcessQuest(playInfo, char, QuestCode, QuestParam)` and returns early (no further service dispatch).
2. **Dialog send** (line 484): if `szChatMessage[0]` and EventNPC check passes, sends random dialog line as `smTRANSCODE_WHISPERMESSAGE`.
3. **Shop** (line 507): if any sell count non-zero, `SendShopItemList()`.
4. **Skill master** (line 515): `SendSkillMenu(sock, char, SkillChangeJob)`.
5. **Warehouse** (line 524): `SendOpenWareHouse()`.
6. **ItemMix** (line 529): `SendOpenMixItem(sock, ItemMix)` — `ItemMix=1` opens item-combination UI, `ItemMix=200` opens alchemy UI.
7. **Smelting** (line 535): `SendOpenSmelting()`.
8. **Manufacture** (line 540): `SendOpenManufacture()`.
9. **CollectMoney** (line 544): `SendOpenCollectMoney()`.
10. **WowEvent** (line 548, Vietnam-only): sends captor message and closes NPC.
11. **EventGift** (line 563): `SendOpenEventGift()`.
12. **GiftExpress** (line 567): sends `smTRANSCODE_ITEM_EXPRESS`.
13. **WingQuestNpc** (line 578): sends `smTRANSCODE_WING_NPC` (`WParam=WingQuestNpc`, `LParam=0`).
14. **TelePortNpc** (line 587): sends `smTRANSCODE_WING_NPC` (`WParam=-1` if `TelePortNpc==3`, else `WParam=0`; `LParam=TelePortNpc`).
15. **StarPointNpc** (line 599): if `player.Level >= StarPointNpc`, sends `smTRANSCODE_OPEN_STARPOINT`.
16. **GiveMoneyNpc** (line 612): sends `smTRANSCODE_OPEN_GIVEMONEY`.
17. **EventNPC** (line 631): value 5 → `smTRANSCODE_OPEN_COLLECT(WParam=5)`; else `SendOpenEvent()`.
18. **ItemAging** (line 647): `SendOpenAgingItem()`.
19. **ClanNPC** (line 652): `SendOpenClanMenu()`.
20. **BlessCastleNPC** (line 657): `rsSendBlessCastInfo(playInfo, BlessCastleNPC)`.
21. **PollingNpc** (line 663): sends `smTRANSCODE_PUBLIC_POLLING(WParam=PollingNpc)`.
22. **Media NPC** (line 670): if both `szMediaPlayNPC_Title` and `szMediaPlayNPC_Path` non-null, sends `smTRANSCODE_MEDIA_NPC`.
23. **MixtureReset** (line 689): `SendOpenMixtureItemReset()`.

Multiple services can fire on a single click if multiple flags are set on the NPC. The dialog send (step 2) is not suppressed by any service flag except `EventNPC==5`.

---

## `wPlayClass[0]` as Quest-Dispatch Code

The `.npc` file field `*계급` (Korean: "rank/class", romanized: "gyegeup") is parsed by `smCharDecode` into `smCHAR_INFO.wPlayClass[0]` (`src/app/config/fileread.cpp:4648`). For quest NPCs, values in the range 1001–1022 are used. The client `playmain.cpp` switch at line 2456 maps each value to a client function call. See [`docs/data/npc-script-format.md`](../data/npc-script-format.md) and [`docs/gameplay/quests-and-npc.md`](../gameplay/quests-and-npc.md) for the complete dispatch table.

Key points relevant to dialog/behavior:

- The `wPlayClass[0]` quest-dispatch is entirely **client-side**. The server never reads `wPlayClass[0]` to route services; the server reads `QuestCode` (from `*퀘스트코드`) for its own quest hook. The two mechanisms are independent.
- For NPCs without a quest role, `wPlayClass[0] == 0` and the quest-dispatch block is skipped entirely (guard: `if (lpCharMsTrace->smCharInfo.wPlayClass[0])`).
- The 5-second cooldown (`dwClassDelayTime`) prevents quest function spam but does not block dialog delivery or service dispatch (those are rate-limited separately on the server by the 1.5-second `dwLastAttackTime` check).

---

## Quest-Accept and Quest-Complete Flow Through an NPC

The quest interaction model differs fundamentally from traditional MMO quest accept/complete windows. There is no separate "quest window" opened by clicking an NPC. Instead:

### For sinQuest (Level-Milestone and Job-Change Quests)

1. **Player clicks NPC**. Client detects `wPlayClass[0]` in range 1001–1013 and calls the matching `sinCheckLevelQuest*()` function.
2. The function checks: player level threshold, `QUESTBIT_*` bitmask (has quest already been completed?), and current `sQUEST_CHANGEJOB3.State`.
3. Based on state, the function calls `sinShowHelp()` or `ShowMessage3()` to display a `.sin` image popup — a pre-rendered dialog screen. This is the "NPC dialog" for quest NPCs; it is not text but a full-screen or window-sized image rendered on the client.
4. Button callbacks in `sinHelp.cpp` (triggered by clicking OK/Accept/Decline on the popup) advance the quest state and may call `SendQuestCommandToServer()` to notify the server.
5. The server either grants a reward item (via `rsPutItem()`) or spawns a boss NPC.

### For HaQuest (Elementary and Fury of Phantom Quests)

1. **Player clicks NPC**. Client dispatches to `HaCheckQuestNpc(wPlayClass[0])` (always, after the sinQuest switch). For codes 1014–1022, this calls `cHaQuest::HaCheckQuestElementary(npcNum, QuestKey, KindClan)`.
2. `HaCheckQuestElementary()` validates: player level ≤39, `iJob_Index` matches `KindClan` (clan-gate), `QuestKeyCode` (sequential gate). If validation passes, it delegates to the per-quest method (`haElementaryQuest_A()` through `haElementaryQuest_G()`).
3. The quest method checks `sHaQuestElementary[slot].State` and acts:
   - State 0: shows intro popup (`.sin` file). State advances after player accepts.
   - Kill-tracking states: display a progress popup showing kill count vs. target. No server interaction; kill updates come via a separate monster-death packet path.
   - Completion state: sets `State = 100` (transient sentinel), shows a completion popup. On popup dismiss, `SaveGameData()` is called and `SendQuestCommandToServer(questCode, LParam, ...)` is sent to claim the reward.
4. The server receives `smTRANSCODE_QUEST_COMMAND` in `rsGetQuestCommand()` (`OnSever.cpp:13059`), dispatches through `svrHaQuest.h` switch, and calls `rsPutItem()` or `rsPutItemUnique()` to grant the reward item(s) directly to the player's inventory.

### Critical Detail: There Is No "Talk To NPC To Accept" Step on the Server

The server's role in quest interaction is limited:

- `rsProcessQuest()` sends a `smTRANSCODE_QUEST_MESSAGE` packet back to the client as an acknowledgment or notification (for job-change quest NPC contacts, or arena results).
- `rsGetQuestCommand()` grants item rewards when the client explicitly sends a `smTRANSCODE_QUEST_COMMAND` command.
- The server does NOT track quest acceptance or progress state independently. All quest state lives in the client-side global structs (`sinQuest_ChangeJob`, `sinQuest_Level30`, `sHaQuestElementary[]`, etc.) and is persisted to the server only through `sinSaveQuest()` → `SaveGameData()` serialization.

This means the server trusts the client's quest state. A client that sends a reward-claim command without having completed the prerequisites will receive items (within the level guards in `rsGetQuestCommand`).

---

## Reward Granting

### Server-Side Item Grant: `rsPutItem()`

```cpp
// src/server/OnSever.cpp:18079
rsPutItem(rsPLAYINFO *lpPlayInfo, DWORD dwItemCode);
rsPutItem(rsPLAYINFO *lpPlayInfo, DWORD dwItemCode, int spJobCode);  // job-specific variant
rsPutItemUnique(rsPLAYINFO *lpPlayInfo, DWORD dwItemCode, int jobCode, int uniqueType);
rsSendMoneyToUser(rsPLAYINFO *lpPlayInfo, int Money);
```

Item codes are C preprocessor macros: `sinQT1|sin15` expands to a single `DWORD` combining category mask and item index. These are compile-time constants with no runtime table lookup. If item category or index assignments change, all reward tables must be manually updated.

`ITEM_UNIQUE_CODE_QUEST = 2` (`src/network/protocol/smPacket.h`): quest reward items (Fury of Phantom weapons) use this unique-item subtype.

### Reward Table Ground Truth

All Ha-quest item rewards are defined in `src/server/svrHaQuest.h`, which is raw code `#include`d inside `rsGetQuestCommand()` at `OnSever.cpp:13093`. For the complete table, see [`docs/gameplay/quests-and-npc.md`](../gameplay/quests-and-npc.md) — "svrHaQuest.h: Server Ha-Quest Reward Table" section.

Level-quest rewards (85 and 90) are directly inside `rsGetQuestCommand()`:
- `SIN_QUEST_CODE_LEVEL85` + `player.Level >= 85` → `rsPutItem(lpPlayInfo, sinQT1|sin08)` (`OnSever.cpp:13066-13069`).
- `SIN_QUEST_CODE_LEVEL90` + `player.Level >= 90` → `rsPutItem(lpPlayInfo, sinQT1|sin07)` (`OnSever.cpp:13071-13074`).

Job-change 2nd job initial item: `rsProcessQuest()` at `OnSever.cpp:13042` gives `sinMA1|sin01` ("유리병", glass bottle quest item) when `QuestParam == 1` for `SIN_QUEST_CODE_CHANGEJOB2_NPC_M` or `SIN_QUEST_CODE_CHANGEJOB2_NPC_D`.

---

## Localization of NPC Text: `.zhoon` Overlay Files

Every `.npc` file ends with `*연결파일 "name/<npcname>.zhoon"`. The parser (`src/app/config/fileread.cpp:5354`) closes the `.npc` file and immediately continues parsing the named `.zhoon` file in the `name/` subdirectory. All struct state is preserved across this boundary.

The `.zhoon` files in `bin/Server/GameServer/NPC/name/` (183 files) contain locale-specific keys:

```
*E_NAME    "English NPC Name"
*E_CHAT    "First English dialog line"
*E_CHAT    "Second English dialog line"
```

The `*E_CHAT` / `*C_CHAT` / `*J_CHAT` etc. keys are guarded by `#ifdef _LANGUAGE_ENGLISH` / `_LANGUAGE_CHINESE` etc. Only the key matching the compiled locale is parsed. All compiled-out keys are skipped by `smCharDecode` (unknown keywords are silently ignored by the keyword-matching loop).

**For an English build (the active build in this repo, `_LANGUAGE_ENGLISH` defined by `CMakeLists.txt:54` and defaulted in `src/Language/language.h:13–14`)**:
- The active locale dialog key is `*E_CHAT` (`src/app/config/fileread.cpp:4541–4549`).
- `*대화` is **not** language-guarded: its parser (`src/app/config/fileread.cpp:4504–4510`) sits outside every `#ifdef _LANGUAGE_*` block and runs in every build, including English. `*대화` and `*E_CHAT` lines accumulate into the same `lpNpcMessage[]` list. The strings are sent as raw bytes without transcoding, so a `*대화` line must contain text the English client can display; English text works.
- Shipped `.npc` files comment out their Korean `*대화` lines (`//*대화`), so for them the live English dialog comes entirely from `*E_CHAT` in the `.zhoon`. This is a data convention, not a parser rule.
- For shipped NPCs the display name comes from `*E_NAME` in the `.zhoon`, overriding the Korean `*이름` in the `.npc` (`OpenNpc` copies `smMonsterInfo.szName` over `szName`). Without `*E_NAME`, `*이름` is the display name.

**Consequence**: A new NPC for an English build can use either active `*대화` lines in the `.npc` (with English text) or `*E_CHAT` lines in a `.zhoon` sidecar chained by `*연결파일`. Only commented-out or non-displayable dialog produces a silent NPC. Example: `Mythcreature.npc` uses one English `*대화` line and no sidecar (see [npc-system-and-dispatch.md](npc-system-and-dispatch.md#worked-example-mythcreature-in-ricarten)).

**Dialog pool size danger**: The client-side pool has `SVR_NPC_MSG_MAX = 32` slots (`src/app/config/fileread.cpp:40`). The admin NPC-preview tool loads multiple NPC files in sequence, all sharing the same global pool. If 32 unique dialog strings are accumulated across all previewed NPCs, subsequent strings are silently dropped. This is a client-only limitation; the server pool has 1024 slots.

Cross-reference: [`docs/systems/localization.md`](../systems/localization.md) covers the full language macro system, charset selection, and all locale-specific `#ifdef` guards.

---

## Key Constants with File:Line Citations

| Constant | Value | Location |
|---|---|---|
| `smCHAR_STATE_NPC` | `0` | `src/network/protocol/smPacket.h:500` |
| `smCHAR_STATE_ENEMY` | `1` | `src/network/protocol/smPacket.h:501` |
| `smCHAR_STATE_USER` | `0x80` | `src/network/protocol/smPacket.h:502` |
| `NPC_MESSAGE_MAX` | `20` | `src/network/protocol/smPacket.h:542` |
| `SVR_NPC_MSG_MAX` (server) | `1024` | `src/app/config/fileread.cpp:36` |
| `SVR_NPC_MSG_MAX` (client) | `32` | `src/app/config/fileread.cpp:40` |
| `smTRANSCODE_WHISPERMESSAGE` | `0x48471005` | `src/network/protocol/smPacket.h:51` |
| `smTRANSCODE_QUEST_COMMAND` | `0x50320220` | `src/network/protocol/smPacket.h:324` |
| `smTRANSCODE_QUEST_MESSAGE` | `0x50320D00` | `src/network/protocol/smPacket.h:402` |
| `smTRANSCODE_WING_NPC` | `0x4847005D` | `src/network/protocol/smPacket.h:111` |
| `HAQUEST_CODE_ELEMENTARY_A` | `0x0020` | `src/game/quests/HaQuest.h:22` |
| `HAQUEST_CODE_FURYOFPHANTOM` | `0x0028` | `src/game/quests/HaQuest.h:31` |
| `SIN_QUEST_CODE_CHANGEJOB` | `0x0001` | `src/game/quests/sinQuest.h:85` |
| `SIN_QUEST_CODE_CHANGEJOB4` | `0x0010` | `src/game/quests/sinQuest.h:89` |
| `SIN_QUEST_CODE_LEVEL30` | `0x0005` | `src/game/quests/sinQuest.h:92` |
| `SIN_QUEST_CODE_LEVEL90_2` | `0x000D` | `src/game/quests/sinQuest.h:102` |
| `QUEST_ARENA_FIELD` | `32` | `src/server/onserver.h:50` |
| `QUEST_ARENA_NPC_POS_X` | `22091*fONE` | `src/server/onserver.h:51` |
| `QUEST_ARENA_NPC_POS_Z` | `9673*fONE` | `src/server/onserver.h:52` |
| `ActionPattern 10` | Animal/wander | `src/game/actors/character.cpp:6111` |
| `ActionPattern 11` | NPC basic (no SOMETIME) | `src/game/actors/character.cpp:6112` |
| `ActionPattern 12` | NPC advanced (NpcMotionRate) | `src/game/actors/character.cpp:6188` |
| `ITEM_UNIQUE_CODE_QUEST` | `2` | `src/network/protocol/smPacket.h` (UNVERIFIED exact line) |

---

## Gotchas

1. **Dialog and quest UI are parallel, independent systems.** When a player clicks a quest NPC, both the static NPC dialog line (a random `*E_CHAT` line rendered as a floating text bubble) and the quest popup (a `.sin` image window driven by the quest state machine) are triggered simultaneously. The dialog text is not "spoken by" the quest popup — they are two separate display mechanisms.

2. **`EventNPC == 5` suppresses dialog.** SOD ticket booth NPCs (`*이벤트매표소 5`) do not send dialog whisper messages (`Svr_Damge.cpp:484` guard). Other `EventNPC` values do not suppress dialog.

3. **Rate limits are independent.** The client enforces a 5-second cooldown on quest-dispatch (`dwClassDelayTime`, `playmain.cpp:2502`). The server enforces a 1.5-second cooldown on all NPC services (`dwLastAttackTime`, `Svr_Damge.cpp:474`). Dialog, shop, warehouse etc. can fire again 1.5 seconds after the first click; the quest state machine won't re-fire for 5 seconds. These timers are not shared.

4. **`*계급 0` produces no quest dispatch; an omitted `*계급` usually does too.** The client guard `if (lpCharMsTrace->smCharInfo.wPlayClass[0])` at `playmain.cpp:2455` skips the entire quest dispatch block. `smCharDecode` never resets `wPlayClass[0]`, so an `.npc` without `*계급`/`*두목` keeps the value stored in its `.spc` record. Most shipped records store 0, but a record cloned from, for example, Ricarten slot 18 (`ji_woo.npc`, stored 1014) would carry that quest code (see [npc-system-and-dispatch.md](npc-system-and-dispatch.md#3-smchar_infowplayclass0-srcsharedsmpacketh729)). Most event NPCs (`Chocolate.npc`, `BloodyBattle.npc`, etc.) use `*계급 0` and rely instead on `*퀘스트이벤트 N` (the `WingQuestNpc` flag) to send a `smTRANSCODE_WING_NPC` packet to the client.

5. **`QuestCode` in `smCHAR_MONSTER_INFO` is a different hook than `wPlayClass[0]`.** `smMonsterInfo.QuestCode` (set by `*퀘스트코드` in `.npc` files) causes the server to call `rsProcessQuest()` and return early, bypassing all other services. It is checked before the dialog send. `wPlayClass[0]` triggers client-side quest logic only. They are not linked.

6. **Arena boss NPC transition.** When `snCHAR_SOUND_NPC_SKILLMASTER` or `snCHAR_SOUND_NPC_MAGICMASTER` bosses drop to ≤6.25% HP, `ActionPattern` is set to `12` (`character.cpp:5421`), stopping combat. `rsProcessQuest(lpLinkPlayInfo, this, SIN_QUEST_CODE_CHANGEJOB4, dwObjectSerial)` is called at `character.cpp:5427` to signal the quest win. Similarly, when the Fury of Phantom boss (`snCHAR_SOUND_FURY`) reaches `Life[0] <= 0` and `PotionCount == 0`, `rsProcessQuest(..., HAQUEST_CODE_FURYOFPHANTOM, ...)` is called at `character.cpp:5465`.

7. **`svrHaQuest.h` is not an includable header.** It is raw switch-case code `#include`d literally inside `rsGetQuestCommand()` at `OnSever.cpp:13093`. It has no include guards. Including it anywhere else will break compilation.

8. **Talk-sound is keyed by string checksum.** `FindTalkSound(lpChar->szChatMessage)` at `netplay.cpp:2244` checks whether the incoming dialog line's text matches an already-playing sound's registered text. This prevents the same sound from retriggering on every repeated click. The sound system is driven by `g_szTalkSoundName`/`g_TalkSoundSum` globals; the mapping from dialog text to sound file is UNVERIFIED.

9. **NPC wander uses server-authoritative position.** NPCs run their idle AI in `smCHAR::Main()` on the server (inside `srAutoPlayMain()`). Position changes are broadcast to clients as play-data packets. The client only renders what the server sends — there is no client-predicted NPC movement.

10. **Ha-quest `QuestKey` parameter is a sequential gate.** `HaCheckQuestElementary(npcNum, QuestKey, KindClan)` returns early if `QuestKey != 0 && QuestKey != QuestKeyCode + 1` (where `QuestKeyCode` is the count of completed elementary quests). This prevents a branch/smith NPC from responding if the player isn't at the right quest step. The Ha guide NPC (code 1014) passes `QuestKey=0`, bypassing this gate entirely and always responding.

---

## Summary Data Flow

```
PLAYER CLICK ON NPC (client)
  playmain.cpp ~2456:
    Check wPlayClass[0] and 5s cooldown
    switch(wPlayClass[0]):
      1001-1013 → sinCheckLevelQuest*() → shows .sin popup image
      (always): HaCheckQuestNpc(code)
        1014-1022 → cHaQuest::HaCheckQuestElementary()
            → haElementaryQuest_X() → shows .sin popup image

  Encodes attack packet:
    AttackState[31:16] = active QuestCode (from sinQuest_ChangeJob2.CODE)
    AttackState[15:0]  = QuestParam
  Sends TRANS_ATTACKDATA

SERVER receives TRANS_ATTACKDATA
  Svr_Damge.cpp:471 rsRecvAttackData_Old():
    State == smCHAR_STATE_NPC (= 0)
    1.5s rate limit
    QuestCode check → rsProcessQuest() → QUEST_MESSAGE
    Dialog send → random lpNpcMessage[] → WHISPERMESSAGE
    Shop/warehouse/skill/etc. dispatch

CLIENT receives WHISPERMESSAGE (netplay.cpp:2215):
    szChatMessage copied to smCHAR and chrEachPlayer
    dwChatMessageTimer = now + 5s
    NPC state: triggers talk-sound, copies to chrEachPlayer.szChatMessage
    Rendered as floating text bubble above NPC for 5 seconds

QUEST STATE ADVANCE (from .sin popup button):
  sinHelp.cpp callback → advance State → SendQuestCommandToServer()
    code 0x0020-0x0028 → smWsockDataServer (Ha-quest channel)
    other codes        → smWsockServer

SERVER receives QUEST_COMMAND (OnSever.cpp:25675 rsGetQuestCommand()):
  LEVEL85/90 → rsPutItem(quest item)
  CHANGEJOB4/FURYOFPHANTOM + arena → OpenMonster_QuestArena()
  #include "svrHaQuest.h":
    switch(WParam): HAQUEST_CODE_* → rsPutItem() / rsPutItemUnique()
```

---

## Cross-References

- **NPC Script Format** (`docs/data/npc-script-format.md`): Complete field-by-field reference for `.npc` files, the `smCharDecode` parser, all keyword-to-struct mappings, service dispatch sequence, `.zhoon` sidecar format, and annotated examples.
- **Quest System Architecture** (`docs/gameplay/quests-and-npc.md`): Definitive reference for all quest code constants, struct layouts (`sQUEST_CHANGEJOB`, `sQUEST_ELEMENTARY`, `cHaQuest`), state machines for all quests, the `sinSaveQuest`/`sinLoadQuest` persistence protocol, all packet flows, and the complete server Ha-quest reward table.
- **Localization** (`docs/systems/localization.md`): Language macro system, `_LANGUAGE_*` guards, charset selection, and why `.zhoon` `*E_CHAT` keys are the live dialog source for the shipped NPCs in English builds (`*대화` itself is not language-guarded).
- **Monsters & AI** (`docs/gameplay/monsters-ai.md`): `ActionPattern` values and the full monster AI state machine. NPC ActionPatterns 10/11/12 are documented there alongside the monster's ActionPattern 5.
- **Networking** (`docs/networking/protocol-packets.md`): Packet struct definitions (`TRANS_ATTACKDATA`, `smTRANS_COMMAND`, `TRANS_CHATMESSAGE`), all `smTRANSCODE_*` values.
- **Combat/Damage** (`docs/gameplay/combat-damage.md`): `rsRecvAttackData_Old()` is the unified handler for both attacks and NPC clicks; NPC service dispatch lives inside the same function.
