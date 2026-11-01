# Skills System

## Purpose

The skills system governs every learnable and usable ability in Priston Tale Classic, spanning 11 character classes × 4 job tiers × 4 skills per tier (up to 176 class skills) plus miscellaneous group skills (clan, scroll, booster items). The same source tree compiles for both CLIENT (game.exe) and SERVER (ServerRelease.exe) via preprocessor defines; this document focuses on client-side logic, noting server interactions where relevant.

Skill activation follows a two-phase dispatch: first a validation gate (`sinCheckSkillUseOk()`), then resource deduction and state commit (`FuncPointer()`), then animation and damage dispatch (`OpenPlaySkill()` or `PlaySkillAttack()`). Duration-based (buff) skills are tracked in a 10-slot `ContinueSkill[]` array. All skill state for a running session is stored in the globals `sSkill[]`, `sSkill_Info[]`, `sinSkill`, and `ContinueSkill[]`.

---

## Key Files

| File | Lines | Role |
|------|-------|------|
| `src/game/skills/SkillSub.h` | 19 | Public API of the skill logic module (8 function declarations) |
| `src/game/skills/SkillSub.cpp` | ~3928 | Implementations: `OpenPlaySkill`, `PlaySkillAttack`, `PlaySkillLoop`, `CheckPlaySkill`, `GetSkillDistRange`, `SetSkillMotionBlurColor`, `GetSkillPower`, `LearnSkillEffect` |
| `src/game/skills/sinSkill.h` | 674 | Data structures: `sSKILL_INFO`, `sSKILL`, `sUSESKILL`, `cSKILL`; all SKILL_CODE defines; global array declarations |
| `src/game/skills/sinSkill.cpp` | 7097 | `cSKILL` class implementation: per-frame `Main()`, `CheckUseSkillState()`, `CheckSkillPoints()`, `SearchUseSkill()`, etc. |
| `src/game/skills/sinSkill_Info.h` | ~850 | Static initializer data for `sSkill_Info[]` — name, doc, requirements, weapon codes, function pointers |
| `src/game/skills/SkillTable.h` | ~1390 | The per-level values of every skill: one row per skill code and `SkillColumn` (damage, mana cost, time, range...), indexed [0..9] for levels 1..10 |
| `src/game/skills/SkillCodes.h` | ~550 | The skill codes (`GROUP_*`, `CHANGE_JOB*`, `SKILL_*`) and the play bytes (`SKILL_PLAY_*`) |
| `src/game/skills/SkillPlays.h` | ~210 | `SkillPlays[]`: the play bytes each class skill casts with |
| `src/game/skills/morion/shaman/ShamanSkills.cpp` | — | Shaman `F_xxx()` functions and its client dispatch (same shape as the Assassin's) |
| `src/game/skills/shared/TierFiveSkills.cpp` | — | Client dispatch of the eight original classes' tier-5 skills (their `F_xxx()` stay in the class files) |
| `src/game/skills/tempskron/martialartist/MartialArtistSkills.cpp` | — | Martial Artist `F_xxx()` functions and its client dispatch, driven by one table (cast kind, acting motion events, particles, sound, accuracy bonus) |
| `src/game/skills/tempskron/assassin/AssassinSkills.cpp` | — | Assassin `F_xxx()` functions and the class's client dispatch: `OpenPlayAssassinSkill`, `PlayAssassinSkillAttack`, `BeginAssassinSkill`, `EventAssassinSkill`, `AlasPartyMember`, `AssassinExtraEvasion` |
| `Morayion.h` (removed; now `src/game/skills/morion/MorionSkills.h`) | 448 | Declares `sinCheckSkillUseOk`, `sinUseManaStamina`, `sinContinueSkillSet`, `sinCheckContinueSkill`, all `F_xxx()` function pointers for Knight/Atalanta/Priestess/Magician |
| `Morayion.cpp` (removed; now `src/game/skills/morion/`) | ~400 | Implements: mutual exclusion table `sinNotToggleSkill_CODE[][5]`, `sinCheckSkillUseOk`, `sinUseManaStamina`, `sinContinueSkillSet`, `sinCheckContinueSkill` (stub), and all `F_xxx()` for Knight/Atalanta/Priestess/Magician class skills |
| `Tempskron.h` (removed; now `src/game/skills/tempskron/TempskronSkills.h`) | ~60 | Declares `CheckContinueSkill`, `SwitchSkill`, `ContinueSkillUse`, and `F_xxx()` for Mechanician/Fighter/Pikeman/Archer class skills |
| `Tempskron.cpp` (removed; now `src/game/skills/tempskron/`) | ~700 | Implements Mechanician/Fighter skill `F_xxx()` functions; **the real buff expiry handler `CheckContinueSkill()`**; `SwitchSkill()` exclusion logic; `sinMasteryIncreaIndex[16]` table |
| `src/app/sinSubMain.cpp` | — | Per-frame `sinSubMain()` — calls `CheckContinueSkill()` and `cSkill.CheckSkillMastery()` every frame |
| `src/game/actors/character.h` | — | `BeginSkill()`, `SetMotionFromCode()`, `CHRMOTION_STATE_SKILL=0x150` |

---

## Core Data Structures

### `sSKILL_INFO` — Skill Template (static per skill type)

Defined in `src/game/skills/sinSkill.h:307`. Populated from `sinSkill_Info.h` at startup.

```cpp
struct sSKILL_INFO {
    char  SkillName[64];
    char  SkillDoc[150];
    int   RequireLevel;
    int   UseStamina[2];      // [0]=base SP cost, [1]=per-level SP increment (0 = flat)
    int   RequireMastery[2];  // [0]=min mastery to learn, [1]=max mastery allowed
    int   Element[3];         // elemental attribute indices
    DWORD UseWeaponCode[8];   // weapon item codes allowed; 0-terminated
    int   (*FuncPointer)();   // called on use: deducts MP/SP, sets buffs, returns TRUE/FALSE
    DWORD CODE;               // skill identity bitmask (see Skill CODE Encoding below)
    DWORD USECODE;            // slot side: SIN_SKILL_USE_RIGHT/LEFT/ALL/NOT
    int   SkillNum;           // index into mastery increment lookup table (sinMasteryIncreaIndex[])
};
```

Weapon code constants (selected): `sinDS1`=shield, `sinWA1`=axe, `sinWC1`=club, `sinWH1`=hammer, `sinWP1`=pike, `sinWS1`=bow, `sinWS2`=sword, `sinWT1`=javelin/throwing, `sinWM1`=orb/wand.

USECODE constants: `SIN_SKILL_USE_RIGHT=0x01000000`, `SIN_SKILL_USE_LEFT=0x02000000`, `SIN_SKILL_USE_ALL=0x03000000`, `SIN_SKILL_USE_NOT=0x04000000`.

### `sSKILL` — Skill Runtime Instance (per character per skill slot)

Defined in `src/game/skills/sinSkill.h:333`.

```cpp
struct sSKILL {
    char  sSkillName[32];
    DWORD CODE;
    char  FileName[32];        // button image filename prefix (e.g., "TM10 Ex_shield")
    char  IconName[32];        // TGA icon filename (e.g., "Mc1_E_SHIELD.tga")
    int   Flag;                // 1=usable (or 1=active for ContinueSkill slots)
    int   Use;                 // 1=can allocate points
    int   Point;               // current skill level (0=not learned, 1–10)
    int   ShortKey;
    int   MousePosi;           // 1=left mouse button, 2=right mouse button
    int   Position;
    int   UseTime;             // buff duration in seconds (set by F_xxx before ContinueSkillUse/sinContinueSkillSet)
    int   CheckTime;           // elapsed ticks since buff started (incremented each frame in CheckContinueSkill)
    int   GageLength;          // UI gauge current length
    int   GageLength2;         // UI gauge previous length (for animation)
    int   Mastery;             // current mastery progress 0–100
    int   UseSKillIncreCount;  // accumulator toward next mastery tick
    int   UseSkillCount;       // total mastery accumulated (in 100-unit increments)
    int   UseSkillMastery;     // displayed mastery value
    int   UseSkillMasteryGage;
    int   UseSkillFlag;        // 1=enough MP+SP to use, 0=cannot (shown greyed in UI)
    int   PlusState[5];        // active bonus values applied to char stats while buff is active
    int   Time[2];             // [0]=current time, [1]=cooldown time
    int   PartyFlag;           // 1=can be cast on party members
    int   ElementIndex;
    int   MatIcon;             // DirectDraw surface handle for buff icon
    int   IconAlpha, IconPosiX, IconTime, IconFlag;
    DWORD SkillTaget_CODE;     // 0=self/no-target; else=target character object serial
    int   SummonFlag;
    sSKILL_INFO Skill_Info;    // embedded copy of static template
};
```

### `sUSESKILL` — Per-Character Usable Skill Set

Defined in `src/game/skills/sinSkill.h:374`.

```cpp
struct sUSESKILL {
    sSKILL    UseSkill[SIN_MAX_USE_SKILL]; // SIN_MAX_USE_SKILL=21: index 0=normal attack, 1-20=class skills
    sSKILLBOX SkillBox[SIN_MAX_USE_SKILL]; // UI hit-rect for each skill slot (BoxRect + GageRect)
    sSKILL   *pLeftSkill;                  // currently assigned left-click skill
    sSKILL   *pRightSkill;                 // currently assigned right-click skill
    int       SkillPoint;                  // total skill points spent
    int       SkillPoint4;                 // elite pool: tiers 4 and 5 (slots 13-20)
};
```

### Skill slots and point pools

`src/game/skills/SkillSlots.h` is the one rule for slots: `UseSkill[0]` is the normal attack, then four
slots per job tier (1-4 tier 1 ... 17-20 tier 5), `SIN_MAX_USE_SKILL` = 21. `SkillSlotsForChangeJob`
opens the normal attack plus four slots per reached tier (5/9/13/17/21 for `ChangeJob` 0-4).
`FindClassSlotSkill(job, slot)` gives the class's skill in a slot (its `sSkill` rows in table order);
`SearchUseSkill` fills the window with it and the server's save check uses it.

Slots 1-12 spend `SkillPoint` (one per even level from 10, plus level-quest points); slots 13-20
(tiers 4 and 5) share the elite pool `SkillPoint4`: one per even level from 60 plus
`Priston::EliteQuest::ElitePoints` (+2 at 106, +3 at 110, +3 at 114 for the completed last quest of each
elite chain in `dwElementaryQuestLog`; see [quests](quests-and-npc.md#elite-skill-point-quests-106--110--114)).
Each level costs
one point, at most `SKILL_POINT_MAX` (10); learning level n+1 needs `RequireLevel + 2n` character
levels (`SkillPointRequiredLevel`) and the previous slot learned. The master's gold per slot is
`Priston::Fees::SkillLearning(slot, Point)` = `SkillLearnBase + SkillLearnStep * Point` (`src/game/economy/Fees.h`;
tier 5: 50000-80000 plus 10000-16000), charged by the server with the castle tax (see
[payments](../networking/packets-items-trade.md#smtranscode_payment_money--billingusage-fee-payment)), and the
mastery step table `sinMasteryIncreaIndex` continues tier 4's 14-17 with 18-21 for tier 5.

The skill window's page 2 (`Skil25.bmp`, arrows at its bottom corners) shows the normal attack and
slots 17-20 on the tier-1 boxes with the fifth title; page 1 shows tiers 1-4
(`IsSkillSlotOnShownPage`).

The server's save check (`CheckSkillPoint`, `record.cpp`) rejects a skill above level 10, a pool
spending more than it has, and a tier-5 point below `ChangeJob` 4 or above its per-level gate, which
the original server left to the client.

Global instance: `sUSESKILL sinSkill;`

### `ContinueSkill[10]` — Active Duration Buffs

```cpp
sSKILL ContinueSkill[10];  // slots for concurrent active buff skills
```

- `Flag=1` means slot is active; `Flag=0` means free.
- `UseTime` = total duration in seconds (set by the skill's `F_xxx()` before `ContinueSkillUse()` or `sinContinueSkillSet()`).
- `CheckTime` = elapsed ticks since buff started (incremented by 1 each frame in `CheckContinueSkill()` in `Tempskron.cpp:170`).
- Buff expiry threshold: `ContinueSkill[i].UseTime * 70` ticks — when `CheckTime` exceeds this, `Flag` is zeroed in `Tempskron.cpp:176-199`.
- Blink warning in UI: `CheckTime > (UseTime - 4) * 70` ticks (`sinSkill.cpp:898`).
- Alpha fade-out starts when `(UseTime*70 - CheckTime) < 180` ticks (`sinSkill.cpp:892`).
- Buff is also force-expired on player death (`CheckTime = UseTime*70`) and entering village for certain skills (`Tempskron.cpp:151-166`).
- `sinContinueSkillSet()` (Morayion.cpp) finds the first free slot and copies the `sSKILL` into it for Knight/Atalanta/Priestess/Magician skills.
- `ContinueSkillUse()` (Tempskron.cpp) does the same for Mechanician/Fighter/Pikeman/Archer skills.
- ENERGY_SHIELD and COMPULSION cancel existing instances of themselves or each other before re-inserting (`Morayion.cpp:318-331`).

### `sSKILLPASSIVE`

Tracks passive skill bonuses and elemental resistances (`src/game/skills/sinSkill.h:394`):

```cpp
struct sSKILLPASSIVE {
    sPASSIVE_INFO sPassive_Info[10]; // passive bonus entries
    int Resistance[8];               // elemental resistance array
};

struct sPASSIVE_INFO {
    int   Flag;              // 1=active
    float DamagePercent;     // damage bonus percentage
    DWORD UseWeaponCode[8];  // weapon restriction (0-terminated)
    DWORD CODE;              // skill code this passive is for
};
```

### Global Arrays

```
sSKILL_INFO sSkill_Info[SIN_MAX_SKILL];  // SIN_MAX_SKILL=256 static templates
sSKILL      sSkill[SIN_MAX_SKILL];       // 256 runtime instances (all skills, not just usable ones)
cSKILL      cSkill;                      // UI/management class instance
```

---

## Skill CODE Encoding

Every skill has a 32-bit `DWORD CODE` bitmask built from three fields (defined in `src/game/skills/sinSkill.h:11-50`):

```
Bits 31-24: CLASS GROUP   (top byte)
Bits 19-16: JOB TIER      (upper nibble of byte 2)
Bits  3- 0: SKILL SLOT    within that tier
```

Group codes (byte 3):
```
GROUP_MECHANICIAN = 0x01000000
GROUP_FIGHTER     = 0x02000000
GROUP_PIKEMAN     = 0x03000000
GROUP_ARCHER      = 0x04000000
GROUP_KNIGHT      = 0x05000000
GROUP_ATALANTA    = 0x06000000
GROUP_PRIESTESS   = 0x07000000
GROUP_MAGICIAN    = 0x08000000
GROUP_OTHERSKILL  = 0x09000000  // clan, scrolls, booster items, misc
GROUP_ASSASSIN    = 0x10000000
GROUP_MARTIALARTIST = 0x20000000
GROUP_SHAMAN      = 0x50000000
```

Tier bits (byte 2, upper nibble):
```
CHANGE_JOB1 = 0x00010000
CHANGE_JOB2 = 0x00020000
CHANGE_JOB3 = 0x00040000
CHANGE_JOB4 = 0x00080000
CHANGE_JOB5 = 0x00100000
```

Tier 5 (`CHANGE_JOB5`, the ePT bit) gives every class four skills (`SKILL_1`–`SKILL_4`), learned in
slots 17–20 from the elite pool shared with tier 4. Their `SKILL_PLAY` bytes are unique across the
classes (0x92–0x9F, 0xC2–0xCF, 0xF2–0xFF; the passives Defense Mastery and High Regeneration play
nothing): E and S use class-relative bytes 0x5A–0x5D that collide with ours. `ClassSkillTier` gives
them tier 5: the level gate asks for level 79 (the tiers' one-level slack) and the Force Orb scales
them as tier 4 (150%), Summon Ramiel excluded as Summon Muspell is. The behaviour of each class's
tier 5 follows `notes/re/t5/spec-*.md`, with ePT tables for the eight original classes and v3215 tables
for the three new ones.

Slot nibble (byte 0): `SKILL_1=0x01` through `SKILL_9=0x09`, then `SKILL_10=0x10` (note: NOT 0x0A).

Example: `SKILL_EXTREME_SHIELD = GROUP_MECHANICIAN | CHANGE_JOB1 | SKILL_1` = `0x01010001`.

Special value: `SKILL_NORMAL_ATTACK = 0x11111111` (basic attack, no class group).

Special constant: `SKILL_ALL_WEAPON_USE = 0x11000000` — used in weapon code lists to indicate "any weapon allowed".

---

## Complete Skill Lists

### Mechanician (`GROUP_MECHANICIAN = 0x01000000`)

| Tier | Slot | CODE | Name |
|------|------|------|------|
| JOB1 | 1 | 0x01010001 | EXTREME_SHIELD |
| JOB1 | 2 | 0x01010002 | MECHANIC_BOMB |
| JOB1 | 3 | 0x01010003 | PHYSICAL_ABSORB |
| JOB1 | 4 | 0x01010004 | POISON_ATTRIBUTE |
| JOB2 | 1 | 0x01020001 | GREAT_SMASH |
| JOB2 | 2 | 0x01020002 | MAXIMIZE |
| JOB2 | 3 | 0x01020003 | AUTOMATION |
| JOB2 | 4 | 0x01020004 | SPARK |
| JOB3 | 1 | 0x01040001 | METAL_ARMOR |
| JOB3 | 2 | 0x01040002 | GRAND_SMASH |
| JOB3 | 3 | 0x01040003 | MECHANIC_WEAPON |
| JOB3 | 4 | 0x01040004 | SPARK_SHIELD |
| JOB4 | 1 | 0x01080001 | IMPULSION |
| JOB4 | 2 | 0x01080002 | COMPULSION |
| JOB4 | 3 | 0x01080003 | MAGNETIC_SPHERE |
| JOB4 | 4 | 0x01080004 | METAL_GOLEM |
| JOB5 | 1 | 0x01100001 | LAND_MINING (0x92): event 1, up to `SKILL_LAND_MINING.MaxHits` monsters within `SKILL_LAND_MINING.Range` of the caster (accuracy rolled) take `SKILL_LAND_MINING.Damage` raised by `SKILL_LAND_MINING.Rate` plus the attack damage, +50% on mechanic monsters (Spark's rule); more targets refuse the packet. The original clients also wanted a remembered attack target before the mines went off; ours do not |
| JOB5 | 2 | 0x01100002 | HYPER_SONIC (0x93): self buff, `SKILL_HYPER_SONIC.Speed` % weapon speed and attack motion speed with an axe, claw, hammer, spear, sword, bow or javelin (`TierFiveSpeedWeapon`), for `SKILL_HYPER_SONIC.Time` s; client only |
| JOB5 | 3 | 0x01100003 | ROLLING_SMASH (0x94): a hit on each of the 4 events, `SKILL_ROLLING_SMASH.Damage` %, rolled with `SKILL_ROLLING_SMASH.Rating` more attack rating and then `SKILL_ROLLING_SMASH.RatingPercent` % more; the motion follows the weapon's attack speed |
| JOB5 | 4 | 0x01100004 | POWER_ENHANCEMENT (0x95): party buff (radius `SKILL_POWER_ENHANCEMENT.Range`, motion speed 60) for `SKILL_POWER_ENHANCEMENT.Time` s. On the server the caster's single-target hits roll from attack damage raised by `SKILL_POWER_ENHANCEMENT.Damage` %, a member's from the maximum raised by half of it; a member already under it is not refreshed nor sent the packet. On normal attacks it is applied before `rsSetSkillPlus`'s other buffs, whose flat additions its re-roll would otherwise drop (the v3215 server applies it later). A Mechanician gains it only with Hyper Sonic's weapons and loses the buff on taking up another |

### Fighter (`GROUP_FIGHTER = 0x02000000`)

| Tier | Slot | Name |
|------|------|------|
| JOB1 | 1–4 | MELEE_MASTERY, FIRE_ATTRIBUTE, RAVING, IMPACT |
| JOB2 | 1–4 | TRIPLE_IMPACT, BRUTAL_SWING, ROAR, RAGE_OF_ZECRAM |
| JOB3 | 1–4 | CONCENTRATION, AVANGING_CRASH, SWIFT_AXE, BONE_CRASH |
| JOB4 | 1–4 | DETORYER, BERSERKER, CYCLONE_STRIKE, BOOST_HEALTH |
| JOB5 | 1 | DOWN_HIT (0x96): a hit on each of the 3 events, `SKILL_DOWN_HIT.Damage` %, rolled with `SKILL_DOWN_HIT.Accuracy` % more attack rating |
| JOB5 | 2 | POWER_DASH (0x97): approach 190, monsters only. One hit, `SKILL_POWER_DASH.Damage` %; once it passed the server's checks the monster is held for `SKILL_POWER_DASH.Time` s (`rsHoldMonster`, Soul Manacle's hold, which later hits do not end; bosses and class 2 are immune) |
| JOB5 | 3 | MORTAL_BLOW (0x98): Cyclone Strike's rule (`rsStrikeAndArea`): the targets around the caster are chosen at the cast and sent on the first strike; the main target takes `SKILL_MORTAL_BLOW.Damage` %, up to `SKILL_MORTAL_BLOW.MaxHits` others within `SKILL_MORTAL_BLOW.Range` a flat `SKILL_MORTAL_BLOW.AreaDamage` |
| JOB5 | 4 | BLOODY_BERSERKER (0x99): self buff for `SKILL_BLOODY_BERSERKER.Time` s: +`SKILL_BLOODY_BERSERKER.Damage` on every single-target hit and `SKILL_BLOODY_BERSERKER.Absorb` (negative) absorption, on the server against monsters and players. Berserker and Bloody Berserker end each other (the `SwitchSkill` table on the client; the server clears the other when either is registered) |

### Pikeman (`GROUP_PIKEMAN = 0x03000000`)

| Tier | Slot | Name |
|------|------|------|
| JOB1 | 1–4 | PIKE_WIND, ICE_ATTRIBUTE, CRITICAL_HIT, JUMPING_CRASH |
| JOB2 | 1–4 | GROUND_PIKE, TORNADO, WEAPONE_DEFENCE_MASTERY, EXPANSION |
| JOB3 | 1–4 | VENOM_SPEAR, VANISH, CRITICAL_MASTERY, CHAIN_LANCE |
| JOB4 | 1–4 | ASSASSIN_EYE, CHARGING_STRIKE, VAGUE, SHADOW_MASTER |
| JOB5 | 1 | DANCING_REAPER (0x9A): its hit leaves as the cast starts (accuracy rolled), `SKILL_DANCING_REAPER.Damage` %; the motion event only shows whether it landed |
| JOB5 | 2 | FINAL_SPEAR (0x9B): on the event up to `SKILL_FINAL_SPEAR.MaxHits` (6) monsters within `SKILL_FINAL_SPEAR.Range` of the caster (Venom Spear's selection) take a flat `SKILL_FINAL_SPEAR.Damage`; more targets refuse the packet |
| JOB5 | 3 | AMPLIFIED (0x9C): self buff (Physical Absorb's shield) for `SKILL_AMPLIFIED.Time` s: `SKILL_AMPLIFIED.Accuracy` % of the final attack rating on the client; on the server single-target hits roll from attack damage raised by `SKILL_AMPLIFIED.Damage` % (`rsRaiseAttackDamage`, with Power Enhancement) and `SKILL_AMPLIFIED.Absorb` (negative) is subtracted from incoming damage after Nerves of Steel. Refused while it runs |
| JOB5 | 4 | SIDE_SPIN_ATTACK (0x9D): a hit on each of the 2 events, `SKILL_SIDE_SPIN_ATTACK.Damage` %; once a hit passed the server's checks it drains `SKILL_SIDE_SPIN_ATTACK.LifeAbsorb` % of a monster's maximum life (less its bionic resistance, Haunt's drain) when the monster was above half of its life before the hit and is not undead, bosses included; the drain comes out of the life the hit left |

### Archer (`GROUP_ARCHER = 0x04000000`)

| Tier | Slot | Name |
|------|------|------|
| JOB1 | 1–4 | SCOUT_HAWK, SHOOTING_MASTERY, WIND_ARROW, PERFECT_AIM |
| JOB2 | 1–4 | DIONS_EYE, FALCON, ARROW_OF_RAGE, AVALANCHE |
| JOB3 | 1–4 | ELEMENTAL_SHOT, GOLDEN_FALCON, BOMB_SHOT, PERFORATION |
| JOB4 | 1–4 | RECALL_WOLVERIN, EVASION_MASTERY, PHOENIX_SHOT, FORCE_OF_NATURE |
| JOB5 | 1 | EVADE_SHOT (0x9E): approach 300, monsters only, motion speed 100. The arrow on event 2 hits for `SKILL_EVADE_SHOT.Damage` %; once it passed the server's checks the monster is held for `SKILL_EVADE_SHOT.Time` s (Power Dash's rule) |
| JOB5 | 2 | THUNDER_ROOP (0x9F): approach weapon range + `SKILL_THUNDER_ROOP.Range`. A hit at the cast and one on the event, each rolled with `SKILL_THUNDER_ROOP.Accuracy` % more attack rating: `SKILL_THUNDER_ROOP.Damage` %, +30% against normal monsters (Wind Arrow's rule, `rsNormalMonsterBonus`) |
| JOB5 | 3 | NATURE_SPLASH (0xC2): motion speed 100. The area within `SKILL_NATURE_SPLASH.Range` of the target takes the attack roll raised by `SKILL_NATURE_SPLASH.Damage` % (`rsRaisedArea`, Elbow Rush's rule) |
| JOB5 | 4 | CIRCLE_TRAP (0xC3): the area within `SKILL_CIRCLE_TRAP.Range` of the target takes the attack roll raised by `SKILL_CIRCLE_TRAP.Damage` %, and every monster it reached is slowed by `SKILL_CIRCLE_TRAP.Slow` % for `SKILL_CIRCLE_TRAP.Time` s whatever its resistance |

### Knight (`GROUP_KNIGHT = 0x05000000`)

| Tier | Slot | Name |
|------|------|------|
| JOB1 | 1–4 | SWORD_BLAST, HOLY_BODY, PHYSICAL_TRANING, DOUBLE_CRASH |
| JOB2 | 1–4 | HOLY_VALOR, BRANDISH, PIERCING, DRASTIC_SPIRIT |
| JOB3 | 1–4 | SWORD_MASTERY, DIVINE_INHALATION, HOLY_INCANTATION, GRAND_CROSS |
| JOB4 | 1–4 | SWORD_OF_JUSTICE, GODLY_SHIELD, GOD_BLESS, DIVINE_PIERCING |
| JOB5 | 1 | SOUL_BREAKER (0xC4): motion speed 100; its hit leaves with the cast, rolled with `SKILL_SOUL_BREAKER.Accuracy` more attack rating (flat): `SKILL_SOUL_BREAKER.Damage` % |
| JOB5 | 2 | CRESCENT_MOON (0xC5): motion speed 80. The area within `SKILL_CRESCENT_MOON.Range` of the target (no accuracy roll) takes the attack roll raised by `SKILL_CRESCENT_MOON.Damage` % (`rsRaisedArea`) |
| JOB5 | 3 | SAINT_BLADE (0xC6): a hit at the cast and one on event 1, the second rolled with Grand Cross's attack-rating bonus by the caster's Grand Cross level: `SKILL_SAINT_BLADE.Damage` %, then `SKILL_SAINT_BLADE.Undead` % more on the undead |
| JOB5 | 4 | HOLY_BENEDIC (0xC7): on the caster (always renewed) or a clicked player who has none, and to the party within 200 (ePT): `SKILL_HOLY_BENEDIC.Undead` % more damage on the undead for `SKILL_HOLY_BENEDIC.Time` s, applied in `rsRecvAttackData_Old` after Holy Valor. Kept in villages; a running one is not refreshed on another player. Every cast also sends the party packet with the caster first, so a cast on another player buffs the caster too on the server, without an icon (as in the ePT client) |

### Atalanta (`GROUP_ATALANTA = 0x06000000`)

| Tier | Slot | Name |
|------|------|------|
| JOB1 | 1–4 | SHIELD_STRIKE, FARINA, THROWING_MASTERY, VIGOR_SPEAR |
| JOB2 | 1–4 | WINDY, TWIST_JAVELIN, SOUL_SUCKER, FIRE_JAVELIN |
| JOB3 | 1–4 | SPLIT_JAVELIN, TRIUMPH_OF_VALHALLA, LIGHTNING_JAVELIN, STORM_JAVELIN |
| JOB4 | 1–4 | HALL_OF_VALHALLA, X_RAGE, FROST_JAVELIN, VENGEANCE |
| JOB5 | 1 | TALARIA (0xC8): on the caster or a clicked player (not a party buff). The server keeps it and tells the player when it starts and ends (`smTRANSCODE_TALARIA`, `rsUpdateTalaria`); while it runs `SKILL_TALARIA.Speed` is added to the move speed and the step limit is lifted as the speed boots do |
| JOB5 | 2 | GALAXY_COUP (0xC9): the area within `SKILL_GALAXY_COUP.Range` of the target, rolled with `SKILL_GALAXY_COUP.Accuracy` % more attack rating, takes the attack roll raised by `SKILL_GALAXY_COUP.Damage` % |
| JOB5 | 3 | SUMMON_ARCUDA (0xCA): Recall Wolverine's rules: the monster "아르쿠다" (`100_s_Arcuda.inf`) with `Summon_Arcuda_*` stats (defence + 2 × the caster's Agility) for 355 s, manual or automatic like the other summons |
| JOB5 | 4 | SNIPPY_FEAR (0xCB): approach weapon range + `SKILL_SNIPPY_FEAR.Range`. A javelin and a hit on each of the 2 events: `SKILL_SNIPPY_FEAR.Damage` %, the critical chance growing by `SKILL_SNIPPY_FEAR.Critical` % of itself |

### Priestess (`GROUP_PRIESTESS = 0x07000000`)

| Tier | Slot | Name |
|------|------|------|
| JOB1 | 1–4 | HEALING, HOLY_BOLT, MULTISPARK, HOLY_MIND |
| JOB2 | 1–4 | MEDITATION, DIVINE_LIGHTNING, HOLY_REFLECTION, GRAND_HEALING |
| JOB3 | 1–4 | VIGOR_BALL, RESURRECTION, EXTINCTION, VIRTUAL_LIFE |
| JOB4 | 1–4 | GLACIAL_SPIKE, REGENERATION_FIELD, CHAIN_LIGHTNING, SUMMON_MUSPELL |
| JOB5 | 1 | SPIRIT_IMPACT (0xCC): the motion follows the weapon's attack speed, no magic circle. On the event the monsters around the target within **Crescent Moon's** radius (as the ePT client selects them) take the spell roll; `SKILL_SPIRIT_IMPACT.Range` is the server's `AttackSize`. Spell: base + half the level + Spirit/2..Spirit + weapon ×2..×5 (`SpellPower`, with the caster's Spirit as the server holds it) |
| JOB5 | 2 | PIERCING_ICE (0xCD): a sure single hit when the ice spear lands: `SKILL_PIERCING_ICE.Damage` plus the attack damage raised by `SKILL_PIERCING_ICE.Percent` %, no critical |
| JOB5 | 3 | SUMMON_RAMIEL (0xCE): Summon Muspell's companion (`RamielCompanion`) for `SKILL_SUMMON_RAMIEL.Time` s, hitting every `SKILL_SUMMON_RAMIEL.Delay` s for `SKILL_SUMMON_RAMIEL.Damage`; while it is out the server blocks `SKILL_SUMMON_RAMIEL.Block` % of player hits (`rsBuffEvades`) and, as the v3215 server does (ePT only on player hits), of monster hits. Summon Muspell and Ramiel refuse each other; Force Orbs do not raise its hits. The undead absorption in its description is applied by no ePT binary and not by us |
| JOB5 | 4 | BLESSING_KRISHNA (0xCF): self buff for `SKILL_BLESSING_KRISHNA.Time` s: `SKILL_BLESSING_KRISHNA.Defense` % defence and `SKILL_BLESSING_KRISHNA.Absorb` absorption on the client; the server subtracts the absorption from player hits after Nerves of Steel (monster hits use the client's absorption) |

### Magician (`GROUP_MAGICIAN = 0x08000000`)

| Tier | Slot | Name |
|------|------|------|
| JOB1 | 1–4 | AGONY, FIRE_BOLT, ZENITH, FIRE_BALL |
| JOB2 | 1–4 | MENTAL_MASTERY, WATORNADO, ENCHANT_WEAPON, DEAD_RAY |
| JOB3 | 1–4 | ENERGY_SHIELD, DIASTROPHISM, SPIRIT_ELEMENTAL, DANCING_SWORD |
| JOB4 | 1–4 | FIRE_ELEMENTAL, FLAME_WAVE, DISTORTION, M_METEO |
| JOB5 | 1 | SILRAPHIM (0xF2): motion speed 70, magic circle. On the event the area within `SKILL_SILRAPHIM.Range` of the target takes the spell roll: base + level + Spirit/2..Spirit + weapon ×2..×5 (`SpellPower`) |
| JOB5 | 2 | VIS_TENUS (0xF3): monsters only, refused on the client and the server for the siege objects, the ePT bosses' sound codes and a monster without one (`VisTenusRefused`). One hit (the attack roll); once it passed the server's checks the monster loses `SKILL_VIS_TENUS.Life` % of its maximum life (dying if its life is not above it) and `SKILL_VIS_TENUS.Damage` % of its attack and skill damage for `SKILL_VIS_TENUS.Time` s, then gets back what it took (`rsUpdateVisTenus`; the ePT server never gave the damage back), so War Cry may end before or after it. A monster under it is not shrunk again, bosses and class 2 are immune, and the caster waits for its end before the next. Every client draws the monster at half size meanwhile |
| JOB5 | 3 | PRIMA_IGNIS (0xF4): a sure single hit: `SKILL_PRIMA_IGNIS.Damage` plus the attack damage raised by `SKILL_PRIMA_IGNIS.Percent` %, no critical |
| JOB5 | 4 | THIRD_ANIMA (0xF5): on the caster, or a clicked Magician, Priestess or Shaman who has none running, for `SKILL_THIRD_ANIMA.Time` s: the spells' base damage +`SKILL_THIRD_ANIMA.Damage` % (plus `SKILL_THIRD_ANIMA.SpiritBonus` by the caster's Spirit Elemental level as its saved record holds it, as the ePT server adds), after Spirit Elemental (`rsSpellBoost`), and `SKILL_THIRD_ANIMA.ManaLoss` % less maximum mana. Every client draws Zenith's circling aura with Third Anima's images on the player who takes it. It and Spirit Elemental end each other |

### Assassin (`GROUP_ASSASSIN = 0x10000000`)

Behaviour follows the ePT client and v3215 server as reverse-engineered in
`notes/re/ept-assassin-spec.md`; the tables are v3215's (the same as the skills site). In these
tables "attacking rate" is attack power and "accuracy" is attack rating. Every active skill needs a
dagger (`sinWD1`). Casts run at motion speed 70, except Sore Sword and Beat Up, which follow the
weapon's attack speed. Damage leaves on the motion events of `M6Bip.inx`, not when the cast starts.

| Tier | Slot | CODE | Name | `SKILL_PLAY` | Behaviour |
|------|------|------|------|------|-----------|
| JOB1 | 1 | 0x10010001 | STINGER | 0x31 | Approach 100. One hit on motion event 2: adds `SKILL_STINGER.Damage`, +30% against Normal and Mutant monsters |
| JOB1 | 2 | 0x10010002 | RUNNING_HIT | 0x32 | A hit on each of the 2 events, `SKILL_RUNNING_HIT.Damage` % |
| JOB1 | 3 | 0x10010003 | DAGGER_MASTERY | — | Passive: `SKILL_DAGGER_MASTERY.Damage` % of weapon damage with a dagger (the Melee Mastery rule) |
| JOB1 | 4 | 0x10010004 | WISP | 0x34 | Targeted, approach `SKILL_WISP.Range`. Event 1: `Wisp2` aura on the target; the server weakens that monster by `SKILL_WISP.Damage` % for `SKILL_WISP.Time` s (`ApplyHolyMind`) |
| JOB2 | 1 | 0x10020001 | VENOM_TALON | 0x35 | A hit on each of the 2 events, `SKILL_VENOM_TALON.Damage` %; no element |
| JOB2 | 2 | 0x10020002 | ALAS | 0x36 | Party buff (radius 350): `SKILL_ALAS.Evasion` % extra evasion against monsters for `SKILL_ALAS.Time` s, rolled on the server; a running Alas is not refreshed |
| JOB2 | 3 | 0x10020003 | SOUL_SHOCK | 0x37 | Event 1: stun area at the caster, the Roar rule (`AttackState` 2, `SKILL_SOUL_SHOCK.Range`, `SKILL_SOUL_SHOCK.Time`) |
| JOB2 | 4 | 0x10020004 | ATTACK_MASTERY | — | Passive: `SKILL_ATTACK_MASTERY.Accuracy` % of the final attack rating (ePT 0x4b3607); `SKILL_ATTACK_MASTERY.Evasion` % evasion rolled on the client (`AssassinExtraEvasion`) |
| JOB3 | 1 | 0x10040001 | SORE_SWORD | 0x39 | A hit on each of the 2 events, `SKILL_SORE_SWORD.Damage` % |
| JOB3 | 2 | 0x10040002 | BEAT_UP | 0x3A | On each of the 2 events an area of radius `Beat_Up_Range` (70) around the target: weapon damage +`SKILL_BEAT_UP.Damage` % to the target, half of it to the others |
| JOB3 | 3 | 0x10040003 | INPES | 0x3B | Buff: `SKILL_INPES.Speed` % weapon speed and attack motion speed with a dagger (the Swift Axe rule) |
| JOB3 | 4 | 0x10040004 | BLIND | 0x3C | Stealth on the Vanish state with the Blind tables: next hit +`SKILL_BLIND.Damage` %, monster sight `SKILL_BLIND.Sight` % |
| JOB4 | 1 | 0x10080001 | FROST_WIND | 0x3D | A hit on each of the 2 events, `SKILL_FROST_WIND.Damage` %; no element |
| JOB4 | 2 | 0x10080002 | FATAL_MASTERY | — | Passive: `SKILL_FATAL_MASTERY.Critical` % critical with a dagger (the original's empty weapon list never granted it) |
| JOB4 | 3 | 0x10080003 | POLLUTION | 0x3F | Event 2, only with an attack target: up to `SKILL_POLLUTION.Hits` monsters within `SKILL_POLLUTION.Range` of the caster take Venom Spear's hit (half the weapon damage, poison) and `SKILL_POLLUTION.Damage` poison per second for `SKILL_POLLUTION.Time` s |
| JOB4 | 4 | 0x10080004 | PASTING_SHADOW | 0x3E | A sure hit at the cast and a normal hit on event 1, each `SKILL_PASTING_SHADOW.Damage` % |
| JOB5 | 1 | 0x10100001 | SHADOW_BOMB | 0xF6 | Event 1: up to `SKILL_SHADOW_BOMB.MaxHits` monsters within `SKILL_SHADOW_BOMB.Range` of the caster (accuracy rolled) take `SKILL_SHADOW_BOMB.Damage` raised by **Land Mining's** rate (`SKILL_LAND_MINING.Rate`, as the v3215 server does; the skill's own 40–130% table is shown by no binary's damage) plus the attack damage; more targets refuse the packet |
| JOB5 | 2 | 0x10100002 | RISING_SLASH | 0xF7 | One hit, `SKILL_RISING_SLASH.Damage` % |
| JOB5 | 3 | 0x10100003 | VIOLENT_STAB | 0xF8 | A hit on each of the 2 events, `SKILL_VIOLENT_STAB.Damage` %; the motion follows the weapon's attack speed |
| JOB5 | 4 | 0x10100004 | STORM | 0xF9 | One hit, `SKILL_STORM.Damage` % (a single target, not an area) |

### Shaman (`GROUP_SHAMAN = 0x50000000`)

Behaviour follows `notes/re/ept-shaman-spec.md` (ePT client, which also carries most of the
server damage code, and v3215 server); tables are v3215's. Every cast runs at motion speed 70,
draws the Shaman magic circle (`sinEffect_StartMagic` type 10) and sends its damage on the motion
events of `M7Bip.inx`. Spells ignore accuracy and never crit. Their damage is a `SPELL_DAMAGE` row
(`game/skills/SpellDamage.h`): base + a share of the level + Spirit / divisor + weapon damage ×
multiplier, rolled by the server's `SpellPower` with the weapon part capped by the damage limit.

| Tier | Slot | CODE | Name | `SKILL_PLAY` | Behaviour |
|------|------|------|------|------|-----------|
| JOB1 | 1 | 0x50010001 | DARK_BOLT | 0xE1 | Approach 180. A homing `DarkBolt` and one spell hit |
| JOB1 | 2 | 0x50010002 | DARK_WAVE | 0xE2 | On each of the 2 events a projectile and an area around the target: 70% to everyone, 30% more to the target |
| JOB1 | 3 | 0x50010003 | CURSE_LAZY | 0xE3 | Area at the caster: slows the monsters by `SKILL_CURSE_LAZY.Speed` % for `SKILL_CURSE_LAZY.Time` s, wakes them from a stun and turns them to the caster (`AttackState` 9, `rsApplyCurseLazy`); the monster's `PlayCurseLazy` ticks with the slow and its play data shows `CurseLazy2` to every client (`smTRANSCODE_EFFECT_CURSE_LAZY`). The site's attack decrease is read by no binary, so there is none |
| JOB1 | 4 | 0x50010004 | INNER_PEACE | — | Passive: `SKILL_INNER_PEACE.Mana` % maximum mana (the Mental Mastery rule) |
| JOB2 | 1 | 0x50020001 | SPIRITUAL_FLARE | 0xE5 | Area around the target |
| JOB2 | 2 | 0x50020002 | SOUL_MANACLE | 0xE6 | Approach 150. Once the hit passed the server's checks, holds the monster (`PlayStopCount`, no move or attack) for `SKILL_SOUL_MANACLE.Time` s; bosses and monster class 2 are immune |
| JOB2 | 3 | 0x50020003 | CHASING_HUNT | 0xE7 | Taunt: monsters within `SKILL_CHASING_HUNT.Range` of the caster target them for `SKILL_CHASING_HUNT.Time` s (`AttackState` 10, Compulsion's code and server tolerance `SKILL_COMPULSION.Area`) |
| JOB2 | 4 | 0x50020004 | ADVENT_MIGAL | 0xE8 | Party buff (radius 400): `SKILL_ADVENT_MIGAL.Damage` added to each single-target hit for `SKILL_ADVENT_MIGAL.Time` s; the Migal companion follows the caster |
| JOB3 | 1 | 0x50040001 | RAIN_MAKER | 0xE9 | Self buff: +`SKILL_RAIN_MAKER.Absorb` absorption (also against players, on the server) and −`SKILL_RAIN_MAKER.ManaLoss` % maximum mana |
| JOB3 | 2 | 0x50040002 | LAND_OF_GHOST | 0xEA | Area at the caster |
| JOB3 | 3 | 0x50040003 | HAUNT | 0xEB | Approach 150. `SKILL_HAUNT.Damage` hit; once the hit passed the server's checks, drains `SKILL_HAUNT.LifeAbsorb` % of the monster's maximum life (less its bionic resistance) to the caster, at most 40% of the caster's maximum life; bosses and class 2 are immune |
| JOB3 | 4 | 0x50040004 | SCRATCH | 0xEC | Approach 150. A spell hit on each of the 2 events; no element (Spirit /3 and /2, as the binaries; the site's /6 and /3 is wrong) |
| JOB4 | 1 | 0x50080001 | RECALL_BLOODYKNIGHT | 0xE0 | Summons "Cursed BloodyKnight" (`S_70_Bloodyknight.inf`) with `Bloody_Knight_*` stats for 355 s, manual or automatic like the other summons |
| JOB4 | 2 | 0x50080002 | JUDGEMENT | 0xED | Approach `SKILL_JUDGEMENT.Range`. A spell hit; no element |
| JOB4 | 3 | 0x50080003 | ADVENT_MIDRANDA | 0xEE | Party buff (radius 400): `SKILL_ADVENT_MIDRANDA.Speed` % weapon speed, the same value added to the attack motion speed, for `SKILL_ADVENT_MIDRANDA.Time` s; the Midranda companion follows the caster |
| JOB4 | 4 | 0x50080004 | MOURNING_OF_PRAY | 0xEF | Needs Migal or Midranda. Area at the caster; party members with Migal or Midranda strike around themselves with their own level and stat and the caster's weapon damage |
| JOB5 | 1 | 0x50100001 | CREED | 0xFA | Self buff: `SKILL_CREED.Mana` % maximum mana and `SKILL_CREED.Stamina` % maximum stamina for `SKILL_CREED.Time` s; client stats only, nothing sent |
| JOB5 | 2 | 0x50100002 | PRESS_OF_DEITY | 0xFB | Approach 150, no magic circle. A meteor falls on the target (`PressOfDeity2`, burst `PressOfDeity1`); the area around it is selected within **Mourning Of Pray's** radius, as both original clients do, while `SKILL_PRESS_OF_DEITY.Range` is the server's `AttackSize`. Spell: base + level + Spirit/2..Spirit + weapon ×2..×6 |
| JOB5 | 3 | 0x50100003 | GHOSTLY_NAIL | 0xFC | Approach 150. A spell hit that never misses: base + level + Spirit/2..Spirit + weapon ×(point+3); no element, never critical (the v3215 formula; ePT's differs) |
| JOB5 | 4 | 0x50100004 | HIGH_REGENERATION | — | Passive: `SKILL_HIGH_REGENERATION.Life` % maximum life |

Migal and Midranda exclude each other and are not refreshed while running. Their companions are
`HoEffectType_MusPel` with a non-attacking `CompanionLook`: the effect loader registers
`Effect\AssaEffect\Migal\b_Migal.smd` as the model `Migal.ase` (and its bone animation), as it does
`b_muspel.smd` for Muspell.

The server accepts a party-skill packet only from the caster it lists first, and the new classes'
party skills only from their class at the skill's level. Mourning of Pray echoes skip the level
gate.

### Martial Artist (`GROUP_MARTIALARTIST = 0x20000000`)

Behaviour follows `notes/re/ept-martial-spec.md` (ePT client, v3215 client and server, whose tables
agree); tables are v3215's. Every active skill needs a vambrace (`sinWV1`). Casts run at motion
speed 70, except Leap Smash, which runs 20% slower than the weapon's attack motion. Hits leave on
the motion events of `M8Bip.inx`. The skills' tiers do not follow the low nibble of their
`SKILL_PLAY` bytes, so the server reads them from `ClassSkillTier` (see `AttackSkil` below).

| Tier | Slot | CODE | Name | `SKILL_PLAY` | Behaviour |
|------|------|------|------|------|-----------|
| JOB1 | 1 | 0x20010001 | LOW_KICK | 0xD1 | One hit: adds `SKILL_LOW_KICK.Damage` (min–max), +30% against Mutant and Mechanic monsters |
| JOB1 | 2 | 0x20010002 | STRENGTH_MASTERY | — | Passive: `SKILL_STRENGTH_MASTERY.Damage` % of weapon damage with a vambrace (the Melee Mastery rule) |
| JOB1 | 3 | 0x20010003 | DOUBLE_BACKSPIN_BLOW | 0xD2 | A hit on each of the 2 events, `SKILL_DOUBLE_BACKSPIN_BLOW.Damage` % |
| JOB1 | 4 | 0x20010004 | HYPER_PUNCH | 0xD3 | One hit, `SKILL_HYPER_PUNCH.Damage` %, rolled with `SKILL_HYPER_PUNCH.Accuracy` % more attack rating |
| JOB2 | 1 | 0x20020001 | RAGE | 0xD4 | Self buff: `SKILL_RAGE.Speed` % weapon speed and attack motion speed with a vambrace (the Swift Axe rule) for `SKILL_RAGE.Time` s |
| JOB2 | 2 | 0x20020002 | TWISTER_KICK | 0xD5 | One hit, `SKILL_TWISTER_KICK.Damage` %, +30% against Normal monsters; the critical chance grows by `SKILL_TWISTER_KICK.Critical` % of itself |
| JOB2 | 3 | 0x20020003 | ELBOW_RUSH | 0xD6 | A box 100 wide and 120 deep in front of the caster: weapon damage +`SKILL_ELBOW_RUSH.Damage` % to every monster in it |
| JOB2 | 4 | 0x20020004 | STAMINA_MASTERY | — | Passive: `SKILL_STAMINA_MASTERY.Stamina` % maximum stamina (the Physical Training rule) and `SKILL_STAMINA_MASTERY.Accuracy` % of the final attack rating |
| JOB3 | 1 | 0x20040001 | DEEP_BREATH | 0xD7 | Self buff: +`SKILL_DEEP_BREATH.Life` maximum life while the right hand holds an item, for `SKILL_DEEP_BREATH.Time` s |
| JOB3 | 2 | 0x20040002 | TIGER_CANNON | 0xD8 | Approach 150. A beam to the target and one hit, `SKILL_TIGER_CANNON.Damage` % |
| JOB3 | 3 | 0x20040003 | WAR_CRY | 0xD9 | No damage. The clicked monster and those within `SKILL_WAR_CRY.Range` of it lose `SKILL_WAR_CRY.Damage` % attack power and the critical chance against them rises by −`SKILL_WAR_CRY.Critical` (a negative table) for `SKILL_WAR_CRY.Time` s (`AttackState` 11); a running War Cry is not refreshed and only a full bionic resistance refuses it |
| JOB3 | 4 | 0x20040004 | LEAP_SMASH | 0xDA | A sure hit when the leap starts and a normal hit on event 1, each `SKILL_LEAP_SMASH.Damage` %, +30% against Demon monsters |
| JOB4 | 1 | 0x20080001 | BARRAGE | 0xDB | A hit on each of the 4 events, `SKILL_BARRAGE.Damage` % |
| JOB4 | 2 | 0x20080002 | NERVES_OF_STEEL | 0xDC | Self buff: `SKILL_NERVES_OF_STEEL.Defense` % defence and +`SKILL_NERVES_OF_STEEL.Absorb` absorption (also on the server, against monsters and players) for `SKILL_NERVES_OF_STEEL.Time` s |
| JOB4 | 3 | 0x20080003 | SHOULDER_CHARGE | 0xDD | A hit on each of the 2 events, `SKILL_SHOULDER_CHARGE.Damage` %; the critical chance grows by `SKILL_SHOULDER_CHARGE.Critical` % of itself |
| JOB4 | 4 | 0x20080004 | TYPHOON_KICK | 0xDE | A hit on each of the 3 events, `SKILL_TYPHOON_KICK.Damage` %, rolled with `SKILL_TYPHOON_KICK.Accuracy` % more attack rating |
| JOB5 | 1 | 0x20100001 | DEFENSE_MASTERY | — | Passive: `SKILL_DEFENSE_MASTERY.Defense` % defence with a vambrace in the right hand, before Nerves of Steel's percentage |
| JOB5 | 2 | 0x20100002 | HUNTING_HAWK | 0xFD | A hit on each of the 3 events, `SKILL_HUNTING_HAWK.Damage` %; the motion runs 20% slower than the weapon's attack motion (Leap Smash's rule) |
| JOB5 | 3 | 0x20100003 | LINE_BREAK | 0xFE | A hit on each of the 2 events, `SKILL_LINE_BREAK.Rate` %; the second also strikes up to `SKILL_LINE_BREAK.MaxHits` monsters within `SKILL_LINE_BREAK.Range` of the target: `SKILL_LINE_BREAK.Damage` raised by `SKILL_LINE_BREAK.Rate` plus the attack damage (Shadow Bomb's server rule) |
| JOB5 | 4 | 0x20100004 | HARD_TRAINING | 0xFF | Party buff (radius `SKILL_HARD_TRAINING.Range`): Strength, Agility and Spirit +`Hard_Training_*` % for `SKILL_HARD_TRAINING.Time` s; every value the client derives from them (attack, defence, life, mana, the class stat its attacks send) reads the raised stats (`HardTrainingStat`). The server only relays it |

Rage, Deep Breath, Nerves of Steel and Hard Training are not cast again while they run, and a member
keeps a running Hard Training. Only Nerves of Steel tells the server (`SendProcessSKillToServer`);
the others change the client's own stats.

### Other Skills (`GROUP_OTHERSKILL = 0x09000000`)

```
SKILL_FORCE_ORB, CHANGE_JOB3_QUEST, CHANGE_ELEMENTARY_QUEST
CLANSKILL_ABSORB, CLANSKILL_ATTACK, CLANSKILL_EVASION
BOOSTER_ITEM_LIFE, BOOSTER_ITEM_MANA, BOOSTER_ITEM_STAMINA
SKILLDELAY_ITEM_LIFE
SCROLL_INVULNERABILITY, SCROLL_CRITICAL, SCROLL_EVASION
STONE_R_FIRECRYTAL, STONE_R_ICECRYTAL, STONE_R_LINGHTINGCRYTAL
STONE_A_FIGHTER ... STONE_A_PRIESTESS (class stat stones)
SCROLL_P_INVULNERABILITY, SCROLL_P_CRITICAL, SCROLL_P_EVASION (premium)
```

---

## `AttackSkil` Encoding (Runtime Dispatch Integer)

`smCHAR::AttackSkil` (int member on the player character object) is set during skill activation to carry three packed values used by the animation and damage systems:

```
Bits  7- 0: SKILL_PLAY_xxx  — byte ID for the skill being played
Bits 11- 8: Point           — skill level (1–10) in nibble form
Bits 15-12: param           — extra parameter (multi-hit count, loop index, etc.)
```

Setting pattern from `src/game/skills/SkillSub.cpp`:
```cpp
lpCurPlayer->AttackSkil = SKILL_PLAY_EXTREME_SHIELD | (lpSkill->Point << 8);
```

Extracting in `PlaySkillLoop()` (`src/game/skills/SkillSub.cpp:3572`):
```cpp
int point = (SkillCode >> 8) & 0xF;
int param = (SkillCode >> 12) & 0xF;
```

`SKILL_PLAY_xxx` constants are defined in `src/game/skills/SkillCodes.h`. Values are allocated by class range:

| Range | Class |
|-------|-------|
| `0x01–0x0F` | Mechanician |
| `0x12–0x1F` | Pikeman |
| `0x23–0x2F` | Fighter |
| `0x30–0x3F` | Assassin |
| `0x41–0x4F` | Archer |
| `0x50–0x5F` | Knight |
| `0x60–0x6F` | Atalanta |
| `0x70–0x7F` | Priestess |
| `0x80–0x8F` | Magician |
| `0x90–0x91` | Extra (DIVINE_PIERCING2/3) |
| `0xA0–0xB8` | Blessing/Crystal items |
| `0xC0–0xC1` | Pet attack |
| `0xD0` | SOD item |
| `0xD1–0xDE` | Martial Artist (tier from `ClassSkillTier`) |
| `0x92–0x9F`, `0xC2–0xCF`, `0xF2–0xFF` | Tier 5 of every class (tier from `ClassSkillTier`) |
| `0xE0–0xEF` | Shaman (tier in the low nibble; the summon takes 0) |
| `0xF0–0xF1` | Special/Lovely Life |

Outside the bytes `ClassSkillTier` lists, the server reads a skill's tier from the low nibble below `0xC0`: the level gate (`rsCheckSkillLevel`: 1–4 first tier, 5–8 second, 9–C third, D–F and 0 fourth) and the Force Orb scaling (`AddForceOrbPower`, which gives nibble 0 no tier). The Assassin bytes stay in 1–F. The level gate also covers the Shaman block 0xE0–0xEF, where only the summon, which deals no damage, uses nibble 0. The Martial Artist bytes 0xD1–0xDE and every tier-5 byte do not encode their tier; `ClassSkillTier` lists it, the level gate then applies the same thresholds (9, 19, 39, 59, and 79 for tier 5) and the Force Orb scales them as the nibble rule's tiers (tier 5 as tier 4). Notable allocation gaps: `0x10–0x11` skipped in Pikeman range (see Gotchas below), `0x20–0x22` skipped before Fighter, multiple Pikeman JOB1 skills start at `0x12`.

---

## Activation Flow (Client-Side)

### Phase 1 — Input Routing

The UI detects a left-click or right-click (or hotkey) and resolves the bound skill from `sinSkill.pLeftSkill` / `sinSkill.pRightSkill`. The calling code determines whether to call `OpenPlaySkill()` (no target, self/AOE) or `PlaySkillAttack()` (requires a selected target character).

### Phase 2 — Validation (`sinCheckSkillUseOk`)

Defined in `Morayion.cpp` (removed; now `src/game/skills/morion/`). Called at the start of both `OpenPlaySkill()` and `PlaySkillAttack()`.

Checks performed in order:
1. `CheckCharSkillInfo()` — anti-tamper of in-memory skill data.
2. Class/skill match — extracts `GROUP_xxx` from `lpSkill->CODE` and compares to the player's `JOB_CODE`. Rejects mismatches immediately.
3. Mana check — dispatches through 4 branches for premium item discounts:
   - Both `m_ManaReducePotiontime > 0` AND `m_TerryTime > 0` AND `GravityScroolCheck[1]==1`: discount = `(mana_cost * m_ManaReducePotionValue / 100) + (mana_cost * 20 / 100)`
   - Only `m_ManaReducePotiontime > 0`: discount = `mana_cost * m_ManaReducePotionValue / 100`
   - Only `m_TerryTime > 0` AND `GravityScroolCheck[1]==1`: 20% flat discount
   - No premium: no discount
   - NOTE: The stamina check is **entirely commented out** in `sinCheckSkillUseOk` (Morayion.cpp lines 87-113). Stamina is only checked in `CheckUseSkillState()` which sets `UseSkillFlag`. The final return checks `lpSkill->UseSkillFlag`.
4. FORCE_OF_NATURE and HALL_OF_VALHALLA re-use prevention — checks that these long-duration buffs are not already active in `ContinueSkill[]`.
5. Mutual exclusion — walks `sinNotToggleSkill_CODE[][5]` table (Morayion.cpp:14). Each row lists up to 4 skills that cannot be simultaneously active. If a row-mate is currently active in `ContinueSkill[]`, use is blocked.
6. Weapon type — checks `lpSkill->Skill_Info.UseWeaponCode[8]`; if the array is non-empty, the equipped weapon's item code must appear in it.
7. METAL_ARMOR special case — requires the player to be wearing matching armor (armor `JobCodeMask` must match player `JobBitMask`).
8. Secondary-slot weapon check — for Shield Strike, Soul Sucker, Extreme Shield, Divine Inhalation, Spark Shield, Godly Shield: verifies that a shield or off-hand weapon is present in the secondary equipment slot.

Returns `FALSE` on any failure; returns `TRUE` to proceed.

### Phase 3 — Resource Deduction and State Commit (`FuncPointer`)

Each `sSKILL_INFO` has a `FuncPointer` field that points to the `F_xxx()` function for that specific skill. These are declared in `Morayion.h` (removed; now `src/game/skills/morion/MorionSkills.h`) and `Tempskron.h` and implemented in their respective `.cpp` files.

**For Mechanician/Fighter/Pikeman/Archer** — `F_xxx()` implementations are in `Tempskron.cpp`. They typically call `RequireStateCheck(CheckMana)` for validation, then `ContinueSkillUse()` for buff skills or inline the mana deduction via `sinSetMana()`/`sinSetStamina()`.

**For Knight/Atalanta/Priestess/Magician** — `F_xxx()` implementations are in `Morayion.cpp`. They typically call `sinUseManaStamina()` directly.

Simple attack skills (Morayion.cpp example):
```cpp
int F_Sword_Blast() { sinUseManaStamina(pUseSkill); return TRUE; }
```

Passive skills:
```cpp
int F_Physical_Traning() { return TRUE; }  // no cost, no state change
```

Buff/duration skills (Morayion.cpp example):
```cpp
int F_HolyBody() {
    pUseSkill->UseTime = SKILL_HOLY_BODY.Time[pUseSkill->Point - 1]; // set duration
    sinContinueSkillSet(pUseSkill);    // register in ContinueSkill[]
    sinUseManaStamina(pUseSkill);      // deduct MP/SP
    sinSwitchSkill(pUseSkill);         // cancel mutually exclusive buffs
    return TRUE;
}
```

Buff/duration skills (Tempskron.cpp example):
```cpp
int F_Extreme_Shield() {
    CheckMana = SkillLevels<SKILL_EXTREME_SHIELD, SkillColumn::UseMana>()[pUseSkill->Point-1]; // apply premium discount...
    if (RequireStateCheck(CheckMana)) {
        // verify shield equipped
        CheckCharForm();
        SwitchSkill(pUseSkill);
        SkillIndex = ContinueSkillUse(pUseSkill, SKILL_EXTREME_SHIELD.Time[pUseSkill->Point-1]);
        // set PlusState bonuses, deduct mana, mastery increment, send network packet
        return TRUE;
    }
    return FALSE;
}
```

`sinUseManaStamina()` (`Morayion.cpp:241`):
- Deducts MP via `sinSetMana()` with same 4-branch premium discount logic.
- Deducts SP via `sinSetStamina()` with stamina-potion discount via `m_StaminaReducePotionValue`.
- Calls `cSkill.CheckSkillMasteryForm(pSkill)` + `cSkill.ReformSkillMasteryForm(pSkill)` to accumulate mastery.
- Increments `UseSKillIncreCount`; when it reaches `sinMasteryIncreaIndex[SkillNum] + ((Point-1)/3)`, increments `UseSkillCount` by `USE_SKILL_MASTERY_COUNT=100` and resets counter.

`sinMasteryIncreaIndex[16]` (Tempskron.cpp:34): `{5,5,5,5,7,7,7,7,9,9,9,9,14,15,16,17}` — indexed by `sSKILL_INFO.SkillNum` (which is set to `j-1` where `j` is the 1-based skill position in `UseSkill[]`).

### Phase 4 — Animation and Damage Dispatch

**For self/AOE skills — `OpenPlaySkill()` (`src/game/skills/SkillSub.cpp:41`):**

1. Checks village field state (some skills blocked in safe zones — `StageField[OnStageField]->State==FIELD_STATE_VILLAGE`).
2. Calls `sinCheckSkillUseOk()`. On failure, returns 0.
3. Large `switch(lpSkill->Skill_Info.CODE)` dispatches per skill.
4. Each case sets `lpCurPlayer->AttackSkil = SKILL_PLAY_xxx | (lpSkill->Point << 8)`.
5. Calls `BeginSkill(SkilCode, Level, NULL, x, y, z)` — starts the visual/sound effect.
6. Calls `SetMotionFromCode(CHRMOTION_STATE_SKILL)` — triggers the animation.
7. Optionally sets `MotionLoopSpeed` and `MotionLoop` count for multi-hit skills.
8. For instant AOE: calls `dm_SelectRange(radius)` then `dm_SendRangeDamage()`.

**For targeted attack skills — `PlaySkillAttack()` (`src/game/skills/SkillSub.cpp:1357`):**

1. Validates PK mode and target state.
2. Calls `sinCheckSkillUseOk()`. On failure, returns 0.
3. PK-mode bypass for friendly skills (Healing, Enchant Weapon) — allows casting on party members regardless of PK mode.
4. Multi-hit skills set `MotionLoop` to the desired hit count.
5. For single-target: calls `dm_SendTransDamage(lpChar)`.
6. For targeted AOE: calls `dm_SelectRange(radius)` + `dm_SendRangeDamage()` centered on the target.

Both paths send a network packet to the server containing the `AttackSkil` value; the server re-validates and applies authoritative damage.

---

## Resource Costs

### MP Cost

Formula: `MP_cost = SkillLevels(CODE, SkillColumn::UseMana)[Point - 1]`; a passive has no `UseMana` row (`FindSkillLevels` returns nullptr) and costs nothing.

Premium item discount hierarchy (checked in `sinCheckSkillUseOk` and `sinUseManaStamina`):
```
if (m_ManaReducePotiontime > 0 AND m_TerryTime > 0 AND GravityScroolCheck[1]==1):
    effective_cost = cost - (cost * m_ManaReducePotionValue / 100) - (cost * 20 / 100)
elif m_ManaReducePotiontime > 0:
    effective_cost = cost - (cost * m_ManaReducePotionValue / 100)
elif m_TerryTime > 0 AND GravityScroolCheck[1]==1:
    effective_cost = cost - (cost * 20 / 100)   // 20% flat discount
else:
    effective_cost = cost
```

`GravityScroolCheck[1]==1` appears to be the condition for the "Terry" (gravity scroll) premium item being active.

`UseSkillFlag` on the `sSKILL` is set by `cSKILL::CheckUseSkillState()` (`sinSkill.cpp:5231`) every frame — `1` if `sinGetMana() >= effective_cost AND sinGetStamina() >= sp_cost`, `0` otherwise (skill icon greyed in UI). This has 6 branches for all combinations of premium item discounts.

### SP (Stamina) Cost

Formula: `SP_cost = UseStamina[0] + UseStamina[1] * (Point - 1)`.

`UseStamina[1] = 0` means flat SP cost regardless of skill level. Stamina potion discount: `m_StaminaReducePotionValue` percentage reduction when `m_StaminaReducePotiontime > 0`.

### HP Cost (Raving Only)

Raving deducts a percentage of max HP per multi-hit loop tick (`src/game/skills/SkillSub.cpp:3633`):
```cpp
PlaySkillSubLife(
    ((int)(SKILL_RAVING.UseLife[point-1] * 10) * lpChar->smCharInfo.Life[1]) / 1000
);
```
`SKILL_RAVING.UseLife[10]` is a rate column in `SkillTable.h`: `{1.f, 1.3f, 1.6f, 1.9f, 2.2f, 2.5f, 2.8f, 3.1f, 3.4f, 3.7f}` — representing tenths of a percent of max HP per hit (level 1 = 0.1% per hit, level 10 = 0.37% per hit).

---

## Multi-Hit Skills and `PlaySkillLoop()`

Some skills deal damage multiple times per activation (Critical Hit, Raving, Avalanche, Elemental Shot, Storm Javelin, Bomb Shot). These set `MotionLoop = hitCount` during `PlaySkillAttack()`, causing the animation system to call `PlaySkillLoop(SkillCode, lpChar)` once per loop tick.

`PlaySkillLoop()` is defined at `src/game/skills/SkillSub.cpp:3565`:

```cpp
int PlaySkillLoop(int SkillCode, smCHAR *lpChar) {
    int point = (SkillCode >> 8) & 0xF;
    int param = (SkillCode >> 12) & 0xF;
    switch (SkillCode & 0xFF) {
        case SKILL_PLAY_CRITICAL_HIT: ...  // calls dm_SendTransDamage
        case SKILL_PLAY_RAVING:            // deducts HP via PlaySkillSubLife, then dm_SendTransDamage
        case SKILL_PLAY_AVALANCHE:    ...
        // etc.
    }
}
```

`param` (bits 12-15) carries loop-iteration data (e.g., current hit index for damage ramping).

---

## Buff Duration Tracking (ContinueSkill)

The 70-tick-per-second game rate is the fundamental timing unit throughout the skill system.

```
1 second   = 70 ticks
Buff expiry = UseTime * 70 total ticks
Blink warning: CheckTime > (UseTime - 4) * 70 ticks
Alpha fade:    (UseTime*70 - CheckTime) < 180 ticks (~2.5 sec)
```

**The real buff expiry handler is `CheckContinueSkill()` in `Tempskron.cpp` (removed; now `src/game/skills/tempskron/`)**, called every frame from `sinSubMain()` (`src/app/sinSubMain.cpp:140`). It:
- Increments `ContinueSkill[i].CheckTime++` each frame for all active slots (`Tempskron.cpp:170`).
- Forces `CheckTime = UseTime * 70` (instant expiry) when player HP reaches 0, except for quest markers, clan skills, scroll buffs, and booster items (`Tempskron.cpp:151-156`).
- Forces instant expiry when entering a village field for most combat buffs (`Tempskron.cpp:158-167`).
- Zeros `Flag`, `UseTime`, `CheckTime`, and visual state fields when `CheckTime >= UseTime * 70` (`Tempskron.cpp:176-199`).
- Calls `cInvenTory.SetItemToChar()` on expiry to recompute character stats.
- Handles per-skill expiry side effects (e.g., resetting `SkillTextColor` for PHYSICAL_ABSORB).
- Clan skills (`CLANSKILL_ABSORB`, `CLANSKILL_ATTACK`, `CLANSKILL_EVASION`) and `CHANGE_ELEMENTARY_QUEST` decrement their `CheckTime` immediately after incrementing it (net zero), so they never expire (`Tempskron.cpp:172-175`).

**IMPORTANT**: `sinCheckContinueSkill()` in `Morayion.cpp:349` is a separate, stub function whose body is entirely commented out and always returns TRUE. It is called from `cSKILL::Main()` (`sinSkill.cpp:1013`) but does nothing. The actual expiry logic runs in the `CheckContinueSkill()` from `Tempskron.cpp`. Do not confuse these two identically-named functions.

`cSKILL::Main()` (`sinSkill.cpp:865`) runs every frame and handles visual buff display:
- Sorts `ContinueSkill[]` slots for UI display ordering (via `TempContinueSkill[]` copy).
- Checks and decrements Virtual Life timer (`sinVirtualLifeTime * 70` tick threshold).
- Checks Booster, Stamina, and SkillDelay timer countdowns (all in 70-tick units).
- Calls `sinCheckContinueSkill()` (the no-op stub).
- Every 700 ticks (~10 seconds), calls `CheckSkillPoints()` to verify learned skill point forms.
- Updates `UseSkillFlag` for all usable skills via `CheckUseSkillState()`.

---

## Buff Cancellation and Mutual Exclusion

### `SwitchSkill()` — Exclusive Buff Groups

Defined in `Tempskron.cpp:82`. Called from `F_xxx()` functions after registering a buff. Uses `sinSkillswitchCODE[][10]` table:

```cpp
DWORD sinSkillswitchCODE[10][10] = {
    {SKILL_PHYSICAL_ABSORB, SKILL_MAXIMIZE, SKILL_AUTOMATION, SKILL_METAL_ARMOR, 0},
    {SKILL_EXTREME_SHIELD,  SKILL_SPARK_SHIELD, 0},
    {SKILL_CONCENTRATION,   SKILL_SWIFT_AXE, 0},
    {SKILL_FALCON, SKILL_GOLDEN_FALCON, SKILL_SCOUT_HAWK, 0},
    {SKILL_DIVINE_INHALATION, SKILL_GODLY_SHIELD, 0},
    {STONE_R_FIRECRYTAL, STONE_R_ICECRYTAL, STONE_R_LINGHTINGCRYTAL, 0},
    {STONE_A_FIGHTER, ..., STONE_A_PRIESTESS, 0},
    0};
```

When activating a buff, `SwitchSkill()` cancels any other active buff from the same row and sends `SendCancelSkillToServer()`.

### `sinNotToggleSkill_CODE[][5]` — Pre-Cast Mutual Exclusion

Defined in `Morayion.cpp:14`. Used by `sinCheckSkillUseOk()` to PREVENT activation if a row-mate is active. This is distinct from `SwitchSkill()` which cancels AFTER activation. The table includes all individual buff skills that cannot stack:

```cpp
{SKILL_HOLY_BODY, SKILL_HOLY_VALOR, SKILL_DRASTIC_SPIRIT, 0},  // KN group-excl
{SKILL_ZENITH, 0},
{SKILL_WINDY, 0},
{SKILL_HOLY_REFLECTION, 0},
{SKILL_SPIRIT_ELEMENTAL, 0},
{SKILL_DANCING_SWORD, 0},
{SKILL_CONCENTRATION, 0},
{SKILL_SWIFT_AXE, 0},
{SKILL_FALCON, 0},
{SKILL_GOLDEN_FALCON, 0},
{SKILL_SCOUT_HAWK, 0},
{SKILL_DIVINE_INHALATION, 0},
{SKILL_METAL_ARMOR, 0},
{SKILL_SPARK_SHIELD, 0},
{SKILL_VANISH, 0},
{SKILL_GODLY_SHIELD, 0},
{SKILL_GOD_BLESS, 0},
{SKILL_FROST_JAVELIN, 0},
{SKILL_REGENERATION_FIELD, 0},
{SKILL_SUMMON_MUSPELL, 0},
{SKILL_FIRE_ELEMENTAL, 0},
{SKILL_DISTORTION, 0},
// {SKILL_COMPULSION, 0},  // COMMENTED OUT (date: 10.08.10)
{SKILL_MAGNETIC_SPHERE, 0},
{SKILL_METAL_GOLEM, 0},
{SKILL_BERSERKER, 0},
{SKILL_ASSASSIN_EYE, 0},
{SKILL_VAGUE, 0},
{SKILL_RECALL_WOLVERIN, 0},
{SCROLL_INVULNERABILITY, 0}, {SCROLL_CRITICAL, 0}, {SCROLL_EVASION, 0},
{STONE_R_FIRECRYTAL, 0}, {STONE_R_ICECRYTAL, 0}, {STONE_R_LINGHTINGCRYTAL, 0},
{STONE_A_FIGHTER, 0}, ... {STONE_A_PRIESTESS, 0},
0  // terminator
```

Note: COMPULSION was removed from the exclusion table (commented out). Note also that `SKILL_ENERGY_SHIELD` is not in the table — instead ENERGY_SHIELD and COMPULSION cancel each other when registered via `sinContinueSkillSet()` (`Morayion.cpp:318`).

---

## Mastery System

Each skill in `sSKILL_INFO` has a `SkillNum` index into `sinMasteryIncreaIndex[16]` (Tempskron.cpp:34): `{5,5,5,5,7,7,7,7,9,9,9,9,14,15,16,17}`. The mastery pipeline:

1. `sinUseManaStamina()` / F_xxx() calls `cSkill.CheckSkillMasteryForm(pSkill)` + `cSkill.ReformSkillMasteryForm(pSkill)` after every successful use.
2. These increment `UseSKillIncreCount` on the `sSKILL` instance.
3. When `UseSKillIncreCount` reaches `sinMasteryIncreaIndex[SkillNum] + ((Point-1)/3)`, `UseSkillCount` increments by `USE_SKILL_MASTERY_COUNT=100` and `UseSKillIncreCount` resets to 0.
4. `UseSkillMastery` tracks total accumulated mastery. `sSKILL.Mastery` (0–100) is reset to 0 on each use by `sinUseManaStamina()`.
5. The mastery values feed `RequireMastery` checks in `sSKILL_INFO` — a skill with `RequireMastery[0]=50` cannot be learned until the prerequisite skill's mastery has accumulated 50 units.

Note: `SkillNum` in `SearchUseSkill()` is overridden to `j-1` (sinSkill.cpp:1440) where `j` is the slot index in `UseSkill[]`, so the mastery increment rate depends on skill position in the UI, not on the skill's `SkillNum` from `sSkill_Info[]`.

---

## Attack Range Override (`GetSkillDistRange`)

Defined at `src/game/skills/SkillSub.cpp:1199`. Returns an overridden attack range (in world units = `value * fONE`) for skills that extend or change reach, or returns 0 for skills that use the weapon's default range.

Skills with non-default ranges include:
- `SKILL_MECHANIC_BOMB`: `SKILL_MECHANIC_BOMB.AttackRange[Point-1] * 3 * fONE`
- `SKILL_SPARK`: fixed `140 * fONE`
- `SKILL_EXPANSION`: `AttackRange + ((AttackRange - 50*fONE) * SKILL_EXPANSION.Size[Point-1]) / 100`
- `SKILL_VENGEANCE`: `AttackRange + SKILL_VENGEANCE.Range[Point-1] * fONE`
- `SKILL_TORNADO`: `SKILL_TORNADO.Range[Point-1]`
- `SKILL_SWORD_BLAST`: `SKILL_SWORD_BLAST.ShootingRange[Point-1]`
- `SKILL_SHIELD_STRIKE`: fixed `110 * fONE`
- `SKILL_HEALING`: fixed `180 * fONE`
- `SKILL_HOLY_BOLT`: fixed `170 * fONE`
- `SKILL_MULTISPARK`: fixed `210 * fONE`
- Various Priestess/Magician ranged skills with fixed or level-scaled values.

---

## Motion Blur (`SetSkillMotionBlurColor`)

Defined at `src/game/skills/SkillSub.cpp:3744`. Applies additive RGB tints to `smRender.Color_R/G/B` for specific skills that use motion blur. Only applied for:

- Critical Hit, Raving, Impact, Triple Impact, Brutal Swing, Chain Lance.

This is purely a visual effect driven by the `SKILL_PLAY_xxx` code stored in `AttackSkil`.

---

## Scout Hawk Bonus (`GetSkillPower`)

Defined at `src/game/skills/SkillSub.cpp:3796`. The Scout Hawk skill places a hawk familiar at a world position tracked by the file-local static `static sSKILL Skill_ScoutHawk` (`SkillSub.cpp:34`).

```cpp
int GetSkillPower(smCHAR *lpChar, smCHAR *lpChar2, int dx, int dy, int dz) {
    switch (lpChar->HoSkillCode) {
    case SKILL_SCOUT_HAWK:
        if (Skill_ScoutHawk.Point) {
            // compute dist^2 from hawk to target
            if (dist < 512*512)  // 512 world units radius
                return SKILL_SCOUT_HAWK.AttackRate[Skill_ScoutHawk.Point-1];
        }
        break;
    }
    return NULL;  // returns 0/NULL when no bonus
}
```

This bonus is applied to ranged attack calculations when the target is within the hawk's influence radius.

---

## Anti-Cheat Systems

### `CheckPlaySkill()` — Point Allocation Validation

Defined at `src/game/skills/SkillSub.cpp:3837`. Called periodically to catch client-side skill point tampering.

The function sums `sinSkill.UseSkill[cnt].Point` for `cnt=1..12` (only first 12 skills, not all 17 — the loop is `for(cnt=1;cnt<13;cnt++)`). Any skill with `Point > 10` adds `16384` as a penalty signal.

```cpp
int OverPoint = ((lpCurPlayer->smCharInfo.Level - 8) / 2) + 1; // level-based allowance
OverPoint += GetSkillPoint_LevelQuest(Level, sinQuest_levelLog); // quest bonuses
if (OverPoint < point) {
    // SkillError = 1 → send smTRANSCODE_WARNING_SKILL with WParam=1
}
```

The function also checks mastery accumulation: if `UseSkillCount` total has grown by more than 300 since last check (stored in obfuscated `LastSkillMastery` via XOR with `(DWORD)LearnSkillEffect`), it triggers `SkillError = 2` — unless a booster item (codes `sinBI1|sin39`, `sin40`, or `sin41`) is active.

Obfuscation of the saved count: `LastSkillMastery = (-SkillCount) ^ ((DWORD)LearnSkillEffect)`.

### `CheckSkillPoints()` — Learned Skill Point Forms

Defined in `src/game/skills/sinSkill.cpp`. Called from `cSKILL::Main()` and runs every `70*10 = 700` ticks (~10 seconds) via the `SkillDataCheckDelayTime` counter.

For every used skill slot `j = 1 .. SIN_MAX_USE_SKILL-1` with `Flag` set:
- on the first pass only (`SkillDataCheckFlag2 == 0`), `ReformSkillPointForm()` stores the obfuscated point form;
- `CheckSkillPointForm()` and `CheckSkillMasteryForm()` validate the slot's point and mastery forms; a mismatch reports `SendSetHackUser3(54, …)` (point form) or `SendSetHackUser3(52, …)` (mastery form) and ends the pass with `FALSE`.

`SkillDataCheckFlag2` is then set, so later passes only verify. The skill stat tables (`SkillTable.h`, `sSkill_Info[]`) carry no checksum: they may be edited without the client reporting itself.

---

## Skill Data Initializer Format (`sinSkill_Info.h`)

The file `src/game/skills/sinSkill_Info.h` is an array initializer included directly inside the `sSkill_Info[]` array initializer in `sinSkill.cpp`. Each entry follows:

```cpp
{"SkillName", "Description text",
 RequireLevel,
 UseStamina0, UseStamina1,           // flat base + per-level increment
 RequireMastery0, RequireMastery1,
 {elem0, elem1, elem2},
 {weaponCode0, weaponCode1, ..., 0}, // 0-terminated list (max 8)
 F_FunctionPointer,
 SKILL_CODE,
 SIN_SKILL_USE_xxx,
 SkillNum},                          // mastery lookup index
```

Language localization: Korean strings are inline; other languages via:
```cpp
#include "Language/xx/xx_sinSkill_Info.h"
```
guarded by preprocessor defines.

---

## Stat Table Layout (`SkillTable.h`)

Every per-level value of a skill is one `constexpr` row of `SkillTable.h`: the skill code, a `SkillColumn` and ten
values, indexed `[0..9]` for skill levels `[1..10]`. A column has one shape, read by its own accessor:

| Accessor | Values | Example |
|---|---|---|
| `SkillLevels<code, column>()` | `int` per level | `SkillLevels<SKILL_HYPER_SONIC, SkillColumn::Time>()[point - 1]` |
| `SkillLevelRanges<code, column>()` | `{min, max}` per level | `SkillLevelRanges<SKILL_MECHANIC_BOMB, SkillColumn::Damage>()[point - 1][0]` |
| `SkillLevelRates<code, column>()` | `float` per level | `SkillLevelRates<SKILL_RAVING, SkillColumn::UseLife>()` |
| `SkillLevelSpells<code, column>()` | `SPELL_DAMAGE` per level | `SkillLevelSpells<SKILL_DARK_BOLT, SkillColumn::Damage>()` |
| `FindSkillLevels(code, column)` | `int` per level, or nullptr | the mana cost of a skill known at run time; absent for passives |

The accessors find their row at compile time, so a skill and column without a row fails to build
(`static_assert`) and a read costs one array access. `UseMana` is every active skill's mana cost; `Time` its
duration in seconds. In this documentation `SKILL_X.Column` names the `SkillColumn::Column` row of `SKILL_X`, e.g.
`SKILL_RECALL_WOLVERIN.Life` = {2000, 2200, ..., 3800}.

## Tooltip Text (`cSKILL::ShowSkillInfo`)

The tooltip is two parallel columns: labels in `szSkillInfoBuff` and values in
`szSkillInfoBuff2`, one `\r`-terminated line each, with `LineCount` sizing the
box. Each skill's case adds its lines with `AddSkillInfoLine(LineCount, label,
valueFormat, ...)` (a label and a formatted value) or `AddSkillInfoText(LineCount,
format, ...)` (a formatted label line with an empty value), reading the stat
tables at `pSkill->Point + i - 1` (`i` 1 is the next level). The `skill-info`
test (`tests/SkillInfoTests.cpp`) hashes every skill's text at points 0-10 in
both layouts; any change to a tooltip's wording or values must update its
expected hash deliberately (`--skill-info-dump <file>` writes the full text).

---

## `SearchUseSkill()` — Populating the Active Skill Set

Defined at `src/game/skills/sinSkill.cpp:1388`. Called on character load and on job change.

Maps `JOB_CODE` to `UseSkillBox` through `FindClassSkillSet()` (`CLASS_SKILL_SET`: job code,
skill group and the button folder under `Image\SinImage\Skill`). The same table loads the skill
buttons (`LoadUseSkillImage`) and rejects another class's skills in `sinCheckSkillUseOk`.

Scans `sSkill[SIN_MAX_SKILL]` and copies matching entries into `sinSkill.UseSkill[]` based on the character's current group. Index 0 is always the normal attack. Indices 1–16 hold the class skills available to this character's class and tier.

Override: sets `sinSkill.UseSkill[j].Skill_Info.SkillNum = j-1` (`sinSkill.cpp:1440`), overriding the template's `SkillNum` with the slot index.

---

## Per-Frame Update Timeline

Each game frame:
1. **`sinSubMain()`** (`sinbaram/sinSubMain.cpp:140`) calls:
   - `cSkill.CheckSkillMastery()` — checks mastery thresholds.
   - `CheckContinueSkill()` (Tempskron.cpp) — **increments `CheckTime`, expires buffs**.
2. **`cSKILL::Main()`** (`sinSkill.cpp:865`) calls:
   - `CheckContinueIcon()` — loads missing buff icons.
   - Buff sort + icon alpha/blink updates.
   - Virtual Life, Booster, Stamina, SkillDelay timer decrements.
   - `sinCheckContinueSkill()` — NO-OP stub.
   - Every 700 ticks: `CheckSkillPoints()` — learned skill point forms.
   - `CheckingNowSkillState()`, `sinCheckChageJob()`.
3. Separately per frame: `cSKILL::CheckUseSkillState()` updates `UseSkillFlag` for all skills.

---

## Skill Network Packet Formats

Two client→server skill control packets use `smTRANS_COMMAND` (`src/network/protocol/smPacket.h:983`):

### `SendProcessSKillToServer()` — activate buff skill (`src/network/dispatch/netplay.cpp:10401`)

Sends opcode `smTRANSCODE_PROCESS_SKILL2 = 0x50320A30`. Encrypted with the same `dm_EncodePacket` used for attack packets.

| Field | Value |
|-------|-------|
| `code` | `0x50320A30` (`smTRANSCODE_PROCESS_SKILL2`) |
| `size` | `sizeof(smTRANS_COMMAND)` = 24 bytes |
| `WParam` | `dwSkillCode \| (point << 8)` — `SKILL_PLAY_xxx` byte in low 8 bits; skill level (1-indexed) in bits 8-11 |
| `LParam` | Overwritten with `dm_GetCommandChkSum(...)` before send |
| `SParam` | `Param1` (skill-specific: e.g., target serial for `ENCHANT_WEAPON`) |
| `EParam` | `Param2` (skill-specific: e.g., element param for `ENCHANT_WEAPON`) |

The server decrypts the packet, re-computes `dm_GetCommandChkSum` and compares to the stored `LParam`; mismatch logs blacklist code 8500 (`src/server/OnSever.cpp:25263–25288`).

### `SendCancelSkillToServer()` — cancel/deactivate buff skill (`src/network/dispatch/netplay.cpp:10363`)

Sends opcode `smTRANSCODE_CANCEL_SKILL = 0x50320A10`. **Not** encrypted.

| Field | Value |
|-------|-------|
| `code` | `0x50320A10` (`smTRANSCODE_CANCEL_SKILL`) |
| `size` | `sizeof(smTRANS_COMMAND)` = 24 bytes |
| `WParam` | `dwSkillCode` (`SKILL_PLAY_xxx` value) |
| `LParam` | `lParam` (caller-supplied; typically 0) |
| `SParam` | `sParam` (caller-supplied; typically 0) |
| `EParam` | `eParam` (caller-supplied; typically 0) |

---

## Server-Side Skill Validation (`rsRecvProcessSkill`, `src/server/OnSever.cpp:31254`)

On receiving `smTRANSCODE_PROCESS_SKILL2`, the server calls `rsRecvProcessSkill(lpPlayInfo, lpTransCommand)`:

1. **Decode** `dwSkillCode = WParam & 0xFF` (extracts `SKILL_PLAY_xxx` byte). `point = (WParam >> 8) & 0xF - 1` (0-indexed level). The server therefore receives the `SKILL_PLAY_xxx` value (same low byte for both client dispatch and server), not the full `CODE` field. Job context (`smCharInfo.JOB_CODE`) disambiguates skills sharing the same `SKILL_PLAY` byte (e.g., `SKILL_PLAY_BLADE_OF_BLAZE` = `SKILL_PLAY_VANISH` = `0x1A` — only one will match a `case` gated on `JOB_CODE == JOBCODE_PIKEMAN`).

2. **Level gate** via `rsCheckSkillLevel(lpPlayInfo, dwSkillCode)` (`src/server/Svr_Damge.cpp:2909`):
   - 1st-tier skills (`SKILL_PLAY_xxx & 0xF` in 1–4): character level ≥ 9 required.
   - 2nd-tier skills (5–8): level ≥ 19.
   - 3rd-tier skills (9–12): level ≥ 39.
   - 4th-tier skills (0 or ≥ 13): level ≥ 59.
   - The Martial Artist bytes (0xD1–0xDE) and the tier-5 bytes take their tier from `ClassSkillTier` instead, with the same thresholds and level ≥ 79 for tier 5; the range Force Orb (`AddRangeForceOrbPower`) uses that table too.
   - Violation: logs blacklist code 8850 and increments `lpPlayInfo->WarningCount` (up to 5 warnings); the buff is still registered, except Nerves of Steel, which is refused (`src/server/OnSever.cpp:31274–31285`).

3. **Buff state registration** via a `switch (dwSkillCode)` spanning `src/server/OnSever.cpp:31289–31807`. Each case is gated on `JOB_CODE` matching the expected class. Key patterns:
   - `SKILL_PLAY_ENCHANT_WEAPON`: sets `dwSkill_EnchantWeapon_Time` and `dwSkill_EnchantWeapon_Param` on the **target** player (from `SParam`).
   - `SKILL_PLAY_AUTOMATION`, `SKILL_PLAY_MAXIMIZE`, `SKILL_PLAY_PHYSICAL_ABSORB`, `SKILL_PLAY_EXTREME_SHIELD`: set time + param on `lpPlayInfo`.
   - `SKILL_PLAY_HOLY_BODY`, `SKILL_PLAY_BERSERKER`, `SKILL_PLAY_VIRTUAL_LIFE`, etc.: same pattern.
   - Duration = `SkillName_Time[point] * 1000` milliseconds added to `dwPlayServTime`.
   - Damage/effect parameter = value from the skill's per-level stat array at index `point`.

The server does NOT validate MP/SP cost or re-check mastery — it trusts the client's `FuncPointer()` deduction and assumes the client ran `sinCheckSkillUseOk()` first.

### Learned level

A cast's level comes from the client but never exceeds what the player learned. `rsLearnedSkillCode` lowers the level
nibble of a skill code to `rsLearnedSkillPoint`: the learned level (`rsPLAYINFO::bSkillPoint`, loaded from the save
and raised by the skill master's payment) of the player's class skill that plays that byte, found through
`SkillPlays[]` and the class group. A play byte two skills of the class share takes the higher (Triple Impact's second
strike plays Impact); the slot is the skill's place in its class's skill window (`FindClassSkillSlot`, the slot the save
uses), which is not always its code's number (Poison Attribute, `SKILL_4`, is the Mechanician's slot 3). An unlearned
skill gets level 0, which every receiver refuses. Play bytes of no skill of the player's class (pets, items) and
Mourning of Pray, which party members repeat with the caster's level, keep the client's. The limit applies where the
packets arrive: the single and area attack data after their checksum (`rsRecvAttackData`, `rsRecvRangeAttackData`), the
process-skill command (`rsRecvProcessSkill`) and the caster's party skill before it is forwarded
(`rsRecvSkillPartyUser`).

---

## Client vs. Server Differences

| Concern | Client | Server |
|---------|--------|--------|
| Validation | `sinCheckSkillUseOk()` — immediate UI feedback | Level gate via `rsCheckSkillLevel()`; job mismatch causes `switch` to fall through silently |
| Damage calculation | Client predicts/animates based on `AttackSkil` | Server computes authoritative damage, sends result packet |
| MP/SP deduction | Client deducts immediately for responsiveness | Server does NOT re-check or re-deduct MP/SP for buff skills |
| `ContinueSkill[]` | Tracks buff UI timers; expires via `CheckContinueSkill()` in Tempskron.cpp | Server tracks authoritative buff state in `lpPlayInfo->dwSkill_*_Time` fields |
| Anti-cheat | `CheckPlaySkill()` point check; `CheckSkillPoints()` point forms | `smTRANSCODE_WARNING_SKILL` / `SendSetHackUser(5)` triggers server-side review; `rsCheckSkillLevel` logs blacklist 8850 on tier-level mismatch |
| Skill CODE vs SKILL_PLAY | `CODE` is identity; `SKILL_PLAY_xxx` is animation/dispatch ID | Server receives `SKILL_PLAY_xxx` byte in `WParam & 0xFF`; disambiguates by `JOB_CODE` |

---

## Non-Obvious Conventions and Gotchas

1. **`SKILL_PLAY_BLADE_OF_BLAZE` and `SKILL_PLAY_VANISH` share `0x1A`** (`SkillCodes.h`). The comment explicitly says "SKILL_PLAY_BLADE_OF_BLAZE와 같은 코드" (same code as BLADE_OF_BLAZE). This is intentional — they share the animation dispatch byte. **Confirmed** (`src/server/OnSever.cpp:31264`, `src/network/dispatch/netplay.cpp:10409`): `SendProcessSKillToServer()` puts `SKILL_PLAY_xxx` in `WParam & 0xFF`; the server reads `dwSkillCode = WParam & 0xFF`. So the server receives `0x1A` for both and disambiguates using `JOB_CODE == JOBCODE_PIKEMAN` gating in `rsRecvProcessSkill()` — only the Pikeman case will match VANISH's buff registration block, while BLADE_OF_BLAZE is handled through the `rsSetSkillAttack()` path in damage packets which also extracts only the low byte but gates on job code.

2. **`SKILL_PLAY_PIKEWIND = 0x12`**, skipping `0x10` and `0x11`. Do not assume sequential numbering within a class range.

3. **Two `CheckContinueSkill` functions with different signatures**: `void CheckContinueSkill()` (Tempskron.cpp — the real handler) vs `int sinCheckContinueSkill()` (Morayion.cpp — a no-op stub that always returns TRUE). Both exist; only the Tempskron version actually does work. The cSKILL::Main() call to `sinCheckContinueSkill()` is harmless but misleading.

4. **4th-tier skills are FULLY implemented**. The stat arrays (`SKILL_METAL_GOLEM.Life`, `SKILL_RECALL_WOLVERIN.Defense`, etc.) exist in `SkillTable.h`. Whether all 4th-tier skills are accessible in this build depends on job change quest availability, not on missing code.

5. **`CheckPlaySkill()` loops to `cnt<13` not `cnt<SIN_MAX_USE_SKILL`** (`SkillSub.cpp:3850`). Only the first 12 skill slots are summed for point validation. 4th-tier skills in slots 13–16 are not counted in the point tamper check.

6. **70-tick-per-second rate is not perfectly consistent** with real time under high load — all timers use this unit but the game engine does not compensate for frame rate drops.

7. **`FuncPointer` runs before animation** — resource deduction and buff registration happen in `FuncPointer()` (Phase 3), then `OpenPlaySkill`/`PlaySkillAttack` start the animation (Phase 4). A failed animation does not refund already-deducted resources.

8. **`sSkill[SIN_MAX_SKILL]` vs `sinSkill.UseSkill[]`**: The full 256-slot array holds templates for all skills in the game. `sinSkill.UseSkill[17]` is the filtered subset for the current character. Confusing these causes class-mismatch bugs.

9. **`sSKILL.Skill_Info` is an embedded copy**, not a pointer. Changes to `sSkill_Info[]` at runtime do not affect already-initialized `sSKILL` instances in `sinSkill.UseSkill[]`.

10. **`UseStamina[1] = 0` means flat cost** — the formula `UseStamina[0] + UseStamina[1]*(Point-1)` collapses to `UseStamina[0]` when `UseStamina[1] == 0`. This is common for non-scaling skills.

11. **Stamina check absent from `sinCheckSkillUseOk`**: The stamina check block in `sinCheckSkillUseOk()` is entirely commented out (`Morayion.cpp:87-113`). Stamina gating relies entirely on `UseSkillFlag` (which IS checked at the end of `sinCheckSkillUseOk` via `lpSkill->UseSkillFlag`). `UseSkillFlag` is computed by `CheckUseSkillState()` which does include stamina.

12. **COMPULSION removed from toggle exclusion table**: `{SKILL_COMPULSION, 0}` is commented out in `sinNotToggleSkill_CODE` (Morayion.cpp:37) with date comment `10.08.10`. COMPULSION can now be activated even if ENERGY_SHIELD is already active (but they cancel each other via `sinContinueSkillSet()`).

13. **`sinSkill_Info.h` is an initializer, not a declaration** — it contains actual struct literal data and is `#include`-ed inside an array initializer in `sinSkill.cpp`. Editing it directly modifies skill properties at compile time.

14. **`SwitchSkill()` vs `sinNotToggleSkill_CODE`**: Two separate exclusion mechanisms. `sinNotToggleSkill_CODE` blocks activation if a conflicting buff is active. `SwitchSkill()` cancels conflicting buffs after the new buff is registered. These do NOT have identical membership — check both tables when adding new buff skills.

---

## Cross-References

- [gameplay/combat-damage.md](./combat-damage.md) — `dm_SendTransDamage()`, `dm_SelectRange()`, `dm_SendRangeDamage()` implementations; how `AttackSkil` value flows into damage formula; server-side damage resolution.
- [engine/effects-sinbaram.md](../engine/effects-sinbaram.md) — `BeginSkill()` implementation; visual/sound effect binding per `SKILL_PLAY_xxx` code; particle system and motion blur pipeline (`smRender.Color_R/G/B`).
