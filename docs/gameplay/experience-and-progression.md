# Experience, Leveling & Progression

## Purpose

This document is the authoritative deep-reference for every mechanic governing character growth in Priston Tale Classic: the EXP table and curve, EXP gain from monster kills (solo and party), level-up effects (stat points, skill points, HP/MP/SP restore), death penalties (EXP loss and gold loss), and the four-tier job advancement system. It integrates findings from the server game-loop, client packet handler, record system, and quest system.

**Architecture note**: EXP accumulation and level-up detection are **client-side** (executed in `AddExp()` in `src/game/actors/progression/Experience.cpp`), but the EXP grant is **server-authoritative** — the server computes, signs, and sends the amount in a `TRANS_ADD_EXP` packet (`smTRANSCODE_ADDEXP` / `smTRANSCODE_ADDEXP_PARTY`). The anti-cheat checks on both sides prevent the client from fabricating EXP. The final level is mirrored back to the server via `smTRANSCODE_UPDATE_CINFO`.

**Width contract**: every value on the monster-kill EXP chain is a signed 64-bit integer (`std::int64_t`): the monster's `*경험치` value (`smCHAR_MONSTER_INFO::GetExp`), `srGetTotalExp()` and all multipliers, the `TRANS_ADD_EXP::Exp` wire field, the server's running total `rsPLAYINFO::spEXP_Out`, the client's `sSERVER_EXP` totals, `smCHAR::RecvExp`, the argument of `AddExp()`, and the session totals written to the save record. Monster data contains values above `INT_MAX` (for example `IceMine1_BOSS_Tulla` = 3,050,000,000 and `43_ET3_BOSS_DevilShire` = 2,550,000,000), and even values that fit 32 bits overflow in `srGetTotalExp()`'s `(Exp*85)/100` above roughly 25.2 million. Only legacy 32-bit diagnostic fields (`smTRANS_COMMAND` hack-log parameters) receive clamped or truncated copies.

Cross-links: [gameplay/players-classes-stats.md](players-classes-stats.md), [gameplay/combat-damage.md](combat-damage.md), [gameplay/skills.md](skills.md), [gameplay/party-and-pvp.md](party-and-pvp.md), [gameplay/monsters-ai.md](monsters-ai.md), [gameplay/quests-and-npc.md](quests-and-npc.md).

---

## Key Files

| Path | Role |
|------|------|
| `src/game/actors/progression/LevelTable.h` | Raw cumulative EXP thresholds, one `ULL` entry per level (285 entries, levels 1–285). Included verbatim into `Experience.cpp:128` as `constexpr std::uint64_t ExpLevelTable[]`. |
| `src/game/world/playsub.h` | `#define CHAR_LEVEL_MAX 285` (line 8); declarations of `AddExp(std::int64_t)`, `GetNextExp()`, `GetNextExpField()`, `CheckLevelExp()`, `GetLevelFromExp()`, `SetExp64()`, `GetExp64()`, `GetXorExp64()`. |
| `src/game/world/playsub.cpp` | `GetRefromCharState()` (line 1161), `ReformCharForm(smCHAR_INFO *)` (line 1429), `CheckCharForm(smCHAR_INFO *)` (line 1443), CharForm mismatch diagnostic (lines 1454–1534), no-argument `ReformCharForm()` (line 1536) and `CheckCharForm()` (line 1548). |
| `src/game/actors/progression/Experience.cpp` | Current home of the client EXP helpers: `GetDeathPenalty()` (line 58), `ExpLevelTable[]` (line 128), `CodeXorCharInfo_Exp()` (line 143), `CheckLevelExp()` (line 152), `GetLevelFromExp()` (line 170), `GetExp64()` (line 184), `GetXorExp64()` (line 194), `SetExp64()` (line 202), `AddExp(std::int64_t)` (line 214), `CheckFieldContExp()` (line 260), `GetNextExp()` (line 292), `GetNextExpField()` (line 298), `DeadPlayerExp()` (line 305), `ContGameExp()` (line 359). |
| `src/network/dispatch/netplay.cpp` | `SendTotalExpMoney()` (line 973), `CheckServerExp()` (line 1047), `smTRANSCODE_ADDEXP` / `smTRANSCODE_ADDEXP_PARTY` packet handler (line 2518), post-dispatch EXP/money trap at the end of `rsTRANS_SERVER::RecvMessage()` (line 4177), `SendSetHackUser()` (line 7682), `SendPlayUpdateInfo()` (line 7908), `SetTotalAddExp()` / `SetTotalSubExp()` / `GetTotalSubExp()` / `GetTotalExp()` (line 8910 onward). |
| `src/Server/OnSever.cpp` | `InitMonster()` test-server ×4 (line 1637), `ClampExpToInt()` (line 8330), `srGetTotalExp()` — level-difference EXP scaling (line 8337), `rsOpen_MonsterItemExp()` (line 8729): bad-player reduction (line 9036), event EXP multiplier (line 9046), party/solo dispatch (line 9118–9188); `rsGetExp_GameTime()` (definitions at lines 10414 and 34646, identical ratios), `rsCheckTotalExpMoney()` (line 16212), `rsSendGameServerExp()` / `rsRecvGameServerExp()` (lines 16275 / 16298), `smTRANSCODE_UPDATE_CINFO` handler, `rsRecordFixExp()`, login-time level check. |
| `src/Server/PartySever.cpp` | `PartyExpTable[8][2]` (line 463), `rsPLAYINFO::GetPartyExp()` (line 475). |
| `src/persistence/characters/record.cpp` | `ReformCharStatePoint()` (line 789), `GetStatePoint_LevelQuest()` (line 619), `GetSkillPoint_LevelQuest()` (line 598), `CheckSkillPoint()` (line 735), `RestoreSkill()` (line 649). |
| `src/game/actors/sinCharStatus.cpp` | `cCHARSTATUS::CheckLevel()` — client-side level-up UI handler (line 1095). |
| `src/game/quests/sinQuest.h` | `QUESTBIT_LEVEL_*` bitmask constants (line 71–78), `SIN_QUEST_CODE_CHANGEJOB*` constants (line 85–89). |
| `src/game/quests/sinQuest.cpp` | `sinCheckChageJob()` — client-side button show logic for job change (line 229). |
| `src/network/protocol/smPacket.h` | `smCHAR_INFO` fields `Exp`, `Next_Exp`, `Exp_High`, `Level`, `ChangeJob`, `StatePoint`. Packet codes `smTRANSCODE_ADDEXP_PARTY = 0x48470029` (line 58), `smTRANSCODE_ADDEXP = 0x48470031` (line 60), `smTRANSCODE_CHECK_EXPMONEY = 0x50320010` (line 247), `smTRANSCODE_CHECK_EXPDATA = 0x50320020` (line 249). `smCHAR_MONSTER_INFO::GetExp` (`std::int64_t`, line 551), `rsPLAYINFO::spEXP_Out` (`std::int64_t`, line 1166), `rsPLAYINFO::dwGameServerExp[8]` (`std::int64_t`, line 1179), `sSERVER_EXP` / `TRANS_TOTAL_EXPMONEY` (line 2091 onward), `TRANS_ADD_EXP` + `GetAddExpProtectCode()` (line 2111 onward), `TRANS_CHECK_EXPDATA` + `GetCheckExpDataMask()` / `GetCheckExpDataProtect()` (line 2129 onward). |
| `src/game/actors/character.h` | `smCHAR::RecvExp` (`std::int64_t`, line 406) — per-monster EXP already received. |

---

## EXP Table and Curve

### Structure

The EXP table is stored in `src/game/actors/progression/LevelTable.h` as a list of `std::uint64_t` literals, one entry per level. It is `#include`-d directly into `src/game/actors/progression/Experience.cpp:128` as the initialiser for:

```cpp
// Experience.cpp:128
constexpr std::uint64_t ExpLevelTable[] = {
#include "game/actors/progression/LevelTable.h"
    Priston::Experience::Maximum
};
```

The sentinel `Priston::Experience::Maximum` (`UINT64_MAX`) is `ExpLevelTable[CHAR_LEVEL_MAX]`, the open upper bound of the last level. The array is **0-indexed**: `ExpLevelTable[0]` = 0 is the EXP floor for level 1, `ExpLevelTable[1]` = 1000 is the floor for level 2, and so on. A character is "at level N" when their EXP satisfies `ExpLevelTable[N-1] <= exp < ExpLevelTable[N]`.

The table is validated at compile time instead of by a runtime checksum: `static_assert`s in `Experience.cpp` require exactly `CHAR_LEVEL_MAX + 1` entries (thresholds plus sentinel), `ExpLevelTable[0] == 0`, and strictly increasing thresholds (`ValidExperienceTable()`). There is no `LevelTableSum` / `CheckLevelTable()`.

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

The growth is roughly exponential from levels 1–80 and accelerates further post-80. The table above lists levels 1–120; `src/game/actors/progression/LevelTable.h` continues to level 285 (for example level 121 = 1,632,547,885,967), and its level-285 entry is `9,223,372,036,854,775,807` (`INT64_MAX`).

### Maximum Level (`CHAR_LEVEL_MAX`)

Defined unconditionally at `src/game/world/playsub.h:8` as `#define CHAR_LEVEL_MAX 285` (no locale variants). `Experience.cpp` `static_assert`s that `LevelTable.h` supplies exactly `CHAR_LEVEL_MAX` thresholds.

The 64-bit EXP storage (`_MODE_EXP64`, defined unconditionally in `src/Language/language.h`) is required because cumulative EXP exceeds the 32-bit signed limit of 2,147,483,647 from level 82 (`ExpLevelTable[81]` = 2,356,831,084).

### 64-bit EXP Storage

`smCHAR_INFO` stores EXP split across two 32-bit fields (`src/network/protocol/smPacket.h`):

| Field | Type | Meaning |
|-------|------|---------|
| `Exp` | `int` | Low 32 bits of cumulative EXP, XOR-obfuscated in memory with `CodeXorExp` |
| `Exp_High` | `int` | High 32 bits (read/written under `_MODE_EXP64`, which is always defined). XOR-obfuscated with `CodeXorExp_High` |
| `Next_Exp` | `int` | **Dual-use field**: on player characters, stores the EXP threshold for the next level (low 32 bits). On monsters (server side), stores the `dwObjectSerial` of the player who last hit that monster (see `OnSever.cpp:3508`). |

Helper functions in `src/game/actors/progression/Experience.cpp`:

- **`std::uint64_t GetExp64(smCHAR_INFO *)`** (line 184): `Priston::Experience::FromWords(Exp, Exp_High)` (low word only without `_MODE_EXP64`). No XOR reversal.
- **`std::uint64_t GetXorExp64(smCHAR_INFO *)`** (line 194): `FromWords(Exp ^ CodeXorExp, Exp_High ^ CodeXorExp_High)` — decodes the XOR-obfuscated local-player value without toggling it. Used by the post-dispatch EXP trap.
- **`int SetExp64(smCHAR_INFO *, std::uint64_t)`** (line 202): Writes `Exp_High = ToWord(v >> 32)` (under `_MODE_EXP64`) and `Exp = ToWord(v)`. Also used for monster templates, where `v` is the 64-bit `GetExp`.
- **`std::uint64_t CodeXorCharInfo_Exp()`** (line 143): Toggles the XOR obfuscation on `lpCurPlayer->smCharInfo`, and **returns** `GetExp64()` of the result (plaintext after the first call of a pair). Every call flips the XOR state; must be called in matched pairs. Every call flips the XOR state; must be called in matched pairs.

---

## EXP Gain from Kills

### Server-Side Computation (Authoritative)

When a player kills a monster, the server executes the EXP part of `rsOpen_MonsterItemExp(smCHAR *, rsPLAYINFO *)` (`src/Server/OnSever.cpp:8729`, EXP handling from line 9036). All arithmetic below is on `std::int64_t`. The sequence is:

1. **Base EXP**: Retrieved from `lpChar->smMonsterInfo.GetExp` (`std::int64_t`, `src/network/protocol/smPacket.h:551`), parsed from the monster's `*경험치` line with `std::strtoll` (see [data/monster-inf-format.md](../data/monster-inf-format.md)). When `rsServerConfig.TestSeverMode` is set, `InitMonster()` multiplies `GetExp` by 4 once at load (`OnSever.cpp:1637`) and stores the multiplied value in the monster template's `smCharInfo.Exp` / `Exp_High` via `SetExp64()`.

2. **Bad-player penalty** (`OnSever.cpp:9036–9041`): If `lprsPlayInfo->BadPlayer` is set, EXP is reduced by up to 90%:
   ```
   cnt = min(MonsterKillCounter, 45)
   GetExp -= (GetExp * cnt) / 50          // int64
   ```
   This reduction is written into the killed monster instance's `smMonsterInfo.GetExp` and is not restored afterwards.

3. **Server event EXP multiplier** (`OnSever.cpp:9046` onward, `rsServerConfig.Event_ExpUp`): Before multiplying, the current `GetExp` is saved in `std::int64_t ExpBack`; after dispatch, `GetExp` is restored from `ExpBack` so the multiplier does not accumulate across kills of the same instance. Tiered multipliers based on server config value:
   - `Event_ExpUp >= 100 && < 200`: EXP × 2 (100% bonus)
   - `Event_ExpUp >= 200 && < 300`: EXP × 3 (200% bonus)
   - `Event_ExpUp >= 300 && < 400`: EXP × 4 (300% bonus)
   - `Event_ExpUp >= 400`: EXP × 5 (400% bonus)

4. **Level-difference scaling** (`srGetTotalExp()`, `OnSever.cpp:8337`): Applied to the (event-multiplied) EXP when the award is built, using `abs(monster_level - player_level)`:
   ```
   |level diff| <= 10 → Exp
   |level diff| <= 20 → (Exp*85)/100
   |level diff| <= 30 → (Exp*70)/100
   |level diff| > 30  → (Exp*55)/100
   ```
   Formula signature: `std::int64_t srGetTotalExp(std::int64_t Exp, int Level)` where `Level` is `monsterLevel - playerLevel` (signed) for solo kills, or `monsterLevel - PartyLevelAverage` for party kills. The products are 64-bit, so `Exp*85` cannot overflow for any configured monster value (with 32-bit arithmetic it overflowed above about 25.2 million EXP).

5. **Party vs solo dispatch** (`OnSever.cpp:9118–9188`): If `lprsPlayInfo->dwPartyInfo` is set, `lpPartyMaster->GetPartyExp()` is called (on failure the player's party state is cleared). Otherwise, a `TRANS_ADD_EXP` with code `smTRANSCODE_ADDEXP` is built and sent solo.

6. **Premium/VIP EXP bonuses** (solo path shown; the party path applies the same list per member except `PRIME_ITEM_PACKAGE_ULTRA`, which is +50% there): Stacking percentage bonuses; the package entries depend on `dwPrimeItem_PackageCode` and apply only while `dwTime_PrimeItem_ExpUp` is in the future, the PC-bang and pet entries apply independently:
   - `PRIME_ITEM_PACKAGE_NONE`: +30%
   - `PRIME_ITEM_PACKAGE_BRONZE`: +10%
   - `PRIME_ITEM_PACKAGE_SILVER`: +20%
   - `PRIME_ITEM_PACKAGE_GOLD`: +30%
   - `PRIME_ITEM_PACKAGE_ULTRA`: +40%
   - `PRIME_ITEM_PACKAGE_NONE_50_EXPUP`: +50%
   - `PRIME_ITEM_PACKAGE_NONE_100_EXPUP`: +100%
   - PC-bang (`Bl_RNo > 0`): +20%
   - Phoenix pet active: +20%
   Applied as: `Exp += (Exp * ExpUp) / 100` (int64)

7. **Game-time EXP ratio** (`rsGetExp_GameTime()`): Used when `rsServerConfig.ExpGameTimeMode != 0`. Returns percentage multiplier (0–100) based on session duration:
   ```
   dwExpGameTime < 3 hours  → 100% (full EXP)
   dwExpGameTime < 5 hours  → 50%  (half EXP)
   dwExpGameTime >= 5 hours → 0%   (no EXP)
   ```
   Applied as: `Exp = (Exp * ratio) / 100` (int64). In the code the game-time ratio is applied **before** the `ExpUp` bonus of step 6 (`OnSever.cpp:9172–9179`); the bonus percentage is summed first but multiplied in last.

8. **Packet signing and running total** (`OnSever.cpp:9181–9187`):
   ```
   dwObjectSerial = lpChar->dwObjectSerial
   Protect        = GetAddExpProtectCode(Exp, dwObjectSerial)
                  = (uint64(Exp)*3 + uint64(dwObjectSerial)*13) * 2002   (mod 2^64, stored as int64)
   spEXP_Out     += Exp
   ExpOutCode     = Protect ^ spEXP_Out                                   (total AFTER this award)
   ```
   `rsPLAYINFO::spEXP_Out` (`std::int64_t`) is the running total of EXP this game server has sent to this player. XORing it into `ExpOutCode` lets the client report the server's total back (see `CheckServerExp()` and `smTRANSCODE_CHECK_EXPMONEY` below) without the plain total being visible on the wire. The packet is sent with `Send2(..., TRUE)`, i.e. as an encoded packet.

### The ADDEXP Packet (`TRANS_ADD_EXP`)

Packet codes `smTRANSCODE_ADDEXP = 0x48470031` (killer / solo) and `smTRANSCODE_ADDEXP_PARTY = 0x48470029` (other party members) (`src/network/protocol/smPacket.h:58–60`). Both use the dedicated 40-byte `TRANS_ADD_EXP` struct (`smPacket.h:2111`, `static_assert(sizeof(TRANS_ADD_EXP) == 40)`), native little-endian layout:

| Offset | Size | Field | Type | Meaning |
|---|---|---|---|---|
| 0 | 4 | `size` | `int` | `sizeof(TRANS_ADD_EXP)` = 40 |
| 4 | 4 | `code` | `int` | `smTRANSCODE_ADDEXP` or `smTRANSCODE_ADDEXP_PARTY` |
| 8 | 4 | `dwObjectSerial` | `DWORD` | Serial of the killed monster |
| 12 | 4 | `Reserved` | `int` | Zero (value-initialised `TRANS_ADD_EXP{}`); aligns the 64-bit fields |
| 16 | 8 | `Exp` | `std::int64_t` | EXP to award |
| 24 | 8 | `Protect` | `std::int64_t` | `GetAddExpProtectCode(Exp, dwObjectSerial)` |
| 32 | 8 | `ExpOutCode` | `std::int64_t` | `Protect ^ spEXP_Out` (sender's running total after adding `Exp`) |

`GetAddExpProtectCode()` (`smPacket.h`, inline) computes `(uint64(exp)*3 + uint64(dwObjectSerial)*13)*2002` in unsigned 64-bit arithmetic (well-defined wraparound modulo 2^64) and returns the bit pattern as `std::int64_t`. Server and client use the same helper, so both sides agree for every `Exp` value including amounts above `INT_MAX`.

### Client-Side Validation and Application

Handler in `rsTRANS_SERVER::RecvMessage()` (`src/network/dispatch/netplay.cpp:2518`). The server sends both codes inside encoded packets (`smTRANSCODE_ENCODE_PACKET`); a plain, unencoded `smTRANSCODE_ADDEXP` is dropped before dispatch (`netplay.cpp:1535`), while the plain-path filter does not name `smTRANSCODE_ADDEXP_PARTY`. Before dispatching a decoded packet, `RecvMessage()` copies `lpCurPlayer->smCharInfo` to a heap backup `lpCharInfo_MsgBack` and resets `addExp` (`std::int64_t`) and `addMoney`.

```cpp
case smTRANSCODE_ADDEXP:
case smTRANSCODE_ADDEXP_PARTY:
    lpTransAddExp = (TRANS_ADD_EXP *)pData->Buff;
    if ( IPData[0]<sizeof(TRANS_ADD_EXP) ) break;
    lpChar = FindAutoPlayer( lpTransAddExp->dwObjectSerial );
    if ( lpChar && !lpChar->RecvExp ) {
        if ( lpTransAddExp->Protect==GetAddExpProtectCode( lpTransAddExp->Exp , lpTransAddExp->dwObjectSerial ) ) {
            CheckServerExp( pData->smMySock , lpTransAddExp );
            AddExp( lpTransAddExp->Exp );
            lpChar->RecvExp += lpTransAddExp->Exp;
            addExp = lpTransAddExp->Exp;
            if ( IPData[1]==smTRANSCODE_ADDEXP )
                CheckChangeJob3QuestItem( lpChar->smCharInfo.StatePoint );
        }
        else
            SendSetHackUser2( 1800 , static_cast<int>( lpTransAddExp->Exp ) );
    }
    break;
```

Validation order and failure behavior:

1. **Length**: the decoded packet length `IPData[0]` must be at least `sizeof(TRANS_ADD_EXP)` (40); shorter packets are ignored silently.
2. **Monster lookup**: `FindAutoPlayer(dwObjectSerial)` must find the monster in the client's monster table; otherwise the award is ignored (the 1810 report is commented out).
3. **Duplicate guard**: `smCHAR::RecvExp` (`std::int64_t`, `src/game/actors/character.h:406`) must be zero. After a successful award it holds the accumulated EXP received for that monster, so a second ADDEXP for the same monster is ignored.
4. **Protect code**: `Protect` must equal `GetAddExpProtectCode(Exp, dwObjectSerial)`; a mismatch reports `SendSetHackUser2(1800, low 32 bits of Exp)` and awards nothing.
5. **`CheckServerExp()`** (`netplay.cpp:1047`) selects the per-connection `sSERVER_EXP` slot (`sServerExp[0]` main server `smWsockServer`, `[1]` `smWsockUserServer`, `[2]` `smWsockExtendServer`), then, all in `std::int64_t`: `InputExp += Exp`, `Counter++`, `Total1 = Protect`, `Total2 = ExpOutCode`. `Total1 ^ Total2` therefore equals the server's `spEXP_Out`. If `(Total1 ^ Total2) + 1600000 < InputExp` (the client has received more than the server claims to have sent, beyond a 1,600,000 tolerance), it calls `SendSetHackUser(83)`, which reports to the data server and disconnects with `DisconnectServerCode = 4`.
6. **Apply**: `AddExp(Exp)` (`std::int64_t`), then `RecvExp += Exp`, and `addExp = Exp` for the post-dispatch trap below.

### Post-Dispatch EXP Trap (end of `RecvMessage()`)

After the switch, if a backup exists and `addExp != 0` (`netplay.cpp:4177–4187`):

```cpp
const std::int64_t gainedExp = static_cast<std::int64_t>(
    GetXorExp64( &lpCurPlayer->smCharInfo ) - GetXorExp64( lpCharInfo_MsgBack ) );
if ( gainedExp>addExp ) {
    memcpy( &lpCurPlayer->smCharInfo , lpCharInfo_MsgBack , sizeof(smCHAR_INFO) );
    SaveGameData();
    lpCurPlayer->smCharInfo.Exp ++;
}
```

`GetXorExp64()` decodes both XOR-obfuscated 64-bit EXP values; the difference is taken modulo 2^64 and reinterpreted as signed, so a legitimate gain of any size up to `addExp` (including gains above `INT_MAX`) passes, and a capped or zero gain (level cap, third-job wall) also passes. When the observed gain exceeds the awarded amount, the client restores the whole `smCHAR_INFO` backup, saves, and then deliberately increments the stored (encoded) `Exp` word **without** calling `ReformCharForm()`. The next `CheckCharForm()` therefore fails, which logs the mismatch diagnostic to `DemoViewer.log`, sends `SendSetHackUser(81)` and disconnects with `DisconnectServerCode = 4` (the "DC4" disconnect). Any EXP award that arrives with a wrapped or negative amount — for example a 32-bit overflow of a large monster value — makes `AddExp()` subtract instead of add and can trip this path, which is why the whole chain is 64-bit.

The same block also checks money: when `addMoney` is set and the money gain is smaller than `addMoney`, `Money` is restored from the backup; gains of 2,000 or more trigger `SaveGameData()`.

---

## `AddExp()` — Client EXP Accumulation and Level-Up

`int AddExp(std::int64_t Exp)` at `src/game/actors/progression/Experience.cpp:214` (declared in `src/game/world/playsub.h`). This runs **on the client**, not the server.

```
0. Return FALSE if lpCurPlayer is null or Level is outside 1..CHAR_LEVEL_MAX
1. oldLevel = Level; exp64 = CodeXorCharInfo_Exp()   ← un-XOR, current uint64 EXP
2. maxExp = ExpLevelTable[CHAR_LEVEL_MAX] - 1
3. If exp64 < maxExp:
       Exp >= 0 → exp64 = Experience::Add(exp64, uint64(Exp), maxExp)             (saturates at maxExp)
       Exp <  0 → exp64 = Experience::Subtract(exp64, uint64(0) - uint64(Exp),
                                               ExpLevelTable[oldLevel-1])          (floors at current level)
4. Job-advancement gate: if exp64 > ExpLevelTable[99] && ChangeJob < 3:
       CodeXorCharInfo_Exp() (re-XOR, EXP unchanged) and return TRUE
5. SetExp64(&smCharInfo, exp64); CodeXorCharInfo_Exp()  ← store and re-XOR
6. ReformCharForm()  ← recalculate anti-tamper hash
7. If oldLevel < CHAR_LEVEL_MAX && exp64 >= ExpLevelTable[oldLevel]:
       a. while Level < CHAR_LEVEL_MAX && exp64 >= ExpLevelTable[Level]: Level++   (multi-level gains)
       b. Next_Exp = GetNextExpField(Level)  (next threshold clamped to INT_MAX)
       c. StartEffect(...)  ← EFFECT_LEVELUP1 visual at player position
       d. esPlaySound(7, 400)  ← level-up sound
       e. ReformCharForm()  ← recalculate hash with new Level
       f. SendPlayUpdateInfo()  ← notify server of new level
       g. SaveGameData()  ← trigger save
```

The magnitude of a negative `Exp` is computed as `uint64(0) - uint64(Exp)`, which is well-defined for every `std::int64_t` value including `INT64_MIN`. Saturation (`Experience::Add` / `Subtract`) means the stored EXP can never wrap.

**Key gotcha**: EXP saturates at `ExpLevelTable[CHAR_LEVEL_MAX] - 1`. `ExpLevelTable[CHAR_LEVEL_MAX]` is the table's upper-bound sentinel `Priston::Experience::Maximum` (`UINT64_MAX`), so this ceiling only prevents wraparound; it is not a gameplay level cap. The job-advance gate at step 4 (`ChangeJob < 3`) additionally discards the whole award when it would move EXP beyond `ExpLevelTable[99]`. These are separate constraints. Because the post-dispatch trap only fires when the observed gain is **greater** than the awarded amount, a gain reduced or discarded by these caps does not trip it.

The server keeps no EXP copy of its own, but it bounds the level a client reports in `smTRANSCODE_UPDATE_CINFO` (`rsAcceptedLevel`): the level must lie in 1..`CHAR_LEVEL_MAX` and, on the server that loaded the character's record (`spLevel_Start` set), must not exceed the level of the EXP it knows of (`rsLevelLimit`: the record's EXP at load `spExp_Start`, every award it sent `spEXP_Out` and the EXP items it delivered from the post box `dwGameServerExp`). Every legitimate EXP source passes through one of these, as `rsCheckTotalExpMoney` already requires of the awards. A report outside the bound keeps the server's previous level and is logged; it never lowers a level. The client-only debug command `/expup` therefore no longer raises the server's level.

---

## EXP Sharing with a Party

### Party EXP Distribution

Function `rsPLAYINFO::GetPartyExp(smCHAR *lpChar, rsPLAYINFO *lpPlayInfo)` at `src/Server/PartySever.cpp:475`. It is invoked on the party master's `rsPLAYINFO` and returns `FALSE` unless `dwPartyInfo == PARTY_STATE_MASTER` and the master has a socket; it also returns `FALSE` if the killer was not found among `lpPartyPlayers[]` (the caller then clears the killer's party state). `Exp` and `PartyExp[2]` are `std::int64_t`, and each award is sent as a 40-byte `TRANS_ADD_EXP` (see [The ADDEXP Packet](#the-addexp-packet-trans_add_exp)).

**Party EXP percentages** (`src/Server/PartySever.cpp:463`):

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

`PARTY_PLAYER_MAX = 6` is defined at `src/network/protocol/smPacket.h:941`, so the last two rows are dead code in normal operation.

**Index**: `PartyExpTable[PartyUserCount - 1][0]` = killer share, `[1]` = all other members' share.

**Algorithm** (`PartySever.cpp:488–572`, all EXP arithmetic in `std::int64_t`):

1. `Exp = srGetTotalExp(GetExp, monsterLevel - PartyLevelAverage)` — applies level-diff scaling using the party's average level, not the killer's level.
2. `PartyExp[0] = (Exp * PartyExpTable[N-1][0]) / 100` — killer share
3. `PartyExp[1] = (Exp * PartyExpTable[N-1][1]) / 100` — member share
4. For each party member with a socket:
   - Killer receives `PartyExp[0]` via `smTRANSCODE_ADDEXP`
   - Other members receive `PartyExp[1]` via `smTRANSCODE_ADDEXP_PARTY` **only if** distance to killer `< PARTY_GETTING_DIST` (squared distance < `18*64*18*64 = 1,327,104`, i.e. radius ≤ 1152 world units, defined at `src/game/actors/character.h:34`)
   - If out of range the amount is 0 and **no packet is sent** to that member

5. Premium/VIP/PC-bang/Phoenix pet bonuses are applied per-member individually after party split (`Exp += (Exp*ExpUp)/100`).
6. `rsGetExp_GameTime()` is applied per-member individually (`Exp = (Exp*ratio)/100`), before the bonus of step 5.
7. Per recipient: `spEXP_Out += Exp` on that member's `rsPLAYINFO`, `Protect = GetAddExpProtectCode(Exp, dwObjectSerial)`, `ExpOutCode = Protect ^ spEXP_Out`, then `Send2(..., TRUE)`. Each member's `ExpOutCode` is keyed to that member's own running total.
8. `PartyLevelAverage` is recalculated whenever party membership changes (`PartySever.cpp:279, 352, 439`).

**GOTCHA**: The `Exp` base passed to party split already has event multipliers applied (steps 1–4 in the server kill sequence). Premium bonuses are then applied per-member on top of their party share. So a premium member in a 6-person party receives `37% * base_exp * (1 + premium_bonus%)`.

---

## Level-Up Effects

### What Happens on Level-Up (Client)

`AddExp()` (`src/game/actors/progression/Experience.cpp:240–255`) performs level increment and triggers effects:

1. `smCharInfo.Level++`, repeated while the new EXP still reaches the next threshold (one award can cross several levels)
2. `smCharInfo.Next_Exp = GetNextExpField(Level)` (next threshold, clamped to `INT_MAX` for the 32-bit field)
3. Visual effect spawned: `EFFECT_LEVELUP1` at player position
4. Sound: `esPlaySound(7, 400)`
5. `ReformCharForm()` — recomputes the integrity hash with the new level
6. `SendPlayUpdateInfo()` — sends `smTRANSCODE_UPDATE_CINFO` (WParam=0, LParam=new Level) to server
7. `SaveGameData()` — saves character data

### Stat Points (StatePoint)

The client-side level-up UI handler `cCHARSTATUS::CheckLevel()` (`src/game/actors/sinCharStatus.cpp:1095`) runs when the character screen detects a level change:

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
(via `ReformCharStatePoint()`, `src/persistence/characters/record.cpp:802`). At level 1 = 99, at level 50 = 344, at level 100 = 594.

**Allocation**: Each stat point spend costs `StatePoint -= 9` and increases the chosen stat by 9 (`sinCharStatus.cpp:504–505`). The UI button is only enabled when `StatePoint > 9`. This means that 5 unspent pool units per level require 2 levels to accumulate enough (≥9) to spend once on a stat.

**Server-side validation** (`record.cpp:789`): `ReformCharStatePoint()` recomputes `NewState = 99 + (Level-1)*5 + GetStatePoint_LevelQuest(...)`, then sets `StatePoint += NewState - Total` to correct any drift. If `StatePoint < -10`, stats are reset to minimum safe values.

**Quest bonus stat points** (`GetStatePoint_LevelQuest()`, `record.cpp:619`):
- QUESTBIT_LEVEL_30 (level 30 quest): +5 stat points one-time
- QUESTBIT_LEVEL_70 (level 70 quest): +5 stat points one-time
- QUESTBIT_LEVEL_80 (level 80 quest): +5 stat points one-time
- QUESTBIT_LEVEL_80_2: +(Level - 79) * 2 cumulative stat points (2 per level ≥ 80)
- QUESTBIT_LEVEL_90_2: +(Level - 89) * 3 cumulative additional stat points (3 per level ≥ 90)
- `Priston::EliteQuest::STATE_POINT_QUEST_BIT` (`0x10000000`, the level-114 elite quest): +10 stat points from level 114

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

**Total elite skill points at level L** (L ≥ 60, tiers 4 and 5 share them):
```
SkillPoint4_total = (L - 58) / 2 + GetEliteSkillPoint_Quest(L, dwElementaryQuestLog)
```
(`record.cpp`, `EliteSkillPointTotal`). At level 60 = 1, at level 80 = 11, at level 100 = 21; the level
106/110/114 quest chains add 2, 3 and 3 (see `docs/gameplay/skills.md`, "Skill slots and point pools").

**Quest bonus skill points** (`GetSkillPoint_LevelQuest()`, `record.cpp:598`):
- QUESTBIT_LEVEL_55 (level 55 quest completed): +1 primary skill point
- QUESTBIT_LEVEL_70 (level 70 quest completed): +1 primary skill point
- QUESTBIT_LEVEL_80 (level 80 quest completed): +2 primary skill points

Anti-cheat: the server's `CheckSkillPoint()` (`record.cpp`) rejects a save whose spent points exceed either pool (save error -10); the client's `RestoreSkill()` resets an over-spent pool's skills to 0 on load.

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

`DeadPlayerExp(smCHAR *lpChar)` at `src/game/world/playsub.cpp:1884`. Runs **on the client**.

**Conditions**: Only applied when `Level >= 11` (`playsub.cpp:1897`). Below level 11, no EXP is lost.

**Formula**:
```
Penalty = GetDeathPenalty()           // divisor (see table below)
EXP_loss = (ExpLevelTable[Level] - ExpLevelTable[Level-1]) / Penalty
```
EXP is reduced by `EXP_loss`. A floor is enforced: EXP cannot drop below `ExpLevelTable[Level-1]` (i.e., you cannot de-level by dying — you stay at the current level's minimum). The amount actually removed (`ep - exp64`) is recorded with `SetTotalSubExp(std::int64_t)`, which adds it to the client's 64-bit `TotalSubExp` session total (saved through `SetSaveTotalExp()`, see [systems/record-replay.md](../systems/record-replay.md)); `ContGameExp()` does the same.

`GetDeathPenalty()` (`src/game/actors/progression/Experience.cpp`) returns a divisor; the conditions are tested in this order and the first match wins:

| Condition | Penalty divisor | Effective EXP loss |
|-----------|----------------|-------------------|
| Castle battle zone (`FIELD_STATE_CASTLE` + `rsCASTLE_FIELD`) | 0 (no loss) | 0% |
| Resurrection Potion (`sinBI1|sin04`) in inventory | 0 (no loss, potion consumed) | 0% |
| VIP PC-bang user (`BIMASK_VIP_USER`) | 100 | 1.0% |
| Aging ring (`sinOR2|sin01`, `ITEM_KIND_AGING`) in ring slot 4 or 5 with aging ≥ 8 | 100 | 1.0% |
| Such a ring with aging ≥ 6 | 50 | 2.0% |
| Level ≥ 85 + QUESTBIT_LEVEL_85 quest done | 50 | 2.0% |
| Default (no special conditions) | **33** | **~3.03%** |

The ring check uses the higher aging count of the two ring slots.

### Gold Loss on Death

Also in `DeadPlayerExp()` (`playsub.cpp:1919–1930`):
```
Gold_loss = smCharInfo.Money / Penalty
smCharInfo.Money -= Gold_loss
```
Uses the same `Penalty` divisor as EXP loss. Gold cannot go below 0.

### EXP Loss from Field Exit (ContGameExp)

`ContGameExp(smCHAR *lpChar)` at `src/game/world/playsub.cpp:1941`. Called when a character exits a dangerous field without meeting the level requirement. Only applies at `Level >= 11`.

```
EXP_loss = (ExpLevelTable[Level] - ExpLevelTable[Level-1]) / 100   // exactly 1%
Gold_loss = smCharInfo.Money / 100                                   // exactly 1%
```

EXP floor: cannot drop below `ExpLevelTable[Level-1]`.

**Gate check**: `CheckFieldContExp()` (`playsub.cpp:1845`) determines eligibility — the player must have at least 1% above the current level floor in EXP before the penalty applies. Level ≤ 10: only exempt if in a forest field (`FIELD_STATE_FOREST`).

---

## Four-Tier Job Advancement

### Overview

Job advancement is tracked in `smCHAR_INFO::ChangeJob` (`src/network/protocol/smPacket.h:725`). Values:
- `0` = Tier 1 (starting class)
- `1` = Tier 2 (first advancement)
- `2` = Tier 3 (second advancement)
- `3` = Tier 4 (third/final advancement)

Each tier has unique quest codes, visual models, and skill unlocks. See `players-classes-stats.md` for the full tier name table.

### Job Advancement Level Requirements

Discovered in `sinCheckChageJob()` (`src/game/quests/sinQuest.cpp:229–272`), which controls whether the UI button appears:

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
| 4 (T5) | 21 | skills 1–20 |

### Server-Side `ChangeJob` Handling

The server applies `rsCheck_ChageJob()` (`OnSever.cpp:18039`) when the record system detects a `ChangeJob` change. For T2 → T3 (ChangeJob 1→2), the server places the class's ring (`Priston::ChangeJob3Quest::Ring`,
`src/game/quests/ChangeJob3Quest.h`) into the player's inventory:
- Magician/Priestess/Assassin → `sinOR2|sin02` (Arcane Ring)
- Archer/Atalanta → `sinOR2|sin04` (Focus Ring)
- every other class, the Shaman and Martial Artist included → `sinOR2|sin03` (Emperor Ring)

The Assassin's Arcane Ring follows the v3215 server and the ePT client, which both test job 9 together with
the Magician and Priestess.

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

`AddExp()` (`src/game/actors/progression/Experience.cpp:232`):
```cpp
if ( exp64 > ExpLevelTable[99] && lpCurPlayer->smCharInfo.ChangeJob < 3 ) {
    CodeXorCharInfo_Exp();
    return TRUE;  // silently discard EXP
}
```
A character with fewer than 3 job advances cannot accumulate EXP beyond the level-100 threshold (38,712,241,890). They are hard-capped until they complete all 3 advancements. This is separate from the saturation ceiling `ExpLevelTable[CHAR_LEVEL_MAX] - 1`.

Quest drops are also gated: `OnSever.cpp:8955–8958`:
- Certain quest items only drop when `ChangeJob == 0` (T1 quest items)
- One specific quest item (`sinQT1|sin06`) only drops when `ChangeJob == 1` (T2 quest)

---

## Packet Flow Summary

### Solo Kill EXP Flow

```
[Server] Monster dies →
    rsOpen_MonsterItemExp(lpChar, lprsPlayInfo) →
    BadPlayer reduction, event multiplier on GetExp (int64) →
    Exp = srGetTotalExp(GetExp, monLvl - playerLvl)          (int64) →
    Apply gametime ratio, then premium/PC-bang/pet bonus      (int64) →
    spEXP_Out += Exp →
    TRANS_ADD_EXP { code=ADDEXP, dwObjectSerial, Exp, Protect, ExpOutCode=Protect^spEXP_Out } →
    lprsPlayInfo->lpsmSock->Send2(..., TRUE)                   (encoded packet)

[Client] Receives encoded ADDEXP packet →
    RecvMessage() backs up smCharInfo →
    netplay.cpp:2518: size >= 40, FindAutoPlayer(dwObjectSerial), !RecvExp, verify Protect →
    CheckServerExp() (InputExp/Total1/Total2, hack 83 on excess) →
    AddExp(Exp) →
    [level-up if threshold crossed] →
    SendPlayUpdateInfo() { code=UPDATE_CINFO, LParam=newLevel } →
    RecvExp += Exp, addExp = Exp →
    end of RecvMessage(): gainedExp > addExp ? restore backup, save, Exp++ (→ CheckCharForm 81, DC4)

[Server] Receives UPDATE_CINFO →
    OnSever.cpp:24441 →
    lpPlayInfo->smCharInfo.Level = rsAcceptedLevel(LParam)  // 1..rsLevelLimit, else unchanged
```

### Party Kill EXP Flow

```
[Server] Monster dies →
    lprsPlayInfo->lpPartyMaster->GetPartyExp(lpChar, lprsPlayInfo) →
    srGetTotalExp(GetExp, monLvl - PartyLevelAverage) →
    PartyExp[0] = Exp * PartyExpTable[N-1][0] / 100  (killer)
    PartyExp[1] = Exp * PartyExpTable[N-1][1] / 100  (members) →
    For the killer, and each other member within PARTY_GETTING_DIST:
        Apply per-member gametime ratio, then premium bonus (int64) →
        member.spEXP_Out += Exp →
        Send TRANS_ADD_EXP with code ADDEXP (killer) or ADDEXP_PARTY (others)
```

### Periodic EXP Total Reconciliation

Two additional paths compare the client's view of received EXP with the servers' totals:

- **Client → game server (`smTRANSCODE_CHECK_EXPMONEY`)**: `SendTotalExpMoney()` (`netplay.cpp:973`, at most every 30 s) sends a 64-byte `TRANS_TOTAL_EXPMONEY` to each distinct game-server connection with that connection's `sSERVER_EXP` / `sSERVER_MONEY` slot. `rsCheckTotalExpMoney()` (`OnSever.cpp:16212`) computes `Exp = Total1 ^ Total2` (`std::int64_t`) and counts an error when `Exp > spEXP_Out`, when `InputExp > spEXP_Out`, or when `InputExp - Exp > int64(Level) * TOTAL_CHECK_EXP_MAX` (`TOTAL_CHECK_EXP_MAX` = 100000). The last comparison uses the acknowledged total `Exp`, not the live `spEXP_Out`, so awards still in flight when the client built its report are not a discrepancy, and it is one-sided: awards the client could not apply (monster no longer in its list) only cost the player EXP; a single boss award can be far larger than the tolerance. On error the server writes the full 64-bit values to `DemoViewer.log` (`EXP total mismatch ...`). On error it relays `smTRANSCODE_SET_BLACKLIST` code 6500 to the data server (`LParam` = `InputExp`, `SParam` = `spEXP_Out`, both clamped to `INT_MIN..INT_MAX` by `ClampExpToInt()`, `EParam` = `ServerCode`) and schedules a disconnect 20 s later if none is pending. The money half of the check is commented out.
- **Game server → data server (`smTRANSCODE_CHECK_EXPDATA`)**: `rsSendGameServerExp()` (`OnSever.cpp:16275`, at most every 60 s per player while `spEXP_Out > 0`) sends a 32-byte `TRANS_CHECK_EXPDATA` carrying the masked `spEXP_Out`, relayed through the client in `smTRANSCODE_SEND_DATASERVER`. The data server's `rsRecvGameServerExp()` keeps the maximum reported value per game server in `rsPLAYINFO::dwGameServerExp[ServerCode]` (`std::int64_t[8]`), and the record-save validation sums those eight values as the EXP the game servers actually granted (see [networking/packets-anticheat-control.md](../networking/packets-anticheat-control.md) and [systems/record-replay.md](../systems/record-replay.md)).
- **Character save (`RecvRecordDataFromClient`, `record.cpp`)**: above a level-dependent threshold (50,000 to 1,500,000 EXP gained since login), the save is rejected (-9, the player is disconnected) when `ExperienceGainExplained` finds more than half of the gain unexplained. The explanation is the session total the client reports (`GetSaveTotalSubExp`: kill awards plus death losses) plus the experience items the server delivered from the post box (`dwGameServerExp`), which reach the client through `AddExp` without a kill award. Post-box amounts are parsed in 64 bits and held to `INT_MAX`, the item's `Money` field.

---

## Anti-Cheat and Integrity Checks

1. **Packet signature**: Each `TRANS_ADD_EXP` carries `Protect = GetAddExpProtectCode(Exp, dwObjectSerial)` = `(uint64(Exp)*3 + dwObjectSerial*13)*2002` modulo 2^64. The client verifies it before calling `AddExp()` (`netplay.cpp:2526`). Failure triggers `SendSetHackUser2(1800, low 32 bits of Exp)` (report/log) and no EXP is applied. Packets shorter than 40 bytes are ignored.

2. **EXP XOR obfuscation**: `smCHAR_INFO::Exp` and `Exp_High` are stored XOR'd with `CodeXorExp`/`CodeXorExp_High` in client memory. All reads go through `GetExp64()`/`GetXorExp64()`/`CodeXorCharInfo_Exp()`. Random XOR codes are set at game start to hinder memory scanners.

3. **`ReformCharForm()` / `CheckCharForm()`**: Every stat change recomputes an anti-tamper hash of `smCHAR_INFO` via `GetRefromCharState()` (which covers, among others, `Life`, `Exp`, `Next_Exp` and, with `_MODE_EXP64`, `Exp_High` as stored, i.e. XOR-encoded) and stores it in `smCHAR_INFO::RefomCode`. `CheckCharForm()` (`src/game/world/playsub.cpp:1548`) compares; on mismatch it writes the CharForm mismatch diagnostic to `DemoViewer.log` (see [players-classes-stats.md](players-classes-stats.md)), calls `SendSetHackUser(81)` and sets `DisconnectServerCode = 4` / `DisconnectFlag`. The post-dispatch EXP trap in `RecvMessage()` relies on this: it modifies `Exp` without re-forming the hash.

4. **Level table integrity**: `ExpLevelTable[]` is a `constexpr std::uint64_t` array (`Experience.cpp:128`) checked at compile time: `static_assert`s require exactly `CHAR_LEVEL_MAX + 1` entries (the last is the `UINT64_MAX` sentinel), `ExpLevelTable[0] == 0`, and strictly increasing thresholds. There is no runtime `LevelTableSum` / `CheckLevelTable()` check.

5. **Login level validation**: Server calls `CheckLevelExp(Level, exp64)` on character load (`OnSever.cpp:22508`). Characters with EXP/level mismatch are disconnected.

6. **spEXP_Out rolling total**: `rsPLAYINFO::spEXP_Out` (`std::int64_t`, `src/network/protocol/smPacket.h:1166`) accumulates total EXP sent by this game server, updated before each award is sent. `TRANS_ADD_EXP::ExpOutCode = Protect ^ spEXP_Out` carries it to the client; `CheckServerExp()` keeps `Total1 = Protect` and `Total2 = ExpOutCode`, so `Total1 ^ Total2` recovers the server's total. The client raises hack code 83 if its own received sum `InputExp` exceeds that total by more than 1,600,000, and the game server cross-checks the reported totals in `rsCheckTotalExpMoney()` (blacklist code 6500).

7. **Bad-player exponential decay**: `rsPLAYINFO::BadPlayer` and `MonsterKillCounter` implement an EXP throttle for suspicious kill rates: EXP is cut by up to 90% based on kills-per-session (`OnSever.cpp:9036–9041`).

8. **Duplicate award guard**: `smCHAR::RecvExp` (`std::int64_t`, `src/game/actors/character.h:406`) accumulates the EXP received for that monster. The handler checks `!lpChar->RecvExp` before awarding. This prevents the same monster's ADDEXP packet from being applied twice.

9. **Post-dispatch gain trap**: after each decoded packet, if `addExp` is non-zero and the decoded 64-bit EXP gain (`GetXorExp64(now) - GetXorExp64(backup)`, as `std::int64_t`) exceeds `addExp`, the client restores the backup, saves, and increments `Exp`, forcing the next `CheckCharForm()` to fail (hack 81, `DisconnectServerCode = 4`). See [Post-Dispatch EXP Trap](#post-dispatch-exp-trap-end-of-recvmessage).

10. **Game-server EXP report**: every game server periodically reports its masked `spEXP_Out` to the data server (`smTRANSCODE_CHECK_EXPDATA`, `TRANS_CHECK_EXPDATA`); the data server stores the maximum per server in `dwGameServerExp[8]` and uses the sum when validating saved EXP (hack log 7120 on a bad `Protect`).

---

## Edge Cases and Gotchas

- **`Next_Exp` dual use**: On player characters, `smCHAR_INFO::Next_Exp` holds the EXP threshold for next level (set in `AddExp()` via `GetNextExpField()`). On server-spawned monster objects, the same field is repurposed to store the `dwObjectSerial` of the last attacker for ownership tracking (`OnSever.cpp:3508, 3685, 3869`). Never read `Next_Exp` on a monster object as an EXP value.

- **EXP cannot de-level**: Both `DeadPlayerExp()` and `ContGameExp()` enforce `exp64 >= LowExp` floors. The `GetLevelFromExp()` function (`playsub.cpp:1733`) scans the table linearly and returns `NULL` (cast to `int` = 0) if EXP is below `ExpLevelTable[0]` = 0, which cannot happen in practice.

- **Level 100 EXP wall**: Characters below T4 (`ChangeJob < 3`) hit an absolute EXP wall at `ExpLevelTable[99]`. The wall is checked in `AddExp()` before storing, so EXP added beyond the cap is simply discarded (no error, no message to player).

- **EXP saturation**: `AddExp()` adds with `Priston::Experience::Add(exp64, Exp, ExpLevelTable[CHAR_LEVEL_MAX] - 1)` and subtracts with a floor at the current level's threshold, so stored EXP never wraps; the only gameplay cap on accumulation is the third-job wall at `ExpLevelTable[99]`.

- **Awards above `INT_MAX`**: monster EXP values, `srGetTotalExp()` results and `TRANS_ADD_EXP::Exp` are 64-bit end to end, so awards such as `IceMine1_BOSS_Tulla`'s 3,050,000,000 are applied exactly. Only 32-bit diagnostic parameters are narrowed: hack report 1800 carries the low 32 bits of `Exp`, and server hack/blacklist logs (6500, 6600, 6620, 6630, 7120) use `ClampExpToInt()` or low-word truncation. Regression coverage: `CheckMonsterExpPacket()` in `tests/ExperienceTests.cpp` (linked into the `PristonCompanionSkillTests` gameplay test executable) encodes a 3,000,000,000 EXP `TRANS_ADD_EXP` and feeds it through the real `RecvPlayData()` receive path at level 250, then requires the exact 64-bit EXP gain, `RecvExp` and `sServerExp[0].InputExp` equal to the award, a passing `CheckCharForm()` and no disconnect.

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
