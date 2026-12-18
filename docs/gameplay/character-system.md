# Character System — the core `smCHAR` class

## Purpose

`smCHAR` is the central in-world entity in Priston Tale Classic. **One single class
represents every animated actor in the game**: the local player ("me"), other
remote players, server-spawned monsters, NPCs, summoned pets, and event objects
(castle doors, Babel, etc.). The same `src/game/actors/character.cpp` (~15,894 lines) and
`src/game/actors/character.h` are compiled into **both** the client (`game.exe`) and the
dedicated server (`ServerRelease.exe`/`DebugServer.exe`), with the server build
selected by the preprocessor macro `_W_SERVER`, defined in the MSVC project file
`runmap3d.vcxproj` as a `PreprocessorDefinitions` entry (confirmed at lines
matching `_W_SERVER` in `runmap3d.vcxproj`). The role an `smCHAR` instance plays
is determined at runtime by three fields — `ActionPattern`, `smCharInfo.State`,
and `smCharInfo.Brood` — **not** by subclassing.

`smCHAR` owns: world position & orientation, the animation/motion state machine,
the link to its 3D model patterns and equipped tools (weapons/shields), the
embedded stat block (`smCHAR_INFO`), an optional monster/NPC behaviour block
(`smCHAR_MONSTER_INFO`), a ring buffer of motion snapshots used for network
replication (`PlayBuff`), buff/debuff timers, and the attack-data packet
(`AttackTrans`). The per-tick "think" function is `smCHAR::Main()`; rendering is
`smCHAR::Draw()`.

> Cross-links: [players-classes-stats.md](players-classes-stats.md) (the stat
> formulas behind `smCHAR_INFO`), [monsters-ai.md](monsters-ai.md) (server-side
> monster behaviour driven through `ActionPattern==5`), and
> [combat-damage.md](combat-damage.md) (the `PlayAttack` / `SendTransAttack` /
> `AttackTrans` damage pipeline).

---

## Key files

| Path | Role |
|------|------|
| `src/game/actors/character.h` | Declaration of `smCHAR`, `scITEM` (dropped item), `smCHARTOOL` (equipped weapon/shield), `smDPAT`/`smPATTERN` (model-pattern cache), motion-state constants (`CHRMOTION_STATE_*`), skill-play codes (`SKILL_PLAY_*`), `SIceFootInfo`, distance constants. |
| `src/game/actors/character.cpp` | All `smCHAR::` and `scITEM::` method bodies (15,894 lines). Contains `Init`, `Main` (the think loop, line 4040–~6918), `Draw`, the network (de)serialization (`MakeTransPlayData`/`RecvPlayData2`), and combat/skill entry points. |
| `src/game/actors/playmodel.h` | **Not** a class header — a set of large `char*` tables mapping job + face/hair index to model file names: `szModel_<Job>FaceName[FACE_MODEL_MAX][HEAREPOTION_MAX]` (one table per class), plus body-armor tables `szArmorNumFile[MAX_JOBNUM][ARMOR_FILE_MAX]` and `szArmorNumFile_Comic[...]`. `FACE_MODEL_MAX = 7` and **the face-index semantics are documented in the comment at `playmodel.h:1`**: `[0]` = default/base face, `[1]/[2]/[3]` = first/second/third extra faces, `[4]/[5]` = the two "token" (cash-shop) versions, `[6]` = the 2010 World-Cup soccer-ball event face. Second dimension is the hair/"hair-potion" index (`HEAREPOTION_MAX = 13`). |
| `src/network/protocol/smPacket.h` | Defines the embedded data blocks: `smCHAR_INFO` (stat block, line 644), `smCHAR_MONSTER_INFO` (monster/NPC block, line 547), `smPLAYBUFF` (motion snapshot, line 1741), the server-side player session `rsPLAYINFO` (line 1094), `smCHAR_STATE_*` / `smCHAR_MONSTER_*` constants (lines 500–514), attack packet structs `TRANS_ATTACKDATA` (line 790) and `TRANS_ATTACKDATA2` (line 806), skill-attack variants `TRANS_SKIL_ATTACKDATA` (line 833) and `TRANS_SKIL_ATTACKDATA2` (line 849), and the play-data packet structs `smPLAYDATA`/`2`/`3` (lines 1753–1788) and `smTRANS_PLAYDATA` (line 1803). |
| `src/app/playmain.cpp` | Client-side owner of the global character tables: `chrOtherPlayer[OTHER_PLAYER_MAX]` (`playmain.cpp:183`; `OTHER_PLAYER_MAX = 1024`, `playmain.h:1`), `lpCurPlayer` (the local player pointer, declared `playmain.cpp:164`, actually assigned from `InitRotPlayer()` in `Winmain.cpp:3037`; `InitRotPlayer()` is defined in `playsub.cpp:5528`). Calls `lpCurPlayer->Main()` (`playmain.cpp:2200`) and `chrOtherPlayer[cnt].Main()` (`playmain.cpp:2710`). |
| `src/game/actors/ActorSlots.h` | `smCHAR::Flag` is an `ActorFlag`: every assignment (Init, Close, network creation, an actor copied in) keeps the `ActorSlots` bitmap of the array that holds it. An `ActorSlots` follows one array for its lifetime (up to four at once): the client's `OtherActorSlots` follows `chrOtherPlayer` (`playmain.cpp`), and the server's `rsMonsterSlots` and `rsPlayerSlots` follow `chrAutoPlayer` and `rsPlayInfo` (`Server_AllocMemory`); a player is marked by `rsPLAYINFO::lpsmSock`, a `SlotPointer` whose every pointer assignment keeps the bitmap. A raw write over a slot (`ZeroMemory`) bypasses it and can leave a free slot marked, so every loop keeps its own test of the slot. The client's tick, draw, shadow, HUD, minimap, interpolation and lookup loops visit `OtherActorSlots.Next` slots (free-slot searches `NextFree`) instead of all 1024: a cold scan with 200 actors takes 4.1 microseconds instead of 9.3. `FindAutoPlayer`/`FindChrPlayer` take a serial's slot from a cache checked against the slot's Flag and serial (0.004 microseconds instead of 0.36). `PlayBuff` and `srTransBuff` are `ActorBuffer`s in their own allocations, copied with the actor, so `smCHAR` is 9.5 KB instead of 22.8. |
| `src/server/OnSever.cpp` | Server-side owner: spawns monsters with `ActionPattern=5` (`OnSever.cpp:3960,7161,7291,8536`), NPCs with `ActionPattern=12` (`OnSever.cpp:6516`), auto/summoned chars with `ActionPattern=5` (`OnSever.cpp:7669`). Owns the `chrAutoPlayer` heap array — declared `smCHAR *chrAutoPlayer;` (`OnSever.cpp:808`), allocated `new smCHAR[AUTOPLAYER_MAX]` (`OnSever.cpp:1374`) and zeroed (`OnSever.cpp:1385`). `AUTOPLAYER_MAX = 2048` (defined at `onserver.h:4`, re-defined at `OnSever.cpp:685`). |
| `src/server/onserver.h` | Server constants including `AUTOPLAYER_MAX = 2048` (line 4), extern declaration for `chrAutoPlayer` (line 236). |
| `src/app/config/fileread.cpp` | Parses `.inf` monster files and other game-data into `smCHAR_MONSTER_INFO` (ground truth for monster fields — see [monsters-ai.md](monsters-ai.md)). |
| `src/presentation/audio/effectsnd.h` | Defines `snCHAR_SOUND_*` monster species codes (e.g. `snCHAR_SOUND_ARMA = 0x10C0`) used in `BeginAttack_Monster`/`BeginSkill_Monster` to switch monster-specific behaviour. ~100+ codes defined ranging from `0x0001` (player classes) to `0x5120` (castle soldiers). |
| `smType.h` (removed; now `src/core/GameUnits.h`) | Defines fixed-point constants: `fONE = 256`, `FLOATNS = 8`, `ANGCLIP = ANGLE_MASK`, `SizeMAPCELL = 64` (one map cell/tile = 64 world units). |
| `src/game/world/field.h` | Defines `FIELD_STATE_*` constants used in `OnStageFieldState` (see table below). |
| `src/app/config/NetType.h` | Build-mode flags (e.g. `_WINMODE_DEBUG`, `_NEW_ITEM_FORMCODE_`). **`_W_SERVER` is NOT defined here** — it is injected as a compiler-level preprocessor definition in the `.vcxproj` project file. |
| `src/network/dispatch/netplay.cpp` | Assigns `ActionPattern = 99` to newly-received remote player chars (`netplay.cpp:1771,1960,5745`). |
| `src/game/world/playsub.cpp` | Contains `InitRotPlayer()` (line 5528), which allocates and initialises `lpCurPlayer`. Also sets `ActionPattern=101` for party-window preview char (`playsub.cpp:5038`). |
| `src/app/WinMain.cpp` | Calls `lpCurPlayer = InitRotPlayer()` at `Winmain.cpp:3037` — the actual site where the local player object is first assigned. |

---

## How one class represents players, monsters, and NPCs

There is no inheritance. The runtime role is a 3-way classification.

### 1. `ActionPattern` — selects the *think* behaviour in `Main()`

`Main()` is one giant `switch( ActionPattern )` (`src/game/actors/character.cpp:4075`). The
value is assigned when the entity is created:

| `ActionPattern` | Meaning | Assigned at |
|-----------------|---------|-------------|
| `0` | **The local player ("me")** — driven by local input, gravity, potions, skills, collision, and produces outgoing network data. This is the largest case (`character.cpp:4076`–~5008). | default after `Init()`; this is `lpCurPlayer` on the client, initialised in `Winmain.cpp:3037`. |
| `1` | Monster — *client-side placeholder* (body is literally just `break`, `character.cpp:5009`). |
| `5` | **Server-side monster** — interpolates motion, advances frames by `SERVER_CHAR_FRAME_STEP` (=320), moves by `SERVER_CHAR_SKIP` (=4) per tick, runs the monster state machine (`character.cpp:5012`). Set by the server when a monster spawns (`Server/OnSever.cpp:3960,7161,7291,8536`) and for auto/summoned chars (`OnSever.cpp:7669`). |
| `10` | "Animal"/wandering creature — wanders, picks random idle/walk motions (`character.cpp:6111`). Falls through to case 11. |
| `11` | NPC (wandering variant), shares the `case 10:` body (`character.cpp:6112`). |
| `12` | **NPC** — stationary, plays talk/idle motions, supports facial-talk patterns. **Appears twice** in the switch: `character.cpp:6188` (NPCs with extended motion tables, checks `smMotionInfo->NpcMotionRate[CHRMOTION_EXT]`) and `character.cpp:6362` (plain NPCs). Set on the client when a server char becomes an NPC (`character.cpp:5421`) and on the server (`OnSever.cpp:6516`). |
| `99` | **Other remote player** — replays motion received over the network (`character.cpp:6447`); set in `netplay.cpp:1771,1960,5745`. |
| `101` | "Extra"/preview character — trade preview, party-window preview (`character.cpp:6918`; used for `chrEachPlayer` at `playmain.cpp:4363` and `chrPartyPlayer` at `playsub.cpp:5038`). |

> Note the duplicate `case 12:` at `character.cpp:6188` and `6362`. The first
> handles NPCs whose model has an extended motion table
> (`smMotionInfo->NpcMotionRate[CHRMOTION_EXT]`); the second handles plain NPCs.
> Both must be read before editing NPC behaviour.

### 2. `smCharInfo.State` — relationship/targetability (defined `smPacket.h:500`)

| Constant | Value | Meaning |
|----------|-------|---------|
| `smCHAR_STATE_NPC` | `0` | Non-combatant NPC (not attackable in normal mode). |
| `smCHAR_STATE_ENEMY` | `1` | Hostile — a monster, attackable by players. |
| `smCHAR_STATE_USER` | `0x80` | A player character. |

`PkMode_CharState` (a parallel field, `character.h:690`) temporarily overrides
`State` for **PK / Bless-Castle** combat so that one player may damage another:
many checks read `smCharInfo.State==smCHAR_STATE_USER || PkMode_CharState==smCHAR_STATE_USER`
(e.g. `character.cpp:8691`, `9079`). It is swapped in/out during packet receive
(`character.cpp:10055`–`10069`).

### 3. `smCharInfo.Brood` — monster taxonomy (defined `smPacket.h:504`)

`Brood` further classifies an ENEMY. Defined values at `smPacket.h:504–514`:

| Constant | Value | Meaning |
|----------|-------|---------|
| `smCHAR_MONSTER_NATURAL` | `0x80` | Nature-aligned monster. |
| `smCHAR_MONSTER_GOOD` | `0x81` | Good-aligned monster. |
| `smCHAR_MONSTER_EVIL` | `0x82` | Evil-aligned monster. |
| `smCHAR_MONSTER_NORMAL` | `0x00` | Default/unclassified monster. |
| `smCHAR_MONSTER_UNDEAD` | `0x90` | Undead. |
| `smCHAR_MONSTER_MUTANT` | `0x91` | Mutant. |
| `smCHAR_MONSTER_DEMON` | `0x92` | Demon. |
| `smCHAR_MONSTER_MECHANIC` | `0x93` | Mechanical. |
| `smCHAR_MONSTER_USER` | `0xA0` | **Player-owned summon/crystal** — excluded from AoE/auto-target. |

`smCHAR_MONSTER_USER` (0xA0) marks a "monster" that is actually a player-owned
summon or crystal — these are excluded from many AoE/auto-target loops (e.g.
`Damage.cpp:483`, `netplay.cpp:1250`, `HoBaram/HoEffect.cpp:13555`). When fixing
targeting/AoE bugs, **always check the `Brood != smCHAR_MONSTER_USER` guard.**

### `FIELD_STATE_*` constants (`src/game/world/field.h:29`–47)

`OnStageFieldState` holds one of these values, driving movement speed, walk-vs-run
animation, dust particles, and castle-zone boundary clamping:

| Constant | Value |
|----------|-------|
| `FIELD_STATE_VILLAGE` | `0x100` |
| `FIELD_STATE_FOREST` | `0x200` |
| `FIELD_STATE_DESERT` | `0x300` |
| `FIELD_STATE_RUIN` | `0x400` |
| `FIELD_STATE_DUNGEON` | `0x500` |
| `FIELD_STATE_IRON` | `0x600` |
| `FIELD_STATE_ROOM` | `0x800` |
| `FIELD_STATE_ICE` | `0x900` |
| `FIELD_STATE_CASTLE` | `0xA00` |
| `FIELD_STATE_ACTION` | `0xB00` |
| `FIELD_STATE_ALL` | `0x1000` |

### Which fields are valid for which role

- A **monster** spawned from a definition has `smCharInfo.MonsterDefinition` naming its
  `smCHAR_MONSTER_INFO` (parsed from `.inf` by `fileread.cpp`); every spawned monster and NPC also holds its
  own copy in `smCHAR::smMonsterInfo`.
- A **player** uses `smCharInfo` stats directly and (server-side) is owned by an
  `rsPLAYINFO` session object via `lpMasterPlayInfo` / `lpLinkPlayInfo`.
- `dwCharSoundCode` (a `snCHAR_SOUND_*` enum from `effectsnd.h`) identifies the
  *specific* monster species and is switched on heavily in the monster AI and
  attack code (`BeginAttack_Monster`, `character.cpp:11870`).

---

## The `smCHAR` class — field reference

Fields below are grouped by concern. Types are as declared in `src/game/actors/character.h`.
Korean comments in the source are translated. Line numbers refer to `src/game/actors/character.h`
unless otherwise noted.

### Identity / membership
| Field | Type | Meaning |
|-------|------|---------|
| `Head` | `DWORD` (private) | Leading guard word (overflow/validity sentinel, `character.h:358`). Both `smCHAR` and `scITEM` start with this. It is declared before the `public:` keyword, so it is genuinely private. |
| `dwObjectSerial` | `DWORD` | Globally-unique object id (`character.h:367`). Primary key used to match network packets to the right `smCHAR`. |
| `ServerCode` | `int` | Server-assigned slot/handle for this character (`character.h:515`). |
| `lpStage` | `smSTAGE3D*` | The 3D stage/area this entity belongs to (`character.h:366`). |
| `AutoPlayer` | `int` | If `TRUE`, this entity is driven by the server (auto-player), `character.h:368`. |
| `OnStageField` / `OnStageFieldState` | `int` | Which floor-field the entity stands on and that field's attribute flags (`FIELD_STATE_*` from `field.h`). Drives walk-vs-run motion, speed, and footstep dust. Initialized to `-1` (for `OnStageField`) in `Init()` (`character.cpp:1216`). |

### 3D model / animation patterns
| Field | Type | Meaning |
|-------|------|---------|
| `Pattern`, `Pattern2`, `AnimPattern` | `smPAT3D*` | Body pattern, head pattern, current animation pattern (`character.h:370`). |
| `TalkPattern`, `lpTalkModelParent`, `lpTalkMotionInfo` | `smPAT3D*` / `smMODELINFO*` / `smMOTIONINFO*` | Facial-expression (talk) animation, used by NPCs (`AutoChangeTalkMotion`). |
| `lpDinaPattern`, `lpDinaPattern2` | `smDPAT*` | Reference-counted shared model patterns (body, head). `Main()` self-destructs if `lpDinaPattern->UseCount<=0` (`character.cpp:4068`). |
| `lpDinaLeftPattern`, `lpDinaRightPattern` | `smDPAT*` | Left/right-hand attached patterns (`character.h:382`). |
| `HvLeftHand`, `HvRightHand` | `smCHARTOOL` | Equipped weapon/shield in each hand (model object, item code, size, color blink, effect, `character.h:385`). |
| `HvLeftHand_Matrix`, `HvRightHand_Matrix` | `smMATRIX` | Computed hand-bone matrices for tool placement (`character.h:388`). |
| `BackObjBip[3]`, `AttackObjBip`, `ShieldObjBip` | `smOBJ3D*` | Back-slot objects (wings etc.), attack-bip, shield-bip (`character.h:395`). |
| `smMotionInfo`, `smMotionInfo2` | `smMODELINFO*` | Primary and secondary (e.g. when body+head come from separate models) motion tables. |
| `MotionInfo` | `smMOTIONINFO*` | **The currently-playing motion record** (start/end frame, `State`, repeat flag, key code). Read all over `Main()`. |

### Position / movement
| Field | Type | Meaning |
|-------|------|---------|
| `pX,pY,pZ` | `int` | World position in fixed-point (`fONE = 256` = 1 world unit; `SizeMAPCELL = 64` world units = 1 map cell). |
| `Posi`, `Angle` | `POINT3D` | Position and Euler orientation; `Angle.y` is the facing yaw. |
| `PHeight` | `int` | Ground/floor Y at the entity (gravity target). |
| `FallHeight` | `int` | Accumulated falling velocity. |
| `WaterHeight` | `int` | Water surface Y for wading (`character.h:431`). |
| `MoveMode` | `int` | 0 = walk, 1 = run. Forced to walk when weight-overloaded, stamina 0, no `Pattern2` (no head model), or shooting. |
| `MoveFlag` | `int` | `TRUE` while actively moving. |
| `MoveCnt` | `int` | Countdown for auto-move (e.g. monster wander) distance (`character.h:428`). |
| `tx,tz`, `TargetMoveCount` | `int` | Target tile and counter for move-to-target (`character.h:429`). |
| `ptNextTarget`, `PosiAround`, `DistAroundDbl` | `POINT3D`/`int` | Next waypoint, home/anchor position, and leash radius² for wandering creatures (`character.h:458`). |
| `MoveSpeed`, `FrameStep` | `int` | Per-tick movement step (default `250`) and animation frame step (default `80`). Both are recomputed in `Main()` from `smCharInfo.Move_Speed`, slow/speed buffs, and speed-event items. |
| `OverLapPosi`, `OverLapPosi2`, `lpCharOverLap` | `int`/`smCHAR*` | Collision-overlap flags and the character collided with (`character.h:419`). |
| `PosBeginMove`, `PosBeginCount` | `POINT3D`/`DWORD` | Starting position and tick of last move (for lag/anti-cheat checks). |

### Action / animation state
| Field | Type | Meaning |
|-------|------|---------|
| `action` | `int` | Index of the active motion within the motion table (`character.h:478`). |
| `frame` | `DWORD` | Current animation frame ×160 (fixed-point sub-frame). |
| `ActionPattern` | `int` | Role/think selector — see table above. |
| `AttackSpeed` | `int` | Attack-animation speed multiplier. Default `fONE = 256` (1.0). |
| `MotionLoop`, `MotionLoopSpeed`, `MotionEvent` | `int` | Repeat-count, repeat speed, and a per-motion "event fired" flag (`character.h:592`). |
| `dwNextMotionCode` | `DWORD` | Queued next motion-state code (set before a transition, `character.h:466`). |
| `OldMotionState` | `DWORD` | Previous motion `State` (used for transition detection, `character.h:552`). |
| `FrameCnt`, `FrameCounter`, `Counter` | `int` | General per-tick counters; `FrameCounter` incremented by 3 per tick, used to control network send cadence. |
| `MotionSelectFrame` | `int` | 0/1 — whether the chosen motion came from `smMotionInfo` or `smMotionInfo2`. |
| `dwEventFrameExt[4]` | `DWORD[4]` | Extended event-frame triggers (`character.h:487`). |
| `NearPlayCount`, `ReopenCount`, `AutoMoveStep` | `int` | NPC/AI proximity check counter, reopen-skill counter, auto-move step. |
| `wStickItems[4]` | `short[4]` | Currently-equipped visual item codes for body (0), left hand (1), right hand (2), and active skill (3). All initialised to `-1` in `Init()` (`character.cpp:1144-1147`). The SKIL slot (`[3]`) is written from `AttackSkil` at `character.cpp:4972` (inside the `ActionPattern==0` local-player block), then snapshotted into `PlayBuff` for network replay — see `smPLAYBUFF` below. |

### Combat / targeting
| Field | Type | Meaning |
|-------|------|---------|
| `chrAttackTarget`, `lpTargetChar` | `smCHAR*` | Current melee target (client). Cleared when `!ShootingFlag` (`character.cpp:4137`). |
| `lpTargetPlayInfo`, `lpMasterPlayInfo`, `lpLinkPlayInfo` | `rsPLAYINFO*` | Server-side target session, owning player session (for summons), and linked player. |
| `lpLinkChar` | `smCHAR*` | Linked character (e.g. a summon's link to its master, `character.h:568`). |
| `dwTarget`, `dwTargetLockTime`, `dwLinkObjectCode` | `DWORD` | Target object serial, target-lock expiry, linked object serial. |
| `AttackTrans` | `TRANS_ATTACKDATA` | **The attack packet** (code, position, power, damage checksum). Built by combat, validated in `PlayAttack`, XOR-obfuscated via `XorAttackTrans`/`GetAttackTrans_XorCode`. |
| `AttackToolRange`, `AttackSkillRange` | `int` | Melee weapon reach (`character.h:399`) and monster skill range. |
| `AttackCritcal`, `AttackCriticalCount`, `AttackExp`, `AttackSkil`, `AttackEffect`, `LastSkillParam` | `int` | Per-attack critical flag/count, exp granted, active skill code, special effect, last skill param. |
| `AttackAnger` | `int` | Anger/rage-point accumulation for skills that build up over hits (`character.h:400`). |
| `AttackIce` | `int` | Ice-attribute counter on attack (`character.h:401`). |
| `AttackUserFlag` | `int` | Flag indicating the attacker is a player (`character.h:563`). |
| `lpExpAttackPlayInfo`, `ExpAttackLife`, `dwExpAttackTime` | — | Last attacker (for exp distribution on death, `character.h:571`). |
| `lpAttackDamageList`, `lpAttackDamageList_BlessCastle` | `ATTACK_DAMAGE_LIST*` | Per-monster accumulated damage by each attacker, used for exp sharing; and a separate list for Bless-Castle. `ATTACK_DAMAGE_LIST_MAX = 100` (`character.h:353`). Allocated lazily, freed in `Close()` (`character.cpp:1399`). |
| `TryAttackCount`, `dwLastRecvAttackTime`, `dwAttackPlayTime` | — | Anti-cheat/rate counters for attacks. |
| `EventAttackCount`, `dwEventAttackParam` | `int`/`DWORD` | Event-attack counters (kill-count for siege items). |

### Shooting (projectiles)
`ShootingMode`, `ShootingFlag`, `ShootingKind`, `ShootingPosi`, `ShootingAngle`,
`ShootingCount` (`character.h:440`) drive ranged/projectile attacks; processed by
`ShootingMain()` (`character.cpp:2663`) and `CheckShootingTest*`. When
`ShootingFlag` is `TRUE`, `MoveMode` is forced to walk and `chrAttackTarget` is
not cleared.

### Network replication
| Field | Type | Meaning |
|-------|------|---------|
| `PlayBuff[PLAYBUFF_SIZE]` | `smPLAYBUFF[256]` | **Ring buffer of motion snapshots** (pos, frame, angle, sticky-item codes, target serial). `PLAYBUFF_MASK = 255`. The local player records into it via `SavePlayBuff()` / `SavePlayBuff2()`; it is serialized by `MakeTransPlayData` and replayed by remote copies. |
| `PlayBuffCnt`, `PlayBuffPosi_End` | `int` | Write counter and end position into `PlayBuff`. |
| `srTransBuff[TRANS_BUFF_SIZE]`, `srTransBuffSize` | `char[4096]`/`int` | Serialized outbound play data (`character.h:511`). |
| `TransSock` | `smWINSOCK*` | Socket this char's data is sent on. |
| `TransLevel`, `TransMinCnt`, `TransSendWait`, `TransDelayMax`, `TransLastSendCnt`, `TransLastSendTime` | `int` | Distance-based LOD throttling of network updates (see `DIST_TRANSLEVEL_*` constants and `SetDistSendCnt`/`TransDelayCheck`). `TransMinCnt` initialized to `8`, `TransDelayMax` to `PLAYCOUNT_PER_SECOND * 5 = 350`. |
| `dwLastTransTime`, `LastPlayDataType`, `dwLastRecvAttackTime` | `DWORD`/`int` | Timestamps for send/recv cadence and timeout. |

### Buffs / status effects
Most timers follow a `short[2]` layout: `[0]` = magnitude/percent, `[1]` = expiry
time or duration.

| Field | Meaning |
|-------|---------|
| `PlaySlowCount` / `PlaySlowSpeed` | Slow effect — count of active slow sources and speed reduction (0–255 scale, 128 = no slow). |
| `PlayStunCount` | Stun count (prevents action). |
| `PlayStopCount` | Freeze/hold count. |
| `PlayHolyMind[2]` | Holy-Mind buff (absorption% / expiry time). |
| `PlayHolyPower[2]` | Holy-Power buff (amplification% / expiry time). |
| `PlayPoison[2]` | Poison (damage-per-tick / end time). |
| `PlayHolyIncantation[2]` | Holy-Incantation skill buff (temp / expiry). |
| `PlayVanish` | Vanish-skill counter (invisibility). |
| `PlayCurseQuest` | Quest curse flag. |
| `PlayVague` | Vague-skill effect. |
| `PlayDistortion` | Distortion skill (max-speed override). |
| `PlayInvincible` | Invincibility counter. |
| `CheckFlagIce` | `BOOL` — ice-attribute on weapon active. |
| `DispPoison` / `DispLifeBar` | Display flags for poison icon and HP bar. |
| `dwForceOfNatureTime` / `dwHallOfValhallaTime` | Skill timestamps. |
| `dwForceOrbCode` / `dwForceOrbTime` | Force-Orb item tracking. |
| `dwLifeBoosterCode/Time`, `dwManaBoosterCode/Time`, `dwStaminaBoosterCode/Time` | Booster item tracking (HP/MP/Stamina). |
| `dwSiegeItem_ScrollCode/Time_{Eternal,Fatal,Avert}` | The three siege-scroll buffs. |
| `dwSkillDelayCode` / `dwSkillDelayTime` | Per-char skill cooldown (장별 patch). |

`dwDispAppSkill` / `dwDispAppSkillMask` flag which buff auras to render (the
`SKILL_APPMASK_*` bitmask, `character.h:331`). Key mask bits:
`SKILL_APPMASK_EXTREME_SHIELD = 0x0001`, `SKILL_APPMASK_PHYSICAL_ABSORB = 0x0002`,
`SKILL_APPMASK_AUTOMATION = 0x0004`, `SKILL_APPMASK_ANGER = 0x0008`,
`SKILL_APPMASK_SPARK_SHIELD = 0x0010`, `SKILL_APPMASK_GODLY_SHIELD = 0x0020`,
`SKILL_APPMASK_HOLY_BODY = 0x00010000`.

### Display-only (client-side fields)
`DisplayFlag`, `DisplayTools`, `DisplayAlpha`/`RendAlpha`/`RenderLatter`,
`RendSucess`, `RendRect2D`, `RendPoint` (2D projected screen point),
`FlagShow`, `EnableStateBar`, `szChatMessage[256]`/`dwChatMessageTimer`,
`szTradeMessage[128]`/`dwTradeMsgCode`, `m_IceFootInfo[ICE_FOOT_COUNT_MAX]`
(ice-trail footprints — `ICE_FOOT_COUNT_MAX = 20`), `sAddColorEffect[4]`.

### Misc subsystems
- **Clan**: `ClanInfoNum`, `dwClanInfoTime`, `dwClanManageBit`, `dwClanCode`,
  `Clan_CastleMasterFlag`.
- **Party**: `PartyFlag`, `PartyParam`.
- **Bless-Castle**: `sBlessCastle_Damage[2]` (damage dealt, kill count), file-scope
  globals `CastleBattleZone_LineZ`, `CastleBattleZone_DoorLineZ`,
  `CastleBattleZone_DoorLineX[2]`, `CastleBattleZone_BridgeZ`,
  `CastleSoulFountain_Area[4]`.
- **Pet/skill spawn**: `HoSkillPos`, `HoSkillCode`, `HoSkillMode`.
- **Extension hooks**: `lpExt1..lpExt4` (type `void*`) — used by the server to
  attach field structures. E.g. `lpExt1` points at the owning `STG_AREA` for
  spawned monsters; on cleanup the server casts it back to decrement
  `((STG_AREA*)chrAutoPlayer[cnt].lpExt1)->MonsterCount--`
  (`character.cpp:5437-5438`). All four are zeroed in `Init()`
  (`character.cpp:1197-1200`).
- **PK mode**: `PkMode_CharState` (`character.h:690`) — overrides `smCharInfo.State`
  for PK; `DontMoveFlag` (`character.h:691`) — set to freeze the entity;
  `UseObject_VirtualLife` (`character.h:694`), `sObject_VirtualLife[2]`,
  `sObject_DisplayLife[2]` — for breakable objects with separate HP display.

---

## Embedded structs

### `smCHAR_INFO` — the stat block (`src/network/protocol/smPacket.h:644`)

This is the **persisted, network-replicated** character record. It is embedded in
`smCHAR::smCharInfo` and also in `rsPLAYINFO::smCharInfo`. See
[players-classes-stats.md](players-classes-stats.md) for how these stats are
derived.

**Size**: `sizeof(smCHAR_INFO)` is 476 bytes with no pointer and no padding (asserted in
`src/serialization/LegacyRecordData.cpp`); the client, the server and the character record carry it verbatim.

Complete field list (struct begins at `smPacket.h:644`):

| Field | Type | Meaning |
|-------|------|---------|
| `szName[32]` | `char` | Display name. |
| `szModelName[64]` | `char` | Body model file name. |
| `szModelName2[60]` | `char` | Head model file name. (`[64]`→`[60]` to make room for `ModelNameCode2` without changing wire size.) |
| `ModelNameCode2` | `DWORD` | Head model code (cash-shop variant; added with the token patch). |
| `dwObjectSerial` | `DWORD` | Object serial (mirrors `smCHAR::dwObjectSerial`). |
| `ClassClan` | `int` | Owning clan index. |
| `State` | `int` | `smCHAR_STATE_*` (NPC/ENEMY/USER), line 654. |
| `SizeLevel` | `int` | Model scale tier 0(small)–3(large). |
| `dwCharSoundCode` | `DWORD` | Monster species id (`snCHAR_SOUND_*` from `effectsnd.h`). |
| `JOB_CODE` | `DWORD` | Class/job code. |
| `Level` | `int` | Character level. |
| `Strength`, `Spirit`, `Talent`, `Dexterity`, `Health` | `int` | The five primary attributes. |
| `Accuracy`, `Attack_Rating`, `Attack_Damage[2]` (min/max), `Attack_Speed`, `Shooting_Range`, `Critical_Hit` | `int` | Offensive derived stats. |
| `Defence`, `Chance_Block`, `Absorption` | `int` | Defensive derived stats. |
| `Move_Speed`, `Sight` | `int` | Movement speed (0–8 index), sight range. |
| `Weight[2]` | `short[2]` | `[0]`= current weight, `[1]`= max weight. |
| `Resistance[8]`, `Attack_Resistance[8]` | `short[8]` | Per-element resist / elemental attack bonus. |
| `Life[2]`, `Mana[2]`, `Stamina[2]` | `int[2]` | `[0]`= current, `[1]`= maximum for each resource pool. |
| `Life_Regen`, `Mana_Regen`, `Stamina_Regen` | `float` | Per-tick regeneration rates. |
| `Exp`, `Next_Exp` | `int` | Low 4 bytes of experience and next-level threshold. |
| `Money` | `int` | Gold carried. |
| `MonsterDefinition` | `int` | 1 + the server's monster definition index; 0 for players and NPC files. |
| `Brood` | `DWORD` | Monster taxonomy (`smCHAR_MONSTER_*`, line 711). |
| `StatePoint` | `int` | Unspent stat points. |
| `bUpdateInfo[4]` | `BYTE[4]` | Per-stat-group "dirty" counter for throttled sync (line 714). |
| `ArrowPosi[2]` | `short[2]` | Inventory arrow-slot position. |
| `Potion_Space` | `int` | Size of the potion memory space. |
| `LifeFunction`, `ManaFunction`, `StaminaFunction` | `int` | Resource function codes (line 718). |
| `DamageFunction[2]` | `short[2]` | `[0]`= damage function index, `[1]`= damage scale. |
| `RefomCode` | `DWORD` | Reform (re-class) state code. |
| `ChangeJob`, `JobBitMask` | `DWORD` | Job-change and job-bit mask. |
| `wPlayerKilling[2]` | `WORD[2]` | PK count and PK penalty points. |
| `wPlayClass[2]` | `WORD[2]` | Player rank / title class. |
| `Exp_High` | `int` | **High 4 bytes of experience** (forms a 64-bit value with `Exp`). Note: **not** adjacent to `Exp` — sits after `wPlayClass` (line 731). |
| `dwEventTime_T` | `DWORD` | Event-item expiry time (token-system time). |
| `sEventParam[2]` | `short[2]` | `[0]`= event code, `[1]`= event parameter. |
| `sPresentItem[2]` | `short[2]` | Present/gift item slots. |
| `GravityScroolCheck[2]` | `short[2]` | Gravity-scroll event state (장별 patch, line 738). |
| `dwTemp[11]` | `DWORD[11]` | Reserved padding — was `[12]`, shrunk to `[11]` to fit `GravityScroolCheck[2]` **without changing total struct size**. New fields can be carved from here (line 740). |
| `dwLoginServerIP` | `DWORD` | Login-server IP for handoff (line 742). |
| `dwLoginServerSafeKey` | `DWORD` | Login-server safe-key (line 743). |
| `wVersion[2]` | `WORD[2]` | Struct version tag (line 745). |

> **Wire-format gotcha**: `smCHAR_INFO` is sent over the wire **verbatim**: it
> is embedded directly in the `smTRNAS_PLAYERINFO` packet (`smPacket.h:1863`) and
> the receiver does a raw
> `memcpy( &smCharInfo, &pkt->smCharInfo, sizeof(smCHAR_INFO) )`
> (`SetTransPlayerInfo`, `character.cpp:9732`). Both sides therefore rely on
> agreeing on the exact byte layout.
>
> `wVersion[2]` is only an *informational* version tag inside the struct — it does
> **not** by itself prevent mis-parsing if a field is added/removed/resized.
> `dwTemp[11]` exists so new fields can be carved out of it **without** changing the
> total size. Any change that grows the struct or changes a field's type/size silently
> breaks compatibility with any peer built from a different revision. The
> `smCHAR_INFO_QUICK_SIZE` (192) / `_QUICK_SIZE2` (through `ArrowPosi`, 356) constants
> (`smPacket.h:731–733`) define truncated "quick" transfers used by
> `SetTransPlayerInfoQuick` — they hard-code prefix byte counts, making them also
> layout-sensitive. Adding a field by consuming `dwTemp[11]` is safe only if the
> total `sizeof(smCHAR_INFO)` remains unchanged (488 bytes in the x64 build).

### `smCHAR_MONSTER_INFO` — monster/NPC behaviour block (`src/network/protocol/smPacket.h:547`)

Parsed from `.inf`/`.npc` files by `src/app/config/fileread.cpp` (the authoritative
key→field mapping is documented in [monsters-ai.md](monsters-ai.md)). Full field
list:

| Field | Type | Meaning |
|-------|------|---------|
| `szName[32]` | `char` | Monster/NPC display name. |
| `SkillDamage[2]` | `short[2]` | Min/max skill damage. |
| `SkillRange` | `int` | Skill area range. |
| `SkillRating` | `int` | Skill accuracy rating. |
| `SkillDistance` | `int` | Distance at which skill activates. |
| `SkillRangeRect` | `RECT` | Rectangular area for directional skill. |
| `SkillCurse` | `int` | Curse flag on skill hit. |
| `AttackPattern` | `int` | Attack sequence pattern code. |
| `ActiveHour` | `int` | Active time-of-day code (0 = always). |
| `IQ` | `int` | AI intelligence/difficulty. |
| `Nature` | `int` | Alignment/temperament. |
| `Undead` | `int` | Undead flag (affects healing). |
| `GenerateGroup[2]` | `int[2]` | Min/max count per spawn group. |
| `GetExp` | `std::int64_t` | Experience awarded on kill (`*경험치`, parsed with `std::strtoll`). 64-bit because monster values exceed `INT_MAX` (for example 3,050,000,000); the struct is in-memory only and never serialized. |
| `SpAttackPercetage` | `int` | Special attack trigger percent. |
| `MoveRange` | `int` | Wander radius. |
| `DamageStunPers` | `int` | Stun chance on hit (percent). |
| `PotionCount`, `PotionPercent` | `int` | Number and probability of potion drops. |
| `AllSeeItem` | `int` | If non-zero, all players can see dropped items. |
| `FallItemCount`, `FallItemPerMax`, `FallItemMax`, `FallItemPlusCount` | `int` | Drop table sizes and per-kill max. |
| `ClassCode` | `int` | NPC class code. |
| `UseEventModel` | `int` | Use event skin instead of regular model. |
| `Real_Sight` | `int` | True sight radius (ignoring client adjustments). |
| `FallItems[FALLITEM_MAX]` | `_FALLITEM[]` | Primary drop table. |
| `FallItems_Plus[FALLITEM2_MAX]` | `_FALLITEM[]` | Secondary/bonus drop table. |
| `SellAttackItemCode[32]`, `SellDefenceItemCode[32]`, `SellEtcItemCode[32]` | `DWORD[]` | NPC shop item codes (attack/defence/misc), as loaded. |
| `SellAttackItem[32]`, `SellDefenceItem[32]`, `SellEtcItem[32]` | `sDEF_ITEMINFO*[]` | Their definitions, linked by `srLinkNpcItem`. |
| `SkillMaster`, `SkillChangeJob`, `WareHouseMaster`, `ItemMix`, `ItemAging`, `CollectMoney`, `EventGift`, `Smelting`, `Manufacture`, `MixtureReset` | `int` | NPC service flags (skill training, job change, warehouse, mixing, smelting, etc.). |
| `EventCode`, `EventInfo`, `dwEvnetItem`, `EventNPC` | `int`/`DWORD` | NPC event flags. |
| `ClanNPC`, `GiftExpress`, `WingQuestNpc`, `StarPointNpc`, `GiveMoneyNpc`, `TelePortNpc`, `BlessCastleNPC`, `PollingNpc` | `int` | NPC special-service flags. |
| `szMediaPlayNPC_Title`, `szMediaPlayNPC_Path` | `char*` | Media-NPC (video/cutscene) paths. |
| `QuestCode`, `QuestParam` | `int` | Quest handler codes. |
| `OpenCount[2]` | `short[2]` | Open/service count range. |
| `dwAutoCharCode` | `DWORD` | SpeedSum model code used for auto/summoned chars. |
| `lpNpcMessage[NPC_MESSAGE_MAX]`, `NpcMsgCount` | `char*[]`/`int` | NPC dialogue lines and count. |

### `smPLAYBUFF` — motion snapshot (`src/network/protocol/smPacket.h:1741`)

```c
struct smPLAYBUFF {
    int    x, y, z;            // world position
    DWORD  frame;              // animation frame ×160
    short  angle[4];           // [0..2]=xyz angle, [3]=action code
    short  wStickItems[4];     // attached/sticky item codes (BODY=0, LEFT=1, RIGHT=2, SKIL=3)
    DWORD  dwTargetSerial;     // current target object serial
};
```

Ring indices: `smPLAYBUFF_ITEM_BODY=0`, `_LEFT=1`, `_RIGHT=2`, `_SKIL=3`
(`smPacket.h:1736`). The sentinel `smPLAYBUFF_FRAME_NONE = 0xFFFF0000` marks an
empty slot.

**`wStickItems[3]` (SKIL slot) behaviour** (previously UNVERIFIED, now confirmed):
- **Written** by the local player at `character.cpp:4972`:
  `wStickItems[smPLAYBUFF_ITEM_SKIL] = AttackSkil;` — this is inside the
  `ActionPattern==0` block, executed every tick to keep the snapshot current.
- **Snapshotted** into `PlayBuff` entries via `memcpy` in `SavePlayBuff()` and
  `SavePlayBuff2()` (`character.cpp:2508,2538`).
- **Read by remote clients** at `character.cpp:6589` (checks if `>=0`, then calls
  `BeginSkill(...)`) and `6658` (sets `AttackSkil` for animation selection).
- **NPCs and server-side monsters** never write to the SKIL slot; it remains `-1`
  from `Init()`. The slot is therefore **only meaningful for remote player
  replication**, not for monster skill animation.

The wire packets wrap one or more of these:
- `smPLAYDATA` (`smPacket.h:1753`): single snapshot + auto-char code.
- `smPLAYDATA2` (`smPacket.h:1767`): 2 snapshots (Begin + Last) + target serial.
- `smPLAYDATA3` (`smPacket.h:1779`): 3 snapshots (Begin + Last + Change) + target serial.
- `smTRANS_PLAYDATA` (`smPacket.h:1803`): variable-count + stat update bytes +
  event info bytes. This is the "rich" form that carries HP, area code, update-dirty
  flags, and event notifications (level-up, potion use, skill, etc.).

### Attack packet structs

Two versions exist in `smPacket.h`:

**`TRANS_ATTACKDATA` (line 790)** — the original (client→server, obfuscated):
`dwDestObjectSerial`, `dwTarObjectSerial`, position `x,y,z`, `AttackState`,
`AttackSize`, `Power`, `dwChkSum`, `sRating[2]` (hit/accuracy), `dwDamageChkSum`.

**`TRANS_ATTACKDATA2` (line 806)** — extended (server→client, authoritative damage):
adds split `Power[2]`/`Power2[2]`, `Critical[2]`, `SkillCode`, `dwTime`,
`AttackCount`, `MotionCount[2]`, `dwWeaponCode`, `Area[2]`, `Temp[4]`.

Skill-attack variants `TRANS_SKIL_ATTACKDATA` (line 833) and
`TRANS_SKIL_ATTACKDATA2` (line 849) add a `TargetCount` + `dwTarObjectSerial[SKIL_ATTACK_CHAR_MAX]`
array (`SKIL_ATTACK_CHAR_MAX = 42`).

### `smCHARTOOL` — an equipped weapon/shield (`src/game/actors/character.h:117`)

`ObjBip` (`smOBJ3D*`, model object), `PatTool` (`smPAT3D*`, pattern),
`dwItemCode`, `SizeMax`/`SizeMin`, `ColorBlink`, `sColors[4]`, `DispEffect`,
`BlinkScale`, `EffectKind`, `TexMixCode`/`TexScroll` (weapon glow/texture
animation). Set by `smCHAR::SetTool(dwItemCode, hvPosi)` (`character.cpp:1608`),
where `hvPosi` is `hvPOSI_RHAND = 0x0001` / `hvPOSI_LHAND = 0x0002`.

### `scITEM` — a dropped world item (`src/game/actors/character.h:971`)

A lightweight sibling class (not a full character) for items lying on the ground:
position, model name/pattern, `ItemCode`, `ServerCode`, `RendPoint`. Methods
`SetPosi`, `SetTransItem`, `Draw` (`character.cpp:15614`+).

### `rsPLAYINFO` — server-side player session (`src/network/protocol/smPacket.h:1094`)

This is **not** part of `smCHAR` but is tightly coupled. On the server, each
connected player has an `rsPLAYINFO` (declared as `class rsPLAYINFO` at
`smPacket.h:1094`) that *owns* an `smCHAR_INFO` (`smCharInfo`, line 1125), the
network socket (`lpsmSock`), the play-buffer rings (`srPlayBuff[][]`), inventory/
warehouse snapshots, party linkage (`lpPartyMaster`, `lpPartyPlayers[PARTY_PLAYER_MAX]`,
lines 1324/1326), clan, trade, anti-cheat (`CrackWarning`, `BadPlayer`), and
exp/money accounting fields. An `smCHAR` representing a
player on the server points back to it via `lpMasterPlayInfo`/`lpLinkPlayInfo`.
Also exposes a full party management API (`CreateParty`, `JoinPartyPlayer`,
`DeletePartyPlayer`, `GetPartyMoney`, `GetPartyExp`, etc., lines 1645–1652).

---

## Key methods

**Convention for this section:** parenthetical line numbers are **method body
locations in `src/game/actors/character.cpp`** (confirmed against the source). Matching
prototypes live in `src/game/actors/character.h` at lower line numbers.

### Lifecycle
- **`smCHAR()` / `~smCHAR()`** (`1070`/`1078`): constructor/destructor (zeroing
  via the `Init()` call).
- **`void Init()`** (`1083`): zero everything and set defaults —
  `Life[0]=Life[1]=100` (`character.cpp:1180-1181`), `State=0`, `MoveSpeed=250`,
  `AttackSpeed=fONE (256)`, `FrameStep=80`, `TransMinCnt=8`, `TransLevel=0`,
  `TransDelayMax=PLAYCOUNT_PER_SECOND*5 (350)`, `wStickItems[0..3]=-1`
  (`character.cpp:1144-1147`), `OnStageField=-1`, `NearPlayCount=256`,
  `PatDispMode=DISP_MODE_PATMAIN`. Does **not** free the model patterns.
- **`int Close()`** (`1357`): tears the entity down — calls `AddRemoveDynPattern()`
  (not a direct delete) on `lpDinaPattern*` (body, head, left/right hand), clears
  `Pattern`/`Pattern2`/`HvLeftHand.PatTool`/`HvRightHand.PatTool`/`smMotionInfo*`,
  `dwDispAppSkill=0`, and `delete lpAttackDamageList`. `Main()` calls `Close()`
  automatically when the underlying shared pattern is freed
  (`character.cpp:4068`–4072).

### Positioning & motion
- **`SetPosi(x,y,z,angX,angY,angZ)`** (`1848`): place entity at world coordinates.
- **`SetTargetPosi(x,z)`** (`1882`) / **`SetTargetPosi2(x,z)`** (`1901`): set a
  move-to target (two variants for different contexts).
- **`SetNextTarget(x,y,z)`** (`1913`): queue next waypoint.
- **`MoveAngle2(step)`** (`1948`, client): advance the entity along `Angle.y` by
  `step`. Does village/field-aware collision and gravity. Walk step is
  `(MoveSpeed*180)>>8`, run step is `(MoveSpeed*460)>>8`.
- **`MoveAngle(step)`** (`2131`, server): lighter movement without full collision;
  for monsters.
- **`ChangeMoveMode()`** (`2544`): toggle walk/run.
- **`SetAction(nAction)`** (`1922`): switch to a specific motion-table index.
- **`ChangeMotion(Motion, DpMode)`** (`2218`): switch motion with optional display
  mode.
- **`SetMotionFromCode(MotionCode)`** (`2302`): **the state-machine driver.** Given
  a `CHRMOTION_STATE_*` code it searches `smMotionInfo` (and `smMotionInfo2`) for
  all motions matching the state, filtered by map-position (village/field), job bit
  (`dwJobCodeBit` vs the character's job mask), equipped item code, and — for
  `CHRMOTION_STATE_SKILL` — the active `AttackSkil` code. It then randomly picks
  one and calls `ChangeMotion`. Returns `0` if no motion was found. This is how
  "the same animation request" resolves to weapon-specific or class-specific
  animations.
- **`FindMotionCountFromCode(MotionCode)`** (`2287`) /
  **`FindActionFromFrame(sframe)`** (`2471`): reverse lookups.
- **`AutoChangeTalkMotion(TalkModeType)`** (`2265`): pick a facial-expression
  motion for NPCs (`CHRMOTION_STATE_TALK_*`).

### Equipment & model
- **`SetTool(dwItemCode, hvPosi)`** (`1608`): attach a weapon/shield model.
- **`SetPattern(pat)`** (`1522`) / **`SetPattern2(pat)`** (`1569`): set body/head
  pattern.
- **`SetDinaPattern(lpDPat)`** (`2136`) / **`SetDinaPattern2(lpDPat)`** (`2163`):
  set the reference-counted shared patterns.
- **`SetLoadPattern(szName)`** (`8607`) and the file-scope `SetLoadPattern(...)` /
  `AddLoaderPattern(...)` helpers (`character.h:961`): queue async model loads.
- **`SetSmoking(level)`** (`1933`): set smoke/steam particle emission level.

### The think loop — **`int Main()`** (`character.cpp:4040`)

Per-tick update. Early-outs if the model is still loading
(`!Pattern || PatLoading || !MotionInfo`, line 4062) or self-destructs if the
shared pattern was freed (`lpDinaPattern->UseCount<=0`, line 4068). Then
`switch(ActionPattern)` dispatches (see role table). Within the local-player case
(`ActionPattern==0`):

1. **Slow/speed computation** (`4092`–4101): compute `UserSlowSpeed` from
   `PlaySlowSpeed` (0–255 scale).
2. **Move speed** (`4102`–4183): if `MoveFlag`, compute `MoveSpeed` from
   `smCharInfo.Move_Speed` (0–8 index, base `250+10*cnt`), apply slow, apply
   speed-event items (검belt items `sinDB1|sin30..sin34`).
3. **Walk vs run** (`4140`–4183): walk if `MoveMode==0`, `ShootingFlag`, or
   `Stamina[0]==0`; run otherwise. Walk step = `(MoveSpeed*180)>>8`, run step =
   `(MoveSpeed*460)>>8`. Generates dust particles for ruin/desert fields.
4. **Collision** (`4187`+): `CheckOtherPlayPosi`, castle-zone clamps, prison clamps.
5. **Frame advance, motion events, potion use, skills** (`ChargingSkill`,
   `EventSkill`), damage reactions, death, respawn.
6. **`wStickItems[smPLAYBUFF_ITEM_SKIL] = AttackSkil`** (`4972`): snapshot current
   skill code for network replication.
7. **`SavePlayBuff()`** (`4184`+): record state snapshot into `PlayBuff` ring.

For `ActionPattern==5` (server monster, line 5012): advances frames by
`SERVER_CHAR_FRAME_STEP (=320)` and moves by `SERVER_CHAR_SKIP (=4)` per tick
(both `#define`d at `character.cpp:2862`), handling slow, `DontMoveFlag`,
`PlayStunCount`, warp conditions, and species-special timers (Babel, etc.), then
`SavePlayBuff2()`.

For `ActionPattern==99` (remote player, line 6447): if `PlayBuffCnt==PlayBuffPosi_End`
(no new data) falls back to stand and advances frame by 80 per tick, clamping at
end-frame for non-repeating actions and re-setting to stand for attack/skill
completions, and calls `TransDelayCheck()`. Otherwise it plays the entries `PlaybackPace`
(`RemotePlaybackPace`, `src/game/actors/RemotePlayback.h`) gives the tick: one, or two to play off a surplus.
Packets come every 64 ticks, early or late by the server's 100 ms bursts. The pace catches up only down to a margin
(10 ticks, widened by each late packet's lateness up to 48, narrowed a tick after four calm windows of 128 ticks): what
stays waiting above it over a window plays off at one extra entry every 4 ticks, so a late packet finds entries still
waiting and the actor neither stands nor skips ahead. The actor's timers (`AttackAnger`, `AttackIce`, `DispPoison`,
`PlayDistortion`) run once a tick however many entries it plays. When a buffered snapshot arrives
with `wStickItems[SKIL] >= 0`, `BeginSkill()` is called (`character.cpp:6589`) to
trigger the remote skill animation and effect.

### Rendering (client only — guarded behaviour)
- **`Draw()`** (`7139`), **`VirtualDraw()`** (`7088`, computes screen projection
  without drawing), **`DrawShadow()`** (`7855`), **`DrawStateBar`/`DrawStateBar2`**
  (`8248`/`8317`, HP bars), **`DrawChargingBar`** (`8362`), **`DrawMotionBlur`**
  (`8385`), **`DrawMotionBlurTool`** (`8410`), **`DrawIceFoot`** (`8187`),
  **`SetIceFoot`** (`8151`), **`StartHandEffect(Mode)`** (`6972`).

### Network serialization
- **`SavePlayBuff()`** (`2487`) / **`SavePlayBuff2()`** (`2514`): push current state
  into the `PlayBuff` ring. The `2` variant also forwards to a linked auto-char.
- **`MakePlayBuffFromPosi(...)`** (`9207`) / **`MakePlayBuffFromRecvData(...)`**
  (`9302`): build buffer entries from a position or from a received delta.
- **`MakeTransPlayData(buff, SendTime, pBuffStep)`** (`10592`): serialize the ring
  into an outbound packet.
- **`RecvPlayData(smTHREADSOCK*)`** (`10255`) / **`RecvPlayData2(char*)`** (`9796`):
  ingest a play-data packet, drive remote replay, apply PK-state swap
  (`character.cpp:10055`).
- **`SendPlayData(player)`** (`10486`), **`SendPlayDataSock(...)`** (`11126`),
  **`SendCharInfo(lpsmsock)`** (`11256`).
- **`SetDistSendCnt(player)`** (`9449`) / **`TransDelayCheck()`** (`9431`):
  distance-LOD throttling using `DIST_TRANSLEVEL_*` (`character.h:24`).
- **`FormSetPlayerInfo()`** (`9488`), **`SetTransPlayerInfo(...)`** (`9730`),
  **`SetTransPlayerInfoQuick(...)`** (`9760`): (de)serialize `smCHAR_INFO` for a
  newly-seen player; the "Quick" form uses the truncated size constants
  (`smCHAR_INFO_QUICK_SIZE = 192` / `_QUICK_SIZE2 = 356`, through `ArrowPosi`).
- **`SetTransEffectItems`/`SetTransEffectWeapon`** (`11054`/`11083`): apply received
  cosmetic item/weapon-effect data.

### Combat & skills (entry points — details in [combat-damage.md](combat-damage.md))
- **`PlayAttack(EventFlag)`** (`8652`): the local player's melee/ranged attack
  resolution. Validates `AttackTrans` (un-XORs it, checks `dwDamageChkSum` via
  `dm_GetDamgeChkSum_S2V`; on mismatch flags the user as a hacker via
  `SendSetHackUser3`), checks distance/PK rules, then applies damage.
- **`PlayAttackFromPosi(ex,ey,ez,Dist,attack)`** (`15353`): AoE/positional attack.
- **`SendTransAttack(lpChar, lpsmsock, AttackCode, Add_Damage, Resistance)`**
  (`14805`): server-side — compute and send a damage result to a target.
- **`ResetAttackTrans`** (`8622`) / **`XorAttackTrans`** (`8630`) /
  **`GetAttackTrans_XorCode`** (`8616`): the anti-tamper obfuscation of
  `AttackTrans`.
- **`BeginSkill(SkilCode, Level, lpTarChar, x,y,z)`** (`11274`),
  **`EventSkill()`** (`12977`), **`EndSkill()`** (`12926`): player skill lifecycle.
- **`BeginAttack_Monster()`** (`11870`), **`BeginSkill_Monster()`** (`11917`),
  **`EventSkill_Monster()`** (`12051`): server monster attack/skill lifecycle.
  See [monsters-ai.md](monsters-ai.md) and the detailed species-switch tables below.
- **`ShootingMain()`** (`2663`), **`ChargingSkill()`** (`2946`),
  **`EventAttack(Flag)`** (`2979`), **`CheckShootingTest(lpChrTarget)`** (`2581`),
  **`CheckShootingTest_LastAttackTime(lpChar)`** (`2572`).

---

## `BeginAttack_Monster()` and `BeginSkill_Monster()` — species-switch coverage

Both functions switch on `smCharInfo.dwCharSoundCode`. Most species **fall through
to `return TRUE` with no special behaviour**; only the following codes have
explicit cases.

### `BeginAttack_Monster()` (`character.cpp:11870`) — 7 cases

| Species constant | Code | Effect |
|-----------------|------|--------|
| `snCHAR_SOUND_DARKKNIGHT` | `0x1460` | If `Level >= 65`, calls `AssaParticle_DoomGuardHit1(this)`. |
| `snCHAR_SOUND_GUARDIAN_SAINT` | `0x1470` | No-op (commented-out call). |
| `snCHAR_SOUND_DEATHKNIGHT` | `0x1680` | If `MotionInfo->KeyCode != 'L'`, calls `ParkValentSwordShow(this, 70)`. |
| `snCHAR_SOUND_DEVIL_BIRD` | `0x1810` | If `MotionInfo->KeyCode != 'B'`, calls `ParkDevilBirdAttackBlur(this)`. |
| `snCHAR_SOUND_KELVEZU` | `0x1830` | Calls `ParkKelvezuWingShow(this, 70)` on key `'P'`, else `ParkKelvezuFingerShow(this, 70)`. |
| `snCHAR_SOUND_CHIMERA` | `0x1860` | Calls `ParkAssaParticle_ChimeraNormal(this)`. |
| `snCHAR_SOUND_REVIVED_ARCHER` | `0x1910` | No-op (placeholder comment). |

All other monster species: `switch` falls through, no effect.

### `BeginSkill_Monster()` (`character.cpp:11917`) — 17 cases

| Species constant | Code | Effect |
|-----------------|------|--------|
| `snCHAR_SOUND_NAZ` | `0x1290` | Fires tornado projectile `StartSkillDest(...)`. |
| `snCHAR_SOUND_FURY` | `0x1310` | Calls `StartEffectMonster(...)` with `MONSTER_FURY_MAGIC1`. |
| `snCHAR_SOUND_DARKKNIGHT` | `0x1460` | If `Level >= 65`, calls `AssaParticle_DoomGuardHit2(this)`. |
| `snCHAR_SOUND_HEAVYGOBLIN` | `0x1430` | Calls `AssaParticle_HeavyGoblinHit1(this)`. |
| `snCHAR_SOUND_ICEGOBLIN` | `0x1620` | Calls `ParkAssaParticle_IceGoblinHit1(this)`. |
| `snCHAR_SOUND_COLDEYE` | `0x1630` | Calls `ParkParticle_ColdEyeSkill(this)`. |
| `snCHAR_SOUND_CHAOSCARA` | `0x1670` | On key `'J'`: drain effect on target; otherwise: AoE aura + `SkillPlay_Monster_Effect(SKILL_PLAY_CHAOSCARA_VAMP, 220)`. |
| `snCHAR_SOUND_DEATHKNIGHT` | `0x1680` | Calls `ParkValentSwordShow(this, 70)`. |
| `snCHAR_SOUND_DEVIL_BIRD` | `0x1810` | Calls `DevilBird_Skill(this)`. |
| `snCHAR_SOUND_KELVEZU` | `0x1830` | On key `'I'`: wing show (200); else: tail show (90) + `ParkKelvezuSkill2(this)`. |
| `snCHAR_SOUND_NPC_SKILLMASTER` | `0x2020` | Key-based motion blur / lancelot strike. |
| `snCHAR_SOUND_NPC_MAGICMASTER` | `0x2030` | Magic cast sound + `sinEffect_StartMagic`. |
| `snCHAR_SOUND_CASTLE_SOLDER_A` | `0x5100` | `AssaMotionBlur` on `"Bip01_w"`. |
| `snCHAR_SOUND_CASTLE_SOLDER_B` | `0x5110` | `AssaMotionBlur` on `"Bip01 waraxe"`. |
| `snCHAR_SOUND_CASTLE_SOLDER_C` | `0x5120` | `AssaMotionBlur` on `"Bip01 Sword"`. |
| `snCHAR_SOUND_REVIVED_KNIGHT` | `0x18F0` | On key `'H'`: plays piercing skill sound. |
| `snCHAR_SOUND_REVIVED_PRIESTESS` | `0x1960` | Magic cast sound + `sinEffect_StartMagic`. |
| `snCHAR_SOUND_REVIVED_PIKEMAN` | `0x1950` | On key `'Z'`: `AssaMotionBlur` on `"Bip01 R Hand"`. |

Before the switch, `BeginSkill_Monster()`, `EventSkill_Monster()` and `EventAttack()` play the particle scripts of the later monsters from a table (`MonsterParticles`, see [effects](../engine/effects-hobaram.md#monster-particle-scripts)); a monster whose effect is only scripts gets a table rule rather than a `case`.

---

## Motion-state machine (the `CHRMOTION_STATE_*` codes)

Animations are grouped by a state code (`character.h:894`). `SetMotionFromCode`
maps a requested state to a concrete motion table entry. Key states:

| Constant | Value | Meaning |
|----------|-------|---------|
| `CHRMOTION_STATE_STAND` | `0x40` | Idle. |
| `CHRMOTION_STATE_WALK` | `0x50` | Walking. |
| `CHRMOTION_STATE_RUN` | `0x60` | Running. |
| `CHRMOTION_STATE_FALLDOWN` | `0x80` | Falling. |
| `CHRMOTION_STATE_ATTACK` | `0x100` | Attacking. |
| `CHRMOTION_STATE_DAMAGE` | `0x110` | Taking a hit. |
| `CHRMOTION_STATE_DEAD` | `0x120` | Dying/dead (frame clamps at end). |
| `CHRMOTION_STATE_SOMETIME` | `0x130` | Random idle gesture. |
| `CHRMOTION_STATE_EAT` | `0x140` | Using potion/eating. |
| `CHRMOTION_STATE_SKILL` | `0x150` | Casting a skill (uses `AttackSkil` to pick the right animation). |
| `CHRMOTION_STATE_FALLSTAND` / `_FALLDAMAGE` | `0x170`/`0x180` | Knockdown recover / knockdown hit. |
| `CHRMOTION_STATE_RESTART` / `_WARP` | `0x200`/`0x210` | Respawn / teleport. |
| `CHRMOTION_STATE_YAHOO` | `0x220` | Emote. |
| `CHRMOTION_STATE_HAMMER` | `0x300` | Tool-use (hammering during Bless-Castle). |
| `CHRMOTION_STATE_TALK_AR` | `0x400` | NPC talk expression: Ar. |
| `CHRMOTION_STATE_TALK_E` | `0x410` | NPC expression: E (neutral). |
| `CHRMOTION_STATE_TALK_OH` | `0x420` | NPC expression: Oh. |
| `CHRMOTION_STATE_TALK_EYE` | `0x430` | NPC expression: Eye/blink. |
| `CHRMOTION_STATE_TALK_BLANK` | `0` | NPC expression: blank/default. |
| `CHRMOTION_STATE_TALK_SMILE` | `0x440` | NPC expression: smile. |
| `CHRMOTION_STATE_TALK_GRUMBLE` | `0x450` | NPC expression: grumble. |
| `CHRMOTION_STATE_TALK_SORROW` | `0x460` | NPC expression: sorrow. |
| `CHRMOTION_STATE_TALK_STARTLED` | `0x470` | NPC expression: startled. |
| `CHRMOTION_STATE_TALK_NATURE` | `0x480` | NPC expression: nature/neutral. |
| `CHRMOTION_STATE_TALK_SPECIAL` | `0x490` | NPC expression: special. |

The `CHRMOTION_EXT = 10` constant (`character.h:888`) is a motion-table index
threshold: NPC motion entries at index ≥ 10 have NPC-specific rate weights
(`NpcMotionRate[CHRMOTION_EXT]`); the duplicate `case 12:` in `Main()` checks
this to determine which NPC code-path to run.

General transition rule: motions with `State < 0x100` are "locomotion/idle" and
auto-cycle (walk↔run↔stand based on `MoveFlag`/`MoveMode`); motions ≥ `0x100`
are "actions" that play to completion (or repeat if `MotionInfo->Repeat`), then
fall back to `CHRMOTION_STATE_STAND`. When the playing `frame` exceeds
`MotionInfo->EndFrame * 160`, `Main()` either repeats, clamps (dead), or returns
to stand and re-rolls a wander motion (NPCs).

---

## Skill codes (`SKILL_PLAY_*`, `src/game/skills/SkillCodes.h`)

Each playable skill has a hex code used in `AttackSkil`, `BeginSkill`, and
`SetMotionFromCode`. Classes and their ranges:

| Class | Range | Examples |
|-------|-------|---------|
| Mechanician | `0x01`–`0x0F` | Extreme Shield `0x01`, Metal Armor `0x09`, Metal Golem `0x0F` |
| Pikeman | `0x12`–`0x1F` | Pike Wind `0x12`, Tornado `0x16`, Vanish/Blade of Blaze `0x1A` |
| Fighter | `0x23`–`0x2F` | Raving `0x23`, Triple Impact `0x25`, Berserker `0x2E` |
| Archer | `0x41`–`0x4F` | Scout Hawk `0x41`, Falcon `0x46`, Phoenix Shot `0x4E` |
| Knight | `0x50`–`0x5F` | Sword of Justice `0x50`, Holy Body `0x52`, Grand Cross `0x5C` |
| Atalanta | `0x60`–`0x6F` | Vengeance `0x60`, Shield Strike `0x61`, Twist Javelin `0x66` |
| Priestess | `0x70`–`0x7F` | Summon Muspell `0x70`, Healing `0x71`, Holy Bolt `0x72` |
| Mage | `0x80`–`0x8F` | Meteo `0x80`, Agony `0x81`, Fire Ball `0x84` |
| Divine Piercing variants | `0x90`–`0x91` | Divine Piercing 2/3 |
| Buff/bless items | `0xA0`–`0xA8` | Bless Absorb/Damage/Evade `0xA0`–`0xA2`, Siege Item `0xA8` |
| Crystals | `0xB0`–`0xB8` | Fire/Lightning/Ice crystal `0xB0`–`0xB2`; Chaoscara Vamp `0xB8` |
| Pet attacks | `0xC0`–`0xC1` | Pet Attack 1/2 |
| Special / SoD item | `0xD0`, `0xF0`–`0xF1` | SOD Item `0xD0`, Special `0xF0`, Lovely Life `0xF1` |

Note: `SKILL_PLAY_VANISH = 0x1A` and `SKILL_PLAY_BLADE_OF_BLAZE = 0x1A` share the
same code (`character.h:168-169`). The comment in the source says "Vanish and Blade
of Blaze use the same code."

---

## Important conventions, magic numbers & gotchas

- **Fixed point**: world positions use `fONE = 256` (= 1 world unit), shift by
  `FLOATNS = 8` bits. `SizeMAPCELL = 64` world units = 1 map cell/tile. `frame`
  is animation-frame × 160 (sub-frame units). Angles use `ANGCLIP = ANGLE_MASK`.
  All defined in `smType.h` (removed; now `src/core/GameUnits.h`).
- **`PLAYBUFF_SIZE = 256`, `PLAYBUFF_MASK = 255`** — the play ring buffer index
  wraps with `& PLAYBUFF_MASK`.
- **`PLAYCOUNT_PER_SECOND = 70`** — the logical tick rate; `TransDelayMax` and many
  timeouts are expressed in these units. `TransDelayMax` default = `70 * 5 = 350`
  ticks.
- **Server step constants** (`character.cpp:2862`): `SERVER_CHAR_FRAME_STEP = 320`,
  `SERVER_CHAR_SKIP = 4`. The server advances ~4× a client frame step per tick —
  do not assume client and server iterate motion at the same rate.
- **Distance LOD** (`character.h:14`–31): The header has two sets of `DIST_TRANSLEVEL_*`
  defines. The **first set (lines 14–21) is inside a `/* ... */` comment block** and
  is inactive. The **active second set (lines 24–31)** uses smaller values:
  `DIST_TRANSLEVEL_NEAR = 0x12000`, `DIST_TRANSLEVEL_HIGH = 0x48000`,
  `DIST_TRANSLEVEL_MHIGH = 0xC8000`, `DIST_TRANSLEVEL_MID = 0x120000`,
  `DIST_TRANSLEVEL_LOW = 0x320000`, `DIST_TRANSLEVEL_DISCONNECT = 0x320000`,
  `DIST_TRANSLEVEL_CONNECT = 0x120000` (squared-distance thresholds).
- **`Head` guard word**: both `smCHAR` and `scITEM` start with `DWORD Head;`,
  used as a validity sentinel; corruption checks read it. In `smCHAR` it is the
  only private field (declared before `public:`).
- **`_W_SERVER` macro**: NOT in `NetType.h`. Defined in the MSVC project file
  `runmap3d.vcxproj` as a `PreprocessorDefinitions` entry for server build
  configurations. Client builds do not define it.
- **`bUpdateInfo[4]` / `dwUpdateCharInfoTime`**: stat changes are not pushed every
  tick; `bUpdateInfo` counters batch/throttle stat re-sync. When a stat "doesn't
  update on the client," look here and at `dwUpdateCharInfoTime`.
- **PK state swap**: `PkMode_CharState` temporarily overrides `smCharInfo.State`
  so players can damage players. Combat/targeting code uses the `||` pattern;
  a missing `PkMode_CharState` check is a classic PK bug source.
- **`Brood == smCHAR_MONSTER_USER` (0xA0)**: marks player-owned summons disguised
  as monsters; excluded from auto-target/AoE in `Damage.cpp`, `netplay.cpp`,
  `HoBaram/HoEffect.cpp`. Forgetting this guard makes summons friendly-fireable.
- **Anti-cheat in attacks**: `AttackTrans` is XOR-obfuscated and checksum-validated
  in `PlayAttack`; a bad `dwDamageChkSum` triggers `SendSetHackUser3`. Do not bypass.
- **Duplicate `case 12:`** in `Main()` (NPC) at lines 6188 and 6362 — both must be
  read/updated when changing NPC behaviour.
- **`Close()` uses `AddRemoveDynPattern()`** — not a direct `delete`. Pattern
  removal is queued; patterns have reference counts. Directly calling
  `smDPAT_Delete()` (the commented-out alternative in the source) could cause
  double-frees.
- **`Exp_High` is not adjacent to `Exp`** in `smCHAR_INFO` — it sits after
  `wPlayClass` (line 731). The 64-bit experience value is `((int64)Exp_High<<32)|Exp`.
  Code must not assume `&Exp+1 == &Exp_High`.
- **Korean source comments** are EUC-KR; the files are ISO-8859 to `file`. Use
  `grep -a` for binary-safe searches. Comment prefixes like `// 박재원` (Park
  Jaewon) and `// 장별` (Jang Byeol) mark later developer patches.
- **`szModelName2[60]` was `[64]`** — shrunk by 4 bytes to fit `ModelNameCode2`
  (`DWORD`) without growing `smCHAR_INFO`. The comment in the source confirms this.
- **`lpCurPlayer` assignment**: The variable is declared at `playmain.cpp:164` and
  the `lpCurPlayer = InitRotPlayer()` line at `playmain.cpp:176` is **inside a
  comment block** (`/* ... */`) and is dead code. The actual runtime assignment is
  `Winmain.cpp:3037`, calling `InitRotPlayer()` which is defined at `playsub.cpp:5528`.
- **`sizeof(smCHAR_INFO)`**: 488 bytes in the x64 build. The struct is sent
  verbatim over the wire, so client and server must be built from the same revision.

---

## Connections to other domains

- **Stats / classes**: `smCHAR_INFO` is filled and recomputed by the
  player-stat system → [players-classes-stats.md](players-classes-stats.md).
- **Monster AI & spawning**: `ActionPattern==5`, `smCHAR_MONSTER_INFO`, and the
  `*_Monster()` methods → [monsters-ai.md](monsters-ai.md); the `.inf` field
  mapping lives in `src/app/config/fileread.cpp`.
- **Combat / damage**: `PlayAttack`, `SendTransAttack`, `AttackTrans`,
  `lpAttackDamageList` → [combat-damage.md](combat-damage.md) and `src/game/combat/Damage.cpp`.
- **Networking / replication**: `PlayBuff`, `MakeTransPlayData`, `RecvPlayData*`,
  `rsPLAYINFO` → networking docs under `docs/networking/` (directory exists; the
  specific file is not yet written), with server flow in `Server/OnSever.cpp` and
  `netplay.cpp`.
- **3D engine**: `smPAT3D`, `smOBJ3D`, `smMODELINFO`, `smMOTIONINFO`, `.smd/.smb`
  models → `docs/engine/` (directory exists) and `src/smtoase/README.md`,
  `smrender/README.md`.
- **Effects**: weapon glows, ice-foot, monster skill particles call into
  `src/HoBaram`/`src/sinbaram` (`Assa*`/`Park*` functions) → effects docs.
- **Field types**: `OnStageFieldState` values from `src/game/world/field.h` drive movement
  speed, walk-vs-run, dust particles, and castle-zone clamping.

---

## Verification status

All concrete `file:line` references, struct field lists, method signatures/body
locations, opcode/constant values, and the `ActionPattern` case table were verified
against the source. Corrections and additions in this version:

- `fONE = 256` (not just `<<FLOATNS`) — explicitly confirmed from `smLib3d/smType.h:21`.
- `_W_SERVER` is defined in `runmap3d.vcxproj`, not `NetType.h`.
- `smCHAR_INFO` field table extended with `sEventParam[2]`, `sPresentItem[2]`,
  `ArrowPosi[2]`, `Potion_Space`, `LifeFunction`/`ManaFunction`/`StaminaFunction`,
  `DamageFunction[2]`, `dwEventTime_T`.
- `Close()` detail: uses `AddRemoveDynPattern()`, not `smDPAT_Delete()`.
- `Init()` defaults: `FrameStep=80`, `MoveSpeed=250`, `AttackSpeed=fONE (256)`,
  `wStickItems[0..3]=-1` (all explicitly set, not left uninitialised).
- `case 99:` behaviour in `Main()` fully documented, including SKIL-slot replay.
- Attack packet structs (`TRANS_ATTACKDATA2`, `TRANS_SKIL_ATTACKDATA*`) added.
- Wire packets `smPLAYDATA`/`2`/`3`, `smTRANS_PLAYDATA` documented.
- `CHRMOTION_EXT = 10` and its role in NPC `case 12:` dispatch documented.
- Skill-code table added with hex ranges per class; `VANISH == BLADE_OF_BLAZE = 0x1A` noted.
- `FIELD_STATE_*` constants table added with all 10 values.
- `smTRNAS_PLAYERINFO` line corrected from 1868 to 1863.
- `lpCurPlayer` assignment corrected: active assignment is `Winmain.cpp:3037`
  (not `playmain.cpp:176`, which is inside a dead comment block).
- `sizeof(smCHAR_INFO)`: 488 bytes (x64); the record stores 476.
- `wStickItems[3]` (SKIL slot) behaviour fully resolved: written each tick from
  `AttackSkil` at `character.cpp:4972`; only meaningful for remote player
  replication (`ActionPattern==99`), not server monsters.
- `BeginAttack_Monster()` and `BeginSkill_Monster()` species-switch coverage
  documented exhaustively with all explicit cases listed.
- `lpLinkChar` field added to combat/targeting field table.
- `DIST_TRANSLEVEL_*` active vs commented-out sets clarified.
- `rsPLAYINFO` correctly identified as `class` (not `struct`).
- `wStickItems[4]` field added to action/animation field table.
- Distance LOD `DIST_TRANSLEVEL_CONNECT` value confirmed as `0x120000` (active set).
