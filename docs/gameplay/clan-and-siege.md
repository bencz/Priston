# Clan & Castle Siege System

## Purpose

This document describes the complete clan membership system and the Bless Castle siege event ("BlessCastle") in PTClassic. Clans are social/competitive guilds; the siege is the server's main recurring large-scale PvP event where clans compete to own and tax the Bless Castle (field index 33). All siege authority and ownership data live on the **server** (authoritative); the client receives periodic state snapshots and renders UI accordingly.

---

## Key Files

| File | Role |
|------|------|
| `src/server/BlessCastle.h` | Static spawn coordinates for mercenary soldiers (Solder A/B/C), Crystal Towers, Valhalla Tower, and the castle door |
| `src/server/onserver.h` | `rsBLESS_CASTLE` struct definition, `rsCASTLE_FIELD` constant (33), castle soldier limits |
| `src/server/OnSever.cpp` | All siege logic: `rsInit_Castle`, `rsStart_CombatCastle`, `rsEnd_CombatCastle`, `rsMain_CombatCastle`, score tracking, save/load, siege item handling, `GetClanCode` formula, tax collect, soul fountain |
| `src/server/DllServer.cpp` | `BILL_SQL` class, `GetProcAddress` imports for `Clan.DLL` and `SQL.DLL`; wrapper functions `bClan_GetTicket`, `bClan_UserTicket`, `bClan_InsertPoint`, `bClan_GetClanMarkCode`; siege money DLL functions |
| `src/server/PartySever.cpp` | `rsPLAYINFO::CallBack_ClanMarkNum` — anti-cheat cross-check of clan mark number after async DLL response |
| `src/network/protocol/smPacket.h` | `smCHAR_INFO::ClassClan` field; `rsPLAYINFO` clan/siege fields; `smTRANS_BLESSCASTLE` packet; `rsUSER_LIST_TOP10` packet; `TRANS_CLAN_COMMAND_USER` packet; `sCASTLE_MASTER` struct; packet opcodes |
| `src/network/dispatch/netplay.cpp` | Client-side packet dispatch for all clan/siege opcodes; `RecvClanJoinService`, `SendClanJoinService`, `SendUpdateClanInfo`, `RecvBlessCastInfo`, `Send_GetBlessCastleTax`, `SetBlessCastleMaster` |
| `src/game/social/clan/tjclan.h` | `CLANDATA` struct (client-side parsed web response); `CLAN_MENU` class; rank constants (`myPosition`); `CLANWON_MAX` (100) |
| `src/game/social/clan/tjclan.h` | `MAKEMONEY` = 500,000 Gigas (creation cost), `ABILITY` = 10,000 (stat requirement), `CLAN_MAKELEVEL` = 40 (minimum level), `CLANCHIP_LEAVECLAN_MONEY` = 300,000 |
| `src/game/world/events/sinSOD2.h` | `SIN_CLANSKILL_*`, `SIN_GURAD_CRISTAL_*`, `SIN_CASTLEITEMSKILL_*` constants |
| `src/game/skills/SkillCodes.h` | `SKILL_PLAY_BLESS_ABSORB` (0xA0), `SKILL_PLAY_BLESS_DAMAGE` (0xA1), `SKILL_PLAY_BLESS_EVADE` (0xA2), `SKILL_PLAY_BLESS_SIEGE_ITEM` (0xA8) |
| `src/presentation/audio/effectsnd.h` | Castle monster sound codes (`snCHAR_SOUND_CASTLE_*`) used as monster type tags |
| `bin/WebServer/htdocs/clanfiles/Clan/claninsert.php` | PHP endpoint: creates CL/UL rows for new clan |
| `bin/WebServer/htdocs/clanfiles/ServerMain/*.php` | PHP endpoints for member join, kick, leader change, sub-chip, self-leave |
| `bin/WebServer/htdocs/clanfiles/ClanContent/*.bmp` | Per-clan mark BMP images, named `<MIconCnt>.bmp`; served by the embedded XAMPP Apache |

---

## Part 1: Clans

### 1.1 Overview

A **clan** ("Clan" / Korean: 클랜) is a group of up to **100 characters** (`CLANWON_MAX = 100`, `src/game/social/clan/tjclan.h:184`). The clan system is implemented as a two-tier architecture:

- **Web tier**: A PHP/SQL web service (XAMPP Apache + SQL Server) stores clan records in a `clandb` database. The client and game server communicate with this tier via HTTP GET requests formatted as key=value pairs. This is entirely separate from the main game SQL database.
- **Game server tier**: A binary-only `Clan.DLL` provides five functions for ticket issuance and membership validation. The game server also maintains a per-player `ClassClan` integer in `smCHAR_INFO` that encodes both clan identity and rank in a single integer.

### 1.2 `ClassClan` Encoding and `GetClanCode`

The `smCHAR_INFO::ClassClan` field (`src/network/protocol/smPacket.h:653`) is a single `int` that encodes clan membership. The function `GetClanCode` (`src/server/OnSever.cpp:34650`) extracts the canonical clan identifier:

```cpp
DWORD GetClanCode( int ClassClanCode )
{
    DWORD dwCode  = ClassClanCode % 1000000;
    DWORD dwCode1 = ClassClanCode / 100000000;
    DWORD dwCode2 = dwCode1 * 100000000;
    return dwCode + dwCode2;
}
```

This is called on every login to populate `rsPLAYINFO::dwClanCode` (`src/server/OnSever.cpp:21455`):
```cpp
lpPlayInfo->dwClanCode = GetClanCode(lpPlayInfo->smCharInfo.ClassClan);
```

The `dwClanCode` is then compared against `rsBlessCastle.dwMasterClan` throughout combat logic. The `ClassClan` integer is loaded from the character save record and broadcast to all nearby clients inside `smCHAR_INFO`.

The `CLANDATA::intClanMark` field (client-side, `src/game/social/clan/tjclan.h:491`) holds the numeric mark ID (`MIconCnt` from the database). On character load, if clan membership is confirmed (positions 100, 101, or 104), the client sets:
```cpp
lpCurPlayer->smCharInfo.ClassClan = cldata.intClanMark;   // src/network/dispatch/netplay.cpp:2426
lpCurPlayer->dwClanManageBit = cldata.CNFlag;              // src/network/dispatch/netplay.cpp:2427
```

### 1.3 Clan Ranks (Client-Side `myPosition`)

The `CLANDATA::myPosition` field (`src/game/social/clan/tjclan.h:453`) reflects the player's role after querying the web service:

| Value | Meaning |
|-------|---------|
| `100` (`CLANUSER`) | Regular clan member |
| `101` (`CLANCHIP`) | Clan leader (ClanZang / "Chip") |
| `102` (`CLANNO_REGESTER`) | Not registered in any clan |
| `103` | Pending join (requested but not confirmed) |
| `104` (`CLAN_SUBCHIP`) | Sub-leader (`__CLANSUBCHIP__` is defined unconditionally in `tjclanDEF.h`) |

The `Permi` column in `clandb.dbo.UL` encodes the same: `Permi=2` = sub-leader, `Permi=0` = regular member (`src/bin/WebServer/htdocs/clanfiles/ServerMain/clanInsertClanWon.php:41`).

The server-side `dwClanManageBit` / `CNFlag` is a bitmask; its interpretation is internal to the now-absent ASP/web service layer — UNVERIFIED (no source found for individual bit definitions).

### 1.4 Clan Creation Requirements

From `src/game/social/clan/tjclan.h:409-413`:
- **Cost**: `MAKEMONEY = 500000` Gigas (500,000 currency units)
- **Minimum total character stats**: `ABILITY = 10000`
- **Minimum character level**: `CLAN_MAKELEVEL = 40`
- **Leave-clan fee**: `CLANCHIP_LEAVECLAN_MONEY = 300000` Gigas

Creation flow (client-side `CLAN_MAKE_*` state machine in `src/game/social/clan/tjclan.h`):
1. Player talks to Clan NPC → `CLAN_NPC_START` (state 0)
2. Menu checks money, ability, level → `CLAN_MAKE_is` (state 1)
3. Player inputs clan name → `CLAN_NAME_is` (state 3)
4. Mark selection displayed → `CLAN_MARK_expl` (state 4)
5. HTTP GET to `clanfiles/Clan/claninsert.php` with `userid`, `gserver`, `chname`, `clName`, `chtype`, `lv`, `ticket`
6. PHP validates the one-time ticket against `clandb.dbo.CT`, then inserts into `clandb.dbo.CL` and `clandb.dbo.UL`, charges 500,000 Gigas, returns `Code=1\nCMoney=500000`
7. Client deducts money; `CLAN_MAKE_FINISH` (state 7) reached

The PHP also allocates the next `MIconCnt` (clan mark image ID) from `clandb.dbo.LI` starting at `1000000000` (one billion), incrementing per clan.

### 1.5 Member Join / Kick / Leave

**Joining** (`clanInsertClanWon.php`):
- Validates caller is leader or sub-leader (`Permi=2`)
- Max 100 members enforced server-side
- Inserts `UL` row with `Permi=0`

**Kicking** (`clanRemove.php`):
- Only the leader (`ClanZang`) can remove members
- Deletes from `clandb.dbo.CL` and `clandb.dbo.UL`

**Self-leave** (`clanWonSelfLeave.php`): member leaves voluntarily (may require fee — UNVERIFIED from PHP, costs 300,000 from `tjclanDEF.h`)

**Sub-chip appointment / release** (`ClanSubChipUpdate.php`, `ClanSubChipRelease.php`): sets `Permi=2` in `UL`.

**In-game join invitation**: The in-game join flow uses `smTRANSCODE_CLAN_SERVICE` (`0x50320C00`, `src/network/protocol/smPacket.h:397`). The server sends a `TRANS_CLAN_COMMAND_USER` (`src/network/protocol/smPacket.h:2339`) containing the inviting player's name; the invited player accepts via `SendJoinClan` / `RecvClanJoinService` in `src/network/dispatch/netplay.cpp:10572,10593`.

### 1.6 Clan Mark Images

Clan marks are BMP images stored under `bin/WebServer/htdocs/clanfiles/ClanContent/<MIconCnt>.bmp`. The embedded Apache web server at the game server IP serves these to clients on demand. The client renders the mark next to the character name. The `ReadClanInfo` / `ReadClanInfo_32X32` functions (declared in `src/game/social/clan/tjclan.h:1257`) download the BMP from the web server.

The `ClanContent/` directory ships with pre-seeded marks numbered `1000000000` through `1000000xxx`, representing the default mark library players can choose from during clan creation.

### 1.7 Clan Money (Treasury)

The clan has a treasury stored in `clandb.dbo.CL.ClanMoney`. Server-side, `SendClanMoneyToServer` (`src/network/dispatch/netplay.cpp:11700,11717`) sends requests to the data server. The async event `GAMELOG_SQL_CLANMONEY` in `src/server/DllServer.cpp:2352` dispatches to either `BillSql.ClanMoney` (regular treasury) or `BillSql.SiegeMoney` (siege-specific treasury) from `SQL.DLL`. The result is sent back to the client via `smTRANSCODE_CLANMONEY` (`0x48478A18`).

`SiegeMoney` prototype (`src/server/DllServer.cpp:238`):
```cpp
typedef __int64 (*LPFN_SiegeMoney)(char *lpszPID, char *GameLogonID, __int64 lpszSiegeMoney, int Gubun);
```
`Gubun=1` = deposit, `Gubun=2` = withdraw (UNVERIFIED — inferred from ClanMoney usage at `DllServer.cpp:2386-2390`).

---

## Part 2: Clan.DLL API Surface

`Clan.DLL` is a binary-only library loaded via `LoadLibrary("Clan")` at server startup (`src/server/DllServer.cpp:350`). All five functions are resolved with `GetProcAddress`. Source code is unavailable. The API surface, as recovered from the typedef declarations and wrapper code:

### Imported Functions

| Export Name | Typedef | Wrapper | Purpose |
|-------------|---------|---------|---------|
| `GetTicket` | `LPFN_GetTicket` → `int ()` | `bClan_GetTicket()` | Returns a session ticket integer for the connecting player. Called on login (`src/server/OnSever.cpp:27544`). |
| `ClanUserTicKet` | `LPFN_ClanUserTicket` → `int (userid, chName, IP, TicketNum, gubun)` | `bClan_UserTicket(lpPlayInfo, gubun)` | Records ticket usage. `gubun=0` = return ticket (logout); `gubun=1` = issue ticket (login). |
| `ClanUserTicKets` | `LPFN_ClanUserTicKets` → `int (userid, chName, IP, TicketNum, gubun, CharType, CharLevel)` | (same wrapper, preferred) | Extended version that also passes character class and level. |
| `ClanPointInsert` | `LPFN_ClanPointInsert` → `int (userid, chName, IP, TicketNum, Cpoint)` | `bClan_InsertPoint(lpPlayInfo, point)` | Inserts clan points for the player. Called during SOD/score events. |
| `ClanUserMarkNum` | `LPFN_ClanUserMarkNum` → `int (userid, chName)` | `bClan_GetClanMarkCode(lpPlayInfo)` | Returns the player's `ClassClan` / mark number as stored in the clan database. Used for anti-cheat cross-check (see §1.8). |

The `sCLAN_EVENT` struct (`src/server/DllServer.cpp:116`) is the internal queue element:
```cpp
struct sCLAN_EVENT {
    char szID[32];      // user account ID
    char szName[32];    // character name
    char szIP[16];      // client IP
    int  TicketNum;     // ClanTicketCode
    int  Param[8];      // context-dependent params
};
```

All calls are asynchronous — pushed to `LogEventQue` and processed in the background SQL thread, then handled in `src/server/DllServer.cpp:2280-2335`.

**`USE_NEW_SQLFUNCTIONS` path**: When compiled with `#define USE_NEW_SQLFUNCTIONS`, the server uses a `sqlClanDb` object (type not fully visible in the searched files, initialized as `sqlClanDb.Initialize(rsServerConfig.szServerName, "ClanDB")` at `src/server/OnSever.cpp:11102`) directly instead of `Clan.DLL`. The DLL path is the production path.

### 1.8 Anti-Cheat: Mark Number Cross-Check

After `bClan_GetClanMarkCode` is enqueued and `ClanUserMarkNum` returns asynchronously, `rsPLAYINFO::CallBack_ClanMarkNum(ClanMarkNum)` (`src/server/PartySever.cpp:1032`) is called:

1. Applies `GetClanCode(ClanMarkNum)` to convert the raw mark number to a clan code.
2. Compares against the `dwClanCode` already set from `ClassClan` in the save record.
3. **Mismatch** → logs a hack event (code 8870), sets `SucessCheck_ClanCode = -1`. The player's membership is treated as invalid.
4. **Match** → sets `SucessCheck_ClanCode = TRUE`, confirming `dwClanCode`.

`SucessCheck_ClanCode` is checked before dispatching siege clan skill benefits (`src/server/OnSever.cpp:34621`):
```cpp
if ( !lpPlayInfo->SucessCheck_ClanCode ) {
    bClan_GetClanMarkCode( lpPlayInfo );  // re-try if not yet verified
}
```

The check runs when a player of the owning clan enters BlessCastle field. This prevents players from forging their `ClassClan` value in a save record to claim owning-clan benefits.

---

## Part 3: Castle Siege — Bless Castle

### 3.1 `rsBLESS_CASTLE` Struct

Defined in `src/server/onserver.h:260`. One global instance `rsBlessCastle` at `src/server/OnSever.cpp:880`. **Server-authoritative.**

```cpp
struct rsBLESS_CASTLE {
    int     CastleMode;           // 0=inactive 1=active 3=ending
    DWORD   dwMasterClan;         // clan code of current owner
    int     DefenceLevel;         // 0=door intact, 1=door destroyed
    DWORD   dwLimitTime;          // (unused in active code)
    int     Counter;              // frame counter

    int     Tax;                  // current session tax rate (%)
    int     NextTax;              // tax rate set by owner for next session

    DWORD   dwBattleOverTime;     // server timestamp (ms) when battle ends
    int     SoulFountain_PotionCount;  // accumulated potions (max 1440)
    DWORD   dwSoulFountainTime;        // next potion accumulation tick
    DWORD   dwSoulFountainTime2;       // next potion dispense tick
    int     SoulFountain_LastUserCount;

    DWORD   dwStartTime;          // server timestamp (ms) when battle started
    short   TimeSec[2];           // [0]=elapsed seconds [1]=total seconds
    int     SelectedSkill;        // clan skill currently in effect

    int     Temp[10];

    smTRANS_BLESSCASTLE BlessCastleSetup;  // owner-configured setup
    rsUSER_LIST_TOP10   ClanTop10;         // live damage scoreboard
    ATTACK_DAMAGE_LIST *lpAttackDamageList; // Valhalla Tower damage tracker
    char    bCrystalSolderCount[4];  // live count of mercenary soldiers [A/B/C/unused]
    char    bCrystalTowerCount[4];   // live count of crystal towers [R/G/B/N]
    smCHAR *lpChar_ValhallaTower;    // pointer to Valhalla Tower smCHAR
    DWORD   dwScoreLogTime;          // next score log time (5 min interval)
};
```

### 3.2 `smTRANS_BLESSCASTLE` Packet / Owner Setup

Defined in `src/network/protocol/smPacket.h:1948`. Used for owner configuration (castle lord sets defenses), broadcast at `smTRANSCODE_BLESSCASTLE_INFO` (`0x503220C0`):

```cpp
struct smTRANS_BLESSCASTLE {
    smTRANS_COMMAND smTransCommand;
    int     TaxRate;              // tax rate to apply next session (0-100)
    short   Tower[12];            // 6 tower slots, each SIN_GURAD_CRISTAL_ICE/LIGHTNING/FIRE (1/2/3)
    unsigned char MercenaryNum[4]; // soldier count per group [A/B/C/unused], max MERCENARY_SOLDER_MAX=20
    int     ClanSkill;            // chosen clan skill (SIN_CLANSKILL_* bits)
    int     Price;                // unused in active code
    DWORD   dwMasterClan;         // owning clan code
    int     Temp[4];
};
```

**Crystal Tower types** (`src/game/world/events/sinSOD2.h`):
| Constant | Value | Tower Type |
|----------|-------|-----------|
| `SIN_GURAD_CRISTAL_ICE` | 1 | Ice (Blue = `snCHAR_SOUND_CASTLE_CRYSTAL_B = 0x5022`) |
| `SIN_GURAD_CRISTAL_LIGHTNING` | 2 | Lightning (Green = `snCHAR_SOUND_CASTLE_CRYSTAL_G = 0x5021`) |
| `SIN_GURAD_CRISTAL_FIRE` | 3 | Fire (Red = `snCHAR_SOUND_CASTLE_CRYSTAL_R = 0x5020`) |
| (default) | — | Neutral (White = `snCHAR_SOUND_CASTLE_CRYSTAL_N = 0x5023`) |

**Clan skills** (`src/game/world/events/sinSOD2.h`):
| Constant | Value | Client skill code |
|----------|-------|------------------|
| `SIN_CLANSKILL_ABSORB` | 1 | `SKILL_PLAY_BLESS_ABSORB = 0xA0` (damage absorption) |
| `SIN_CLANSKILL_DAMAGE` | 2 | `SKILL_PLAY_BLESS_DAMAGE = 0xA1` (damage bonus) |
| `SIN_CLANSKILL_EVASION` | 3 | `SKILL_PLAY_BLESS_EVADE = 0xA2` (evasion bonus) |

### 3.3 Siege Schedule and Start

**Configuration** in `rsServerConfig` (`src/network/protocol/smPacket.h:2528`):
- `BlessCastleMode`: 0=disabled, 1=normal weekly, 2=open league mode
- `sBlessCastle_StartTime[0]`: day-of-week (0=Sunday)
- `sBlessCastle_StartTime[1]`: hour (24h)

**Scheduling check** runs every server tick in the hourly check function (`src/server/OnSever.cpp:6052-6076`):
- At `StartTime.hour - 1`, minute 30: broadcast `srBlessCastle_LeagueMsg_04` (30-min warning)
- At `StartTime.hour - 1`: broadcast `srBlessCastle_LeagueMsg_05` (1-hour warning)
- At `StartTime.hour` (exact hour change, same day-of-week): call `rsStart_CombatCastle()`

**`rsStart_CombatCastle()`** (`src/server/OnSever.cpp:33996`):
1. If `BlessCastleMode==2`: sets `rsBlessCastleOpenLeauge.GameMode=1`, `dwEndTime = now + 120*60*1000` (120-minute league window)
2. `rsBlessCastle.CastleMode = 1`
3. `dwBattleOverTime = now + 120*60*1000` (120 minutes)
4. `dwStartTime = now`, `TimeSec[0]=0`, `TimeSec[1]=0`
5. Clears all existing castle field monsters
6. If `dwMasterClan==0` (no owner): randomizes towers (rand%3+1 for each of 6 slots) and sets max mercenaries (20/20/20/0)
7. Spawns castle entities at hardcoded coordinates from `src/server/BlessCastle.h`:
   - Door at `pCastle_Door = {34552, -25545, 680}` (BlessCastle.h:124)
   - Valhalla Tower at `pCastle_ValhallaTower = {34559, -31375, 800}` (BlessCastle.h:121)
   - 6 Crystal Towers at `pCastle_CrystalTower[]` (BlessCastle.h:109-117)
   - Mercenary soldiers A/B/C at arrays `PosMercenarySolder_A/B/C[]` (BlessCastle.h:7-105), each array holding up to 20 positions

The castle door and the crystal towers are also parents in the kill-triggered summon table `srOpenSODCrystalGuardMonster`: when one dies in field 33, `rsOpenKilledMonsterSummons()` opens 10 cursed militia, guards or royal guards (one kind, chosen at random) for a crystal tower, or 6 castle door soldiers for the door, at each guard point of `rsSOD_CRYSTAL_GUARD_MONSTER_POS` within 300 units of the dead structure, leashed to that point. See [monsters-ai.md](monsters-ai.md#kill-triggered-summons).

### 3.4 Siege Main Loop (`rsMain_CombatCastle`)

Called every server tick (`src/server/OnSever.cpp:33798`). Runs only when `CastleMode != 0`.

**Every 32 ticks** (`Counter & 0x1F == 0`):

1. Updates `TimeSec[0]` = `(now - dwStartTime) / 1000` and `TimeSec[1]` = `(dwBattleOverTime - dwStartTime) / 1000`
2. Scans all castle field monsters (`StageArea[rsCASTLE_FIELD].lpCharMonster`), counting:
   - `DoorCount` (sound code `snCHAR_SOUND_CASTLE_DOOR = 0x5010`)
   - `ValhallaTowerCount` (sound code `snCHAR_SOUND_CASTLE_TOWER_B = 0x5030`)
   - `CrystalTowerCount` (sound codes `0x5020–0x5023`); updates `bCrystalTowerCount[R/G/B/N]`
   - Mercenary soldier counts (sound codes `0x5100/0x5110/0x5120`); updates `bCrystalSolderCount[A/B/C]`
3. **Door destroyed** (`DoorCount == 0`): `DefenceLevel` advances from 0 to 1 (marks breach phase)
4. **Valhalla Tower alive with Crystal Towers**: heals Valhalla Tower to full HP
5. **Valhalla Tower alive without Crystal Towers**: attaches damage list to Valhalla Tower (it takes damage from attackers)
6. Updates `ClanTop10` scoreboard via `rsSelectDamageClanTop10`
7. **Valhalla Tower destroyed** (`ValhallaTowerCount == 0`): `rsEnd_CombatCastle(0)`, sets `dwMasterClan = GetClanCode(ClanTop10.dwUserCode[0])` (clan of top damager), saves state
8. **Time expired** (`dwBattleOverTime < now`): `rsEnd_CombatCastle(1)` (defence success — timer expired before tower falls), saves state

**CastleMode=3** (ending): waits 5 seconds (`dwBattleOverTime = now + 5000`), then calls `rsEnd_CombatCastle()` (no argument — full reset to mode 0)

The `smCOMMAND_PLAY_BELSS_CASTLE` (`0x210`) update is sent inside `smTRANSCODE_PLAY_COMMAND` packets to every player in the castle field every 32 ticks (`src/server/OnSever.cpp:9948-9964`):
```
WParam  = player object serial
LParam  = smCOMMAND_PLAY_BELSS_CASTLE (0x210)
SParam  = (CastleMode << 16) | (DefenceLevel & 0xFFFF)
EParam  = dwMasterClan
WxParam = TimeSec[0] | (TimeSec[1] << 16)  (packed as int[0])
LxParam = bCrystalSolderCount (packed as int)
SxParam = sBlessCastle_Damage[0] | (sBlessCastle_Damage[1] << 16)
```

The client unpacks this in `src/network/dispatch/netplay.cpp:1833-1884` under `case smCOMMAND_PLAY_BELSS_CASTLE`.

### 3.5 Castle Field Constant

`rsCASTLE_FIELD = 33` (`src/server/onserver.h:46`) — field/area index used throughout. Players not on this field cannot summon castle mercenaries or receive siege buffs.

### 3.6 Siege End

**`rsEnd_CombatCastle(int DefenceFlag)`** (`src/server/OnSever.cpp:34185`):
- Sets `CastleMode = 3`
- Sets `dwBattleOverTime = now + 5000` (5-second cooldown before full reset)
- If `DefenceFlag` = 1 (timer expired, defenders won): Valhalla Tower HP restored to full; other castle entities killed
- If `DefenceFlag` = 0 (attackers won): all castle entities killed

**`rsEnd_CombatCastle()`** (no argument, full reset, `src/server/OnSever.cpp:34221`):
- `CastleMode = 0`, `TimeSec[0/1] = 0`
- Zeroes out `BlessCastleSetup.MercenaryNum` and `Tower` arrays
- Frees `lpAttackDamageList`
- Removes all castle field monster entries
- Reopens fixed NPCs
- Broadcasts `srBlessCastle_LeagueMsg_03` ("siege ended" server notice)

**League mode**: If `BlessCastleOpenLeauge.GameMode` is active after a battle end, sets `dwRestartTime = now + 3*60*1000` (3 minutes); siege restarts automatically. If the restart time exceeds the league end time, the league ends.

### 3.7 Damage Scoreboard (`rsUSER_LIST_TOP10`)

The server builds a live top-10 damage ranking against the Valhalla Tower (when alive) or from `rsBlessCastle.lpAttackDamageList` (when the tower is not yet spawned). `rsSelectDamageClanTop10` (`src/server/OnSever.cpp:34488`) uses `ATTACK_DAMAGE_LIST` entries (indexed by attacking character code) to produce the ranked list; only characters whose clan is **not** the defending `dwMasterClan` are counted (attackers only).

The winner is determined as `ClanTop10.dwUserCode[0]` — the individual with most damage — and their clan becomes the new owner via `GetClanCode`.

Scoreboard is broadcast via `rsBlessCastle.ClanTop10` (code `smTRANSCODE_BLESSCASTLE_INFO`, `size = sizeof(rsUSER_LIST_TOP10)`) to all players on castle field each iteration. A score log is written every 5 minutes via `RecordBlessCastleLog`.

### 3.8 Castle Ownership and Tax

**Owner**: stored as `rsBlessCastle.dwMasterClan`. Persisted to `BlessCastle.dat` (`rsSaveCastleInfo` / `rsLoadCastleInfo` at `src/server/OnSever.cpp:34662,34681`). Loaded on server start (if castle field is active or any billing DLL is loaded).

**Tax**: `rsBlessCastle.Tax` (current) and `rsBlessCastle.NextTax` (pending). The owner sets `NextTax` via an in-game UI that sends `smTRANS_BLESSCASTLE` with `WParam=1` to the data server. The data server verifies ownership and updates both `rsBlessCastle.BlessCastleSetup.TaxRate` and `NextTax` (`src/server/OnSever.cpp:34432-34446`).

**Tax rollover** occurs when the server's local hour (`GetLocalTime`) first becomes `rsBLESSCASTLE_TAX_TIME` = 4 (04:00), a constant in `src/Server/OnSever.cpp`.

At rollover (`src/server/OnSever.cpp:6046`):
```cpp
rsBlessCastle.Tax = rsBlessCastle.NextTax;
rsBlessCastle.SelectedSkill = rsBlessCastle.BlessCastleSetup.ClanSkill;
```

**Tax collection** via `GAMELOG_SQL_SIEGETAX` event (`src/server/DllServer.cpp:2403`): reads `CurrencyLog` fields (craft money, aging money, shop money, potion shop money, force orb money, warp gate money, skill-learn money), multiplies each by `rsBlessCastle.Tax / 100` to compute the taxable portion, then calls `BillSql.SiegeMoneyTax`:
```cpp
typedef int (*LPFN_SiegeMoneyTax)(
    char *lpszClanMarkNum,  // owner clan code as string
    __int64 lpszMx,   // crafting money taxed
    __int64 lpszAg,   // aging money taxed
    __int64 lpszSh,   // shop money taxed
    __int64 lpszPo1,  // potion 1 money taxed
    __int64 lpszPo2,  // potion 2 money taxed
    __int64 lpszPo3,  // potion 3 money taxed
    __int64 lpszFo,   // force orb money taxed
    __int64 lpszWp,   // warp gate money taxed
    __int64 lpszSk,   // skill learn money taxed
    __int64 lpszTt,   // total taxed
    __int64 lpszTax   // tax rate
);
```
This function is in `SQL.DLL` (binary-only). UNVERIFIED: whether the function actually deposits funds to the owning clan's treasury or just records the log.

### 3.9 Tax Sync: Game Server ↔ Data Server

The tax values and ownership are synchronized between the game server (`OnSever.cpp`) and a "data server" (separate process) via XOR-obfuscated packets. The handshake:

**Server → Data Server** (`rsSendBlessCastleInfoToDataServer`, `src/server/OnSever.cpp:34346`):
```
code = smTRANSCODE_BLESSCASTLE_TAX (0x503220D0)
WParam = dwMasterClan ^ dwObjectSerial ^ smTRANSCODE_BLESSCASTLE_TAX
LParam = Tax ^ WParam
SParam = NextTax ^ LParam
EParam = ((SelectedSkill<<16) | (ClanSkill & 0xFFFF)) ^ SParam
ExParam = rsCheck_BlessCastleTax(lpPlayInfo, &packet)   // XOR integrity code
```

**Data Server → Game Server** (`rsRecvBlessCastleInfoFromGameServer`, `src/server/OnSever.cpp:34381`): verifies `ExParam` integrity code, then XOR-decodes to recover `Tax`, `NextTax`, `dwMasterClan`, and `ClanSkill`.

Client → data server sends current tax via `Send_GetBlessCastleTax` (`src/network/dispatch/netplay.cpp:12414`), which uses `smTRANSCODE_BLESSCASTLE_INFO` with `SParam = cSinSiege.GetTaxRate()` and `WParam=0` (query mode). If the data server's tax differs, it replies with the canonical value.

### 3.10 Clan Skill Broadcast

`rsSendBlessCastleClanSkill` (`src/server/OnSever.cpp:34615`) — called when any member of the owning clan connects to the castle field:
1. Verifies clan mark code (calls `bClan_GetClanMarkCode` if not yet verified)
2. Sends `smTRANSCODE_PROCESS_CLAN_SKILL` (`0x50320A35`) packet every 60 seconds:
   ```
   WParam = rsBlessCastle.SelectedSkill
   LParam = lpPlayInfo->dwClanCode
   EParam = rsCheck_BlessCastleClanSkill(lpPlayInfo, &packet)  // XOR integrity code
   ```
3. Client receives this and calls `chaSiege.SetClanSkill(WParam)` (`src/network/dispatch/netplay.cpp:3676`), applying the passive bonus. A `WParam` outside the three `SIN_CLANSKILL_*` values (1–3), such as the 0 sent while no skill is selected, names no skill and leaves the active continuous skills unchanged

The client also forwards this packet to the area server (`src/network/dispatch/netplay.cpp:3679-3680`).

### 3.11 Siege Items

`rsOpenSiegeCastleItem` (`src/server/OnSever.cpp:34737`) handles consumable items usable during siege:

| Item Code | Name | Effect |
|-----------|------|--------|
| `sinBI1\|sin05` | Invincibility Scroll | 30-second damage /2 (`dwSiegeItem_Scroll_Param = 2`) |
| `sinBI1\|sin06` | Critical Scroll | 60-minute critical+15% |
| `sinBI1\|sin07` | Evasion Scroll | 60-minute evasion+15% |
| `sinBC1\|sin21-23` | Life Booster (1h/3h/1d) | HP boost via `dwLifeBooster_*` |
| `sinBC1\|sin24-26` | Mana Booster (1h/3h/1d) | MP boost via `dwManaBooster_*` |
| `sinBC1\|sin27-29` | Stamina Booster (1h/3h/1d) | Stamina boost via `dwStaminaBooster_*` |

Stone effects (`dwSiegeItem_Stone1_*`, `dwSiegeItem_Stone2_*`) are tracked per-player in `rsPLAYINFO`. The active siege item effects are applied in the per-player update at `src/server/OnSever.cpp:8366-8402`.

**Anti-cheat on scroll use** (`src/server/OnSever.cpp:8399`): checks `dwSiegeItem_Scroll_Code` to determine which scroll is active before applying damage division.

### 3.12 Mercenary Soldiers (Owning Clan Only)

Castle lord can summon mercenary soldiers when:
- `CastleMode != 0` (siege active)
- Player's `dwClanCode == rsBlessCastle.dwMasterClan`
- Player is on `rsCASTLE_FIELD`

Limits (`src/server/onserver.h:254-257`):
- `srCASLTE_SOLDER_CLAN_MAX = 20` — total clan mercenaries on field at once
- `srCASLTE_SOLDER_MAX = 1` — (UNVERIFIED: may be per-player summon slot)
- `srCASLTE_SOLDER_KIND_MAX = 5` — max per type

The summoned mercenary is given `dwClanCode = rsBlessCastle.dwMasterClan` and `ClassClan = lpPlayInfo->smCharInfo.ClassClan` (`src/server/OnSever.cpp:3513,3529`), making it friendly to clan members in PvP checks.

### 3.13 Soul Fountain

When `dwMasterClan != 0` and `CastleMode == 0` (outside siege), the soul fountain accumulates 1 potion per minute up to `SoulFountain_PotionCount` max 1440 (= 24 hours of accumulation). When a clan member walks through the fountain area (`CastleSoulFountain_Area[]` bounds check), they receive one `sinPM1|sin04` item (potion) per dispatch cycle, consuming one from the count (`src/server/OnSever.cpp:34554-34611`).

### 3.14 `BLESS_CASTLE_OPEN_LEAUGE` (League Mode)

```cpp
struct BLESS_CASTLE_OPEN_LEAUGE {
    int   GameMode;       // 0=inactive 1=active
    DWORD dwStartTime;    // first battle start timestamp
    DWORD dwEndTime;      // league window end timestamp (start + 120 min)
    DWORD dwRestartTime;  // next battle restart (3 min after current ends)
};
```
Only active when `BlessCastleMode == 2`. Repeated battles occur every ~3 minutes within the 120-minute window.

---

## Part 4: Packet Reference

### Clan Packets

| Opcode Constant | Hex | Direction | Purpose |
|-----------------|-----|-----------|---------|
| `smTRANSCODE_OPEN_CLANMENU` | `0x48478A00` | S→C | Server tells client to open clan NPC menu |
| `smTRANSCODE_EFFECT_CLANMGR` | `0x48479000` | S→C | Clan manager visual effect |
| `smTRANSCODE_CLANMONEY` | `0x48478A18` | S→C | Clan treasury transaction result |
| `smTRANSCODE_CLAN_SERVICE` | `0x50320C00` | S↔C | Clan join invitation handshake (`TRANS_CLAN_COMMAND_USER`) |
| `smTRANSCODE_CLAN_UPDATE` | `0x50320C10` | S→C | Tell client to refresh clan data from web service |

### Siege Packets

| Opcode Constant | Hex | Direction | Purpose |
|-----------------|-----|-----------|---------|
| `smTRANSCODE_BLESSCASTLE_INFO` | `0x503220C0` | S↔C | Castle setup (`WParam=1`), score (`WParam=2`), tax query (`WParam=0`) |
| `smTRANSCODE_BLESSCASTLE_TAX` | `0x503220D0` | S↔DataS | Tax sync with XOR integrity (game server ↔ data server) |
| `smTRANSCODE_PROCESS_CLAN_SKILL` | `0x50320A35` | S→C | Owning clan skill broadcast (periodic, 60s) |
| `smCOMMAND_PLAY_BELSS_CASTLE` | `0x210` | S→C | In-field state update (packed into `smTRANSCODE_PLAY_COMMAND` extended) |

The `smCOMMAND_PLAY_BELSS_CASTLE` sub-command is carried inside a `smTRANS_COMMAND_EX` with `code = smTRANSCODE_PLAY_COMMAND` and `LParam = 0x210`.

---

## Part 5: `rsPLAYINFO` Clan/Siege Fields

From `src/network/protocol/smPacket.h`:

| Field | Type | Purpose |
|-------|------|---------|
| `dwClanCode` | `DWORD` | Derived clan code (from `GetClanCode(ClassClan)`); compared against `dwMasterClan` |
| `ClanTicketCode` | `int` | One-time ticket from `Clan.DLL::GetTicket()`; zero = no active session |
| `SucessCheck_ClanCode` | `int` | 0=unchecked, TRUE=verified, -1=hack detected |
| `sBlessCastle_Damage[2]` | `short[2]` | Accumulated damage [0] and kill count [1] in current siege session; reset after each broadcast |
| `dwCheck_MasterClanTime` | `DWORD` | Timestamp of last `bClan_GetClanMarkCode` async call (prevents re-call spam) |
| `CastleMaster.Flag` | `int` | Whether clan skill has been sent this session |
| `CastleMaster.dwCheckTime` | `DWORD` | Next time to re-broadcast clan skill |
| `CastleMaster.SelectSkill` | `int` | Skill code currently active |
| `dwBlessSkill_Code/Time/Param` | `DWORD` | Transient buff from clan skill |
| `dwSiegeItem_Scroll_Time/Code/Param` | `DWORD` | Active siege scroll expiry, item code, divisor |
| `dwSiegeItem_Stone1_Time/Code/Param` | `DWORD` | Active siege stone 1 (Crystal Stone) |
| `dwSiegeItem_Stone2_Time/Code/Param` | `DWORD` | Active siege stone 2 (Enhancement Stone) |

---

## Part 6: Database Schema (ClanDB)

All clan data is stored in `clandb` (SQL Server), separate from the main game database. Schema inferred from PHP scripts:

### `clandb.dbo.CL` (Clan table)
| Column | Type | Purpose |
|--------|------|---------|
| `IDX` | int PK | Auto-increment clan identifier |
| `ClanName` | varchar | Clan display name |
| `UserID` | varchar | Founder account ID |
| `ClanZang` | varchar | Current leader character name |
| `MemCnt` | int | Member count |
| `Note` | varchar | Clan description |
| `MIconCnt` | int | Mark image ID (→ `ClanContent/<MIconCnt>.bmp`) |
| `RegiDate` | date | Registration date |
| `LimitDate` | date | Expiry date (+20 years from creation) |
| `DelActive` | int | Soft-delete flag |
| `PFlag` | int | Unknown flag |
| `KFlag` | int | Unknown flag (kflag) |
| `Flag` | int | General flag |
| `NoteCnt` | int | Note count |
| `Cpoint` | int | Clan points |
| `CWin/CFail` | int | Siege win/fail counts |
| `ClanMoney` | int | Clan treasury balance |
| `CNFlag` | int | Management permission bits (`dwClanManageBit`) |
| `SiegeMoney` | int | Siege-specific treasury |

### `clandb.dbo.UL` (User-Clan link table)
| Column | Type | Purpose |
|--------|------|---------|
| `IDX` | int FK | References `CL.IDX` |
| `userid` | varchar | Account ID |
| `ChName` | varchar | Character name |
| `ClanName` | varchar | Clan name |
| `ChType` | int | Character class code |
| `ChLv` | int | Character level at join |
| `Permi` | int | Permission: 0=member, 2=sub-leader |
| `JoinDate` | date | Join date |
| `DelActive` | int | Soft-delete |
| `PFlag/KFlag` | int | Status flags |
| `MIconCnt` | int | Mark image ID (copied from CL) |

### `clandb.dbo.CT` (Ticket table)
| Column | Type | Purpose |
|--------|------|---------|
| `SNo` | int | Ticket number (issued by `GetTicket`) |
| `ChName` | varchar | Character name |
| `UserID` | varchar | Account ID |

### `clandb.dbo.LI` (Image ID counter)
| Column | Purpose |
|--------|---------|
| `ID=1` | Singleton row; `IMG` column = next available `MIconCnt` |

---

## Part 7: Edge Cases, Anti-Cheat, and Gotchas

1. **No-DLL fallback**: If `Clan.DLL` fails to load, `ClanTicketCode` remains 0. The tick verification `bClan_UserTicket` is skipped, clan functionality is degraded. Log: `UseDLL_Code` stays 0. The `USE_NEW_SQLFUNCTIONS` compile path replaces DLL calls with direct `sqlClanDb.*` calls (enabled by define; which path is active in production is UNVERIFIED from available build scripts).

2. **`ClassClan` / `dwClanCode` mismatch**: If the save record's `ClassClan` produces a `GetClanCode` value that differs from what `ClanUserMarkNum` returns from the clan DB, the player is flagged as hack code 8870 (`src/server/PartySever.cpp:1042`), `SucessCheck_ClanCode = -1`, and they will never receive owning-clan privileges. The check runs lazily on castle field entry.

3. **Siege state persistence**: `BlessCastle.dat` is a raw binary dump of the full `rsBLESS_CASTLE` struct (`sizeof(rsBLESS_CASTLE)` bytes). The struct contains pointers (`lpAttackDamageList`, `lpChar_ValhallaTower`) — these are stale after a server restart. `rsLoadCastleInfo` keeps the running process's two pointers across the read, and `rsInit_Castle` zeroes them at start. The file is also reloaded when the login server starts with the first connection (`if (!rsBlessCastle.CastleMode) rsLoadCastleInfo()`); before the pointers were kept, a file saved during a siege brought back the old process's damage-list address, and ending that siege (`rsEnd_CombatCastle`) deleted it and crashed the server shortly after the first login. `bless-castle-state-server` checks the reload. Only static fields (owner, tax, setup) are meaningfully restored.

4. **Tax rollover follows the server's local clock**: `rsBLESSCASTLE_TAX_TIME` (4) is compared with `GetLocalTime().wHour`, so the rollover hour depends on the host's time zone, not on UTC.

5. **Crystal Tower fire damage list**: `lpAttackDamageList` is heap-allocated at siege start and assigned to crystal towers for tracking per-attacker damage. When the Valhalla Tower has no crystal towers guarding it, the list is transferred to the Valhalla Tower itself (`src/server/OnSever.cpp:33958-33968`). If this pointer transfer fails (e.g., already null), the damage list is re-allocated fresh.

6. **Friendly-fire exclusion**: `src/server/OnSever.cpp:9567` skips PvP damage between players of the same `dwClanCode` on the castle field. This is the only siege-specific PvP exception.

7. **Clan mercenary `ClassClan` propagation**: Spawned mercenaries receive `ClassClan` from the summoning player (not from `dwMasterClan` directly, though those should be equal). If they diverge due to a race condition, the mercenary may not be treated as friendly by other clan members' AI checks.

8. **PHP SQL injection**: The PHP clan scripts (`claninsert.php`, `clanInsertClanWon.php`, etc.) use string interpolation in SQL queries without parameterization. All string GET parameters are injectable. The only mitigation is ticket validation (CT table check) for clan creation. **This is a known security risk** in the web tier; see `docs/web/webserver-billing.md`.

9. **`smTRANSCODE_CLAN_UPDATE` (0x50320C10)**: Server sends this when clan membership changes. Client calls `Updatecldata()` to re-fetch from web service. This is a full reload, not incremental.

10. **`sinRecvClanMoney`** (`src/network/dispatch/netplay.cpp:3947`): Triggered by `smTRANSCODE_CLANMONEY`. Displays the clan money result on the client UI.

---

## Cross-References

- **Character system** (`docs/gameplay/character-system.md`): `smCHAR_INFO::ClassClan` is a field of the central smCHAR struct; `dwClanCode` is on `rsPLAYINFO`, the server session struct.
- **Combat and damage** (`docs/gameplay/combat-damage.md`): Clan membership is checked to suppress friendly-fire; siege items modify damage through `dwSiegeItem_Scroll_Param` (divisor applied in damage calculation).
- **Maps and fields** (`docs/gameplay/maps-fields.md`): `rsCASTLE_FIELD = 33` is the unique castle area index. Castle NPC and portal logic lives there.
- **Database and SQL** (`docs/server/database-and-sql.md`): The main game database stores character stats including `ClassClan`. The clan web service uses a separate `clandb` (SQL Server) database with its own schema documented here.
- **WebServer and billing** (`docs/web/webserver-billing.md`): The XAMPP web server at `bin/WebServer/` hosts both the billing PHP scripts and the clan PHP endpoints. The `Clan.DLL` and `SQL.DLL` billing library communicate with the same SQL Server instance that backs `clandb`.
- **Items** (`docs/gameplay/items.md`): `sinBC1` and `sinBI1` item families are siege-specific consumables. Siege item codes (`sin05`–`sin29` in relevant families) map to effects via `rsOpenSiegeCastleItem`.
- **Skills** (`docs/gameplay/skills.md`): Clan skills (`SKILL_PLAY_BLESS_*`) are passive modifiers applied to all owning-clan members on the castle field; they are set by `chaSiege.SetClanSkill` on the client.
