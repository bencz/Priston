# Status Effects, Buffs & Debuffs

## Purpose

This document is an exhaustive reference for every timed status effect — beneficial buffs and
harmful debuffs — in the Priston Tale (Classic) codebase. It covers the data structures that hold
effect state, the exact formulas used to calculate durations and modifiers, the server-side upkeep
logic that expires effects each tick, and the packet protocol that synchronises effect visuals to
other clients.

**Authoritative side**: All buff/debuff *application* and *expiry* is server-authoritative. The
client receives effect packets embedded in `smTRANS_PLAYDATA` (code `smTRANSCODE_TRANSPLAYDATA`)
and performs only visual/animation responses — it never advances or expires buff timers. The lone
exception is cosmetic counter-decrement for the local player's `PlayVanish`, `PlaySlowCount`, and
`PlayPoison` (client-predicted, server corrects via damage packets).

---

## Key Files

| File | Role |
|---|---|
| `src/network/protocol/smPacket.h` | `smPLAYBUFF` movement struct; `smTRANS_PLAYDATA`; `smEFFECT_ITEM`; `rsPLAYINFO` buff timer fields (lines 938–1600) |
| `src/game/actors/character.h` | `smCHAR` transient debuff fields (`PlaySlowCount`, `PlayStunCount`, etc., lines 625–641); `SKILL_PLAY_*` constants |
| `src/game/actors/character.cpp` | Init of all debuff fields (line 1251–1266); player-side per-tick decrement (lines 4400–4444); monster-side per-tick decrement (lines 6029–6068); `MakeTransPlayData()` — serialises effects into outgoing packet (lines 10814–10945); `GetResistancePower()` (line 125); Succubus curse application (lines 5757–5769); client-side skill debuff switch (lines 8945–9000) |
| `src/game/skills/SkillSub.cpp` | Client-side skill invocation; calls `SendProcessSKillToServer()` for persistent buffs |
| `src/network/dispatch/netplay.cpp` | Client packet dispatcher; `SendProcessSKillToServer()` (line 10401); `SendCancelSkillToServer()` (line 10363); `RecvProcessSkill()` — applies buff state locally from server echo (line 3670) |
| `src/server/OnSever.cpp` | `rsRecvProcessSkill()` (line 31254) — server buff registration; `rsCancelSkill()` (line 31075) — full or selective buff clearing; `rsPlayHolyMind()` (line 15054); `rsPlayHealing()` (line 14962); `rsPlayGrandHealing()` (line 15012); zero-init on player connect (lines 11488–11574) |
| `src/server/Svr_Damge.cpp` | Buff effect on outgoing player damage (lines 3742–3919); incoming damage reduction via PhysicalAbsorb / Berserker / Vague / VirtualLife / EnergyShield / GodlyShield / Compulsion (lines 946–1067); ice-attribute slow on hit (lines 321–356); VenomSpear poison application (line 1811); stun application from skills (lines 1490, 2032, 2046); curse attack/defense reduction (lines 4421–4426) |
| `src/presentation/effects/hoAssaParticleEffect.h` | `STINGRAY_POSION_TIME` constant (line 325) |

---

## Core Structures

### `smPLAYBUFF` (smPacket.h:1741)

This struct represents **one frame-slot** of a character's position/animation buffer. It does
**not** carry buff/debuff state — it carries movement snapshots. The name is confusing but the
"PlayBuff" ring-buffer is strictly a motion-interpolation mechanism.

```cpp
struct smPLAYBUFF {
    int    x, y, z;      // world position (fixed-point)
    DWORD  frame;        // animation frame counter (high byte = selection index)
    short  angle[4];     // [0-2] xyz angles, [3] = action/motion code

    short  wStickItems[4];  // equipped item slots (body/left/right/skill)
    DWORD  dwTargetSerial;  // target object serial
};
```

Constants (`smPacket.h:938–939`): `srPLAYBUFF_MAX = 4`, `srPLAYBUFF_MASK = 3` — the PLAYDATA
transport ring holds at most 4 motion-frame slots per update packet.

### `smTRANS_PLAYDATA` (smPacket.h:1803)

The primary position-update packet (`smTRANSCODE_TRANSPLAYDATA = 0x48470013`). Immediately
following the struct, the server/client appends a variable-length array of `smTRANS_PLAYBUFF`
(motion key frames) and then zero or more `smEFFECT_ITEM` sub-packets.

```cpp
struct smTRANS_PLAYDATA {
    int    size, code;
    DWORD  dwObjectSerial;  // character sending the update
    DWORD  dwTarget;        // target serial (movement chase)
    int    PlayBuffCnt;     // count of smTRANS_PLAYBUFF entries that follow
    int    StartPosi;       // ring-buffer start position
    int    Hp[2];           // [0] current, [1] max life
    DWORD  dwAutoCharCode;  // auto-char code (monsters only)
    short  wArea[2];        // field codes
    BYTE   bUpdateInfo[4];  // version counters for re-sync triggers
    BYTE   bEventInfo[4];   // per-frame event flags:
                            //   [0] = unused
                            //   [1] = (PotionLog & 0x0F) | (AttackCritcal & 0xF)<<4
                            //   [2] = dwDispAppSkill (SKILL_APPMASK_* bitmask)
                            //   [3] = count of appended effect sub-packets
    WORD   Level;           // the character's level
};
```

`bEventInfo[2]` carries `dwDispAppSkill`, which is a bitmask of *active persistent skill visual
flags* (`SKILL_APPMASK_EXTREME_SHIELD`, `SKILL_APPMASK_PHYSICAL_ABSORB`, etc.).

### `smEFFECT_ITEM` (smPacket.h:1822)

Sub-packets appended to `smTRANS_PLAYDATA` to convey active debuff/effect visuals:

```cpp
struct smEFFECT_ITEM {
    int    size, code;   // code = smTRANSCODE_EFFECT_* discriminator
    DWORD  dwItemCode;   // semantic depends on effect type (see below)
    int    ColorBlink;   // secondary parameter
    short  sColors[4];   // color data (zeroed for status effects)
    DWORD  DispEffect;   // tertiary parameter (usually 0 for debuffs)
    int    BlinkScale;   // usually 0 for debuffs
};
```

Effect codes used for status/buff sync (all defined in `smPacket.h:159–172`):

| Constant | Value | Meaning |
|---|---|---|
| `smTRANSCODE_EFFECT_STUN` | `0x48478004` | Stun active |
| `smTRANSCODE_EFFECT_CURSE` | `0x48478006` | HolyPower (damage boost) active |
| `smTRANSCODE_EFFECT_CURSE_LAZY` | `0x48478007` | Curse Lazy on a monster: clients keep `CurseLazy2` on it for `KeptAuraSeconds` per packet |
| `smTRANSCODE_EFFECT_ICE` | `0x48478008` | Slow/ice active |
| `smTRANSCODE_EFFECT_POISION` | `0x4847800A` | Poison active |
| `smTRANSCODE_EFFECT_VANISH` | `0x4847800C` | Vanish / Vague cloaking active |
| `smTRANSCODE_EFFECT_CURSE_QUEST` | `0x48479011` | Quest curse active |
| `smTRANSCODE_EFFECT_KEEPSKILL` | `0x48479020` | Persistent skill still active (ForceOfNature, HallOfValhalla, invincibility) |
| `smTRANSCODE_EFFECT_FORCEORB` | `0x48479010` | Force Orb active |
| `smTRANSCODE_EFFECT_PERSHOP` | `0x4847800E` | Personal shop sign |
| `smTRANSCODE_EFFECT_LOWPET` | `0x4847800F` | Low-level pet |
| `smTRANSCODE_EFFECT_CLANMGR` | `0x48479000` | Clan management flag |
| `smTRANSCODE_EFFECT_ITEM` | `0x48478000` | Equipped item visual |
| `smTRANSCODE_EFFECT_WEAPON` | `0x48478002` | Weapon enchant visual |

### Transient Debuff Fields in `smCHAR` (character.h:625–641)

These fields live directly in the `smCHAR` object and represent **server-side live debuff state**
for every entity (players and monsters). They are decremented each server tick.

| Field | Type | Meaning |
|---|---|---|
| `PlaySlowCount` | `int` | Ticks remaining under a slow effect (positive = slowed; negative = monster rooted). 0 = no slow. |
| `PlaySlowSpeed` | `int` | Speed multiplier while slowed (0–255 scale; 256 = full speed, 180 ≈ 70%). |
| `PlayStunCount` | `int` | Ticks remaining in stun/neutral state. Prevents AI movement and PvP socket sends. |
| `PlayStopCount` | `int` | Ticks remaining in full stop (monster-only). |
| `PlayHolyMind[2]` | `short[2]` | `[0]` = damage reduction % applied to this entity's outgoing attack; `[1]` = ticks remaining. |
| `PlayHolyPower[2]` | `short[2]` | `[0]` = damage boost % on outgoing attacks; `[1]` = ticks remaining. |
| `PlayPoison[2]` | `short[2]` | `[0]` = HP damage per tick-pair; `[1]` = ticks remaining. |
| `PlayHolyIncantation[2]` | `short[2]` | `[0]` = saved `smCHAR_MONSTER_*` brood (converts monster temporarily); `[1]` = ticks. |
| `PlayVanish` | `int` | Ticks remaining in Vanish/Blade-of-Blaze invisibility. |
| `PlayCurseQuest` | `int` | Quest curse flag (non-zero = quest curse active). |
| `dwWarCryTime` / `WarCryDamage[2]` / `WarCryCritical` | `DWORD` / `int[2]` / `int` | Martial Artist's War Cry on a monster: server time it ends, the attack damage it took and gives back, and the (negative) critical chance it adds against the monster. |
| `dwVisTenusTime` / `VisTenusLife` / `VisTenusDamage[2]` / `VisTenusSkillDamage[2]` / `VisTenusScale` | `DWORD` / `int` / `int[2]` / `short[2]` / `short` | Magician's Vis Tenus on a monster: when it ends (server or client time), the maximum life, attack damage and skill damage it took and the server gives back, and the size the client restores. |
| `PlayVague` | `int` | Ticks remaining for Vague evasion skill. |
| `PlayDistortion` | `int` | Ticks remaining in Distortion (Magician's movement-distort visual). |
| `PlayInvincible` | `int` | Ticks of invincibility from special items. |
| `CheckFlagIce` | `BOOL` | TRUE while ice visual should render footprints (`SIceFootInfo`). |
| `AttackIce` | `int` | Ice-hit particle counter (>0 fading in, <0 fading out, 0 = none). Toggled when `PlaySlowCount` expires. |
| `DispPoison` | `int` | Poison visual fade counter (>0 fading in, <0 fading out). |

### Persistent Skill-Buff Timers in `rsPLAYINFO` (smPacket.h:1366–1476)

These fields are **player-only** and live in `rsPLAYINFO` on the server. They use absolute wall-
clock timestamps (millisecond `DWORD` from `dwPlayServTime`). A timer value of 0 means inactive;
a value greater than the current `dwPlayServTime` means the buff is live.

| Field pair | Skill | Job | Effect |
|---|---|---|---|
| `dwSkill_AutoMation_Time` / `_Param` | Automation | Mechanician | Adds % to gun/crossbow max damage (`Svr_Damge.cpp:3757`). Param = bonus %. |
| `dwSkill_Maximize_Time` / `_Param` | Maximize | Mechanician | Adds % to weapon max damage beyond min (`Svr_Damge.cpp:3742`). |
| `dwSkill_PhysicalAbsorb_Time` / `_Param` | Physical Absorb | Mechanician | Subtracts flat damage from incoming hits (`Svr_Damge.cpp:946`). Param = flat HP reduction. Returns FALSE (no damage) if result ≤ 0. |
| `dwSkill_ExtreamShield_Time` / `_Param` | Extreme Shield | Mechanician | Inserts block rate into `AttackState` high bytes; used in client block check (`Svr_Damge.cpp:956`). |
| `dwSkill_HolyBody_Time` / `_Param` | Holy Body | Knight | Reduces undead attack power by Param % before it hits the Knight (`OnSever.cpp:8430`). |
| `dwSkill_HolyValor_Time` / `_Param` | Holy Valor | Knight | Adds Param % damage bonus against undead monsters (`Svr_Damge.cpp:402`). Party-distributed via `rsRecvSkillPartyUser`. |
| `dwSkill_HolyReflection_Time` / `_Param` | Holy Reflection | Priestess | Returns Param % of undead monster's own attack as damage back (`OnSever.cpp:31756`). |
| `dwSkill_EnchantWeapon_Time` / `_Param` | Enchant Weapon | Magician | Applies ice attribute to hits; on ice-attribute hit, slows target (`Svr_Damge.cpp:323`). Param low byte = skill level (determines slow speed). |
| `dwSkill_MetalArmor_Time` / `_Param` | Metal Armor | Mechanician | Subtracts Param flat damage from incoming hits (`Svr_Damge.cpp:969`). |
| `dwSkill_SparkShield_Time` / `_Param` | Spark Shield | Mechanician | Block-rate enhancement; on block, returns damage to attacker. Param encodes low/high damage values. |
| `dwSKill_Falcon_Time` / `dwSKill_Falcon_Damage[2]` | Falcon / Golden Falcon | Archer | Passive companion-attack damage range. |
| `dwSkill_DivineInhalation_Time` / `_Param` | Divine Inhalation | Knight | Block-rate enhancement; Param = skill-level index. |
| `dwSkill_TriumphOfValhalla_Time` / `_Param` | Triumph of Valhalla | Atalanta | Adds Param flat to weapon max damage (`Svr_Damge.cpp:3779`). Mutually exclusive with Hall of Valhalla. |
| `dwSkill_VirtualLife_Time` / `_Param` | Virtual Life | Priestess | Reduces healing received by Param % but also reduces incoming damage by Param % (`Svr_Damge.cpp:981`). |
| `dwSkill_EnergyShield_Time` / `_Param` | Energy Shield | Magician | Converts Param % of incoming physical damage to mana drain (`Svr_Damge.cpp:992`). |
| `dwSkill_SpiritElemental_Time` / `_Param` | Spirit Elemental | Magician | Raises the Magician's spells' base damage by Param % (`rsSpellBoost`). Ends Third Anima. |
| `dwSkill_ThirdAnima_Time` / `_Param` | Third Anima | Magician (self or a Magician, Priestess or Shaman) | Raises the spells' base damage by Param % after Spirit Elemental (`rsSpellBoost`); Param holds the bonus of the caster's Spirit Elemental level from its saved record (`bSkillPoint`). Ends Spirit Elemental. |
| `dwSkill_VisTenus_Time` | Vis Tenus | Magician | The caster's next Vis Tenus waits for this time. |
| `dwSkill_DancingSword_Time` / `_Param` / `_DelayTime` | Dancing Sword | Magician | Auto-attack buff; Param low byte = target serial, high short = skill level. On ice-type hit, slows target for 5 s (`Svr_Damge.cpp:331`). |
| `dwSkill_Vanish_Time` / `_Param` | Vanish, Blind | Pikeman, Assassin | First-hit damage bonus; server consumes the buff on next outgoing attack. `StealthDamagePercent`/`StealthSightPercent` read the Vanish tables for the Pikeman and the Blind tables for the Assassin. Param = skill-level index. |
| `dwSkill_Compulsion_Time` / `_Param` | Compulsion | Pikeman/Atalanta | Flat damage subtraction on incoming hits (`Svr_Damge.cpp:1005`). |
| `dwSkill_MagneticSphere_Time` / `_Param` | Magnetic Sphere | Mechanician | Area-pull skill timer. |
| `dwSkill_Berserker_Time` / `_Param` | Berserker | Fighter | Outgoing: adds flat `SKILL_BERSERKER.AddAttack[level]` to power (`Svr_Damge.cpp:3825`). Incoming: subtracts `SKILL_BERSERKER.SubAbsorb[level]` absorption (`Svr_Damge.cpp:1016`). Param = skill-level index. |
| `dwSkill_AssassinEye_Time` / `_Param` | Assassin Eye | Pikeman | Adds `SKILL_ASSASSIN_EYE.AddCritical[level]` to critical multiplier on critical hit (`Svr_Damge.cpp:3932`). Param = level index. |
| `dwSkill_Vague_Time` / `_Param` | Vague | Pikeman | Evasion: random roll against `SKILL_VAGUE.EvasionPercent[level]`; on success returns `smTRANSCODE_SUCCESS_EVATION` and returns FALSE (no damage) (`Svr_Damge.cpp:1029`). |
| `dwSkill_Alas_Time` / `_Param` | Alas | Assassin (party) | Extra evasion against monsters and players, rolled with Vague's by `rsBuffEvades` (`Svr_Damge.cpp`). A running Alas is not refreshed. |
| `dwSkill_AdventMigal_Time` / `_Param` | Advent Migal | Shaman (party) | Adds `SKILL_ADVENT_MIGAL.Damage` to each single-target hit in `rsSetSkillPlus`. |
| `dwSkill_AdventMidranda_Time` | Advent Midranda | Shaman (party) | No server effect; with Migal it lets a party member echo Mourning of Pray. |
| `dwSkill_RainMaker_Time` / `_Param` | Rain Maker | Shaman | Subtracts `SKILL_RAIN_MAKER.Absorb` from incoming monster and player damage (`rsAbsorbByBuff`); a hit it absorbs whole does nothing. |
| `dwSkill_PowerEnhancement_Time` / `_Param` / `_Caster` | Power Enhancement | Mechanician (party) | Raises the attack damage single-target hits roll from (`rsRaiseAttackDamage`): both bounds for the caster (`_Caster` 1), half on the maximum for members. Not refreshed while it runs. |
| `dwSkill_HolyBenedic_Time` / `_Param` | Holy Benedic | Knight (self, target, party) | `_Param` % more damage on undead monsters, after Holy Valor (`rsRecvAttackData_Old`). |
| `dwSkill_Talaria_Time` / `_Param` | Talaria | Atalanta (self or target) | Timer only; the server tells the player when it starts and ends (`smTRANSCODE_TALARIA`), the move speed is client-side. |
| `dwSkill_Amplified_Time` / `_Param` | Amplified | Pikeman | Raises both bounds of the attack damage single-target hits roll from by `SKILL_AMPLIFIED.Damage` % (`rsRaiseAttackDamage`) and subtracts the negative `SKILL_AMPLIFIED.Absorb` from incoming damage, after Nerves of Steel. |
| `dwSkill_BloodyBerserker_Time` / `_Param` | Bloody Berserker | Fighter | Adds `SKILL_BLOODY_BERSERKER.Damage` to every single-target hit (`rsSetSkillPlus`) and subtracts the negative `SKILL_BLOODY_BERSERKER.Absorb` from incoming damage, before Rain Maker. |
| `dwSkill_NervesOfSteel_Time` / `_Param` | Nerves of Steel | Martial Artist | Subtracts `SKILL_NERVES_OF_STEEL.Absorb` from incoming monster and player damage, after Rain Maker (`rsAbsorbByBuff`). |
| `dwSkill_SummonRamiel_Time` / `_Param` | Summon Ramiel | Priestess | While it runs the companion's hits are rolled and `SKILL_SUMMON_RAMIEL.Block` % of monster and player hits are blocked (`rsBuffEvades`; ePT blocks player hits only, v3215 both). |
| `dwSkill_BlessingKrishna_Time` / `_Param` | Blessing Krishna | Priestess | Subtracts `SKILL_BLESSING_KRISHNA.Absorb` from incoming player damage, after Amplified (`rsAbsorbByBuff`). |
| `dwSkill_ForceOfNature_Time` / `wSkill_ForceOfNature_Param[2]` | Force of Nature | Archer | Adds `Param[0]` flat to non-falcon attacks; `Param[1]` bonus to falcon. Applied to all nearby party members too (`OnSever.cpp:31613`). |
| `dwSkill_GodlyShied_Time` / `_Param` | Godly Shield | Knight | Reduces incoming damage by `SKILL_GODLY_SHIELD.AbsorbPercent[level]`% (`Svr_Damge.cpp:1058`). |
| `dwSkill_GodsBless_Time` / `_Param` | God's Bless | Knight | Adds `Param` flat to outgoing attack power (`Svr_Damge.cpp:3848`). |
| `dwSkill_HallOfValhalla_Time` / `wSkill_HallOfValhalla_Param[2]` | Hall of Valhalla | Atalanta | `Param[0]` = bonus evasion; `Param[1]` = flat damage added (same as TriumphOfValhalla formula). Area buff — applies to nearby allies (`OnSever.cpp:31660`). Mutually exclusive with TriumphOfValhalla. |
| `dwSkill_FrostJavelin_Time` / `_Param` | Frost Javelin | Atalanta | On javelin hit with ice type: slows for `SKILL_FROST_JAVELIN.IceTime[level]` ticks at `SKILL_FROST_JAVELIN.SpeedSubPercent[level]`% speed reduction (`Svr_Damge.cpp:350`). Also adds ice-attribute damage to javelin throw (`Svr_Damge.cpp:3859`). |
| `dwSkill_RegenerationField_Time` | Regeneration Field | Priestess | Passive HP/MP regen aura (timer only; regen logic elsewhere). |
| `dwSkill_SummonMuspell_Time` / `_Param` | Summon Muspell | Priestess | Summon timer. |

### Curse Timers in `rsPLAYINFO` (smPacket.h:1485–1492)

| Field | Meaning |
|---|---|
| `dwCurse_Attack_Time` | Absolute expiry time for attack-debuff curse on this player. |
| `dwCurse_Attack_Param` | Percent reduction to outgoing attack power while cursed. |
| `dwCurse_Defence_Time` | Absolute expiry time for defense-curse (incoming damage increase). |
| `dwCurse_Defence_Param` | Flat additional damage added to incoming hits. |

---

## Debuff Types, Application, and Mechanics

### 1. Slow / Freeze (`PlaySlowCount`, `PlaySlowSpeed`)

**Source**: Skill hits (client-side), monster attacks, and server-side ice-attribute processing.

**Application** (multiple paths):

**Client-side** (player vs. player / PvP skill hit), `character.cpp:8945–8990`:
```
// Param1 = skill code, Param2 = duration in seconds (server-encoded)
case SKILL_PLAY_GROUND_PIKE:
    PlaySlowCount = GetResistancePower( Param2*70, sITEMINFO_ICE );
    PlaySlowSpeed = 180;    // ~70% speed
    AttackIce = 1;

case SKILL_PLAY_GLACIAL_SPIKE / SKILL_PLAY_ICE_CRYSTAL:
    PlaySlowCount = GetResistancePower( Param2*70, sITEMINFO_ICE );
    PlaySlowSpeed = 200;    // ~78% speed

case SKILL_PLAY_DISTORTION:
    PlaySlowCount = Param2 * 70;        // no resistance check
    PlaySlowSpeed = 210;                // ~82% speed
    PlayDistortion = PlaySlowCount;     // also activates visual distortion

case SKILL_PLAY_ENCHANT_WEAPON:
    PlaySlowCount = GetResistancePower( 100, sITEMINFO_ICE );   // ~1.4 s base
    PlaySlowSpeed = Param2 * 70;        // speed from server param

case SKILL_PLAY_DANCING_SWORD:
    PlaySlowCount = GetResistancePower( 140, sITEMINFO_ICE );   // ~2 s base
    PlaySlowSpeed = Param2 * 70;

case SKILL_PLAY_FROST_JAVELIN:
    PlaySlowCount = GetResistancePower( 210, sITEMINFO_ICE );   // ~3 s base
    PlaySlowSpeed = Param2 * 70;
```

**Server-side** (ice attribute on EnchantWeapon/DancingSword/FrostJavelin/PetAttack hits), `Svr_Damge.cpp:321–356`:
```
// EnchantWeapon ice hit (3 s base):
lpChar->PlaySlowCount = 16 * 3;
lpChar->PlaySlowCount -= (lpChar->PlaySlowCount * len) / 100;  // len = ice resistance %
lpChar->PlaySlowSpeed = 230 - 10 * (level);                    // higher level = more slow
lpChar->PlayDistortion = 0;

// DancingSword ice hit (5 s base):
lpChar->PlaySlowCount = 16 * 5;
lpChar->PlaySlowCount -= (lpChar->PlaySlowCount * len) / 100;
lpChar->PlaySlowSpeed = 230 - 10 * (level);

// PetAttack ice hit (10 s base):
lpChar->PlaySlowCount = 16 * 10;
lpChar->PlaySlowCount -= (lpChar->PlaySlowCount * len) / 100;
lpChar->PlaySlowSpeed = 180;

// FrostJavelin ice hit:
lpChar->PlaySlowCount = 16 * SKILL_FROST_JAVELIN.IceTime[lpPlayInfo->dwSkill_FrostJavelin_Param];
lpChar->PlaySlowCount -= (lpChar->PlaySlowCount * len) / 100;
lpChar->PlaySlowSpeed = 240 - (240 * SKILL_FROST_JAVELIN.SpeedSubPercent[level]) / 100;
```

**Monster ice attacks** (ColdEye/Frozen monsters — `character.cpp:9003–9018`):
```
case snCHAR_SOUND_COLDEYE / snCHAR_SOUND_FROZEN:
    PlaySlowCount = GetResistancePower( 70*4, sITEMINFO_ICE );  // 4 s base
    PlaySlowSpeed = 200;

case snCHAR_SOUND_FROST / snCHAR_SOUND_DEATHKNIGHT:
    PlaySlowCount = GetResistancePower( 70*6, sITEMINFO_ICE );  // 6 s base
    PlaySlowSpeed = 200;
```

Web monster (`character.cpp:8746`):
```
PlaySlowCount = 70 * 2;    // 2 s, no resistance check
PlaySlowSpeed = 180;
```

SoD event monster slow (`OnSever.cpp:5403`):
```
PlaySlowCount = 16 * 15;   // 15 s
PlaySlowSpeed = 0;          // full stop
```

**`GetResistancePower()` formula** (`character.cpp:125`):
```
rs = lpCurPlayer->smCharInfo.Resistance[ResCode];  // ice resistance %
rs = clamp(rs, 0, 100);
result = (power * (100 - rs)) / 100;
if (result <= 0) result = 4;  // minimum 4 ticks even with full resistance
```

**Per-tick expiry** (`character.cpp:4400` for players, `character.cpp:6029` for monsters):
- Players: `PlaySlowCount--` each tick; when it reaches 0, `AttackIce = -AttackIce` (starts fade-out).
- Monsters: `PlaySlowCount` decrements toward 0 from positive, increments toward 0 from negative.

**Effect on movement** (`character.cpp:4092–4124`):
```
if (PlaySlowCount) {
    UserSlowSpeed = PlaySlowSpeed ? PlaySlowSpeed : 128;
    MoveSpeed = (MoveSpeed * UserSlowSpeed) >> 8;
}
```

**Effect on animation** (`character.cpp:4388`):
```
if (PlaySlowCount)
    FrameStep = (FrameStep * UserSlowSpeed) >> 8;
```

**`PlayDistortion`** is a parallel counter decremented alongside `PlaySlowCount`. It signals the
client to render the Distortion visual (warping effect) while the slow is active. Decrement:
`character.cpp:4406`.

**Stacking / refresh**: Setting `PlaySlowCount` always overwrites the existing value (no stacking).
Higher-level skills grant longer durations. Ice resistance reduces the duration but cannot reduce it
below 4 ticks.

---

### 2. Stun (`PlayStunCount`)

**Source**: Roar (Fighter), Shield Strike (Atalanta), Lightning Crystal (Bless Castle crystal
impact), BloodyKnight monster skill attack, Chimera monster skill attack, Babel boss spawn event,
SoD event.

**Application** (server-side via `rsSendAttackUser` → client-side via `TRANS_ATTACKDATA`):

Client-side direct set (`character.cpp:8947–8957`):
```
// Roar / Shield Strike (PvP):
bStunCount = lpCurPlayer->PlayStunCount;
lpCurPlayer->PlayStunCount = 0;                    // clear first
if (!bStunCount) {                                 // no stun stacking
    lpCurPlayer->PlayStunCount = GetResistancePower( Param2*70, sITEMINFO_BIONIC );
}
```

Server skill-attack stun (`Svr_Damge.cpp:1490`):
```
lpChar->PlayStunCount = 16 * 10;                   // 10 s base
lpChar->PlayStunCount = (lpChar->PlayStunCount * rs) / 100;  // rs = (100 - bionic-resistance)
```

BloodyKnight / Chimera monster stun (`character.cpp:9058`):
```
lpCurPlayer->PlayStunCount = 70 * 3;    // 3 s, no resistance
```

SoD event stun (`OnSever.cpp:5375`):
```
PlayStunCount = 16 * 10;    // 10 s
```

Babel monster stun on event open (`OnSever.cpp:17535`):
```
PlayStunCount = 16 * 8;     // 8 s
```

**Per-tick expiry** (`character.cpp:4411`, `character.cpp:6035`):
```
if (PlayStunCount > 0) PlayStunCount--;
```

**Stacking rule**: When a new stun is applied during an existing stun, the existing value is cleared
to zero first and then the new value is set (no refresh accumulation). See `character.cpp:8947`.

**Server effect**: `OnSever.cpp:9639` — if `PlayStunCount` is non-zero the monster's target lock is
cleared to null (`lprsPlayInfo = 0`), disabling all monster aggression. PvP socket sends are also
skipped while stun is active (`character.cpp:5712`).

---

### 3. Poison (`PlayPoison[2]`)

**Source**: Venom Spear skill (Pikeman/Atalanta, server-authoritative), Stingray monster attack,
KingBat monster attack (client-side for local player).

**Application** — Venom Spear (server-side, `Svr_Damge.cpp:1811`):
```
lpChar->PlayPoison[1] = SKILL_VENOM_SPEAR.Time[SkillPoint] * 17;   // ticks (17 ≈ 1 s)
lpChar->PlayPoison[0] = GetRandomPos( SKILL_VENOM_SPEAR.Damage[SkillPoint][0],
                                      SKILL_VENOM_SPEAR.Damage[SkillPoint][1] );
```

**Application** — Stingray / KingBat monster (`character.cpp:9029`):
```
len = GetResistancePower( 70 * STINGRAY_POSION_TIME, sITEMINFO_POISON );
// STINGRAY_POSION_TIME = 5   (hoAssaParticleEffect.h:325)
lpCurPlayer->PlayPoison[0] = 1;     // 1 HP per tick-pair
lpCurPlayer->PlayPoison[1] = len;   // ~5 s adjusted by poison resistance
```

**Per-tick damage** — player `character.cpp:4424`:
```
if (PlayPoison[1] > 0) {
    PlayPoison[1]--;
    if (PlayPoison[0] && (PlayPoison[1] & 1) == 0 &&
        MotionInfo->State != CHRMOTION_STATE_DEAD) {
        // damage every 2 ticks (~1/35 s interval)
        sinSetLife( sinGetLife() - PlayPoison[0] );
        if (sinGetLife() <= 0) sinSetLife(1);   // cannot kill; floor at 1 HP
    }
}
```

**Per-tick damage** — monster `character.cpp:6047`:
```
if (PlayPoison[1] > 0) {
    PlayPoison[1]--;
    if ((Counter & 0xF) == 0) {   // every 16 ticks (~0.23 s)
        smCharInfo.Life[0] -= PlayPoison[0];
        if (smCharInfo.Life[0] < 1) {
            smCharInfo.Life[0] = 1;
            PlayPoison[1] = 0;     // poison cannot kill monsters either
        }
    }
}
```

**Stacking**: `PlayPoison[1]` is always overwritten by the new application; no accumulation.

**Visual**: `DispPoison` counter fades a poison particle effect in (`DispPoison` increments 0→100)
when `PlayPoison[1] > 0`, and fades it out (negated, increments toward 0) when poison expires.

---

### 4. Holy Mind — Incoming Damage Reduction (`PlayHolyMind[2]`)

**Source**: Priestess Holy Mind skill (`smTRANSCODE_HOLYMIND` packet) and the Assassin's Wisp (a process-skill packet naming the aimed monster: `PlayHolyMind[0] = SKILL_WISP.Damage`, duration `SKILL_WISP.Time`). Both go through `ApplyHolyMind()` (`Svr_Damge.cpp`), which shortens the duration by the monster's bionic resistance.

**Application** (server-side, `OnSever.cpp:15054`):
```
int rsPlayHolyMind( smTRANS_COMMAND *lpTransCommand ) {
    time = lpTransCommand->LParam << 4;    // duration in ticks
    bio  = lpChar->smCharInfo.Resistance[sITEMINFO_BIONIC];
    bio  = clamp(bio, 0, 100);
    time = (time * (100 - bio)) / 100;    // bionic resistance reduces duration
    if (time > 0) {
        lpChar->PlayHolyMind[0] = lpTransCommand->WParam;   // % reduction
        lpChar->PlayHolyMind[1] = time;                      // ticks remaining
    }
}
```

**Effect on outgoing monster attack** (`character.cpp:14865`):
```
if (PlayHolyMind[1] > 0)
    TransAttackData.Power -= (TransAttackData.Power * PlayHolyMind[0]) / 100;
```

This means Holy Mind reduces the *damage that this entity deals*, not the damage it receives. It is
applied on the monster or NPC's outgoing attack packet before it is sent to the target player.

**Per-tick expiry** (`character.cpp:6041`):
```
if (PlayHolyMind[1] > 0) PlayHolyMind[1]--;
```

**Packet**: `smTRANSCODE_HOLYMIND = 0x484700D3`. Broadcast direction: Priestess client →
server → target entity's server record.

---

### 5. Holy Power — Outgoing Damage Boost (`PlayHolyPower[2]`)

**Source**: Applied at the client character level by a script path visible in `character.cpp:5164`:
```
lpTargetChar->PlayHolyPower[0] = GetRandomPos(10, 20);   // 10–20% boost
lpTargetChar->PlayHolyPower[1] = 16 * 20;                 // 20 s
```

**Effect on outgoing player attack** (`character.cpp:15227`):
```
if (PlayHolyPower[1]) {
    TransAttackData.Power += (TransAttackData.Power * PlayHolyPower[0]) / 100;
}
```

**Per-tick expiry** (`character.cpp:6044`):
```
if (PlayHolyPower[1] > 0) PlayHolyPower[1]--;
```

**Packet sync**: Serialised as `smTRANSCODE_EFFECT_CURSE` in `MakeTransPlayData()`, with
`dwItemCode = PlayHolyPower[1]` (ticks remaining) and `ColorBlink = 0`. Despite the confusing
name, this effect code is used for the HolyPower damage-boost visual, not a harmful curse.
(`character.cpp:10828`).

---

### 6. Vanish / Blade of Blaze (`PlayVanish`)

**Source**: Vanish skill (`SKILL_PLAY_VANISH = 0x1A`, Pikeman).

**Application** (server-side, `OnSever.cpp:31527`):
```
lpPlayInfo->dwSkill_Vanish_Time = dwPlayServTime + SKILL_VANISH.Time[point] * 1000;
lpPlayInfo->dwSkill_Vanish_Param = point;
```

**Client-side counter**: When the server confirms the skill (`smTRANSCODE_PROCESS_SKILL`), the
client sets a `PlayVanish` counter for local rendering. The field starts positive and counts down
to 0, at which point the motion-blur fade-out begins (`character.cpp:4409`). The field is cleared
to 0 when the Vanish skill is cancelled (`netplay.cpp:11042`).

**Effect on rendering**: `character.cpp:7873` and `character.cpp:8114` — the character is not
drawn (name plate and crown are suppressed) when `PlayVanish > 0`.

**Effect on outgoing damage** (server): On first attack during Vanish, the server adds a damage
bonus and then consumes the Vanish buff (`Svr_Damge.cpp:3802`):
```
lpTransAttackData->Power += (lpTransAttackData->Power * SKILL_VANISH.Damage[level]) / 100;
lpPlayInfo->dwSkill_Vanish_Time = 0;    // consumed on hit
lpPlayInfo->dwSkill_Vanish_Param = 0;
// sends smTRANSCODE_PROCESS_SKILL / SKILL_PLAY_VANISH to client to cancel the skill
```

**`PlayVague`**: The Vague skill (`SKILL_PLAY_VAGUE`) co-opts the same `smTRANSCODE_EFFECT_VANISH`
packet. `dwItemCode = PlayVanish` and `ColorBlink = PlayVague`. A positive `PlayVague` activates
the Vague evasion roll on the server and may share the cloaking visual.

**Per-tick expiry** (`character.cpp:4407`):
```
if (PlayVanish > 0) {
    PlayVanish--;
    if (PlayVanish <= 0 && dwM_BlurTime) dwM_BlurTime = dwPlayTime;
}
```

---

### 7. Stun-Stop (`PlayStopCount`)

**Source**: Server-assigned for monsters (rarely). Distinct from `PlayStunCount`.

**Effect**: Checked alongside `PlayStunCount` in condition `!PlayStunCount && !PlayStopCount`
before player socket sends (`character.cpp:5177`). Prevents movement.

**Per-tick expiry** (`character.cpp:6038`):
```
if (PlayStopCount > 0) PlayStopCount--;
```

---

### 8. Curse — Attack Debuff (`dwCurse_Attack_Time / _Param`)

**Source**: Succubus monster skill (SkillCurse == 103), `character.cpp:5757`.

**Application** (server authoritative, runs inside monster AI loop):
```
lpTargetPlayInfo->dwCurse_Attack_Time  = dwPlayServTime + SUCCUBUS_CURSE_TIME * 1000;
// SUCCUBUS_CURSE_TIME = 10  (character.cpp:38)  => 10 s
lpTargetPlayInfo->dwCurse_Attack_Param = GetRandomPos(10, 15);  // 10–15% attack reduction
```

**Effect on outgoing player damage** (`Svr_Damge.cpp:4421`):
```
if (lpPlayInfo->dwCurse_Attack_Time) {
    if (lpPlayInfo->dwCurse_Attack_Time > dwPlayServTime)
        TransAttackData.Power -= (TransAttackData.Power * lpPlayInfo->dwCurse_Attack_Param) / 100;
    else
        lpPlayInfo->dwCurse_Attack_Time = 0;
}
```

**Expiry**: Timer-checked on every outgoing attack; no per-tick decrement — uses absolute
timestamp. Cleared on all-cancel (`rsCancelSkill(WParam=0)`, `OnSever.cpp:31169`).

---

### 9. Curse — Defense Debuff (`dwCurse_Defence_Time / _Param`)

**Source**: Succubus (SkillCurse == 101, `character.cpp:5762`), Mystic variant with higher values.

**Application**:
```
lpTargetPlayInfo->dwCurse_Defence_Time  = dwPlayServTime + 10000;   // 10 s
lpTargetPlayInfo->dwCurse_Defence_Param = GetRandomPos(2, 6);       // for Succubus
// Mystic variant:
lpTargetPlayInfo->dwCurse_Defence_Param = GetRandomPos(10, 16);
```

**Effect on incoming damage** (`character.cpp:15219`):
```
if (lpPlayInfo->dwCurse_Defence_Time > dwPlayServTime)
    TransAttackData.Power += lpPlayInfo->dwCurse_Defence_Param;   // flat damage addition
else
    lpPlayInfo->dwCurse_Defence_Time = 0;
```

**Stacking / refresh**: Always overwrites.

---

### 10. Invincibility (`PlayInvincible`)

**Source**: Special item use (not the base skill system).

**Effect**: Item-granted temporary invincibility. While positive, damage packets that would
reduce HP to 0 are presumably ignored (exact check is in item-use path; this field is checked
in rendering).

**Per-tick expiry** (`character.cpp:4421`):
```
if (PlayInvincible > 0) PlayInvincible--;
```

**Packet sync**: Serialised as `smTRANSCODE_EFFECT_KEEPSKILL` with `dwItemCode =
SKILL_PLAY_BLESS_SIEGE_ITEM` and `ColorBlink = PlayInvincible` (`character.cpp:10933`).

---

### 11. Holy Incantation (`PlayHolyIncantation[2]`)

**Source**: Holy Incantation skill (Priestess).

**Effect**: Temporarily converts the target monster's `smCHAR::smCharInfo.Brood` to
`smCHAR_MONSTER_USER` (makes it behave as a player-faction entity). When the timer expires, the
original brood value (stored in `[0]`) is restored (`character.cpp:6062`):
```
if (PlayHolyIncantation[1] == 0 && smCharInfo.Brood == smCHAR_MONSTER_USER) {
    smCharInfo.Brood = PlayHolyIncantation[0];   // restore original brood
    smCharInfo.bUpdateInfo[0]++;                  // trigger resync
    lpMasterPlayInfo = 0;
}
```

**Per-tick expiry** (`character.cpp:6061`):
```
if (PlayHolyIncantation[1] > 0) PlayHolyIncantation[1]--;
```

---

### 12. War Cry (`dwWarCryTime`)

**Source**: the Martial Artist's War Cry (`AttackState` 11 of the range attack): the clicked monster
and the monsters within `SKILL_WAR_CRY.Range` of it (`rsApplyWarCry`, `Svr_Damge.cpp`). Only the
area's target list, which `RecvRangeAttack` range-checks, is weakened; the packet's main target is
not touched directly.

**Effect**: `Attack_Damage` min and max drop by `SKILL_WAR_CRY.Damage` % and `GetCritical` subtracts
`SKILL_WAR_CRY.Critical` (negative, so the chance rises) for `SKILL_WAR_CRY.Time` s. A monster already under
War Cry is not weakened again, and only a full bionic resistance refuses it. `srAutoPlayMain`
gives back the damage it took when the time runs out (`rsUpdateWarCry`), so Vis Tenus may end before or after it. While it runs, the monster's
play data carries a kept-skill entry so every client draws the War Cry aura. A monster that changes form
(`rsCharChanger`) drops its War Cry, so the new form never inherits the old form's damage.

### 12a. Vis Tenus (`dwVisTenusTime`)

**Source**: the Magician's Vis Tenus hit, once it passed `rsRecvAttackData_Old`'s checks (`rsSkillHitEffect`).

**Effect**: the monster's maximum and current life drop by `SKILL_VIS_TENUS.Life` % of the maximum (a monster with
no more life than that dies), and its attack and skill damage by `SKILL_VIS_TENUS.Damage` %, for `SKILL_VIS_TENUS.Time` s;
`rsUpdateVisTenus` gives back what it took. A monster under it is not shrunk again; bosses, class 2, the siege
objects, the ePT client's boss sound codes and a monster without a sound code are immune (`VisTenusRefused`); and
the caster's next one waits for its end (`dwSkill_VisTenus_Time`). Every client draws the monster at half its
size (150/256 from the default size) until it ends or dies. A monster that changes form drops it.

### 13. Quest Curse (`PlayCurseQuest`)

**Source**: Set by quest system (code path in sinHaQuest / sinBaram modules).

**Effect**: Purely a flag (`int`, non-zero = active). Serialised as
`smTRANSCODE_EFFECT_CURSE_QUEST` with `dwItemCode = PlayCurseQuest` (`character.cpp:10877`).

---

## Buff Registration Packet Flow

### Activating a Persistent Buff (Self)

1. **Client**: User activates a skill. `OpenPlaySkill()` (`SkillSub.cpp`) calls
   `SendProcessSKillToServer()` (`netplay.cpp:10401`).

2. **Packet sent**: `smTRANSCODE_PROCESS_SKILL2` with:
   - `WParam = SkillCode | (Point << 8)` — skill code + level
   - `LParam = dwObjectSerial` (later overwritten by checksum)
   - `SParam` = optional target serial
   - `EParam` = secondary level parameter
   - Encrypted with `dm_EncodePacket` / `dm_GetCommandChkSum`.

3. **Server**: `OnSever.cpp:25257` dispatches to `rsRecvProcessSkill()`. The server:
   - Validates `rsCheckSkillLevel()`.
   - Sets the appropriate `dwSkill_*_Time` and `dwSkill_*_Param` in `rsPLAYINFO`.
   - **Does not** echo the packet back to the originating client by default (the client already
     activated its local buff visuals). Some skills (e.g. EnchantWeapon targeting an ally,
     VirtualLife targeting an ally) forward the packet to the target player.

4. **Visual broadcast**: The buff effect is encoded in `MakeTransPlayData()` and broadcast to nearby
   clients each time the character sends a position update. Clients read the embedded
   `smEFFECT_ITEM` sub-packets and update their local visual state.

### Activating a Party Buff (Holy Valor)

1. **Client**: Sends `smTRANSCODE_PARTY_SKILL` packet (`TRANS_PARTY_SKILL` struct) to server.
2. **Server**: `rsRecvSkillPartyUser()` (`OnSever.cpp:31236`) iterates party members, calls
   `rsProcessSkillPartyUser()` which sets `dwSkill_HolyValor_Time / _Param` on each member and
   forwards the original packet to each member's socket.
3. **Client** (member): Receives `smTRANSCODE_PARTY_SKILL`, calls `RecvPartySkillFromServer()`
   (`netplay.cpp:10439`) for local visual update.

### Cancelling a Buff

- **Client**: Calls `SendCancelSkillToServer( SkillCode, ... )` (`netplay.cpp:10363`).
- **Packet**: `smTRANSCODE_CANCEL_SKILL`, `WParam = SkillCode` (or 0 for all-cancel).
- **Server**: `rsCancelSkill()` (`OnSever.cpp:31075`) zeros the relevant timer and param fields.
  `WParam == 0` clears all skill buffs including curses.
- **Death**: `smTRANSCODE_DEAD_USER` packet calls `rsCancelSkill(WParam=0)` automatically
  (`OnSever.cpp:25355`).

---

## Effect Serialisation into `smTRANS_PLAYDATA`

Each frame the character emits a position update, `smCHAR::MakeTransPlayData()` appends
`smEFFECT_ITEM` records for all active visible effects. The count is tracked in
`bEventInfo[TRANS_PLAYDATA_EVENT_EXT]`. The receiver reads each sub-packet by its `code` field.

Summary of what gets appended and what data is carried (`character.cpp:10814–10945`):

| Condition | Code | `dwItemCode` | `ColorBlink` |
|---|---|---|---|
| `PlayStunCount && Life > 0` | `EFFECT_STUN` | `PlayStunCount` (remaining ticks) | 0 |
| `PlayHolyPower[1] && Life > 0` | `EFFECT_CURSE` | `PlayHolyPower[1]` (remaining ticks) | 0 |
| `PlaySlowCount > 0 && Life > 0 && (monster or AttackIce or PlayDistortion)` | `EFFECT_ICE` | `PlaySlowCount` (remaining ticks) | `PlayDistortion` |
| `PlayCurseLazy > 0 && Life > 0` | `EFFECT_CURSE_LAZY` | `PlayCurseLazy` (remaining ticks) | 0 |
| `PlayPoison[1] && Life > 0` | `EFFECT_POISION` | `PlayPoison[0]` (damage per tick) | 0 |
| `PlayCurseQuest && Life > 0` | `EFFECT_CURSE_QUEST` | `PlayCurseQuest` | 0 |
| `PlayVanish > 0 && Life > 0` | `EFFECT_VANISH` | `PlayVanish` (remaining ticks) | `PlayVague` |
| `dwForceOfNatureTime > dwPlayTime` | `EFFECT_KEEPSKILL` | `SKILL_PLAY_FORCE_OF_NATURE` | time remaining (ms) |
| `dwHallOfValhallaTime > dwPlayTime` | `EFFECT_KEEPSKILL` | `SKILL_PLAY_HALL_OF_VALHALLA` | time remaining (ms) |
| `PlayInvincible > 0` | `EFFECT_KEEPSKILL` | `SKILL_PLAY_BLESS_SIEGE_ITEM` | `PlayInvincible` |

**Ice slow for player-vs-player**: A player's slow is *not* serialised in the EFFECT_ICE packet
unless `AttackIce` is set (ice-attribute weapon animation is active) or `PlayDistortion` is active.
This prevents revealing PvP slow to spectators in some scenarios.

---

## Per-Tick Upkeep and Expiry

The server runs at approximately 70 ticks per second (`PLAYCOUNT_PER_SECOND = 70`,
`character.h:12`).

### Player Tick (`smCHAR::Main()` — client-prediction path, `character.cpp:4400`)

This path runs on the **client** only. It decrements counters for the local player and nearby
characters. It does not authorise damage or expiry consequences — those are server-authoritative.

```
if (PlaySlowCount > 0) {
    PlaySlowCount--;
    if (PlaySlowCount == 0 && AttackIce != 0) AttackIce = -AttackIce;  // start fade-out
}
if (PlayDistortion > 0) PlayDistortion--;
if (PlayVanish > 0) {
    PlayVanish--;
    if (PlayVanish <= 0 && dwM_BlurTime) dwM_BlurTime = dwPlayTime;
}
if (PlayStunCount > 0) PlayStunCount--;
if (PlayInvincible > 0) PlayInvincible--;
// Poison (player):
if (PlayPoison[1] > 0) {
    PlayPoison[1]--;
    if (PlayPoison[0] && (PlayPoison[1] & 1) == 0 && !dead)
        sinSetLife( sinGetLife() - PlayPoison[0] );  // floor at 1
}
```

### Monster Tick (`smCHAR::BeginAttack_Monster()` / monster main loop, `character.cpp:6029`)

```
// Slow:
if (PlaySlowCount > 0) PlaySlowCount--;
if (PlaySlowCount < 0) PlaySlowCount++;   // negative = rooted (count toward 0)
// Stun:
if (PlayStunCount > 0) PlayStunCount--;
// Stop:
if (PlayStopCount > 0) PlayStopCount--;
// HolyMind:
if (PlayHolyMind[1] > 0) PlayHolyMind[1]--;
// HolyPower:
if (PlayHolyPower[1] > 0) PlayHolyPower[1]--;
// Poison (monster):
if (PlayPoison[1] > 0) {
    PlayPoison[1]--;
    if ((Counter & 0xF) == 0 && Life > 0)
        Life -= PlayPoison[0];   // floor at 1, clears on near-death
}
// HolyIncantation:
if (PlayHolyIncantation[1] > 0) PlayHolyIncantation[1]--;
```

### Server-side Timestamp Expiry (for `rsPLAYINFO` skill buffs)

The persistent skill buffs in `rsPLAYINFO` use absolute `DWORD` timestamps in milliseconds.
Each use site compares `dwSkill_*_Time < dwPlayServTime` (expired) or `> dwPlayServTime` (active).
There is no per-tick loop that sweeps all timers — they expire lazily the next time the relevant
damage path is entered.

---

## Stat Modifications Summary

| Effect | Stat Modified | Direction | Formula |
|---|---|---|---|
| Slow | `MoveSpeed` | Decrease | `(MoveSpeed * PlaySlowSpeed) >> 8` |
| Slow | `FrameStep` (animation) | Decrease | `(FrameStep * PlaySlowSpeed) >> 8` |
| Stun | Movement / attacks | Block | `PlayStunCount > 0` prevents monster aggression and player socket sends |
| HolyMind | Outgoing attack power | Decrease | `Power -= (Power * PlayHolyMind[0]) / 100` |
| HolyPower | Outgoing attack power | Increase | `Power += (Power * PlayHolyPower[0]) / 100` |
| Poison | Current HP | Decrease | `-PlayPoison[0]` every 2 ticks (players) / every 16 ticks (monsters) |
| CurseAttack | Outgoing attack power | Decrease | `Power -= (Power * dwCurse_Attack_Param) / 100` |
| CurseDefence | Incoming damage | Increase | `Power += dwCurse_Defence_Param` (flat) |
| PhysicalAbsorb | Incoming damage | Decrease | `Power -= dwSkill_PhysicalAbsorb_Param` (flat, returns FALSE if ≤ 0) |
| MetalArmor | Incoming damage | Decrease | `Power -= dwSkill_MetalArmor_Param` (flat, returns FALSE if ≤ 0) |
| VirtualLife | Incoming damage | Decrease | `Power -= (Power * dwSkill_VirtualLife_Param) / 100` |
| EnergyShield | Incoming damage / mana | Convert | `temp = (Power * Param) / 100; Power -= temp; AttackState |= temp << 16` |
| Compulsion | Incoming damage | Decrease | `Power -= dwSkill_Compulsion_Param` (flat) |
| Berserker (incoming) | Incoming damage | Decrease | `Power -= SKILL_BERSERKER.SubAbsorb[level]` |
| Berserker (outgoing) | Outgoing attack power | Increase | `Power += SKILL_BERSERKER.AddAttack[level]` |
| Vague | Incoming damage | Block (% chance) | `rand() % 100 < SKILL_VAGUE.EvasionPercent[level]` → no damage |
| Bloody Berserker / Rain Maker / Nerves of Steel / Amplified / Blessing Krishna | Incoming damage | Increase / decrease | `Power -= SKILL_BLOODY_BERSERKER.Absorb[level]` (negative), then `SKILL_RAIN_MAKER.Absorb[level]`, `SKILL_NERVES_OF_STEEL.Absorb[level]`, `SKILL_AMPLIFIED.Absorb[level]` (negative) and, from players only, `SKILL_BLESSING_KRISHNA.Absorb[level]` (flat, returns FALSE if < 0) |
| Summon Ramiel | Incoming damage | Block (% chance) | `rand() % 100 < SKILL_SUMMON_RAMIEL.Block[level]` → no damage, before Alas |
| Circle Trap (monster) | Movement and animation | Decrease | `PlaySlowCount = SKILL_CIRCLE_TRAP.Time*16`, `PlaySlowSpeed = 240-240*SKILL_CIRCLE_TRAP.Slow/100` |
| War Cry (monster) | Monster attack damage | Decrease | `Attack_Damage -= Attack_Damage * SKILL_WAR_CRY.Damage[level] / 100` |
| Vis Tenus (monster) | Monster life, attack and skill damage | Decrease | `Life[1] -= Life[1] * SKILL_VIS_TENUS.Life[level] / 100`, `Attack_Damage` and `SkillDamage -= x * SKILL_VIS_TENUS.Damage[level] / 100` |
| Spirit Elemental / Third Anima | Spell base damage | Increase | `x += x * Param / 100`, Spirit Elemental first |
| GodlyShield | Incoming damage | Decrease | `Power -= (Power * SKILL_GODLY_SHIELD.AbsorbPercent[level]) / 100` |
| HolyValor | Outgoing vs undead | Increase | `Power += (Power * HolyValor_Param) / 100` (undead only) |
| HolyReflection | Undead damage reflected | Reflect | Sends separate damage packet back to monster |
| Automation | Outgoing gun/xbow max | Increase | `max += (max-min) * Param / 100` (bow/crossbow weapons only) |
| Maximize | Outgoing weapon max | Increase | `max += (max-min) * Param / 100` |
| TriumphOfValhalla | Outgoing weapon max | Increase | `Power = rand(min, max + Param)` |
| HallOfValhalla | Outgoing weapon max | Increase | Same as TriumphOfValhalla |
| Vanish (first hit) | Outgoing attack power | Increase | `Power += (Power * SKILL_VANISH.Damage[level]) / 100` |
| GodsBless | Outgoing attack power | Increase | `Power += dwSkill_GodsBless_Param` (flat) |
| ForceOfNature | Outgoing attack power | Increase | `Power += wSkill_ForceOfNature_Param[0]` |
| HolyBody | Undead incoming | Decrease | `Power -= (Power * dwSkill_HolyBody_Param) / 100` |
| Invincible | All damage | Block | Flag checked in damage processing |

---

## Anti-Cheat and Validity Checks

1. **Skill level validation**: `rsRecvProcessSkill()` calls `rsCheckSkillLevel()` before accepting
   any buff registration. If the player's actual skill record does not match the claimed level the
   packet is rejected and a blacklist log entry is written with code 8850
   (`OnSever.cpp:31272`).

2. **Packet encryption** (`PROCESS_SKILL2`): The skill-process packet is encrypted with
   `dm_GetCommandChkSum` / `dm_EncodePacket`. The server re-derives the checksum and discards the
   packet with blacklist code 8500 if the check fails (`OnSever.cpp:25274`).

3. **Buff timer cannot be extended by re-sending**: Sending `smTRANSCODE_PROCESS_SKILL` while a
   buff is already active simply overwrites the `_Time` field — there is no "cannot reapply while
   active" guard, but the client skill system tracks cooldowns independently. UNVERIFIED: whether
   the server enforces a cooldown after `rsRecvProcessSkill`.

4. **Dead-state guard**: `PlayPoison` and other counters skip applying damage when
   `MotionInfo->State == CHRMOTION_STATE_DEAD`. Death clears all skill buffs via
   `rsCancelSkill(WParam=0)` called from the `DEAD_USER` handler.

5. **Stun no-stack**: A second stun applied to an already-stunned target zeroes the existing count
   before setting the new one. This means a higher-duration stun source always overwrites a shorter
   one, and two simultaneous stuns do not accumulate.

---

## Edge Cases and Gotchas

- **`EFFECT_CURSE` vs. actual curse**: `smTRANSCODE_EFFECT_CURSE` (0x48478006) is sent when
  `PlayHolyPower[1] > 0` — a *buff* (damage boost), not a debuff. The packet-code name is
  misleading. The actual harmful curses (`dwCurse_Attack_Time`, `dwCurse_Defence_Time`) have no
  separate visual effect packet; they affect only the damage calculation silently.

- **Ice slow for player characters requires `AttackIce || PlayDistortion`**: Players under an ice
  slow from a skill (GlacialSpike etc.) that was applied via the PvP path do set `AttackIce = 1`
  alongside `PlaySlowCount`. If `AttackIce` is 0 and `PlayDistortion` is 0, the
  `smTRANSCODE_EFFECT_ICE` packet is *not* broadcast, so other clients do not see the ice
  particle on a slowed player — only on slowed monsters.

- **`PlaySlowSpeed = 0` is a full stop**: The SoD event sets `PlaySlowSpeed = 0`, producing
  `MoveSpeed = (MoveSpeed * 0) >> 8 = 0`. This immobilises the monster completely.

- **Monster `PlaySlowCount` negative = root without visual**: Setting `PlaySlowCount` to a
  negative value (as seen in `character.cpp:5605`: `PlaySlowCount = -36`) on a monster slows
  it using the "increment toward zero" path. This is used for specific AI knockback or
  rooting scenarios without engaging the ice-attribute particle.

- **`VirtualLife` reduces both healing and incoming damage**: `rsPlayHealing()` reduces the
  heal amount by `VirtualLife_Param`% when the buff is active (line 15000), while
  `rsRecvAttackData_Old()` reduces incoming damage by the same percentage. This trade-off
  means VirtualLife tanks damage at the cost of reduced healing effectiveness.

- **Vanish is consumed on first attack**: The server zeros `dwSkill_Vanish_Time` immediately
  after applying the damage bonus, and sends `smTRANSCODE_PROCESS_SKILL / SKILL_PLAY_VANISH`
  back to the Pikeman's client to cancel the skill UI. There is no "remaining Vanish time"
  shown — it is a one-shot burst buff.

- **Minimum slow duration of 4 ticks**: `GetResistancePower()` clamps the minimum result to 4
  ticks regardless of resistance (line 137). This means even 100% ice resistance still gets a
  4-tick slow (~57 ms at 70 fps) from ice-attribute hits.

---

## Cross-Links

- **Character system overview**: See `docs/gameplay/character-system.md` for the `smCHAR` and
  `smCHAR_INFO` struct layouts, `ActionPattern`/role field, and the distinction between player
  and monster instances.
- **Player classes and stats**: Resistance values (`smCHAR_INFO.Resistance[8]`) used in
  `GetResistancePower()` are documented in `docs/gameplay/players-classes-stats.md`. Resistance
  indices: ICE=2, POISON=3, BIONIC=4, FIRE=0, LIGHTNING=1 (verify against `sITEMINFO_ICE` etc.
  in `sinitem.h`).
- **Combat and damage**: For how buff modifiers integrate into the full damage pipeline, see
  `docs/gameplay/combat-damage.md`. That document covers `GetResistancePower()` usage for
  duration reduction (lines 557–577), stun from heavy hits (lines 539–557), and the Svr_Damge
  attack pipeline that consults `dwSkill_*_Time` fields.
- **Skills**: Skill codes (`SKILL_PLAY_*`) and their gameplay effects are catalogued in
  `docs/gameplay/skills.md`. Cross-reference `SKILL_PLAY_VENOM_SPEAR`, `SKILL_PLAY_HOLY_MIND`,
  `SKILL_PLAY_VANISH`, etc.
- **Monsters and AI**: `docs/gameplay/monsters-ai.md` covers `smCHAR_MONSTER_INFO.SkillCurse`
  (the field that triggers Succubus curse application) and `DamageStunPers` (hit-stun chance on
  heavy blows).
- **Server game loop**: `docs/gameplay/server-game-loop.md` documents `dwPlayServTime`, the Babel
  stun spawn event, and the 70-fps tick rate.
- **Movement**: `docs/gameplay/movement-and-collision.md` documents how `PlaySlowCount` and
  `PlaySlowSpeed` reduce `MoveSpeed` (line 99 of that doc).
- **Animation timing**: `docs/gameplay/animation-and-combat-timing.md` documents `PlaySlowCount`
  impact on `FrameStep` (line 61) and the stun tick counter.

### Kept skills of the new classes

While Alas, Inpes, Advent Migal, Advent Midranda, Rain Maker, Creed, Rage, Deep Breath, Nerves of Steel or Hard Training runs, the local player's play data
carries a `smTRANSCODE_EFFECT_KEEPSKILL` entry {`SKILL_PLAY` byte, milliseconds left}
(`KeptClassSkill`). Other clients draw the matching aura (`KeepAssassinSkill`, `KeepShamanSkill`,
`KeepMartialArtistSkill`), so players arriving later still see it. Migal's and Midranda's companion appears with
the caster's cast only; a kept entry, which party members carry too, shows the member aura (ePT 0x426b61). As in
the ePT client (0x4267c2), each packet refreshes the aura for `KeptAuraSeconds` (5 s), not for
the owner's whole remaining time: once the owner stops advertising the buff (it ended, the owner died or entered a
town) the aura fades within those seconds.
