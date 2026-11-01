# Animation State Machine & Combat Timing

## Purpose

This document describes how character motion drives gameplay in PTClassic.  It covers:

- The `CHRMOTION_STATE_*` enumeration and every state transition.
- Per-motion **frame events** (`smMOTIONINFO.EventFrame[4]`) and how they trigger damage application, sound, footstep and particle effects.
- Attack-speed → frame-rate formula (`GetAttackSpeedMainFrame`, `GetAttackSpeedFrame`).
- The `frame` counter, `FrameStep`, and how the client animation stays synchronised with server-authoritative combat.
- Anti-cheat guards inside `PlayAttack`.

This document does **not** duplicate the `smMOTIONINFO` binary layout (see
[`docs/data/inx-and-model-index-format.md`](../data/inx-and-model-index-format.md)) or the
damage formula (see [`docs/gameplay/combat-damage.md`](combat-damage.md)) or skill specifics
(see [`docs/gameplay/skills.md`](skills.md)).  Read those first; this doc links back to them
wherever the two systems touch.

---

## Key Files

| File | Role | Authority |
|------|------|-----------|
| `src/game/actors/character.h` | `CHRMOTION_STATE_*` constants (lines 894–930); `smCHAR` class fields | shared |
| `src/game/actors/character.cpp` | `smCHAR::Main()`, `ChangeMotion()`, `SetMotionFromCode()`, `EventAttack()`, `PlayAttack()`, `BeginAttack_Monster()`, `BeginSkill_Monster()`, `EventSkill_Monster()` | client (ActionPattern 0) + server (ActionPattern 5,10–12) |
| `smType.h` (removed; now `src/core/GameUnits.h`) | `smMOTIONINFO` struct (lines 408–433); `smMODELINFO` (lines 440–480) | shared |
| `src/game/world/playsub.cpp` | `GetAttackSpeedMainFrame()`, `GetAttackSpeedFrame()` (lines 6701–6732) | shared |
| `src/network/protocol/smPacket.h` | `smPLAYBUFF`, `smPLAYDATA`, `TRANS_ATTACKDATA`, `smTRANS_PLAYDATA` | network |
| `src/server/Svr_Damge.cpp` | Server-side motion state changes on hit (`SetMotionFromCode(CHRMOTION_STATE_DAMAGE/DEAD)`) | server |
| `src/server/OnSever.cpp` | Server game loop calling `MonsterMain()` per tick | server |
| `src/app/config/fileread.cpp` | `.ini` / `.inx` parser filling `smMOTIONINFO` | shared load |

---

## Core Data Structures

### `smCHAR` — per-character motion state

Fields that drive the animation state machine (all in `src/game/actors/character.h`):

| Field | Type | Notes |
|-------|------|-------|
| `action` | `int` | Index into `smMotionInfo->MotionInfo[]` for the current animation clip. Set by `ChangeMotion()`. |
| `frame` | `DWORD` | Running frame counter in units of `<raw-frame> * 160`. Incremented by `FrameStep` each game tick. See [Frame Counter](#frame-counter) below. |
| `FrameStep` | `int` | Amount added to `frame` each tick. Default `80` (= 1 raw frame / tick at 70 Hz). Attack and movement states override this. |
| `FrameCnt` | `int` | Used internally; counts rendered frames. |
| `MotionInfo` | `smMOTIONINFO *` | Pointer to the active `smMOTIONINFO` entry inside `smMotionInfo->MotionInfo[]`. Changed by `SetMotionFromCode()` / `ChangeMotion()`. |
| `smMotionInfo` | `smMODELINFO *` | Model descriptor for the body mesh (the primary `.inx` data). |
| `smMotionInfo2` | `smMODELINFO *` | Secondary model (equipped sub-model / alternate appearance). |
| `MotionSelectFrame` | `int` | `0` = use `smMotionInfo`, `1` = use `smMotionInfo2`. Set inside `SetMotionFromCode()`. |
| `AttackSpeed` | `int` | Fixed-point speed modifier applied when `MotionInfo->State` is `ATTACK` or `SKILL`. Initialised to `fONE` (256) at spawn (`character.cpp:1195`). Recalculated at the end of each motion clip (`character.cpp:4930`). |
| `MoveSpeed` | `int` | Similar multiplier for walk/run states. Base value ~250. |
| `MotionLoop` | `int` | If > 0 the current attack/skill motion loops; decremented when the clip ends. |
| `MotionLoopSpeed` | `int` | `FrameStep` override used when `MotionLoop > 0`. |
| `MotionEvent` | `int` | Counts how many event frames have fired in the current attack/skill clip. Reset to 0 at clip end (`character.cpp:4958`). Guards against double-firing. |
| `dwEventFrameExt[4]` | `DWORD[4]` | Runtime-extended event frame list (filled by skill code at skill start). Checked alongside `MotionInfo->EventFrame[]` in `EventAttack()`. Cleared by `ChangeMotion()` (`character.cpp:2249–2252`). |
| `dwNextMotionCode` | `DWORD` | Queued next-state transition (e.g. eat-potion mid-attack). Applied when the current clip ends. |
| `ActionPattern` | `int` | Role selector: `0` = player-client, `5` = monster-server, `10` = NPC-server, `11` = NPC-server variant, `12` = advanced NPC. **Critical**: determines which `switch` branch in `smCHAR::Main()` executes. |
| `OldMotionState` | `DWORD` | Previous `MotionInfo->State` value; read at motion-change to detect clip transitions (`character.cpp:6577–6586`). |
| `PlaySlowCount` | `int` | Ticks remaining under slow/stun debuff. Scales `FrameStep`. |
| `PlaySlowSpeed` | `int` | Speed fraction for slow state (`0–255`, where 128 = 50%). |
| `PlayStunCount` | `int` | Stun ticks; decremented each tick (`character.cpp:4411`). |

### `smMOTIONINFO` — per-clip descriptor

Defined in `smType.h` (removed; now `src/core/GameUnits.h`). Each runtime entry is **172 bytes**, matching
the extended INX motion layout. The original byte-index disk record is 120
bytes and is widened by `ModelIndex::Read`. The key fields for gameplay timing:

| Field | Type | Meaning |
|-------|------|---------|
| `State` | `DWORD` | One of the `CHRMOTION_STATE_*` values; identifies what kind of clip this is. `0` = unused. |
| `StartFrame` | `DWORD` | First raw frame of the animation (obfuscated on disk, decoded at load). `frame` is initialised to `StartFrame * 160` when this clip starts. |
| `EndFrame` | `DWORD` | Last raw frame (exclusive). The engine detects clip-end as `frame >= EndFrame * 160`. For `DEAD` clips `EndFrame -= 8` at parse time (`fileread.cpp:424`). |
| `EventFrame[4]` | `DWORD[4]` | **Up to four event trigger offsets** expressed as `(raw-frame-within-clip) * 160`.  Zero = unused. Checked in `EventAttack()` and in footstep / eat code. |
| `Repeat` | `DWORD` | `1` = loop; `0` = play once then transition to STAND. |
| `ItemCodeCount` / `ItemCodeList[52]` | `int` / `WORD[52]` | Runtime item-index filter. Supplied player references are bound when loading (see INX reference); 65535 is unarmed and 65534 is an unavailable item. |
| `dwJobCodeBit` | `DWORD` | Class filter bitmask. |
| `SkillCodeList[8]` | `BYTE[8]` | Skill codes that select this motion when `State == CHRMOTION_STATE_SKILL`. |
| `MapPosition` | `int` | `0` = unrestricted, `1` = village, `2` = non-village field (including dungeons), `3` = both. Checked against current `StageField` state. |
| `KeyCode` | `CHAR` | Single ASCII key for debug/tool use (e.g. distinguishes multi-variant boss attacks by letter). |

---

## `CHRMOTION_STATE_*` Constants

Defined in `src/game/actors/character.h:894–930`:

| Constant | Value | Meaning | Looping? |
|----------|-------|---------|---------|
| `CHRMOTION_STATE_STAND` | `0x40` | Idle/standing | Yes (`Repeat=TRUE`) |
| `CHRMOTION_STATE_WALK` | `0x50` | Walking | Yes |
| `CHRMOTION_STATE_RUN` | `0x60` | Running/sprinting | Yes |
| `CHRMOTION_STATE_FALLDOWN` | `0x80` | Airborne fall | No |
| `CHRMOTION_STATE_ATTACK` | `0x100` | Normal attack swing | No |
| `CHRMOTION_STATE_DAMAGE` | `0x110` | Hit / damage received | No |
| `CHRMOTION_STATE_DEAD` | `0x120` | Death animation | No (`EndFrame -= 8`) |
| `CHRMOTION_STATE_SOMETIME` | `0x130` | Idle variation | No |
| `CHRMOTION_STATE_EAT` | `0x140` | Consume item (potion/warp) | No |
| `CHRMOTION_STATE_SKILL` | `0x150` | Skill cast / channelling | No |
| `CHRMOTION_STATE_FALLSTAND` | `0x170` | Short landing | No |
| `CHRMOTION_STATE_FALLDAMAGE` | `0x180` | Heavy landing (> 200 units fall) | No |
| `CHRMOTION_STATE_RESTART` | `0x200` | Respawn | No |
| `CHRMOTION_STATE_WARP` | `0x210` | Warp-out | No |
| `CHRMOTION_STATE_YAHOO` | `0x220` | Victory cheer | No |
| `CHRMOTION_STATE_HAMMER` | `0x300` | Sound discriminator (no body motion) | — |
| `CHRMOTION_STATE_TALK_AR`…`TALK_SPECIAL` | `0x400–0x490` | Facial phoneme/expression | NPC only |

**Numeric boundary rule** (appears throughout the codebase): `State < 0x100` means movement state
(STAND/WALK/RUN/FALL); `State >= 0x100` means action state (ATTACK/DAMAGE/DEAD/SKILL/EAT…).
This boundary is used in many guards, e.g.:

```cpp
// character.cpp:5056
if ( MotionInfo->State && MotionInfo->State<0x100 && moveStep ) { ... }

// Server/Svr_Damge.cpp:639
if ( lpChar->MotionInfo->State<0x100 ) {
    lpChar->SetMotionFromCode(CHRMOTION_STATE_ATTACK);
```

---

## Frame Counter

### Units

`frame` is measured in units of `raw_frame * 160`.  The factor `160` appears throughout because
the engine internally stores sub-frame precision (`fONE = 256` for world positions, but motion
uses a separate `160` scale).

- `StartFrame * 160` = frame value when the clip begins.
- `EndFrame * 160` = frame value at clip end (exclusive).
- `EventFrame[i]` = **offset from start** in the same `* 160` units, i.e. the engine evaluates:
  ```
  compFrame = frame - (MotionInfo->StartFrame * 160);
  fired = (EventFrame[i] > (compFrame - FrameStep)) && (EventFrame[i] <= compFrame);
  ```
  (`character.cpp:2997–3009`)

### Default tick rate

The server runs at **70 ticks/second** (`PLAYCOUNT_PER_SECOND = 70`,
`character.h:12`; confirmed in `docs/networking/server-architecture.md`).

At default `FrameStep = 80`, each tick advances `frame` by 80 units.  Since `EndFrame -
StartFrame` is in raw frames and each raw frame occupies 160 units:

```
clip_duration_ticks = (EndFrame - StartFrame) * 160 / FrameStep
                    = (EndFrame - StartFrame) * 160 / 80
                    = (EndFrame - StartFrame) * 2
```

A 20-raw-frame clip lasts **40 game ticks = ~0.57 seconds** at default speed.

---

## Attack-Speed → Frame-Rate Formula

### `GetAttackSpeedMainFrame` (`src/game/world/playsub.cpp:6701–6710`)

```cpp
int GetAttackSpeedMainFrame( int AttackSpeed )
{
    int cnt = AttackSpeed - 6;
    if ( cnt < 0 ) cnt = 0;
    if ( cnt > 6 ) cnt = 6;
    return fONE + 32 * cnt;   // fONE = 256
}
```

`AttackSpeed` is the `smCHAR_INFO.Attack_Speed` stat value (integer, lower = slower).
The function clamps the useful range to `[6, 12]`, mapping to a return value in `[256, 448]`.

| `Attack_Speed` | `cnt` | Return value | Meaning |
|----------------|-------|-------------|---------|
| ≤ 6 | 0 | 256 (= fONE) | Slowest |
| 7 | 1 | 288 |  |
| 8 | 2 | 320 |  |
| 9 | 3 | 352 |  |
| 10 | 4 | 384 |  |
| 11 | 5 | 416 |  |
| ≥ 12 | 6 | 448 | Fastest |

### How it sets `FrameStep` during attack/skill

Inside `smCHAR::Main()` case 0 (player-client), `character.cpp:4374–4390`:

```cpp
if ( MotionInfo->State == CHRMOTION_STATE_ATTACK
  || MotionInfo->State == CHRMOTION_STATE_SKILL ) {
    if ( !MotionLoop ) {
        FrameStep = (80 * AttackSpeed) >> FLOATNS;   // FLOATNS = 8
        // Priestess wand penalty:
        if ( smCharInfo.JOB_CODE==8 && MotionInfo->ItemCodeCount > 0 &&
             MotionInfo->ItemCodeList[0] < MAX_ITEM &&
             sItem[MotionInfo->ItemCodeList[0]].CODE==(sinWM1|sin04) )
            FrameStep -= 16;
    }
    else
        FrameStep = MotionLoopSpeed;
    if ( PlaySlowCount )
        FrameStep = (FrameStep * UserSlowSpeed) >> 8;
}
```

`FLOATNS = 8`, so `(80 * AttackSpeed) >> 8 = 80 * AttackSpeed / 256`.

Substituting the output of `GetAttackSpeedMainFrame`:

```
FrameStep = (80 * (256 + 32*cnt)) >> 8
          = 80 + 10*cnt
```

| `Attack_Speed` | `cnt` | `FrameStep` | Ticks per raw frame |
|----------------|-------|------------|---------------------|
| ≤ 6 | 0 | 80 | 2.00 ticks |
| 7 | 1 | 90 | 1.78 ticks |
| 8 | 2 | 100 | 1.60 ticks |
| 9 | 3 | 110 | 1.45 ticks |
| 10 | 4 | 120 | 1.33 ticks |
| 11 | 5 | 130 | 1.23 ticks |
| ≥ 12 | 6 | 140 | 1.14 ticks |

The two-handed weapon penalty (`-16` for Priestess wand) reduces `FrameStep` by 16 regardless
of `AttackSpeed`.

`GetAttackSpeedFrame(AttackSpeed, AddSpeed)` (`playsub.cpp:6713–6722`) adds `AddSpeed * 32` to
the main result (capped to `AddSpeed < 6 && > 0`) then divides by 256.  This variant is not
used in the hot path of `Main()` but can be called externally.

### `AttackSpeed` recalculation

At the end of each motion clip (`character.cpp:4929–4949`):

```cpp
AttackSpeed = GetAttackSpeedMainFrame( smCharInfo.Attack_Speed );
if ( dwActionItemTwoHand )
    AttackSpeed += 16;                          // two-hand bonus
// Swift Axe skill bonus:
for(cnt=0;cnt<10;cnt++) {
    if ( ContinueSkill[cnt].CODE==SKILL_SWIFT_AXE ) {
        x = ContinueSkill[cnt].Point-1;
        if ( x>=0 && x<10 )
            AttackSpeed += (AttackSpeed * SKILL_SWIFT_AXE.Speed[x]) / 100;
    }
}
```

So `AttackSpeed` (as stored in `smCHAR`) is already the `GetAttackSpeedMainFrame()` output plus
modifiers, **not** the raw stat.  When `FrameStep = (80 * AttackSpeed) >> 8` executes, `AttackSpeed` has already been computed by `GetAttackSpeedMainFrame`.

### Movement FrameStep

For WALK/RUN states (`character.cpp:4281–4294`):

```cpp
if (MoveSpeed > 350)
    FrameStep = (80 * 350) / 300;   // capped at 93
else
    FrameStep = (80 * MoveSpeed) / 300;
// Standing:
FrameStep = 80;
```

`MoveSpeed` defaults to 250; at default speed `FrameStep = (80 * 250)/300 ≈ 66` for walk/run.

### Damage/EAT FrameStep

Fixed at `92` (comment says 15% faster than default 80) for HIT and EAT states
(`character.cpp:4392–4396`), also subject to `PlaySlowCount` scaling.

### Footstep / misc states FrameStep

Other states (FALLDOWN, FALLSTAND, FALLDAMAGE, RESTART, WARP, YAHOO, DEAD, SOMETIME) all use the
default `FrameStep = 80` since none of the `if`-branches cover them in `Main()`.

### Server-side monster FrameStep

For `ActionPattern == 5` (monster server loop, `character.cpp:5025–5026`):

```cpp
moveStep = SERVER_CHAR_SKIP;           // = 4   (world units per tick)
frameStep = SERVER_CHAR_FRAME_STEP;    // = 320 (raw frame units per tick)
```

`SERVER_CHAR_FRAME_STEP = 320` means monsters advance 2 raw frames per tick
(`320 / 160 = 2`).  Combined with the server running at 70 Hz, a 20-frame monster
clip finishes in 10 ticks (~143 ms).

Under slow debuff:
```cpp
frameStep = (SERVER_CHAR_FRAME_STEP * PlaySlowSpeed) >> 8;  // or >>1 if PlaySlowSpeed==0
```

For NPC patterns 10/11 (`character.cpp:6124`) and pattern 12 (`character.cpp:6198`),
`frame += SERVER_CHAR_FRAME_STEP` is used directly, same as monsters.

---

## Motion State Machine

### State Transitions (client — ActionPattern 0)

```
             (player presses move key)
STAND ──────────────────────────────────► WALK ──► RUN
  │  ◄──────────────────────────────────────────────┘
  │        (MoveFlag cleared, clip ends)
  │
  ├──── (attack key / server attack packet) ──────────────────────► ATTACK
  │                                                                    │
  │                                                                    │ (clip ends, no dwNextMotionCode)
  │                                                                    ▼
  │◄────────────────────────────────────────────────────────────── STAND
  │
  ├──── (skill key → BeginSkill()) ──────────────────────────────► SKILL
  │                                                                    │
  │                                                                    │ (clip ends → EndSkill())
  │                                                                    ▼
  │◄──────────────────────────────────────────────────────────────── STAND
  │
  ├──── (potion / warp-stone use) ────────────────────────────────► EAT
  │           (dwNextMotionCode queued while in ATTACK/SKILL)           │
  │                                                                    │ (clip ends)
  │                                                                    ▼
  │◄──────────────────────────────────────────────────────────────── STAND
  │
  ├──── (receive damage, HP > 0) ─────────────────────────────────► DAMAGE
  │                                                                    │
  │                                                                    │ (clip ends)
  │                                                                    ▼
  │◄──────────────────────────────────────────────────────────────── STAND
  │
  ├──── (HP ≤ 0) ─────────────────────────────────────────────────► DEAD
  │                                                                    │
  │                                                                    │ (FrameCounter ≥ 70*10 ticks
  │                                                                    │  OR resurrection item)
  │                                                                    ▼
  │◄──────────────────────────────────────────────────────────────── RESTART
  │                                                                    │
  │                                                                    ▼
  └──────────────────────────────────────────────────────────────── STAND
```

Additional minor transitions:

- `STAND` → `FALLDOWN` when `(pY - floorY) > 32 * fONE` (`character.cpp:2015–2017`).
- `FALLDOWN` → `FALLDAMAGE` if `FallHeight > 200 * fONE`, else → `FALLSTAND` (`character.cpp:2025–2029`).
- `STAND` → `SOMETIME` (idle variation), triggered randomly by NPC AI or manually.
- `STAND` / `WALK` → `WARP` on map transition.
- `DEAD` → freeze at `EndFrame * 160 - 80` until respawn (`character.cpp:4742`).

### `ChangeMotion(int Motion, int DpMode)` — `character.cpp:2218–2261`

The low-level function that commits a motion change:

```cpp
MotionInfo = &smMotionInfo->MotionInfo[Motion];   // or smMotionInfo2 if DpMode
frame      = MotionInfo->StartFrame * 160;         // reset frame counter
action     = Motion;
FrameCounter = 0;
AttackSkil  = 0;
HideWeapon  = 0;
MotionLoop  = 0;
dwEventFrameExt[0..3] = 0;
FrameInfo.StartFrame = frame;
FrameInfo.EndFrame   = MotionInfo->EndFrame * 160;
```

**Client-only** (ActionPattern 0).  The server does not call `ChangeMotion()` directly; it goes
through `SetMotionFromCode()`.

### `SetMotionFromCode(DWORD MotionCode)` — `character.cpp:2302–2467`

The higher-level lookup that finds the best matching `smMOTIONINFO` entry given the current
context (weapon, job class, village vs field, skill code) and calls `ChangeMotion()`.

Selection in `src/game/actors/ActorAnimation.cpp`:

1. Filter by state, map mask and job mask. Skill-state requests with `AttackSkil`
   also require `MotionSupportsSkill`. Collect at most 32 candidates.
2. If no such candidates exist on the primary model, search the secondary model
   when enabled and available, using the same eligibility checks.
3. Resolve the equipped weapon's animation identity. An item whose `DorpItem`
   names another registered item may use that model's CODE only when family,
   handedness (`Class`) and `WeaponClass` agree. This covers temporary weapon
   variants without choosing a different attack subtype. An identity outside
   the verified regular INX ranges uses the highest bound CODE below it with the
   same family, `Class`, `WeaponClass` and `SetModelPosi`; if none exists it stays
   unchanged. New tiers therefore inherit the preceding compatible tier's
   clips rather than manufacturing an exact INX reference or mixing older
   special attack subtypes. Equipped/network identity, model and stats are not
   changed. Village presentation uses unarmed instead.
4. Accept unrestricted (`ItemCodeCount == 0`) candidates or exact matches between
   the resolved CODE and `sItem[ItemCodeList[n]].CODE`, after checking index bounds.
   For unarmed, only 65535 is the sentinel; 16-bit index 255 is an ordinary index.
5. If there are no matches for an equipped item, try registered references with
   the same family, handedness and `WeaponClass`. This supports weapons with no
   explicit entry in that actor's authored attack set.
6. An equipped normal attack with no compatible candidate fails. It must not
   fall back to unarmed or to the first unrelated attack. Other motion states
   retain the unarmed/first-eligible-candidate fallback after state/job/skill
   filtering; unrestricted NPC animations remain supported.
7. Multiple matches use `rand() % FindCnt2` to select among the final candidates.

The function returns the pre-weapon-filter candidate count on success and
`FALSE` on failure. `ChangeMotion` sets the selected action/frame; callers must
not treat the return value as the selected motion index. Weapon binding and its
failure behavior are specified in the [INX reference](../data/inx-and-model-index-format.md#player-weapon-reference-binding).

---

## Frame Events and What They Trigger

`smMOTIONINFO.EventFrame[4]` holds up to four offsets (from `StartFrame`, in `*160` units).
The same offset encoding is used for **all** event semantics: hit, sound, footstep, and item use.
The meaning of each slot is determined entirely by the state the character is in when
`EventAttack()` or the footstep block in `Main()` evaluates the frame.

### Attack/Skill Hit Events — `smCHAR::EventAttack()` (`character.cpp:2979–`)

Called once per tick from `Main()` (`character.cpp:4479`).

```cpp
// Simplified logic
compFrame = frame - (MotionInfo->StartFrame * 160);
NearFrame = compFrame - FrameStep;

bool fired = false;
// Check MotionInfo->EventFrame[0..3]
for i in 0..3:
    if EventFrame[i] != 0 &&
       EventFrame[i] > NearFrame &&
       EventFrame[i] <= compFrame:
        fired = true

// Check dwEventFrameExt[0..3] (runtime additions, e.g. multi-hit skills)
for i in 0..3:
    if dwEventFrameExt[i] != 0 &&
       dwEventFrameExt[i] > (frame - FrameStep) &&
       dwEventFrameExt[i] <= frame:
        fired = true

// Failsafe: if no event frame has fired yet but EventFrame[0] is already past
if MotionEvent == 0 && EventFrame[0] <= compFrame:
    fired = true

if fired:
    MotionEvent++
    // For skill attacks (AttackSkil > 0): call EventSkill()
    // For normal attacks:     call CharPlaySound/WeaponPlaySound, then PlayAttack()
```

Key points:

- **`MotionEvent`** counts fires within a single clip.  The failsafe (`MotionEvent == 0 &&
  EventFrame[0] <= compFrame`) ensures at least one fire even if the frame was skipped
  (e.g. lag spike).
- **`dwEventFrameExt[4]`** provides extra hit windows injected by skill code (e.g. multi-hit
  skills that fire beyond the 4 built-in slots).  These are checked against the raw `frame`
  counter, not against `compFrame`, because they can span across clip boundaries.
- If `AttackSkil > 0`, `EventSkill()` is called instead of `PlayAttack()`.  `EventSkill()`
  dispatches to `EventSkill_Monster()` if the character is a monster
  (`character.cpp:12990`).
- Both `EventFrame[0]` **and** `EventFrame[1]` (and `[2]`, `[3]`) are checked; this allows a
  single attack animation to hit twice (e.g. a slash that connects on the forward and return
  stroke).

### Walk/Run Footstep Events (`character.cpp:4505–4547`)

When `MoveFlag == TRUE`, after incrementing `frame`, the code checks `MotionInfo->EventFrame[0]`
and `EventFrame[1]` to trigger `PlayFootStep(this)` and optional water/ice effects:

```cpp
if (MotionInfo->EventFrame[0]) {
    compFrame = frame - (MotionInfo->StartFrame * 160);
    if (EventFrame[0] > (compFrame - FrameStep) && EventFrame[0] <= compFrame) {
        PlayFootStep(this);
        // water splash / ice footprint
    }
}
// Identical check for EventFrame[1]
```

So for **walking/running motions** `EventFrame[0]` = left-foot-down offset,
`EventFrame[1]` = right-foot-down offset.

### EAT/Potion Consume Events (`character.cpp:4559–4630`)

For `CHRMOTION_STATE_EAT`, only `EventFrame[0]` is checked.  When it fires:
- Potion visual effect (`EFFECT_POTION1/2/3`) is started.
- `PotionLog` determines which potion sound and HP/MP/Stamina restoration occurs.
- EtherCore warp stones (`UseEtherCoreCode`) are processed here.

### NPC/Monster Sound Events (`character.cpp:6661–6677`)

For non-player characters in walk/run states:
```cpp
if (smCharInfo.State != smCHAR_STATE_USER &&
    (MotionInfo->State == CHRMOTION_STATE_WALK || MotionInfo->State == CHRMOTION_STATE_RUN)) {
    // EventFrame[0] fires CharPlaySound(this) — footstep or ambient sound
    // EventFrame[1] fires CharPlaySound(this) — second step
}
```

The sound system (`CharPlaySound`, `WeaponPlaySound`, `CharPlaySound`) reads `smCharInfo.dwCharSoundCode` to pick the appropriate `.wav` bank.  This is outside scope here; see `src/presentation/audio/effectsnd.cpp`.

---

## Client-Server Synchronisation

### Server Authority

All damage decisions, HP changes, state changes to DEAD/DAMAGE, and EXP awards are
**server-authoritative** and happen in `src/server/Svr_Damge.cpp` and `src/server/OnSever.cpp`.
The client **predicts** attack timing by running `EventAttack()` locally and calling
`PlayAttack()`, which sends `TRANS_ATTACKDATA` to the server.  The server validates the packet
and applies damage; it does **not** wait for an animation event.

### `smPLAYBUFF` — ring-buffer position/motion log

Defined in `src/network/protocol/smPacket.h:1741–1748`:

```cpp
struct smPLAYBUFF {
    int    x, y, z;           // world position
    DWORD  frame;             // current frame counter (with MotionSelectFrame in bits 24+)
    short  angle[4];          // angle[0..2] = XYZ, angle[3] = action index
    short  wStickItems[4];    // equipped items [body, left, right, skill]
    DWORD  dwTargetSerial;    // target object serial
};
```

`smCHAR::SavePlayBuff()` (`character.cpp:2487–2511`) writes one entry per tick into a 256-entry
ring buffer (`PlayBuff[PLAYBUFF_SIZE]`).  `SavePlayBuff2()` is the version for NPCs/monsters
(no local target resolution).

The frame field encodes two things:
```cpp
PlayBuff[cnt].frame = (MotionSelectFrame << CHAR_FRAME_SELSHIFT) | frame;
// CHAR_FRAME_SELSHIFT = 24, CHAR_FRAME_MASK = 0x00FFFFFF
```

### `smTRANS_PLAYDATA` — transmission packet

`smCHAR::MakeTransPlayData()` packages a run of `smPLAYBUFF` entries into
`smTRANS_PLAYDATA` + trailing `smTRANS_PLAYBUFF` array for network transmission.  The server
reconstructs the client's frame timeline from this.

### `smPLAYDATA` — compact one-shot snapshot

For **distant** characters the server sends `smPLAYDATA` (`smPacket.h:1753–1765`):

```cpp
struct smPLAYDATA {
    DWORD dwObjectSerial;
    int   x, y, z;
    short angle[4];      // angle[3] = MotionInfo->State (not action index!)
    DWORD frame;
    DWORD dwAutoCharCode;
};
```

Note `angle[3]` carries `MotionInfo->State` on the server send path (`OnSever.cpp:9907`), not
the `action` index.  The client receiving this sets the character's motion from the state code.

### Client receiving remote player data — `smCHAR::RecvPlayData2()` (`character.cpp:~5400–6700`)

For `ActionPattern == 3` (remote player in the same area), the client replays the received
`smPLAYBUFF` ring:

1. Interpolates position between buffered snapshots.
2. When a motion-change is detected (`OldMotionState != MotionInfo->State`), calls
   `BeginSkill()` or `BeginAttack_Monster()` to trigger visual effects.
3. Calls `EventAttack()` to fire hit/sound events at the correct frame offset.
4. Calls `PlayAttack()` to apply local damage (HP bar display on remote characters).

### Server-side `SetMotionFromCode` calls triggered by hit/death

`src/server/Svr_Damge.cpp` directly calls `SetMotionFromCode` on the victim:

```cpp
// On hit (HP > 0):
if (lpChar->smCharInfo.Life[0] && lpChar->MotionInfo->State != CHRMOTION_STATE_DAMAGE &&
    lpChar->MotionInfo->State != CHRMOTION_STATE_EAT) {
    lpChar->SetMotionFromCode(CHRMOTION_STATE_DAMAGE);   // Svr_Damge.cpp:444–446
}
// On kill (HP ≤ 0):
lpChar->SetMotionFromCode(CHRMOTION_STATE_DEAD);         // Svr_Damge.cpp:696
```

These server-side state changes propagate back to the client through the `smPLAYBUFF` snapshot
encoded in the next frame's `SendPlayDataSock`.

---

## `PlayAttack()` — Client-Side Damage Dispatch + Anti-Cheat

`smCHAR::PlayAttack(int EventFlag)` (`character.cpp:8652–`) is the **client** function that
fires when `EventAttack()` decides a hit event has occurred.  It:

1. Decodes `AttackTrans` (XOR-obfuscated `TRANS_ATTACKDATA`).
2. Verifies `lpTransAttackData->dwDamageChkSum` using `dm_GetDamgeChkSum_S2V()` (anti-cheat
   checksum, `character.cpp:8679`).  Failure sends `SendSetHackUser3(8580, ...)`.
3. Checks `RestartPlayCount` (blocks attacks during respawn invincibility).
4. Computes distance checks between attacker and victim (`len`, `cnt`):
   - Players vs players: `len` and `cnt` are forced to `0` (PvP always in range,
     `character.cpp:8692`).
   - Ranged monsters: `len < (460*460)` threshold treated as `0` (in-range).
   - Normal range: must be within `330*330` squared distance.
5. If a projectile monster (`AttackState == 0x80`) and distance > 140 units, defers damage by
   setting `dwAttackPlayTime = dwPlayTime + 1100` ms (`character.cpp:8750–8754`).  `Main()`
   checks `dwAttackPlayTime` each tick and calls `PlayAttack(TRUE)` when the timer expires
   (`character.cpp:6825–6828`).
6. Applies block/evade rolls (Archer evasion mastery, shield block rating).
7. Calls local damage display (`StartEffect` hit sparks, HP bar update).
8. Calls `SendTransAttack()` to inform the **server** of the hit so it can authorise and
   broadcast damage.

Anti-cheat fields:
- `AttackTrans.code` is XOR-protected; `ResetAttackTrans()` reinitialises it after each attack.
- `dwDamageChkSum` is a function of the power/position data; mismatch triggers a hack report.
- `Ptect_IncAttackCount(-1)` / `Ptect_IncAttackCount(0)` implement an attack-rate counter (not
  shown here; see `cracker.cpp`).

---

## Monster AI — Attack Timing

### Server monster tick (`ActionPattern 5`, `character.cpp:5012–6108`)

Each tick per monster:
1. Compute `moveStep = SERVER_CHAR_SKIP (4)` and `frameStep = SERVER_CHAR_FRAME_STEP (320)`.
2. If in a movement state, call `MoveAngle(moveStep)` (once for WALK, twice for RUN).
3. Advance `frame += frameStep`.
4. If `frame >= EndFrame * 160`: clip complete → apply next-state logic (see
   `character.cpp:5144–5210`).
5. `EventAttack()` is **not** called from the monster path.  Monster damage is applied by the
   server's `OnSever.cpp` AI loop (`rsMonsterMain`) using separate range and cooldown checks; the
   monster's animation frame is advisory for clients only.

### `BeginAttack_Monster()` (`character.cpp:11870–11914`)

Called **client-side** when a remote monster changes into `CHRMOTION_STATE_ATTACK` (detected in
`RecvPlayData2()` at `character.cpp:6599`).  Only triggers visual particle effects
(sword trails, magic bolts).  No damage is applied here.

### `BeginSkill_Monster()` / `EventSkill_Monster()` (`character.cpp:11917–`, `12051–`)

Called client-side at the transition into / during `CHRMOTION_STATE_SKILL`.  Emits the
per-monster skill particle effects.  Actual damage is server-authoritative.

---

## Edge Cases and Gotchas

### 1. `MotionEvent` failsafe can double-fire

If a frame event at offset 0 is used (`EventFrame[0] = 0`) on an attack motion, the failsafe
`(MotionEvent == 0 && EventFrame[0] <= compFrame)` will fire on the very first tick.  Combined
with the normal window check, this can cause a double fire.  **Never set `EventFrame[0] = 0` on
an ATTACK/SKILL motion** unless the intent is immediate trigger.

### 2. `dwEventFrameExt` vs `EventFrame` scope

`EventFrame` offsets are **relative to StartFrame** (`compFrame = frame - StartFrame*160`).
`dwEventFrameExt` offsets are **absolute frame values** (compared against the raw `frame`).
Mixing them will cause events to fire at the wrong time if a motion has a large `StartFrame`.

### 3. Priestess wand FrameStep penalty is applied before `PlaySlowCount`

The `FrameStep -= 16` for the Priestess wand occurs before the slow-debuff scale
(`(FrameStep * UserSlowSpeed) >> 8`), so slow + wand stacks multiplicatively to be even slower.

### 4. EAT/DAMAGE FrameStep is fixed at 92, ignoring AttackSpeed

`FrameStep = 92` is hardcoded for DAMAGE and EAT states.  Attack speed items have no effect on
how fast the hit-stagger or potion-drink animation plays.

### 5. Server monster framerate is 4× the player default

`SERVER_CHAR_FRAME_STEP = 320` vs client default `FrameStep = 80`.  On the client, received
monster position data replays the `smPLAYBUFF` buffer rather than advancing at this rate.  The
server's fast frame-step is only used for the server's internal game-logic timing (e.g. detecting
when a monster's attack clip completes).

### 6. `SetMotionFromCode` random selection with multiple matching entries

If multiple motions share the same `State` and pass all filters (weapon/job/map), one is chosen
randomly with `rand() % FindCnt`.  This is the mechanism for attack variation animations.
However, all matching entries must agree on `EventFrame` timings if consistent damage timing
is required.  If two ATTACK entries for the same weapon differ in `EventFrame[0]`, the hit
timing will be non-deterministic.

### 7. Two-hand weapon bonus inverts the Priestess wand penalty

`dwActionItemTwoHand != 0` adds `+16` to `AttackSpeed` in the per-clip recalculation
(`character.cpp:4932`), which increases `FrameStep` and speeds up the attack.  The Priestess
wand deducts `16` from `FrameStep` directly (a post-multiply subtraction).  These operate at
different stages of the calculation and their combined effect is not simply additive.

### 8. `dwAttackPlayTime` defers projectile hit registration

For ranged monsters, the client defers `PlayAttack` by approximately 1100 ms
(`character.cpp:8751`) to simulate missile flight time.  During this window the `AttackTrans`
struct is still held (XOR-protected).  If the player warps or dies during flight, the deferred
attack fires against the new position/state.

### 9. Dead characters stay frozen at `EndFrame * 160 - 80`

`CHRMOTION_STATE_DEAD` clips are parsed with `EndFrame -= 8` (in raw frame units), so after
decode `EndFrame * 160` is 8 * 160 = 1280 units shorter than the raw animation.  At clip end the
frame is clamped to `EndFrame * 160 - 80` (`character.cpp:4742`), leaving the corpse on the
second-to-last frame permanently until resurrection.

---

## Summary of Per-State FrameStep

| State | `FrameStep` formula | Notes |
|-------|---------------------|-------|
| STAND | `80` (constant) | |
| WALK | `(80 * MoveSpeed) / 300`, cap at 93 | |
| RUN | Same as WALK | |
| ATTACK / SKILL | `(80 * AttackSpeed) >> 8` | `AttackSpeed` from `GetAttackSpeedMainFrame()` + bonuses |
| DAMAGE / EAT | `92` (constant) | Slow-debuff still scales this |
| FALLDOWN etc. | `80` | |
| Server monster | `SERVER_CHAR_FRAME_STEP = 320` | Fixed, 4× player default |

---

## Cross-Links

- **`smMOTIONINFO` binary layout and `.ini` parser**: [`docs/data/inx-and-model-index-format.md`](../data/inx-and-model-index-format.md)
- **Damage formulas and HP reduction**: [`docs/gameplay/combat-damage.md`](combat-damage.md)
- **Skill cast flow, `EventSkill()`, `BeginSkill()`**: [`docs/gameplay/skills.md`](skills.md)
- **`smCHAR` class, ActionPattern, stat fields**: [`docs/gameplay/character-system.md`](character-system.md)
- **Server tick rate and network packet encoding**: [`docs/networking/server-architecture.md`](../networking/server-architecture.md)
- **Monster AI state machine (patrol/chase/attack decision)**: [`docs/gameplay/monsters-ai.md`](monsters-ai.md)
