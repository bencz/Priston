# Monsters & AI

## Purpose

This document covers the monster data pipeline, the `.inf` file format, all key-value fields parsed from those files, the runtime data structures that hold monster stats, and the server-side AI state machine that drives monster behavior (idle/walk/attack/skill/death). Monsters and NPCs share the same code paths — the difference is purely a flag in `smCHAR_INFO.State` and the value of `smCHAR::ActionPattern`.

The monster system is **server-authoritative**: the server runs `smCHAR::Main()` for every monster every tick, decides all targeting, executes attacks, and streams the result to nearby clients as compressed play-data packets. Clients only display what the server sends — they never control monster logic.

---

## Key Files

| Path | Role |
|---|---|
| `src/network/protocol/smPacket.h` | Defines `smCHAR_INFO` (line 644), `smCHAR_MONSTER_INFO` (line 547), `_FALLITEM` (line 536), `smCHAR_STATE_*` constants (line 500), `MONSTER_CLASS_*` constants (line 2759), race constants `smCHAR_MONSTER_*` (line 504) |
| `src/app/config/fileread.h` | Declares `smCharDecode()`, `DecodeOpenMonster()`, `rsSTG_MONSTER_LIST` (line 45), `sBOSS_MONSTER` (line 37), `rsSTG_MONSTER` (line 26) |
| `src/app/config/fileread.cpp` | Implements `smCharDecode()` — the `.inf` key parser (lines 4279–5380). Also implements `DecodeOpenMonster()` — the `.spm` spawn-list parser (lines 5382–5503) |
| `src/game/actors/character.h` | Declares `smCHAR` class; `smCHAR::smMonsterInfo` and `smCHAR::smCharInfo` are the per-instance stat copies. `CHRMOTION_STATE_*` constants at line 894. `DIST_TRANSLEVEL_*` constants at line 24. |
| `src/game/actors/character.cpp` | Monster AI logic in `smCHAR::Main()` via `switch(ActionPattern)` (line 4075), monster case at line 5012. `BeginAttack_Monster()` (line 11870), `BeginSkill_Monster()` (line 11917), `EventSkill_Monster()` (line 12051) |
| `src/server/OnSever.cpp` | `STG_AREA::OpenMonster()` (line 7143), `STG_AREA::Main()` (line 7410), `srAutoCharMain()` (line 9209), `srAutoPlayMain()` (line 9719), `InitMonster()` (line 1585), `srGetMonsterItem()` (line 2272), `rsPushKillMonster()` (line 32323), `srGetTotalExp()` (line 8303) |
| `src/server/onserver.h` | `STG_AREA` class definition (line 130); `STG_MONSTER_MAX=256` (line 125); `STG_CHAR_INFO` struct |
| `bin/Server/GameServer/Monster/*.inf` | Individual monster stat files (EUC-KR / CP949 encoded) |
| `bin/Server/GameServer/Field/*.spm` | Per-field spawn-zone files listing which monsters appear where |

---

## Data Structures

### `smCHAR_INFO` (`src/network/protocol/smPacket.h:644`)

Holds the base stats shared by both players and monsters. Key monster-relevant fields:

| Field | Type | Meaning |
|---|---|---|
| `szName[32]` | `char[]` | Display name |
| `szModelName[64]` | `char[]` | Path to model `.INI` file |
| `szModelName2[60]` | `char[]` | Event/alternate model; byte 0 flags its presence (64 bytes in older code, reduced to 60) |
| `ModelNameCode2` | `DWORD` | Model code for alternate model |
| `State` | `int` | `smCHAR_STATE_NPC(0)`, `smCHAR_STATE_ENEMY(1)`, `smCHAR_STATE_USER(0x80)` |
| `SizeLevel` | `int` | Shadow/collision size: 0=small, 1=medium, 2=medium-large, 3=large; -1 if unknown name |
| `dwCharSoundCode` | `DWORD` | Character type code (`snCHAR_SOUND_*`) — used heavily in AI switch cases |
| `Level` | `int` | Monster level |
| `Attack_Rating` | `int` | Hit-chance numerator used in `sinGetPVPAccuracy()` |
| `Attack_Damage[2]` | `int[2]` | Min/max melee damage |
| `Attack_Speed` | `int` | Fixed-point attack speed (multiplied by `fONE=256` on load; note: two values read, only second is stored) |
| `Shooting_Range` | `int` | Attack reach in fixed-point world units; used as attack radius in code: `dist = Shooting_Range + 32` |
| `Defence` | `int` | Defence value |
| `Chance_Block` | `int` | Block percentage |
| `Absorption` | `int` | Damage absorption percentage |
| `Move_Speed` | `int` | Walk speed (converted via `ConvMoveSpeed()` on load) |
| `Sight` | `int` | **Squared** sight distance; raw value is squared at load time: `Sight *= Sight` (`src/app/config/fileread.cpp:4794`) |
| `Resistance[8]` | `short[8]` | Elemental resistances. Index-to-element mapping (confirmed from `src/game/items/sinItem.h:344`): 0=Bionic, 1=Earth, 2=Fire, 3=Ice, 4=Lightning, 5=Poison, 6=Water, 7=Wind. The `.inf` parser in `fileread.cpp` writes each element by name (`*생체`, `*물`, `*번개`, `*얼음`, `*바람`, `*지동력`, `*불`, `*독`) via the `sITEMINFO_*` constants, so the parse order differs from the numeric index order. |
| `Life[2]` | `int[2]` | `[0]` = current HP, `[1]` = max HP |
| `Mana[2]` | `int[2]` | `[0]` = current MP, `[1]` = max MP |
| `Exp` / `Exp_High` | `int` / `int` | Low and high 32-bit words of the monster's EXP value, written by `SetExp64(lpCharInfo, GetExp)` from the `*경험치` line (and again after the test-server ×4). `Exp_High` is not adjacent to `Exp` in `smCHAR_INFO`. The kill award itself is taken from `smCHAR_MONSTER_INFO::GetExp`; the client's `DamageExp()` reads the pair with `GetExp64()`. |
| `MonsterDefinition` | `int` | 1 + the index of the definition (`chrMonInfoList`), set by `InitMonster`; `rsMonsterInfo(info)` resolves it |
| `Brood` | `DWORD` | Race flag: `smCHAR_MONSTER_NORMAL(0x00)`, `smCHAR_MONSTER_UNDEAD(0x90)`, `smCHAR_MONSTER_MUTANT(0x91)`, `smCHAR_MONSTER_DEMON(0x92)`, `smCHAR_MONSTER_MECHANIC(0x93)` |
| `wPlayClass[2]` | `WORD[2]` | `[0]` = class code (`MONSTER_CLASS_NORMAL=0`, `MONSTER_CLASS_BOSS=1`, `MONSTER_CLASS_HAMMER=200`, `MONSTER_CLASS_GHOST=300`); `[1]` = model scale override in fixed-point (0 means no override) |
| `StatePoint` | `int` | On spawning, overwritten with `ClassCode` from monster info (`OnSever.cpp:7167`) |
| `ClassClan` | `int` | Clan affiliation; monsters with non-zero value won't attack players of the same clan |

### `smCHAR_MONSTER_INFO` (`src/network/protocol/smPacket.h:547`)

Monster-exclusive data, loaded alongside `smCHAR_INFO`. Both are global arrays on the server (`chrMonsterList[]` / `chrMonInfoList[]`, declared in `OnSever.cpp:795–796`).

| Field | Type | Meaning |
|---|---|---|
| `szName[32]` | `char[]` | English name from `*E_NAME` or `*NAME` (overrides `smCHAR_INFO.szName`) |
| `SkillDamage[2]` | `short[2]` | Min/max skill-attack damage |
| `SkillRange` | `int` | AoE radius for skill attacks |
| `SkillRating` | `int` | Probability (0–100) that a skill is used instead of a normal attack |
| `SkillDistance` | `int` | Maximum range for skill trigger |
| `SkillRangeRect` | `RECT` | Bounding box used for rectangle-shaped skill areas |
| `SkillCurse` | `int` | Curse effect code applied on skill hit |
| `AttackPattern` | `int` | Declared but unused in current logic |
| `ActiveHour` | `int` | Time-of-day restriction: `0`=none, `1`=day only, `-1`=night only |
| `IQ` | `int` | Intelligence 1–10; controls run/walk decision and `AutoMoveStep` delay (see AI section) |
| `Nature` | `int` | Alignment: `smCHAR_MONSTER_NATURAL(0x80)`, `smCHAR_MONSTER_GOOD(0x81)`, `smCHAR_MONSTER_EVIL(0x82)` |
| `Undead` | `int` | Legacy flag (superseded by `Brood`); setting it also sets `Brood = smCHAR_MONSTER_UNDEAD` |
| `GenerateGroup[2]` | `int[2]` | Min/max number of monsters to spawn in a single group |
| `GetExp` | `std::int64_t` | EXP granted to the killing player, before level-difference scaling and bonuses. 64-bit because monster data exceeds `INT_MAX` (for example `IceMine1_BOSS_Tulla` = 3,050,000,000, `43_ET3_BOSS_DevilShire` = 2,550,000,000). `smCHAR_MONSTER_INFO` is an in-memory struct only and is never serialized, so the width change has no wire or file layout impact. |
| `SpAttackPercetage` | `int` | Percentage chance for special-attack mode (stored compressed via `ConvPercent8()`) |
| `MoveRange` | `int` | Leash radius in fixed-point units (default `64*fONE = 64*256 = 16384`); default `DistAroundDbl` on spawn is `(64*20)^2` |
| `DamageStunPers` | `int` | Chance (0–100) that the monster is stunned when hit (default 100%) |
| `PotionCount` | `int` | Maximum number of potions available; randomized on spawn to `[1, PotionCount]` with `PotionPercent` probability |
| `PotionPercent` | `int` | Probability (0–100) that the monster spawns with any potions |
| `AllSeeItem` | `int` | If true, dropped items are visible to all players (not just the killer) |
| `FallItemCount` | `int` | Number of entries in the `FallItems[]` drop table |
| `FallItemPerMax` | `int` | Sum of all percentages in `FallItems[]`; used as the random denominator |
| `FallItemMax` | `int` | Maximum simultaneous item drops per kill |
| `FallItemPlusCount` | `int` | Number of bonus-item entries (`FallItems_Plus[]`) |
| `ClassCode` | `int` | Arbitrary classification integer; copied to `smCHAR_INFO.StatePoint` on spawn |
| `UseEventModel` | `int` | Non-zero if `szModelName2` holds a valid event model path |
| `Real_Sight` | `int` | Raw (non-squared) sight distance; used for Vanish-skill range calculations |
| `FallItems[200]` | `_FALLITEM[]` | Weighted drop table (see `_FALLITEM` below) |
| `FallItems_Plus[3]` | `_FALLITEM[]` | Up to 3 bonus drop slots (`*추가아이템`) |
| `SellAttackItemCount` | `int` | Number of weapon items for sale (NPC) |
| `SellAttackItemCode[32]`, `SellAttackItem[32]` | `DWORD[]`, `sDEF_ITEMINFO*[]` | Weapon sale codes and their definitions |
| `SellDefenceItemCount` | `int` | Number of armour items for sale (NPC) |
| `SellDefenceItemCode[32]`, `SellDefenceItem[32]` | `DWORD[]`, `sDEF_ITEMINFO*[]` | Armour sale codes and their definitions |
| `SellEtcItemCount` | `int` | Number of misc items for sale (NPC) |
| `SellEtcItemCode[32]`, `SellEtcItem[32]` | `DWORD[]`, `sDEF_ITEMINFO*[]` | Misc sale codes and their definitions |
| NPC flags | various `int` | `SkillMaster`, `SkillChangeJob`, `WareHouseMaster`, `ItemMix`, `ItemAging`, `Smelting`, `Manufacture`, `MixtureReset`, `CollectMoney`, `EventGift`, `ClanNPC`, `GiftExpress`, `WingQuestNpc`, `StarPointNpc`, `GiveMoneyNpc`, `TelePortNpc`, `BlessCastleNPC`, `PollingNpc`, `EventNPC` — set when the `.inf` entry is an NPC |
| `EventCode` | `int` | Event ID for event-monster logic |
| `EventInfo` | `int` | Parameter for the event |
| `dwEvnetItem` | `DWORD` | Item code dropped on event-monster kill (note: typo "Evnet" in source) |
| `OpenCount[2]` | `short[2]` | Spawn interval control: `[0]` = interval number, `[1]` = random counter |
| `dwAutoCharCode` | `DWORD` | `GetSpeedSum(szName)` — fast name comparison code set after load |
| `lpNpcMessage[NPC_MESSAGE_MAX]` | `char*[20]` | Pointers into the shared NPC message pool for dialogue lines |
| `NpcMsgCount` | `int` | Number of valid dialogue lines |
| `QuestCode` | `int` | Quest handler code |
| `QuestParam` | `int` | Quest handler parameter |
| `szMediaPlayNPC_Title` | `char*` | Media NPC video title (pointer into NPC msg pool) |
| `szMediaPlayNPC_Path` | `char*` | Media NPC video path (pointer into NPC msg pool) |

### `_FALLITEM` (`src/network/protocol/smPacket.h:536`)

```cpp
struct _FALLITEM {
    DWORD  dwItemCode;   // item code; 0 = "nothing drops"; (sinGG1|sin01) = gold
    int    Percentage;   // weight in the weighted random draw
    short  sPrice[2];    // for gold entries: [0]=min gold, [1]=max gold
};
```

### `STG_CHAR_INFO` (`src/server/onserver.h`)

Transient struct used to configure a new monster spawn:

```cpp
struct STG_CHAR_INFO {
    smCHAR_INFO  smCharInfo;  // filled from chrMonsterList[]
    int          PosiState;   // smCHAR_STATE_ENEMY=1 for monsters
    int          StartFixed;  // TRUE = use StartPosi; FALSE = random spawn point
    POINT        StartPosi;   // specific spawn coordinate if StartFixed
};
```

### `rsSTG_MONSTER_LIST` (`src/app/config/fileread.h:45`)

Per-field spawn configuration, parsed from `.spm` files:

```cpp
struct rsSTG_MONSTER_LIST {
    rsSTG_MONSTER  rsMonster[50];      // weighted monster entries (rsSTG_MONSTER_MAX=50)
    int            PecetageCount;       // sum of all OpenPercentage values
    int            Counter;             // number of valid rsMonster entries
    int            LimitMax;            // max simultaneous monsters on this field
    int            OpenInterval;        // spawn tick mask (power-of-2 − 1; default 0x7F=127)
    int            OpenLimit;           // max monsters per spawn point (default 3)
    DWORD          dwIntervalTime;      // minimum ms between spawns
    sBOSS_MONSTER  sBossMonsters[16];  // boss+escort entries (rsBOSS_MONSTER_MAX=16)
    int            BossMonsterCount;
};
```

---

## `.inf` File Format — Field-by-Field

Files are text, EUC-KR/CP949 encoded. Lines beginning with `//` are comments. Each key is prefixed with `*`. Parsed by `smCharDecode()` in `src/app/config/fileread.cpp:4279`.

The parser calls `fgets` per line, extracts the first word as the key (`decode`), then reads subsequent whitespace-separated tokens as values. String values may be quoted with `"`.

### Shared fields (players and monsters)

| Korean key | Transliteration | Meaning | C++ variable | Exact parser line |
|---|---|---|---|---|
| `*이름` | i-reum | Display name (Korean) | `lpCharInfo->szName` | `fileread.cpp:4330` |
| `*E_NAME` / `*NAME` | (English) | English name. `*E_NAME` outranks `*NAME` regardless of order; an empty value never replaces a name. Other locale keys (`*C_NAME`, `*J_NAME`, ...) are not recognised and are ignored | `lpMonInfo->szName` when monster info is being read, otherwise `lpCharInfo->szName` | `smCharDecode` in `fileread.cpp` |
| `*모양파일` | mo-yang-pa-il | Path to model `.INI` file | `lpCharInfo->szModelName` | `fileread.cpp:4440` |
| `*대화` | dae-hwa | NPC dialogue text. `*E_CHAT` is the English line: the first `*E_CHAT` removes the `*대화` lines stored before it and later `*대화` lines are skipped. Other locale keys (`*C_CHAT`, ...) are ignored | `lpDialogMessage`; stored in NPC message pool via `SetNPCMsg()` | `smCharDecode` in `fileread.cpp` |
| `*속성` | sok-seong | Faction: `적` (enemy) → `State=TRUE(1)`, anything else → `0` (NPC) | `lpCharInfo->State` | `fileread.cpp:4589` |
| `*크기` | keu-gi | Shadow/collision size: `소형`/`중형`/`중대형`/`대형`/`없음` → indexed 0–4; -1 if not matched | `lpCharInfo->SizeLevel` | `fileread.cpp:4601` |
| `*소리` / `*효과음` | so-ri / hyo-gwa-eum | Sound character code (looked up from `dwCharSoundCode[]` table) | `lpCharInfo->dwCharSoundCode` | `fileread.cpp:4618` |
| `*레벨` | re-bel | Level | `lpCharInfo->Level` | `fileread.cpp:4634` |
| `*두목` | du-mok | Boss flag (no value token; directly sets `wPlayClass[0] = MONSTER_CLASS_BOSS = 1`) | `lpCharInfo->wPlayClass[0]` | `fileread.cpp:4642` |
| `*계급` | gye-geup | Class code integer (any integer value, overrides `*두목`) | `lpCharInfo->wPlayClass[0]` | `fileread.cpp:4648` |
| `*모델크기` | mo-del-keu-gi | Model scale multiplier (float × fONE stored as short; value fONE=256 is cleared to 0 = "no override") | `lpCharInfo->wPlayClass[1]` | `fileread.cpp:4655` |
| `*이동력` | i-dong-ryeok | Move speed (float, converted via `ConvMoveSpeed()`) | `lpCharInfo->Move_Speed` | `fileread.cpp:4664` |
| `*공격력` | gong-gyeok-ryeok | Attack damage: two ints (min max) | `lpCharInfo->Attack_Damage[0/1]` | `fileread.cpp:4670` |
| `*공격속도` | gong-gyeok-sok-do | Attack speed (float × fONE; **two values read but only the second is stored**) | `lpCharInfo->Attack_Speed` | `fileread.cpp:4680` |
| `*공격범위` | gong-gyeok-beom-wi | Attack range (integer × fONE) | `lpCharInfo->Shooting_Range` | `fileread.cpp:4690` |
| `*명중력` | myeong-jung-ryeok | Hit rating | `lpCharInfo->Attack_Rating` | `fileread.cpp:4700` |
| `*방어력` | bang-eo-ryeok | Defence | `lpCharInfo->Defence` | `fileread.cpp:4707` |
| `*흡수율` | heup-su-yul | Absorption % | `lpCharInfo->Absorption` | `fileread.cpp:4714` |
| `*블럭율` | beul-leok-yul | Block % | `lpCharInfo->Chance_Block` | `fileread.cpp:4721` |
| `*생명력` / `*라이프` | saeng-myeong-ryeok / ra-i-peu | Max HP; sets both `Life[0]` and `Life[1]` to the same value | `lpCharInfo->Life[0/1]` | `fileread.cpp:4730` |
| `*생체` | saeng-che | Bionic resistance | `lpCharInfo->Resistance[sITEMINFO_BIONIC]` | `fileread.cpp:~4740` |
| `*물` | mul | Water resistance | `lpCharInfo->Resistance[sITEMINFO_WATER]` | `fileread.cpp:~4745` |
| `*번개` | beon-gae | Lightning resistance | `lpCharInfo->Resistance[sITEMINFO_LIGHTING]` | `fileread.cpp:~4751` |
| `*얼음` | eol-eum | Ice resistance | `lpCharInfo->Resistance[sITEMINFO_ICE]` | `fileread.cpp:~4757` |
| `*바람` | ba-ram | Wind resistance | `lpCharInfo->Resistance[sITEMINFO_WIND]` | `fileread.cpp:~4763` |
| `*지동력` | ji-dong-ryeok | Earth resistance | `lpCharInfo->Resistance[sITEMINFO_EARTH]` | `fileread.cpp:~4769` |
| `*불` | bul | Fire resistance | `lpCharInfo->Resistance[sITEMINFO_FIRE]` | `fileread.cpp:~4775` |
| `*독` | dok | Poison resistance (note: stored with `atof` cast to `short`) | `lpCharInfo->Resistance[sITEMINFO_POISON]` | `fileread.cpp:~4782` |
| `*시야` | si-ya | Sight distance (integer, in world units). **CRITICAL**: Raw is saved to `lpMonInfo->Real_Sight` first, then **squared**: `Sight *= Sight`. | `lpCharInfo->Sight` (squared); `lpMonInfo->Real_Sight` (raw) | `fileread.cpp:4794` |
| `*화면보정` | hwa-myeon-bo-jeong | Minimap arrow offset [x, y] | `lpCharInfo->ArrowPosi[0/1]` | `fileread.cpp:4805` |

### Monster-only fields (`if (lpMonInfo)` block, `src/app/config/fileread.cpp:4816+`)

| Korean key | Transliteration | Meaning | C++ variable | Exact parser line |
|---|---|---|---|---|
| `*예비모델` | ye-bi-mo-del | Alternate event model path (stored at `szModelName2+1`, byte 0 stays 0 as a sentinel) | `lpCharInfo->szModelName2+1`; `lpMonInfo->UseEventModel=TRUE` | `fileread.cpp:4819` |
| `*기술공격력` | gi-sul-gong-gyeok-ryeok | Skill damage: two ints (min max) | `lpMonInfo->SkillDamage[0/1]` | `fileread.cpp:4827` |
| `*기술공격거리` | gi-sul-gong-gyeok-geo-ri | Skill trigger distance | `lpMonInfo->SkillDistance` | `fileread.cpp:4837` |
| `*기술공격범위` | gi-sul-gong-gyeok-beom-wi | Skill AoE radius | `lpMonInfo->SkillRange` | `fileread.cpp:4846` |
| `*기술공격률` | gi-sul-gong-gyeok-ryul | Skill use probability (0–100) | `lpMonInfo->SkillRating` | `fileread.cpp:4854` |
| `*저주기술` | jeo-ju-gi-sul | Curse skill code applied on skill use | `lpMonInfo->SkillCurse` | `fileread.cpp:~4862` |
| `*이동타입` | i-dong-ta-ip | Movement type — **parsed and discarded** (reads token into `strBuff` but makes no assignment). This is an unimplemented stub. | (none) | `fileread.cpp:4869` |
| `*이동범위` | i-dong-beom-wi | Leash/patrol radius (float × fONE, default 64×fONE=16384). **Note**: the comment in source incorrectly labels this block `*공격속도` — a source code typo. | `lpMonInfo->MoveRange` | `fileread.cpp:4876` |
| `*활동시간` | hwal-dong-si-gan | Active time: `낮`(day)=1, `밤`(night)=-1, otherwise 0 (no restriction) | `lpMonInfo->ActiveHour` | `fileread.cpp:4884` |
| `*조직` | jo-jik | Group spawn range: two ints (min max simultaneous) | `lpMonInfo->GenerateGroup[0/1]` | `fileread.cpp:4895` |
| `*지능` | ji-neung | IQ (1–10); controls pathfinding aggressiveness and run/walk decision | `lpMonInfo->IQ` | `fileread.cpp:4903` |
| `*구별코드` | gu-byeol-ko-deu | Classification code (arbitrary int) | `lpMonInfo->ClassCode` | `fileread.cpp:4911` |
| `*스턴율` / `*스턴률` | seu-teon-yul | Stun probability when hit (default 100) | `lpMonInfo->DamageStunPers` | `fileread.cpp:4918` |
| `*품성` | pum-seong | Alignment: `good` → `smCHAR_MONSTER_GOOD(0x81)`, `evil` → `smCHAR_MONSTER_EVIL(0x82)`, default/otherwise → `smCHAR_MONSTER_NATURAL(0x80)` | `lpMonInfo->Nature` | `fileread.cpp:4925` |
| `*이벤트코드` | i-ben-teu-ko-deu | Event type code | `lpMonInfo->EventCode` | `fileread.cpp:4941` |
| `*이벤트정보` | i-ben-teu-jeong-bo | Event parameter | `lpMonInfo->EventInfo` | `fileread.cpp:~4948` |
| `*이벤트아이템` | i-ben-teu-a-i-tem | Event item: name string looked up in `sItem[]` table by `LastCategory` field | `lpMonInfo->dwEvnetItem` | `fileread.cpp:~4955` |
| `*특수공격률` | teuk-su-gong-gyeok-ryul | Special attack probability % (compressed via `ConvPercent8()`) | `lpMonInfo->SpAttackPercetage` | `fileread.cpp:~4968` |
| `*언데드` | eon-de-deu | Undead flag: `유`/`있음` → `Undead=TRUE`, also sets `Brood=smCHAR_MONSTER_UNDEAD(0x90)` | `lpMonInfo->Undead`; `lpCharInfo->Brood` | `fileread.cpp:4975` |
| `*몬스터종족` | mon-seu-teo-jong-jok | Race string: `언데드`→`0x90`, `뮤턴트`→`0x91`, `디먼`→`0x92`, `메카닉`→`0x93` | `lpCharInfo->Brood` | `fileread.cpp:4989` |
| `*경험치` | gyeong-heom-chi | EXP granted on kill, parsed with `std::strtoll(token, nullptr, 10)` into the 64-bit `GetExp`; also stored as the 64-bit pair `lpCharInfo->Exp` / `Exp_High` via `SetExp64()` | `lpMonInfo->GetExp`; `lpCharInfo->Exp`, `lpCharInfo->Exp_High` | `src/app/config/fileread.cpp:5060` |
| `*물약보유수` | mul-yak-bo-yu-su | Maximum potion count | `lpMonInfo->PotionCount` | `fileread.cpp:5020` |
| `*물약보유률` | mul-yak-bo-yu-ryul | Probability that the monster spawns with potions | `lpMonInfo->PotionPercent` | `fileread.cpp:5027` |
| `*아이템모두` | a-i-tem-mo-du | All players see dropped item (no owner restriction) | `lpMonInfo->AllSeeItem=TRUE` | `fileread.cpp:5036` |
| `*아이템카운터` | a-i-tem-ka-un-teo | Max simultaneous item drops | `lpMonInfo->FallItemMax` | `fileread.cpp:5041` |
| `*추가아이템` | chu-ga-a-i-tem | Bonus item: `<percentage> <item_name>`. Name looked up in `sItem[]`. Up to `FALLITEM2_MAX=3` entries. | `lpMonInfo->FallItems_Plus[]` | `fileread.cpp:5047` |
| `*아이템` | a-i-tem | Drop table entry: `<percentage> <없음 \| 돈 min max \| item_name...>`. Multiple item names on one line split the percentage equally. In test mode, `없음` (nothing) weight is halved. | `lpMonInfo->FallItems[]` | `fileread.cpp:5064` |
| `*무기판매` | mu-gi-pan-mae | Weapon sale list (NPC only): space-separated item names, up to 32 | `lpMonInfo->SellAttackItemCode[]` | `fileread.cpp:5132` |
| `*방어구판매` | bang-eo-gu-pan-mae | Armour sale list (NPC only): space-separated item names, up to 32 | `lpMonInfo->SellDefenceItem[]` | `fileread.cpp:5148` |
| `*잡화판매` | jap-hwa-pan-mae | Misc item sale list (NPC only): space-separated item names, up to 32 | `lpMonInfo->SellEtcItemCode[]` | `fileread.cpp:5164` |
| `*스킬수련` | seu-kil-su-ryeon | Skill-training NPC flag | `lpMonInfo->SkillMaster=TRUE` | `fileread.cpp:5180` |
| `*직업전환` | jig-eop-jeon-hwan | Job-change NPC; optional int parameter | `lpMonInfo->SkillChangeJob` | `fileread.cpp:5184` |
| `*이벤트매표소` | i-ben-teu-mae-pyo-so | Event ticket booth NPC; optional int parameter | `lpMonInfo->EventNPC` | `fileread.cpp:5194` |
| `*아이템보관` | a-i-tem-bo-gwan | Warehouse NPC | `lpMonInfo->WareHouseMaster=TRUE` | `fileread.cpp:5203` |
| `*아이템조합` | a-i-tem-jo-hap | Item-crafting NPC | `lpMonInfo->ItemMix=TRUE` | `fileread.cpp:5207` |
| `*아이템제련` | a-i-tem-je-ryeon | Smelting NPC | `lpMonInfo->Smelting=TRUE` | `fileread.cpp:5212` |
| `*아이템제작` | a-i-tem-je-jak | Manufacture NPC | `lpMonInfo->Manufacture=TRUE` | `fileread.cpp:5218` |
| `*아이템연금` | a-i-tem-yeon-geum | Alchemy NPC (`ItemMix=200`, not `TRUE`) | `lpMonInfo->ItemMix=200` | `fileread.cpp:5223` |
| `*아이템에이징` | a-i-tem-e-i-jing | Aging NPC | `lpMonInfo->ItemAging=TRUE` | `fileread.cpp:5227` |
| `*믹스처리셋` | mik-seu-cheo-ri-set | Mixture reset NPC | `lpMonInfo->MixtureReset=TRUE` | `fileread.cpp:5232` |
| `*모금함` | mo-geum-ham | Donation-box NPC | `lpMonInfo->CollectMoney=TRUE` | `fileread.cpp:5237` |
| `*경품추첨` | gyeong-pum-chu-cheom | Gift-lottery NPC | `lpMonInfo->EventGift=TRUE` | `fileread.cpp:5247` |
| `*클랜기능` | keul-laen-gi-neung | Clan NPC | `lpMonInfo->ClanNPC=TRUE` | `fileread.cpp:5251` |
| `*경품배달` | gyeong-pum-bae-dal | Gift-express NPC | `lpMonInfo->GiftExpress=TRUE` | `fileread.cpp:5255` |
| `*윙퀘스트` | wing-kwe-seu-teu | Wing-quest NPC; optional int parameter (default 1) | `lpMonInfo->WingQuestNpc` | `fileread.cpp:5260` |
| `*퀘스트이벤트` | kwe-seu-teu-i-ben-teu | Quest-event NPC; optional int parameter (default 2) | `lpMonInfo->WingQuestNpc=2` | `fileread.cpp:5269` |
| `*별포인트적립` | byeol-po-in-teu-jeok-rip | Star-point NPC; optional int parameter (default 20) | `lpMonInfo->StarPointNpc` | `fileread.cpp:5280` |
| `*기부함` | gi-bu-ham | Donation NPC | `lpMonInfo->GiveMoneyNpc=TRUE` | `fileread.cpp:5289` |
| `*텔레포트` | tel-le-po-teu | Teleport NPC; optional int parameter (default 1) | `lpMonInfo->TelePortNpc` | `fileread.cpp:5294` |
| `*블레스캐슬` | beul-le-seu-kae-seul | BlessCastle NPC; optional int parameter (default 1) | `lpMonInfo->BlessCastleNPC` | `fileread.cpp:5303` |
| `*설문조사` | seol-mun-jo-sa | Poll/survey NPC; optional int parameter (default 1) | `lpMonInfo->PollingNpc` | `fileread.cpp:5312` |
| `*동영상제목` | dong-yeong-sang-je-mok | Media-NPC video title | `lpMonInfo->szMediaPlayNPC_Title` | `fileread.cpp:5322` |
| `*동영상경로` | dong-yeong-sang-gyeong-ro | Media-NPC video path | `lpMonInfo->szMediaPlayNPC_Path` | `fileread.cpp:5329` |
| `*출현간격` | chul-hyeon-gan-gyeok | Spawn interval counters: `[0]` = interval number, `[1]` = random counter | `lpMonInfo->OpenCount[0/1]` | `fileread.cpp:5337` |
| `*퀘스트코드` | kwe-seu-teu-ko-deu | Quest handler code + parameter | `lpMonInfo->QuestCode`; `lpMonInfo->QuestParam` | `fileread.cpp:5344` |
| `*연결파일` | yeon-gyeol-pa-il | Include another `.inf` file and continue parsing (closes current file, opens next) | (recursive `fopen`) | `fileread.cpp:~5350` |

---

## `.spm` Spawn-Zone File Format

Parsed by `DecodeOpenMonster()` in `src/app/config/fileread.cpp:5382`. One `.spm` file per field, path stored in `STG_AREA::szCharMonsterFile`. Default values: `OpenInterval=0x7F`, `OpenLimit=3`.

| Key | English alias | Meaning | C++ variable |
|---|---|---|---|
| `*출연자` | `*ACTOR` | Monster name + spawn weight. Matched against `lpCharInfoList[].szName`. | `rsMonster[].szMonsterName`, `OpenPercentage`, `NumOpenStart` |
| `*출연자두목` | `*BOSS_ACTOR` | Boss name + slave name + slave count + list of hours (up to 32 time values) | `sBossMonsters[].MasterMonster`, `.SlaveMonster`, `.SlaveCount`, `.bOpenTime[]` |
| `*최대동시출현수` | `*MAX_ACTOR_POS` | Maximum alive monsters on this field | `LimitMax` |
| `*출현간격` | `*DELAY` | Spawn tick interval: stored as `(1 << N) - 1`. Optional second token sets `dwIntervalTime` in ms. | `OpenInterval`; `dwIntervalTime` |
| `*출현수` | `*MAX_ACTOR` | Max monsters per spawn point | `OpenLimit` |

---

## Monster Loading Pipeline

### Server startup

`InitMonster()` in `src/Server/OnSever.cpp`:

1. Enumerates all non-directory `*.inf` entries under `MonsterPath` (typically `GameServer/Monster/`) using `FindFirstFile`/`FindNextFile`, preserving enumeration order.
2. Allocates one zero-initialized `smCHAR_INFO[]` and one `smCHAR_MONSTER_INFO[]`, each sized to the complete enumerated file set. The arrays do not grow or move during decoding or after their addresses are published.
3. For each file, calls `smCharDecode` with the corresponding entries in the temporary character/monster arrays. After decoding finishes, these arrays are published as `chrMonsterList` and `chrMonInfoList`; the following steps describe entries by those global names.
4. Sets `chrMonInfoList[n].dwAutoCharCode = GetSpeedSum(szName)` for fast name lookup.
5. In test-server mode (`rsServerConfig.TestSeverMode`), multiplies `chrMonInfoList[n].GetExp` by 4 (64-bit) and then rewrites `chrMonsterList[n].Exp` / `Exp_High` from it with `SetExp64()` (`OnSever.cpp:1635–1639`), so the character block always mirrors the multiplied 64-bit value.
6. Calls `ReformCharForm(&chrMonsterList[n])` (`src/game/world/playsub.cpp:4321`) to compute and store an integrity hash of the monster's stat block. The function calls `GetRefromCharState(lpCharInfo, 10)` (`playsub.cpp:4053`), which XORs together the bytes of key fields (Level, Strength, Spirit, Talent, Dexterity, Health, Accuracy, Attack_Rating, Attack_Damage[2], Attack_Speed, Shooting_Range, Critical_Hit, Defence, Chance_Block, Absorption, Move_Speed, Sight, Weight[2], Resistance[8], Attack_Resistance[8], Life[2], Mana[2], Stamina[2], Exp, Next_Exp, Money, StatePoint) using a `Key`-seeded rolling accumulator, then stores the result in `smCHAR_INFO::RefomCode`. The companion `CheckCharForm()` recomputes the hash and compares — a mismatch triggers `SendSetHackUser(81)` and disconnects the client.
7. Increments `chrMonsterCnt` for each decoded definition; there is no fixed 400-definition cutoff. Unreadable definitions are logged and skipped without stopping the remaining enumeration. A source path that cannot fit the decoder's 64-byte buffer, including its NUL terminator, is also logged and skipped.
8. After loading all files, runs `rsInitHardCoreEvent()` then scans `chrMonsterList[]` to link special-purpose monsters (crystals, billing monsters, event NPCs, skill monsters) by name.

The global pointers `chrMonsterList` and `chrMonInfoList` own the arrays until
`Server_RemoveMemory()` releases them. Only `[0, chrMonsterCnt)` contains loaded
definitions. Each character's `MonsterDefinition` is 1 + its index, which
`rsMonsterInfo` turns into the matching entry of the second array; crystal, skill and
field tables retain pointers into this storage.
`InitMonster()` is a startup operation, not a hot-reload API: it rejects calls
while the arrays are already allocated. An empty/unavailable enumeration or a
file count beyond `INT_MAX` returns `FALSE`; allocation failure follows the
normal throwing allocation policy. Startup also rejects a zero loaded count.

This definition count is independent of `AUTOPLAYER_MAX` (concurrent actors)
and `STG_MONSTER_MAX` (per-field actors). Increasing the installed definition
set must not silently leave crystal/skill names unresolved. Crystal association
uses the definition's internal name before `ConvertMonsterNames()` substitutes
the localized display name. When the required definition is absent,
`OpenMonsterFromCristal()` returns `FALSE`; the existing `THROWITEM` handler can
then process the request as an ordinary ground drop. The soul stones (`GP2` 01-09,
`OpenEnemyMonsterFromCristal`) hand the stone back (`-1`) when their monster is not resolved or no field is
under the player; none of their 63 names resolves against the installed definitions today, so they summon
nothing. The Guardian Divine clan crystal (`srCRISTAL_G_DIVINE_CLAN`) opens the last row of the main crystal tables (`srCristalMonster`, or `srCristalMonsterBoss` during a crystal event), "가디안 디바인". See the [item-use packet contract](../networking/packets-items-trade.md).

### Field startup

`STG_AREA::LoadStage()` (see `onserver.h:185`):

1. Loads the `.ASE` mesh.
2. Loads the `.spp` start points.
3. Loads the `.spc` NPC fixed-character list.
4. Calls `DecodeOpenMonster(szCharMonsterFile, &rsMonsterList, chrMonsterList, chrMonsterCnt)` to parse the `.spm` spawn table.

Spawn in `STG_AREA::Main()` (`OnSever.cpp:7410`) proceeds only when `MonsterCount < rsMonsterList.LimitMax` and `(Counter & rsMonsterList.OpenInterval) == 0`.

---

## Monster Spawning — `STG_AREA::OpenMonster()`

`src/server/OnSever.cpp:7143`

```
smCHAR *STG_AREA::OpenMonster(STG_CHAR_INFO *lpStgCharInfo, int gGroup=1)
  1. srFindEmptyChar()        — finds a free slot in the chrAutoPlayer[] pool
  2. SetStartPosChar()        — picks a spawn point
  3. MonsterCount++
  4. ActionPattern = 5        — monster AI mode
  5. memcpy smCHAR_INFO + smCHAR_MONSTER_INFO into the new smCHAR
  6. StatePoint = lpMonInfo->ClassCode
  7. DistAroundDbl = (64*20)^2 = 1,638,400  (default leash radius)
  8. Randomizes PotionCount based on PotionPercent
     Exception: DEATHKNIGHT/KELVEZU/MOKOVA/HESTIAN use PotionCount as VirtualLife display
  9. Applies event damage/defence reduction if active server event flags are set:
     - rsDamgeOffEvent1: 75%; rsDamgeOffEvent2: 50%; rsDefenseOffEvent: DEFENSE_RATE%
  10. Sets DontMoveFlag=1 for VAMPRICMACHINE monster
  11. ReopenCount = REOPEN_COUNT_NUM=256 (or REOPEN_COUNT_NUM*32=8192 for fixed-point spawns)
  12. AddMonTable(lpChar) — registers in STG_AREA::lpCharMonster[]
```

The `gGroup` parameter causes `OpenMonster` to be called `gGroup` times recursively from `STG_AREA::Main()`.

### Monster despawn / sleep

Monsters that are off-screen (no nearby players) enter sleep mode:

- `srAutoPlayMain()` calls `srAutoCharMain()` only when `NearPlayCount > 0` OR state is `CHRMOTION_STATE_DEAD` OR `EventCode != 0`.
- `NearPlayCount` is reset to **256** each time a player's data packet includes this monster (`srTransPlayData()`, `OnSever.cpp:9833`).
- Each invocation of `srAutoPlayMain` that calls `srAutoCharMain` decrements `NearPlayCount` by 1.
- When `NearPlayCount == 0` and the monster is an `smCHAR_STATE_ENEMY`, `ReopenCount` is decremented instead. When `ReopenCount <= 0`, the monster is removed: `Close()` + `MonsterCount--` + `DeleteMonTable()` (`OnSever.cpp:9740–9745`).
- `ReopenCount` is reset to `REOPEN_COUNT_NUM=256` at the **start** of each `srAutoCharMain()` call (`OnSever.cpp:9447`), so a monster that is reactivated by a nearby player instantly gets a fresh countdown.

---

## AI State Machine

All AI runs on the server. `srAutoPlayMain()` (`OnSever.cpp:9719`) is called once per server loop tick. It calls `srAutoCharMain()` for each active monster only when `(srAutoPlayCount & 3) == 0` — i.e., **every 4th tick**.

Within `srAutoCharMain()`, the targeting search only executes when `(srAutoPlayCount & 0x3F) == 0` — i.e., **every 64 calls to srAutoCharMain**, or effectively **every 256 server ticks**.

`srAutoCharMain()` calls `lpChar->Main()` first (motion/physics), then handles death processing and targeting.

The AI entry point in `smCHAR::Main()` is `switch(ActionPattern)` at `src/game/actors/character.cpp:4075`.

### ActionPattern values

| Value | Label | Behavior |
|---|---|---|
| `0` | Player | Human player logic (client-driven movement, inventory, etc.) |
| `1` | Penguin/decoration | Inert — does nothing (`character.cpp:5009`) |
| `5` | **Monster** | Full monster AI (pathfinding, aggro, attack, skill, death) (`character.cpp:5012`) |
| `10` | Animal | Wanders randomly, plays `SOMETIME` motions, no aggro |
| `11` | NPC (basic) | Same as animal but without `SOMETIME` |
| `12` | NPC (advanced) | Uses `NpcMotionRate[]` weighted random motion selection; may walk in patrol range |
| `99` | Replay | Plays back recorded `PlayBuff[]` — used for clients receiving server broadcast |
| `101` | Enlarged character (확대 캐릭터) | Client-side display mode only (`character.cpp:6918`). Advances the frame counter (`frame += 80`, `compFrame = frame / 160`) and returns to `CHRMOTION_STATE_STAND` when the motion ends. Also ticks a separate `TalkFrame`. No AI, no movement, no combat logic. Used for boss-enlargement cutscene presentation. |

### Case 5: Monster AI (the main AI loop)

Located at `src/game/actors/character.cpp:5012`.

**Motion tick:** Each call advances `frame += frameStep`. When the frame reaches `MotionInfo->EndFrame*160`:
- If `Repeat == TRUE`: restart from `StartFrame * 160`.
- Otherwise: transition to `CHRMOTION_STATE_STAND` (or `WALK` on damage recovery).
- Special case: `CHRMOTION_STATE_WARP` — advances frames and calls `Close()` when complete (used for morph/disappear effects).

**Movement:** While in `CHRMOTION_STATE_WALK` or `CHRMOTION_STATE_RUN`, `MoveAngle(moveStep)` advances position each tick. Running does not double the step — it depends on the monster's animation. Special `DontMoveFlag` (set for VAMPRICMACHINE) zeroes `moveStep`.

**IQ and movement decisions** (`character.cpp:5253–5278`):

When `AutoMoveStep <= 0` and motion is `CHRMOTION_STATE_STAND`:
1. `AutoMoveStep = smMonsterInfo.IQ - 5` (minimum 0).
2. Computes squared distance to `ptNextTarget`.
3. If `IQ >= 6` AND `dist < (64*8)^2` (within 512 world units): tries `SetMotionFromCode(CHRMOTION_STATE_RUN)`. If successful, `AutoMoveStep <<= 2` (run phase lasts longer).
4. Otherwise: `SetMotionFromCode(CHRMOTION_STATE_WALK)`.

While `AutoMoveStep > 0`: calls `SetTargetPosi2()` and decrements `AutoMoveStep--`. The monster only takes a movement step when it has commitment.

**Potion usage** (`character.cpp:5288`): When `Life[0]/Life[1] < 30%` and `PotionCount > 0`:
- NPC_MAGICMASTER: heals via SKILL_PLAY_HEALING instead.
- Others: `SetMotionFromCode(CHRMOTION_STATE_EAT)`, `PotionCount--`.

**Leash logic** (`character.cpp:5224–5231`): When moving (`WALK` or `RUN`) and `DistAroundDbl > 0`:
1. Computes squared distance from current pos to `PosiAround` (spawn position, fixed-point).
2. If `dist > DistAroundDbl`: calls `SetTargetPosi(PosiAround)` to override the chase destination.

**Stuck detection** (`character.cpp:5187–5215`): Every 4 frame-end events (`PosBeginCount > 4`), checks if moved < 32 units. If stuck, calls `SetTargetPosi(PosiAround)` and sets a new random angle.

**Attack decision** (`character.cpp:5484`): When `lpTargetChar` is set and not DAMAGE/DEAD/EAT:

```
dist = smCharInfo.Shooting_Range + 32   // in fixed-point units
if dist < 80: dist = 80                  // minimum range
dist >>= FLOATNS; dist *= dist           // convert to squared world units
cnt = GetDistanceDbl(pX,pZ, target.pX, target.pZ)  // squared distance

if (cnt < dist && abs(pY - target.pY) < 64*fONE):
    SetMotionFromCode(CHRMOTION_STATE_ATTACK)
    if SkillRating > 0 && rand()%100 < SkillRating:
        SetMotionFromCode(CHRMOTION_STATE_SKILL)
    face target with GetRadian2D()
else if cnt > DIST_TRANSLEVEL_LOW:
    lpTargetChar = 0   // target lost (too far)
```

**Attack resolution** (`character.cpp:5542`, at `FrameCounter == 40`):
1. Calls `sinGetPVPAccuracy(level, rating, target.level, target.defence)` for hit chance.
2. On hit:
   - If `SKILL` state and `Attack_Damage[0] != 0`: `cnt = GetRandomPos(SkillDamage[0], SkillDamage[1])`.
   - Otherwise: `cnt = GetRandomPos(Attack_Damage[0], Attack_Damage[1])`.
3. Boss monsters (`BABEL`, `CHAOSCARA`, `HESTIAN`, `DEATHKNIGHT`, `MOKOVA`, `KELVEZU`): multiply damage by **8**. KELVEZU additionally sets `target.Life[0] = 0`.
4. Does NOT apply `Absorption` here — absorption is applied on the receiving end.
5. Calls `SendTransAttack()` to the target.

### Targeting / Aggro — `srAutoCharMain()`

`src/server/OnSever.cpp:9209`. Targeting runs when `(srAutoPlayCount & 0x3F) == 0`.

**Summoned monsters** (`lpMasterPlayInfo != NULL`): scan `lpStgArea->lpCharMonster[]` for enemy monsters.

**Regular monsters**: scan all `rsPlayInfo[]` entries where connected and alive:

1. Skip if: not connected, serial==0, Life==0, `State == smCHAR_STATE_ENEMY`, solo-mode mismatch, same clan.
2. Compute 3D squared distance.
3. Skip if `dist >= DIST_TRANSLEVEL_CONNECT` (`0x120000`) or clip limits exceeded.
4. If player uses Vanish skill and monster is not a boss type (BABEL/DEATHKNIGHT/KELVEZU/MOKOVA):
   - Adjusted sight: `dist2 = Real_Sight + (Real_Sight * SKILL_VANISH.Range[param]) / 100` then squared.
   - Note: `SKILL_VANISH.Range[param]` is **negative** (percentage reduction), so sight shrinks. Its row in `src/game/skills/SkillTable.h`: `SKILL_VANISH.Range` = {-40,-46,-52,-58,-64,-70,-75,-80,-85,-90}. Index 0 (skill level 1) = −40% sight reduction; index 9 (skill level 10) = −90% sight reduction.
5. If `dist < dist2` and not `HideMode`: candidate; update `lprsPlayInfo` if this is the nearest so far (`MinDist = dist`).
6. Set `lpChar->lpTargetPlayInfo = lprsPlayInfo`.
7. Call `SetNextTarget(position)`.

**Compulsion skills** (`dwCompulsionTime`): override normal targeting and force a specific player to be targeted until timeout.

**Initial `MinDist`** = `DIST_TRANSLEVEL_LOW = 0x320000` (`character.h:28`).

### Monster-vs-Monster combat (summoned pets)

When `lpMasterPlayInfo != NULL`, the targeting loop scans `lpStgArea->lpCharMonster[]`. Friendly-fire prevention rules:
- Same clan code (`ClassClan`): no attack.
- Skill summon vs. skill summon of same master: no attack.
- Billing crystal vs. billing crystal: no attack.
- If `HoSkillCode` is set and `HoSkillMode=0`: only attacks what the master is targeting.
- A summon's melee hit (`character.cpp`, `FrameCounter == 40`) lands only when the accuracy roll succeeds, the target's `Life[0] > 0` and the target is not in `CHRMOTION_STATE_DEAD`; the accuracy `rand()` is consumed before those checks. `rsSkillDamage_AroundMonster()` (`OnSever.cpp`, monster area skills such as Guardian Saint) likewise skips monsters that are dead or have `Life[0] <= 0`. The same DEAD exclusion applies to player attacks in `Svr_Damge.cpp`.

Every skill summon starts in Auto mode (`HoSkillMode=1`, `OpenMonsterFromSkill`):
Metal Golem (Mechanician), Recall Wolverine (Archer), Fire Elemental
(Magician), Recall Bloody Knight (Shaman) and Summon Arcuda (Atalanta). Like crystal summons, they acquire nearby enemies through this
targeting loop. The original game started them in Manual mode, in which a summon
attacks only its owner's current target (`lpChrTarget`, set by the owner's
attacks), so a fresh summon stood idle until the owner attacked. Double-clicking
the active skill icon still switches between Manual and Auto. A new cast resets
the summon and its tooltip to Auto (`SummonSkillCodeIndex`, set again by each
summon's `F_` function through `ResetSummonMode`).

Summons are time-limited: if `dwUpdateCharInfoTime` has expired, `Life[0]=0` and motion is set to `CHRMOTION_STATE_DEAD`.

---

## Motion States Relevant to Monster AI

All states are defined as `CHRMOTION_STATE_*` in `src/game/actors/character.h:894`:

| Constant | Value | Meaning |
|---|---|---|
| `CHRMOTION_STATE_STAND` | `0x40` | Idle |
| `CHRMOTION_STATE_WALK` | `0x50` | Walking (patrol/approach) |
| `CHRMOTION_STATE_RUN` | `0x60` | Running (chase) |
| `CHRMOTION_STATE_FALLDOWN` | `0x80` | Fall-down state |
| `CHRMOTION_STATE_ATTACK` | `0x100` | Melee attack animation |
| `CHRMOTION_STATE_DAMAGE` | `0x110` | Hit-stagger |
| `CHRMOTION_STATE_DEAD` | `0x120` | Death animation |
| `CHRMOTION_STATE_SOMETIME` | `0x130` | Occasional idle animation (animals only) |
| `CHRMOTION_STATE_EAT` | `0x140` | Potion-use animation |
| `CHRMOTION_STATE_SKILL` | `0x150` | Skill attack animation |
| `CHRMOTION_STATE_WARP` | `0x210` | Transformation / disappear (used for morph events; calls `Close()` when complete) |

---

## Monster Death Handling

When a monster's `Life[0] <= 0` and the death state is detected in `srAutoCharMain()` (`OnSever.cpp:9262`):

1. `CHRMOTION_STATE_DEAD` is set.
2. If `lpAttackDamageList` is set, calls `SelectDamageTop10()` (except for `CASTLE_TOWER_B`), then deletes the list.
3. After `FrameCounter > 128` ticks in DEAD state and `lpMasterPlayInfo == NULL` (`OnSever.cpp:9277`):
   - `lprsPlayInfo = (rsPLAYINFO*)lpChar->lpExt2` (last attacker).
   - If `lpExpAttackPlayInfo` dealt >= 40% of max HP: override to that player.
   - If `dwEvnetItem` set: calls `rsReOpenEventMonster()` to spawn replacement.
   - Calls `rsOpenKilledMonsterSummons()` (see [Kill-triggered summons](#kill-triggered-summons)).
   - Calls `rsPushKillMonster()` to queue kill data to main server. If queue is full (returns FALSE), calls `rsOpen_MonsterItemExp()` directly to distribute items and EXP.
   - Increments `lprsPlayInfo->MonsterKillCounter`.
4. After `FrameCounter > 400` the monster is closed and removed from the area tables.

**One award per death.** `SetMotionFromCode(CHRMOTION_STATE_DEAD)` resets `FrameCounter` to 0 (`smCHAR::ChangeMotion`), and every kill path assigns `lpExt2` when it drives `Life[0]` to 0 or below. A corpse that regained life and was hit again would therefore restart both the 128-frame award timer and the 400-frame removal timer and award EXP again for the same `dwObjectSerial` (the client applies only the first award per monster through `smCHAR::RecvExp`, so the server's `spEXP_Out` total would drift from the client's report). Dead monsters neither regenerate nor take hits:
- Babel regenerates at `FrameCounter == 80` while it has a monster target, and Babel/Death Knight at `EvtFrame == 120` of the attack event, by `rsGetMonsterLifeRegen()` (Babel: `Babel_LifeRegenTable`, row by the number of players within 260 units beyond 6, second column below 20% life). The sum is clamped to `Life[1]` when it exceeds `Life[1]` or is negative (short overflow guard). Neither regeneration runs in `CHRMOTION_STATE_DEAD`.
- Summon melee hits and `rsSkillDamage_AroundMonster()` skip DEAD targets (see Monster-vs-Monster combat).

### EXP formula (`srGetTotalExp()`, `OnSever.cpp:8337`)

`std::int64_t srGetTotalExp(std::int64_t Exp, int Level)` receives `GetExp` and `Level_Diff = monster_level - player_level` (or `monster_level - PartyLevelAverage` for party kills) and returns `Exp`, `(Exp*85)/100`, `(Exp*70)/100` or `(Exp*55)/100` computed in 64-bit arithmetic:

| `abs(Level_Diff)` | EXP multiplier |
|---|---|
| ≤ 10 | 100% |
| 11–20 | 85% |
| 21–30 | 70% |
| > 30 | 55% |

Additional multipliers apply for premium items (`PRIME_ITEM_PACKAGE_*`): bronze=+10%, silver=+20%, gold/none=+30%.

### Item drop flow (`srGetMonsterItem()`, `OnSever.cpp:2272`)

1. Early return if `FallItemPerMax==0` or `FallItemCount==0`.
2. Checks numerous server event flags (Mandoo, ValentineDay, CoupleRing, Watermelon, WhiteContrast, Candydays, BlackSmith, MagicalGreen, TearOfKara, etc.) and the low-level item roll — these can short-circuit and replace the normal drop with an event item.
3. Normal drop draw: `rnd = ((rand()<<7) | ((GetCurrentTime()>>2)&0x7F)) % FallItemPerMax` (`OnSever.cpp:2995`). Note: this is **not** plain `rand()%FallItemPerMax` — uses a mixed randomizer.
4. Single-server mode adjustment (`!AreaServer.IP_Count`): if the first slot is "nothing" (`dwItemCode==0`), 1% chance to force no drop.
5. Iterates `FallItems[]` accumulating `rcnt`; when `rnd` in `[rcnt, rcnt + Percentage)`, that slot is selected.
6. Selected slot: `dwItemCode==0` → FALSE (nothing); `sinGG1|sin01` → gold with `GetRandomPos(sPrice[0], sPrice[1])`; otherwise → looks up in `DefaultItems[]` by CODE and calls `CreateDefItem()`.
7. Daily cap check: if `DefaultItems[].sGenDay[0] > 0` and `sGenDay[1] >= sGenDay[0]`, suppress the drop.
8. **Bonus drops**: `FallItems_Plus[]` entries are processed separately (from `rsOpen_MonsterItemExp()`).

### Kill-triggered summons

Two tables in `OnSever.cpp` name a parent monster whose death opens child monsters. The entry type `srOPENKID_MONSTER` (parent name, child name, `mon_Count`), both tables, `rsFindCatalogueMonster()` and `rsOpenKilledMonsterSummons()` are declared in `src/Server/onserver.h`. Names are the English names the running server holds in `smCharInfo.szName`: `ConvertMonsterNames()` replaces each catalogue name with the monster's `*Name` at startup.

| Entry | Parent | Child | `mon_Count` |
|---|---|---|---|
| `srOpenKidMonster[0]` | `Wanted Morif` (`event_morif.inf`) | `Mini morif` (`M_morif.inf`) | 3 |
| `srOpenSODCrystalGuardMonster[0]` | `fire crystal` | `Course ricarten militia` | 10 |
| `srOpenSODCrystalGuardMonster[1]` | `ice crystal` | `Course ricarten guard` | 10 |
| `srOpenSODCrystalGuardMonster[2]` | `lightning crystal` | `Course bless royal guard` | 10 |
| `srOpenSODCrystalGuardMonster[3]` | `tower crystal` | `Course ricarten guard` | 10 |
| `srOpenSODCrystalGuardMonster[4]` (`srSOD_GUARD_CASTLE_DOOR`) | `castledoor` | `Castledoor soldier` | 6 |

**Trigger.** `srAutoCharMain()` calls `rsOpenKilledMonsterSummons(lpChar, lprsPlayInfo)` when it awards a dead monster (the step after `rsReOpenEventMonster()` and before `rsPushKillMonster()`), on the server that runs the monster. It does not depend on the drop roll or on the monster's drop table. Children are found in `chrMonsterList` by `rsFindCatalogueMonster()` and opened in the dead monster's own area (`lpExt1`) with `STG_AREA::OpenMonster()` (`EvnMonster` set). Each opened monster sends a `smCOMMNAD_USER_WARP` effect at its position through `rsSendCommandUser()`, which reaches the players near the killer. The function returns how many monsters it opened.

- **Kid table** (any field): a Wanted Morif opens 3 Mini Morifs, each within ±64 units (x and z) of the death point, with no leash (`DistAroundDbl = 0`).
- **Guard table** (only when the dead monster's area index is `rsCASTLE_FIELD`, 33): a crystal tower opens the guards of a random row 0–2 (`GetRandomPos(0,2)`), whichever crystal died; the castle door opens row 4. The guards go to every point of `rsSOD_CRYSTAL_GUARD_MONSTER_POS[7]` in field 33 within 300 units (x/z) of the death point, `mon_Count` per matching point, each within ±64 units of the point, leashed to it (`PosiAround`) with `DIST_AROUND_MIDDLE`. A crystal tower or door killed outside field 33 opens nothing.

The points sit next to the castle door and the six crystal towers (`pCastle_Door`, `pCastle_CrystalTower[]` in `BlessCastle.h`):

| Point | x | z | Location |
|---|---|---|---|
| 0 | 34560 | -25785 | castle gate entrance |
| 1 | 34200 | -26080 | near the gate, right |
| 2 | 34900 | -26080 | near the gate, left |
| 3 | 33745 | -28575 | castle middle, right |
| 4 | 35345 | -28575 | castle middle, left |
| 5 | 34135 | -30575 | Valhalla, right |
| 6 | 34975 | -30575 | Valhalla, left |

`TestContentAndCrystalSpawn` (`tests/ServerItemUseTests.cpp`) runs `ConvertMonsterNames()`, checks that every table name is in the catalogue, and kills a Wanted Morif (3 opened), a crystal outside the castle (0), a castle crystal and the castle door at point 0 (10 and 6) and a Mini Morif (0). `tools/sync_test_assets.py` copies the children's models into `tests/assets_test`.

---

## Server Tick Loop

`srAutoPlayMain()` in `src/server/OnSever.cpp:9719`:

```
Every call (each server loop iteration):
  srAutoPlayCount++

Every 4th call (srAutoPlayCount & 3 == 0):
  For each chrAutoPlayer[cnt] where Flag != 0:
    if (NearPlayCount > 0 OR DEAD OR EventCode):
      srAutoCharMain(lpChar)    -- runs Main() + (every 64th: targeting)
      NearPlayCount--
    else if (State == ENEMY && !EventCode):
      ReopenCount--
      if ReopenCount <= 0:
        Close(); MonsterCount--; DeleteMonTable()  // off-screen despawn

Every call (unconditional):
  For each StageArea[cnt] where lpStage != NULL:
    STG_AREA::Main()  -- spawns new monsters, manages day/night

Every 0x3FF calls (roughly every 1024 ticks):
  Update dwServ_GameTimeHour, dwServ_NightDay
```

`NearPlayCount` starts at 256 on spawn and is reset to 256 whenever a player's update packet includes that monster. The countdown effectively gives ~256 × 4 = 1024 server loop ticks of AI activity after the last player packet before sleep. This is the server-side sleeping mechanism for off-screen monsters.

---

## Client-Side Monster Rendering

On the client, monsters received over the network are stored in the same `chrAutoPlayer[]` pool. `ActionPattern == 99` causes `smCHAR::Main()` to replay from the `PlayBuff[]` circular buffer. The server sends position/animation data via `smTRANS_PLAYDATA` packets within `smPLAYDATA_GROUP` batches (`smTRANSCODE_PLAYDATAGROUP`).

Clients call `BeginAttack_Monster()` (`character.cpp:11870`) and `BeginSkill_Monster()` (`character.cpp:11917`) to trigger visual effects only — no damage is computed client-side. Both functions dispatch via `switch(smCharInfo.dwCharSoundCode)` to particle systems in `src/HoBaram/` and `src/sinbaram/`.

### `EventSkill_Monster()` — Per-Species Skill Effect Dispatcher

**Confirmed at `src/game/actors/character.cpp:12051`** (function definition). Called from `smCHAR::EventSkill()` (`character.cpp:12977`) when the monster's state is `smCHAR_STATE_ENEMY`, which delegates immediately to `EventSkill_Monster()` (`character.cpp:12990`).

**Purpose**: Fires the client-side particle/sound effect for each monster species' special skill animation frame event. This is purely a *visual/audio* client function — it does not compute or apply damage. The server drives the actual attack; this is triggered by the replayed motion data (`ActionPattern=99`).

**Dispatch mechanism**: A single `switch(smCharInfo.dwCharSoundCode)` over the monster's sound/type code. Each `case` maps to one or more species.

**Main branches and effects** (structured summary by category):

| Category | Monster type (`snCHAR_SOUND_*` constant) | Effect triggered |
|----------|------------------------------------------|-----------------|
| Projectile shots | `HEADCUTTER`, `OMICRON`, `SHADOW`, `HOBOGOLEM` | `StartEffectMonsterDest()` fires a directed missile particle toward `chrAttackTarget` |
| Melee FX | `TEMPLEGUARD`, `DMACHINE`, `TURTLE_CANNON` | `StartEffectMonsterDest(MONSTER_DMACHINE_MISSILE2)` |
| Succubus family | `SUCCUBUS` (level <75 = Wichi, <80 = Succubus, <90 = Incubus, ≥90 = Incubus Summoner) | Applies curse status (`StartEffect_Serqbus_Skill1`), status displays (`sDisplayState[]`), or `ParkIncubusSummonerSkill()`; branches by `smCharInfo.Level` |
| Evil plant family | `EVILPLANT` (level ≥60 = Evil Plant, else = Evil Maple) | `AssaParticle_EvilPlantShot()` or `AssaParticle_EvilMapleShot()` |
| Stone Golem | `STONEGOLEM` | `AssaParticle_StoneGolemShot()` |
| Snail/Scorpion | `SOLIDSNAIL`, `SCORPION` (level=50 only) | `AssaParticle_SnailShot()` |
| Thorn Crawler | `THORNCRAWLER` | `AssaParticle_ThornCrawlerShot()` |
| Nightmare / Hest | `NIGHTMARE`, `HEST` | `AssaParticle_NightMare()` |
| Castle guardians | `GUARDIAN_SAINT` | `AssaParticleClanMonsterHit1()` |
| Castle crystals | `CASTLE_CRYSTAL_R/G/B` | `AssaParticle_CastleRed/Green/Blue()` |
| Castle soldiers | `CASTLE_SOLDER_A/B/C` | `StartSkill(SKILL_TRIPLE_IMPACT)` + dynamic light |
| Iron Mine monsters | `HYPERMACHINE`, `RUNICGUARDIAN`, `BABEL`, `MOUNTAIN`, `TOWERGOLEM`, `SADNESS`, `IRONFIST`, `MORGON`, `GORGON` | Various `AssaParticle_MonsterIron*()` helpers |
| Ice field monsters | `ICEGOLEM`, `FROST`, `FROZEN`, `MYSTIC`, `DEATHKNIGHT` (KeyCode='N') | Ice particle effects; `MYSTIC` additionally applies a `sDisplayState[].Absorb` reduction |
| Greedy Lake monsters | `SPIDER`, `STINGRAY`, `M_LORD`, `GOBLINSHAMAN` | `ParkAssaParticle_SpiderTrooperHit1()`, `ParkAssaParticle_StingRay()`, `SkillPlay_MummyLord_Effect()` |
| Boss/late game | `BLIZZARD_GIANT`, `DEVIL_BIRD`, `KELVEZU` | `ParkBlizzardGiantSkillToTarget()`, etc.; KELVEZU checks `MotionInfo->KeyCode=='I'` for a secondary hit |
| Dark monsters | `DARKPHALANX`, `FIREWORM`, `CHIMERA`, `BLOODYKNIGHT`, `HELLHOUND`, `DARKGUARD`, `DARKMAGE`, `SETO` | `ParkAssaParticle_Dark*()` or `SkillArchMageFlameWave()` |
| Revived class NPCs (Pluto-era) | `REVIVED_KNIGHT`, `REVIVED_MAGICIAN`, `REVIVED_ARCHER`, `REVIVED_ATALANTA`, `REVIVED_FIGTHER`, `REVIVED_MECANICIAN`, `REVIVED_PIKEMAN`, `REVIVED_PRIESTESS` | Each dispatches further on `MotionInfo->KeyCode` ('O','Z','G','H', etc.) to fire a player-class skill (e.g. Chain Lance, Phoenix Shot, Destroyer, Glacial Spike, Storm Javelin, Vengeance) |
| NPC skill trainer / magic master | `NPC_SKILLMASTER`, `NPC_MAGICMASTER` | Full player-skill animations dispatched by `MotionInfo->KeyCode` |
| Summoned monsters | `S_METALGOLEM`, `S_WOLVERLIN` | Scale-aware `GetMoveLocation()` + `StartEffectMonster()` |
| New-field monsters (Endless Tower) | `SPRIN`, `XETAN`, `RUCA`, `NAZSENIOR`, `UNDEADMAPLE` | Simple projectile/hit effects gated on `MotionInfo->KeyCode=='J'` or `'k'` |
| Event monster | `WATERMELON` | `AssaParticle_IceShot()` |
| `NAZ` | — | Empty case; no effect |
| All other species | — | No `case` match; fall through to the `PlayAttack()` call below the switch |

**After the switch**, regardless of species, the function always calls:
1. `PlayAttack()` — applies the motion's normal attack logic (hit detection frame sync).
2. `CharPlaySound(this)` — plays the monster's configured sound effect.

**Evidence**: `src/game/actors/character.cpp:12051–12976` (full function body).

---

## Key Constants and Magic Numbers

| Symbol | Value | Meaning |
|---|---|---|
| `fONE` | `256` | Fixed-point scale factor (1 world unit = 256 engine units) |
| `FLOATNS` | `8` | Right-shift to convert fixed-point to integer (`>> 8 == / 256`) |
| `AUTOPLAYER_MAX` | `2048` | Maximum concurrent monsters + NPCs across all fields (`OnSever.cpp:685`) |
| `chrMonsterCnt` | Runtime count | Successfully decoded monster type definitions; storage is sized to the startup file enumeration, not a fixed definition limit |
| `STG_MONSTER_MAX` | `256` | Maximum monsters per field (`STG_AREA::lpCharMonster[]`) (`onserver.h:125`) |
| `REOPEN_COUNT_NUM` | `256` | Tick countdown before an off-screen inactive monster is removed (`OnSever.cpp:716`) |
| `DIST_TRANSLEVEL_LOW` | `0x320000` | Monster targeting scan radius limit and leash-break threshold. Confirmed: `#define DIST_TRANSLEVEL_LOW 0x320000` at `src/game/actors/character.h:28` with comment `((64*20)^2)*2`. |
| `DIST_TRANSLEVEL_CONNECT` | `0x120000` | Player update streaming radius; also gate-proximity limit. Confirmed: `#define DIST_TRANSLEVEL_CONNECT 0x120000` at `src/game/actors/character.h:31` with comment `((64*16)^2)*2` (note: the active block, lines 24–31, supersedes the commented-out block at lines 14–21 which had different values). |
| `DIST_AROUND_NEAR` | `256*256` | Small leash radius (`OnSever.cpp:673`) |
| `DIST_AROUND_MIDDLE` | `(16*64)*(16*64)` | Medium leash radius (`OnSever.cpp:674`) |
| Default spawn leash | `(64*20)^2 = 1,638,400` | `DistAroundDbl` set in `OpenMonster()` (`OnSever.cpp:7169–7170`) |
| `FALLITEM_MAX` | `200` | Maximum entries in `FallItems[]` per monster (`smPacket.h:533`) |
| `FALLITEM2_MAX` | `3` | Maximum bonus items (`FallItems_Plus[]`) (`smPacket.h:534`) |
| `NPC_MESSAGE_MAX` | `20` | Maximum NPC dialogue lines (`smPacket.h:542`) |
| `rsSTG_MONSTER_MAX` | `50` | Maximum monster entries per `.spm` file (`fileread.h:34`) |
| `rsBOSS_MONSTER_MAX` | `16` | Maximum boss entries per `.spm` file (`fileread.h:35`) |
| `MONSTER_CLASS_BOSS` | `1` | Boss class code. Confirmed: `#define MONSTER_CLASS_BOSS 1` at `src/network/protocol/smPacket.h:2759`. |
| `MONSTER_CLASS_HAMMER` | `200` | Hammer monster class code. Confirmed: `#define MONSTER_CLASS_HAMMER 200` at `src/network/protocol/smPacket.h:2760`. |
| `MONSTER_CLASS_GHOST` | `300` | Ghost monster class code. Confirmed: `#define MONSTER_CLASS_GHOST 300` at `src/network/protocol/smPacket.h:2761`. Used in server spawn logic: `OnSever.cpp:7530` checks `wPlayClass[0]==MONSTER_CLASS_GHOST` when `rsServerConfig.Event_Ghost` is set to select the ghost event variant (`snCHAR_SOUND_MRGHOST`). Also used at `OnSever.cpp:1744` to handle `MONSTER_CLASS_HAMMER` spawning. |

---

## Non-Obvious Conventions and Gotchas

1. **`Sight` is stored squared.** The `.inf` value `*시야 600` becomes `Sight = 360000` in `smCHAR_INFO`. Never compare `Sight` against a non-squared distance. Use `Real_Sight` for human-readable range. See `fileread.cpp:4794`.

2. **NPC vs. monster distinction.** Both use `smCHAR` and `smCHAR_MONSTER_INFO`. The only differentiators are `smCHAR_INFO.State` (`smCHAR_STATE_NPC=0` vs `smCHAR_STATE_ENEMY=1`) and `ActionPattern` (10/11/12 for NPCs, 5 for monsters). An NPC `.inf` file simply omits `*속성 적` and includes NPC service keys.

3. **Definition vs. per-instance copy.** `smCHAR_INFO.MonsterDefinition` names an entry of the global `chrMonInfoList[]`. At `STG_AREA::OpenMonster()`, both structs are **`memcpy`'d** into the `smCHAR` instance (`OnSever.cpp:7162–7163`), so each live monster has its own independent copy. Modifications to a live monster's `smMonsterInfo` (like `PotionCount--`) do not affect the template.

4. **`PotionCount` is randomized at spawn**, not at init time. `STG_AREA::OpenMonster()` uses `rand() % PotionCount + 1` controlled by `PotionPercent`. DEATHKNIGHT/KELVEZU/MOKOVA/HESTIAN are exceptions — their `PotionCount` is used as the virtual life display value (`UseObject_VirtualLife`). At each even life count KELVEZU opens two ChaosCaras, MOKOVA two Dark Guards and HESTIAN two level-117 Xetans (`rsOpenSubMonster`'s `PreferredLevel`) linked to her arena fighter.

5. **`wPlayClass[0]` encodes boss type.** `MONSTER_CLASS_BOSS = 1` (`smPacket.h:2759`). The key `*두목` sets this directly without reading a value token. Boss monsters have their attacks multiplied by 8 in the damage resolution code.

6. **Model scale via `wPlayClass[1]`.** If `*모델크기 1.5` is set, `wPlayClass[1] = (short)(1.5 * 256) = 384`. Setting `*모델크기 1.0` produces `wPlayClass[1] = 256 = fONE`, which is **immediately zeroed** (`if (wPlayClass[1]==fONE) wPlayClass[1]=0`). So the value 0 means "use default scale" and any other value is a scale multiplier.

7. **Drop table weight sum.** The parser accumulates `FallItemPerMax += percent` for every `*아이템` entry. The draw uses `rnd % FallItemPerMax`. Entries are relative weights, not absolute percentages. A table with entries summing to 500 is valid. In test-server mode, the "nothing" (`없음`) entry weight is halved.

8. **Drop randomizer is not plain `rand()`.** The actual formula is `((rand()<<7) | ((GetCurrentTime()>>2)&0x7F)) % FallItemPerMax` (`OnSever.cpp:2995`), mixing in server time to reduce predictability.

9. **`*이동범위` comment typo in source.** The source comment on that parser block reads `*공격속도` but the actual key checked is `*이동범위` (`fileread.cpp:4876`). This is a cut-and-paste error in the source code comments.

10. **`*이동타입` is an unimplemented stub.** The key is parsed — the value token is read — but the value is never assigned to any field (`fileread.cpp:4869–4873`). There is no movement type logic anywhere in the AI that reads from a movement-type field.

11. **`*공격속도` reads two tokens but only keeps the second.** The two-token read is present in the code (`fileread.cpp:4680–4685`); the first call sets `Attack_Speed`, then immediately the second call overwrites it. So the second (rightmost) value in the `.inf` file is what matters.

12. **Test server EXP multiplier.** `InitMonster()` applies `× 4` to the 64-bit `GetExp` when `rsServerConfig.TestSeverMode` is set and re-derives `Exp` / `Exp_High` from it with `SetExp64()` (`OnSever.cpp:1635–1639`).

13. **Event monsters can replace any normal spawn.** `STG_AREA::Main()` checks `rsServerConfig.Event_*` flags after selecting a monster from the weighted table. Various event types (Hammer child event, Santa Goblin, Mollywolf, MorifSheltom, etc.) can override the selected monster with an event variant.

14. **`dwCharSoundCode` is the monster type enum** — not just for audio. The entire AI `switch` in `BeginSkill_Monster()` and `BeginAttack_Monster()` and special-case physics in `srAutoCharMain()` use it. When adding a new monster, if it shares `dwCharSoundCode` with an existing type, it inherits all hardcoded special-case behavior.

15. **Targeting frequency is every 256 server ticks**, not every tick or every 4 ticks. `srAutoPlayMain` calls `srAutoCharMain` every 4 ticks; within `srAutoCharMain`, targeting runs only when `(srAutoPlayCount & 0x3F) == 0`, adding another 64× multiplier.

16. **Vanish skill reduces — not eliminates — sight.** The formula is `dist2 = Real_Sight + (Real_Sight * SKILL_VANISH.Range[param]) / 100`, then squared. `SKILL_VANISH.Range[param]` contains negative values, so the result is a reduced (but nonzero) sight radius. Boss monsters (BABEL, DEATHKNIGHT, KELVEZU, MOKOVA) ignore Vanish entirely.

---

## Cross-Links

- `docs/gameplay/character-system.md` — `smCHAR` class lifecycle, motion system, coordinate system (fONE, FLOATNS)
- `docs/gameplay/combat-damage.md` — `sinGetPVPAccuracy()`, `Absorption`, damage formula, `SendTransAttack()`
- `docs/gameplay/skills.md` — `SKILL_PLAY_*` constants, `BeginSkill()`, `EventSkill()` pipeline
- `docs/data/npc-script-format.md` — NPC dialogue and quest keys parsed in the same `smCharDecode()` function
- `docs/engine/smd-smb-format.md` — binary model/animation format referenced by `szModelName` in `.inf`
- `docs/networking/client-netplay.md` — `smPLAYDATA_GROUP`, `smTRANSCODE_PLAYDATA1/2/3` packet encoding used to stream monster state
