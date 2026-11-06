# Combat & Damage Calculation

## Purpose

This document describes how combat hit resolution and damage calculation work in Priston Tale Classic. The client sends attack packets to the server; the server is the authority for all damage numbers. The client pre-calculates a local estimate for animation purposes only. Physical attacks, skill-modified attacks, area attacks, elemental damage, critical hits, PvP damage reduction, status effects, and anti-cheat validation are all handled in the server-side `Svr_Damge.cpp`. The client-side `Damage.cpp` handles packet construction, target selection, and the encoding layer.

---

## Key Files

| Path | Role |
|------|------|
| `src/game/combat/Damage.cpp` | Client-side: builds `TRANS_ATTACKDATA2` / `TRANS_SKIL_ATTACKDATA2` packets, selects range targets, sends attack to server, packet encoding/decoding (`dm_EncodePacket` / `dm_DecodePacket`) |
| `src/game/combat/damage.h` | Client-side function declarations; encoding function pointer typedefs |
| `src/server/Svr_Damge.cpp` | **Server-authoritative damage resolution**: validates packets, applies skill modifiers, elemental resistance, absorption, critical hits, PvP forwarding, and writes HP changes |
| `src/server/svr_Damage.h` | Server-side function declarations |
| `src/network/protocol/smPacket.h` | Packet structs (`TRANS_ATTACKDATA`, `TRANS_ATTACKDATA2`, `TRANS_SKIL_ATTACKDATA`, `TRANS_SKIL_ATTACKDATA2`) and `rsPLAYINFO` fields for limits and anti-cheat |
| `src/app/sinSubMain.cpp` | `sinGetAccuracy()` and `sinGetMonsterAccuracy()` — hit-chance formulas used by the client |
| `src/game/combat/CombatRules.h` | `Priston::Combat`: the critical power, a monster's percent absorption, a player's flat absorption, the cut of a hit on a stronger monster and the shield's block limit, shared by the client, the server and the balance model |
| `src/game/items/sinInvenTory.h` | Element type constants (`sITEMINFO_BIONIC` through `sITEMINFO_NONE`) |
| `src/app/config/fileread.cpp` | `GetRandomPos(Min, Max)` — uniform random in `[Min, Max]` |
| `src/game/actors/character.h` | `smCHAR_INFO` struct fields referenced throughout |
| `src/server/onserver.h` | `LIMIT_PK_LEVEL` and server config constants |

---

## Core Structs

### `smCHAR_INFO` — Combat-relevant fields (`src/network/protocol/smPacket.h:644`)

| Field | Type | Meaning |
|-------|------|---------|
| `Attack_Rating` | `int` | Attacker's accuracy rating |
| `Attack_Damage[2]` | `int[2]` | Base weapon damage range `[Min, Max]` |
| `Critical_Hit` | `int` | Base critical-hit percent chance (before level adjustment) |
| `Defence` | `int` | Defender's defense rating (used in accuracy table) |
| `Absorption` | `int` | Percent of damage absorbed by armor (`0–100`); dealt damage = power − (power × Absorption / 100) |
| `Resistance[8]` | `short[8]` | Elemental resistance per element (`sITEMINFO_*` index), clamped `[-100, 100]` |
| `Life[2]` | `int[2]` | `[0]` = current HP, `[1]` = max HP |
| `Level` | `int` | Used for level-difference adjustments |
| `Strength` | `int` | Sent in `Critical[1]` for melee/mech classes |
| `Spirit` | `int` | Sent in `Critical[1]` for caster/healer classes |
| `Dexterity` | `int` | Sent in `Critical[1]` for archer/atalanta classes |
| `Brood` | `DWORD` | Monster faction (NORMAL, UNDEAD, DEMON, MUTANT, MECHANIC, USER, etc.) — used for skill bonus damage vs. specific factions |

### `TRANS_ATTACKDATA2` — C2S single-target attack packet (`src/network/protocol/smPacket.h:806`)

| Field | Type | Meaning |
|-------|------|---------|
| `size` / `code` | `int` | Packet size and opcode (`smTRANSCODE_ATTACK_DAMAGE = 0x50322000`) |
| `dwChkSum` | `DWORD` | Rolling checksum to detect tampering (see `dm_GetDamgeChkSum`) |
| `dwDestObjectSerial` | `DWORD` | Attacker's object serial |
| `dwTarObjectSerial` | `DWORD` | Target's object serial |
| `x`, `y`, `z` | `int` | Attacker world position (fixed-point, `fONE=256`, shift `FLOATNS=8`) |
| `AttackState` | `int` | Lower 16 bits = attack type (0=normal, 2=crit-type), upper 16 bits = element info (bits 16–19 = element type + 1, bits 20–31 = elemental damage amount) |
| `AttackSize` | `int` | Attack radius (client sends `48 * fONE = 48 * 256`) |
| `Power[2]` | `short[2]` | Total weapon damage `[Min, Max]` = `smCharInfo.Attack_Damage[0..1]` |
| `Power2[2]` | `short[2]` | Weapon-only damage range (total minus stat bonuses; used for skill checks) |
| `Critical[0]` | `short` | Critical hit chance: `Critical_Hit`, 0 with a staff or a phantom in hand (`Priston::Combat::WeaponCanCritical`) |
| `Critical[1]` | `short` | Attacker's primary stat (Strength / Spirit / Dexterity depending on job) |
| `SkillCode` | `int` | Encoded skill: bits 0–7 = skill ID, bits 8–11 = skill level (1-indexed), bits 12–15 = extra param |
| `dwTime` | `DWORD` | Client timestamp (`dwPlayTime`) |
| `AttackCount` | `int` | Monotonic per-session attack counter (`dmAttackCount`) |
| `MotionCount[0]` | `short` | Animation event counter (used in checksum) |
| `dwWeaponCode` | `DWORD` | Active weapon item code |
| `Area[0]` | `short` | Stage field code (`Area` is `short[2]`); -1 if not in a stage |

### `TRANS_SKIL_ATTACKDATA2` — C2S area/skill attack packet (`src/network/protocol/smPacket.h:849`)

Same layout as `TRANS_ATTACKDATA2` but also has:

| Field | Type | Meaning |
|-------|------|---------|
| `code` | `int` | `smTRANSCODE_RANGE_DAMAGE = 0x50322010` |
| `dwMainTargetObject` | `DWORD` | Serial of the primary (clicked) target |
| `TargetCount` | `int` | Number of targets hit (up to `SKIL_ATTACK_CHAR_MAX = 42`) |
| `dwTarObjectSerial[]` | `DWORD[]` | Array of target serials |

### `rsPLAYINFO` — Server-side per-connection record (`src/network/protocol/smPacket.h:~1190+`)

Key combat/anti-cheat fields:

| Field | Type | Meaning |
|-------|------|---------|
| `sLimitDamage[2]` | `short[2]` | Server-set max allowed `Power[Min, Max]` the client may send (`src/network/protocol/smPacket.h:1359`) |
| `sLimitCritical[2]` | `short[2]` | Server-set max allowed `Critical[0]` |
| `AttackCount` | `int` | Attacks in the current 5-second window (`src/network/protocol/smPacket.h:1205`) |
| `dwAttackTime` | `DWORD` | Start of current 5-second window |
| `DamagePacketCount` | `int` | Last received `AttackCount`; used to reject replayed/reordered packets (`src/network/protocol/smPacket.h:1208`) |
| `dwDamagePacketTime` | `DWORD` | Last received `dwTime`; must be strictly increasing |
| `BadPlayer` | `int` | When nonzero, all attack processing is silently dropped or capped (`src/network/protocol/smPacket.h:1246`) |
| `WarningCount` | `int` | Anti-cheat warning counter; stops logging after 20 (`src/server/Svr_Damge.cpp:5852`) |
| `Send_AttackCount` / `Send_AttackDamage` | `int` | Stats: packets sent _to_ this player |
| `Recv_AttackCount` / `Recv_AttackDamage` | `int` | Stats: packets received _from_ this player |

---

## Element Type Constants (`src/game/items/sinInvenTory.h:45`)

| Constant | Value | Element |
|----------|-------|---------|
| `sITEMINFO_BIONIC` | 0 | Bionic (stun/slow effects, Roar) |
| `sITEMINFO_EARTH` | 1 | Earth / Nature |
| `sITEMINFO_FIRE` | 2 | Fire |
| `sITEMINFO_ICE` | 3 | Ice / Cold |
| `sITEMINFO_LIGHTING` | 4 | Lightning |
| `sITEMINFO_POISON` | 5 | Poison |
| `sITEMINFO_WATER` | 6 | Water |
| `sITEMINFO_WIND` | 7 | Wind |
| `sITEMINFO_NONE` | 15 | No element (bypass resistance) |

---

## Combat Flow Overview

```
[CLIENT]                                   [SERVER]
  |                                           |
  |-- Player clicks enemy                     |
  |-- sinGetAccuracy() -> hit chance         |
  |-- rand()%100 check (hit or miss?)        |
  |-- If hit:                                 |
  |     Build TRANS_ATTACKDATA2              |
  |     dm_GetDamgeChkSum() [checksum]       |
  |     dm_EncodePacket()
  |     Send to server socket ─────────────► |
  |                                           |-- rsRecvAttackData() [src/server/Svr_Damge.cpp:4274]
  |                                           |   dm_DecodePacket()
  |                                           |   Checksum verify (dm_GetDamgeChkSum)
  |                                           |   Monotonic count/time check
  |                                           |   Power range check vs sLimitDamage
  |                                           |   GetRandomPos(Power[0], Power[1]) -> TransAttackData.Power
  |                                           |   rsSetSkillAttack() [skill modifier]
  |                                           |   rsSetSkillPlus() [passive buffs]
  |                                           |   AddForceOrbPower() [orb item bonus]
  |                                           |   GetCritical() → crit roll
  |                                           |   rsBillingItemSkill() [life steal]
  |                                           |   rsRecvAttackData_Old() [apply damage to monster]
  |                                           |     - elemental resistance deduction
  |                                           |     - absorption deduction
  |                                           |     - Life[0] -= final_damage
  |                                           |     - stun/knockback check
  |                                           |     - death check
  |                                           |   -OR- rsSendAttackDataToUser() [PvP path]
  |                                           |     - elemental resistance on target player
  |                                           |     - rsSendAttackUser(..., Power/PK_POWER_DIVIDE)
  |◄─── smTRANSCODE_ATTACKDATA (S2C) ────────|
```

For **area skills** (new protocol):
```
  Build TRANS_SKIL_ATTACKDATA2
  dm_SelectRange() / dm_SelectRangeBox()  [client target selection]
  dm_SendRangeDamage()
  dm_SendTransRangeDamage() ───────────► rsRecvRangeAttackData() [src/server/Svr_Damge.cpp:5314]
                                            dm_DecodePacket()
                                            Checksum verify (dm_GetRangeDamgeChkSum)
                                            Monotonic count/time check
                                            Power range check vs sLimitDamage
                                            rsSetSkillRangeAttack() [compute skill power]
                                            AddRangeForceOrbPower() [src/server/Svr_Damge.cpp:4076]
                                            rsBillingItemSkill() [life steal]
                                            rsRecvAttackData_Old() [main target if any]
                                            RecvRangeAttack(..., AreaNum, SkillCode) [monster area targets]
                                            RecvRangeAttack_User(..., AreaNum, SkillCode) [PvP area targets]
```

For **area skills** (old protocol via `rsRecvRangeAttackData_Old`):
```
  TRANS_SKIL_ATTACKDATA ──────────────► rsRecvRangeAttackData_Old() [src/server/Svr_Damge.cpp:727]
                                            RecvRangeAttack(lpPlayInfo, lpTransSkilAttackData) [no area/skill params]
                                            (No rsSetSkillRangeAttack — power already fixed by client)
```

---

## Damage Formulas (Server-Authoritative)

All authoritative damage resolution is in `src/server/Svr_Damge.cpp`.

### 1. Base Damage Roll

```c
// src/app/config/fileread.cpp
int GetRandomPos(int Min, int Max) {
    int sb = (Max + 1) - Min;
    if (sb == 0) return Max;
    return Min + rand() % sb;
}

// Server resolves base damage (src/server/Svr_Damge.cpp:4393)
TransAttackData.Power = GetRandomPos(sDefAttack[0], sDefAttack[1]);
// Where sDefAttack[] = lpTransAttackData->Power[] (validated against sLimitDamage)
```

### 2. Skill Attack Modifier (`rsSetSkillAttack`, `src/server/Svr_Damge.cpp:2942`)

Before applying damage, the server modifies `TransAttackData.Power` based on `SkillCode`. The function takes both the old `TRANS_ATTACKDATA *` (in-progress damage) and new `TRANS_ATTACKDATA2 *` (original packet). Examples:

| Skill | Class | Formula |
|-------|-------|---------|
| `SKILL_PLAY_RAVING` | Fighter | `power += power * SKILL_RAVING.Damage[Point] / 100` |
| `SKILL_PLAY_IMPACT` | Fighter | `power += power * SKILL_IMPACT.Damage[Point] / 100` |
| `SKILL_PLAY_TRIPLE_IMPACT` | Fighter | `power += power * SKILL_TRIPLE_IMPACT.Damage[Point] / 100`; 3rd hit is forced crit |
| `SKILL_PLAY_WIND_ARROW` | Archer | `power += power * SKILL_WIND_ARROW.Damage[Point] / 100`; +30% vs NORMAL monsters |
| `SKILL_PLAY_HOLY_BOLT` | Priestess | `pow = rand(SKILL_HOLY_BOLT.Damage[pt]) + Power2/3 + Spirit/8..6`; ×2 vs UNDEAD |
| `SKILL_PLAY_FIRE_BOLT` | Magician | `pow = rand(SKILL_FIRE_BOLT.Damage[pt]) + Power2/3 + Spirit/8..6`; adds ICE attribute |
| `SKILL_PLAY_DEAD_RAY` | Magician | `pow = rand(SKILL_DEAD_RAY.Damage[pt]) + Power2 + Level/2 + Spirit/4..2` |
| `SKILL_PLAY_HEALING` | Priestess | Sends heal packet; returns `FALSE` (no damage) |
| `SKILL_PLAY_PET_ATTACK` | Any | `pow = rand(Level/2, Level * 0.95)` (with fire/ice attribute per pet) |

All skill-specific formulas are in `rsSetSkillAttack()` `src/server/Svr_Damge.cpp:2942–3726`.

Key extraction pattern for `SkillCode`:
```c
// src/server/Svr_Damge.cpp:2954-2956
dwSkillCode = lpTransAttackData2->SkillCode & 0xFF;    // skill ID
Point = ((lpTransAttackData2->SkillCode >> 8) & 0xF) - 1;  // skill level (0-indexed)
Param = (lpTransAttackData2->SkillCode >> 12) & 0xF;  // extra param
```

Magic skills that use `Critical[1]` (caster's spirit stat) follow a common pattern added by patch (`// 庸勻 - 쾺뒷늻늽 (10.08.10)`):
```
power[0] += Critical[1] / 8   (or /6)
power[1] += Critical[1] / 6   (or /3)
power[x] += Power2[x] / 3
power[x] += Level / 2         (or /3)
```

### 3. Passive Skill Bonuses (`rsSetSkillPlus`, `src/server/Svr_Damge.cpp:3729`)

Passive buffs that modify `TransAttackData.Power` before hitting targets. The function also takes both the legacy and new packet structures:

| Skill | Effect |
|-------|--------|
| Maximize | Adds `(Power[1] - Power2[1]) * param / 100` to max damage (`src/server/Svr_Damge.cpp:3750`) |
| Automation | Adds `(Power[1] - Power2[1]) * param / 100` for bow/javelin only (`src/server/Svr_Damge.cpp:3757`) |
| Triumph of Valhalla | `GetRandomPos(Power[0], Power[1] + param)` (`src/server/Svr_Damge.cpp:3787`) |
| Hall of Valhalla | Adds to max damage range (`src/server/Svr_Damge.cpp:3798`) |
| Vanish | `power += power * SKILL_VANISH.Damage[param] / 100`; one-time bonus, clears vanish state |
| Berserker | `power += SKILL_BERSERKER.AddAttack[param]`; subtracts fixed absorption on target side |
| Force of Nature | `power += wSkill_ForceOfNature_Param[0]` (not for Falcon skill) |
| God's Bless | `power += dwSkill_GodsBless_Param` |
| Frost Javelin | Adds `rand(IceAddDamage[pt])` ice damage for javelin weapons (`src/server/Svr_Damge.cpp:3869`) |
| BlessDamage (Castle) | `power += power * param / 100` |

### 4. ForceOrb Power (`AddForceOrbPower`, `src/server/Svr_Damge.cpp:3974`)

Items called Force Orbs add a flat `dwForceOrb_Damage` to power, plus up to 10–20% of average weapon damage for higher-tier orbs. The bonus scales by skill tier (based on `dwSkillCode & 0xF`):
- Tier 1 skills (level 1–4): ×0.80 (×0.50 for `SKILL_PLAY_MULTI_SPARK`)
- Tier 2 skills (level 5–8): ×0.90
- Tier 3 skills (level 9–12): ×1.00
- Tier 4 skills (level 0 or 13+): ×1.50

Additional orb damage for specific orb codes (at `src/server/Svr_Damge.cpp:4008`):
- `sinFO1|sin07` through `sin10` (ski jump, goddess, valkyrie, Eleanor): `+(avg_weapon_damage * 10%) `
- `sinFO1|sin11` (Valforce): `+(avg_weapon_damage * 15%)`
- `sinFO1|sin12` (Minigrima): `+(avg_weapon_damage * 20%)`

Certain skills bypass ForceOrb entirely (`src/server/Svr_Damge.cpp:3993–4002`):
- `SKILL_PLAY_RAGEOF_ZECRAM`
- `SKILL_PLAY_SPARK_SHIELD`
- `SKILL_PLAY_FALCON`
- `SKILL_PLAY_DANCING_SWORD`
- `SKILL_PLAY_SUMMON_MUSPELL`
- `SKILL_PLAY_PET_ATTACK`
- `SKILL_PLAY_PET_ATTACK2`

The range variant `AddRangeForceOrbPower()` at `src/server/Svr_Damge.cpp:4076` applies only to area orb tiers (sinFO1 code >= sin21 required for range use).

### 5. Critical Hit (`GetCritical`, `src/server/Svr_Damge.cpp:3924`)

```c
// src/server/Svr_Damge.cpp:3924-3959
int GetCritical( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , int Critical_Hit ) {
    int Result = Critical_Hit + (((lpPlayInfo->smCharInfo.Level - lpChar->smCharInfo.Level) * 25) / 100);
    // AssassinEye debuff on target reduces Result
    if (lpChar->dwAssassinEyeTime > dwPlayServTime)
        Result -= lpChar->AssassinEyeParam;
    if (Result > 70) Result = 70;
    return Result;
}
```

- **Critical hit chance** = `Critical[0]` (from packet) + level-difference adjustment.
- Capped at **70%** maximum.
- Minimum not explicitly clamped (can go negative → never crits).
- **On crit**: `AttackState` lower bits set to `2`; `Power = Priston::Combat::CriticalPower(Power)` (×1.7).
- AssassinEye skill (`SKILL_PLAY_ASSASSIN_EYE`, Pikeman) applies `SKILL_ASSASSIN_EYE.MonsterSubCritical[Point]` to reduce target's received crit chance.
- War Cry (Martial Artist) on the monster subtracts its negative `WarCryCritical` from a positive chance, raising it.
- AssassinEye buff on attacker adds extra crit damage: `Power = Priston::Combat::CriticalPower(pow, SKILL_ASSASSIN_EYE.AddCritical[param])`, `pow * (170 + AddCritical) / 100` (`rsRecvAttackData`, single-target and PvP).

For PvP (`GetCritical2`, `src/server/Svr_Damge.cpp:3962`):
```c
// src/server/Svr_Damge.cpp:3962-3971
int GetCritical2( rsPLAYINFO *lpPlayInfo , rsPLAYINFO *lpPlayInfo2 , int Critical_Hit ) {
    int Result = Critical_Hit + (((lpPlayInfo->smCharInfo.Level - lpPlayInfo2->smCharInfo.Level) * 25) / 100);
    if (Result > 70) Result = 70;
    return Result;
}
```

Server rolls: `if (rand() % 100 < GetCritical(...))` → apply crit multiplier. `src/server/Svr_Damge.cpp:4447`.

### 6. Elemental Resistance Deduction

#### Single-target path — `rsRecvAttackData_Old()` (`src/server/Svr_Damge.cpp:305–319`)

The element type is packed in `AttackState` bits 16–19 (value = `sITEMINFO_*` + 1). The elemental damage magnitude is in bits 20–31.

```c
// src/server/Svr_Damge.cpp:305-319
regs = (lpTransAttackData->AttackState >> 16) & 0xF;   // element type (1-indexed)
if (regs && regs < sITEMINFO_NONE) {
    cnt = lpTransAttackData->AttackState >> (16 + 4);   // elemental sub-damage
    if (!cnt) cnt = lpTransAttackData->Power;            // fall back to full power
    len = lpChar->smCharInfo.Resistance[regs - 1];       // target's resistance
    if (len >= 100) len = 100;
    if (len <= -100) len = -100;
    lpTransAttackData->Power -= (cnt * len) / 100;
    if (Power < 0) Power = 0;
}
```

Ice resistance in this path can also trigger `PlaySlowCount`/`PlaySlowSpeed` on the target (for EnchantWeapon, DancingSword, FrostJavelin, or PetAttack ice types) — `src/server/Svr_Damge.cpp:322–356`.

#### PvP single-target path — `rsSendAttackDataToUser()` (`src/server/Svr_Damge.cpp:4192`)

Called from `rsRecvAttackData()` for PvP targets (line 4551). This function applies elemental resistance against the **target player's** `smCharInfo.Resistance[]` (not the monster's), then forwards the damage:
```c
// src/server/Svr_Damge.cpp:4270
return rsSendAttackUser( lpPlayInfo, lpPlayInfo2, lpTransAttackData->Power / PK_POWER_DIVIDE, 0x80, Param1, Param2 );
```
It also sets `Param1`/`Param2` for ice slow effects on players.

#### Area range path — `RecvRangeAttack()` (`src/server/Svr_Damge.cpp:1624`)

For `AttackState == 100` (fire), `101` (lightning), `103` (Divine Lightning/Holy), `104` (ice), `105` (EnchantWeapon lightning), `106` (poison):
```c
// src/server/Svr_Damge.cpp:1701-1760 (RecvRangeAttack, within case 0/100/101/103/104/105/106)
if (AttackState == 100) {
    rs = lpChar->smCharInfo.Resistance[sITEMINFO_FIRE];
    pow -= (pow * rs) / 100;
}
if (AttackState == 101) {
    rs = lpChar->smCharInfo.Resistance[sITEMINFO_LIGHTING];
    pow -= (pow * rs) / 100;
}
```

Special case: `AttackState == 103` (Divine Lightning / Holy type):
- +50% damage vs UNDEAD monsters.
- Lightning resistance used at reduced effectiveness.

#### Area PvP path — `RecvRangeAttack_User()` (`src/server/Svr_Damge.cpp:1173`)

Called from `rsRecvRangeAttackData()` after `RecvRangeAttack()`. Applies fire/lightning resistance per player target, then forwards at `pow / PK_POWER_DIVIDE` (`src/server/Svr_Damge.cpp:1429`). The per-target distance check is **commented out** at `src/server/Svr_Damge.cpp:1239` (`//if ( rsCheckAttackRange(...) )==FALSE ) break;`). **Confirmed**: the server trusts the client-supplied `dwTarObjectSerial[]` list without per-target range validation; any player whose serial appears in the client-sent list will receive area PvP damage regardless of their actual distance from the attack origin.

### 7. Absorption Deduction

```c
cnt = Priston::Combat::AbsorbPercent( lpTransAttackData->Power , lpChar->smCharInfo.Absorption );
// = Power - Power * Absorption / 100; then lpChar->smCharInfo.Life[0] -= cnt
```

The area paths (`RecvRangeAttack`) and the monsters' attacks on monsters use the same `AbsorbPercent`.

A monster's absorption is an integer percentage `[0, 100]`; a player's is not: it is subtracted from a monster's
hit (see [Hit chances](#hit-chances)). At a monster's 0% absorption all damage passes through; at 100% all of it is
absorbed.

Note: `Berserker` passive applies `SKILL_BERSERKER.SubAbsorb[param]` to PvP targets in `rsSendAttackUser()` (flat subtraction from power, checked after forwarding), and similarly in the PvP passive skill block at `src/server/Svr_Damge.cpp:1016–1025`.

### 8. Monster Level Gap Guard

In `rsRecvAttackData_Old` (`src/Server/Svr_Damge.cpp`), when the target is alive (`smCharInfo.State != 0`) and more than 20 levels above the attacker, the gap is increased by `rand() % (gap - 20)`. If the result exceeds 25, a cap is set to 20 for attackers below level 10 and to twice the attacker's level otherwise; a `Power` above the cap is replaced with a random value in `[cap/2, cap]`, and the low 16 bits of `AttackState` are cleared when they exceed 1 (no critical/special state):
```c
cnt = lpChar->smCharInfo.Level - lpPlayInfo->smCharInfo.Level;
if (cnt > 20) {
    cnt += (rand() % (cnt - 20));
    if (cnt > 25) {
        if (lpPlayInfo->smCharInfo.Level < 10) cnt = 20;
        else cnt = lpPlayInfo->smCharInfo.Level * 2;
        if (cnt < lpTransAttackData->Power) {
            lpTransAttackData->Power = GetRandomPos(cnt / 2, cnt);
        }
        if ((lpTransAttackData->AttackState & 0xFFFF) > 1)
            lpTransAttackData->AttackState &= 0xFFFF0000;
    }
}
```

### 9. Large Single-Hit Protection

```c
if ( Priston::Combat::HitIsCut( cnt , lpChar->smCharInfo.Life[1] , lpChar->smCharInfo.Level , lpPlayInfo->smCharInfo.Level ) )
    cnt = GetRandomPos( Priston::Combat::CutHitLeast( Life[1] ) , Priston::Combat::CutHitMost( Life[1] ) );  // Life/8 .. Life/4
```

If a single hit would exceed 25% of a higher-level target's max HP, it is capped at a random value between 12.5% and 25% of max HP. This prevents one-shot kills on targets significantly higher level than the attacker.

---

## Hit/Miss Resolution (Client-Side)

The client checks accuracy before sending the attack packet. This is NOT re-validated on the server for monster targets (the server trusts the client's hit decision for PvE).

```c
// src/game/combat/Damage.cpp:247-258
accuracy = sinGetAccuracy(lpChar->smCharInfo.Level, lpChar->smCharInfo.Defence);
rnd = rand() % 100;
if (rnd > accuracy) return FALSE;  // miss — packet not sent
```

### Hit chances

The three hit chances share one lookup, `AccuracyTableChance(difference)`: the chance of the first row whose bound
is at or above the difference (a difference above one row's bound and up to the next row's takes the next row's
chance), the first row's chance (50) below the table and the last row's (95) above it.

```c
int sinGetAccuracy(int desLV, int desDefense) {        // the player hitting a target
    difference = (int)((sinChar->Attack_Rating - desDefense) * 1.4);
    chance = difference < -190 ? 50 : difference > 2100 ? 95 : AccuracyTableChance(difference);
    Result = (int)(chance - ((desLV - sinChar->Level) / 100.0f) * 28);   // clamped to [30, 95]
}
int sinGetMonsterAccuracy(int MonsterLV, int MonsterAttack_Rating) {   // a monster hitting the player
    chance = AccuracyTableChance((MonsterAttack_Rating - sinChar->Defence) * 2);
    Result = (int)(chance - ((sinChar->Level - MonsterLV) / 100.0f) * 50); // clamped to [30, 95]
}
int sinGetPVPAccuracy(int MyLevel, int MyAttack_Rating, int DesLevel, int DesDefense);  // actor against actor:
    // sinGetAccuracy's scaling and clamps with the given levels and ratings
```

**`Accuracy_Table[][]`** (`src/app/sinSubMain.cpp`, rows from `src/game/skills/sinTable.h` after a first `{1,1}` row and before the `{0,0}` terminator):

| Difference up to | Chance (%) | | Difference up to | Chance (%) |
|---|---|---|---|---|
| -380 | 50 | | 60 | 75 |
| -360 | 51 | | 70 | 76 |
| -340 | 52 | | 80 | 77 |
| -320 | 53 | | 90 | 78 |
| -300 | 54 | | 100 | 79 |
| -280 | 55 | | 110 | 80 |
| -260 | 56 | | 120 | 81 |
| -240 | 57 | | 150 | 82 |
| -220 | 58 | | 190 | 83 |
| -200 | 59 | | 240 | 84 |
| -180 | 60 | | 300 | 85 |
| -160 | 61 | | 370 | 86 |
| -140 | 62 | | 450 | 87 |
| -120 | 63 | | 540 | 88 |
| -100 | 64 | | 640 | 89 |
| -80 | 65 | | 750 | 90 |
| -60 | 66 | | 950 | 91 |
| -40 | 67 | | 1300 | 92 |
| -20 | 68 | | 1600 | 93 |
| 0 | 69 | | 2000 | 94 |
| 10 | 70 | | 2500 | 95 |
| 20 | 71 | | (sentinel) | 0 |
| 30 | 72 | |
| 40 | 73 | |
| 50 | 74 | |

- Each returns a hit probability percentage `[30, 95]`.
- A higher-level defender lowers the player's chance (28 points per 100 levels); a player above the monster's level
  lowers the monster's (50 points per 100 levels).
- `sinChar` is a module-global pointer to the local player's `smCHAR_INFO`.

The client (`smCHAR::PlayAttack`) rolls the monster's hit as `rand()%100 <= chance` (four times the chance until
the player has attacked twice), after the evasion skills and the block roll (`sinGetBlockRating`, at most
`SHIELD_BLOCK_MOST` (50) with a shield). A hit costs `Priston::Combat::AbsorbFlat(power, Absorption)`: the player's
absorption is subtracted from the monster's power (`PKMODE_ABSORB` percent of it in PK mode), and a landed hit costs
at least 1.

---

## PvP Damage (Player-vs-Player)

PvP is controlled by `rsServerConfig.Enable_PK`, `rsServerConfig.Enable_PKField`, and level gate `LIMIT_PK_LEVEL = 20` (`src/server/onserver.h:2`).

**Key PvP reduction**: `PK_POWER_DIVIDE = 5` (`src/server/Svr_Damge.cpp:30`).
- All player damage forwarded to another player is divided by 5 before delivery.

### Single-target PvP (new protocol, `rsRecvAttackData`)

At `src/server/Svr_Damge.cpp:4509–4552`, when `dwTarObjectSerial` matches a player:
1. `AddForceOrbPower()` is applied.
2. Crit roll via `GetCritical2()`.
3. `rsSendAttackDataToUser()` is called, which:
   - Checks PK enable and field restrictions.
   - Applies elemental resistance against target player's `Resistance[]`.
   - Applies `PhysicalAbsorb`, `ExtreamShield`, `MetalArmor`, `VirtualLife`, `EnergyShield`, `Compulsion`, `Berserker` passive reductions on the target.
   - Checks `Vague` evasion skill; sends `smTRANSCODE_SUCCESS_EVATION` if evaded.
   - Calls `rsSendAttackUser(lpPlayInfo, lpPlayInfo2, Power / PK_POWER_DIVIDE, 0x80)`.

### Single-target PvP (old protocol, `rsRecvAttackData_Old`)

At `src/server/Svr_Damge.cpp:707–719`:
```c
if (lpPlayInfo->AdminMode || (attacker.Level > LIMIT_PK_LEVEL && defender.Level > LIMIT_PK_LEVEL)) {
    rsSendAttackUser(lpPlayInfo, lpPlayInfo2, lpTransAttackData->Power / PK_POWER_DIVIDE, 0x80);
}
```

The old protocol path does NOT apply elemental resistance or skill-based reductions on the target player before forwarding.

PvP damage is processed on the **target client** via `TRANS_ATTACKDATA` (`smTRANSCODE_ATTACKDATA`). The target client applies the packet locally (reducing its own HP on-screen). The server also tracks it via `lpPlayInfo2->Send_AttackCount` / `Send_AttackDamage`.

### Area PvP (`RecvRangeAttack_User`, `src/server/Svr_Damge.cpp:1173`)

Called from both `rsRecvRangeAttackData()` and `rsRecvRangeAttackUserData_Old()`. Sends forwarded damage at `pow / PK_POWER_DIVIDE` per target. The function also handles Roar (stun forwarding) and ShieldStrike area PvP. The Roar PvP stun is at `src/server/Svr_Damge.cpp:1476`:
```c
rsSendAttackUser(lpPlayInfo, lpCharInfo, 1, 0x80, -SKILL_PLAY_ROAR, (lpTransSkilAttackData->Power * rs) / 100);
```
where `rs` is `100 - Bionic_Resistance` (capped 0–100).

Siege item scrolls (`sinBC1|sin03`, `sinBI1|sin07`) can grant an evasion chance vs PvP damage; if the roll succeeds, the server sends `smTRANSCODE_SUCCESS_EVATION` to the target and the damage packet is not forwarded (`src/server/Svr_Damge.cpp:891–930`).

---

## Status Effects from Damage

### Stun (damage knockback, `PlayStunCount`)

Applied server-side in `rsRecvAttackData_Old()` at `src/server/Svr_Damge.cpp:421–448`:
```c
if (lpChar->smCharInfo.Level > 14) {
    cnt = (cnt * 5) / lpChar->smCharInfo.Life[1];  // 5% of max HP threshold
} else {
    cnt = (cnt * 10) / lpChar->smCharInfo.Life[1]; // 10% threshold for low-level
}
if (lpChar->smCharInfo.Life[0] > 0 && (cnt >= 1 || attackStateCritFlagSet) &&
    (rand() % 100) < lpChar->smMonsterInfo.DamageStunPers) {
    // push monster back 10 units in attack direction
    // set motion to CHRMOTION_STATE_DAMAGE if not already dying/warping
}
```

`DamageStunPers` is a per-monster percentage from the monster data.

### Slow / Freeze (`PlaySlowCount`, `PlaySlowSpeed`)

Applied server-side for ice-element attacks in `rsRecvAttackData_Old()`:
```c
lpChar->PlaySlowCount = 16 * duration_secs;          // duration in ticks (~16 ticks/sec)
lpChar->PlaySlowSpeed = base_speed - speed_reduction; // lower = slower
lpChar->PlaySlowCount -= (lpChar->PlaySlowCount * len) / 100;  // ice resistance reduces duration
```

Ice resistance `len` reduces slow duration proportionally but negative values clamp to 0 (cannot extend slow past base duration). Several skills trigger slow:
- EnchantWeapon (ice): 3 seconds, speed = `230 - 10 * enchant_level`
- DancingSword (ice variant): 5 seconds
- PetAttack (ice): 10 seconds, speed = 180
- FrostJavelin: duration and speed from `SKILL_FROST_JAVELIN.IceTime[]` / `SKILL_FROST_JAVELIN.SpeedSubPercent[]`

### Poison (`PlayPoison`)

Only for `SKILL_PLAY_VENOM_SPEAR` on monsters (area path, monster branch only; PvP branch is commented out):
```c
lpChar->PlayPoison[1] = SKILL_VENOM_SPEAR.Time[SkillPoint] * 17;   // duration in ticks
lpChar->PlayPoison[0] = GetRandomPos(SKILL_VENOM_SPEAR.Damage[pt][0], SKILL_VENOM_SPEAR.Damage[pt][1]);
```

### Compulsion (Charm, `dwCompulsionTime`)

Forces monster to fight its own allies for `SKILL_COMPULSION.Time[Point]` seconds. Not applicable to boss-class monsters (`snCHAR_SOUND_DEATHKNIGHT`, `BABEL`, `KELVEZU`, `MOKOVA`).

---

## Skill-Specific Combat Behaviors

### Single-Target Skills (`rsSetSkillAttack`, `src/server/Svr_Damge.cpp:2942–3726`)

Each case:
1. Validates job class (returns `FALSE` if wrong job → packet dropped).
2. Modifies `TransAttackData.Power` and `AttackState`.
3. Returns `FALSE` for support skills (Healing, Great Healing, Holy Incantation) after triggering their own effect.

Key patterns:
- **Fighter skills** (Raving, Impact, Triple Impact, Brutal Swing, Destroyer): `power += power * DamagePercent / 100`.
- **Pikeman** (Critical Hit): `Critical[0] += SKILL_CRITICAL_HIT.Critical[Point]` (critical chance boost, not damage).
- **Archer** (Wind Arrow, Perfect Aim, Avalanche): damage bonus + race-specific bonus (+30% vs NORMAL for Wind Arrow).
- **Atalanta** (Vigor Spear): `power += rand(SKILL_VIGOR_SPEAR.Damage) + Level/2`.
- **Priestess** (Holy Bolt): fully replaces power with `SKILL_HOLY_BOLT.Damage + Power2/3 + Spirit/8..6`, doubled vs UNDEAD.
- **Magician** (Fire Bolt, Dead Ray, Dancing Sword): ignores weapon stats; sets elemental attribute in `AttackState`.
- **Mechanician** (Spark Shield, Grand Smash): requires active skill buff state on server.

### Area Skills (`rsSetSkillRangeAttack`, `src/server/Svr_Damge.cpp:4570`)

Signature: `int rsSetSkillRangeAttack(rsPLAYINFO *lpPlayInfo, smCHAR *lpChar, TRANS_ATTACKDATA *lpTransAttackData, TRANS_SKIL_ATTACKDATA *lpTransSkillAttackData, TRANS_SKIL_ATTACKDATA2 *lpTransRangeAttack)`

Returns `FALSE` if skill ID doesn't match job. Sets `lpTransSkillAttackData->Power`, `AttackState`, `AttackSize`. Notable:

| Skill | Behavior |
|-------|---------|
| `SKILL_PLAY_PIKEWIND` | Knock-back (state=1); power = pike wind push/damage |
| `SKILL_PLAY_ROAR` | Stun (state=2); Power = stun time |
| `SKILL_PLAY_DIVINE_LIGHTNING` | Holy (state=103); +Level/2 to range; +Spirit/6..3 |
| `SKILL_PLAY_MECHANIC_BOMB` | Fire (state=0); split: 50% to main target, 50% to area |
| `SKILL_PLAY_FIRE_BALL` | Fire (state=100); 70% area, full power to main target |
| `SKILL_PLAY_SOUL_SUCKER` | HP drain (state=4); drains % of target's max HP only if above 50% HP |
| `SKILL_PLAY_EXTINCTION` | Instant-kill attempt on UNDEAD (state=6) |
| `SKILL_PLAY_DISTORTION` | Speed debuff (state=7); no damage |
| `SKILL_PLAY_COMPULSION` | Charm (state=201); no damage |

The `AttackState` value passed in range packets maps to branches in `RecvRangeAttack()` (`src/server/Svr_Damge.cpp:1624`) and `RecvRangeAttack_User()` (`src/server/Svr_Damge.cpp:1173`):
- `0` (and 100/101/103/104/105/106) = elemental/normal damage
- `1` = knockback
- `2` = stun (Roar)
- `3` = ice slow (Grand Pike, Glacial Spike)
- `4` = HP drain (Soul Sucker)
- `5` = Shield Strike (damage + stun)
- `6` = instant-kill attempt (Extinction)
- `7` = speed distortion
- `201` = Compulsion charm

---

## Anti-Cheat and Packet Security

### Checksum System

Two checksums protect attack packets:

**Single-target (`dm_GetDamgeChkSum`, `src/game/combat/Damage.cpp:108`)**:
```c
DWORD dwChkSum = code;
dwChkSum += x ^ y ^ z;
dwChkSum += AttackCount ^ dwTime;
dwChkSum ^= ((DWORD *)Power)[0];
dwChkSum ^= ((DWORD *)Power2)[0];
dwChkSum ^= ((DWORD *)Critical)[0];
dwChkSum ^= ((DWORD *)MotionCount)[0];
dwChkSum += SkillCode;
dwChkSum ^= 0x68098051;
```

**Area (`dm_GetRangeDamgeChkSum`, `src/game/combat/Damage.cpp:90`)**:
Same structure but XOR magic constant is `0x65028086`.

**S2C checksum** (`dm_GetDamgeChkSum_S2V`, `src/game/combat/Damage.cpp:141`):
Every server-to-client `smTRANSCODE_ATTACKDATA` packet carries it in `dwDamageChkSum`, without re-encoding; the client rejects a mismatch (hack code 8580):
```c
dwChkSum = code;
dwChkSum += x ^ y ^ z;
dwChkSum ^= AttackState + AttackSize;
dwChkSum ^= Power << 5;
dwChkSum ^= dwChkSum_field;
dwChkSum ^= ((DWORD *)sRating)[0];
dwChkSum ^= 0x80516809;
```

**Old protocol checksum** (used in `rsRecvAttackData_Old` at `src/server/Svr_Damge.cpp:155`):
```c
// TRANS_ATTACKDATA (legacy struct)
lpTransAttackData->dwChkSum == Power * 2002 + (x * y * z)
```
If this fails, `BadPlayer = TRUE` and packet is dropped.

### Packet Encryption

- `dm_EncodePacket(lpPacket)` / `dm_DecodePacket(dwObjectSerial, lpPacket)` (`src/game/combat/Damage.cpp:1072,1097`) are the only combat-packet cipher.
- XOR cipher: initial key `(code ^ (code << 7)) + size * 6604`, with secondary key `(code + objectSerial) & 0xFFCF`, increment = `cnt2 + cnt2 + cnt3` each DWORD.

The server-sent x86 encoder modules (`_USE_DYNAMIC_ENCODE`) were removed: executing code received from the network is a remote-code-execution risk, the 32-bit blobs cannot run in the 64-bit client, and their keys came from formulas the client binary already contains. Integrity comes from the server-side checks below.

### Damage Limit Enforcement

The server stores per-player `sLimitDamage[2]` and `sLimitCritical[2]` (`src/network/protocol/smPacket.h:1359`). These are set when the client sends `smTRANSCODE_LIMIT_DAMAGE` during character equip/stat updates (`CheckMaxDamage()` / `SendMaxDamageToServer()`).

On receiving an attack packet, if `Power[0] > sLimitDamage[0]` or `Power[1] > sLimitDamage[1]` or `Critical[0] > sLimitCritical[0]`:
- Logs to blacklist server (error code `8510`).
- **Clamps** the values to the limit rather than dropping the packet.
- `src/server/Svr_Damge.cpp:4338–4378` (single-target); `src/server/Svr_Damge.cpp:5354–5392` (area).

`ResetMaxDamage()` (`src/game/combat/Damage.cpp`) zeroes `wLimitDamage` after the character record loads (`smTRANSCODE_RECORDDATA`) and on `smTRANSCODE_FAILRECORDDATA`, so the next `CheckMaxDamage()` reports the damage limit again.

Client-side `wLimitDamage[8]` obfuscation (`src/game/combat/Damage.cpp`): The array stores XOR-obfuscated damage/crit limits with a checksum word. The checksum integrity check: `wDamage[0]*3 + wDamage[1]*5 + wDamage[2]*7 + wDamage[3]*9 == wDamage[4]` (evaluated on decoded/plaintext values before XOR). Encoding applies `wLimitDamage[5]` (a time-based word) as XOR key.

### Attack-Rate Limiting

```c
// src/server/Svr_Damge.cpp:132-153 (rsRecvAttackData_Old)
if ((dwPlayServTime - lpPlayInfo->dwAttackTime) > 5000) {
    lpPlayInfo->dwAttackTime = dwPlayServTime;
    if (lpPlayInfo->AttackCount >= 40) {
        // Send SET_BLACKLIST warning (code 1823)
        if (lpPlayInfo->AttackCount >= 80)
            lpPlayInfo->BadPlayer = TRUE;
        return FALSE;
    }
    lpPlayInfo->AttackCount = 0;
}
```

Threshold: 40 attacks / 5 seconds → warning (code 1823); 80 / 5 seconds → `BadPlayer = TRUE` (all attacks silently rejected).

NPC attacks are excluded from the attack counter: counter only increments when `!lpChar || lpChar->smCharInfo.State != smCHAR_STATE_NPC` (`src/server/Svr_Damge.cpp:129`).

### Replay / Reorder Protection

```c
// src/server/Svr_Damge.cpp:4318-4335
if (lpTransAttackData->AttackCount <= lpPlayInfo->DamagePacketCount ||
    lpTransAttackData->dwTime <= lpPlayInfo->dwDamagePacketTime) {
    return FALSE;  // stale or replayed packet
}
lpPlayInfo->DamagePacketCount = lpTransAttackData->AttackCount;
lpPlayInfo->dwDamagePacketTime = lpTransAttackData->dwTime;
```

Exception: `SKILL_PLAY_FALCON`, `SKILL_PLAY_MAGNETIC_SPHERE`, `SKILL_PLAY_CHARGING_STRIKE`, `SKILL_PLAY_SHADOW_MASTER`, `SKILL_PLAY_DIVINE_PIERCING` — these multi-hit skills bypass the monotonic check (`src/server/Svr_Damge.cpp:4315`). For area packets, `SKILL_PLAY_ENCHANT_WEAPON` also bypasses the check (`src/server/Svr_Damge.cpp:5343`).

### Speed Protection (Client-Side)

`LockSpeedProtect()` / `UnlockSpeedProtect()` (`src/game/combat/Damage.cpp:1083–1165`) capture hashes of `FrameStep`, `AttackSkil` before and after an attack. If the hash changes (e.g., a speed hack modifies these), the client sends `smTRANSCODE_WARNING_CLIENT` to the server with `WParam = 100` (speed change) or `WParam = 101` (skill code change).

---

## Packet Flow: Old vs New Protocol

There are two versions of both attack types:

| Opcode | Struct | Handler | Notes |
|--------|--------|---------|-------|
| `smTRANSCODE_ATTACKDATA` (0x48470030) | `TRANS_ATTACKDATA` | `rsRecvAttackData_Old()` at line 96 | Legacy single-target (no skill processing) |
| `smTRANSCODE_ATTACK_DAMAGE` (0x50322000) | `TRANS_ATTACKDATA2` | `rsRecvAttackData()` at line 4274 | Current single-target |
| `smTRANSCODE_SKIL_ATTACKDATA` (0x48470035) | `TRANS_SKIL_ATTACKDATA` | `rsRecvRangeAttackData_Old()` at line 727 | Legacy area (no skill processing) |
| `smTRANSCODE_RANGE_DAMAGE` (0x50322010) | `TRANS_SKIL_ATTACKDATA2` | `rsRecvRangeAttackData()` at line 5314 | Current area |

`rsRecvAttackData()` decodes the new packet, validates it, applies skills, then calls `rsRecvAttackData_Old()` with `Type=TRUE` (which skips the old-format checksum validation). `src/server/Svr_Damge.cpp:4486`.

`rsRecvRangeAttackData_Old()` calls `RecvRangeAttack()` (the no-argument variant at line 2434, which is mostly the legacy commented-out version) without skill processing.

`rsRecvRangeAttackData()` handles the full pipeline: checksum, limits, `rsSetSkillRangeAttack()`, `AddRangeForceOrbPower()`, `rsBillingItemSkill()`, then `RecvRangeAttack(lpPlayInfo, &TransSkillAttackData, AreaNum, SkillCode)` (area-indexed variant at line 1624).

---

## DefaultDamage Fallback

```c
// src/server/Svr_Damge.cpp:38-49
WORD rsDefaultDamage[10][2] = {
    {7,14}, {17,40}, {25,50}, {45,74}, {50,80},
    {55,86}, {60,90}, {65,100}, {70,110}, {70,110}
};
```

Used when `lpPlayInfo->BadPlayer == 2 || BadPlayer == 4` to cap incoming attack power to level-appropriate defaults:
```c
// src/server/Svr_Damge.cpp:244-253
cnt = lpPlayInfo->smCharInfo.Level / 10;  // index 0-8
if (cnt < 1 || cnt > 8) cnt = 1;
cnt = GetRandomPos(rsDefaultDamage[cnt][0], rsDefaultDamage[cnt][1]);
if (cnt < lpTransAttackData->Power)
    lpTransAttackData->Power = cnt;
```

---

## Vampire Cuspid Premium Item (Life Steal on Hit)

`rsBillingItemSkill()` (`src/server/Svr_Damge.cpp:6054`) is called after each hit. If the player has an active Vampire Cuspid prime item:
```c
// src/server/Svr_Damge.cpp:6080-6082
fp1 = float(lpPlayInfo->smCharInfo.Strength + (float)Power / 10.0f) / 20.0f;
fp2 = 1.0f + (float)HitMonsters / 10.0f;
fps = fp1 * fp2 * HitMonsters + 1.0f;
// Sends smTRANSCODE_VAMPRIC_CUSPID with WParam=(int)fps as HP to restore
```

Vampire Cuspid EX uses divisors `15.0f` and `7.0f` instead of `20.0f` and `10.0f`, and uses `smTRANSCODE_VAMPRIC_CUSPID_EX` (`src/server/Svr_Damge.cpp:6117`).

`rsBillingItemSkill` returns early (no life steal / mana regen) for: Roar, Metal Golem, Compulsion, Extinction, Recall Wolverin, Fire Elemental, Distortion, PetAttack1/2, or if in Castle Field area (`src/server/Svr_Damge.cpp:6062–6067`). Also returns early if `lpChar` is NPC or has `smCHAR_MONSTER_USER` brood (pet/summon).

---

## Monster Damage Kill / EXP Attribution

`rsRecordCharDamage()` (`src/server/Svr_Damge.cpp:5871`) tracks per-attacker accumulated damage on a monster in `lpChar->lpAttackDamageList[]`. This list determines EXP split on monster death. For BlessCastle crystals and tower targets, damage is grouped by clan code, not individual player. The function is called from multiple sites after `Life[0] -= cnt` whenever `lpChar->lpAttackDamageList || lpChar->lpAttackDamageList_BlessCastle` is non-null.

---

## Client-Side Target Selection Functions

These prepare the `lpTransSkill_AttackData->dwTarObjectSerial[]` array and `lpSelected_Char[]` before calling `dm_SendRangeDamage()`.

| Function | Location | Behavior |
|----------|----------|---------|
| `dm_SelectRange(x,y,z,range,useAR,count)` | `src/game/combat/Damage.cpp:462` | Sphere selection; optional accuracy roll per target; optional max count |
| `dm_SelectRange(x,y,z,range,useAR)` | `src/game/combat/Damage.cpp:519` | Overload wrapper (no count limit) |
| `dm_SelectRangeBox(lpCurChar,rect,useAR)` | `src/game/combat/Damage.cpp:526` | Box selection in attacker-local space (uses `GetMoveLocation` rotation) |
| `dm_SelectDamageCount(char,count,size)` | `src/game/combat/Damage.cpp:575` | Select up to `count` nearest enemies within `size` radius |
| `dm_SelectDamageCount(char,target,count,size)` | `src/game/combat/Damage.cpp:630` | Chain-hit variant: primary target first, then nearest |
| `dm_SelectDamageChainCount(char,target,count,size)` | `src/game/combat/Damage.cpp:691` | True chain: each next target must be near the previous target |
| `dm_AddRangeDamage(char)` | `src/game/combat/Damage.cpp:774` | Manually add a specific target |

All exclude targets with `smCHAR_MONSTER_USER` brood (player-controlled creatures like pets). Height check: `abs(dy) < 65` for most, `< 70` for chain variants.

---

## Non-obvious Conventions and Gotchas

1. **Fixed-point coordinates**: All `x`, `y`, `z` in attack packets are fixed-point with scale 256 (`fONE = 256`, `FLOATNS = 8`). The server shifts right by `FLOATNS=8` before distance checks: `dx = (pX - lpChar->pX) >> FLOATNS`. Range check `dx*dx + dz*dz > 800*800` is in **world units** (after shift). Absolute `y` check is `abs(y) > 100` world units.

2. **Element encoding in `AttackState`**: Upper 16 bits carry element info in two sub-fields: bits 16–19 hold `(sITEMINFO_* + 1)`, bits 20–31 hold the elemental sub-damage. A value of `sITEMINFO_NONE = 15` (stored as `16` in bits 16–19) means element bypasses resistance. Dead Ray uses this.

3. **`Absorption` vs `Resistance`**: `Absorption` is physical armor percentage that reduces all damage universally. `Resistance[]` is per-element and applies only to elemental sub-damage (not always the full `Power`). Resistance is applied first, then Absorption. Both are server-authoritative.

4. **Server re-rolls the random**: The client sends `Power[Min, Max]`; the server calls `GetRandomPos(Power[0], Power[1])` independently. The client's animation damage estimate (returned by `dm_SendTransDamage`) will differ from actual server damage.

5. **`Critical[1]` is NOT a crit modifier** — it is the attacker's primary stat sent as context for magic skill formulas on the server. It only influences magic skill damage (e.g., `SKILL_HOLY_BOLT.Damage[pt][0] + Critical[1] / 8`). It does not affect the critical hit probability roll.

6. **Combat packet cipher is keyed on the object serial**: `dm_EncodePacket` / `dm_DecodePacket` use the client's `dwObjectSerial`, so the server decodes with `lpPlayInfo->dwObjectSerial`; the cipher is obfuscation, not authentication.

7. **`PK_POWER_DIVIDE = 5`**: PvP damage is always one-fifth of the computed monster damage. There is no separate PvP stat or resistance system — just this divisor applied server-side before forwarding. Elemental resistances of the PvP target are applied (in the new protocol path) before dividing.

8. **`LIMIT_PK_LEVEL = 20`**: Characters at level 20 or below cannot participate in PK. The old protocol path checks both attacker and defender exceed this level, or attacker has AdminMode. The new protocol delegates this check to `rsSendAttackDataToUser()` which also handles PKField configuration.

9. **`HolyValor` extra damage**: `src/server/Svr_Damge.cpp:402–410` — if attacker has HolyValor buff active, hitting an UNDEAD target adds `cnt * HolyValor_Param / 100` additional damage on top of standard damage. Applied after absorption.

10. **`BadPlayer` values 2 and 4**: These are "soft ban" states where the player's damage is capped to level-default values (`rsDefaultDamage`), not fully rejected. `BadPlayer = TRUE (1)` drops all attacks silently.

11. **BillingItemSkill exclusions**: `rsBillingItemSkill` returns early (no life steal / mana regen) for: Roar, Metal Golem, Compulsion, Extinction, Recall Wolverin, Fire Elemental, Distortion, PetAttack1/2, or if in Castle Field area. `SKILL_PLAY_SOUL_SUCKER` is NOT in this exclusion list.

12. **`SKILL_PLAY_SOUL_SUCKER` does NOT bypass ForceOrb** (corrected from earlier version): The ForceOrb bypass list (`src/server/Svr_Damge.cpp:3993`) contains: RAGEOF_ZECRAM, SPARK_SHIELD, FALCON, DANCING_SWORD, SUMMON_MUSPELL, PET_ATTACK, PET_ATTACK2. Soul Sucker is not in this list.

13. **Power >= 9000 hard reject**: In `rsRecvAttackData_Old()` at `src/server/Svr_Damge.cpp:171–185`, if `Power >= 9000`, the server logs blacklist code 1821 and sets `BadPlayer = TRUE`. This is independent of `sLimitDamage`.

14. **7-second activity timeout**: `rsRecvAttackData_Old()` at line 188: if the absolute difference between current server time and `lpPlayInfo->dwRecvTimePlayBuff` exceeds 7 seconds, the attack packet is silently dropped. This guards against replayed attacks from a disconnected session.

---

## Cross-Links

- **Skills**: See [`docs/gameplay/skills.md`](./skills.md) for skill code constants, level tables, skill effect parameter arrays (e.g., `SKILL_RAVING.Damage[]`, `SKILL_HOLY_BOLT.Damage[][]`, `SKILL_FIRE_BALL.Damage[][]`), server-side skill buff registration (`rsRecvProcessSkill()`), and packet formats for `SendProcessSKillToServer()`/`SendCancelSkillToServer()`.
- **Player stats**: See [`docs/gameplay/players-classes-stats.md`](./players-classes-stats.md) for how `Attack_Rating`, `Attack_Damage`, `Critical_Hit`, `Defence`, and `Absorption` are derived from base stats and equipment.
- **Character struct**: See [`docs/gameplay/character-system.md`](./character-system.md) for `smCHAR` and `smCHAR_INFO` full struct documentation.
- **Networking**: See `docs/networking/` for packet encoding, socket management, and server topology relevant to how attack packets are routed (area server vs user server vs main server).
- **Monsters**: The `smMonsterInfo.DamageStunPers` field controlling stun chance is loaded from `.inf` monster data files — see [`docs/data/monster-inf-format.md`](../data/monster-inf-format.md) for the data file format.

---

## Open Questions / Unverified Items

- **PvP distance checks in `RecvRangeAttack_User()`**: Resolved — see § Area PvP path above. The attacker-origin check at line 1212 is active; the per-target check at line 1239 is commented out (server trusts client-supplied serial list).
- **`RecvRangeAttack()` no-arg variant at line 2434**: The function body is largely inside a `/* ... */` comment block, making it a near-empty stub. It appears the old protocol area path (`rsRecvRangeAttackData_Old`) relies on this stub and may not properly process damage for stage-based area attacks.
