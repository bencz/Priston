# Movement, Pathing & Collision

## Purpose

This document covers how player characters and monsters move through the world: how world positions are represented in fixed-point integers, how walk/run speed is calculated each tick, how the collision engine validates each step against stage geometry (the `SMMAT_STAT_CHECK_FACE` face list), how the client predicts motion and buffers snapshots into `smPLAYBUFF`, how packets carry position data to the authoritative server, what server-side sanity checks exist, and how field-gate and warp-gate transitions work.

Cross-links: [Character System](character-system.md) | [Players Classes Stats](players-classes-stats.md) | [Maps & Fields](maps-fields.md) | [Monsters AI](monsters-ai.md) | [Skills](skills.md) | [Engine: Stage & Map System](../engine/stage-and-map-system.md) | [Server Architecture](../networking/server-architecture.md)

---

## Key Files

| File | Role |
|---|---|
| `src/game/actors/character.cpp` | `smCHAR::MoveAngle2()`, speed formula, fall/overlap logic, `SavePlayBuff()`, `RecvPlayData()`, `SendPlayData()`, server-side monster step (ActionPattern 5) |
| `src/game/actors/character.h` | `smCHAR` fields: `pX/pY/pZ`, `Angle`, `MoveSpeed`, `MoveFlag`, `MoveMode`, `PlaySlowSpeed`, `CHRMOTION_STATE_*` defines, `DIST_TRANSLEVEL_*` constants |
| `src/game/world/Stage.cpp` | `Priston::World::Stage::CheckNextMove()`, `GetFloorHeight()`, `MakeAreaFaceList()`, `GetTriangleImact()`, `MovementLines()` |
| `src/game/world/Stage.h` | `Priston::World::Stage` class; instance-owned 256 by 256 cell grid; `Stage::stepHeight` |
| `smType.h` (removed; now `src/core/GameUnits.h`) | `fONE=256`, `FLOATNS=8`, `CLIP_OUT=-32767`, `ANGCLIP=ANGLE_MASK`, `SizeMAPCELL=64` |
| `smSin.h` (removed; now `src/core/AngleTables.h`) | `ANGLE_360=4096`, trig table pointers `GetSin`/`GetCos` |
| `src/core/GameMath.cpp` | `GetMoveLocation()` (rotation of a local-space offset into world space), `GetRadian2D()` |
| `src/game/world/field.cpp` | `sFIELD::CheckWarpGate()`, `WarpField()`, `FieldMain()`, `PlayNearGateField()`, gate/warp transition, `dwWarpDelayTime` |
| `src/game/world/field.h` | `sFIELD`, `sWARPGATE`, `sFGATE`, `FIELD_STATE_*` constants |
| `src/network/dispatch/netplay.cpp` | `rsTRANS_SERVER::SendPlayData()`, `SendPlayDataToServer()`, P2P position relay |
| `src/network/protocol/smPacket.h` | `rsPLAYPOS`, `TRANS_PLAYPOS`, `smPLAYBUFF`, `smPLAYDATA`, `smPLAYDATA2`, `smPLAYDATA3`, `smCHAR_INFO.Move_Speed` |
| `src/app/playmain.cpp` | `PlayMain()` game loop, `CheckWarpGate()` call per frame, `FieldMain()` call per frame |
| `src/app/WinMain.cpp` | `SimulationTicks` (14 ms `TickSchedule`), speed-hack wall-clock check |
| `src/server/OnSever.cpp` | `smTRANSCODE_POSITION` handler, monster AI target/step (ActionPattern 5 server side), `OVER_TRANS_TIME=1500`, `DIST_TRANSLEVEL_*` usage |

---

## 1. Position Representation & Fixed-Point World Coordinates

### Fixed-point scale

All position coordinates (`pX`, `pY`, `pZ`) are stored as **32-bit signed integers in fixed-point format with `FLOATNS=8` fractional bits**, meaning:

```
fONE = 256           // one world unit = 256 integer units
FLOATNS = 8          // fractional bit shift
```

Source: `smType.h` (removed; now `src/core/GameUnits.h`)

To convert from integer world units to the fixed-point representation: `worldUnit << FLOATNS` (= `worldUnit * 256`). To convert back: `fixedValue >> FLOATNS`.

A map cell is `SizeMAPCELL=64` world units wide (`smType.h` (removed; now `src/core/GameUnits.h`)), so in fixed-point that is `64 * 256 = 16384` units per cell.

### Angle representation

Angles are integers in a 4096-unit circle:

```
ANGLE_360 = 4096
ANGLE_MASK = 4095   // = ANGCLIP, used to wrap angles
ANGLE_90  = 1024
ANGLE_45  = 512
ANGLE_1   = 4096/360 ≈ 11 units per degree
```

Source: `smSin.h` (removed; now `src/core/AngleTables.h`)

Sine/cosine are looked up from precomputed integer tables (`GetSin[angle & ANGCLIP]`, `GetCos[angle & ANGCLIP]`) with precision `FLOATNS` (8-bit fractional). The tables use a finer scale (`sdGetSin`) also accessible; the standard tables are dereferenced as `GetSin[Angle.y & ANGCLIP]`.

### Key position fields on `smCHAR` (src/game/actors/character.h:405-411)

| Field | Type | Meaning |
|---|---|---|
| `pX`, `pY`, `pZ` | `int` | World position in fixed-point (fONE=256) |
| `PHeight` | `int` | Floor y-coordinate at current (x,z); updated each move |
| `FallHeight` | `int` | Distance (in fixed-point) fallen before landing |
| `OnStageField` | `int` | Index into `StageField[2]` for the terrain mesh currently underfoot (-1=none) |
| `OnStageFieldState` | `int` | `FieldState` of the current terrain field (`FIELD_STATE_VILLAGE`, etc.) |
| `Angle.x/y/z` | `int` (POINT3D) | Orientation in angle units; `Angle.y` is the heading (yaw) |
| `tx`, `tz` | `int` | Target position in fixed-point (set by `SetTargetPosi`) |

---

## 2. Walk/Run Speed: The `MoveSpeed` Formula

### Speed stat → pixel-per-tick conversion

The runtime movement distance per tick is computed in `smCHAR::Update()` (ActionPattern 0, client), at `src/game/actors/character.cpp:4102-4124`:

```cpp
cnt = smCharInfo.Move_Speed - 1;
if (cnt < 0) cnt = 0;
if (cnt > 8) cnt = 8;
// Special event items (speed scrolls) at equipment slot 9 may set cnt = smCharInfo.Move_Speed
MoveSpeed = 250 + 10 * cnt;
```

So `MoveSpeed` is clamped from **Move_Speed=1 → MoveSpeed=250** to **Move_Speed=9 → MoveSpeed=330** (step of 10 per Move_Speed level). The `smCharInfo.Move_Speed` field is in `smCHAR_INFO` (`src/network/protocol/smPacket.h:683`), set by the server when character stats are loaded.

> **Note on speed-buff scrolls**: If certain event items (item codes `sinDB1|sin30` through `sin34`) are equipped in slot 9 and have not expired, `cnt` is overridden to `smCharInfo.Move_Speed` (not -1), giving the full speed stat without the -1 penalty.

### Slow debuff (`PlaySlowSpeed`)

If `PlaySlowCount > 0` (any slow-effect buff is active), `MoveSpeed` is multiplied by `PlaySlowSpeed / 256`:

```cpp
if (PlaySlowCount)
    MoveSpeed = (MoveSpeed * UserSlowSpeed) >> 8;   // ~70% at UserSlowSpeed=180
```

`PlaySlowSpeed` values set at `src/game/actors/character.cpp:8748,8961-8988`:
- Most slows: `180` (≈70.3% speed)
- Partial slow: `200` (≈78%)
- Very mild slow: `210` (≈82%)
- Skill-based: `Param2 * 70` (variable)

Source: `src/game/actors/character.h:626-627` for the fields, `src/game/actors/character.cpp:4058-4124` for the computation.

### Walk vs Run

`MoveMode == 0` → walk; `MoveMode == 1` → run.  
The decision at `src/game/actors/character.cpp:4139-4165`:
- Forced to walk (MoveMode=0) when:
  - `smConfig.DebugMode && !Pattern2` (no second model)
  - `smCharInfo.Weight[0] > smCharInfo.Weight[1]` (overweight)
  - `ShootingFlag` active (ranged attack suppresses run)
  - `smCharInfo.Stamina[0] == 0` (stamina depleted)
- In walk mode: `MoveAngle2((MoveSpeed * 180) >> 8)` in fields, `MoveAngle2(MoveSpeed)` in villages
- In run mode: `MoveAngle2((MoveSpeed * 460) >> 8)`

Walk factor `180/256 ≈ 0.703`; run factor `460/256 ≈ 1.797`. So at Move_Speed=1 (base=250):
- Village walk: 250 fixed-point units/tick
- Field walk: ~175.8 fp/tick
- Field run: ~449 fp/tick

`ChangeMoveMode()` at `src/game/actors/character.cpp:2544` toggles `MoveMode` and updates the motion state.

### Animation frame step (FrameStep)

While moving, the animation frame counter advances by `FrameStep` each game tick (`src/game/actors/character.cpp:4281-4287`):

```cpp
if (MoveSpeed > 350)
    FrameStep = (80 * 350) / 300;   // capped
else
    FrameStep = (80 * MoveSpeed) / 300;
```

The cap at `MoveSpeed=350` prevents runaway animation speed from speed items.

---

## 3. Server-Side Monster Movement Step

Monsters run `ActionPattern == 5` in `smCHAR::Update()` (`src/game/actors/character.cpp:5009-5140`). The server uses simpler fixed step values instead of the player speed formula:

```cpp
#define SERVER_CHAR_FRAME_STEP    320
#define SERVER_CHAR_SKIP          4
```
Source: `src/game/actors/character.cpp:2862-2863`

Each server tick, if the monster is in WALK or RUN state:

```cpp
if (PlaySlowCount) {
    moveStep = (SERVER_CHAR_SKIP * PlaySlowSpeed) >> 8;
    frameStep = (SERVER_CHAR_FRAME_STEP * PlaySlowSpeed) >> 8;
} else {
    moveStep = SERVER_CHAR_SKIP;    // = 4 world units (pre-fONE)
    frameStep = SERVER_CHAR_FRAME_STEP;  // = 320
}
```

Then `MoveAngle(moveStep)` is called (which calls `MoveAngle2(moveStep * fONE)` — see section 4). For RUN state, `MoveAngle` is called twice: once for walk, once extra for run. For specific boss monsters (Dark Knight, Greven, Wolverlin), multiplied moveSteps apply.

The `sMoveStepCount[2]` field (`src/game/actors/character.h:492`) can force multiple calls per tick (used by large/fast monsters): `sMoveStepCount[0]` is the call count and `sMoveStepCount[1]` is the per-call multiplier.

Monster targeting is handled in `OnSever.cpp:9559-9658` by scanning `rsPlayInfo[]` for players within `DIST_TRANSLEVEL_CONNECT` and `abs(rX) < TRANS_VIEW_LIMIT` (`64*64` world units). The nearest player's position is passed to `lpChar->SetNextTarget()` → `ptNextTarget`, then `SetTargetPosi()` sets heading angle toward it.

---

## 4. The Core Step Function: `smCHAR::MoveAngle2()`

**Signature** (`src/game/actors/character.cpp:1948`):
```cpp
int smCHAR::MoveAngle2(int step)
```

`step` is in fixed-point units (multiply by `fONE=256` if entering from `MoveAngle(int step)` at line 2131 which does `step * fONE`).

**Authority**: This function runs CLIENT-SIDE (ActionPattern 0) for the local player and also SERVER-SIDE (ActionPattern 5) for monsters. For remote players, the client interpolates from `PlayBuff` snapshots — `MoveAngle2` is not called for remote players.

### Step-by-step logic

1. **Server guard** (`_W_SERVER`): If `DontMoveFlag` is set, return immediately (line 1976). This flag (`src/game/actors/character.h:691`) is set on objects that must not self-move (stationary NPCs, doors, etc.).

2. **Zero step or character is airborne** (`step==0 || PHeight < y`): Only height-correct (floor snap), do NOT translate (x,z). Call `GetFloorHeight()` on current (x,z) from available stage meshes. If `he != CLIP_OUT`, set `pY = he`. If character is more than `8*fONE` (8 world units) above floor, descend by `8*fONE` per tick rather than snapping. If gap exceeds `32*fONE`, enter `CHRMOTION_STATE_FALLDOWN`. On landing, if `FallHeight > 200*fONE`, trigger `CHRMOTION_STATE_FALLDAMAGE`, else `CHRMOTION_STATE_FALLSTAND`.

3. **Non-zero step**: Invoke `Priston::World::Stage::CheckNextMove()` on `lpStage` (single-stage path) or up to two stages `smGameStage[0]` and `smGameStage[1]`. The two slots have different result assignments and a strict 8-unit height comparison; section 12 specifies their selection order. Update `pX`, `pZ`, `pY` from the selected `MovePosi` when movement succeeds.

4. **Fall handling after move**: Same 8-unit step-down per tick if gap > 8, or snap if ≤ 8.

5. **Field transition**: If `OnStageField` changed, update `OnStageFieldState` and call `SetMotionFromCode()` to refresh animation (e.g., switching between dungeon and outdoor may change available animations).

Source: `src/game/actors/character.cpp:1948-2128`

---

## 5. Stage Collision: `CheckNextMove()`

**Signature** (`src/game/world/Stage.cpp`):
```cpp
int Priston::World::Stage::CheckNextMove(
    POINT3D *Posi,      // current position (fixed-point)
    POINT3D *Angle,     // current orientation
    POINT3D *MovePosi,  // output: accepted destination position
    int dist,           // movement distance (fixed-point)
    int ObjWidth,       // character collision width (fixed-point)
    int ObjHeight,      // character collision height (fixed-point)
    OccupancyQuery occupied = nullptr // true result means destination occupied
)
```

Returns: `0` (blocked), `1` (primary direction accepted), `2` or `3` (side-deflected, see below).

### Spatial partitioning

`Stage::MakeAreaFaceList` builds an instance-owned candidate vector from the
256 by 256 toroidal cell grid. Each cell spans 64 world units (`64*fONE` Q8
units); stored triangle indices are native 64-bit values. Candidate order follows
X then Z cell traversal and source face order within each cell. Per-instance
epochs suppress duplicates. There is no 1000-face truncation. Movement queries
use a `±64` world-unit XZ window, visiting every cell it touches, and a vertical half-span of
`ObjHeight+16384*fONE`; any vertex strictly inside the vertical band admits a
face. The detailed grid construction and query formulas are in
[stage and map system](../engine/stage-and-map-system.md).

### Three-direction probe

`CheckNextMove` probes **three heading variants** (ccnt=0,1,2):
- `ccnt=0`: Primary heading (`Angle.y`)
- `ccnt=1`: `Angle.y - 768` (67.5° left)
- `ccnt=2`: `Angle.y + 768` (67.5° right)

If ccnt=1 or ccnt=2 succeeds, the character deflects around an obstacle (returns 2 or 3). After ccnt=0 fails, `dist` is halved (`dist >>= 1`) before trying the side angles. Source: `src/game/world/Stage.cpp`

### Segment line probes: `MovementLines()`

For each heading variant, `MovementLines()` (`src/game/world/Stage.cpp`) generates the four source movement probes:
- Two forward lines at heights `PosiMinY=12*fONE` and `PosiMaxY=ObjHeight-(ObjHeight>>2)`
- Two horizontal lines at the same y-levels spanning `±(ObjWidth>>2)` sideways

The center endpoint `ep` at distance `dist` is used for floor-height lookup.
The forward wall probes extend to `dist+12*fONE`.

### Floor height acceptance

For each candidate face:
- Face must be solid: native `material.surfaceFlags & smLib3d::SurfaceSolid` (`0x01`), preserving the source `MeshState` bit
- `GetPolyHeight(face, ep.x, ep.z)` computes interpolated y at the projected destination
- Accept if: `he != CLIP_OUT` AND `he - ep.y < Stage::stepHeight` (default `10*fONE`; server initialization sets `20*fONE`)

### Wall blocking: `GetTriangleImact()`

If a candidate floor height is found, each face is checked for line-segment intersection via `GetTriangleImact()` (`src/game/world/Stage.cpp`). If any wall-type face intersects any of the 4 probe segments (`cnt2 == -1`), the move in that direction is blocked.

### Water detection

Non-solid faces with `material.surfaceFlags & SurfaceWater` (`0x10000`), or
of a classic (Priston) material with `1-material.baseColor.w > 0.1`, contribute
to the maximum water height. GLB materials are water only when authored so
(see the [GLB authoring guide](../engine/glb-authoring.md#8-surface-semantics-collision-water-ice-draw-order)). Each ready movement query resets `Stage::WaterHeight()` to
`noHeight=-32767`, then updates it when a floor is available, before wall and
occupancy rejection. Water can therefore be present even on a failed query.
The two-slot actor path reads water only after that slot succeeds; this occurs
before that slot's level-limit check, preserving the original order.

### Ice surface flag

`sMATS_SCRIPT_CHECK_ICE = 0x8000` (`smRead3d.h` (removed; now `src/smLib3d/include/smLib3d/Asset.h`)) marks ice-floor faces; projected to `CollisionFace::ice` and queried by `Stage::CheckFaceIceFoot` but the behavior (slip effect) is outside the scope of the core move path.

---

## 6. Character-vs-Character Overlap

`CheckOtherPlayPosi(pX, pY, pZ)` is called after each move step (`src/game/actors/character.cpp:4187-4217` for players, `5111-5133` for monsters). If another character occupies the same tile:

1. If `OverLapPosi` is not yet set, revert `pX/pZ` to `OldPos` and retry with `OverLapPosi=TRUE` and `OverLapPosi2=FALSE` — this is a passthrough retry with overlap flags.
2. If still blocked, set `OverLapPosi=TRUE` and `OverLapPosi2=FALSE`: the character is glued (cannot advance).
3. If the collision check passes, set `OverLapPosi=FALSE` and `OverLapPosi2=TRUE`: the character can pass through (phased).

`ActorMovement.cpp` supplies a noncapturing predicate that calls the existing
`CheckOtherPlayPosi(x,y,z)` only when `OverLapPosi2` is true. A null predicate
preserves the no-overlap-query path. With a predicate, `CheckNextMove` requires
`ccnt>0` and an unoccupied destination: the primary direction is neither checked
nor accepted in this mode. Do not replace this with an unconditional occupancy
check on all three directions; that changes movement behavior.

When two player characters collide (`smCHAR_STATE_USER`), `OpenEachPlayer()` is called to initiate the "each" trade/interact UI (`src/game/actors/character.cpp:4194-4206`).

---

## 7. `SetTargetPosi()` and Monster Path Updates

**`smCHAR::SetTargetPosi(int x, int z)`** (`src/game/actors/character.cpp:1882`):
- Sets `tx = x << FLOATNS`, `tz = z << FLOATNS`
- Sets `MoveFlag = TRUE`
- Computes `Angle.y = GetRadian2D(pX, pZ, tx, tz)` to face the target
- Sets motion state to WALK or RUN based on `MoveMode`

**`smCHAR::SetTargetPosi2(int x, int z)`** (`src/game/actors/character.cpp:1901`):
- Same angle calculation but does NOT set `MoveFlag` (used for mid-chase steering without interrupting current motion state)

`GetRadian2D()` (`src/core/GameMath.cpp`) uses octant decomposition with fixed-point atan approximation to return an angle in `[0, ANGLE_360)`. It operates on integer coordinates (no fixed-point shift needed for the ratio).

`GetMoveLocation(x, y, z, AngX, AngY, AngZ)` (`src/core/GameMath.cpp`) computes 3D rotation of offset (x,y,z) by the Euler angles and stores result in globals `GeoResult_X/Y/Z`. Used internally by `MovementLines` and by particle/dust effects during movement.

---

## 8. `PlayBuff` Ring Buffer and Client Prediction

### Ring buffer

`smCHAR::PlayBuff[PLAYBUFF_SIZE]` (`PLAYBUFF_SIZE=256`, mask `PLAYBUFF_MASK=255`) is a ring buffer of position snapshots. Each entry is a `smPLAYBUFF` struct (`src/network/protocol/smPacket.h:1741`):

```cpp
struct smPLAYBUFF {
    int    x, y, z;         // fixed-point position
    DWORD  frame;           // animation frame (packed with MotionSelectFrame)
    short  angle[4];        // [0]=AngX [1]=AngY [2]=AngZ [3]=action code
    short  wStickItems[4];  // equipped item indices
    DWORD  dwTargetSerial;  // current attack target's serial
};
```

`SavePlayBuff()` (`src/game/actors/character.cpp:2487`) increments `PlayBuffCnt`, writes current state. Called every tick during movement and combat (ActionPattern 0) for the local player. `SavePlayBuff2()` (`src/game/actors/character.cpp:2514`) is the same except it prefers `lpTargetChar->dwObjectSerial` over `chrAttackTarget` — used during NPC/monster combat.

### Playback on remote clients

When `RecvPlayData()` receives `smTRANSCODE_PLAYDATA2` or `PLAYDATA3`, it calls `MakePlayBuffFromRecvData()` to interpolate intermediate frames between two received `smPLAYBUFF` snapshots and fill the buffer. The remote character then steps through the buffer each tick (ActionPattern 99 or similar). Source: `src/game/actors/character.cpp:10306-10328`

---

## 9. Position Packet Flow (Client → Server → Broadcast)

### Client sends position (TRANS_PLAYPOS)

`rsTRANS_SERVER::SendPlayData(smCHAR *lpChar)` (`src/network/dispatch/netplay.cpp:4442`) constructs and sends a `TRANS_PLAYPOS` packet (`smTRANSCODE_POSITION`, `src/network/protocol/smPacket.h:778`):

```cpp
struct TRANS_PLAYPOS {
    int      size, code;      // code = smTRANSCODE_POSITION
    rsPLAYPOS rsPlayPos;      // Area (field code), x, y, z
    int      Hp[2];           // current HP, max HP
};
```

**Optimization**: Every other call (`TransPlayPosCount & 1 == 0`) checks if the character has moved less than `16 * 16 * 16` fixed-point units (squared distance) from the previous send. If so, and if HP > 0, skip the send. Source: `src/network/dispatch/netplay.cpp:4451-4460`

The send also goes to `smWsockExtendServer` (the secondary zone server) and any active area server sockets.

`SendPlayDataToServer()` (`src/network/dispatch/netplay.cpp:5892`) is the outward-facing wrapper; it calls `rsMainServer.SendPlayData(lpCurPlayer)` when connected to a game server.

### Server receives position (smTRANSCODE_POSITION)

Handler at `src/server/OnSever.cpp:21171`:
```cpp
memcpy(&lpPlayInfo->Position, &lpTransPlayPos->rsPlayPos, sizeof(rsPLAYPOS));
lpPlayInfo->smCharInfo.Life[0] = lpTransPlayPos->Hp[0];
lpPlayInfo->smCharInfo.Life[1] = lpTransPlayPos->Hp[1];
```

**Sanity check**: If `Hp[0] < 0` OR `Hp[0] > 2*Hp[1]` (HP reports more than twice max, compared in 64 bits), `DisconnectUser()` is called (`src/server/OnSever.cpp:21209-21210`).

**Timeout check**: If no `smTRANSCODE_POSITION` or motion packet has been received for `4 * 60 * 1000` ms (4 minutes), `DisconnectUser()` is called (`src/server/OnSever.cpp:21199-21203`). Updated via `lpPlayInfo->dwRecvTimePlayBuff`.

The server stores the position in `rsPLAYINFO::Position` (type `rsPLAYPOS`, `src/network/protocol/smPacket.h:769`) and uses it for combat range checks, spawn proximity, party XP range, and broadcasting to nearby clients.

### Client-to-client motion relay (P2P)

For nearby players within `DIST_TRANSLEVEL_HIGH` or lower, clients send motion data directly P2P via `smCHAR::SendPlayData(smCHAR *player)` (`src/game/actors/character.cpp:~10480-10588`). The update interval scales with distance:

| `TransLevel` | Distance threshold | `TransMinCnt` (ticks) | Notes |
|---|---|---|---|
| 0 | `< DIST_TRANSLEVEL_HIGH` (`0x48000`) | 8 | Very close, send nearly every tick |
| 1 | `< DIST_TRANSLEVEL_MID` (`0x120000`) | `PLAYCOUNT_PER_SECOND` (70) | ~1 second |
| 2 | `< DIST_TRANSLEVEL_LOW` (`0x320000`) | `70 * 5` = 350 | ~5 seconds |
| 3 | Beyond LOW | `70 * 15` = 1050 | ~15 seconds |

Source: `src/game/actors/character.cpp:9460-9483`

At `TransLevel <= 1`, the `smPLAYDATA2` / `smPLAYDATA3` packets (containing two or three `smPLAYBUFF` keyframes with the number of buffer steps between them) are sent. At `TransLevel > 1`, only the compact `smPLAYDATA` packet (single snapshot, x/y/z/angle/frame) is sent. Source: `src/game/actors/character.cpp:10515-10585`

### OVER_TRANS_TIME (server inactivity detection)

`OVER_TRANS_TIME = 1500` ms (`src/server/OnSever.cpp:704`). Players not sending data for this interval are considered offline for nearby-player broadcast purposes. If a socket has not received any data for 4 seconds, a timeout check occurs; at 9 seconds, disconnection.

---

## 10. Field Gates and Warp Gate Transitions

### Field gate (seamless transition): `PlayNearGateField()`

Every `(FieldCheckCount & 0x3F) == 0` ticks (≈ every 64 game ticks, ~0.9 seconds), `FieldMain()` calls `PlayNearGateField()` (`src/game/world/field.cpp:1900`). This scans the `FieldGate[]` list of both active stage fields (`StageField[0]`, `StageField[1]`) and checks whether the player is within `DIST_TRANSLEVEL_CONNECT` (`0x120000`, commented as `(64*12)^2 * 2`) and `abs(dx) < 16384` world units of a gate point.

If a unique adjacent field is found near the player (but not already loaded), it is loaded via `LoadStageFromField()` into the secondary stage slot. This allows the engine to hold **two overlapping stage meshes** simultaneously (`smGameStage[0]` and `smGameStage[1]`), enabling collision queries that span field boundaries (`src/game/actors/character.cpp:2047-2086`).

Fields can define multiple `FieldGate` entries (`FILED_GATE_MAX=12` gates per field, defined at `src/game/world/field.h:1`). Each gate holds a raw world position in non-fixed-point units (stored in the `sFGATE` struct, `x/z/y` are integers). The AddGate calls at e.g. `src/game/world/field.cpp:106` do NOT shift by `FLOATNS`; gate coordinates are stored as world integers and compared against `(pX>>FLOATNS)` etc.

### Warp gate (teleport): `sFIELD::CheckWarpGate()`

Called every game frame from `PlayMain()` (`src/app/playmain.cpp:3231`):
```cpp
StageField[lpCurPlayer->OnStageField]->CheckWarpGate(lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ);
```

`CheckWarpGate()` (`src/game/world/field.cpp:203`) iterates `WarpGate[]` (up to `FILED_GATE_MAX=12`) for the active field:

1. **3-second cooldown**: `dwWarpDelayTime + 3000 > dwPlayTime` → skip (`src/game/world/field.cpp:210-212`)
2. Distance check: `dist = dx*dx + dz*dz < ddist * ddist` where `ddist = sWARPGATE.size >> FLOATNS`; also `abs(dx) < 1024` and `abs(dz) < 1024` world units (hard sanity cap)
3. **Level restriction**: `sWARPGATE.LimitLevel <= lpCurPlayer->smCharInfo.Level` (the highest entry level among the gate's exits' fields, set by `InitField`)
4. **Height check**: `dy = abs(y - lpWarpGate->y) < lpWarpGate->height` (in fixed-point — gate y, height, size are all stored `<< FLOATNS`, see `src/game/world/field.cpp:161-165`)
5. **Special effects (SpecialEffect flag)**:
   - `SpecialEffect == 0`: Immediate random-gate teleport, set `RestartPlayCount = 700` (~10 second spawn-freeze)
   - `SpecialEffect == 1`: Plays a warp animation effect (`EFFECT_RETURN1`) and sets a 1-second delay before warping
   - `SpecialEffect == 2`: Invokes `cSinWarpGate.SerchUseWarpGate()` (instanced dungeon portal logic)

On successful warp:
- A random exit gate `OutGate[rand() % OutGateCount]` is chosen
- `LoadStageFromField(OutGate[rnd].lpsField, this)` loads the destination stage
- Player position set to `OutGate[rnd].x/y/z` (fixed-point, stored `<< FLOATNS`)
- `MoveFlag = 0`, all mouse buttons cleared
- `dwWarpDelayTime = dwPlayTime` (starts cooldown)

### `sWARPGATE` structure (`src/game/world/field.h:14-21`)

```cpp
struct sWARPGATE {
    int   x, z, y;                    // gate center in fixed-point
    int   height, size;               // height and radius in fixed-point
    sFGATE OutGate[FILED_GATE_MAX];   // up to 12 exit points
    int   OutGateCount;
    int   LimitLevel;                 // minimum player level
    int   SpecialEffect;              // 0=instant, 1=delayed, 2=instanced
};
```

### Wing warp (return wing items)

`WingWarpGate_Field(int dwFieldCode)` (`src/game/world/field.cpp:2167`) is a player-triggered warp using return wings. It checks `dist > DIST_TRANSLEVEL_LOW` from the last warp-gate entrance position (`lpLastWarpField->PosWarpOut`) and rejects if too far. Source: `src/game/world/field.cpp:2184`

### Field start points and login spawn

`sFIELD::GetStartPoint()` (`src/game/world/field.cpp:338`) finds the nearest start point to a requested (x,z) using integer arithmetic (start point coordinates stored in `POINT` as raw world-unit integers, shifted by FLOATNS on comparison). `CheckStartPoint()` (`src/game/world/field.cpp:377`) verifies a position is within `24*fONE` world-units of a start point.

---

## 11. Frame Rate Control and Client-Side Speed-Hack Detection

### Target frame rate

`src/app/WinMain.cpp:1967`: `#define FPS_TIME (1000/70)` = 14 ms per frame  
`src/app/WinMain.cpp:1970`: `int fps = 70`

The game loop (`PlayD3D()` in `src/app/WinMain.cpp`) uses `SimulationTicks` (`TickSchedule`, `src/presentation/actors/ActorInterpolation.h`) to fire one simulation step every 14 ms of `steady_clock`. If the real clock falls behind by more than 5 seconds the schedule starts over to prevent catch-up flooding.

PLAYCOUNT_PER_SECOND is also defined as `70` (`src/game/actors/character.h:12`), confirming the tick rate assumption.

### Client-side wall-clock check

At `src/app/WinMain.cpp:2327-2335`:
```cpp
if (dwTime < dwLastPlayTime && dwLastOverSpeedCount > 1000) {
    SendSetHackUser2(1200, dwLastPlayTime - dwTime);  // report to server
    dwLastOverSpeedCount = 0;
}
```
If the system clock goes backward (possible with certain speed tools) for more than 1000 accumulated ticks, a hack report (code 1200) is sent to the server. The `dwLastOverSpeedCount` increments every loop iteration; it is reset on each backward-clock event and on `SendSetHackUser`.

This is a **client-side self-report** and is not authoritative; a compromised client would simply not call this path.

### Server timeout disconnection (passive anti-speed-hack)

`OVER_TRANS_TIME = 1500` ms ensures a player sending position packets too slowly (or not at all) is treated as absent for nearby-player lists. At 4 seconds without position packet, timeout disconnect is triggered (`src/server/OnSever.cpp:21199-21210`).

The server has **no geometric speed-hack check** (no comparison of position delta vs elapsed time to cap movement distance). The server trusts the client-reported position from `TRANS_PLAYPOS` entirely, storing it as-is. The only position-related disconnect logic is the HP sanity check (`Hp[0] < 0 || Hp[0] > Hp[1]*2`).

> **UNVERIFIED**: It is possible that the area server or zone server performs additional cross-checks not visible in this codebase. Checked `src/server/OnSever.cpp` around `smTRANSCODE_POSITION` (line 21171) and `src/network/transport/AreaServer.cpp` but no distance delta validation was found.

---

## 12. `smGameStage[2]` Dual-Stage System

Two `Priston::World::Stage*` pointers (`smGameStage[0]`, `smGameStage[1]`,
declared in `src/app/playmain.cpp`) hold at most two field stages. The shared
`ActorMovement.cpp` keeps the following evaluation order:

1. Try `lpStage` first. If it succeeds, use its destination directly.
2. Otherwise initialize both `MovLevel` values to zero and query slot zero.
   Its full `CheckNextMove` result is assigned to `MovLevel[0]`. On success,
   copy non-sentinel water, then apply `StageField[0]->LimitLevel`. An allowed
   hit selects slot zero and saves its destination height in `he`.
3. Query slot one. The source expression assigns the boolean comparison
   `CheckNextMove(...)>0` to `MovLevel[1]`, not the complete return code.
   On success, copy water, then apply its level limit. If slot zero succeeded
   and `abs(he-MovePosi.y)<8*fONE`, select slot one only when
   `MovLevel[0]>MovLevel[1]`. Otherwise select it only when `he<MovePosi.y`.
4. Apply the existing fall/landing and field-motion state transitions.

The different assignment parentheses in the two slot conditions and the strict
8-unit comparison are part of the current game behavior. This is not a generic
"choose the highest priority or highest floor" algorithm.

---

## 13. Falling and Gravity

Fall detection is in `MoveAngle2()`:

- **Step-down**: If `pY - y > 8*fONE` (more than 8 world units above floor), the character descends `8*fONE` per tick (not instant snap). This creates a smooth descent at 8 units/tick.
- **Fall animation**: If `pY - y > 32*fONE` AND not already falling: `FallHeight = pY - y; SetMotionFromCode(CHRMOTION_STATE_FALLDOWN);`
- **Landing**: On frame where `pY - y <= 8*fONE`:
  - If `FallHeight > 200*fONE` (>200 world units): `CHRMOTION_STATE_FALLDAMAGE` (fall damage)
  - Otherwise: `CHRMOTION_STATE_FALLSTAND` (normal landing)

`PHeight` tracks the last known floor y (`src/game/actors/character.h:407`). When `PHeight < y` (floor has risen above tracked floor — e.g. walking up a slope from below), only floor-snapping occurs without movement, handled in the `step==0 || PHeight<y` branch of `MoveAngle2`.

---

## 14. Edge Cases and Gotchas

1. **`CLIP_OUT = -32767`**: The sentinel value returned by `GetFloorHeight()` when no floor polygon is found under the character. On receiving `CLIP_OUT`, `y` is set to `-80*fONE` (fall into the void). Any system that reads `he` must check `he != CLIP_OUT` before using it.

2. **Collision scratch and concurrency**: Candidate storage is an instance-owned vector with native indices, not a 1000-face array. A stage's queries run on the game thread; shared `GeoResult_*` math and mutable query scratch do not support concurrent queries on the same stage.

3. **Dual-stage selection**: The exact slot order, boolean assignment to `MovLevel[1]`, level checks and strict height comparisons are described in section 12. Do not normalize the two assignment expressions during a model/rendering migration.

4. **Over-encumbered walk**: Exceeding `Weight[1]` (max carry weight) forces `MoveMode=0` (walk) permanently regardless of the toggle key state (`src/game/actors/character.cpp:4140`). No speed penalty beyond this is applied at the movement level; stamina depletion (`Stamina[0]==0`) also forces walk.

5. **Village vs field walk speed**: In `FIELD_STATE_VILLAGE` (`0x100`), walk speed is `MoveAngle2(MoveSpeed)` (full); in all other field states, walk speed is `MoveAngle2((MoveSpeed*180)>>8)` (~70%). This creates a notable speed difference between towns and combat areas. Source: `src/game/actors/character.cpp:4148-4151`

6. **MoveFlag and MoveCnt**: `MoveFlag=TRUE` initiates movement; `MoveCnt` is a countdown (set on automated moves like NPC approach). When `MoveCnt` reaches 0, `MoveFlag` is cleared. Source: `src/game/actors/character.h:427-428`

7. **Warp cooldown reset**: After a warp, `dwWarpDelayTime = dwPlayTime` starts a 3000 ms cooldown before `CheckWarpGate` will trigger again (`src/game/world/field.cpp:297`, guard at `src/game/world/field.cpp:210-212`). The `RestartPlayCount = 700` (≈10-second timer) prevents spawn mechanics for ~700 ticks after an instant warp.

8. **Remote player position trust**: The client unconditionally accepts `pX/pY/pZ` from `smTRANSCODE_PLAYDATA1` packets from other clients without geometric bounds checking (`src/game/actors/character.cpp:10286-10288`). Sanitization is limited to the HP check on position packets (server side only).

9. **FrameStep cap at MoveSpeed=350**: `(80*350)/300 = 93` max frame step for walk animation. Speed items that push `MoveSpeed` above 350 do not further accelerate animation but still accelerate the physical step (`MoveAngle2` receives the unbuffered `MoveSpeed`). Source: `src/game/actors/character.cpp:4281-4287`

10. **`DontMoveFlag`**: Server-side flag set on static enemies (castle doors, vampire machines). When set, `MoveAngle2()` returns immediately without any position change — not even height correction. Source: `src/game/actors/character.cpp:1976-1977`, field `src/game/actors/character.h:691`

---

## 15. Summary of Key Constants

| Constant | Value | Meaning |
|---|---|---|
| `fONE` | 256 | Fixed-point scale (1 world unit) |
| `FLOATNS` | 8 | Fixed-point shift bits |
| `ANGLE_360` | 4096 | Full circle in angle units |
| `ANGCLIP` | 4095 | Angle bitmask |
| `CLIP_OUT` | -32767 | "No floor found" sentinel |
| `SizeMAPCELL` | 64 | Spatial grid cell size in world units |
| `Stage::stepHeight` | Client `10*fONE`, server `20*fONE` | Strict maximum step-up threshold |
| `PLAYCOUNT_PER_SECOND` | 70 | Game ticks per second |
| `FPS_TIME` | `1000/70` ≈ 14 ms | Frame period |
| `SERVER_CHAR_SKIP` | 4 | Server monster move units/tick (pre-fONE) |
| `SERVER_CHAR_FRAME_STEP` | 320 | Server monster animation step/tick |
| `PLAYBUFF_SIZE` | 256 | PlayBuff ring buffer size |
| `FILED_GATE_MAX` | 12 | Max gates/warps per field |
| Collision query capacity | Signed-int face count | Instance-owned candidate vector; no 1000-face truncation |
| `OVER_TRANS_TIME` | 1500 ms | Server player-alive window |
| `DIST_TRANSLEVEL_CONNECT` | `0x120000` | Near-view threshold (squared, ~`(64*12)^2 * 2`) |
| `DIST_TRANSLEVEL_LOW` | `0x320000` | Far-view threshold (squared, ~`(64*20)^2 * 2`) |
| `TRANS_VIEW_LIMIT` | `64*64` = 4096 | Axis-aligned view limit (world units) |
