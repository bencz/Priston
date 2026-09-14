# Experience, Leveling & Progression

## Purpose

This document is the authoritative deep-reference for every mechanic governing character growth in Priston Tale Classic: the EXP table and curve, EXP gain from monster kills (solo and party), level-up effects (stat points, skill points, HP/MP/SP restore), death penalties (EXP loss and gold loss), and the four-tier job advancement system. It integrates findings from the server game-loop, client packet handler, record system, and quest system.

**Architecture note**: EXP accumulation and level-up detection are **client-side** (executed in `AddExp()` in `src/shared/playsub.cpp`), but the EXP grant is **server-authoritative** — the server computes, signs, and sends the amount via `smTRANSCODE_ADDEXP`. The anti-cheat checks on both sides prevent the client from fabricating EXP. The final level is mirrored back to the server via `smTRANSCODE_UPDATE_CINFO`.

Cross-links: [gameplay/players-classes-stats.md](players-classes-stats.md), [gameplay/combat-damage.md](combat-damage.md), [gameplay/skills.md](skills.md), [gameplay/party-and-pvp.md](party-and-pvp.md), [gameplay/monsters-ai.md](monsters-ai.md), [gameplay/quests-and-npc.md](quests-and-npc.md).

---

## Key Files

| Path | Role |
|------|------|
| `src/shared/LevelTable.h` | Raw EXP values for levels 1–120. Included verbatim into `playsub.cpp:1674` as `INT64 ExpLevelTable[]`. |
| `src/shared/playsub.h` | `CHAR_LEVEL_MAX` locale-conditional define (line 4–36). |
| `src/shared/playsub.cpp` | `ExpLevelTable[]` init (line 1674), `CodeXorCharInfo_Exp()` (line 1685), `CheckLevelTable()` (line 1700), `CheckLevelExp()` (line 1715), `GetLevelFromExp()` (line 1733), `GetExp64()` (line 1747), `GetXorExp64()` (line 1762), `SetExp64()` (line 1774), `AddExp()` (line 1786), `CheckFieldContExp()` (line 1845), `GetNextExp()` (line 1878), `DeadPlayerExp()` (line 1884), `ContGameExp()` (line 1941), `GetDeathPenalty()` (line 1604), `ReformCharForm()` (line 4347), `CheckCharForm()` (line 4357). |
| `src/shared/netplay.cpp` | `smTRANSCODE_ADDEXP` / `smTRANSCODE_ADDEXP_PARTY` packet handler (line 2574), `SendPlayUpdateInfo()` (line 8099). |
| `src/server/OnSever.cpp` | `srGetTotalExp()` — level-difference EXP scaling (line 8303), monster kill EXP dispatch (line 9085–9154), event EXP multiplier (line 9013–9058), `rsGetExp_GameTime()` (line 35423), `smTRANSCODE_UPDATE_CINFO` handler (line 24436), `rsRecordFixExp()` (line 11841), login-time level check (line 22491–22517). |
| `src/server/PartySever.cpp` | `PartyExpTable[8][2]` (line 450), `rsPLAYINFO::GetPartyExp()` (line 462). |
| `src/shared/record.cpp` | `ReformCharStatePoint()` (line 789), `GetStatePoint_LevelQuest()` (line 619), `GetSkillPoint_LevelQuest()` (line 598), `CheckSkillPoint()` (line 735), `RestoreSkill()` (line 649). |
| `src/client/sinbaram/sinCharStatus.cpp` | `cCHARSTATUS::CheckLevel()` — client-side level-up UI handler (line 1095). |
| `src/client/sinbaram/sinQuest.h` | `QUESTBIT_LEVEL_*` bitmask constants (line 71–78), `SIN_QUEST_CODE_CHANGEJOB*` constants (line 85–89). |
| `src/client/sinbaram/sinQuest.cpp` | `sinCheckChageJob()` — client-side button show logic for job change (line 229). |
| `src/shared/smPacket.h` | `smCHAR_INFO` fields `Exp`, `Next_Exp`, `Exp_High`, `Level`, `ChangeJob`, `StatePoint` (lines 704–732). Packet codes `smTRANSCODE_ADDEXP = 0x48470031`, `smTRANSCODE_ADDEXP_PARTY = 0x48470029` (lines 62–63). |

---

## EXP Table and Curve

### Structure

The EXP table is stored in `src/shared/LevelTable.h` as a plain C array of integers, one entry per level. It is `#include`-d directly into `src/shared/playsub.cpp:1675` as the initialiser for:

```cpp
// playsub.cpp:1674
INT64 ExpLevelTable[] = {
#include "LevelTable.h"
    -1 };
```

The sentinel value `-1` terminates the array. The array is **0-indexed**: `ExpLevelTable[0]` = 0 is the EXP floor for level 1, `ExpLevelTable[1]` = 1000 is the floor for level 2, and so on. A character is "at level N" when their EXP satisfies `ExpLevelTable[N-1] <= exp < ExpLevelTable[N]`.

A checksum guards against table tampering:

```cpp
// playsub.cpp:1681
INT64 LevelTableSum = 1025409293731028;
```

Computed by `CheckLevelTable()` (line 1700): `ChkSum += ExpLevelTable[cnt] * (cnt+1)`. If this mismatches, `AddExp()` aborts the level-up silently (`playsub.cpp:1827`).

### Full EXP Table (all levels)

Values are the **minimum cumulative EXP** to have reached that level. The "EXP needed for level N" (to advance from N to N+1) is `ExpLevelTable[N] - ExpLevelTable[N-1]`.

| Level | Cumulative EXP floor | Level | Cumulative EXP floor |
|-------|---------------------|-------|---------------------|
| 1 | 0 | 61 | 246,630,189 |
| 2 | 1,000 | 62 | 274,252,770 |
| 3 | 2,500 | 63 | 304,969,080 |
| 4 | 5,000 | 64 | 339,125,617 |
| 5 | 9,500 | 65 | 377,107,687 |
| 6 | 17,100 | 66 | 419,532,302 |
| 7 | 29,925 | 67 | 466,729,685 |
| 8 | 51,471 | 68 | 519,236,775 |
| 9 | 87,500 | 69 | 577,650,912 |
| 10 | 140,001 | 70 | 642,636,640 |
| 11 | 212,801 | 71 | 715,254,581 |
| 12 | 306,434 | 72 | 796,078,348 |
| 13 | 416,750 | 73 | 886,035,202 |
| 14 | 537,608 | 74 | 986,157,179 |
| 15 | 672,010 | 75 | 1,097,592,941 |
| 16 | 833,293 | 76 | 1,222,169,740 |
| 17 | 1,024,950 | 77 | 1,360,886,005 |
| 18 | 1,250,439 | 78 | 1,515,346,567 |
| 19 | 1,515,533 | 79 | 1,687,338,402 |
| 20 | 1,824,702 | 80 | 1,878,851,311 |
| 21 | 2,182,343 | 81 | 2,104,313,468 |
| 22 | 2,592,624 | 82 | 2,356,831,084 |
| 23 | 3,059,296 | 83 | 2,639,650,815 |
| 24 | 3,591,614 | 84 | 2,956,408,912 |
| 25 | 4,195,005 | 85 | 3,311,177,982 |
| 26 | 4,874,596 | 86 | 3,708,519,340 |
| 27 | 5,635,033 | 87 | 4,153,541,661 |
| 28 | 6,480,288 | 88 | 4,651,966,660 |
| 29 | 7,413,449 | 89 | 5,210,202,659 |
| 30 | 8,443,919 | 90 | 6,252,243,191 |
| 31 | 9,575,404 | 91 | 7,502,691,829 |
| 32 | 10,820,207 | 92 | 9,003,230,195 |
| 33 | 12,194,373 | 93 | 10,803,876,234 |
| 34 | 13,706,475 | 94 | 12,964,651,481 |
| 35 | 15,378,665 | 95 | 15,557,581,778 |
| 36 | 17,224,105 | 96 | 18,669,098,134 |
| 37 | 19,273,774 | 97 | 22,402,917,760 |
| 38 | 21,548,079 | 98 | 26,883,501,313 |
| 39 | 24,069,204 | 99 | 32,260,201,575 |
| 40 | 26,861,232 | 100 | 38,712,241,890 |
| 41 | 29,950,274 | 101 | 46,454,690,268 |
| 42 | 33,364,605 | 102 | 55,745,628,322 |
| 43 | 37,134,805 | 103 | 66,894,753,987 |
| 44 | 41,293,904 | 104 | 80,273,704,784 |
| 45 | 45,836,233 | 105 | 96,328,445,741 |
| 46 | 50,878,219 | 106 | 115,594,134,890 |
| 47 | 56,474,823 | 107 | 138,712,961,868 |
| 48 | 62,687,054 | 108 | 166,455,554,241 |
| 49 | 69,582,630 | 109 | 199,746,665,090 |
| 50 | 77,236,719 | 110 | 239,695,998,108 |
| 51 | 85,809,995 | 111 | 287,635,197,729 |
| 52 | 95,334,904 | 112 | 345,162,237,275 |
| 53 | 105,917,079 | 113 | 414,194,684,730 |
| 54 | 117,673,875 | 114 | 497,033,621,676 |
| 55 | 130,735,675 | 115 | 596,440,346,012 |
| 56 | 145,312,702 | 116 | 715,728,415,214 |
| 57 | 161,515,069 | 117 | 858,874,098,257 |
| 58 | 179,523,999 | 118 | 1,030,648,917,908 |
| 59 | 199,540,925 | 119 | 1,236,778,701,490 |
| 60 | 221,789,738 | 120 | 1,484,134,441,788 |

The growth is roughly exponential from levels 1–80 and accelerates further post-80. `LevelTable.h` entries 81–120 have a two-line gap in the raw file (lines 81–82 are blank) before the comment-annotated block resumes at line 83 (`src/shared/LevelTable.h:83`); this is cosmetic only.

### Maximum Level (`CHAR_LEVEL_MAX`)

Defined at `src/shared/playsub.h:4–36` as a locale-conditional preprocessor constant:

| Locale define | `CHAR_LEVEL_MAX` |
|--------------|-----------------|
| `_LANGUAGE_VEITNAM` | 120 |
| `_LANGUAGE_BRAZIL` | 120 |
| `_LANGUAGE_ARGENTINA` | 110 |
| `_LANGUAGE_THAI` | 110 |
| `_LANGUAGE_CHINESE` | 120 |
| `_LANGUAGE_JAPANESE` | 120 |
| `_LANGUAGE_PHILIPIN` | 120 |
| `_LANGUAGE_ENGLISH` | 120 |
| (default / Korean) | **100** |

The 64-bit EXP storage (`_MODE_EXP64` compile flag) is needed for levels above 80 because the level-80 cumulative EXP (1,878,851,311) exceeds the 32-bit signed integer limit of 2,147,483,647 around level 82. The default Korean build caps at 100, keeping EXP well within range.

### 64-bit EXP Storage

`smCHAR_INFO` stores EXP split across two 32-bit fields (`src/shared/smPacket.h:704–731`):

| Field | Type | Meaning |
|-------|------|---------|
| `Exp` | `int` | Low 32 bits of cumulative EXP, XOR-obfuscated in memory with `CodeXorExp` |
| `Exp_High` | `int` | High 32 bits (only used when `_MODE_EXP64` is compiled in). XOR-obfuscated with `CodeXorExp_High` |
| `Next_Exp` | `int` | **Dual-use field**: on player characters, stores the EXP threshold for the next level (low 32 bits). On monsters (server side), stores the `dwObjectSerial` of the player who last hit that monster (see `OnSever.cpp:3508`). |

Helper functions in `src/shared/playsub.cpp`:

- **`GetExp64(smCHAR_INFO *)`** (line 1747): Reads `Exp` and (if `_MODE_EXP64`) `Exp_High`, assembles `INT64`. No XOR reversal.
- **`GetXorExp64(smCHAR_INFO *)`** (line 1762): Same but XORs both fields with `CodeXorExp`/`CodeXorExp_High` first (reads during XOR-obfuscated state).
- **`SetExp64(smCHAR_INFO *, INT64)`** (line 1774): Writes `Exp` (and `Exp_High` if `_MODE_EXP64`).
- **`CodeXorCharInfo_Exp()`** (line 1685): Toggles the XOR obfuscation on `lpCurPlayer->smCharInfo`, and **returns** the plaintext `INT64`. Every call flips the XOR state; must be called in matched pairs.

---

## EXP Gain from Kills

### Server-Side Computation (Authoritative)

When a player kills a monster, the server executes `OnSever.cpp` at approximately line 9000 onward. The sequence is:

1. **Base EXP**: Retrieved from `lpChar->smMonsterInfo.GetExp` (`src/shared/smPacket.h:563`). This is an `int` loaded from the monster's data file.

2. **Bad-player penalty** (`OnSever.cpp:9002–9007`): If `lprsPlayInfo->BadPlayer` is set, EXP is reduced by up to 90%:
   ```
   cnt = min(MonsterKillCounter, 45)
   EXP_loss = (GetExp * cnt) / 50
   GetExp -= EXP_loss
   ```

3. **Server event EXP multiplier** (`OnSever.cpp:9013–9058`, `rsServerConfig.Event_ExpUp`): Tiered multipliers based on server config value:
   - `Event_ExpUp >= 100 && < 200`: EXP × 2 (100% bonus)
   - `Event_ExpUp >= 200 && < 300`: EXP × 3 (200% bonus)
   - `Event_ExpUp >= 300 && < 400`: EXP × 4 (300% bonus)
   - `Event_ExpUp >= 400`: EXP × 5 (400% bonus)

4. **Level-difference scaling** (`srGetTotalExp()`, `OnSever.cpp:8303–8333`): Applied to the base EXP before sending to any player, using `abs(monster_level - player_level)`:
   ```
   |level diff| <= 10 → 100% EXP
   |level diff| <= 20 → 85% EXP
   |level diff| <= 30 → 70% EXP
   |level diff| > 30  → 55% EXP
   ```
   Formula signature: `int srGetTotalExp(int Exp, int Level)` where `Level` is `monsterLevel - playerLevel` (signed).

5. **Party vs solo dispatch** (`OnSever.cpp:9085–9092`): If the player is in a party, `GetPartyExp()` is called. Otherwise, `smTRANSCODE_ADDEXP` is sent solo.

6. **Premium/VIP EXP bonuses** (solo only, `OnSever.cpp:9099–9144`): Stacking percentage bonuses based on `dwPrimeItem_PackageCode`:
   - `PRIME_ITEM_PACKAGE_NONE`: +30%
   - `PRIME_ITEM_PACKAGE_BRONZE`: +10%
   - `PRIME_ITEM_PACKAGE_SILVER`: +20%
   - `PRIME_ITEM_PACKAGE_GOLD`: +30%
   - `PRIME_ITEM_PACKAGE_ULTRA`: +40%
   - `PRIME_ITEM_PACKAGE_NONE_50_EXPUP`: +50%
   - `PRIME_ITEM_PACKAGE_NONE_100_EXPUP`: +100%
   - PC-bang (`Bl_RNo > 0`): +20%
   - Phoenix pet active: +20%
   Applied as: `WParam += (WParam * ExpUp) / 100`

7. **Game-time EXP ratio** (`rsGetExp_GameTime()`, `OnSever.cpp:35423`): Used when `rsServerConfig.ExpGameTimeMode != 0`. Returns percentage multiplier (0–100) based on session duration:
   ```
   dwExpGameTime < 3 hours  → 100% (full EXP)
   dwExpGameTime < 5 hours  → 50%  (half EXP)
   dwExpGameTime >= 5 hours → 0%   (no EXP)
   ```
   Applied as: `WParam = (WParam * ratio) / 100`

8. **Packet signing** (`OnSever.cpp:9147–9153`):
   ```
   SParam = (WParam*3 + LParam*13) * 2002
   EParam = SParam ^ lprsPlayInfo->spEXP_Out
   ```
   `spEXP_Out` is the running total of EXP sent to this player (used as a one-time pad). This makes each packet's signature unique even for equal EXP values.

### The ADDEXP Packet

Packet code `smTRANSCODE_ADDEXP = 0x48470031` (`src/shared/smPacket.h:64`). Party members (non-killer) receive `smTRANSCODE_ADDEXP_PARTY = 0x48470029` (`src/shared/smPacket.h:62`).

Structure (reuses `smTRANS_COMMAND`):
- `WParam`: EXP amount to award
- `LParam`: `dwObjectSerial` of the killed monster
- `SParam`: `(WParam*3 + LParam*13) * 2002` — packet signature
- `EParam`: `SParam ^ spEXP_Out` — rolling XOR with cumulative EXP log

### Client-Side Validation and Application

Handler at `src/shared/netplay.cpp:2574`:

```cpp
case smTRANSCODE_ADDEXP:
case smTRANSCODE_ADDEXP_PARTY:
    lpTransCommand = (smTRANS_COMMAND *)pData->Buff;
    lpChar = FindAutoPlayer( lpTransCommand->LParam );
    if ( lpChar && !lpChar->RecvExp ) {
        if ( lpTransCommand->SParam == ((lpTransCommand->WParam*3 + lpTransCommand->LParam*13)*2002) ) {
            CheckServerExp( pData->smMySock , lpTransCommand );
            AddExp( lpTransCommand->WParam );
            lpChar->RecvExp += lpTransCommand->WParam;
        }
        else {
            SendSetHackUser2( 1800, lpTransCommand->WParam );  // hack detected
        }
    }
```

`lpChar->RecvExp` (`src/shared/character.h:456`) guards against duplicate awards for the same kill. The signature check (`SParam == ...`) verifies the packet was not tampered with en-route.

After passing validation, `AddExp(int Exp)` is called (`src/shared/playsub.cpp:1786`).

---

## `AddExp()` — Client EXP Accumulation and Level-Up

`int AddExp(int Exp)` at `src/shared/playsub.cpp:1786`. This runs **on the client**, not the server.

```
1. CodeXorCharInfo_Exp()  ← un-XOR exp, get current INT64 exp
2. mlevel = CHAR_LEVEL_MAX - 2  (e.g. 98 for Korean build)
3. If exp64 < ExpLevelTable[mlevel]: exp64 += Exp
4. Job-advancement gate: if exp64 > ExpLevelTable[99] && ChangeJob < 3:
       re-XOR and return early (cannot pass level 100 without 3 job advances)
5. SetExp64(...)  ← store new EXP (still XOR-protected)
6. CodeXorCharInfo_Exp()  ← re-XOR
7. ReformCharForm()  ← recalculate anti-tamper hash
8. Check level-up: if ExpLevelTable[Level] >= 0 && exp64 >= ExpLevelTable[Level] && Level < CHAR_LEVEL_MAX:
       a. CheckLevelTable()  ← verify table integrity (LevelTableSum)
       b. Level++
       c. Next_Exp = ExpLevelTable[Level+1]  (low 32 bits of next threshold)
       d. StartEffect(...)  ← EFFECT_LEVELUP1 visual at player position
       e. esPlaySound(7, 400)  ← level-up sound
       f. ReformCharForm()  ← recalculate hash with new Level
       g. SendPlayUpdateInfo()  ← notify server of new level
       h. SaveGameData()  ← trigger save
```

**Key gotcha**: The EXP cap at step 3 uses `mlevel = CHAR_LEVEL_MAX - 2`. For `CHAR_LEVEL_MAX = 100`, `mlevel = 98`, so the cap is `ExpLevelTable[98]` = 26,883,501,313. This means EXP is silently capped 2 levels before max level. The job-advance gate at step 4 (`ChangeJob < 3`) prevents exceeding level 100 EXP regardless. These are separate constraints.

**UNVERIFIED**: Whether the server maintains its own EXP copy independently or fully trusts `smTRANSCODE_UPDATE_CINFO`. The server updates its level copy at `OnSever.cpp:24441` with no integrity verification beyond the session-level checks at login.

---

## EXP Sharing with a Party

### Party EXP Distribution

Function `rsPLAYINFO::GetPartyExp(smCHAR *lpChar, rsPLAYINFO *lpPlayInfo)` at `src/server/PartySever.cpp:462`. Called only if `dwPartyInfo == PARTY_STATE_MASTER` (the local player object's party leader pointer).

**Party EXP percentages** (`src/server/PartySever.cpp:450`):

```cpp
int PartyExpTable[8][2] = {
    { 100,  0  },  // 1 member  → killer 100%, others 0%   → pool total 100%
    {  65, 65  },  // 2 members → killer 65%, 1x 65%        → pool total 130%
    {  50, 50  },  // 3 members → killer 50%, 2x 50%        → pool total 150%
    {  45, 45  },  // 4 members → killer 45%, 3x 45%        → pool total 180%
    {  40, 40  },  // 5 members → killer 40%, 4x 40%        → pool total 200%
    {  37, 37  },  // 6 members → killer 37%, 5x 37%        → pool total 222%
    {  22, 21  },  // 7 members (not used in normal play — PARTY_PLAYER_MAX = 6)
    {  20, 20  }   // 8 members (not used)
};
```

`PARTY_PLAYER_MAX = 6` is defined at `src/shared/smPacket.h:941`, so the last two rows are dead code in normal operation.

**Index**: `PartyExpTable[PartyUserCount - 1][0]` = killer share, `[1]` = all other members' share.

**Algorithm** (`PartySever.cpp:478–557`):

1. `Exp = srGetTotalExp(GetExp, monsterLevel - PartyLevelAverage)` — applies level-diff scaling using the party's average level, not the killer's level.
2. `PartyExp[0] = (Exp * PartyExpTable[N-1][0]) / 100` — killer share
3. `PartyExp[1] = (Exp * PartyExpTable[N-1][1]) / 100` — member share
4. For each party member:
   - Killer receives `PartyExp[0]` via `smTRANSCODE_ADDEXP`
   - Other members receive `PartyExp[1]` via `smTRANSCODE_ADDEXP_PARTY` **only if** distance to killer `< PARTY_GETTING_DIST` (squared distance < `18*64*18*64 = 1,327,104`, i.e. radius ≤ 1152 world units, defined at `src/shared/character.h:34`)
   - If out of range: member receives 0

5. Premium/VIP/PC-bang/Phoenix pet bonuses are applied per-member individually after party split.
6. `rsGetExp_GameTime()` is applied per-member individually.
7. `PartyLevelAverage` is recalculated whenever party membership changes (`PartySever.cpp:279, 352, 439`).

**GOTCHA**: The `Exp` base passed to party split already has event multipliers applied (steps 1–4 in the server kill sequence). Premium bonuses are then applied per-member on top of their party share. So a premium member in a 6-person party receives `37% * base_exp * (1 + premium_bonus%)`.

---

## Level-Up Effects

### What Happens on Level-Up (Client)

`AddExp()` (`playsub.cpp:1824–1839`) performs level increment and triggers effects:

1. `smCharInfo.Level++`
2. `smCharInfo.Next_Exp = (int)ExpLevelTable[Level+1]` (caches threshold low-32 bits)
3. Visual effect spawned: `EFFECT_LEVELUP1` at player position
4. Sound: `esPlaySound(7, 400)`
5. `ReformCharForm()` — recomputes the integrity hash with the new level
6. `SendPlayUpdateInfo()` — sends `smTRANSCODE_UPDATE_CINFO` (WParam=0, LParam=new Level) to server
7. `SaveGameData()` — saves character data

### Stat Points (StatePoint)

The client-side level-up UI handler `cCHARSTATUS::CheckLevel()` (`src/client/sinbaram/sinCharStatus.cpp:1095`) runs when the character screen detects a level change:

```cpp
// sinCharStatus.cpp:1123
sinChar->StatePoint += sinLevelPoint * 5;  // +5 per level gained
```

Conditional bonus points for players who completed certain level quests:
- **QUESTBIT_LEVEL_80_2** (level 80 quest completed) and level ≥ 80: `StatePoint += 2` **per level** gained above 80 (`sinCharStatus.cpp:1120`)
- **QUESTBIT_LEVEL_90_2** (level 90 quest) and level ≥ 90: `StatePoint += 3` **per level** gained above 90 (cumulative with the +2, so +5 per level) (`sinCharStatus.cpp:1116`)

**Total stat points at level L** (no quests):
```
Total = 99 + (L - 1) * 5
```
(via `ReformCharStatePoint()`, `src/shared/record.cpp:802`). At level 1 = 99, at level 50 = 344, at level 100 = 594.

**Allocation**: Each stat point spend costs `StatePoint -= 9` and increases the chosen stat by 9 (`sinCharStatus.cpp:504–505`). The UI button is only enabled when `StatePoint > 9`. This means that 5 unspent pool units per level require 2 levels to accumulate enough (≥9) to spend once on a stat.

**Server-side validation** (`record.cpp:789`): `ReformCharStatePoint()` recomputes `NewState = 99 + (Level-1)*5 + GetStatePoint_LevelQuest(...)`, then sets `StatePoint += NewState - Total` to correct any drift. If `StatePoint < -10`, stats are reset to minimum safe values.

**Quest bonus stat points** (`GetStatePoint_LevelQuest()`, `record.cpp:619`):
- QUESTBIT_LEVEL_30 (level 30 quest): +5 stat points one-time
- QUESTBIT_LEVEL_70 (level 70 quest): +5 stat points one-time
- QUESTBIT_LEVEL_80 (level 80 quest): +5 stat points one-time
- QUESTBIT_LEVEL_80_2: +(Level - 79) * 2 cumulative stat points (2 per level ≥ 80)
- QUESTBIT_LEVEL_90_2: +(Level - 89) * 3 cumulative additional stat points (3 per level ≥ 90)

### Skill Points

`CheckLevel()` (`sinCharStatus.cpp:1103–1108`):

```cpp
if ((Level % 2 == 0) && Level >= 10) sinSkill.SkillPoint++;   // primary skill point
if ((Level % 2 == 0) && Level >= 60) sinSkill.SkillPoint4++;  // secondary skill point
```

Both points are awarded on every even level starting from 10 and 60 respectively.

**Total primary skill points at level L** (L ≥ 10):
```
SkillPoint_total = (L - 8) / 2   (integer division)
```
(`record.cpp:693, 760`). At level 10 = 1, at level 50 = 21, at level 100 = 46.

**Total secondary skill points at level L** (L ≥ 60):
```
SkillPoint4_total = (L - 58) / 2  (integer division)
```
(`record.cpp:711, 773`). At level 60 = 1, at level 80 = 11, at level 100 = 21.

**Quest bonus skill points** (`GetSkillPoint_LevelQuest()`, `record.cpp:598`):
- QUESTBIT_LEVEL_55 (level 55 quest completed): +1 primary skill point
- QUESTBIT_LEVEL_70 (level 70 quest completed): +1 primary skill point
- QUESTBIT_LEVEL_80 (level 80 quest completed): +2 primary skill points

Anti-cheat: `CheckSkillPoint()` (`record.cpp:735`) validates that spent skill points never exceed the formula total; if violated, skills are reset to 0.

### HP / MP / SP Restore on Level-Up

`CheckLevel()` (`sinCharStatus.cpp:1127–1129`) restores current pools to their new maximums:

```cpp
sinSetLife(sinChar->Life[1]);     // restore HP to max
sinSetMana(sinChar->Mana[1]);     // restore MP to max
sinSetStamina(sinChar->Stamina[1]); // restore SP to max
```

The maximum values (`Life[1]`, `Mana[1]`, `Stamina[1]`) are derived from primary stats via `SetItemToChar()` which is called first (`sinCharStatus.cpp:1100`). This means the new max HP/MP/SP (accounting for the new level's bonus stats if any were spent) is computed before the restore. UNVERIFIED: whether `smCharInfo.Level` alone drives HP/MP/SP formulas or whether it is purely stats-based (`LifeFunction`, `ManaFunction`, `StaminaFunction` from job data). Per `players-classes-stats.md`, these are per-class functions from `JobDataBase[]`.

---

## Death Penalty (EXP and Gold Loss)

### EXP Loss on Death

`DeadPlayerExp(smCHAR *lpChar)` at `src/shared/playsub.cpp:1884`. Runs **on the client**.

**Conditions**: Only applied when `Level >= 11` (`playsub.cpp:1897`). Below level 11, no EXP is lost.

**Formula**:
```
Penalty = GetDeathPenalty()           // divisor (see table below)
EXP_loss = (ExpLevelTable[Level] - ExpLevelTable[Level-1]) / Penalty
```
EXP is reduced by `EXP_loss`. A floor is enforced: EXP cannot drop below `ExpLevelTable[Level-1]` (i.e., you cannot de-level by dying — you stay at the current level's minimum).

`GetDeathPenalty()` (`src/shared/playsub.cpp:1604`) returns different divisors depending on conditions:

| Condition | Penalty divisor | Effective EXP loss |
|-----------|----------------|-------------------|
| Resurrection Potion (`sinBI1|sin04`) in inventory | 0 (no loss, potion consumed) | 0% |
| Castle battle zone (`FIELD_STATE_CASTLE` + `rsCASTLE_FIELD`) | 0 (no loss) | 0% |
| VIP PC-bang user (`BIMASK_VIP_USER`) | 100 | 1.0% |
| Ring item in slot 4 or 5 with aging ≥ 8 (`ITEM_KIND_AGING`) | 100 | 1.0% |
| Ring aging ≥ 6 | 50 | 2.0% |
| Level ≥ 85 + QUESTBIT_LEVEL_85 quest done + `_DEATH_PANALTY` flag | 200 | 0.5% |
| Level ≥ 85 + QUESTBIT_LEVEL_85 quest done (no flag) | 50 | 2.0% |
| `_DEATH_PANALTY` event active (no above conditions) | 110 | ~0.9% |
| Default (no special conditions) | **33** | **~3.03%** |

Note: `_LANGUAGE_THAI_RING` region uses tiered ring aging values (1–8) mapping to penalty 100–1000 (0.1%–1.0%).

### Gold Loss on Death

Also in `DeadPlayerExp()` (`playsub.cpp:1919–1930`):
```
Gold_loss = smCharInfo.Money / Penalty
smCharInfo.Money -= Gold_loss
```
Uses the same `Penalty` divisor as EXP loss. Gold cannot go below 0.

### EXP Loss from Field Exit (ContGameExp)

`ContGameExp(smCHAR *lpChar)` at `src/shared/playsub.cpp:1941`. Called when a character exits a dangerous field without meeting the level requirement. Only applies at `Level >= 11`.

```
EXP_loss = (ExpLevelTable[Level] - ExpLevelTable[Level-1]) / 100   // exactly 1%
Gold_loss = smCharInfo.Money / 100                                   // exactly 1%
```

EXP floor: cannot drop below `ExpLevelTable[Level-1]`.

**Gate check**: `CheckFieldContExp()` (`playsub.cpp:1845`) determines eligibility — the player must have at least 1% above the current level floor in EXP before the penalty applies. Level ≤ 10: only exempt if in a forest field (`FIELD_STATE_FOREST`).

---

## Four-Tier Job Advancement

### Overview

Job advancement is tracked in `smCHAR_INFO::ChangeJob` (`src/shared/smPacket.h:725`). Values:
- `0` = Tier 1 (starting class)
- `1` = Tier 2 (first advancement)
- `2` = Tier 3 (second advancement)
- `3` = Tier 4 (third/final advancement)

Each tier has unique quest codes, visual models, and skill unlocks. See `players-classes-stats.md` for the full tier name table.

### Job Advancement Level Requirements

Discovered in `sinCheckChageJob()` (`src/client/sinbaram/sinQuest.cpp:229–272`), which controls whether the UI button appears:

| Advancement | Minimum Level | `ChangeJob` before | Quest Code |
|-------------|--------------|---------------------|------------|
| T1 → T2 (Tempskron NPC) | **20** | 0 | `SIN_QUEST_CODE_CHANGEJOB = 0x0001` |
| T1 → T2 (Morayion NPC) | **20** | 0 | `SIN_QUEST_CODE_CHANGEJOB2_NPC_M = 0x0002` / `_NPC_D = 0x0003` |
| T2 → T3 | **40** | 1 | `SIN_QUEST_CODE_CHANGEJOB3 = 0x0004` |
| T3 → T4 | **60** | 2 | `SIN_QUEST_CODE_CHANGEJOB4 = 0x0010` |

Additional server-side checks (`OnSever.cpp:13077–13088`):
- `SIN_QUEST_CODE_CHANGEJOB4` arena: Level ≥ 49 (opens the quest arena field)
- `HAQUEST_CODE_FURYOFPHANTOM` (special 4th job quest): Level ≥ 99

### Skill Requirements at Advancement

`sinCheckChageJob()` (`sinQuest.cpp:242–253, 259–270`) checks that all prerequisite skill slots have at least 1 point before showing the 3rd or 4th tier button:

```cpp
// T2 → T3: skills 1 through (ChangeJobSkillPlus - 1) must all have ≥ 1 point
// ChangeJobSkillPlus for ChangeJob=1: 9 → checks skills 1–8
```

The skill ranges per current tier:

| Current `ChangeJob` | `ChangeJobSkillPlus` | Skills checked |
|--------------------|---------------------|----------------|
| 0 (T1) | 5 | skills 1–4 |
| 1 (T2) | 9 | skills 1–8 |
| 2 (T3) | 13 | skills 1–12 |
| 3 (T4) | 17 | skills 1–16 |

### Server-Side `ChangeJob` Handling

The server applies `rsCheck_ChageJob()` (`OnSever.cpp:18039`) when the record system detects a `ChangeJob` change. For T2 → T3 (ChangeJob 1→2), the server places a specific weapon item into the player's inventory based on class:
- Fighter/Mechanician/Pikeman → `sinOR2|sin03`
- Magician/Priestess → `sinOR2|sin02`
- Archer/Atalanta → `sinOR2|sin04`

(`OnSever.cpp:18045–18071`)

**Anti-cheat at login**: `OnSever.cpp:22491–22517`:
```cpp
if (Level > CHAR_LEVEL_MAX) → disconnect (hack log 6100)
if (Level > 20 && CheckLevelExp(Level, Exp64) == FALSE) → disconnect (hack log 6200)
if (!AdminMode && CheckUserModel(...) == FALSE) → disconnect (hack log 7020)
```
`CheckLevelExp()` (`playsub.cpp:1715`) validates that stored EXP is within `[ExpLevelTable[Level-1], ExpLevelTable[Level]]`.

Additionally, if `Level < 20 && ChangeJob != 0`, the server resets `ChangeJob = 0` (`record.cpp:2283`).

### EXP Cap Relative to Job Advancement

`AddExp()` (`playsub.cpp:1807`):
```cpp
if ( exp64 > ExpLevelTable[99] && lpCurPlayer->smCharInfo.ChangeJob < 3 ) {
    CodeXorCharInfo_Exp();
    return TRUE;  // silently discard EXP
}
```
A character with fewer than 3 job advances cannot accumulate EXP beyond the level-100 threshold (38,712,241,890). They are hard-capped until they complete all 3 advancements. This is separate from the `mlevel` cap (CHAR_LEVEL_MAX - 2).

Quest drops are also gated: `OnSever.cpp:8955–8958`:
- Certain quest items only drop when `ChangeJob == 0` (T1 quest items)
- One specific quest item (`sinQT1|sin06`) only drops when `ChangeJob == 1` (T2 quest)

---

## Packet Flow Summary

### Solo Kill EXP Flow

```
[Server] Monster dies →
    srOpen_MonsterItemExpKill() →
    srGetTotalExp(GetExp, monLvl - playerLvl) →
    Apply event/premium/gametime multipliers →
    smTransCommand { code=ADDEXP, WParam=exp, LParam=objSerial, SParam=signature, EParam=xor } →
    lprsPlayInfo->lpsmSock->Send2()

[Client] Receives ADDEXP packet →
    netplay.cpp:2574 →
    Verify SParam signature →
    CheckServerExp() →
    AddExp(WParam) →
    [level-up if threshold crossed] →
    SendPlayUpdateInfo() { code=UPDATE_CINFO, LParam=newLevel }

[Server] Receives UPDATE_CINFO →
    OnSever.cpp:24441 →
    lpPlayInfo->smCharInfo.Level = LParam  // trust client report
```

### Party Kill EXP Flow

```
[Server] Monster dies →
    lprsPlayInfo->lpPartyMaster->GetPartyExp(lpChar, lprsPlayInfo) →
    srGetTotalExp(GetExp, monLvl - PartyLevelAverage) →
    PartyExp[0] = Exp * PartyExpTable[N-1][0] / 100  (killer)
    PartyExp[1] = Exp * PartyExpTable[N-1][1] / 100  (members) →
    For each member within PARTY_GETTING_DIST:
        Apply per-member premium/gametime bonuses →
        Send ADDEXP (killer) or ADDEXP_PARTY (others)
```

---

## Anti-Cheat and Integrity Checks

1. **Packet signature**: Each `ADDEXP` packet carries `SParam = (WParam*3 + LParam*13)*2002`. Client verifies before calling `AddExp()` (`netplay.cpp:2581`). Failure triggers `SendSetHackUser2(1800, ...)` (ban/log).

2. **EXP XOR obfuscation**: `smCHAR_INFO::Exp` and `Exp_High` are stored XOR'd with `CodeXorExp`/`CodeXorExp_High` in client memory. All reads go through `GetExp64()`/`GetXorExp64()`/`CodeXorCharInfo_Exp()`. Random XOR codes are set at game start to hinder memory scanners.

3. **`ReformCharForm()` / `CheckCharForm()`**: Every stat change recomputes an anti-tamper hash of `smCHAR_INFO` via `GetRefromCharState()` and stores it in `smCHAR_INFO::RefomCode`. `CheckCharForm()` compares; mismatch triggers `SendSetHackUser(81)` and `DisconnectFlag` (`playsub.cpp:4363–4370`).

4. **Level table checksum**: `LevelTableSum = 1025409293731028` is validated inside `AddExp()` via `CheckLevelTable()` before any level-up is processed. If the in-process table was patched, the check fails silently (returns `TRUE` without incrementing level, `playsub.cpp:1827`).

5. **Login level validation**: Server calls `CheckLevelExp(Level, exp64)` on character load (`OnSever.cpp:22508`). Characters with EXP/level mismatch are disconnected.

6. **spEXP_Out rolling total**: `rsPLAYINFO::spEXP_Out` (`smPacket.h:1279`) accumulates total EXP sent. Used as XOR key in `EParam` of each packet, making packet forgery require knowing the running total.

7. **Bad-player exponential decay**: `rsPLAYINFO::BadPlayer` and `MonsterKillCounter` implement an EXP throttle for suspicious kill rates: EXP is cut by up to 90% based on kills-per-session (`OnSever.cpp:9002–9007`).

8. **Duplicate award guard**: `smCHAR::RecvExp` field (`src/shared/character.h:456`) is set to the EXP amount on receipt. The handler checks `!lpChar->RecvExp` before awarding. This prevents the same monster's ADDEXP packet from being applied twice.

---

## Edge Cases and Gotchas

- **`Next_Exp` dual use**: On player characters, `smCHAR_INFO::Next_Exp` holds the EXP threshold for next level (set in `AddExp()`, line 1830). On server-spawned monster objects, the same field is repurposed to store the `dwObjectSerial` of the last attacker for ownership tracking (`OnSever.cpp:3508, 3685, 3869`). Never read `Next_Exp` on a monster object as an EXP value.

- **EXP cannot de-level**: Both `DeadPlayerExp()` and `ContGameExp()` enforce `exp64 >= LowExp` floors. The `GetLevelFromExp()` function (`playsub.cpp:1733`) scans the table linearly and returns `NULL` (cast to `int` = 0) if EXP is below `ExpLevelTable[0]` = 0, which cannot happen in practice.

- **Level 100 EXP wall**: Characters below T4 (`ChangeJob < 3`) hit an absolute EXP wall at `ExpLevelTable[99]`. The wall is checked in `AddExp()` before storing, so EXP added beyond the cap is simply discarded (no error, no message to player).

- **`CHAR_LEVEL_MAX - 2` cap**: EXP accumulation is capped at `ExpLevelTable[CHAR_LEVEL_MAX - 2]`, two levels before the defined max. For the Korean default build (max 100), cap is at level 98's EXP. This means characters cannot reach level 99 or 100 purely through EXP accumulation alone without the code being reviewed (likely intentional: a final push quest was planned).

- **Level 20 `ChangeJob` reset**: If the server finds a character with `Level < 20` but `ChangeJob > 0` on load, it resets `ChangeJob = 0` silently (`record.cpp:2283`). This can cause skill point recalculations that reset skills.

- **Stat allocation unit**: The stat display shows stat values directly, but each "spend" operation touches stats in multiples of 9 (`StatePoint -= 9`, `Strength += 9`). The 5 pool points gained per level means 2 levels are needed to accumulate the minimum 9 to spend once, though leftover pool carries forward.

- **Party level average**: `PartyLevelAverage` is an integer (integer division, `PartySever.cpp:279`). Any rounding in `srGetTotalExp()` is an integer multiply-divide. EXP awarded to party members always uses the party average level vs monster level, not each member's individual level.

- **Death in castle zone**: `GetDeathPenalty()` returns 0 for deaths in `FIELD_STATE_CASTLE` + `rsCASTLE_FIELD` (`playsub.cpp:1625–1629`). This exemption applies to the siege battlefield, not all castle fields.

- **EXP game-time mode**: When `rsServerConfig.ExpGameTimeMode` is set, a session timer (`dwExpGameTime`) tracks online time per player. After 3 hours, EXP drops to 50%; after 5 hours, EXP drops to 0%. Mode 2 additionally kicks players at 5 hours. Mode 3 applies game-time scaling to item drops as well.

---

## Cross-References

- Primary stat formulas, HP/MP/SP derivation, and class-specific parameters: [gameplay/players-classes-stats.md](players-classes-stats.md)
- Skill point spending and skill tree structure: [gameplay/skills.md](skills.md)
- Party formation, range constants, and PvP: [gameplay/party-and-pvp.md](party-and-pvp.md)
- Monster EXP values (`smCHAR_MONSTER_INFO::GetExp`) and AI: [gameplay/monsters-ai.md](monsters-ai.md)
- Job advancement quest items and NPC dialogues: [gameplay/quests-and-npc.md](quests-and-npc.md)
- Server tick rate (70 fps) and packet architecture: [networking/server-architecture.md](../networking/server-architecture.md)
