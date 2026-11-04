# Party System & PvP

## Purpose

This document is the authoritative deep-reference for Priston Tale Classic's **party grouping system** and **player-vs-player (PvP/PK) combat rules**. It covers the full lifecycle of a party (invite → formation → EXP/loot sharing → leave/disband), every server-side packet that drives it, the exact EXP-split formulas, the zone/flag gating that enables PvP, PvP damage reduction factor, friendly-fire (lack thereof) in AoE skills, and known anti-cheat gaps that affect these systems.

Companion documents that must be read alongside this one:
- [`docs/gameplay/combat-damage.md`](combat-damage.md) — melee/skill packet flow, absorption formula, element resistance; the present doc only adds the PvP layer on top.
- [`docs/gameplay/experience-and-progression.md`](experience-and-progression.md) *(if it exists)* — solo EXP formula; the present doc adds the party modifier table.
- [`docs/gameplay/character-system.md`](character-system.md) — `smCHAR_INFO`, `rsPLAYINFO`, object serials.
- [`docs/gameplay/maps-fields.md`](maps-fields.md) — field state types (`FIELD_STATE_CASTLE`), area numbers.

---

## Key Files

| File | Lines | Role |
|------|-------|------|
| `src/server/PartySever.cpp` | 1–1058 | **Server-authoritative** party state machine: formation, join, leave, disband, EXP split, money split, chat relay, disconnect cleanup |
| `src/server/OnSever.cpp` | 18465–18548, 19674–19743, 21141–21169, 24599–24698 | Main server packet switch: routes party packets to PartySever functions; also contains the `//party` chat command that initiates invite |
| `src/server/Svr_Damge.cpp` | 704–720, 814–1168, 1173–1621, 2850–2902, 4191–4271 | **Server-authoritative** PvP damage routing: `rsSendAttackUser`, `rsSendAttackDataToUser`, `RecvRangeAttack_User`, `RecvRangeAttackUser`; PvP zone gating; damage factor `PK_POWER_DIVIDE` |
| `src/network/dispatch/netplay.cpp` | 3024–3150, 9037–9078, 4396, 3568 | **Client** packet handlers for party update, join, release, chat, potion; `SendJoinPartyUser`, `PartyButton` |
| `src/network/protocol/smPacket.h` | 941, 1282–1329, 2282–2337, 2434–2660 | `PARTY_PLAYER_MAX`, `PARTY_STATE_*`, packet structs (`TRANS_PARTY_USERS`, `TRANS_PARTY_PLAYINFO`, `TRANS_PARTY_SKILL`), `rsSERVER_CONFIG` PK fields, `rsPLAYINFO` party fields |
| `src/server/onserver.h` | 2, 46 | `LIMIT_PK_LEVEL = 20`, `rsCASTLE_FIELD = 33` |
| `smType.h` (removed; now `src/core/GameUnits.h`) | 19–22 | `fONE = 256`, `FLOATNS = 8` — fixed-point scale for position arithmetic |
| `src/game/actors/character.h` | 34–36 | `PARTY_GETTING_DIST = (18*64*18*64)`, `PARTY_GETTING_DIST2 = (17*64*17*64)` |
| `src/presentation/ui/party/HoParty.h` | 1–138 | Client-side party UI struct `hoPartyMember`, `HoParty` class |

---

## Core Party Structs and Constants

### Constants (`src/network/protocol/smPacket.h`, `src/game/actors/character.h`, `smType.h` (removed; now `src/core/GameUnits.h`))

| Name | Value | Meaning |
|------|-------|---------|
| `PARTY_PLAYER_MAX` | `6` | Maximum slots in the party array (master + up to 5 members) |
| `PARTY_STATE_NONE` | `0` | Player is not in a party |
| `PARTY_STATE_MASTER` | `1` | Player is the party leader (owns the `lpPartyPlayers[]` array) |
| `PARTY_STATE_MEMBER` | `2` | Player is a non-leader party member |
| `PARTY_GETTING_DIST` | `(18*64)² = 1,327,104` | Maximum squared distance (in fixed-point integer world units, post `>> FLOATNS`) for a member to receive EXP and money from a kill; members beyond this range receive 0 |
| `PARTY_GETTING_DIST2` | `(17*64)² = 1,183,744` | Display-only threshold used client-side for UI distance warnings |
| `fONE` | `256` | Fixed-point scale: 1 world unit = 256 position units |
| `FLOATNS` | `8` | Right-shift to convert fixed-point to integer: `int_dist = (pos_a - pos_b) >> 8` |

### `rsPLAYINFO` Party Fields (`src/network/protocol/smPacket.h:1282–1329`, server-side struct)

| Field | Type | Meaning |
|-------|------|---------|
| `PartyUpdateFlag` | `DWORD` | Dirty bit; incremented on position change when master; triggers `UpdatePartyPlayInfo()` |
| `dwPartyInfo` | `DWORD` | Role in party: 0=none, 1=master, 2=member |
| `lpPartyMaster` | `rsPLAYINFO *` | Pointer to the leader's `rsPLAYINFO`; for the master, points to itself |
| `PartyMasterObjectCode` | `DWORD` | Cached object serial of the master |
| `lpPartyPlayers[PARTY_PLAYER_MAX]` | `rsPLAYINFO *[6]` | **Only valid on the master's struct**; slots 0–5 holding all party members including the master |
| `dwPartyObjectCode[PARTY_PLAYER_MAX]` | `DWORD[6]` | Object serials parallel to `lpPartyPlayers[]` |
| `PartyLevelAverage` | `DWORD` | Average level of all current members; recomputed in `UpdatePartyPlayer` and `UpdatePartyPlayInfo` |
| `PartyUserCount` | `int` | Count of occupied slots; recomputed alongside `PartyLevelAverage` |

**Note**: The party state is maintained **only in memory** on the server. There is no party table in the database; the party collapses when any member disconnects or re-logs.

### `_PARTY_USER` — One-member record inside `TRANS_PARTY_USERS` (`src/network/protocol/smPacket.h:2287`)

| Field | Type | Meaning |
|-------|------|---------|
| `szName[32]` | `char` | Character name |
| `szModelName[64]` | `char` | Primary model path |
| `szModelName2[64]` | `char` | Secondary model path |
| `dwObjectSerial` | `DWORD` | Unique object serial |
| `Level` | `DWORD` | Character level |
| `Life[2]` | `int[2]` | Current / max HP |
| `x`, `z` | `int` | World position (fixed-point) |

### `TRANS_PARTY_USERS` — S→C full party snapshot (`src/network/protocol/smPacket.h:2298`)

```
struct TRANS_PARTY_USERS {
    int     size, code;       // code = smTRANSCODE_PARTY_UPDATE (0x484700A0)
    DWORD   dwObjectSerial;   // master's serial
    DWORD   dwTemp[8];
    int     PartyUserCount;
    _PARTY_USER PartyUser[PARTY_PLAYER_MAX];
};
```
Actual packet size is trimmed to `sizeof(TRANS_PARTY_USERS) - ((PARTY_PLAYER_MAX - cnt2) * sizeof(_PARTY_USER))` so unused trailing slots are not sent (`src/server/PartySever.cpp:285`).

The client reader (`network/dispatch/netplay.cpp`, `smTRANSCODE_PARTY_UPDATE`)
clamps `PartyUserCount` to `0..PARTY_PLAYER_MAX` before filling the six-entry
party window arrays and before storing the member count. Life percent is
`Life[0]*100/Life[1]` computed in 64 bits (`LifeShare`), or 0 when `Life[1]` is 0. Names are copied up to the
32-byte field even without a terminator, and each model path up to 63 bytes, so
the local `hoPartyMember` strings are always terminated.

### `TRANS_PARTY_PLAYINFO` — S→C incremental HP/pos update (`src/network/protocol/smPacket.h:2316`)

```
struct TRANS_PARTY_PLAYINFO {
    int     size, code;   // code = smTRANSCODE_PARTY_PLAYUPDATE (0x484700A3)
    DWORD   dwObjectSerial;
    DWORD   dwTemp;
    int     PartyUserCount;
    _PARTY_PLAYINFO PlayInfo[PARTY_PLAYER_MAX];  // dwObjectSerial, Level, Life[2], x, z
};
```
Sent at every `smTRANSCODE_POSITION` tick from the master's client (`src/network/dispatch/netplay.cpp:3118–3126`).
The client reader applies the same `0..PARTY_PLAYER_MAX` count clamp and zero-max-life rule.

### `TRANS_PARTY_SKILL` — Party-wide skill broadcast (`src/network/protocol/smPacket.h:2327`)

```
struct TRANS_PARTY_SKILL {
    int  size, code;  // code = smTRANSCODE_PARTY_SKILL (0x50320A00)
    DWORD dwSkillCode;
    int   Point, wParam, lParam, sParam, eParam;
    int   PartyCount;
    DWORD dwPartyUser[8];
};
```
Handled server-side by `rsRecvSkillPartyUser` (`src/server/OnSever.cpp:25252–25254`); forwards the skill effect to listed party members.

---

## Party Formation

### Invite Flow

The invite is triggered by the chat command `//party <targetName>` on the client, which sends no special packet — it is parsed by the server inside the chat handler (`src/server/OnSever.cpp:18465`).

**Server-side validation before sending invite** (`src/server/OnSever.cpp:18468–18546`):

1. `rsServerConfig.DisableParty != 0` → return immediately; party is globally disabled (`src/server/OnSever.cpp:18473`).
2. Both players must be online (found by `FindUserFromName`).
3. If the **inviter is in a party** (`dwPartyInfo == PARTY_STATE_MEMBER`), the invite request is forwarded to the **party master** via `smTRANSCODE_PARTY_REQUEST`.
4. **Level difference check**: `abs(Level1 - Level2) < 15` where `Level1`/`Level2` are each player's level (or party average level if in a party). If difference ≥ 15, invite fails with a message (`srMsg_006`) (`src/server/OnSever.cpp:18494`). This was widened from 10 to 15 in a later revision (comment: "장별 - 파티 가입 레벨 제한 10 → 15").
5. If the target is not in any party and has no pending request, the `smTRANSCODE_PARTY_REQUEST` packet is sent to the **target** client.

**Packet to target** (`src/server/OnSever.cpp:18477–18511`):
```
smTRANS_CHAR_COMMAND {
    code   = smTRANSCODE_PARTY_REQUEST (0x484700A1)
    WParam = inviter's dwObjectSerial
    szName = inviter's character name
}
```

**Client receives** `smTRANSCODE_PARTY_REQUEST` (`src/network/dispatch/netplay.cpp:3024–3030`):
Calls `SetInterfaceParty(szName, WParam)` to show the accept/decline dialog (only if warehouse is not open).

### Accept / Join

When the target accepts, the client sends `smTRANSCODE_PARTY_JOIN` with `WParam = inviter's dwObjectSerial` (`SendJoinPartyUser`, `src/network/dispatch/netplay.cpp`).

The server only honours a join that answers a request it sent: each `PARTY_REQUEST` records its `WParam` on the recipient (`rsPLAYINFO::dwPartyInviteSerial`; the party master when a member recommended someone), and `rsAcceptsPartyJoin` requires the `PARTY_JOIN` to name that serial and consumes it. The client shows only the latest request, so only the latest is kept. Without this, any client could join a stranger's party (sharing its experience) or pull a stranger into its own by serial.

**Server handler** (`src/Server/OnSever.cpp`):

```
case smTRANSCODE_PARTY_JOIN:
    if (!rsAcceptsPartyJoin(lpPlayInfo, lpTransCommand->WParam)) break;
    lpPlayInfo2 = srFindUserFromSerial(lpTransCommand->WParam);
    if (lpPlayInfo2) {
        if (lpPlayInfo2->lpPartyMaster) {
            // Inviter is already in a party; acceptor joins that party
            lpPlayInfo->JoinParty(lpPlayInfo2->lpPartyMaster);
        } else {
            if (lpPlayInfo->lpPartyMaster) {
                // Acceptor is already in a party; inviter joins acceptor's party
                lpPlayInfo2->JoinParty(lpPlayInfo->lpPartyMaster);
            } else {
                // Neither is in a party; create new party with inviter as master
                lpPlayInfo2->CreateParty(lpPlayInfo);
            }
        }
    }
```

### `CreateParty(lpPlayInfo)` (`src/server/PartySever.cpp:111–138`)

Called on the inviter (`lpPlayInfo2` above). Sets:
- `lpPartyPlayers[0] = this` (master)
- `lpPartyPlayers[1] = lpPlayInfo` (first member)
- `dwPartyInfo = PARTY_STATE_MASTER` on master
- `dwPartyInfo = PARTY_STATE_MEMBER` on new member
- `lpPartyMaster = this` on both

Then calls `UpdatePartyPlayer()` to broadcast the full roster snapshot.

### `JoinPartyPlayer(lpPlayInfo)` (`src/server/PartySever.cpp:141–164`)

Called on the master. Scans `lpPartyPlayers[]` for the first `NULL` slot and inserts the new member. Returns `FALSE` if already present or no empty slot. On success, calls `UpdatePartyPlayer()`.

**Full party (all 6 slots filled)**: `JoinPartyPlayer` returns `FALSE` — the invite silently fails at the server level (message `srMsg_004`).

### `UpdatePartyPlayer()` (`src/server/PartySever.cpp:237–295`)

Serialises the entire current roster into `TRANS_PARTY_USERS` and broadcasts to every connected member. Also recomputes `PartyUserCount` and `PartyLevelAverage = SUM(levels) / count` (integer division).

---

## Party Leave, Kick, and Disband

### PARTY_COMMAND packet (`smTRANSCODE_PARTY_COMMAND = 0x484700A5`)

Sent by the client UI (`src/network/dispatch/netplay.cpp:9068`, `PartyButton` function) or via chat commands on the server. The `LParam` field selects the operation:

| `LParam` | Operation | Server function | Notes |
|----------|-----------|-----------------|-------|
| `0` | Transfer leadership | `LeavePartyMaster(lpPlayInfo2)` | Caller must be master; `WParam` = target new master's serial |
| `1` | Disband party | `ReleaseParty()` | Caller must be master (or the check silently fails) |
| `2` | Kick member | `lpPlayInfo2->SecedeParty()` | Caller must be master; `WParam` = target's serial |
| `3` | Leave party (self) | `lpPlayInfo->SecedeParty()` | Any member |

Non-master clients are blocked from commands 0–2 client-side (`src/network/dispatch/netplay.cpp:9073`): `if (Button < 3 && InterfaceParty.PartyMember[0].ChrCode != lpCurPlayer->dwObjectSerial) return FALSE`.

### `SecedeParty()` (`src/server/PartySever.cpp:774–811`)

1. If the leaver **is the master**, calls `LeavePartyMaster(0)` first to hand off leadership to any remaining member.
2. If after the handoff `PartyUserCount <= 2`, calls the (now-new) master's `ReleaseParty()` — parties dissolve when fewer than 2 members would remain.
3. Otherwise calls `lpPartyMaster->DeletePartyPlayer(this)`.

### `DeletePartyPlayer(lpPlayInfo)` (`src/server/PartySever.cpp:167–195`)

Clears the slot, sets the removed player's `dwPartyInfo = PARTY_STATE_NONE`, `lpPartyMaster = NULL`. Sends `smTRANSCODE_PARTY_RELEASE` to the removed player only. Calls `UpdatePartyPlayer()` to push the new roster to remaining members.

### `ReleaseParty()` (`src/server/PartySever.cpp:708–742`)

Only callable by the master (`lpPartyMaster == this`). Sends `smTRANSCODE_PARTY_RELEASE` to every member, clears all slots, sets all members' `dwPartyInfo = PARTY_STATE_NONE`. Sends a broadcast message first via `SendPartyMessage(srPartyMsg2, 2)`.

### `LeavePartyMaster(lpPlayInfo)` (`src/server/PartySever.cpp:654–705`)

Only callable by the master; sets the caller's state to `PARTY_STATE_MEMBER`. Finds the target (or the first non-master if `lpPlayInfo == NULL`). Copies `lpPartyPlayers[]` and `dwPartyObjectCode[]` to the new master's struct, reassigns `lpPartyMaster` pointers for all members. Calls the new master's `UpdatePartyPlayer()` and sends a broadcast message `srPartyMsg1` ("Has become party leader: <name>").

### Disconnect cleanup: `DisconnectPartyUser()` (`src/server/PartySever.cpp:818–854`)

Called automatically when a member's socket closes. If the disconnecting player was the master, calls `LeavePartyMaster(0)` first. Broadcasts the departure message. If `PartyUserCount <= 2`, disbands; otherwise removes the slot. The disconnected player's `lpPartyMaster` pointer is **preserved** in the local variable `pMaster` for reference after removal (implementation detail; the player object is about to be freed).

---

## Party Chat

**Packet**: `smTRANSCODE_PARTY_CHATMSG (0x48471015)`.

**Server handler** (`src/server/OnSever.cpp:21141–21169`):
- Copies the raw string from the socket buffer into `lpPlayInfo->szChatMessage`.
- Truncates to 70 double-byte characters (EUC-KR aware: counts continuation bytes).
- Calls `lpPlayInfo->lpPartyMaster->PartyChatting(lpPlayInfo)`.

**`PartyChatting(lpPlayInfo)`** (`src/server/PartySever.cpp:627–650`):
Sends a `TRANS_CHATMESSAGE` packet with `dwIP = 4` (party chat colour flag) and `dwObjectSerial = lpPlayInfo->dwObjectSerial` to every member in the party **except the sender**.

**System party messages** (`SendPartyMessage`): Sent as `smTRANSCODE_WHISPERMESSAGE` with `dwIP = dwCode` (2 = system notification). Sent by `ReleaseParty`, `LeavePartyMaster`, `JoinParty`, `SecedeParty`, `DisconnectPartyUser`.

---

## EXP Sharing

EXP sharing is fully **server-authoritative** and is processed in `rsPLAYINFO::GetPartyExp` (`src/Server/PartySever.cpp:475–575`). All EXP values in it (`Exp`, `PartyExp[2]`, `TRANS_ADD_EXP::Exp`) are `std::int64_t`, matching `smCHAR_MONSTER_INFO::GetExp` and `srGetTotalExp()`, so monster values above `INT_MAX` and the percentage products cannot overflow.

### When it runs

In `rsOpen_MonsterItemExp()` (`src/Server/OnSever.cpp:9118–9125`), when a monster is killed and the killing player (`lprsPlayInfo`) has `dwPartyInfo != 0`, the master's `GetPartyExp` is called. If the master pointer is null or `GetPartyExp` returns `FALSE` (caller is not the master, master has no socket, or the killer was not found in `lpPartyPlayers[]`), the killer's party state is silently cleared (`dwPartyInfo = PARTY_STATE_NONE`, `lpPartyMaster = NULL`) and no EXP is sent for that kill.

### Step 1 — Base EXP with level-difference penalty

```c
Exp = srGetTotalExp( lpChar->smMonsterInfo.GetExp,
                     lpChar->smCharInfo.Level - PartyLevelAverage );
// std::int64_t srGetTotalExp(std::int64_t Exp, int Level) — src/Server/OnSever.cpp:8337
// src/Server/PartySever.cpp:491
```

The `srGetTotalExp` function (defined `src/Server/OnSever.cpp:8337`, forward-declared in `PartySever.cpp` with the same `std::int64_t` signature) adjusts the raw monster EXP based on the absolute level difference between the **monster's level** and the **party's average level** (`Exp`, `(Exp*85)/100`, `(Exp*70)/100`, `(Exp*55)/100`, all in 64-bit arithmetic):

| `|Level difference|` | EXP multiplier |
|--------------------|----------------|
| ≤ 10 | 100% |
| 11–20 | 85% |
| 21–30 | 70% |
| > 30 | 55% |

Note: The difference fed is `lpChar->smCharInfo.Level - PartyLevelAverage` (signed), but `abs()` is taken inside `srGetTotalExp`.

### Step 2 — Party-size split multiplier

The `PartyExpTable` (`src/server/PartySever.cpp:450–459`) defines how the base EXP is divided:

```c
int PartyExpTable[8][2] = {
    { 100,  0  },   // 1-member: killer gets 100%, others get 0%
    {  65, 65  },   // 2-member: killer 65%, other 65%  → total 130%
    {  50, 50  },   // 3-member: killer 50%, others 50% → total 150%
    {  45, 45  },   // 4-member:                         → total 180%
    {  40, 40  },   // 5-member:                         → total 200%
    {  37, 37  },   // 6-member:                         → total 222%
    {  22, 21  },   // (unused slots — PARTY_PLAYER_MAX=6 so index 6,7 never reached)
    {  20, 20  }
};
```

- Index `[PartyUserCount - 1][0]` → killer's share percentage.
- Index `[PartyUserCount - 1][1]` → each other member's share percentage.

```c
PartyExp[0] = (Exp * PartyExpTable[PartyUserCount-1][0]) / 100;  // killer      (int64)
PartyExp[1] = (Exp * PartyExpTable[PartyUserCount-1][1]) / 100;  // non-killers (int64)
// src/Server/PartySever.cpp:493–494
```

### Step 3 — Distance check for non-killer members

For each non-killing member, the squared XZ distance from the **killer** is computed:

```c
x = (lpPlayInfo->Position.x - lpPartyPlayers[cnt]->Position.x) >> FLOATNS;
z = (lpPlayInfo->Position.z - lpPartyPlayers[cnt]->Position.z) >> FLOATNS;
dist = x*x + z*z;
if (dist < PARTY_GETTING_DIST)   // (18*64)^2 = 1,327,104
    TransAddExp.Exp = PartyExp[1];
else
    TransAddExp.Exp = 0;         // no EXP if too far
// src/Server/PartySever.cpp:507–513
```

The killer always gets `PartyExp[0]` regardless of distance (the `lpPartyPlayers[cnt] == lpPlayInfo` branch at line 500). When the resulting amount is 0 (out of range, or a 0% share) the member is skipped entirely: no bonus is computed, `spEXP_Out` is unchanged and no packet is sent.

### Step 4 — Premium and bonus multipliers (additive)

After the distance check, several `ExpUp` bonuses are applied additively:

| Source | `ExpUp` bonus | Condition |
|--------|---------------|-----------|
| `PRIME_ITEM_PACKAGE_NONE` | +30% | Premium active |
| `PRIME_ITEM_PACKAGE_BRONZE` | +10% | Bronze premium |
| `PRIME_ITEM_PACKAGE_SILVER` | +20% | Silver premium |
| `PRIME_ITEM_PACKAGE_GOLD` | +30% | Gold premium |
| `PRIME_ITEM_PACKAGE_ULTRA` | +50% | Ultra premium |
| `PRIME_ITEM_PACKAGE_NONE_50_EXPUP` | +50% | Special 50% EXP ticket |
| `PRIME_ITEM_PACKAGE_NONE_100_EXPUP` | +100% | Special 100% EXP ticket |
| PC-bang (`Bl_RNo > 0`) | +20% | Internet-cafe bonus |
| Phoenix pet (`dwTime_PrimeItem_PhenixPet > tServerTime`) | +20% | Until the pet's time runs out |

Total bonus applied:
```c
TransAddExp.Exp += (TransAddExp.Exp * ExpUp) / 100;   // int64
// src/Server/PartySever.cpp:558–561
```

If `rsServerConfig.ExpGameTimeMode` is set, EXP is also scaled by the member's session play-time ratio from `rsGetExp_GameTime()` (100 / 50 / 0 %) before the `ExpUp` bonus (`src/Server/PartySever.cpp:554–556`).

### Step 5 — Anti-cheat watermark

```c
lpPartyPlayers[cnt]->spEXP_Out += TransAddExp.Exp;
TransAddExp.Protect    = GetAddExpProtectCode( TransAddExp.Exp , TransAddExp.dwObjectSerial );
TransAddExp.ExpOutCode = TransAddExp.Protect ^ lpPartyPlayers[cnt]->spEXP_Out;
lpPartyPlayers[cnt]->lpsmSock->Send2( (char *)&TransAddExp , TransAddExp.size , TRUE );
// src/Server/PartySever.cpp:563–567
```
`spEXP_Out` (`std::int64_t`) is a running total of EXP this game server has sent to each player; `ExpOutCode` carries the recipient's total **after** this award, XORed with `Protect`. `GetAddExpProtectCode(exp, serial)` = `(uint64(exp)*3 + uint64(serial)*13)*2002` modulo 2^64. The client stores `Protect`/`ExpOutCode` in its `sSERVER_EXP` slot and reports them back in `smTRANSCODE_CHECK_EXPMONEY`, where `rsCheckTotalExpMoney()` compares them with `spEXP_Out` to detect EXP duplication hacks (see [experience-and-progression.md](experience-and-progression.md#anti-cheat-and-integrity-checks)).

### Packets sent

All awards use the 40-byte `TRANS_ADD_EXP` (`src/network/protocol/smPacket.h`), one value-initialised instance reused across members:

| Offset | Field | Type | Value |
|---|---|---|---|
| 0 | `size` | `int` | 40 |
| 4 | `code` | `int` | `smTRANSCODE_ADDEXP (0x48470031)` for the killer, `smTRANSCODE_ADDEXP_PARTY (0x48470029)` for other members |
| 8 | `dwObjectSerial` | `DWORD` | Killed monster's `dwObjectSerial` (all recipients) |
| 12 | `Reserved` | `int` | 0 |
| 16 | `Exp` | `std::int64_t` | `PartyExp[0]` (killer) or `PartyExp[1]` (in-range member) after time ratio and bonus |
| 24 | `Protect` | `std::int64_t` | `GetAddExpProtectCode(Exp, dwObjectSerial)` |
| 32 | `ExpOutCode` | `std::int64_t` | `Protect ^ recipient.spEXP_Out` |

Clients apply both codes through the same handler (size, monster lookup, `RecvExp`, `Protect` checks, then `AddExp`); only `smTRANSCODE_ADDEXP` additionally calls `CheckChangeJob3QuestItem()`.

---

## Money (Gold) Sharing

`GetPartyMoney(lpDefItemInfo, lpPlayInfo)` (`src/server/PartySever.cpp:565–625`) follows the same structure as EXP sharing. It runs when a party member picks up gold a monster dropped (`STG_ITEMS::BeginMode`), at any amount, or gold a player threw down below 10,000.

```c
PartyMoney[1] = lpDefItemInfo->Money / PartyUserCount;            // per non-killer
PartyMoney[0] = PartyMoney[1] + (lpDefItemInfo->Money % PartyUserCount);  // killer (gets remainder)
// src/server/PartySever.cpp:575–576
```

- No percentage bonus — money is divided equally; the killer receives the integer remainder.
- Non-killer range check: same `PARTY_GETTING_DIST` (`src/server/PartySever.cpp:598`).
- Members out of range receive `TransItemInfo.Item.Money = 0` and no packet is sent.
- Each sent packet is a `TRANS_ITEMINFO` with `code = smTRANSCODE_PUTITEM`.
- An anti-cheat rolling counter `spMoney_Out` is used (`src/server/PartySever.cpp:609–615`).

**Item drops** are **not** shared; only the player who picks up the item receives it. The config flag `rsServerConfig.Enable_PartyItem` controls whether party members can see items dropped by the party — this is a client display option only, not a loot distribution mechanism.

---

## Party HP/Position Update Cycle

Whenever a player's position packet (`smTRANSCODE_POSITION`) arrives, if they are the party master the server increments `PartyUpdateFlag` and calls `UpdatePartyPlayInfo()` immediately (`src/server/OnSever.cpp:21214–21220`):

```c
if (lpPlayInfo->lpPartyMaster && rsServerConfig.AreaServer.IP_Count > 0) {
    if (lpPlayInfo->dwPartyInfo == PARTY_STATE_MASTER) {
        lpPlayInfo->lpPartyMaster->PartyUpdateFlag++;
        lpPlayInfo->UpdatePartyPlayInfo();
    }
}
```

`UpdatePartyPlayInfo()` (`src/server/PartySever.cpp:316–368`) broadcasts `TRANS_PARTY_PLAYINFO` (code `smTRANSCODE_PARTY_PLAYUPDATE`) to all members with current level, HP, and XZ position. This also recomputes `PartyLevelAverage`.

On the client side, `smTRANSCODE_PARTY_PLAYUPDATE` triggers: if the first member in the update is `lpCurPlayer`, the client re-forwards the packet to any linked area servers (`src/network/dispatch/netplay.cpp:3118–3126`).

---

## Incremental Party Update Rate

`PLAYSERVER_SENDCOUNTER = (70 * 1) = 70` ticks per second (1 second) is the server tick interval hint (`src/game/actors/character.h:51`). Party position/HP updates are driven by `smTRANSCODE_POSITION` packets from the client, not on a fixed timer.

---

## PvP / PK System

### Authority

PvP is **server-authoritative**. The client never applies PvP damage locally; it only sends the attack packet. The server computes reduced damage and pushes `TRANS_ATTACKDATA` to the target.

### Character State Field

`smCHAR_INFO.State` (`src/network/protocol/smPacket.h:500–502, 654`) distinguishes entity types:

| `State` value | Constant | Meaning |
|---------------|----------|---------|
| `0` | `smCHAR_STATE_NPC` | NPC / monster (non-aggressive) |
| `1` | `smCHAR_STATE_ENEMY` | Monster (hostile, targetable by normal attacks) |
| `0x80` | `smCHAR_STATE_USER` | Player character |

In `rsRecvAttackData_Old` (`src/server/Svr_Damge.cpp:128`):
```c
if (!lpChar || lpChar->smCharInfo.State != smCHAR_STATE_NPC) {
    lpPlayInfo->AttackCount++;
}
```
The `else` branch at line 704 handles the case where `lpChar == NULL` or the target is a player — i.e., the single-target melee path for PvP.

### PvP Enable Conditions

**Three modes** are implemented, controlled by `rsSERVER_CONFIG` (`src/network/protocol/smPacket.h:2464, 2627, 2629`):

#### Mode 1 — Global PK enabled (`Enable_PK != 0`)

PvP is allowed everywhere once `Enable_PK` is non-zero. All subsequent PvP checks pass.

#### Mode 2 — Single PK field (`Enable_PKField`)

PvP is only allowed in the field area numbered `Enable_PKField` (`src/server/Svr_Damge.cpp:836`). Also the Bless Castle area (`FIELD_STATE_CASTLE`, area `33 = rsCASTLE_FIELD`) allows PvP on the combat side of `CastleBattleZone_LineZ`.

#### Mode 3 — Range of PK fields (`Enable_PKField_All`)

When this flag is set, PvP is valid for areas 11–34 (inclusive) if `Enable_PK` is also set (`src/server/Svr_Damge.cpp:824–828`):
```c
if (!rsServerConfig.Enable_PK || lpPlayInfo->Position.Area < 11 && lpPlayInfo->Position.Area > 34)
    return FALSE;
```
Note: the operator precedence here is `(< 11) && (> 34)` — a logical error; in practice it never evaluates true (no number is simultaneously < 11 AND > 34). This means in `Enable_PKField_All` mode with `Enable_PK` set, PvP is allowed in all areas (condition fails to exclude any area). This is a **known bug** in the original code.

#### Bless Castle override

```c
if (rsServerConfig.BlessCastleMode == 2 && !lpPlayInfo->AdminMode) return FALSE;
// (non-PKField mode) ...
if (rsServerConfig.BlessCastleMode == 2 && !lpPlayInfo->AdminMode
    && lpPlayInfo->Position.Area != rsServerConfig.Enable_PKField) return FALSE;
// src/server/Svr_Damge.cpp:830, 839
```
When castle siege is in mode 2 (preparation/cooldown), PvP is blocked for normal players.

### Level Gate

`LIMIT_PK_LEVEL = 20` (`src/server/onserver.h:2`).

In `rsRecvAttackData_Old`, the melee PvP path:
```c
if (lpPlayInfo->AdminMode ||
    (lpPlayInfo->smCharInfo.Level > LIMIT_PK_LEVEL &&
     lpPlayInfo2->smCharInfo.Level > LIMIT_PK_LEVEL)) {
    rsSendAttackUser(...);
}
// src/server/Svr_Damge.cpp:711–716
```
Both the attacker **and** the target must be level > 20 for melee PvP to occur (or the attacker must be an admin). Note: The comment says "PK prohibited if level 10 or below" but the constant is now 20.

In `RecvRangeAttackUser` (old-format AoE path, `src/server/Svr_Damge.cpp:2856–2858`):
```c
if (!rsServerConfig.Enable_PK) return FALSE;
if (lpPlayInfo->smCharInfo.Level <= LIMIT_PK_LEVEL) return FALSE;
```
Only the **attacker** must be level > 20; the target's level is checked per-target at line 2869:
```c
rsPlayInfo[cnt2].smCharInfo.Level > LIMIT_PK_LEVEL
```

### PvP Damage Reduction Factor

**All** player-targeting PvP damage paths divide the damage by `PK_POWER_DIVIDE = 5` before sending to the target:

```c
#define PK_POWER_DIVIDE  5   // src/server/Svr_Damge.cpp:30

// Melee single-target (old format):
rsSendAttackUser(lpPlayInfo, lpPlayInfo2, lpTransAttackData->Power / PK_POWER_DIVIDE, 0x80);
// src/server/Svr_Damge.cpp:716

// New-format single-target (rsSendAttackDataToUser):
return rsSendAttackUser(lpPlayInfo, lpPlayInfo2, lpTransAttackData->Power / PK_POWER_DIVIDE, 0x80, Param1, Param2);
// src/server/Svr_Damge.cpp:4270

// AoE PvP (RecvRangeAttack_User, most AttackState cases):
rsSendAttackUser(lpPlayInfo, lpCharInfo, pow / PK_POWER_DIVIDE, 0x80);
// src/server/Svr_Damge.cpp:1429

// AoE stun/slow skills (RecvRangeAttack_User, AttackState 2 and 5):
rsSendAttackUser(lpPlayInfo, lpCharInfo, lpTransSkilAttackData->Power / PK_POWER_DIVIDE, 0x80, ...);
// src/server/Svr_Damge.cpp:1476, 1493, 1569
```

**Exception — old `RecvRangeAttackUser` path** (`src/server/Svr_Damge.cpp:2882`): This older code path (called from `rsRecvRangeAttackUserData_Old`) sends the **full power** without `PK_POWER_DIVIDE`:
```c
TransAttackData.Power = lpTransSkilAttackData->Power;
rsPlayInfo[cnt2].lpsmSock->Send2((char *)&TransAttackData, ...);
```
No division by 5 is applied here. This is a **discrepancy** compared to the new path — UNVERIFIED whether this path is actually reachable in normal gameplay (the `_Old` functions appear to be legacy paths guarded by `#ifdef _W_SERVER` and may not be the primary dispatch route in the shipping server build).

The `rsSendAttackUser` function (`src/server/Svr_Damge.cpp:814`) applies further per-target modifiers after the divide-by-5:
- Siege scroll evasion (random chance to dodge).
- Skill-based absorption reductions (`dwSkill_MetalArmor_Param`, `dwSkill_VirtualLife_Param`, `dwSkill_EnergyShield_Param`, `dwSkill_Compulsion_Param`, `dwSkill_Berserker_Param`, `dwSkill_GodlyShied_Param`).
- Skill-based evasion rolls (`Vague`, `HallOfValhalla`, `SummonMuspell`).
- Siege item stone damage bonus.

The final `TRANS_ATTACKDATA` packet sent to the target has `AttackState = 0x80`.

### `rsSendAttackDataToUser` — New-format single-target PvP

`src/server/Svr_Damge.cpp:4191`. This is the new-style dispatcher that also handles elemental resistance application for the defender **before** dividing by `PK_POWER_DIVIDE`:

```c
int regs = (lpTransAttackData->AttackState >> 16) & 0xF;
if (regs && regs < sITEMINFO_NONE) {
    // apply defender's resistance to the elemental portion
    len = lpPlayInfo2->smCharInfo.Resistance[regs-1];
    lpTransAttackData->Power -= (cnt * len) / 100;
}
// ... then:
return rsSendAttackUser(lpPlayInfo, lpPlayInfo2,
    lpTransAttackData->Power / PK_POWER_DIVIDE, 0x80, Param1, Param2);
// src/server/Svr_Damge.cpp:4270
```

### AoE PvP: `RecvRangeAttack_User`

`src/server/Svr_Damge.cpp:1173`. Called for new-format area skills that may hit other players.

**Zone gate before calling** (`src/server/Svr_Damge.cpp:5451–5471`):
```c
if (Enable_PKField_All) {
    if (Enable_PK || (Area < 11 && Area > 34))  // see bug note above
        RecvRangeAttack_User(...);
} else {
    if (Enable_PK || Area == rsCASTLE_FIELD || Area == Enable_PKField)
        RecvRangeAttack_User(...);
}
```

**Inside `RecvRangeAttack_User`**:
1. Checks attacker is not in hide mode.
2. Checks attacker position is within 300 units of the skill origin (`rsCheckAttackRange`, `src/server/Svr_Damge.cpp:1212`).
3. Iterates `rsPlayInfo[0..CONNECTMAX-1]` (up to 4096 connected players).
4. For each slot with `lpsmSock && smCharInfo.State` non-zero (any player), checks if the serial matches one of `lpTransSkilAttackData->dwTarObjectSerial[0..TargetCount-1]`.
5. **There is no check** whether the matching player is in the same party as the attacker. A party member's serial in the client-submitted target list will be processed as a valid PvP hit.
6. Applies elemental resistance, skill-type bonuses, then calls `rsSendAttackUser(... pow / PK_POWER_DIVIDE ...)`.

**Roar (`AttackState == 2`) is excluded**: `src/server/Svr_Damge.cpp:2861`:
```c
if ((lpTransSkilAttackData->AttackState & 0xFFFF) == 2)
    return FALSE;
```

### Clan-Same-Party Check in `rsSendTransSkillAttack` (Monster→Player Path)

Note for contrast: in `rsSendTransSkillAttack` (`src/server/OnSever.cpp:8343`), before a monster attacks a player, same-clan code is checked:
```c
if (lpChar->dwClanCode && lpChar->dwClanCode == lpPlayInfo->dwClanCode)
    return NULL;
```
This prevents monsters from attacking players in the same clan during castle siege. There is **no equivalent same-party check** in the player→player PvP paths.

---

## Friendly-Fire Rules

### Melee PvP (single target, C2S packet)

The target is identified by `dwTarObjectSerial`. The server does not check whether the target is in the same party (`lpPartyMaster` cross-check is absent in `rsRecvAttackData_Old`). If the server has `Enable_PK` set and both players are level > 20, the hit is forwarded. **Party members can be attacked with melee if PvP is enabled in the zone.**

### AoE/Skill PvP (`RecvRangeAttack_User`)

As detailed above — **no party exclusion**. The client controls which serials appear in `dwTarObjectSerial[]`. There is no server-side filter to strip out party member serials before processing. This means if the client submits a party member's serial in an AoE skill's target list, the server will apply PvP damage to that party member.

**Implication for cheating**: A malicious client could intentionally or accidentally include party member serials in AoE attacks. The server will deliver `pow / PK_POWER_DIVIDE` damage to those members. This is the **per-target validation gap** referenced in the scope.

### Healing Skills Across Party

Healing (`smTRANSCODE_HEALING`, `smTRANSCODE_GRAND_HEALING`) and party potion broadcasts (`smTRANSCODE_PARTY_POTION`) are forwarded via the party master's `SendPartyData`:
```c
case smTRANSCODE_PARTY_POTION:
    if (lpPlayInfo->lpPartyMaster)
        lpPlayInfo->lpPartyMaster->SendPartyData(lpPlayInfo, SockInfo->Buff);
    break;
// src/server/OnSever.cpp:24687–24691
```
`SendPartyData` relays to all members except the sender (`src/server/PartySever.cpp:57–75`). These are pure relays — the server does not validate the heal amounts.

---

## PK Score Tracking (Bless Castle)

`rsRecord_PKDamage(lpPlayInfo, lpPlayInfo2, Damage)` (`src/server/Svr_Damge.cpp:5967`) is called from `rsSendAttackUser` at line 1149 after the reduced-power packet is sent:

```c
rsRecord_PKDamage(lpPlayInfo, lpPlayInfo2, TransAttackData.Power);
```

It records the **attacker's** damage contribution against castle-related structures. The function:
1. Returns early if neither player is in a relevant clan (i.e., neither belongs to the castle defender or attacker clan) (`src/server/Svr_Damge.cpp:5975–5980`).
2. Looks for the active damage list (`rsBlessCastle.lpAttackDamageList` or the Valhalla Tower's list).
3. Applies: `Damage -= lpPlayInfo->smCharInfo.Absorption` (attacker's own absorption reduces their recorded score — this appears to be an intent to prevent absorption-stacked attackers from inflating scores; may be a logic bug).
4. Divides by `PK_SCORE_DIVIDE = 10` (`src/server/Svr_Damge.cpp:5999`).
5. Increments `lpPlayInfo->sBlessCastle_Damage[0]` and the clan's slot in the damage list.

---

## Party State Across Area Servers

When `rsServerConfig.AreaServer.IP_Count > 0` (multi-server setup), the client relays `TRANS_PARTY_PLAYINFO` to area servers via `smWsockServer` and `smWsockExtendServer` (`src/network/dispatch/netplay.cpp:3119–3126`). Similarly, `smTRANSCODE_PARTY_RELEASE` is forwarded to area servers (`src/network/dispatch/netplay.cpp:3143–3148`). The `smTRANSCODE_PARTY_PLAYUPDATE` server-side handler calls `UpdateServerPartyPlayer` which rebuilds the master's `lpPartyPlayers[]` array from the transmitted serials (`src/server/PartySever.cpp:373–442`) — necessary when party members are on different area servers.

---

## Anti-Cheat Checks in Party Context

| Check | Location | What it catches |
|-------|----------|-----------------|
| `dwChkSum` on `TRANS_ATTACKDATA` | `src/server/Svr_Damge.cpp:155–169` | Tampered power values in melee attacks; `BadPlayer = TRUE` on mismatch |
| `Power >= 9000` | `src/server/Svr_Damge.cpp:171–185` | Unrealistically large single-hit damage |
| `AttackCount >= 40` in 5 sec | `src/server/Svr_Damge.cpp:135–153` | Attack-rate hack; sets blacklist at 40, `BadPlayer = TRUE` at 80 |
| `(dwPlayServTime - dwRecvTimePlayBuff) > 7000` ms | `src/server/Svr_Damge.cpp:188–191` | Stale position buffer; rejects damage |
| `BadPlayer == TRUE` | `src/server/Svr_Damge.cpp:122` | All incoming attack packets rejected for flagged players |
| `spEXP_Out` rolling checksum (`TRANS_ADD_EXP::Protect` / `ExpOutCode`) | `src/Server/PartySever.cpp:563–565` | EXP duplication detection |
| `spMoney_Out` rolling checksum | `src/server/PartySever.cpp:609–615` | Money duplication detection |
| `rsServerConfig.DisableParty` | `src/server/OnSever.cpp:18473` | Globally disables party formation server-side |

**Known gap (per-target validation in AoE PvP)**: `RecvRangeAttack_User` trusts the client-submitted `dwTarObjectSerial[]` list without verifying that targets are within the AoE radius on the server (the range check at line 1239 is commented out). A client can include arbitrary player serials. Distance is not verified; only `smCharInfo.State != 0` (player slot is occupied) is checked. This allows a client to hit players outside normal AoE range via crafted packets.

---

## Packet Opcode Reference

| Opcode | Constant | Direction | Meaning |
|--------|----------|-----------|---------|
| `0x484700A0` | `smTRANSCODE_PARTY_UPDATE` | S→C | Full party roster snapshot (`TRANS_PARTY_USERS`) |
| `0x484700A1` | `smTRANSCODE_PARTY_REQUEST` | S→C | Party invite request |
| `0x484700A2` | `smTRANSCODE_PARTY_JOIN` | C→S | Accept party invite |
| `0x484700A3` | `smTRANSCODE_PARTY_PLAYUPDATE` | S→C / C→S→Area | Incremental HP/pos update (`TRANS_PARTY_PLAYINFO`) |
| `0x484700A4` | `smTRANSCODE_PARTY_RELEASE` | S→C | Party dissolved or member removed |
| `0x484700A5` | `smTRANSCODE_PARTY_COMMAND` | C→S | Lead transfer / disband / kick / leave (LParam 0–3) |
| `0x484700D0` | `smTRANSCODE_PARTY_POTION` | C→S→party | Party-wide potion/heal broadcast relay |
| `0x48471015` | `smTRANSCODE_PARTY_CHATMSG` | C→S→party | Party chat message |
| `0x48470029` | `smTRANSCODE_ADDEXP_PARTY` | S→C | EXP grant to non-killer party member (`TRANS_ADD_EXP`, 40 bytes) |
| `0x48470031` | `smTRANSCODE_ADDEXP` | S→C | EXP grant to killer (solo or party) (`TRANS_ADD_EXP`, 40 bytes) |
| `0x50320A00` | `smTRANSCODE_PARTY_SKILL` | C→S | Party-wide skill effect broadcast |

---

## Edge Cases and Gotchas

1. **Integer division in EXP formula**: `PartyLevelAverage = LevelAvg / cnt2` uses integer division. For a 2-member party with levels 50 and 51, average = 50. This can cause level-difference rounding that slightly favours monsters near the boundary.

2. **Minimum party size for disbanding**: `SecedeParty` disbands the party when `PartyUserCount <= 2` (before the removal). This means a 2-person party dissolves when either member leaves; you cannot have a 1-person party.

3. **Stale pointer risk on disconnect**: `DisconnectPartyUser` at `src/server/PartySever.cpp:818` sets `LastDisPlayer`, `LastDisPartyMaster`, `LastDisPartyInfo` as global debug variables. If the `lpPartyMaster->SendPartyMessage` at line 840 is called after the master has also disconnected (race condition), a null-pointer dereference is possible. `lpPartyMaster` is not null-checked before the call.

4. **`LeavePartyMaster(0)` with no other member**: If the master is the sole member (degenerate state), the inner loop at lines 666–671 finds no `lpPlayInfo` and the function returns `FALSE` without doing anything, leaving the master in `PARTY_STATE_MEMBER` with a null master pointer — a broken party state.

5. **`Enable_PKField_All` bug**: The zone check `lpPlayInfo->Position.Area < 11 && lpPlayInfo->Position.Area > 34` is always false (no integer satisfies both). Effectively this makes PvP active in ALL areas when `Enable_PKField_All` and `Enable_PK` are both set (`src/server/Svr_Damge.cpp:827`).

6. **Party invite level check uses party average, not individual level**: If the inviter is in a 6-person party averaging level 80, a new level-70 player cannot join despite the 10-level personal difference being within range, because `abs(80 - 70) = 10 < 15` would pass. Conversely, if the party average is 90, `abs(90 - 70) = 20 ≥ 15` blocks the invite.

7. **`DisableParty` only blocks new invites**: The `rsServerConfig.DisableParty` flag is checked only in the `//party` command handler. Existing parties are unaffected; `smTRANSCODE_PARTY_JOIN` has no `DisableParty` check (`src/server/OnSever.cpp:24599`).

8. **EXP split `PartyExpTable` indices 6 and 7 are unreachable**: With `PARTY_PLAYER_MAX = 6`, `PartyUserCount` is at most 6, so `PartyUserCount - 1` is at most 5. Indices 6 and 7 (`{22, 21}` and `{20, 20}`) are never used.

9. **Party state not persisted**: Party membership is in-memory only. Server restart, character re-login, or disconnect all destroy the party. There is no reconnect-and-rejoin logic.

---

## Cross-Links

- **Combat damage resolution** (absorption, elemental resistance, critical, skill modifiers): [`docs/gameplay/combat-damage.md`](combat-damage.md).
- **Character stats, job codes, `smCHAR_INFO` fields**: [`docs/gameplay/character-system.md`](character-system.md) and [`docs/gameplay/players-classes-stats.md`](players-classes-stats.md).
- **Monster state (`smCHAR_STATE_ENEMY`), monster level and `GetExp`**: [`docs/gameplay/monsters-ai.md`](monsters-ai.md).
- **Field area numbers, `FIELD_STATE_CASTLE`, warp zones**: [`docs/gameplay/maps-fields.md`](maps-fields.md).
- **Skills (`smTRANSCODE_PARTY_SKILL`, skill codes, AoE mechanics)**: [`docs/gameplay/skills.md`](skills.md).
- **Network architecture, server tick rate (70 fps), packet encoding**: [`docs/networking/server-architecture.md`](../networking/server-architecture.md).
- **Item drops, `smTRANSCODE_PUTITEM`**: [`docs/gameplay/items.md`](items.md).
