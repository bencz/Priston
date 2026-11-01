# Players, Classes, Levels & Stats

## Purpose

This document covers every aspect of the **player character** in Priston Tale Classic: the eleven playable classes and their five-tier job tables, the five primary stats and how they drive derived stats (HP/MP/SP, attack, defence, speed, weight), the experience-point level table, stat-point allocation rules, and the integrity-check system that guards against tampering. The primary data structures are `smCHAR_INFO` (the embedded stat block, defined in `src/network/protocol/smPacket.h:644`) and the per-class `JOB_DATA_CODE` table (defined in `src/app/config/fileread.h:214`, populated per-locale in `src/Language/English/e_JobCode.h`). The stat derivation pipeline lives in `src/game/items/sinInvenTory.cpp` inside `cINVENTORY::SetItemToChar()`.

Cross-links: [gameplay/character-system.md](character-system.md), [gameplay/skills.md](skills.md).

---

## Key Files

| Path | Role |
|------|------|
| `src/network/protocol/smPacket.h` | Defines `smCHAR_INFO` (stat block, line 644), `rsPLAYINFO` (server-side player session, line 1094), and `smCHAR_MONSTER_INFO` (NPC/monster-specific fields). |
| `src/app/config/fileread.h` | `JOB_DATA_CODE` struct (line 214), all `JOB_CODE_*` bitmask constants (line 136+), and `BROOD_CODE_*` faction constants (line 209–211). |
| `src/Language/English/e_JobCode.h` | English `JobDataBase[]` array — the canonical list of all classes, tier codes, faction (`Brood`), and per-class function indices (Sight, LifeFunction, ManaFunction, StaminaFunction, DamageFunction). Other locales: `src/Language/Korean/k_JobCode.h`, `src/Language/Brazil/b_JobCode.h`, etc. |
| `src/game/actors/progression/LevelTable.h` | Raw experience values, one per level (1–120). Included directly into `playsub.cpp:1674` to initialise `INT64 ExpLevelTable[]`. |
| `src/game/world/playsub.h` | `CHAR_LEVEL_MAX` define (285). |
| `src/game/actors/progression/Experience.cpp` | `ExpLevelTable[]` (line 128), `AddExp(std::int64_t)` (line 214), `GetNextExp()`, `GetLevelFromExp()`, `DeadPlayerExp()`, `CheckLevelExp()`. |
| `src/game/world/playsub.cpp` | `GetRefromCharState()` (line 1161, anti-tamper hash), `ReformCharForm(smCHAR_INFO *)` (line 1429), `CheckCharForm(smCHAR_INFO *)` (line 1443), CharForm mismatch diagnostic (`TakeCharFormSnapshot()` / `LogCharFormMismatch()`, lines 1454–1534), no-argument `ReformCharForm()` (line 1536) and `CheckCharForm()` (line 1548). |
| `src/persistence/characters/record.cpp` | `ReformCharStatePoint()` (server-authoritative stat-point validator, line 789), `GetStatePoint_LevelQuest()` (bonus points from level quests, line 619), `GetSkillPoint_LevelQuest()` (bonus skill points, line 598), `RestoreSkill()` (line 649), `CheckSkillPoint()` (line 735). |
| `src/game/items/sinInvenTory.cpp` | `cINVENTORY::SearchJobAndSetting()` (line 5140) — sets `LifeFunction`, `ManaFunction`, `StaminaFunction`, `DamageFunction` from `JobDataBase[]`. `cINVENTORY::SetItemToChar()` (line 5176) — the **full stat derivation pipeline**: reads primary stats, applies item bonuses and skill modifiers, and writes every derived stat back into `smCHAR_INFO`. |
| `src/game/actors/sinCharStatus.cpp` | Client-side character screen: `CheckLevel()` (handles client level-up, awards StatePoints and SkillPoints, line 1095), `cCHARSTATUS::LButtonDown()` (stat-point spend, line 452). |
| `src/game/actors/sinCharStatus.h` | `POINT_STRENGTH/SPIRIT/TALENT/DEXTERITY/HEALTH` constants (line 9–13); declares `cCHARSTATUS`. |
| `src/presentation/ui/login/HoLogin.cpp` | `TempscronLineup` / `MoryonLineup` (the classes of the job select screen with their body and face models) and `TempNewCharacterInit` / `MorNewCharacterInit` (starting stats). |
| `src/game/quests/sinQuest.h` | `QUESTBIT_LEVEL_*` bitmask constants used by `GetStatePoint_LevelQuest()` (line 71–77). |

---

## Character Classes

There are **eleven playable classes** in two races. `smCHAR_INFO::JOB_CODE` holds the class number (`JOBCODE_*`, `src/network/protocol/smPacket.h`, 1–11, `MAX_JOBNUM`). `IsMorionJob(jobCode)` in the same header is the only race rule, `IsFemaleJob` the gender rule (gender cosmetics, couple rings, gift armour) and `IsRobeJob` the robe rule (Magician, Priestess and Shaman wear robes, not armour; orbs stay Magician and Priestess only). Use them instead of comparing job numbers.

### Tempskron (`BROOD_CODE_TEMPSKRON = 1`)

| Class | `JOB_CODE` | Specialisation bit | Body / head files |
|-------|-----------|--------------------|-------------------|
| Fighter | 1 | `0x00000002` (`JOB_CODE_FIGHTER`) | `B###`, `tmh-B` |
| Mechanician | 2 | `0x00000001` (`JOB_CODE_MECHANICIAN`) | `A###`, `tmh-A` |
| Archer | 3 | `0x00000008` (`JOB_CODE_ARCHER`) | `D###`, `tfh-D` |
| Pikeman | 4 | `0x00000004` (`JOB_CODE_PIKEMAN`) | `C###`, `tmh-C` |
| Assassin | 9 | `0x00000010` (`JOB_CODE_ASSASSIN`) | `e###`, `Tfh-E` |
| Martial Artist | 11 | `0x00000020` (`JOB_CODE_MARTIALARTIST`) | `f###`, `tfh-f` |

### Morion (`BROOD_CODE_MORAYION = 2`)

| Class | `JOB_CODE` | Specialisation bit | Body / head files |
|-------|-----------|--------------------|-------------------|
| Atalanta | 5 | `0x00020000` (`JOB_CODE_ATALANTA`) | `mB###`, `Mfh-B` |
| Knight | 6 | `0x00010000` (`JOB_CODE_KNIGHT`) | `mA###`, `Mmh-A` |
| Magician | 7 | `0x00080000` (`JOB_CODE_MAGICIAN`) | `mD###`, `Mmh-D` |
| Priestess | 8 | `0x00040000` (`JOB_CODE_PRIEST`) | `mC###`, `Mfh-C` |
| Shaman | 10 | `0x00100000` (`JOB_CODE_SHAMAN`) | `me###`, `Mmh-E` |

`BROOD_CODE_SOPPHETIO = 4` is defined in `src/app/config/fileread.h` but no class uses it.

The specialisation bit (`JOB_DATA_CODE::JobBitCode`) is one bit per class, the same on every tier row. Item specialisation (`sITEMINFO::JobCodeMask`, the `**특화`/`**특화랜덤` lines of `OpenItem` files) and `smCHAR_INFO::JobBitMask` use it. Shaman robes and Assassin/Martial Artist armour name the new classes in their `**특화랜덤` pools.

### Job Advancement Tiers

`JobDataBase[]` (`src/Language/English/e_JobCode.h`) holds five rows per class, T1 to T5, listed in tier order. `GetJobDataCode(job, tier)` returns the row of that tier, clamping it to `0..JOB_TIER_MAX-1`. `smCHAR_INFO::ChangeJob` holds the current tier; job change quests advance it to 3 (T4). `record.cpp` loads 0..4 (`CHANGE_JOB_MAX`) and accepts a saved 4 (T5) only when the session's loaded record already had it (`rsPLAYINFO::spChangeJob_Granted`).

| Class | T1 | T2 | T3 | T4 | T5 |
|-------|----|----|----|----|----|
| Mechanician | Mechanician | Mechanic Master | Metal Leader | Metallion | Metal Rage |
| Fighter | Fighter | Warrior | Champion | Immortal Warrior | Warlord |
| Pikeman | Pikeman | Combatant | Lancer | Lancelot | Bayiolunt |
| Archer | Archer | Huntress Master | Dion's Disciple | Sagittarion | Iskar |
| Assassin | Assassin | Rogue | Shadow | Shadow Walker | Shadow Master |
| Martial Artist | Martial Artist | Striker | Trick Artist | Master | Grand Master |
| Knight | Knight | Paladin | Holy Knight | SaintKnight | Valiant |
| Atalanta | Atalanta | Valkyrie | Brunhild | Valhalla | Queen of Valhalla |
| Priestess | Priestess | Saintess | Bishop | Celestial | Arc Angel |
| Magician | Magician | Wizard | RoyalWizard | ArchMage | Elemental Master |
| Shaman | Shaman | Summoner | High Summoner | Soul Catcher | Soul Master |

The names shown are `szName2`; `szName` keeps the original identifiers (`MartialArtist`, `TrickArtist`, `GrandMaster`, `MetalRage`, `WarLord`) that the server data uses. The tier names, the class bits of the original clients and the new classes' formulas come from the ePT `game.exe` job table (`notes/re`).

`BitMaskJobNames[]` (`src/app/config/fileread.cpp`) is a separate set of bits, indexed by `JOB_CODE-1`, that the `*직업` lines of motion descriptors use to give a motion to some classes only: Fighter `0x1` … Priest `0x80`, Assassin `0x100`, Shaman `0x200`, MartialArtist `0x400`.

---

## `smCHAR_INFO` — The Stat Block

Defined at `src/network/protocol/smPacket.h:644`. This struct is embedded in `rsPLAYINFO::smCharInfo` (server player session, `smPacket.h:1125`) and in the client's `lpCurPlayer->smCharInfo`. It is the authoritative stat record for a player character.

### Identity and Classification Fields

| Field | Type | Offset/Line | Meaning |
|-------|------|---------|---------|
| `szName[32]` | `char[]` | 645 | Character name |
| `szModelName[64]` | `char[]` | 646 | Body model file stem |
| `szModelName2[60]` | `char[]` | 647 | Head model file stem. **Note**: originally `[64]`, reduced to `[60]` — but `GetRefromCharState()` still hashes 64 bytes starting at this field, meaning 4 bytes of `ModelNameCode2` are included in the integrity hash (latent bug; `playsub.cpp:4077`) |
| `ModelNameCode2` | `DWORD` | 648 | Numeric code for head model |
| `dwObjectSerial` | `DWORD` | 650 | Per-session unique object serial number |
| `ClassClan` | `int` | 653 | Owning clan |
| `State` | `int` | 654 | `smCHAR_STATE_NPC=0`, `smCHAR_STATE_ENEMY=1`, `smCHAR_STATE_USER=0x80` — determines combat targeting |
| `SizeLevel` | `int` | 655 | Visual scale level (0=small … 3=large) |
| `dwCharSoundCode` | `DWORD` | 656 | Sound set code |
| `JOB_CODE` | `DWORD` | 661 | Class number 1–11 (`JOBCODE_*`); it does not change with the tier. |
| `Brood` | `DWORD` | 711 | Faction code (`BROOD_CODE_TEMPSKRON=1`, `BROOD_CODE_MORAYION=2`) |
| `ChangeJob` | `DWORD` | 725 | Job advancement tier index (0=T1 … 4=T5) |
| `JobBitMask` | `DWORD` | 726 | Specialisation bit of the class (`JobBitCode` of its rows). Set by `SearchJobAndSetting()`. |
| `wPlayClass[2]` | `WORD[2]` | 729 | Class (extended, for internal display) |

### Primary Stats

| Field | Type | Line | Korean | Meaning |
|-------|------|------|--------|---------|
| `Level` | `int` | 662 | 레벨 | Character level (1–`CHAR_LEVEL_MAX`) |
| `Strength` | `int` | 663 | 힘 | Strength — governs melee damage, max weight |
| `Spirit` | `int` | 664 | 정신력 | Spirit — governs mana pool and magic damage |
| `Talent` | `int` | 665 | 재능 | Talent — governs attack rating, defence, move speed |
| `Dexterity` | `int` | 666 | 민첩성 | Dexterity — governs ranged attack rating and ranged damage. Called "Agility" in the character-creation table comments (`HoLogin.cpp:306`) but stored in `Dexterity`. |
| `Health` | `int` | 667 | 건강 | Health — governs HP and stamina pool |

These five map to the in-game "Ability Points" display and to the `POINT_STRENGTH=1 … POINT_HEALTH=5` constants in `src/game/actors/sinCharStatus.h:9–13`.

### Derived / Computed Stats

These are recalculated every time `SetItemToChar()` is called (which happens on equip/unequip, level-up, stat-point spend, and skill activation). Do not write them directly outside the pipeline.

| Field | Type | Line | Meaning |
|-------|------|------|---------|
| `Accuracy` | `int` | 672 | Hit accuracy (looked up from `Accuracy_Table[]` indexed by `Attack_Rating`) |
| `Attack_Rating` | `int` | 673 | Attack rate / hit chance numerator |
| `Attack_Damage[2]` | `int[2]` | 674 | Damage range `[0]`=min, `[1]`=max |
| `Attack_Speed` | `int` | 675 | Attack speed (weapon speed + skill modifiers) |
| `Shooting_Range` | `int` | 676 | Ranged attack distance |
| `Critical_Hit` | `int` | 677 | Critical chance %, capped at 50 client-side (`sinInvenTory.cpp:6114`) |
| `Defence` | `int` | 679 | Physical defence |
| `Chance_Block` | `int` | 680 | Block rate % |
| `Absorption` | `int` | 681 | Damage absorption |
| `Move_Speed` | `int` | 683 | Movement speed |
| `Sight` | `int` | 684 | Vision range (set to `sinSight + 180` — the `+180` is hardcoded at `sinInvenTory.cpp:6132`) |
| `Weight[2]` | `short[2]` | 685 | `[0]`=current carry weight, `[1]`=max carry weight |
| `Resistance[8]` | `short[8]` | 690 | Elemental resistances. Full verified index mapping (from `src/game/items/sinItem.h:344`): 0=Bionic (`sITEMINFO_BIONIC`), 1=Earth (`sITEMINFO_EARTH`), 2=Fire (`sITEMINFO_FIRE`), 3=Ice (`sITEMINFO_ICE`), 4=Lightning (`sITEMINFO_LIGHTING`), 5=Poison (`sITEMINFO_POISON`), 6=Water (`sITEMINFO_WATER`), 7=Wind (`sITEMINFO_WIND`). Note: the previous entry listed 3=Lightning and 4=Ice, which was reversed. |
| `Attack_Resistance[8]` | `short[8]` | 691 | Elemental attack power bonuses |
| `Life_Regen` | `float` | 700 | HP regeneration rate per tick |
| `Mana_Regen` | `float` | 701 | MP regeneration rate per tick |
| `Stamina_Regen` | `float` | 702 | SP regeneration rate per tick |
| `LifeFunction` | `int` | 718 | Formula selector for max HP (1–5, set from `JobDataBase` by `SearchJobAndSetting()`) |
| `ManaFunction` | `int` | 719 | Formula selector for max MP (1–3) |
| `StaminaFunction` | `int` | 720 | Formula selector for max SP. Set from `JobDataBase` but NO `switch(StaminaFunction)` exists in the live `SetItemToChar()` code — all classes use the universal SP formula. |
| `DamageFunction[2]` | `short[2]` | 721 | Persistent damage formula selectors stored in the struct: `[0]`=melee/close, `[1]`=ranged weapon. The third (magic) index from `JOB_DATA_CODE::DamageFunction[2]` is stored only in the local `sinDamageFunction[2]` during `SetItemToChar()` and is NOT persisted here. |

### Resources

| Field | Type | Line | Meaning |
|-------|------|------|---------|
| `Life[2]` | `short[2]` | 696 | `[0]`=current HP, `[1]`=max HP |
| `Mana[2]` | `short[2]` | 697 | `[0]`=current MP, `[1]`=max MP |
| `Stamina[2]` | `short[2]` | 698 | `[0]`=current SP, `[1]`=max SP |

### Economy / Progression

| Field | Type | Line | Meaning |
|-------|------|------|---------|
| `Exp` | `int` | 704 | Lower 32 bits of experience (XOR-encoded with `CodeXorExp`). Never read directly. |
| `Exp_High` | `int` | 731 | Upper 32 bits of experience (only active when `_MODE_EXP64` is defined). XOR-encoded with `CodeXorExp_High`. |
| `Next_Exp` | `int` | 705 | Cached XP threshold for next level-up |
| `Money` | `int` | 707 | Gold carried |
| `StatePoint` | `int` | 713 | Unspent stat points |

### Miscellaneous Fields

| Field | Type | Line | Meaning |
|-------|------|------|---------|
| `RefomCode` | `DWORD` | 723 | Anti-tamper integrity checksum of stat block (see `CheckCharForm`/`ReformCharForm`) |
| `wPlayerKilling[2]` | `WORD[2]` | 728 | PK count tracking |
| `ArrowPosi[2]` | `short[2]` | 715 | Inventory slot indices of arrows |
| `Potion_Space` | `int` | 716 | Maximum number of simultaneous potions |
| `bUpdateInfo[4]` | `BYTE[4]` | 714 | Per-field dirty counters used to rate-limit stat sync packets |
| `wVersion[2]` | `WORD[2]` | 745 | Stat reset tracking: `wVersion[1] == 1` means stats have been reset once via "Gravity Scroll" (`sinCharStatus.cpp:1246–1269`). A second reset request returns FALSE without action. |
| `GravityScroolCheck[2]` | `short[2]` | 738 | Gravity Scroll state: `[0]` = number of scrolls used (each adds 50 to max weight, `sinInvenTory.cpp:6159–6163`). |
| `sEventParam[2]` | `short[2]` | 733 | Event parameters: `[0]`=event code, `[1]`=event param |
| `sPresentItem[2]` | `short[2]` | 735 | Lucky coupon / present item slot |
| `dwTemp[11]` | `DWORD[11]` | 740 | Reserved/padding (reduced from 12 to accommodate `GravityScroolCheck`) |

---

## `JOB_DATA_CODE` — Per-Class Function Indices

```cpp
// src/app/config/fileread.h:214
struct JOB_DATA_CODE {
    char  *szName;           // English display name (szName in e_JobCode, used in UI)
    char  *szName2;          // Second English name (szName2, e.g. "Huntress Master")
    DWORD  JobBitCode;       // class specialisation bit, the same on every tier
    DWORD  JobCode;          // class number 1-11
    DWORD  Brood;            // Faction

    int    Sight;            // Base vision contribution (comment: "+5 overhead")
    int    LifeFunction;     // HP formula selector (1-5)
    int    ManaFunction;     // MP formula selector (1-3)
    int    StaminaFunction;  // SP formula selector (set but not branched upon in SetItemToChar())
    short  DamageFunction[3]; // [0]=melee damage type, [1]=ranged weapon type, [2]=magic type
};
```

The T2–T5 entries in `JobDataBase[]` only populate `szName`, `szName2`, `JobBitCode`, `JobCode`, and `Brood`; all function-index fields are zero. `SearchJobAndSetting()` always looks up the T1 entry by `smCHAR_INFO::JOB_CODE` to read the function indices, regardless of current tier.

Values for the eleven T1 rows (`src/Language/English/e_JobCode.h`):

| Class | Sight | LifeFunc | ManaFunc | StamFunc | DmgFunc[0] | DmgFunc[1] | DmgFunc[2] |
|-------|-------|----------|----------|----------|------------|------------|------------|
| Mechanician | 65 | 2 | 2 | 2 | 2 | 2 | 0 |
| Fighter | 70 | 1 | 3 | 1 | 1 | 2 | 0 |
| Pikeman | 75 | 1 | 3 | 1 | 1 | 2 | 0 |
| Archer | 80 | 3 | 3 | 2 | 3 | 1 | 0 |
| Assassin | 80 | 3 | 3 | 2 | 1 | 2 | 0 |
| Martial Artist | 80 | 3 | 3 | 2 | 1 | 2 | 0 |
| Knight | 190 | 2 | 2 | 2 | 1 | 2 | 0 |
| Atalanta | 200 | 2 | 2 | 2 | 2 | 1 | 0 |
| Priestess | 200 | 4 | 1 | 3 | 3 | 2 | 2 |
| Magician | 190 | 5 | 1 | 3 | 3 | 2 | 1 |
| Shaman | 200 | 2 | 1 | 2 | 3 | 2 | 1 |

These function indices are read in `cINVENTORY::SearchJobAndSetting()` (`src/game/items/sinInvenTory.cpp`) and written into the live `smCHAR_INFO` fields (`LifeFunction`, `ManaFunction`, `StaminaFunction`) and into the local variables `sinDamageFunction[0/1/2]` used during `SetItemToChar()`.

---

## Starting Stats at Character Creation

Defined in `src/presentation/ui/login/HoLogin.cpp`, one table per race of `CHARACTER_INIT_ROWS` rows (`src/game/actors/sinCharStatus.h`). Format: `{ JobCode, Strength, Spirit, Talent, Dexterity, Health }` (the comment in the source spells Dexterity as "Agility"). `FindNewCharacterInit(jobCode)` returns the row of a class from either table; character creation, the stat reset and the per-stat reset use it.

### Tempskron (`TempNewCharacterInit`)

| Index | Class | JobCode | Str | Spi | Tal | Dex | Hlt | Stat Sum |
|-------|-------|---------|-----|-----|-----|-----|-----|----------|
| 0 | Mechanician | 2 | 24 | 8 | 25 | 18 | 24 | 99 |
| 1 | Fighter | 1 | 28 | 6 | 21 | 17 | 27 | 99 |
| 2 | Pikeman | 4 | 26 | 9 | 20 | 19 | 25 | 99 |
| 3 | Archer | 3 | 17 | 11 | 21 | 27 | 23 | 99 |
| 4 | Assassin | 9 | 25 | 10 | 22 | 20 | 22 | 99 |
| 5 | Martial Artist | 11 | 26 | 9 | 20 | 20 | 24 | 99 |

### Morion (`MorNewCharacterInit`)

| Index | Class | JobCode | Str | Spi | Tal | Dex | Hlt | Stat Sum |
|-------|-------|---------|-----|-----|-----|-----|-----|----------|
| 0 | Knight | 6 | 26 | 13 | 17 | 19 | 24 | 99 |
| 1 | Atalanta | 5 | 23 | 15 | 19 | 19 | 23 | 99 |
| 2 | Priestess | 8 | 15 | 28 | 21 | 15 | 20 | 99 |
| 3 | Magician | 7 | 16 | 29 | 19 | 14 | 21 | 99 |
| 4 | Shaman | 10 | 15 | 27 | 20 | 15 | 22 | 99 |

The values are the original client's (the ePT `game.exe` holds the same tables, Martial Artist included).

The job select screen shows the classes of `TempscronLineup` (six: the four originals, Assassin,
Martial Artist) or `MoryonLineup` (five: the four originals, Shaman), in the order of the stat
tables above; `CHARACTER_JOB_MAX` (6) bounds both. Five stand 45 units apart from -90 to 90, six
keep that width (`GetJobCharacterPos`).

On the first login the server hands out the starting kit (`rsStartUser_PresentItem`, enabled by
`*DEFAULT_ITEM_USER`): the class weapon (Assassin dagger `WD101`, Shaman phantom `WN101`, Martial
Artist vambrace `WV101`, Archer `WS101`, Atalanta `WT101`, Magician and Priestess `WM101`; Fighter,
Mechanician, Pikeman and Knight one of `WS201`/`WA101`/`WH101` whose spec pool holds their class),
then a Faded Robe (`DA202`) for robe classes (`IsRobeJob`) or a Battle Suit (`DA102`) for the rest.
`rsPutPerfectItem` makes each one a perfect item (`CreatePerfectItem`: every rolled attribute at its
best) with the class's spec; `DefItemTakesSpec` is the rule for which specs an item can take.

At creation, `StatePoint = 0` (`src/app/playmain.cpp:1773`). The total base stat pool at level 1 is always 99.

---

## Level System

### Experience Table

`ExpLevelTable[]` is a global `INT64` array defined at `src/game/world/playsub.cpp:1674`:

```cpp
INT64 ExpLevelTable[] = {
#include "LevelTable.h"
    -1 };
```

`LevelTable.h` contains 120 values (one per level from 1 to 120, where entry index 0 = XP floor for level 1 = 0). The sentinel value `-1` marks end-of-table. Entry `[i]` is the cumulative XP required to be at level `i+1`.

Selected XP thresholds from `src/game/actors/progression/LevelTable.h`:

| Level | XP Required |
|-------|------------|
| 1 | 0 |
| 10 | 140,001 |
| 20 | 1,824,702 |
| 30 | 8,443,919 |
| 50 | 77,236,719 |
| 80 | 1,878,851,311 |
| 100 | 38,712,241,890 |
| 120 | 1,484,134,441,788 |

### Maximum Level

`CHAR_LEVEL_MAX` is **285**, a single unconditional define in `src/game/world/playsub.h`. `ExpLevelTable[]` has `CHAR_LEVEL_MAX + 1` entries (enforced by `static_assert`).

### Experience Encoding (Anti-Cheat)

The `Exp` and `Exp_High` fields are XOR-encoded in memory using two rolling keys `CodeXorExp` and `CodeXorExp_High`. All EXP reads go through `GetXorExp64(smCHAR_INFO*)` and all writes go through `SetExp64()`. `CodeXorCharInfo_Exp()` (`playsub.cpp:1685`) toggles the XOR on the live `lpCurPlayer->smCharInfo` before and after the encoded value is consumed. The raw values in `smCHAR_INFO.Exp` / `.Exp_High` are meaningless without the XOR keys.

### Level-Up Flow (Client)

`CheckLevel()` (`src/game/actors/sinCharStatus.cpp:1095`) is called every frame from `cCHARSTATUS::Main()`. Guard: `OldLevelTemp - 176 != OldLevel` returns early (tamper detection on `OldLevel`). When `sinChar->Level > OldLevel`:

1. `cInvenTory.SetItemToChar()` — recompute all derived stats.
2. `CheckCharForm()` — verify integrity.
3. Award skill points: `sinSkill.SkillPoint++` for every even level ≥ 10; `sinSkill.SkillPoint4++` for every even level ≥ 60 (`sinCharStatus.cpp:1103–1107`).
4. **Per-level quest stat bonuses** (if applicable at this level):
   - If `QUESTBIT_LEVEL_80_2` and `QUESTBIT_LEVEL_90_2` quest bits are set and `Level >= 90`: `StatePoint += 3` (per level above 89, `sinCharStatus.cpp:1116`).
   - If `QUESTBIT_LEVEL_80_2` is set and `Level >= 80`: `StatePoint += 2` (per level above 79, `sinCharStatus.cpp:1120`).
5. Award flat stat points: `sinChar->StatePoint += sinLevelPoint * 5` (`sinCharStatus.cpp:1123`).
6. `ReformCharForm()` — re-seal integrity hash.
7. Restore HP/MP/SP to max.
8. `cInvenTory.CheckDamage()` — recheck weapon requirements.

**Note**: The per-level quest bonuses in step 4 are awarded incrementally each level (not as a lump sum). Together with `GetStatePoint_LevelQuest()` in `ReformCharStatePoint()`, a character at level 90+ who has completed `QUESTBIT_LEVEL_80_2` + `QUESTBIT_LEVEL_90_2` receives 5 (flat) + 2 (LEVEL_80_2 bonus) + 3 (LEVEL_90_2 bonus) = 10 StatePoints per level above 90.

### Level-Up Flow (Server / `AddExp`)

In `int AddExp(std::int64_t Exp)` (`src/game/actors/progression/Experience.cpp:214`, runs on the client):
- EXP is added with saturation at `ExpLevelTable[CHAR_LEVEL_MAX] - 1` (the sentinel minus one, i.e. wraparound protection only); a negative `Exp` subtracts `uint64(0) - uint64(Exp)` with a floor at the current level's threshold.
- If `exp64 > ExpLevelTable[99]` and `ChangeJob < 3`: XP is not added (prevents exceeding level 100 without T4 advancement).
- If `exp64 >= ExpLevelTable[Level]` and `Level < CHAR_LEVEL_MAX`:
  - `Level++` repeated while the next threshold is also reached, cache `Next_Exp = GetNextExpField(Level)` (clamped to `INT_MAX`), trigger level-up effect.
  - `ReformCharForm()`, `SendPlayUpdateInfo()` + `SaveGameData()`.

**Client vs server split**: The server only increments `Level` in `AddExp()`. The stat points, skill points, and derived stat recompute happen client-side in `CheckLevel()` on the next frame. The server does not award StatePoints or SkillPoints directly during `AddExp()`.

### Death EXP Penalty

`DeadPlayerExp()` (`src/game/world/playsub.cpp:1884`) applies XP loss on death for characters at level ≥ 11:

- Loss = `(HighExp - LowExp) / Penalty`, where Penalty comes from `GetDeathPenalty()`.
- Default penalty divisor is `100` (= 1% loss per death). Equipping aging rings (item slot 4 or 5 with `ITEM_KIND_AGING`) increases the divisor, reducing loss.
- In castle battle fields (`FIELD_STATE_CASTLE`), penalty = 0.
- If a Resurrection Stone (`sinBI1|sin04`) is in inventory, it is consumed and death loss is negated.

---

## Stat Points

### Accumulation

Starting pool at character creation: all 99 points are pre-allocated by `TempNewCharacterInit` / `MorNewCharacterInit` with `StatePoint = 0`.

Each level-up awards **5 StatePoints** (flat):
```cpp
sinChar->StatePoint += sinLevelPoint * 5;  // sinCharStatus.cpp:1123
```

Quest bonus stat points are additionally awarded:

**Per-level quest bonuses in `CheckLevel()`** (`sinCharStatus.cpp:1113–1122`):
- If `QUESTBIT_LEVEL_80_2` and `QUESTBIT_LEVEL_90_2` are set and `Level >= 90`: `+3 StatePoints` per level.
- If `QUESTBIT_LEVEL_80_2` is set and `Level >= 80`: `+2 StatePoints` per level.

**Total lump-sum bonus from `GetStatePoint_LevelQuest()`** (`src/persistence/characters/record.cpp:619`) used by `ReformCharStatePoint()` for server-side validation:

| Quest Bit | Bit Value | Level Threshold | Bonus |
|-----------|-----------|----------------|-------|
| `QUESTBIT_LEVEL_30` | 1 | ≥30 | +5 flat |
| `QUESTBIT_LEVEL_55` | 2 | ≥55 | Empty block — NO bonus (UNVERIFIED if this was ever implemented) |
| `QUESTBIT_LEVEL_70` | 4 | ≥70 | +5 flat |
| `QUESTBIT_LEVEL_80` | 8 | ≥80 | +5 flat |
| `QUESTBIT_LEVEL_80_2` | 64 | ≥80 | `+(Level - 79) * 2` |
| `QUESTBIT_LEVEL_90_2` | 128 | ≥90 | `+(Level - 89) * 3` |

Additional defined constants with no effect in `GetStatePoint_LevelQuest()`: `QUESTBIT_LEVEL_85 = 16`, `QUESTBIT_LEVEL_90 = 32` — these bits are checked in `sinInvenTory.cpp` for the +40 HP bonus (see below) but are not stat-point sources.

### Skill Point Bonus from Quests (`GetSkillPoint_LevelQuest`, `record.cpp:598`)

| Quest Bit | Level Threshold | Skill Bonus |
|-----------|----------------|-------------|
| `QUESTBIT_LEVEL_30` | ≥30 | Empty block — no bonus |
| `QUESTBIT_LEVEL_55` | ≥55 | +1 SkillPoint |
| `QUESTBIT_LEVEL_70` | ≥70 | +1 SkillPoint |
| `QUESTBIT_LEVEL_80` | ≥80 | +2 SkillPoints |

### Spending (Client)

The character screen (`cCHARSTATUS::LButtonDown()`, `src/game/actors/sinCharStatus.cpp:452`) processes clicks on five stat arrow buttons:
- **1 click** (normal): `sinChar->Strength/Spirit/Talent/Dexterity/Health += 1; sinChar->StatePoint -= 1;`
- **'B' key held** (`#ifdef USE_NEW_FEATURES` or `smConfig.DebugMode`, `sinCharStatus.cpp:494–497`): spends 9 points at once.
- **Undo button (button 6, `PointButtonPosi == 6`)**: reverts the last stat spend using a 5-slot history ring `TempStatePoint[5]`.

After each spend: `CheckCharForm()`, stat change, `ReformCharForm()`, `cInvenTory.SetItemToChar()`, `cInvenTory.CheckDamage()`.

### Server-Side Validation

`ReformCharStatePoint()` (`src/persistence/characters/record.cpp:789`) is called when loading a character from the database:

```cpp
int ReformCharStatePoint( smCHAR_INFO *lpCharInfo, DWORD dwLevelQuestLog )
{
    int Total = abs(Strength) + abs(Spirit) + abs(Dexterity) + abs(Health) + abs(Talent) + abs(StatePoint);
    int NewState = 99 + ((Level - 1) * 5);
    NewState += GetStatePoint_LevelQuest(Level, dwLevelQuestLog);
    StatePoint += (NewState - Total);
    // if StatePoint <= -10: reset stats to Str=1, Spi=8, Dex=1, Hlt=8, Tal=1
}
```

The formula `99 + (Level-1)*5` means total stat pool at level 1 = 99; each level adds 5. On severe mismatch (StatePoint ≤ −10 after correction), stats are reset to minimal base values.

---

## Derived Stat Formulas

All formulas are computed in `cINVENTORY::SetItemToChar()` (`src/game/items/sinInvenTory.cpp:5176`). Local float variables `fstrength`, `fhealth`, `ftalent`, `fSpirit`, `fDexterity`, `fLevel` are cast from primary stats before computation.

### Attack Rating

```cpp
sinChar->Attack_Rating = (int)((sinAttack_Rating + (fDexterity*3.1) + (fLevel*1.9) + (ftalent*1.5)) + sinLev_Attack_Rating);
// sinInvenTory.cpp:5947
```

`sinAttack_Rating` accumulates item bonuses during the item scan loop.

### Attack Damage

Damage branches on `sinDamageFunction[0]` (melee, from `JOB_DATA_CODE.DamageFunction[0]`), `sinDamageFunction[1]` (ranged), and `sinDamageFunction[2]` (magic), and on the equipped weapon's `WeaponClass`. The **live active code** (not the commented-out older blocks) is at `sinInvenTory.cpp:6030–6092`. All branch constants are from the actual source:

**Bare-hand (no weapon) fallback** (`sinInvenTory.cpp:6031–6037`):
```cpp
if (sinDamageFunction[0] == 1 && !sInven[0].ItemIndex) {
    Attack_Damage[0] = 1 + ((Strength+130)/130) + ((Talent+Dexterity)/40) + sinLev_Damage[0];
    Attack_Damage[1] = 2 + ((Strength+130)/130) + ((Talent+Dexterity)/35) + sinLev_Damage[1];
}
if ((sinDamageFunction[0] == 2 || 3 || 4) && !sInven[0].ItemIndex) {
    Attack_Damage[0] = 1 + ((Strength+200)/200) + ((Talent+Dexterity)/50) + sinLev_Damage[0];
    Attack_Damage[1] = 2 + ((Strength+200)/200) + ((Talent+Dexterity)/45) + sinLev_Damage[1];
}
```

**Melee weapon (WeaponClass 1 or 3), DamageFunction[0] branches** (`sinInvenTory.cpp:6040–6060`):

| DmgFunc[0] | Used By | Strength Divisor | Secondary Divisor |
|------------|---------|-----------------|-------------------|
| 1 | Fighter, Pikeman | 130 | `(Talent+Dexterity)/40` |
| 2 | Mechanician, Knight, Atalanta | 150 | `(Talent+Dexterity)/45` |
| 3 | Archer, Priestess, Magician | 190 | `(Talent+Dexterity)/50` |

Min formula: `1 + (weapon_min * (Strength + divisor) / divisor) + secondary + sinLev_Damage[0] + sinSkillDamage[0] + sinCharItemDamage + ((weapon_min + weapon_max)/16)`
Max formula: `3 + (weapon_max * (Strength + divisor) / divisor) + secondary + sinLev_Damage[1] + sinSkillDamage[1] + sinCharItemDamage`

**Ranged weapon (WeaponClass 2), DamageFunction[1] branches** (`sinInvenTory.cpp:6062–6074`):

| DmgFunc[1] | Used By | Dexterity Divisor | Secondary Divisor |
|------------|---------|-----------------|-------------------|
| 1 | Archer, Atalanta | 130 | `(Talent+Strength)/40` |
| 2 | Mechanician, Fighter, Pikeman, Knight | 190 | `(Talent+Strength)/50` |

**Staff/magic weapon (WeaponClass 3), DamageFunction[2] branches** (`sinInvenTory.cpp:6077–6090`):

| DmgFunc[2] | Used By | Spirit Divisor | Secondary Divisor |
|------------|---------|----------------|-------------------|
| 1 | Priestess | 150 | `Talent/30` |
| 2 | Magician | 170 | `Talent/30` |

After all weapon-type branches, `Attack_Damage[0] += 1; Attack_Damage[1] += 1` is always applied (`sinInvenTory.cpp:6091–6092`).

### Defence

```cpp
sinChar->Defence = (int)((fDexterity/2) + (ftalent/4) + fLevel*1.4 + sinDefense) + sinAdd_Defence;
// sinInvenTory.cpp:6121
```

### Absorption

```cpp
CountAbsorbItem /= 2;
if (CountAbsorbItem > 2) CountAbsorbItem = 2;
sinChar->Absorption = (int)((fDefense/100 + (fLevel/10) + sinAbsorption + sinAdd_fAbsorb)
                    + ((fstrength + ftalent) / 40)) + 1 + CountAbsorbItem;
// sinInvenTory.cpp:6125–6127
```

### Move Speed

```cpp
sinChar->Move_Speed = (int)((((ftalent + fhealth + fLevel + 60) / 150)
                   - (fNowWeight / fMaxWeight)) + sinMoveSpeed) + sinAdd_fSpeed;
sinChar->Move_Speed += 1;
// sinInvenTory.cpp:6186–6187
```

### Sight

```cpp
sinChar->Sight = sinSight + 180;
// sinInvenTory.cpp:6132
// sinSight accumulates item bonuses; 180 is hardcoded base
// The Sight values in JobDataBase (65/70/75/80/190/200) feed into sinSight via the item scan
```

### Max Weight

```cpp
sinChar->Weight[1] = (short)(((fstrength*2) + (fhealth*1.5) + fLevel*3) + 60);
// sinInvenTory.cpp:6145
```

Gravity Scroll overrides this (`sinInvenTory.cpp:6159–6163`):
```cpp
if (sinChar->GravityScroolCheck[0] > 0)
    sinChar->Weight[1] = base_formula + (sinChar->GravityScroolCheck[0]) * 50;
```

PremiumItem "MightofAwell" also adds a configurable weight bonus before the Gravity Scroll override (`sinInvenTory.cpp:6139–6146`), but the Gravity Scroll block at 6153–6163 re-executes the formula and overwrites it unconditionally.

### Maximum HP (`Life[1]`)

Branched on `sinChar->LifeFunction` (`sinInvenTory.cpp:6196–6218`):

| LifeFunction | Formula (before bonuses) | Classes |
|-------------|---------|---------|
| 1 | `fLevel*2.1 + (fhealth*2.4 + fstrength*0.8) - 10` | Fighter, Pikeman |
| 2 | `fLevel*2.1 + (fhealth*2.2 + fstrength*0.6) - 5` | Mechanician, Knight, Atalanta |
| 3 | `fLevel*1.8 + (fhealth*2.1 + fstrength*0.3)` | Archer |
| 4 | `fLevel*1.5 + fhealth*2.1` | Priestess |
| 5 | `fLevel*1.5 + fhealth*1.9` | Magician |

All cases: `Life[1] += (short)(sinLev_Life + sinfIncreLife)` after the base formula.

Additional HP bonuses applied after the formula:
- T3+ bonus: if `ChangeJob >= 2` AND `Level >= 40` AND NOT `sinQuest_ChangeJob3.CODE` AND NOT inventory contains `ITEM_KIND_QUEST_WEAPON`: `Life[1] += 15` (`sinInvenTory.cpp:6244–6247`).
- Level-90 quest: if `(sinQuest_levelLog & QUESTBIT_LEVEL_90) == QUESTBIT_LEVEL_90` AND `Level >= 90`: `Life[1] += 40` (`sinInvenTory.cpp:6250–6255`). Note: `QUESTBIT_LEVEL_90 = 32`.

### Maximum MP (`Mana[1]`)

Branched on `sinChar->ManaFunction` (`sinInvenTory.cpp:6275–6289`):

| ManaFunction | Formula | Classes |
|-------------|---------|---------|
| 1 | `fLevel*1.5 + fSpirit*3.8 + sinfIncreMana` | Priestess, Magician |
| 2 | `Level*0.9 + Spirit*2.7 + sinLev_Mana + sinfIncreMana` | Mechanician, Knight, Atalanta |
| 3 | `Level*0.6 + Spirit*2.2 + sinLev_Mana + sinfIncreMana` | Fighter, Pikeman, Archer |

Mental Mastery passive skill adds a percentage bonus (`sinInvenTory.cpp:6357`):
```cpp
sinChar->Mana[1] += (short)((SKILL_MENTAL_MASTERY.Mana[point-1]) * (Mana[1] / 100.0f));
```

### Maximum SP (`Stamina[1]`)

Universal formula regardless of `StaminaFunction` (`sinInvenTory.cpp:6310`):

```cpp
sinChar->Stamina[1] = (short)((fhealth*1.4) + (fstrength + ftalent)/2 + (fLevel*2.3) + 80 + fSpirit);
sinChar->Stamina[1] += (short)sinfIncreStamina;
```

Physical Training passive adds a percentage bonus:
```cpp
sinChar->Stamina[1] += (short)((SKILL_PHYSICAL_TRANING.Stamina[point-1]) * (Stamina[1] / 100.0f));
```

`StaminaFunction` is set from `JobDataBase` (values 1, 2, or 3) into `smCHAR_INFO::StaminaFunction` by `SearchJobAndSetting()`, but there is no `switch(StaminaFunction)` in the live `SetItemToChar()` code — all classes use the single formula above.

### Regeneration

```cpp
sinChar->Life_Regen    = sinfRegenLife    + sinPer_Life_Regen;
sinChar->Mana_Regen    = sinfRegenMana    + sinPer_Mana_Regen;
sinChar->Stamina_Regen = sinfRegenStamina + sinPer_Stamina_Regen;
// sinInvenTory.cpp:6332–6334
```

`sinfRegen*` accumulates item regen bonuses; `sinPer_*_Regen` accumulates skill regen bonuses (e.g., Meditation adds to `sinChar->Mana_Regen` directly at `sinInvenTory.cpp:6354`).

### Critical Hit Cap

```cpp
sinChar->Critical_Hit = sinCritical + sinAdd_Critical_Hit;
if (sinChar->Critical_Hit > 50) sinChar->Critical_Hit = 50;
// sinInvenTory.cpp:6111–6114
```

This cap is applied **client-side in `SetItemToChar()`**. The server does **not** re-enforce the same absolute 50% cap. Instead, on player login/reconnect, `OnSever.cpp:21447` sets `sLimitCritical[0] = (Critical_Hit * 120) / 100` (120% of the client-sent value, with a minimum floor of 3). Incoming attack packets are then validated in `src/server/Svr_Damge.cpp:4340`: if `TransAttackData->Critical[0] > sLimitCritical[0]`, the packet is flagged as a hack attempt (blacklist code 8510) and the critical value is clamped to `sLimitCritical[0]` before forwarding. There is no independent absolute-50 ceiling in the server combat path.

---

## Anti-Tamper Integrity System

### `ReformCharForm` / `CheckCharForm`

Every time stats change, `ReformCharForm()` (`src/game/world/playsub.cpp:1429`) computes a rolling hash of all critical stat fields and stores it in `smCHAR_INFO::RefomCode`:

```cpp
// src/game/world/playsub.cpp:1429–1440
int ReformCharForm( smCHAR_INFO *lpCharInfo ) {
    DWORD dwCode = GetRefromCharState( lpCharInfo, 10 );
    lpCharInfo->RefomCode = dwCode;
    ItemFormKey++;
    return TRUE;
}
```

`GetRefromCharState()` (`src/game/world/playsub.cpp:1161`) hashes (via `ReformStateCode`):
1. `szModelName2` — reads **64 bytes** starting at field offset (field is `[60]`, so 4 extra bytes from adjacent `ModelNameCode2` are included — latent bug).
2. `Level`, `Strength`, `Spirit`, `Talent`, `Dexterity`, `Health` (Level is included twice: lines 4079 and 4085).
3. All derived stats: `Accuracy`, `Attack_Rating`, `Attack_Damage[2]`, `Attack_Speed`, `Shooting_Range`, `Critical_Hit`, `Defence`, `Chance_Block`, `Absorption`, `Move_Speed`, `Sight`, `Weight[2]`.
4. `Resistance[8]`, `Attack_Resistance[8]`.
5. `Life[2]`, `Mana[2]`, `Stamina[2]`.
6. `Exp`, `Next_Exp`, `Money`, `StatePoint`.
7. `Exp_High` (only if `#ifdef _MODE_EXP64`).

`CheckCharForm(smCHAR_INFO *)` (`src/game/world/playsub.cpp:1443`) recomputes the hash and compares it to `RefomCode`; it only returns `TRUE`/`FALSE`.

No-argument wrappers `ReformCharForm()` and `CheckCharForm()` (`src/game/world/playsub.cpp:1536, 1548`) operate on `lpCurPlayer->smCharInfo`. The no-argument `CheckCharForm()` is the one that acts on a mismatch: it writes the mismatch diagnostic below, calls `SendSetHackUser(81)` (which reports `smTRANSCODE_SET_BLACKLIST` with `WParam = 81` to the data server and itself sets `DisconnectServerCode = 4`), then sets `DisconnectServerCode = 4` and `DisconnectFlag = GetCurrentTime()` so the client disconnects (the "DC4" disconnect).

Hash fields are hashed as stored: `Exp` and `Exp_High` are XOR-encoded with `CodeXorExp` / `CodeXorExp_High` on the local player, so any write to the stored words that is not followed by `ReformCharForm()` breaks the hash. The EXP trap at the end of `rsTRANS_SERVER::RecvMessage()` uses exactly this: when the decoded EXP gain of a packet exceeds the awarded `TRANS_ADD_EXP::Exp`, it restores the pre-packet `smCHAR_INFO`, saves, and increments `Exp` without re-forming, so the next `CheckCharForm()` fails (see [experience-and-progression.md](experience-and-progression.md#post-dispatch-exp-trap-end-of-recvmessage)).

#### CharForm mismatch diagnostic

The no-argument `ReformCharForm()` snapshots the local player's whole `smCHAR_INFO` after re-forming (file-static `CharFormSnapshot`, with `dwPlayTime` of the snapshot) and re-arms the diagnostic. When the no-argument `CheckCharForm()` fails, `LogCharFormMismatch()` writes, once per snapshot, `LOG_ERROR` lines through `Log::getInstance()->output()`. That sink appends `[ERROR] ...` lines to `DemoViewer.log` next to the executable (opened once in append mode); `error.log` is not used because `Utils_DeleteLogFiles()` removes it at startup.

- Header: `CharForm mismatch: <ms> ms after last ReformCharForm, RefomCode <current %08X> (snapshot <snapshot %08X>)`. If no no-argument `ReformCharForm()` has run yet, it writes `CharForm mismatch: no snapshot (RefomCode %08X)` instead and stops.
- `CharForm mismatch: szModelName2 '<before>' -> '<after>'` when the 64 hashed bytes differ (printed up to 60 characters).
- One `CharForm mismatch: <field> <before> -> <after>` line (values as `%lld`) for every hashed numeric field that differs from the snapshot: `Level`, `Strength`, `Spirit`, `Talent`, `Dexterity`, `Health`, `Accuracy`, `Attack_Rating`, `Attack_Damage[0..1]`, `Attack_Speed`, `Shooting_Range`, `Critical_Hit`, `Defence`, `Chance_Block`, `Absorption`, `Move_Speed`, `Sight`, `Weight[0..1]`, `Resistance[0..7]`, `Attack_Resistance[0..7]`, `Life[0..1]`, `Mana[0..1]`, `Stamina[0..1]`, `Exp`, `Next_Exp`, `Money`, `StatePoint`, and `Exp_High` (`_MODE_EXP64`). `Life[0]`, `Exp` and `Exp_High` are printed as stored, i.e. XOR-encoded, not as gameplay values.

The snapshot is taken only by the no-argument wrapper, so a mismatch caused by a direct `ReformCharForm(&lpCurPlayer->smCharInfo)` call elsewhere is reported relative to the last wrapper call. The diagnostic changes no state; the report and disconnect are unchanged.

### Level table integrity

`ExpLevelTable[]` is a `constexpr std::uint64_t` array in `src/game/actors/progression/Experience.cpp:128`, built from `LevelTable.h` plus the `Priston::Experience::Maximum` sentinel. Its integrity is checked at compile time only: `static_assert`s require `CHAR_LEVEL_MAX + 1` entries, `ExpLevelTable[0] == 0` and strictly increasing thresholds. There is no runtime `LevelTableSum` / `CheckLevelTable()` check.

---

## Skill Points

Distinct from stat points. Accumulated in `sinSkill.SkillPoint` (primary, for skills 1–12) and `sinSkill.SkillPoint4` (elite, for the tier 4 and 5 skills 13–20, available from level 60).

Server-side formulas in `RestoreSkill()` (`src/persistence/characters/record.cpp:692–723`):
```
SkillPoint  = ((Level - 8) / 2) - sum(UseSkill[1..12].Point)   // for Level >= 10
SkillPoint4 = ((Level - 58) / 2) + elite quest points - sum(UseSkill[13..20].Point)   // for Level >= 60
```

Client increments in `CheckLevel()` (`sinCharStatus.cpp:1103–1108`):
```cpp
if ((Level % 2) == 0 && Level >= 10)  sinSkill.SkillPoint++;
if ((Level % 2) == 0 && Level >= 60)  sinSkill.SkillPoint4++;
```

Additional points from level quests via `GetSkillPoint_LevelQuest()` (see table above).

Max skill investment per skill: 10 points (validated by `CheckSkillPoint()`, `record.cpp:747`).

---

## Data Flow and Lifecycle

```
Character Creation
  └── HoLogin.cpp: TempNewCharacterInit / MorNewCharacterInit
        ├── Sets JOB_CODE, Strength, Spirit, Talent, Dexterity, Health
        └── StatePoint = 0; total stat pool = 99

Character Load (server)
  └── record.cpp: ReformCharStatePoint()
        └── Validates/corrects stat pool vs. (99 + (Level-1)*5 + GetStatePoint_LevelQuest())

Per-frame (client sinCharStatus::Main)
  └── CheckLevel()
        ├── Detects Level > OldLevel
        ├── SetItemToChar() → full stat recompute
        ├── CheckCharForm() → verify integrity
        ├── +SkillPoint/SkillPoint4 per 2 levels (≥10/≥60)
        ├── Quest per-level StatePoint bonuses (LEVEL_80_2, LEVEL_90_2)
        ├── +5 StatePoints per level (flat)
        ├── ReformCharForm() → re-seal
        └── Restore HP/MP/SP to max

Stat Spend (client)
  └── cCHARSTATUS::LButtonDown()
        ├── CheckCharForm() [verify before]
        ├── Stat++ / StatePoint--
        ├── ReformCharForm() [re-seal after]
        └── cInvenTory.SetItemToChar() [recompute derived]

EXP gain (client AddExp(std::int64_t))
  └── CodeXorCharInfo_Exp() → decode
      ├── Saturating add / floored subtract (ceiling ExpLevelTable[CHAR_LEVEL_MAX]-1)
      ├── ChangeJob < 3 guard vs ExpLevelTable[99]
      ├── SetExp64() + CodeXorCharInfo_Exp() → re-encode
      ├── ReformCharForm()  (also refreshes the CharForm diagnostic snapshot)
      └── If exp64 >= ExpLevelTable[Level] && Level < CHAR_LEVEL_MAX:
              Level++ (repeated for multi-level gains)
              SendPlayUpdateInfo() + SaveGameData()
              → client detects Level change via CheckLevel() next frame

SetItemToChar() pipeline
  └── CheckCharForm() [entry check]
      Item scan loop → accumulate sinAttack_Rating, sinDefense, sinAbsorption, etc.
      SearchJobAndSetting() results already in smCHAR_INFO.LifeFunction etc.
      Compute: Attack_Rating, Attack_Damage (branched), Critical_Hit (cap 50)
               Defence, Absorption, Shooting_Range, Sight, Chance_Block
               Weight[1] (max), Move_Speed
               Life[1] (branched on LifeFunction), +T3 bonus, +L90 quest bonus
               Mana[1] (branched on ManaFunction), +Mental Mastery
               Stamina[1] (universal formula), +Physical Training
               Life/Mana/Stamina Regen
               Attack_Speed
      Skill loop → PHYSICAL_TRAINING, MENTAL_MASTERY, BOOST_HEALTH, etc.
```

---

## Non-Obvious Conventions and Gotchas

1. **`JOB_CODE` is the class number, not a bit.** `smCHAR_INFO::JOB_CODE` holds 1–11 (1=Fighter, 2=Mechanician, …) for every tier; the tier lives in `ChangeJob`. Bit tests use `JobBitMask`/`JobBitCode`, one bit per class.

2. **Job numbers do not follow race.** Assassin (9) and Martial Artist (11) are Tempskron, Shaman (10) is Morion; a range test such as `JOB_CODE < 5` misplaces them. Use `IsMorionJob()`.

3. **`StatePoint` is repurposed for monsters.** On the server, `StatePoint` is used to store a monster's `ClassCode` in combat categorisation (`Server/OnSever.cpp:3966, 7167, 7297, 8554`). Do not interpret `StatePoint` as stat points on a monster entity.

4. **EXP is always XOR-encoded in `smCHAR_INFO`.** Never read `smCharInfo.Exp` directly; always use `GetXorExp64()` or `SetExp64()`. The XOR keys change per session.

5. **StaminaFunction is dead code.** `StaminaFunction` is set from `JobDataBase` but no `switch(StaminaFunction)` exists in `SetItemToChar()`. All classes share the universal SP formula at `sinInvenTory.cpp:6310`.

6. **`szModelName2` hash reads 4 extra bytes.** The struct field is `szModelName2[60]` but `GetRefromCharState()` at `playsub.cpp:4077` passes size 64, reading into the adjacent `ModelNameCode2` DWORD. Any corruption of `ModelNameCode2` will cause `CheckCharForm` to fail and disconnect the client.

7. **T3+ HP bonus condition is inverted.** The +15 HP bonus at `sinInvenTory.cpp:6244` is given when the character has NOT completed the T3 job-change quest (`!sinQuest_ChangeJob3.CODE`) and has NOT equipped the quest weapon. This is counterintuitive — it compensates players who haven't yet done the job quest.

8. **QUESTBIT_LEVEL_85 and QUESTBIT_LEVEL_90 have no stat-point effect** but do control the +40 HP bonus. They are defined (`sinQuest.h:75–76`) and appear in `sinInvenTory.cpp` HP code but are absent from `GetStatePoint_LevelQuest()`.

9. **QUESTBIT_LEVEL_55 stat-point block is empty.** The `if (dwLevelQuestLog & QUESTBIT_LEVEL_55 && Level >= 55)` block in `GetStatePoint_LevelQuest()` (`record.cpp:626–628`) has no body. However, `QUESTBIT_LEVEL_55` does grant +1 SkillPoint via `GetSkillPoint_LevelQuest()`.

10. **Gravity Scroll weight overwrites PremiumItem weight.** `SetItemToChar()` sets max weight from PremiumItem at line 6141, then immediately recalculates max weight again for Gravity Scroll at line 6153–6163 using the plain formula, discarding the PremiumItem bonus. Both code blocks also duplicate the `fMaxWeight = sinChar->Weight[1]` assignment.

11. **Tables indexed by class have `MAX_JOBNUM` rows.** `szArmorNumFile`/`szArmorNumFile_Comic` (through `ArmorJobNum`), `BitMaskJobNames` and the face tables behind `GetJobFaceTable()` cover the eleven classes; a new class needs a row in each.

12. **`ExpLevelTable[99]` is a hard-coded third-job gate.** `AddExp()` (`src/game/actors/progression/Experience.cpp`) discards a gain that would take experience above `ExpLevelTable[99]` (the level-100 threshold) while `ChangeJob < 3`. The index is fixed and does not follow `CHAR_LEVEL_MAX`.

---

## Connections to Other Domains

- **[gameplay/character-system.md](character-system.md)**: The `smCHAR` class that wraps `smCHAR_INFO`; motion state machine; how stats affect physics (weight affects move speed via `fNowWeight/fMaxWeight` ratio in the Move_Speed formula).
- **[gameplay/skills.md](skills.md)**: Skill points are a parallel currency to stat points; many skills in `SetItemToChar()` inject bonuses (`sinSkillDamage`, `sinAdd_Critical_Hit`, `SKILL_MENTAL_MASTERY.Mana`, `SKILL_PHYSICAL_TRANING.Stamina`, `SKILL_BOOST_HEALTH.Life`, etc.) before final stat values are sealed. Continuous skills (e.g., `SKILL_DRASTIC_SPIRIT`, `SKILL_HOLY_BODY`) modify Defence and Absorption directly.
- **[gameplay/quests-and-npc.md](quests-and-npc.md)**: `QUESTBIT_LEVEL_*` constants in `sinQuest.h` are set by quest completion and control both stat bonuses (via `GetStatePoint_LevelQuest()`) and the +40 HP bonus.
- **Combat/Damage** (no doc yet): `Attack_Damage[2]`, `Critical_Hit`, `Defence`, and `Absorption` from `smCHAR_INFO` are consumed by the damage resolution code in `src/game/combat/Damage.cpp` and `Server/OnSever.cpp`.
- **Inventory/Items** (`src/game/items/sinInvenTory.cpp`): Item stat bonuses feed into local accumulator variables (`sinAttack_Rating`, `sinAttack_Damage[]`, `sinDefense`, `sinAbsorption`, etc.) that are summed during the item scan loop in `SetItemToChar()` starting around line 5260.
