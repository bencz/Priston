# Data Format: NPC Scripts (.npc)

## Purpose

`.npc` files are plain-text, EUC-KR-encoded configuration scripts that define every interactive entity placed in the game world as an NPC — town merchants, guards, civilians, quest-givers, teleporters, warehouse keepers, skill trainers, and special-case event entities (e.g., boss-type NPCs that accept "attacks" to trigger quest logic). They are distinct from monster definition files (`.inf`, stored in `GameServer/monster/`) even though both use the same C++ parser (`smCharDecode` in `src/app/config/fileread.cpp`). At startup the server loads all `.npc` files referenced from `.spc` (character placement) files. The client never reads `.npc` files: it receives the resulting `smCHAR_INFO` (name, model path, level, scale, `wPlayClass[0]`) over the network. The only client-side decode path is the debug admin NPC preview, whose file list is populated only in `_W_SERVER` builds from `GameServer\npc\` (see [Client Loading](#client-loading-admin-mode-only)). Each `.npc` file describes the NPC's visual model, display name, dialog lines, shop inventories, and a set of integer flags that activate server-side service UIs (shop, warehouse, skill master, teleport, etc.).

---

## Key Files

| Path | Role |
|---|---|
| `bin/Server/GameServer/NPC/*.npc` / `*.NPC` | Authoritative NPC definition files (110 files, case-insensitive extension mix). All loaded at server startup via `.spc` placement files. |
| `bin/Server/GameServer/NPC/name/*.zhoon` | Sidecar localization overlays: supply English (`*E_NAME`, `*E_CHAT`) and other locale names/dialog to patch over the Korean base. 183 files. |
| `src/app/config/fileread.cpp` | Sole parser. Function `smCharDecode` at `src/app/config/fileread.cpp:4279` reads both `.npc` and `.inf` files with the same loop. All key-to-struct mappings are here. |
| `src/app/config/fileread.h` | Declares `smCharDecode`; defines helper structs `rsSTG_MONSTER`, `rsSTG_MONSTER_LIST`. |
| `src/network/protocol/smPacket.h` | Defines `smCHAR_MONSTER_INFO` (`src/network/protocol/smPacket.h:547`) and `smCHAR_INFO` (`src/network/protocol/smPacket.h:644`) — the two C++ structs that hold parsed NPC data. Also defines `NPC_MESSAGE_MAX=20` at `src/network/protocol/smPacket.h:542` and all `JOBCODE_*` constants at `src/network/protocol/smPacket.h:2735`. |
| `src/app/playmain.cpp` | Client-side NPC interaction dispatch: click-to-talk, quest trigger on "attack", 5-second cooldown. Quest-code switch at `src/app/playmain.cpp:2456`. |
| `src/server/Svr_Damge.cpp` | Server NPC service dispatch on player-attacks-NPC packet. Opens shop, warehouse, mix-item, teleport, etc. based on `smMonsterInfo` flags. NPC handler at `src/server/Svr_Damge.cpp:471`. |
| `src/server/OnSever.cpp` | Server init: `szNpcInfoPath = "GameServer\\npc\\"` (`src/server/OnSever.cpp:773`). NPC loading via `smCharDecode` at `src/server/OnSever.cpp:1607`. `SendOpenMixItem()` defined here (passes `MixFlag` as `WParam` in `smTRANSCODE_OPEN_MIXITEM`). |
| `src/game/quests/HaQuest.cpp` | Defines `HaCheckQuestNpc(int NpcCount)` at `src/game/quests/HaQuest.cpp:587`. Dispatches Ha-era novice quest codes 1014–1022 to `cHaQuest::HaCheckQuestElementary()`. |
| `bin/Server/GameServer/Field/*.spc` | Binary character-placement files. Each entry embeds a full path like `GameServer\npc\phillay-store.npc`. These trigger the server to call `smCharDecode` on that `.npc` file. |

---

## File Format

### Encoding and Syntax

- Encoding: **EUC-KR** (Korean code page 949).
- Line-oriented text. Lines beginning with `//` are comments and are skipped by the parser.
- Each directive is a `*keyword` token followed by a value (a bare word or a **double-quoted string**).
- The parser (`GetWord` / `GetString` at `src/app/config/fileread.cpp:81`) splits on spaces and tabs. If the first character of a value is `"` (ASCII 34), `GetString` reads until the next `"`. Otherwise `GetWord` reads until space/tab/newline.
- Unknown keywords are silently ignored.
- The `*연결파일` directive (see below) chains to another file, forming a two-file include system used for locale overlays.

### Two-File Include via `*연결파일`

Every `.npc` file ends with:

```
*연결파일 "name\<npcname>.zhoon"
```

The parser closes the `.npc` file and immediately reopens and continues parsing the named `.zhoon` file in the same directory as the `.npc` file (`src/app/config/fileread.cpp:5354`). The `.zhoon` file typically contains locale-specific `*E_NAME`/`*E_CHAT` etc. keys. All struct state filled so far is preserved across the boundary.

---

## Field-by-Field Reference

Each key below is given in its Korean form (UTF-8 transliteration), its English translation, the C++ field it populates, and the parser location.

### Universal Keys (shared with `.inf` monster files)

| Korean Key | Romanization | English Meaning | C++ Variable | Parser Location |
|---|---|---|---|---|
| `*속성` | sogsseong | Entity type: value `적` sets `State=1` (enemy); any other value (including `NPC`) sets `State=0` (NPC) | `smCHAR_INFO.State` | `src/app/config/fileread.cpp:4590` |
| `*모양파일` | moyang-pail | Path to the 3D model `.INI` file relative to the game data root | `smCHAR_INFO.szModelName[64]` | `src/app/config/fileread.cpp:4440` |
| `*이름` | ireum | Display name in Korean (overridden by locale-specific `*E_NAME` etc.) | `smCHAR_INFO.szName[32]` | `src/app/config/fileread.cpp:4330` |
| `*대화` | daehwa | Dialog line. Multiple `*대화` lines accumulate up to `NPC_MESSAGE_MAX=20` entries | `smCHAR_MONSTER_INFO.lpNpcMessage[]` / `NpcMsgCount` | `src/app/config/fileread.cpp:4453` |
| `*레벨` | level | NPC level (display/collision only; NPCs have no combat stats by themselves) | `smCHAR_INFO.Level` | `src/app/config/fileread.cpp:4635` |
| `*크기` | keugi | Size class: `소형` small, `중형` medium, `대형` large, `중대형` medium-large, `초대형` extra-large | `smCHAR_INFO.SizeLevel` | `src/app/config/fileread.cpp:4602` |
| `*효과음` (also `*소리`) | hyogwaeum / sori | Sound code name (matched against `dwCharSoundCode[]` table) | `smCHAR_INFO.dwCharSoundCode` | `src/app/config/fileread.cpp:4619` |
| `*모델크기` | model-keugi | Scale multiplier as float (e.g., `1.5` = 150% of normal). Stored as `(short)(atof*fONE)` in `wPlayClass[1]`; value `fONE` (=1.0 in fixed-point) is remapped to 0 (no scale). Must stay below 128. Scales rendering and the click-rectangle height, not collision (see [NPC system: choose the scale](../npc/npc-system-and-dispatch.md#step-3-choose-the-scale)); metre-scale glTF NPCs typically need about 20 | `smCHAR_INFO.wPlayClass[1]` | `src/app/config/fileread.cpp:4655` (current: `src/app/config/fileread.cpp:4706–4711`) |
| `*화면보정` | hwamyeon-bojeong | Camera Y-offset and Z-distance correction for the admin NPC-preview tool. Two integers: Y shift and Z distance | `smCHAR_INFO.ArrowPosi[0]`, `ArrowPosi[1]` | `src/app/config/fileread.cpp:4805` |
| `*계급` | gyegeup | Quest-trigger code (integer). See Quest-trigger Codes section. Overloaded: the `*두목` keyword uses value 1 (`MONSTER_CLASS_BOSS`) for monsters; values ≥1001 are NPC quest codes for the client. Not reset by the parser: when neither `*계급` nor `*두목` is present, an NPC keeps the value stored in its `.spc` record. | `smCHAR_INFO.wPlayClass[0]` | `src/app/config/fileread.cpp:4648` (current: `src/app/config/fileread.cpp:4699–4703`) |
| `*두목` | dumok | Sets entity as boss class. No value read; hardcodes `wPlayClass[0]=MONSTER_CLASS_BOSS=1`. There is no `*보스` key in the parser. | `smCHAR_INFO.wPlayClass[0]` | `src/app/config/fileread.cpp:4642` (current: `src/app/config/fileread.cpp:4693–4697`) |
| `*연결파일` | yeongyeol-pail | Path (relative to current file's directory) of another file to chain-read. Closes current `fp`, reopens named file | Switches `fp` pointer | `src/app/config/fileread.cpp:5354` |

**Locale-variant name keys** (only the matching `#ifdef _LANGUAGE_*` block is compiled in):

| Key | Locale Guard | Destination | Notes |
|---|---|---|---|
| `*C_NAME` | `_LANGUAGE_CHINESE` | `lpMonInfo->szName` (if non-null) else `lpCharInfo->szName` | Chinese name override |
| `*J_NAME` | `_LANGUAGE_JAPANESE` | Same | Japanese name override |
| `*T_NAME` | `_LANGUAGE_TAIWAN` | Same | Taiwanese name override |
| `*E_NAME` | `_LANGUAGE_ENGLISH` | Same | English name; every shipped NPC carries it in its `.zhoon` sidecar. Ranked above `*Name` whatever the order; empty values are skipped |
| `*Name` | `_LANGUAGE_ENGLISH` | Same | English name of the international monster files. In `.npc` files it is often a placeholder (`"Abaranbo"`, `"Mr Lim"`) or `""`, which is why the sidecar's `*E_NAME` outranks it |
| `*TH_NAME` | `_LANGUAGE_THAI` | Same | Thai name override |
| `*V_NAME` | `_LANGUAGE_VEITNAM` | Same | Vietnamese name override |
| `*B_NAME` | `_LANGUAGE_BRAZIL` | Same | Brazilian Portuguese name override |
| `*A_NAME` | `_LANGUAGE_ARGENTINA` | Same | Argentine Spanish name override |

Locale-variant dialog keys follow the same pattern (all call `SetNPCMsg()` at `src/app/config/fileread.cpp:4582`):

| Key | Locale |
|---|---|
| `*C_CHAT` | Chinese |
| `*J_CHAT` | Japanese |
| `*T_CHAT` | Taiwanese |
| `*E_CHAT` | English (the shipped `.zhoon` files) |
| `*TH_CHAT` | Thai |
| `*V_CHAT` | Vietnamese |
| `*B_CHAT` | Brazilian |
| `*A_CHAT` | Argentine |

All dialog variants (both `*대화` and locale `*X_CHAT`) require `lpDialogMessage != NULL` and `lpMonInfo != NULL` to accumulate into `smCHAR_MONSTER_INFO.lpNpcMessage[]`. The dialog buffer `lpDialogMessage` is populated first; if `lpMonInfo` is also non-null, `SetNPCMsg()` is called to intern the string.

---

### NPC-Specific Service Keys

These keys are only parsed when `lpMonInfo != NULL` (i.e., during server-side NPC loading). They configure which services the NPC provides.

#### Shop Inventory Keys

| Korean Key | Romanization | English | C++ Field | Parser Location | Notes |
|---|---|---|---|---|---|
| `*무기판매` | muki-panme | Weapon sales | `smCHAR_MONSTER_INFO.SellAttackItem[]`, `SellAttackItemCount` | `src/app/config/fileread.cpp:5132` | Space-separated list of item `LastCategory` codes (e.g., `ws105 ws106`). The token `없음` (none) is silently ignored — no item in `sItem[]` matches it. Max 32 items. Multiple `*방어구판매` directives in a file accumulate (bug: `ricarden-store.NPC` has two `*방어구판매` lines). |
| `*방어구판매` | bangeogu-panme | Armor sales | `SellDefenceItem[]`, `SellDefenceItemCount` | `src/app/config/fileread.cpp:5148` | Same format as `*무기판매`. Max 32 items. |
| `*잡화판매` | jabwa-panme | Miscellaneous sales | `SellEtcItem[]`, `SellEtcItemCount` | `src/app/config/fileread.cpp:5164` | Same format. Used for potions, consumables, crafting supplies. Max 32 items. |

Item codes are matched case-insensitively against `sItem[cnt].LastCategory`. The resolved `sItem[cnt].CODE` (a `DWORD`) is stored as a `void*` cast in the array — retrieved later by re-casting to `DWORD`. The server sends shop contents via `SendShopItemList()` (`src/server/Svr_Damge.cpp:512`) whenever any of the three item counts is non-zero.

**Example** from `phillay-store.npc`:
```
*무기판매	없음
*방어구판매	없음
*잡화판매	PL101 PL102 PL103 PL104    PS101 PS102 PS103 PS104    os101 os102 os103 os104    ec104    se103 se102
```

#### Service Function Keys

Each of these keys sets a single `int` field on `smCHAR_MONSTER_INFO`. The server reads these in `src/server/Svr_Damge.cpp:471` (the NPC service dispatch block) and sends appropriate packets.

| Korean Key | Romanization | English | C++ Field | Value Set | Parser Location | Server dispatch (`Svr_Damge.cpp`) |
|---|---|---|---|---|---|---|
| `*스킬수련` | seukil-suryon | Skill training | `SkillMaster` | `TRUE` (1) | `src/app/config/fileread.cpp:5180` | `SendSkillMenu(sock, char, SkillChangeJob)` at line 521 |
| `*직업전환` | jigeob-jeonhwan | Job change/class transfer | `SkillChangeJob` | Integer arg (or `TRUE` if no arg) | `src/app/config/fileread.cpp:5184` | Passed as second arg to `SendSkillMenu()`. Value `2`=Tempskron group, `3`=Morayion group |
| `*아이템보관` | item-bogwan | Item storage/warehouse | `WareHouseMaster` | `TRUE` (1) | `src/app/config/fileread.cpp:5203` | `SendOpenWareHouse(sock)` at line 526 |
| `*아이템조합` | item-johab | Item combination/mix | `ItemMix` | `TRUE` (1) | `src/app/config/fileread.cpp:5207` | `SendOpenMixItem(sock, 1)` — client opens item-combination UI |
| `*아이템연금` | item-yeongeum | Item alchemy | `ItemMix` | `200` | `src/app/config/fileread.cpp:5223` | `SendOpenMixItem(sock, 200)` — client opens alchemy UI. Same C++ field as `*아이템조합`, but value 200 selects the alchemy window |
| `*아이템에이징` | item-eijing | Item aging/enchantment | `ItemAging` | `TRUE` (1) | `src/app/config/fileread.cpp:5227` | `SendOpenAgingItem(sock)` at line 647 |
| `*아이템제련` | item-jeryon | Item smelting (Pluto-era) | `Smelting` | `TRUE` (1) | `src/app/config/fileread.cpp:5212` | `SendOpenSmelting(sock)` at line 537 |
| `*아이템제작` | item-jejak | Item crafting (Pluto-era) | `Manufacture` | `TRUE` (1) | `src/app/config/fileread.cpp:5218` | `SendOpenManufacture(sock)` at line 542 |
| `*믹스처리셋` | mixcheo-riset | Mixture reset | `MixtureReset` | `TRUE` (1) | `src/app/config/fileread.cpp:5232` | `SendOpenMixtureItemReset(sock)` at line 689 |
| `*모금함` | mogeumham | Collection box/donation receiver | `CollectMoney` | `TRUE` (1) | `src/app/config/fileread.cpp:5237` | `SendOpenCollectMoney(sock)` at line 546 |
| `*기부함` | gibuham | Give-money box | `GiveMoneyNpc` | `TRUE` (1) | `src/app/config/fileread.cpp:5289` | Sends `smTRANSCODE_OPEN_GIVEMONEY` command at line 615 |
| `*경품추첨` | gyeongpum-chuchom | Prize lottery | `EventGift` | `TRUE` (1) | `src/app/config/fileread.cpp:5247` | `SendOpenEventGift(sock)` at line 565 |
| `*경품배달` | gyeongpum-baedal | Prize delivery | `GiftExpress` | `TRUE` (1) | `src/app/config/fileread.cpp:5255` | Sends `smTRANSCODE_ITEM_EXPRESS` command at line 569 |
| `*클랜기능` | keulaen-gineung | Clan function | `ClanNPC` | `TRUE` (1) | `src/app/config/fileread.cpp:5251` | `SendOpenClanMenu(sock)` at line 652 |

#### Teleport and Zone Routing Keys

| Korean Key | Romanization | English | C++ Field | Value | Parser Location | Server behavior |
|---|---|---|---|---|---|---|
| `*텔레포트` | telleopoteu | Teleport | `TelePortNpc` | Optional integer (defaults to 1 if no arg) | `src/app/config/fileread.cpp:5294` | Sends `smTRANSCODE_WING_NPC` with `WParam=(TelePortNpc==3 ? -1 : 0)`, `LParam=TelePortNpc`. Known shipped values: **1** (standard teleport, e.g. `phillay-civilian2.npc`), **2** (Bless Island route, `mn-013.npc`), **3** (Lost Tower route, `milter.npc`). The server comment at line 589 explains that value 3 sets `WParam=-1` to suppress the "message-window" and use "Lost Tower message" instead. |
| `*블레스캐슬` | beulleseu-kaeseul | Bless Castle management | `BlessCastleNPC` | Optional integer (defaults to 1) | `src/app/config/fileread.cpp:5303` | Calls `rsSendBlessCastInfo(playInfo, BlessCastleNPC)` at line 657. Used by Bcn01–Bcn06.npc; `Bcn05.npc` is the castle butler. |

#### Quest and Event Keys

| Korean Key | Romanization | English | C++ Field | Value | Parser Location | Server behavior |
|---|---|---|---|---|---|---|
| `*윙퀘스트` | wing-kweoseuteu | Wing quest | `WingQuestNpc` | Optional integer (defaults to **1**) | `src/app/config/fileread.cpp:5260` | Sends `smTRANSCODE_WING_NPC` with `WParam=WingQuestNpc`. Wing-item crafting quest NPC (e.g., `wfzone.npc`). |
| `*퀘스트이벤트` | kweoseuteu-ibenteu | Quest event | `WingQuestNpc` | Optional integer (defaults to **2**) | `src/app/config/fileread.cpp:5269` | Same field and same packet as `*윙퀘스트`. Default differs (2 vs 1). General-purpose quest event NPC. Used for seasonal/item-collection quests (e.g., `Chocolate.npc`, `Pumpkin.npc`, `BloodyBattle.npc`). |
| `*별포인트적립` | byeol-pointeu-jeokrib | Star point accumulation | `StarPointNpc` | Optional integer (defaults to 20) | `src/app/config/fileread.cpp:5280` | Server checks `player.Level >= StarPointNpc` before sending `smTRANSCODE_OPEN_STARPOINT` (line 602). `rosemari.npc` uses value 10, meaning level-10+ players are eligible. |
| `*이벤트매표소` | ibenteu-maepyoso | Event ticket booth | `EventNPC` | Optional integer (defaults to 1) | `src/app/config/fileread.cpp:5194` | Value `5` = SOD ticket booth (sends `smTRANSCODE_OPEN_COLLECT` with `WParam=5`); other values call `SendOpenEvent(char, playInfo, EventNPC)` at line 636. |
| `*퀘스트코드` | kweoseuteu-kodeu | Quest code | `QuestCode`, `QuestParam` | Two integers: code and parameter | `src/app/config/fileread.cpp:5344` | Server checks `QuestCode==(AttackState>>16)` then calls `rsProcessQuest()` at line 478. Low-level quest hook; rarely used in shipped files. |
| `*출현간격` | chulhyeon-gangyeok | Appearance interval | `OpenCount[0]`, `OpenCount[1]` | Two short integers | `src/app/config/fileread.cpp:5337` | Comment says `[0]=sequence number`, `[1]=random count`. Controls respawn-interval sequencing for NPC monsters. |

#### Media Playback Keys

| Korean Key | Romanization | English | C++ Field | Parser Location | Server behavior |
|---|---|---|---|---|---|
| `*동영상제목` | dong-yongsang-jemok | Video title | `szMediaPlayNPC_Title` (char*) | `src/app/config/fileread.cpp:5322` | Title of media stream (e.g., `"공성전 생중계"` = "Castle Siege Live Broadcast"). Sent concatenated with Path in a `smTRANSCODE_MEDIA_NPC` packet at `Svr_Damge.cpp:679`. |
| `*동영상경로` | dong-yongsang-gyeongno | Video path/URL | `szMediaPlayNPC_Path` (char*) | `src/app/config/fileread.cpp:5329` | MMS stream URL (e.g., `"mms://media.pristontale.com/siegewartest"`). Sent before Title in same packet (Path first, then Title at `Path+len+1`). |

Both are stored via `SetNPCMsg()` into the global NPC message pool and referenced by pointer.

#### Survey Key

| Korean Key | Romanization | English | C++ Field | Value | Parser Location | Server behavior |
|---|---|---|---|---|---|---|
| `*설문조사` | seolmunja | Survey/poll | `PollingNpc` | Optional integer (defaults to 1) | `src/app/config/fileread.cpp:5312` | Sends `smTRANSCODE_PUBLIC_POLLING` with `WParam=PollingNpc` at `Svr_Damge.cpp:663`. |

#### Vietnam-only Key (conditional compile)

| Korean Key | Locale Guard | C++ Field | Parser Location | Notes |
|---|---|---|---|---|
| `*꽝이지롱` | `#ifdef _LANGUAGE_VEITNAM` | `WowEvent` | `src/app/config/fileread.cpp:5241` | Vietnam-specific event. Server sends NPC's captor message then closes the NPC at `Svr_Damge.cpp:549`. |

---

## The `smCHAR_MONSTER_INFO` Struct (Full NPC Fields)

Defined in `src/network/protocol/smPacket.h:547`. Fields relevant to NPC files (monster-combat fields like `SkillDamage`, `IQ`, `FallItems` exist but are unused in `.npc` files):

```cpp
#define NPC_MESSAGE_MAX 20   // src/network/protocol/smPacket.h:542

struct smCHAR_MONSTER_INFO {
    char    szName[32];             // NPC display name (filled by *E_NAME etc. when lpMonInfo is non-null)

    // ... (monster combat fields not relevant to NPC files) ...

    // Shop inventory (set by *무기판매, *방어구판매, *잡화판매)
    int     SellAttackItemCount;
    void   *SellAttackItem[32];     // Weapon items (stored as DWORD item codes cast to void*)
    int     SellDefenceItemCount;
    void   *SellDefenceItem[32];    // Armor items
    int     SellEtcItemCount;
    void   *SellEtcItem[32];        // Misc items (potions, consumables)

    // Service flags
    int     SkillMaster;            // *스킬수련
    int     SkillChangeJob;         // *직업전환 (value = racial group code: 2 Tempskron or 3 Morayion)
    int     WareHouseMaster;        // *아이템보관
    int     ItemMix;                // *아이템조합 (=1) or *아이템연금 (=200)
    int     ItemAging;              // *아이템에이징
    int     CollectMoney;           // *모금함
    int     EventGift;              // *경품추첨
    int     Smelting;               // *아이템제련 (pluto-era)
    int     Manufacture;            // *아이템제작 (pluto-era)
    int     MixtureReset;           // *믹스처리셋

#ifdef _LANGUAGE_VEITNAM
    int     WowEvent;               // *꽝이지롱
#endif

    // Event and quest fields
    int     EventCode;              // *이벤트코드 (mostly in monster .inf files)
    int     EventInfo;              // *이벤트정보
    DWORD   dwEvnetItem;            // *이벤트아이템코드 (note typo: "EvnetItem")
    int     EventNPC;               // *이벤트매표소
    int     ClanNPC;                // *클랜기능
    int     GiftExpress;            // *경품배달
    int     WingQuestNpc;           // *윙퀘스트 (=1) or *퀘스트이벤트 (=2 or custom int)
    int     StarPointNpc;           // *별포인트적립 (default 20; server gate-checks player level)
    int     GiveMoneyNpc;           // *기부함
    int     TelePortNpc;            // *텔레포트 (destination table index: 1, 2, or 3)
    int     BlessCastleNPC;         // *블레스캐슬
    int     PollingNpc;             // *설문조사

    // Media NPC
    char   *szMediaPlayNPC_Title;   // *동영상제목
    char   *szMediaPlayNPC_Path;    // *동영상경로

    // Quest code hook
    int     QuestCode;              // *퀘스트코드 field 1
    int     QuestParam;             // *퀘스트코드 field 2
    short   OpenCount[2];           // *출현간격 [0]=sequence number, [1]=random count

    DWORD   dwAutoCharCode;         // Not set by .npc files; used internally

    // Dialog messages
    char   *lpNpcMessage[20];       // Pointers into szSvr_NpcMsgs pool
    int     NpcMsgCount;            // Count of active dialog lines
};
```

The `smCHAR_INFO.lpMonInfo` pointer is set to the `smCHAR_MONSTER_INFO` instance at `src/app/config/fileread.cpp:5370`. Note that the server code accesses NPC info as `lpChar->smMonsterInfo` (a direct embedded struct on the server-side character object), not via pointer. The struct layout is identical.

---

## Quest-Trigger Codes (`*계급`)

The `*계급` field (`smCHAR_INFO.wPlayClass[0]`) is a numeric code that the **client** tests when the player "attacks" (clicks on) an NPC. The switch/case at `src/app/playmain.cpp:2456` defines the known values. After the switch, `HaCheckQuestNpc(wPlayClass[0])` is **always** called unconditionally (line 2500) for all non-zero codes.

**Job code reference** (`src/network/protocol/smPacket.h:2735`):
- Tempskron jobs: Fighter=1, Mechanician=2, Archer=3, Pikeman=4 (JOB_CODE 1–4)
- Morayion jobs: Atalanta=5, Knight=6, Magician=7, Priestess=8 (JOB_CODE 5–8)

| Code | `switch` case in `playmain.cpp:2456` | `HaCheckQuestNpc` dispatch | NPC example |
|---|---|---|---|
| `0` | No switch case; no quest trigger | Not called (condition: `if wPlayClass[0]`) | `Chocolate.npc`, `BloodyBattle.npc`, `PRISTON.npc` |
| `1001` | `sinCheckLevelQuest30()` if `JOB_CODE <= 8` (all 8 base classes) | `HaCheckQuestNpc(1001)` — no case, falls through silently | `ricarden-store.NPC` (Allia, misc shop) |
| `1002` | `sinCheckLevelQuest30()` if `JOB_CODE > 4` (Morayion only) | `HaCheckQuestNpc(1002)` — no case | `phillay-store.npc` (Pillia, misc shop) |
| `1003` | `sinCheckLevelQuest55()` if `JOB_CODE <= 4` (Tempskron only) | `HaCheckQuestNpc(1003)` — no case | `ricarden-master.npc` (Berkan, skill master) |
| `1004` | `sinCheckLevelQuest55_2()` if `JOB_CODE > 4` (Morayion only) | `HaCheckQuestNpc(1004)` — no case | `phillay-master.npc` (Reymon) |
| `1005` | `sinCheckLevelQuest70()` + `sinCheckLevelQuest80()` + `sinCheckLevelQuest85()` | `HaCheckQuestNpc(1005)` — no case | `templer.npc` |
| `1006` | `sinCheckLevelQuest90()` | `HaCheckQuestNpc(1006)` — no case | `yura-Force-master.NPC` (Force Master — also has `*아이템연금`) |
| `1010` | `sinCheckLevelQuest80_2(0)` | `HaCheckQuestNpc(1010)` — no case | No shipped `.npc` file uses this value. Confirmed: exhaustive search of all 110 `.npc`/`.NPC` files in `bin/Server/GameServer/NPC/` finds zero occurrences of `1010` in the `*계급` field. |
| `1011` | `sinCheckLevelQuest80_2(1)` | `HaCheckQuestNpc(1011)` — no case | `navisko-civilian2.npc` (townsperson Minyuren) |
| `1012` | `sinCheckLevelQuest80_2(0)` + `sinCheckLevelQuest90_2(0)` | `HaCheckQuestNpc(1012)` — no case | `derik.NPC` (Knight Commander Derik) |
| `1013` | `sinCheckLevelQuest90_2(1)` + `chaQuest.showFuryQuest()` | `HaCheckQuestNpc(1013)` — no case | `ray.NPC` (Royal Mage Ray) |
| `1014` | (no switch case; falls through to `HaCheckQuestNpc`) | `chaQuest.HaCheckQuestElementary(0)` — beginner quest guide (guide Ji-woo) | `ji_woo.npc` |
| `1015` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,1,1)` — Ricarden warehouse keeper | `ricarden-warehouse.npc` |
| `1016` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,1,2)` — Lavenda (Phillay warehouse) | `phillay-warehouse.npc` |
| `1017` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,3,2)` — Bartz (Phillay equip) | `phillay-equip1.npc` |
| `1018` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,3,1)` — Goden (Ricarden equip) | `ricarden-equip1.NPC` |
| `1019` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,4,1)` — Ricarden guard | `ricarden-guard1.npc` |
| `1020` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,4,2)` — Phillay guard | `phillay-guard1.npc` |
| `1021` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,5)` — Ruiden equip shop | `ruiden-equip.npc` |
| `1022` | (no switch case) | `chaQuest.HaCheckQuestElementary(1,7)` — Navisko equip shop | `navisko-equip.npc` |

**Important behavior details:**
- After the `switch`, `HaCheckQuestNpc(code)` is called **always** (not just for unhandled codes) — `src/app/playmain.cpp:2500`. Codes 1001–1013 both fire the switch case AND call `HaCheckQuestNpc`, but `HaCheckQuestNpc` has no case for those codes so they exit silently.
- There is a 5-second client-side cooldown: `dwClassDelayTime = dwPlayTime + 1000*5` (`src/app/playmain.cpp:2502`). The entire block is skipped if `dwClassDelayTime >= dwPlayTime`.
- `*계급 0` (or omitting `*계급`) means no quest check. The `wPlayClass[0]` field will be 0, and the guard `if(wPlayClass[0])` skips the entire quest dispatch.
- `*계급` values below 1000 are monster-class codes (`1` = `MONSTER_CLASS_BOSS`). Creating an NPC with `*계급 1` would mark it as boss-class, not trigger quest code 1.

**`HaCheckQuestElementary` signature** (`src/game/quests/HaQuest.cpp:108`):
```cpp
int cHaQuest::HaCheckQuestElementary(int npcNum, int QuestKey = 0, int KindClan = 0)
```
- `npcNum=0` = ji_woo (guide NPC, runs from level 1 through 39)
- `npcNum=1` = ordinary quest NPC, uses `QuestKey` (zone) and `KindClan` (race group 1=Tempskron, 2=Morayion) to select the right quest chain

---

## Dialog System

- Up to **20** dialog lines per NPC (`NPC_MESSAGE_MAX = 20`, `src/network/protocol/smPacket.h:542`).
- Lines in the `.npc` file marked with `*대화` are active. Lines prefixed `//` or `//*` are commented out.
- Locale-specific lines (e.g., `*E_CHAT` in the `.zhoon` sidecar) accumulate into the same `lpNpcMessage[]` array.
- Dialog strings are deduplicated into a global pool via `SetNPCMsg()` (`src/app/config/fileread.cpp:53`). It uses `GetSpeedSum()` (a checksum) plus `lstrcmp` to avoid storing duplicate strings.
- Pool sizes (`src/app/config/fileread.cpp:36-42`):
  - Server (`#ifdef _W_SERVER`): `SVR_NPC_MSG_MAX=1024` strings of 256 bytes each.
  - Client (else branch): `SVR_NPC_MSG_MAX=32` strings of 128 bytes each.
- The server selects a random dialog line and sends it as a `smTRANSCODE_WHISPERMESSAGE` packet when the player clicks the NPC (`src/server/Svr_Damge.cpp:486-505`). If `NpcMsgCount > 1`, a random line is chosen; otherwise the single `szChatMessage` is used.
- The `EventNPC==5` check suppresses the dialog whisper (for SOD booth NPCs that use a different UI flow, `Svr_Damge.cpp:484`).

---

## Loading and Lifecycle

### Server Loading

1. At server startup, each `.spc` binary placement file is parsed. Each `.spc` entry embeds the full path to a `.npc` file (e.g., `GameServer\npc\phillay-store.npc`).
2. `STG_AREA::OpenNpc()` copies the record and calls `smCharDecode(szModelName2, &lpChar->smCharInfo, &lpChar->smMonsterInfo, lpChar->szChatMessage)` (`src/Server/OnSever.cpp:6527`). (The `smCharDecode(..., &chrMonsterList[cnt], &chrMonInfoList[cnt], 0)` call near `OnSever.cpp:1623` is the monster `.inf` loader, not the NPC path.) A file that cannot be opened logs `NPC definition could not be loaded: <path>` to `error.log` and the NPC is not spawned.
3. The parser fills `smCHAR_INFO` (model name, display name, state, level, size) and `smCHAR_MONSTER_INFO` (shop lists, service flags, dialog).
4. The NPC is then placed at coordinates specified in the `.spc` binary.
5. The server path prefix is `szNpcInfoPath = "GameServer\\npc\\"` (`src/server/OnSever.cpp:773`).
6. The `.zhoon` localization sidecar is loaded from the relative `name/` subdirectory via `*연결파일` at the end of each `.npc`.
7. `.spc` files determine which `.npc` files are loaded. The NPC directory is **not** bulk-scanned at startup. Unused `.npc` files (e.g., event NPCs when the event is inactive) are simply left unreferenced.

### Client Loading (Admin Mode Only)

The admin tool has an NPC file viewer, `SetNextNpcPattern()` (`src/app/playmain.cpp:1293–1322`, Shift+F3 with `smConfig.DebugMode` under `_WINMODE_DEBUG`). Its list comes from `SetNpcFileList(szNpcInfoPath)`, which glob-scans `GameServer\npc\*.npc` (`playmain.cpp:1254–1290`); that call is compiled only under `#ifdef _W_SERVER` (`playmain.cpp:1586–1589`), so in the PristonClient build the list is empty and no `.npc` is read. The `smCharDecode` call passes `lpMonInfo=0` and no dialog buffer (`smCharDecode(file, &lpCurPlayer->smCharInfo, 0)`), so only visual/model data is loaded: no service flags and no dialog. Normal clients never read `.npc` files; NPC names, model paths and scale reach them in the server's `smTRNAS_PLAYERINFO`.

### Parser Entry Point

```cpp
// src/app/config/fileread.cpp:4279
// src/app/config/fileread.h:19 (declaration)
int smCharDecode(
    char *szCharFile,                   // full path to .npc (or .inf) file
    smCHAR_INFO *lpCharInfo,            // always provided
    smCHAR_MONSTER_INFO *lpMonInfo,     // NULL for client model preview; non-null for server
    char *lpDialogMessage = 0           // optional buffer for first dialog line
);
```

---

## Server Service Dispatch (`src/server/Svr_Damge.cpp:471`)

When a player "attacks" a normal NPC (State==NPC, not enemy), the server checks a 1.5-second cooldown (`abs(dwLastAttackTime - dwTime) > 1500`), then sequentially checks every flag. Multiple services can fire on a single click. The sequence is:

1. `QuestCode` check → `rsProcessQuest()` (early-return if true)
2. Dialog send (random whisper message)
3. Shop items → `SendShopItemList()`
4. `SkillMaster` → `SendSkillMenu(sock, char, SkillChangeJob)`
5. `WareHouseMaster` → `SendOpenWareHouse()`
6. `ItemMix` → `SendOpenMixItem(sock, ItemMix)` — passes value 1 or 200 as `WParam`
7. `Smelting` → `SendOpenSmelting()`
8. `Manufacture` → `SendOpenManufacture()`
9. `CollectMoney` → `SendOpenCollectMoney()`
10. `WowEvent` (Vietnam-only) → sends captor message, closes NPC
11. `EventGift` → `SendOpenEventGift()`
12. `GiftExpress` → sends `smTRANSCODE_ITEM_EXPRESS`
13. `WingQuestNpc` → sends `smTRANSCODE_WING_NPC` (`WParam=WingQuestNpc`, `LParam=0`)
14. `TelePortNpc` → sends `smTRANSCODE_WING_NPC` (`WParam=(value==3 ? -1 : 0)`, `LParam=TelePortNpc`)
15. `StarPointNpc` → if `player.Level >= StarPointNpc`, sends `smTRANSCODE_OPEN_STARPOINT`
16. `GiveMoneyNpc` → sends `smTRANSCODE_OPEN_GIVEMONEY`
17. `EventNPC` → value 5: `smTRANSCODE_OPEN_COLLECT(WParam=5)`; else `SendOpenEvent(char, play, EventNPC)`
18. `ItemAging` → `SendOpenAgingItem()`
19. `ClanNPC` → `SendOpenClanMenu()`
20. `BlessCastleNPC` → `rsSendBlessCastInfo(play, BlessCastleNPC)`
21. `PollingNpc` → sends `smTRANSCODE_PUBLIC_POLLING(WParam=PollingNpc)`
22. Media NPC (both `szMediaPlayNPC_Title` and `szMediaPlayNPC_Path` non-null) → sends `smTRANSCODE_MEDIA_NPC`
23. `MixtureReset` → `SendOpenMixtureItemReset()`

**The `ItemMix=200` vs `ItemMix=1` distinction**: Both call `SendOpenMixItem(sock, MixFlag)` which sends `smTRANSCODE_OPEN_MIXITEM` with `WParam=MixFlag` to the client. The client then chooses the item-combination UI (`WParam=1`) or the alchemy UI (`WParam=200`). The server itself does not further distinguish — the discriminator lives entirely in the packet value received by the client.

---

## NPC Categories and Representative Files

| Category | Example Files | Key Fields Used |
|---|---|---|
| Town merchants (weapons/armor) | `phillay-equip1.npc` (`*계급 1017`), `navisko-equip.npc` (`*계급 1022`), `ruiden-equip.npc` (`*계급 1021`) | `*무기판매`, `*방어구판매`, `*계급` |
| Potion/misc shops | `phillay-store.npc` (`*계급 1002`), `ricarden-store.NPC` (`*계급 1001`) | `*잡화판매`, `*계급` |
| Warehouse keepers | `phillay-warehouse.npc` (`*계급 1016`), `ricarden-warehouse.npc` (`*계급 1015`) | `*아이템보관`, `*계급` |
| Skill masters (job change) | `ricarden-master.npc` (`*계급 1003`), `phillay-master.npc` (`*계급 1004`) | `*스킬수련`, `*직업전환 2/3`, `*계급` |
| Alchemy (Force Orb) NPCs | `Force-master.NPC`, `yura-Force-master.NPC` (`*계급 1006`) | `*아이템연금`, `*계급` |
| Aging/enchant NPC | `phillay-imbue.npc` | `*아이템에이징` |
| Item smelting NPC | `Arad.npc` | `*아이템제련` |
| Crafting NPC | `salon.npc` | `*아이템제작` |
| Teleport NPCs | `mn-013.npc` (Daemon, value `*텔레포트 2`), `milter.npc` (Lost Tower, `*텔레포트 3`), `phillay-civilian2.npc` (default `*텔레포트`) | `*텔레포트 N`, `*대화` |
| Quest event NPCs | `Chocolate.npc`, `Pumpkin.npc`, `BloodyBattle.npc`, `PRISTON.npc` | `*퀘스트이벤트 N`, `*계급 0`, `*대화` |
| Skill/quest guide | `ji_woo.npc` (Guide Ren) | `*계급 1014` |
| Town guards (dialog only) | `ricarden-guard1.npc` (`*계급 1019`), `phillay-guard1.npc` (`*계급 1020`), `bridge-guard.npc` | `*레벨 100`, `*대화` |
| Town civilians | `navisko-civilian2.npc` (`*계급 1011`), Coward npc | `*레벨 100`, `*대화` |
| Star-point event | `rosemari.npc` | `*별포인트적립 10` |
| Survey NPC | `enquete.npc` (`*계급 0`) | `*설문조사 1` |
| Media NPC (video stream) | `BC-Reporter.npc` | `*동영상제목`, `*동영상경로` |
| Bless Castle management | `Bcn01.npc`–`Bcn06.npc` | `*블레스캐슬` |
| Event gift delivery | `itempost.npc` | `*경품배달` |
| Event gift lottery | `Eventgirl.NPC`, `HEventgirl.NPC` | `*경품추첨` |
| NPC-monsters (special event) | `bronzWolverin.npc`, `goldenWolverin.npc`, `fury.npc` | `*크기`, `*효과음`, `*이벤트코드` |
| Knight/mage quest NPCs | `derik.NPC` (`*계급 1012`), `ray.NPC` (`*계급 1013`) | `*계급` |

---

## The `.zhoon` Sidecar Locale Files

Located in `bin/Server/GameServer/NPC/name/` (183 files). These are chained via `*연결파일` at the end of every `.npc`. They contain locale-specific overrides:

```
*E_NAME    "Skill Master, Verkan"
*E_CHAT    "Stout body and noble mind are the key factors..."
*E_CHAT    "..."
```

Because the parser simply continues reading after `*연결파일` reopens the file, all fields in the `.zhoon` are parsed with the same logic as the `.npc`. Each `.zhoon` is matched to exactly one `.npc` by the `*연결파일` directive in the parent `.npc` file.

---

## Non-obvious Conventions and Gotchas

1. **`없음` in shop lists is silently ignored.** The parser loops through `sItem[]` looking for `lstrcmpi(strBuff, sItem[cnt].LastCategory)`. Since no item has `LastCategory == "없음"`, the token is skipped. Writing `*무기판매 없음` is a no-op annotation for human readers.

2. **`*윙퀘스트` and `*퀘스트이벤트` share the same C++ field (`WingQuestNpc`).** The only difference is the default: `*윙퀘스트` defaults to `1`, `*퀘스트이벤트` defaults to `2`. An explicit integer overrides both defaults. An LLM adding a new quest event NPC should use `*퀘스트이벤트` with a unique integer argument.

3. **`*속성 NPC` sets `State=FALSE=0 = smCHAR_STATE_NPC`.** The parser checks `if(lstrcmp(strBuff, "적") == 0)` (enemy) and sets `State=TRUE` (1) for that case, else `State=FALSE` (0). Any value other than `적` — including `NPC` and an absent `*속성` key (zero-initialized) — produces a non-hostile NPC.

4. **`*Name` is not parsed.** Several files (e.g., `ricarden-master.npc`, `navisko-equip.npc`, `ricarden-equip1.NPC`, `ricarden-store.NPC`) contain `*Name "Abaranbo"` or `*Name "Mr Lim"`. This key matches no `lstrcmp` in `smCharDecode` and is silently skipped. It is a developer annotation.

5. **All `*대화` lines in most shipped files are commented out (`//*대화`).** For those NPCs, active dialog depends entirely on the English `*E_CHAT` lines in the `.zhoon` sidecar. `*대화` itself is **not** language-guarded, so a new NPC for an English build may use active `*대화` lines with English text in the `.npc`. In an English build the first English chat line removes the `*대화` lines stored before it and later `*대화` lines are skipped, so NPCs that keep Korean lines next to an English sidecar (the Bless Castle `Bcn0*.npc`, `navisko-equip`, `ruiden-equip`) speak English only; an NPC without English lines keeps its `*대화` lines.

6. **Dialog pool exhaustion is a client risk.** On the server, `SVR_NPC_MSG_MAX=1024` strings (256 bytes each, guarded by `#ifdef _W_SERVER`). On the client, `SVR_NPC_MSG_MAX=32` strings (128 bytes each). If more than 32 unique dialog strings are needed in admin NPC mode, new ones are silently dropped (`src/app/config/fileread.cpp:59`).

7. **`*모델크기` reuses `wPlayClass[1]`.** When `(short)(atof*fONE) == fONE`, the parser resets it to `0` to mean "no scaling" (`src/app/config/fileread.cpp:4658`). Scale `1.0` and default (0) are therefore equivalent.

8. **`*계급` values below 1000 are monster-class codes (`1 = MONSTER_CLASS_BOSS`).** Do not use values 1–999 in `.npc` files; they will incorrectly mark the NPC as boss-class rather than triggering a quest-code dispatch.

9. **`*계급 1001` fires `sinCheckLevelQuest30()` for `JOB_CODE <= 8` — that is, ALL 8 base job classes.** The label "Tempskron" in comments can be misleading. It is not Tempskron-only; see the actual condition at `src/app/playmain.cpp:2459`. Compare with `1002` which checks `JOB_CODE > 4` (Morayion-only) and `1003` which checks `JOB_CODE <= 4` (Tempskron-only).

10. **Shop item arrays use `void*` to store `DWORD` codes.** `SellAttackItem[32]` is declared `void*[]` but stores `(void*)sItem[cnt].CODE` — a DWORD cast to a pointer. Retrieving the value requires casting back to `DWORD`. This is a 32-bit Windows assumption (`sizeof(void*) == sizeof(DWORD) == 4`).

11. **`*이벤트코드` and `*이벤트정보` in NPC files.** These keys are mostly used by monster `.inf` files. In NPC files like `bronzWolverin.npc` and `sillverWolverin.npc`, they appear with `*이벤트코드 100` / `*이벤트정보 1`, making those entities "NPC monsters" that participate in event mechanics.

12. **Server NPC service dispatch (`Svr_Damge.cpp:474`) has a 1.5-second rate limit per player.** `abs(dwLastAttackTime - dwTime) > 1500`. Multiple rapid clicks are ignored.

13. **`*텔레포트 3` has special server handling.** The server sends `WParam=-1` instead of `WParam=0` when `TelePortNpc==3`. This is documented in a source comment as suppressing the normal "message-window" in favor of a Lost Tower-specific message pathway (`src/server/Svr_Damge.cpp:589`).

14. **Eventgirl.NPC and Force-master.NPC DO exist.** The original open question listed them as "possibly absent" but both files are present in `bin/Server/GameServer/NPC/`. `Eventgirl.NPC` uses `*경품추첨`. `Force-master.NPC` uses `*아이템연금`.

15. **`ricarden-store.NPC` has a duplicate `*방어구판매` directive.** Both `*방어구판매 없음` lines are processed — since `없음` is a no-op, the result is correct (zero armor items), but this is a copy-paste artifact.

---

## Annotated Example: `phillay-store.npc`

```
*속성     NPC                           -> State=0 (smCHAR_STATE_NPC)
*모양파일 "char\npc\MN-005\MN-005.INI"  -> szModelName set

*이름     "잡화점 필리아"                -> szName="잡화점 필리아" (overridden by E_NAME in .zhoon)

//*대화   "약한 이도 ..."                -> commented out; inactive

*계급 1002                               -> wPlayClass[0]=1002 (Morayion 30-level quest trigger;
                                            JOB_CODE > 4 check at playmain.cpp:2463)

*무기판매   없음                          -> SellAttackItemCount=0 (no weapons, no-op)
*방어구판매 없음                          -> SellDefenceItemCount=0 (no armor, no-op)
*잡화판매   PL101 PL102 PL103 PL104 ...  -> SellEtcItemCount=15, SellEtcItem[] filled with DWORD codes

*연결파일 "name\phillay-store.zhoon"     -> closes .npc, reopens .zhoon:
                                            *E_NAME "Miscellaneous Store, Pillia"
                                            *E_CHAT "Strong or weak, you have to carry..."
                                            (4 active E_CHAT lines appended to lpNpcMessage[])
```

---

## Annotated Example: `ricarden-master.npc` (Skill Master Berkan)

```
*속성     NPC
*모양파일 "char\npc\TN-007\TN-007.INI"
*이름     "스킬마스터 베르칸"
*Name     "Abaranbo"               -> NOT PARSED, silently ignored

//*대화   "강인한 신체와 ..."         -> all dialog commented out

*계급 1003                          -> wPlayClass[0]=1003 (Tempskron 55-level quest;
                                        JOB_CODE <= 4 check at playmain.cpp:2467)

*스킬수련                           -> SkillMaster=TRUE (SendSkillMenu on click)
*직업전환 2                         -> SkillChangeJob=2 (Tempskron group; passed to SendSkillMenu)

*연결파일 "name\ricarden-master.zhoon"  -> adds *E_NAME "Skill Master, Verkan" + E_CHAT lines
```

---

## Annotated Example: `milter.npc` (Teleport NPC in Lost Tower)

```
*속성     NPC
*모양파일 "char\npc\milter\milter.INI"
*이름     "저주에 걸린 밀터"           -> "Cursed Milter"
*텔레포트 3                            -> TelePortNpc=3 (server sends WParam=-1, LParam=3)
*대화     "이 탑 안에는 저주받은 원혼들로..." (2 active Korean dialog lines)

*연결파일 "name\milter.zhoon"           -> adds *E_NAME "Milter" + E_CHAT overrides
```

---

## Annotated Example: `yura-Force-master.NPC` (Alchemy + Quest Code)

```
*속성     NPC
*모양파일 "char\npc\IceN-03\IceN-03.INI"
*이름     "포스 마스터"                  -> "Force Master"
*계급     1006                            -> wPlayClass[0]=1006 (sinCheckLevelQuest90() triggered)

// 4 dialog lines commented out

*아이템연금                              -> ItemMix=200 (alchemy UI; SendOpenMixItem(sock, 200))

*연결파일 "name\yura-force-master.zhoon"
```

Note that this NPC has **both** a quest code (`*계급 1006`) and a service flag (`*아이템연금`). The client fires the quest check on click; the server independently opens the alchemy window. Both happen simultaneously.

---

## Open Questions (Resolved from Source)

The following items from the first-pass open questions are now resolved:

- **TelePortNpc values**: Value `1` = standard general teleport (e.g., `phillay-civilian2.npc`), `2` = Bless Island routes (`mn-013.npc`, NPC "Daemon"), `3` = Lost Tower (`milter.npc`). No other values appear in shipped files. Value 3 has special server handling (`WParam=-1`).
- **`*계급` values 1006–1013**: All confirmed with shipped NPC files. 1006=`yura-Force-master.NPC`, 1011=`navisko-civilian2.npc`, 1012=`derik.NPC`, 1013=`ray.NPC`. `1010` has a client handler (`sinCheckLevelQuest80_2(0)` at `src/app/playmain.cpp:2483-2484`) but no shipped `.npc` file assigns this code — confirmed by exhaustive grep of all 110 shipped NPC files.
- **`HaCheckQuestNpc()` for codes 1015–1022**: Fully documented. See `src/game/quests/HaQuest.cpp:587`. Dispatches to `cHaQuest::HaCheckQuestElementary(npcNum, QuestKey, KindClan)`.
- **`*아이템연금` (ItemMix=200) vs `*아이템조합` (ItemMix=1)**: The server passes the raw value as `WParam` in `smTRANSCODE_OPEN_MIXITEM`. The client selects the UI based on that value. See `src/server/Svr_Damge.cpp:529-532` and `src/server/OnSever.cpp` (`SendOpenMixItem`).
- **Eventgirl.NPC and Force-master.NPC**: Both files are present. `Eventgirl.NPC` uses `*경품추첨`. `Force-master.NPC` (Ricarden/Phillay area variant) uses `*아이템연금` without a `*계급`. (The NPC directory also contains `HEventgirl.NPC` as a holiday variant.) The earlier claim of "absent files" was incorrect.

---

## Cross-References

- `../gameplay/monsters-ai.md` — `.inf` files use the same `smCharDecode` parser; monster-specific keys (`*공격력`, `*이동력`, `*낙하물`, etc.) are documented there.
- `../gameplay/maps-fields.md` — `.spc` placement files that reference `.npc` paths; `.spm` (spawn monster) and `.spp` (spawn point) sibling formats.
- `../gameplay/items.md` — Item `LastCategory` codes used in `*무기판매`, `*방어구판매`, `*잡화판매` are defined in `src/game/items/sinItem.cpp`.
- `../gameplay/skills.md` — `SkillMaster` and `SkillChangeJob` flags connect to the skill system.
- `../gameplay/character-system.md` — `smCHAR_INFO`, job codes (JOBCODE_FIGHTER=1 through JOBCODE_PRIESTESS=8), and `*직업전환` / `*계급` quest routing.
- `../systems/localization.md` — EUC-KR encoding and locale `#ifdef` guards (`_LANGUAGE_ENGLISH`, `_LANGUAGE_ARGENTINA`, etc.) are covered in detail.
- `../networking/client-netplay.md` — NPC click-to-talk packet encoding (`attack_RegState` carrying quest code in upper 16 bits at `src/app/playmain.cpp:2441`).
- Quest system: `sinCheckLevelQuest*` functions are in `src/sinbaram/` (files like `sinQuest.cpp`). `HaCheckQuestNpc` and `HaCheckQuestElementary` are in `src/game/quests/HaQuest.cpp`. No dedicated quest doc exists yet; planned cross-link: `../gameplay/quests-and-npc.md`.
