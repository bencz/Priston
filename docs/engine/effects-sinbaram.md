# SinBaRam Effect System

## Purpose

The `sinbaram` directory (~90 K LOC) is the client-only UI and visual-effects layer of Priston Tale. It contains every system that runs only on the game client: the 3-D effect and particle subsystems, the in-game HUD (inventory, skills, shop, trade), the premium-item manager, and character-status panels. The **effect subsystems** specifically covered in this document are the five renderer-level subsystems driven by `cSIN3D` (`sin3D.cpp`):

| Subsystem | Generation | Arrays | Max slots |
|---|---|---|---|
| `sinEffect` (legacy 2-D) | 2002-06 | `sinEffect[1000]` | 1 000 |
| `sinEffect2` / `cSINEFFECT2` | 2002-06 | `cSinEffect2[1000 + 1]` | 1 000 (+ overflow slot) |
| `AssaEffect` / `cASSAEFFECT` | 2002-11 | `cAssaEffect[5000 + 1]` | 5 000 (+ overflow slot) |
| `YameEffect` / `cYAMEEFFECT` | 2003-06 | `cYameEffect[5000]` | 5 000 |
| Interface particles (`sinParticle`) | — | `sINTER_EFFECT[300]` | 300 |

`AssaEffect` is the primary, highest-capacity system and is the one most heavily used by skill-effect and particle code. `YameEffect` is a refactored successor that uses separate per-concern structs but is effectively non-functional: `MainYameEffect` calls `cYameEffect[i]->Main()` (which is `cYAMEFACE::Main()` with all fade/animation logic commented out) and the movement dispatch call `MoveAssaEffect(cYameEffect[i])` is itself commented out. `sinEffect2` is the older system still used for status effects (stun, ice, boss aura). `sinEffect` is the oldest 2-D particle layer, still active for the legacy "Rage of Sinbaram" effect.

This document **does not** cover the non-effect sinbaram systems (inventory, shop, trade, quest, etc.) except where they call into or configure effects.

---

## Key Files

| Path | Role |
|---|---|
| `src/client/sinbaram/sin3D.cpp` | **Integration hub.** `cSIN3D` owns Init/Draw/Main/Close calls for all effect subsystems. Called from `sinMain.cpp`. |
| `src/client/sinbaram/sin3D.h` | `cSIN3D` class declaration; material handles for basic geometry. |
| `src/client/sinbaram/AssaEffect.h` | `cASSAEFFECT` (base), `cASSAFACE`, `cASSAMESH` class definitions; all movement-code `#define`s; free-function declarations. |
| `src/client/sinbaram/AssaEffect.cpp` | `InitAssaEffect`, `MainAssaEffect`, `DrawAssaEffect`, `MoveAssaEffect`, `SetAssaEffect`, helper functions. |
| `src/client/sinbaram/AssaUtil.h` | `cASSATrace` (trail ribbon), `AssaSearchTexture`, face-drawing helpers. |
| `src/client/sinbaram/AssaUtil.cpp` | Resource manager (`cASSARES[1000]`), all `AssaAddFace*` implementations, `AssaSearchObjPos`, `AssaSearchWeaponPos`, `AssaTestEffectImage`. |
| `src/client/sinbaram/AssaParticle7.h` | Declaration of `sinAssaParticle7Process`, `AssaParticle7_Hit`. |
| `src/client/sinbaram/AssaParticle7.cpp` | Implementation of particle-7 process and `AssaParticle7_Hit` factory — both are **dead code**: process is commented out in `MoveAssaEffect`; `AssaParticle7_Hit` is commented out in `sinAssaParticle7KeyDown` and has no other call sites. |
| `src/client/sinbaram/sinAssaParticle.h` | High-level particle factory declarations (`AssaParticle_*`). |
| `src/client/sinbaram/sinAssaParticle.cpp` | Particle factory implementations and per-frame `sinAssaParticleProcess`. |
| `src/client/sinbaram/sinAssaSkillEffect.h` | Per-skill effect launcher declarations (`sinSkillEffect_*`). |
| `src/client/sinbaram/sinAssaSkillEffect.cpp` | Per-skill effect launcher implementations; calls into `sinEffect2` and `AssaEffect`. |
| `src/client/sinbaram/AssaTestParticle.h` | `sinAssaParticleTestProcess`, `AssaParticle_TEST2` – test-only particle. |
| `src/client/sinbaram/AssaTestParticle.cpp` | Test particle implementation. |
| `src/client/sinbaram/YameEffect.h` | `cYAMEEFFECT`, `cYAMEFACE`, `cYAMEMESH`, sub-structs; declares `SetYameEffect`, `DrawYameEffect`, `MainYameEffect`, `MoveYameEffect`. |
| `src/client/sinbaram/YameEffect.cpp` | `InitYameEffect`, `DrawYameEffect`, `MainYameEffect`, `MoveYameEffect` (empty body), `SetYameEffect`; reuses `AssaUtil` helpers. |
| `src/client/sinbaram/sinEffect.h` | Legacy `sinEFFECT` struct, `sinEFFECT_ZDEPTH`, `sinEFFECT_PROCESS` declarations; type/state `#define`s. |
| `src/client/sinbaram/sinEffect.cpp` | `sinSetEffect`, `sinActiveEffect`, `sinDrawEffect`, `sinMoveEffect`. |
| `src/client/sinbaram/sinEffect2.h` | `cSINEFFECT2` class and movement-kind `#define`s; status-effect launchers. |
| `src/client/sinbaram/sinEffect2.cpp` | `InitEffect2`, `sinActiveEffect2`, `sinDrawEffect2`, `sinMoveEffect2`, effect factory functions. |
| `src/client/sinbaram/sinSkillEffect.h` | Per-class skill-effect declarations (Farina, HolyBody, MultiSpark, Agony, FireBolt, etc.). |
| `src/client/sinbaram/sinSkillEffect.cpp` | `sinInitSkillEffect`, per-skill effect launcher implementations; references `cSinEffect2`. |
| `src/client/sinbaram/sinPublicEffect.h` | Shared/environmental effect declarations (WideLine, BombParticle, Monster effects). |
| `src/client/sinbaram/sinPublicEffect.cpp` | `sinInitPublicEffect`; world and monster visual effects. |
| `src/client/sinbaram/sinParticle.h` | Interface particle (`sINTER_EFFECT`), aging/crafting animation structs. |
| `src/client/sinbaram/sinParticle.cpp` | Interface particle implementations: aging animation, smelting, crafting success. |
| `src/client/sinbaram/HaPremiumItem.h` | `cHaPremiumItem` class; premium-item buff icon management. |
| `src/client/sinbaram/HaPremiumItem.cpp` | `cHaPremiumItem::init/Main/Draw`; per-item visual buff timers. |
| `src/client/sinbaram/sinItem.h` | Item defines, `MAX_ITEM 1300`, inventory-position bitmasks. |
| `src/client/sinbaram/sinTable.h` | Accuracy lookup table data (`Accuracy_Table[][2]`), `#include`d by `sinSubMain.cpp`. |
| `src/client/sinbaram/sinLinkHeader.h` | Master header that `#include`s everything in sinbaram; used by all `.cpp` files in the directory. |
| `src/client/sinbaram/sinMain.cpp` | Top-level `sinInit/sinMain/sinDraw/sinClose`; calls `cSin3D.Init()` which chains all effect inits. |
| `bin/Client/SinBaRam.ini` | Data file: accuracy rate lookup table (developer reference only; not read at runtime). |

---

## Class Hierarchy and Data Structures

### cASSAEFFECT (base class)

Declared in `src/client/sinbaram/AssaEffect.h`. Every active effect in the `cAssaEffect[5000]` pool is an instance of a subclass.

**Constructor** (`src/presentation/effects/AssaEffect.h`): scalar/aggregate fields
have explicit defaults; the constructor allocates `new cASSATrace` for the trail
ribbon. Byte clearing the complete object is invalid because it owns an optional
native `smLib3d::Pose`. `InitAssaEffect` deletes and clears each pointer slot; it
does not clear the pool using the size of an effect instance.

Character-node attachments use a `smLib3d::Index` (missing = `NoIndex`) together
with `CharacterPose`, whose shared Model pins the selected skeleton. Effects
resolve cached nodes at their existing activation/`Start` boundary. In particular,
Piercing selects `Bip weapon01` only at `Time == 1`; later updates retain that
binding across character model replacement and sample the current character
frame/position. Resolving the name against the actor's new model every update
would change the lifetime contract.

`AssaSearchObjPos(character, pose, node, output[, length])` evaluates that pinned
pose through the actor's node-query overload and converts native Y-up world
coordinates to fixed-point output. `length` is a fixed-point offset along the
node's local vertical axis. Missing character, pose, output or node returns false
without changing output. `SearchObjLocalPos` subtracts actor translation after a
successful query. Historical trail queries use separate pose storage and do not
alter the body/head pose already prepared for rendering. Independent effect model
geometry still uses its own resource and animation path.

Independent meshes in `cASSAMESH`, Bomb Shot, Perforation, Metal Armor, Energy
Shield, Storm/Split Javelin, Shelltom Shot, Lizardfolk, Spirit Elemental, Flame
Brandish, Resurrection Shot, Dancing Sword and destination-driven mesh particles
use the base's shared
immutable `Mesh` resource, per-instance `MeshPose` and typed `MeshBlend`.
`AssaSearchModel` resolves the discovery registry's symbolic model/skeleton pair
and delegates to `HoEffectResManager`, so the zero-normal effect preparation
and model lifetime are shared with NewEffect controllers. `SetMesh` replaces
only that instance's resource and pose. `DrawMesh` evaluates its integer frame
at 4800 ticks/second and uses the existing native model transform/submission
path. The surrounding effect still owns its 70 Hz counters, offsets, fades,
visibility gates and depth/tint restoration. Rendering one instance cannot
advance another's pose or overwrite its blend. `UpdateMeshPose` also serves explicit particle-node queries in model-relative
coordinates. These queries add the effect's fixed-point translation after
converting the evaluated node translation by 256. Spirit Elemental/Resurrection
resolve their bones from the combined model, keeping each original frame advance,
wrap comparison and vertical offset. Flame Brandish evaluates all seven emitters
once per update and rejects an incomplete node set before starting particles.
Perforation retains its model
resource but its existing billboard path does not submit the mesh.

Dancing Sword retains four model-relative emitter positions independently of
its currently evaluated Pose. The attack-start branch samples the second sibling
but aims from the first sibling's previously captured position; evaluating every
node at the new frame before choosing that origin would change the trajectory.
End-of-update particle sampling refreshes the four caches. A successful draw also
refreshes them, removing the draw's world translation/attack offset first. Start
uses a valid frame-zero sample for initial emitters instead of serialized
uninitialized work matrices. Attack timing, speed modulation, state transitions
and damage requests remain in the original controller.

`cAssaTraceMeshDestParticle` owns its model pose and binds the named emitter at
Start. It increments by 80 game ticks, wraps when the current time reaches the
first clip's duration, and tests distance using its previous local emitter
position. Thorn Crawler and Snail retain the caller's 40000/50000 fixed-point
range adjustments and original destination mutation. Snail disables only mesh
submission; its animation still positions the particle. Both the node position
and the effect origin remain distinct throughout this path.

Yame has its own aggregate/scalar member initialization; its constructor must
not clear a polymorphic object with `sizeof(cASSAEFFECT)`. Yame mesh resource
lookup also uses `AssaSearchModel`. Its pre-existing mesh Main/Draw bodies remain
disabled; loading a native resource does not activate that unfinished renderer.

**Virtual methods**:
- `virtual void Main(){}` – per-tick logic (fade, animation frame, movement mode).
- `virtual void Draw(POINT3D *pPosi, POINT3D *pAngle){}` – issues render commands.

**Fields** (all declared at `src/client/sinbaram/AssaEffect.h:59–163`):

| Field | Type | Meaning |
|---|---|---|
| `MOVECODE` | `DWORD` | Bitmask of active movement modes (see Movement Codes below). |
| `MOVECODESUB` | `DWORD` | Secondary code when `MOVECODE` is overloaded (e.g., `ASSA_MOVE_RANDOM_ROTATE` also tests `MOVECODESUB & ASSA_CHAR_POSI`). |
| `CODE` | `DWORD` | Application-level effect identity (e.g., `ASSA_PARTICLE_WINDY`); used in `sinAssaParticleProcess` switch. |
| `Time` | `int` | Current tick (incremented each frame in `MainAssaEffect`; may start negative to defer activation). |
| `Max_Time` | `int` | Lifetime in ticks; when `Time >= Max_Time` the slot is `delete`d. |
| `Bone` | `int` | Nonzero: this effect is the bone-skeleton half of a bone/mesh pair; skipped by Z-sort in `DrawAssaEffect` and never rendered by that path. |
| `szFileName[128]` | `char[]` | Resource name used to load this effect (stored for `AssaGetAniFileMat`). |
| `Power` | `int` | Unused / application-specific scratch. |
| `Face` | `smFACE2D` | 2-D billboard descriptor (position, size, material index, transparency, RGBA). |
| `Mesh` | `shared_ptr<const HoEffectResMesh>` | Immutable independent model and image directory; shared by effects. |
| `MeshPose` | `optional<smLib3d::Pose>` | Mutable animation/placement owned by this effect instance. |
| `MeshBlend` | `Render::BlendMode` | Per-submission material blend override. |
| `Mat` | `int` | Material index override (rarely used directly). |
| `Obj` | `smLib3d::Index` | Optional character node, bound to the Model pinned by `CharacterPose`; missing is `NoIndex`. |
| `CharacterPose` | `std::optional<smLib3d::Pose>` | Per-effect character animation state and shared Model ownership. |
| `Index` | `int` | Slot index in `cAssaEffect[]`. |
| `ZDepth` | `int` | Computed depth for back-to-front sort. |
| `cAssaTrace` | `cASSATrace *` | Trail history list; used by `ASSAFACE_TRACE` draw mode. |
| `Posi` | `POINT3D` | World position (integer, `fONE`-scaled). |
| `Angle` | `POINT3D` | World orientation in `ANGCLIP` (4096 = 360°) units. |
| `TempPosi` | `POINT3D` | Used by gather/char-follow modes to store offset from target. |
| `TempAngle` | `POINT3D` | Angle scratch. |
| `StartPosi` | `POINT3D` | Origin for `AssaGetMoveLocation` spread effects. |
| `AddHeight` | `int` | Y offset applied on spawn; keeps effect above ground level. |
| `DesPosi` | `POINT3D` | Destination position (used by homing/gather codes). |
| `AniCount` | `int` | Current animation frame index. |
| `AniDelayTime` | `int` | Ticks between animation frame advances. |
| `AniMaxCount` | `int` | Total animation frames. |
| `AniMatIndex[10]` | `int[]` | Material indices for each animation frame. |
| `AniReverse` | `int` | 1 = forward, 2 = reverse (ping-pong). |
| `MoveSpeed` | `POINT3D` | Per-tick positional delta for `ASSA_MOVE`. |
| `MovePosi` | `POINT3D` | Accumulated movement offset from origin (char-follow mode). |
| `GatherSpeed` | `int` | Denominator for gather convergence step. |
| `Gravity` | `int` | Per-tick Y deceleration for `ASSA_MOVE_SPREAD`. |
| `RDistance` | `POINT3D` | Orbital radius vector for `ASSA_ROTATE`. |
| `RAngle` | `int` | Current orbital angle. |
| `RAngleSpeed` | `int` | Per-tick change to `RAngle`. |
| `RPosi` | `POINT3D` | Computed offset from orbit calculation (scratch). |
| `CenterPosi` | `POINT3D` | Orbit/gather center; set to `Posi` on spawn by `SetAssaEffect`. |
| `ARotate` | `POINT3D` | Accumulated angle-rotation state for `ASSA_ANGLE_ROTATE`. |
| `ARotateSpeed` | `POINT3D` | Per-tick angle-rotation speed. |
| `FACEY` | `int` | Roll angle for billboard rotation (degrees in `ANGCLIP` space). |
| `pChar` | `smCHAR *` | Owner character; used to follow a character's world position. |
| `desChar` | `smCHAR *` | Target character (for soul-sucker style beam effects). |
| `NotFadeIn` | `int` | 1 = skip the initial alpha ramp-up. |
| `NotFadeOut` | `int` | 1 = skip the final alpha ramp-down. |
| `MaxAlphaAmount` | `int` | If nonzero, caps maximum transparency instead of 255. |
| `AlphaAmount` | `float` | Per-tick alpha step (computed each frame). |
| `AlphaStartTime` | `int` | Tick count used for fade region boundary (25.5% of `Max_Time`). |
| `Color` | `sASSACOLOR` | RGBA color bias applied to `cASSAMESH` effects via `smRender.Color_*`. |
| `BackUpColor` | `sASSACOLOR` | Saved render color before applying `Color` (restored after draw). |
| `FACE_TYPE` | `int` | How the billboard is drawn; see Face-Type Constants below. |
| `ScalePosi` | `POINT3D` | Destination point for `ASSAFACE_SCALE` (line-strip billboard). |
| `ScaleSpeed` | `POINT3D` | Per-tick delta for `ScalePosi`. |
| `CenterFlag` | `int` | Passed to `AssaAddFace2DLine`; centers the strip between current and dest. |
| `CrashFlag` | `int` | Reserved for stage-collision detection. |
| `Size` | `sASSASIZE` | `{SameSize, w, h}` – current billboard width/height. |
| `ReSize` | `sASSASIZE` | Per-tick resize delta (computed once and cached). |
| `Type` | `int` | Effect shape hint (1 = `ASSATYPE_CIRCLE`). |
| `ActionIndex[10]` | `int[]` | Per-slot boolean flags used by process functions to select behaviour branches. |
| `ActionTime[10]` | `int[]` | Ticks at which to trigger each action. |
| `MOVECODE_List[10]` | `DWORD[]` | Sequence of movement codes to switch to at scheduled times. |
| `MOVECODE_Time[10]` | `int[]` | Tick at which to apply the matching `MOVECODE_List` entry. |
| `ZposiFlag` | `int` | If 1, the billboard is pushed 24 × `fONE` further from the camera to avoid Z-fighting (passed to `AssaAddFace2D`). |
| `Temp[10]` | `int[]` | General scratch integers used by process functions. |
| `fTemp[10]` | `float[]` | General scratch floats. |
| `MyPointerFlag` | `int` | Set to 1 when `pChar == lpCurPlayer`; used by `AssaReSetCharPointer` to reattach the effect if the local player pointer changes. |

### Subclasses of cASSAEFFECT

**`cASSAFACE`** (`src/client/sinbaram/AssaEffect.h:187`)
- Created by `SetAssaEffect` when the resource is `.bmp` or `.tga`.
- `Main()`: Runs fade-in/out alpha logic using `Face.Transparency`; advances animation frame via `AniMatIndex`. Calls `AssaReSetCharPointer()` at end.
- `Draw()`: Calls `AssaAddFace2D / AssaAddFaceWorld / AssaAddFace2DLine / AssaAddFaceTrace` based on `FACE_TYPE`; sets D3D render states (alpha blend `SRC*DST_INV`); calls `smRender.RenderD3D()`.

**`cASSAMESH`** (`src/client/sinbaram/AssaEffect.h:358`)
- Created by `SetAssaEffect` when the resource is `.ase`.
- `Main()`: Computes `Max_Time` from `AniMaxCount * AniDelayTime` if not set; runs fade-in/out by adjusting `Color.RGBA` (negative range = darkened; clamped at 0).
- `Draw()`: Backs up `smRender.Color_*`, applies `Color.RGBA`, calls `DrawMesh(AniCount * 160, ...)`, and restores the previous tint. The pose samples seconds at `AniCount / 30.0`.
- **Note:** When `Bone != 0`, the effect slot is created as `cASSAFACE` (not `cASSAMESH`) with `Bone=1`. It is excluded from `DrawAssaEffect`'s Z-sort loop (`src/client/sinbaram/AssaEffect.cpp:75`) and its `Draw()` is never called by any code path. This is confirmed dead rendering.

### cASSATrace

Declared in `src/client/sinbaram/AssaUtil.h:25`. A `std::list<POINT3D>` capped at `Length` (default 50) positions. The oldest entry is evicted when full. Used by `ASSAFACE_TRACE` mode to draw a ribbon effect from the accumulated history.

### sinEFFECT procedural geometry

The oldest `sinEffect` pool stores an immutable shared `ActorFrameMesh` in `Mesh`.
`sinCreateEffectObject` captures the creation-time `ObjectSize.x` and
`ObjectSize.z` as fixed-point half-extents, divided by `fONE` for renderer units.
Its four native Y-up vertices lie in the XZ plane, with indices
`0,1,2,2,1,3`, primary UVs spanning 0..1, a downward geometric normal and the
zero-normal Priston vertex light `(208,208,208,255)`. It retains the global
material's self-illumination and two-sided setup; the existing material decoder
owns translation to render state.

`sinDrawEffect` appends alive slots directly to the populated depth-array prefix
in pool order. Mesh depth comes from `ObjectPosi`; billboard depth comes from
`sinFace`. After the shared stable descending-depth sort, each entry's one-based
pool index selects the rendering kind, geometry, position and angle together.
The sorted-array offset is not an effect identity. Consistent indexing is required
for sparse pools and mixtures of meshes and billboards; neither a dead slot nor
another effect may supply the selected entry's geometry or rendering kind.
Camera setup remains per alive slot, and drawing clears the consumed depth entry.
The mesh yaw correction is `(-yaw + ANGLE_180) & ANGCLIP`. After
`BuildModelTransform`, the native local Z column is multiplied by four,
preserving the source model Y-axis stretch.
Geometry uses `RenderDevice::DrawMesh`; billboard rendering, sorting, movement,
fade counters and lifetime dispatch retain their existing paths. Expiry and
process cancellation assign an empty value to the slot so shared geometry is
released; byte-clearing `sinEFFECT` is invalid. The former `cSIN3D` startup load
of `Image/SinImage/Effect/test.ase` had no geometry consumer and is not part of
the Rage-of-Sinbaram effect's resource contract.

### cSINEFFECT2

Declared in `src/presentation/effects/sinEffect2.h`. The older per-effect class used for status effects. Has no virtual methods; dispatched by `MoveKind` in `sinMoveEffect2`. Key fields:

| Field | Type | Meaning |
|---|---|---|
| `CODE` | `DWORD` | Effect identity: `SIN_EFFECT_STUN`, `SIN_EFFECT_ICEVIGO`, `SIN_EFFECT_BOSSAURA`, etc. |
| `Time / Max_Time` | `int` | Lifetime tracking; `SIN_EFFECT_NO_TIME (0xFFFF0000)` = permanent. |
| `Flag` | `int` | 0 = slot free, nonzero = active. |
| `sinFace` | `smFACE2D` | 2-D billboard descriptor. |
| `Mesh / MeshPose` | shared const `HoEffectResMesh` / optional `smLib3d::Pose` | Immutable loaded geometry and an independent animation pose. |
| `Quad` | shared const `ActorFrameMesh` | Procedural geometry created by `sinCreateObject`; mutually exclusive with `Mesh`. |
| `pChar / DesChar` | `smCHAR *` | Owner and target character pointers. |
| `MoveKind` | `int` | Movement mode: `SIN_MOVE_ROTATE`, `SIN_MOVE_DOWN`, `SIN_MOVE_BOMB`, `SIN_MOVE_TORNADO`, `SIN_MOVE_SPARK`, `SIN_MOVE_LINE`, `SIN_EFFECT_LIGHT`, `SIN_MOVE_SONGPYEUN`. |
| `RotateDistance / RotateSpeed` | | Orbital radius and angular speed. |
| `Size` | `POINT` | Procedural quad half-extents in fixed world units, captured when `sinCreateObject` runs. Billboard dimensions are in `sinFace`. |
| `Color_A/R/G/B` | `int` | RGBA color offsets applied to `smRender`. |

`SetMesh` replaces the instance's loaded resource and pose and clears its quad.
`sinCreateObject` shares the quad builder in `sinEffect.cpp`, clears a previous
loaded model and publishes the replacement quad. Texture-animation changes to
`ObjMat` still rebuild geometry at the same ticks. Pool initialization, release,
expiry and cancellation use value assignment; effect copies share immutable
geometry but copy Pose state independently. `memset` and `memcpy` cannot be used
on these effect objects.

`sinDrawEffect2` excludes `BoneFlag` slots and `Time <= 0`, then uses the existing
two sorted passes: zero `sinFace.MatNum` selects meshes; nonzero selects billboards.
`Flag` is the active-slot discriminator, not the mesh/billboard discriminator.
Each pass appends matching entries directly to the populated prefix of
`sinEffect_Zdepth2`, without searching for an empty record. The full array is
cleared between passes and after drawing. Mesh depth comes from `Posi`; billboard
depth comes from `sinFace`. Camera setup still occurs for each active, positive-time,
non-bone slot before that pass's material discriminator is applied. In particular,
an eligible billboard still establishes the camera during an empty mesh pass.
The mesh root uses `Posi` and `RanderAngle`. Native animation evaluates clip zero
at `(AniCount * 160) / 4800.0` seconds without looping inside Pose; the existing
effect tick owns `AniTime`, `AniMax`, reverse direction and frame wrapping.
The rooted `Pose::Evaluate` overload applies placement and animation in one
hierarchy update. Models without animation only update the root and retain their
local pose; drawing does not advance the effect's animation counters.
Signed color offsets, conditional tint restoration and Begin/EndScene ordering
remain in the effect draw function. Missing geometry skips that draw and does
not cancel the effect's timers, movement or subsequent particle dispatch.

Boss aura, Sword Blast, the active Holy Body model, Vigor Spear and CHEESE.INI
model entries use `HoEffectResManager` with both material and shading policies
set to `Authored`. Healing uses authored materials with `ZeroNormals` and an
explicit HIALTEST skeleton dependency. Its hidden reservation slot still enters
the pool with `BoneFlag=1`, `Time=1`, `Max_Time=0`, and expires at the next active
tick; the visible model owns the combined skeleton instead of borrowing a raw
pointer from that slot. The visible Healing lifetime, frame counters and height
offset remain independent. These resource policies preserve vertex attributes;
they do not by themselves establish identical lighting to the removed object
renderer.

### cYAMEEFFECT

Declared in `src/client/sinbaram/YameEffect.h:100`. Mirrors `cASSAEFFECT` structurally but factors state into sub-structs:

| Sub-struct | Type | Contents |
|---|---|---|
| `Ani` | `sYAME_ANI` | `{Cnt, DelayTime, MaxCnt, MatIndex[10], Reverse}` |
| `Fade` | `sYAME_FADE` | `{FADE_CODE, MaxAlpha, NowAlpha, AlphaAmount, AlphaStartTime}` |
| `Rotate` | `sYAME_ROTATE` | `{RAngle, RAngleSpeed, RPosi, CenterPosi}` |
| `Angle_Rotate` | `sYAME_ANGLE_ROTATE` | `{ARotate, ARotateSpeed, FACEY}` |
| `Color` | `sYAME_COLOR` | `{r,g,b,a}` |
| `Scale` | `sYAME_SCALE` | `{ScalePosi, ScaleSpeed, CenterFlag}` |
| `BillBoard` | `sYAME_BILLBOARD` | `{FaceY, ZposiFlag}` |

**cYAMEFACE** (`src/client/sinbaram/YameEffect.h:186`): `Draw()` is fully implemented (identical render-state setup to `cASSAFACE::Draw()`). `Main()` compiles but all fade/animation code is commented out. The switch on `Fade.FADE_CODE` exists with four cases (`YAME_DEFAULT_FADE`, `YAME_SMOOTH_FADE`, `YAME_NOT_FADEIN`, `YAME_NOT_FADEOUT`) but every case body is either empty or a commented-out block (`src/client/sinbaram/YameEffect.h:202–224`). The face-position and size fields (`Face.x/y/z`, `Face.width/height`) ARE set from `Posi/w/h`, and `Fade.MaxAlpha` is defaulted to 255 if zero — so the face renders at full alpha with correct position/size.

**cYAMEMESH** (`src/client/sinbaram/YameEffect.h:387`): Both `Main()` and `Draw()` are entirely commented out — the mesh sub-type is non-functional.

**cYAMEEFFECT constructor** (`src/client/sinbaram/YameEffect.h:164`): calls `memset(this, 0, sizeof(cASSAEFFECT))` — this zeroes only `sizeof(cASSAEFFECT)` bytes. Because `cYAMEEFFECT` is larger than `cASSAEFFECT` (it has additional sub-struct fields `Ani`, `Fade`, `Rotate`, etc.), any `cYAMEEFFECT`-specific fields that fall beyond the first `sizeof(cASSAEFFECT)` bytes are **not** zeroed. This is a latent bug that leaves sub-struct padding/fields potentially uninitialized on object creation.

**Movement dispatch in YameEffect** (`src/client/sinbaram/YameEffect.cpp:106–107`):
```cpp
if(cYameEffect[i]->Time > 0 ) // -Time option
    //MoveAssaEffect(cYameEffect[i]);  // COMMENTED OUT
```
The call to `MoveAssaEffect` is commented out. `MoveYameEffect` is declared (`YameEffect.h:505`) and defined (`YameEffect.cpp:128`) but has an empty body and is never called. Therefore, YameEffect instances have no movement processing whatsoever — only `Main()` (position sync from Posi to Face) and rendering.

### cHaPremiumItem

Declared in `src/client/sinbaram/HaPremiumItem.h:81`. Manages up to `SINUPKEEPITEM_MAX` (13) active premium buff items displayed as icon overlays on the HUD.

**Key fields:**
- `UpKeepItemTGAImage[13]` – material handles loaded from `image\Sinimage\Premium\*.tga`.
- `UpKeepItem[13]` – `sUpKeepItem` structs holding visibility, position, alpha, timer info.
- `TelePortCore` – `sTelePortCore`; field/page selection for scroll-teleport UI.
- Per-item time fields: `m_ThirdEyesTime`, `m_ExpUpPotionTime`, `m_VampiricCuspidTime`, etc. — `DWORD` seconds-remaining values set from network messages.

**Key methods:**
- `init()`: loads TGA materials; sets up `UpKeepItem` display positions.
- `Main()`: called from `sinMain()` (`src/client/sinbaram/sinMain.cpp:116`); checks elapsed time on each buff, hides expired icons.
- `Draw() / DrawUp()`: renders buff icons at screen positions; `DrawUp()` uses `dsARRAY_TOP` layer.
- `UsePremiumItem(int kind)`: sends a network packet to activate the selected item.
- `SetUpKeepItem(kind, time, visible, id, percent, type)`: registers a new active buff icon.

The item enum `nsPremiumItem::_Item` maps kind indices 1–13 to logical item names (THIRD_EYES through STAMINA_REDUCE_P).

---

## Movement Codes (AssaEffect)

Defined in `src/client/sinbaram/AssaEffect.h:14–25`. These are ORed bitmask nibbles in `MOVECODE`:

| Constant | Value | Behaviour |
|---|---|---|
| `ASSA_ROTATE` | `0x0000000F` | Orbital rotation around `CenterPosi`; uses `RDistance`, `RAngle`, `RAngleSpeed`. |
| `ASSA_MOVE` | `0x000000F0` | Linear translation by `MoveSpeed` per tick. |
| `ASSA_ANGLE_ROTATE` | `0x00000F00` | Rotates the effect's `Angle` each tick by `ARotateSpeed`. |
| `ASSA_CHAR_POSI` | `0x0000F000` | Locks effect to `pChar`'s world position (`pX/pY/pZ + AddHeight`). |
| `ASSA_MOVE_ANGLE_SPEED` | `0x000F0000` | Moves along current `Angle` direction by `MoveSpeed.x` magnitude. |
| `ASSA_DECRESIZE` | `0x00F00000` | Shrinks `Size.w/h` by `ReSize` per tick. |
| `ASSA_INCRESIZE` | `0x0F000000` | Grows `Size.w/h` by `ReSize` per tick. |
| `ASSA_MOVE_GATHER` | `0xF0000000` | Converges toward `CenterPosi` by `TempPosi / GatherSpeed` per tick. |

Two special values share the upper nibble (causing aliasing — the code guards using explicit equality checks, not bit tests):

| Constant | Value | Behaviour |
|---|---|---|
| `ASSA_MOVE_SPREAD` | `0x70000000` | Per-tick outward spread using `RAngle`/`RAngleSpeed` plus `Gravity` Y-deceleration. |
| `ASSA_MOVE_RANDOM_ROTATE` | `0x70000001` | Ball-rotate: applies `RAngleSpeed` to `Angle.y`, then translates forward and optionally follows `pChar` (checked via `MOVECODESUB & ASSA_CHAR_POSI`). |

The comment "8 bits exceeded" at `src/client/sinbaram/AssaEffect.h:23` notes that `ASSA_MOVE_SPREAD` and `ASSA_MOVE_GATHER` share nibble `0x7` / `0xF`, so they cannot safely coexist in one `MOVECODE`.

Time-scheduled movement-code transitions: `MOVECODE_List[10]` / `MOVECODE_Time[10]` arrays let an effect switch its `MOVECODE` at specific ticks, processed in `sinAssaParticleProcess` at `src/client/sinbaram/sinAssaParticle.cpp:201–208`.

Note: When `MOVECODE == ASSA_MOVE_SPREAD` or `MOVECODE == ASSA_MOVE_RANDOM_ROTATE`, `MoveAssaEffect` handles them at the top with an early `return`, bypassing all bitmask integration. When `MOVECODE == ASSA_CHAR_POSI` (the exact value, not OR'd with anything), a special case near the bottom of `MoveAssaEffect` (`src/client/sinbaram/AssaEffect.cpp:318–330`) positions the effect relative to the character while preserving an initial offset stored in `TempPosi`.

---

## Face-Type Constants (AssaEffect)

| Constant | Value | Rendering call |
|---|---|---|
| `ASSAFACE_BILLBOARD` | 0 | `AssaAddFace2D(&Face, ZposiFlag, FACEY)` – camera-facing quad. |
| `ASSAFACE_WORLD` | 1 | `AssaAddFaceWorld(&Face, &Angle)` – world-oriented quad (ground decal). |
| `ASSAFACE_SCALE` | 2 | `AssaAddFace2DLine(&Face, &ScalePosi, CenterFlag)` – scaled line/ribbon to a local destination. |
| `ASSAFACE_TRACE` | 3 | `AssaAddFaceTrace(&Face, cAssaTrace)` – ribbon through all positions in `cASSATrace::TraceList`. |

`YameEffect` uses the identical values prefixed `YAMEFACE_*` but only `YAMEFACE_BILLBOARD` is active in `cYAMEFACE::Draw()`. The `YAMEFACE_WORLD`, `YAMEFACE_SCALE`, and `YAMEFACE_TRACE` branches exist in the switch statement but are commented out (`src/client/sinbaram/YameEffect.h:367–375`).

---

## Face and Angle Direction Constants

`src/client/sinbaram/AssaEffect.h:27–30`:

| Constant | Value | Meaning |
|---|---|---|
| `ASSA_ANG_CHAR` | 1 | Set angle from `pChar`'s facing direction (inverts `Angle.y`). |
| `ASSA_ANG_DESCHAR` | 2 | Set angle from `pChar` to `desChar` using 3-D radian; inverts `Angle.y`. |
| `ASSA_ANG_BONE` | 3 | Same as DESCHAR but stores raw Y (`GeoResult_Y`) without inversion. |

Fade direction constants (`src/client/sinbaram/AssaEffect.h:32–33`): `ASSAFADEOUT = 0`, `ASSAFADEIN = 1` (informational only; the actual fade logic checks `NotFadeIn`/`NotFadeOut` flags).

---

## Resource Manager (AssaUtil)

Declared in `src/presentation/effects/AssaUtil.h`, implemented in
`src/presentation/effects/AssaUtil.cpp`.

### cASSARES pool

`std::vector<cASSARES> AssaRes` holds at most `MAX_RES_BUFFER = 1000` entries,
each with an inline `int material`, `std::string resName` (file name, the
lookup key), `std::string resFullName` (directory prefix of the search pattern
plus the file name), `int type` and `BOOL LoadFlag`. Names and paths have no
length limit of their own: the former `char[64]`/`char[512]` fields, and the
`char[256]`/`char[64]`/`char[10]` scan temporaries, overflowed for long file
names or extensions. No native model is stored as a raw pointer in this
registry. Entries are appended in discovery order and never removed until a
reset, so the first case-insensitive name match is the same entry as before.

Type codes remain `TYPE_MAT = 100` (texture), `TYPE_ASE = 200` (model alias),
`TYPE_BONE = 300` (model alias with a skeleton dependency) and
`TYPE_BONE_ANI = 400` (skeleton-source alias). `LoadFlag` belongs to texture
loading; model-cache state belongs to `HoEffectResManager`.

`InitAssaRes()` and `CloseAssaRes()` clear the alias/material-index registry
and reserve its 1000 entries. They do not clear the global material table or the shared
model cache. Existing effects retain their shared models and poses. Texture
index pointers returned by the registry must not survive a registry reset.

`LoadAssaRes()` closes the previous registry, then recursively scans:

1. `image\Sinimage\AssaEffect\*.*`
2. `Effect\AssaEffect\*.*`

`LoadResFile(const std::string &pattern, bool aseExistFlag)` (declared in
`AssaUtil.h`) walks one `FindFirstFile` pattern in enumeration order. A
subdirectory other than `.`/`..` is scanned recursively at the point where it
is enumerated, with `aseExistFlag = ExistAseFile(subpattern)`. Only files whose
names are longer than four characters are considered. The extension is the
text after the last `.` that is not the first character; the scan stops for
the whole pattern once 1000 entries exist.

`.bmp`/`.tga` files become texture entries only in directories without ASE/SMD
models. Model discovery accepts `.ase`/`.smd`, normalizes the lookup extension
to `.ase` and suppresses duplicate model aliases case-insensitively. A file
whose first two characters are `b_` (case-insensitive) registers two
consecutive entries: the full name as TYPE_BONE_ANI, then the text after the
first `_` as TYPE_BONE. Both full paths still point to the `b_` source file; it
is decoded in geometry and skeleton roles. The pair is registered only when two
slots remain. Other models use TYPE_ASE. With `smConfig.DebugMode`, each
registered file is appended to `AssaLoadingFile.txt` and written alone to
`AssaErrorFile.txt` (deleted after a successful scan); a file that cannot be
opened is skipped.

With `_EFFECT_RES_LOADING_` and `HoEffectResLoadingFlag`, discovery preloads
textures through `CreateTextureMaterial`/`ReadTextures` and models through
`AssaSearchModel` after registering their aliases. Otherwise each typed lookup
loads lazily. The native loader resolves the `.ase` alias to its SMD source.

`AssaSearchTexture(const char*, int blendType)` searches names case-insensitively
and accepts only TYPE_MAT. It loads the material once, sets its `TwoSide` and
`BlendType` as before, and returns the address of the inline material index.
Missing names or non-texture entries return null. Billboard materials retain
their shared global-table behavior.

`AssaModelFiles(const char*, std::string&, std::string&)` clears both outputs
before lookup and accepts TYPE_ASE/TYPE_BONE. For TYPE_BONE it requires the
preceding TYPE_BONE_ANI entry and returns that entry's path as the skeleton.
`AssaSearchModel` delegates these paths to the existing `HoEffectResManager`
and returns a shared immutable resource; failure returns an empty reference.
Mesh blends and animation poses belong to individual effects, as detailed in
[the HoBaram resource contract](effects-hobaram.md#native-controller-mesh-resources).

### Face Rendering Helpers

All operate in camera space (world coords transformed via `smRender.mCamera`). Near-plane distance `SM_DIST_NEARZ = 16` (fixed-point `SMFLOAT_DIST_NEARZ = 16 << FLOATNS`); effects behind the near plane return `false` without rendering.

| Function | Signature | Description |
|---|---|---|
| `AssaAddFace2D` | `(smFACE2D*, ZPosiFlag, angle)` | Camera-facing billboard. If `ZPosiFlag=1`, pushes 24×`fONE` closer to camera. If `angle != 0`, rotates the four vertices in camera space. |
| `AssaAddFace2DLine` | `(smFACE2D*, localDestPos, centerFlag)` | Oriented ribbon from current position to `localDestPos`. If `centerFlag`, centers the strip. Width is `face->width / 2`. |
| `AssaAddFaceWorld` | `(smFACE2D*, inAngle)` | World-space flat quad. If `inAngle != NULL`, rotates around XYZ before camera transform. |
| `AssaAddFaceTrace` | `(smFACE2D*, cASSATrace*)` | Ribbon through `TraceList`; UV coordinates tile across segments; returns false if fewer than 2 positions. |
| `AssaSearchObjPos` | `(smCHAR*, smOBJ3D*, POINT3D*, [length])` | Evaluates bone hierarchy animation at current frame to retrieve world position of a specific bone object. |
| `AssaSearchWeaponPos` | `(smCHAR*, POINT3D*, u)` | Retrieves world position along the weapon (at parameter `u ∈ [0,1]`); uses `ShootingPosi` if `ShootingFlag` is set. |

---

## Control / Data Flow

### Initialization Sequence

```
HoLogin::Init()           src/client/HoBaram/HoLogin.cpp:431
  └─ InitAssaEffect()     src/client/sinbaram/AssaEffect.cpp:51
       ├─ InitAssaRes()   zeros AssaRes[]
       └─ LoadAssaRes()   walks Effect\AssaEffect\ and image\Sinimage\AssaEffect\

sinInit()                 src/client/sinbaram/sinMain.cpp:25
  └─ cSin3D.Init()        src/client/sinbaram/sin3D.cpp:32
       ├─ InitInterEffect()         sINTER_EFFECT[] zeroed
       ├─ InitEffect2()             cSINEFFECT2[] zeroed; hardcoded TGA loads
       ├─ sinInitSkillEffect()      hardcoded TGA loads for per-class skills
       ├─ sinInitPublicEffect()     hardcoded TGA loads for world/monster effects
       ├─ InitAssaEffect() (again)  (guarded by #define _ASSA_EFFECT_START_)
       └─ InitYameEffect()          all cYameEffect[] instances deleted and slots cleared
```

`InitAssaEffect` is called twice: once during login (`HoLogin::Init`) and again when the game world initializes (`cSin3D::Init`). The second call re-scans and re-populates the resource pool. This double-init is intentional — the login screen uses AssaEffect for its own particles (fire torches at `HoLogin.cpp:438–449`).

`HoOpening.cpp:1386` also calls `MainAssaEffect()` directly for the opening cinematic, independent of the normal game loop.

### Per-Frame Loop

```
cSIN3D::Main()            src/client/sinbaram/sin3D.cpp:114
  ├─ sinActiveEffect()    sinEffect.cpp  – legacy 2D particle tick
  ├─ sinActiveInterEffect() sinParticle.cpp – interface particle tick
  ├─ InterEffectAging2Process()
  ├─ sinActiveEffect2()   sinEffect2.cpp – cSINEFFECT2 tick
  ├─ MainAssaEffect()     AssaEffect.cpp:108
  │    └─ for each cAssaEffect[i]:
  │         cAssaEffect[i]->Time++
  │         cAssaEffect[i]->Main()      (cASSAFACE or cASSAMESH)
  │         if Time > 0: MoveAssaEffect(pEffect)
  │              sinAssaSkillEffectProcess(pEffect)
  │              sinAssaParticleProcess(pEffect)
  │              sinAssaParticleTestProcess(pEffect)
  │              [sinAssaParticle7Process – DISABLED, commented out]
  │              switch(FACE_TYPE): SCALE/TRACE updates
  │              switch(MOVECODE): positional integration
  │         if Time >= Max_Time: delete + NULL slot
  └─ MainYameEffect()     YameEffect.cpp:98
       └─ for each cYameEffect[i]:
            cYameEffect[i]->Time++
            cYameEffect[i]->Main()       (cYAMEFACE, position-to-Face sync only)
            [MoveAssaEffect call COMMENTED OUT]
            if Time >= Max_Time: delete + NULL slot

cSIN3D::Draw(x,y,z,ax,ay,az)   src/client/sinbaram/sin3D.cpp:86
  ├─ SetRenderState ZWRITEENABLE FALSE
  ├─ DrawAssaEffect(&Posi, &Angle)    AssaEffect.cpp:66
  │    ├─ Z-sort (stable depth sort sinEffect_Zdepth3[])
  │    └─ Draw() on each slot in depth order (back-to-front)
  ├─ sinDrawEffect(...)
  ├─ sinDrawEffect2(...)
  ├─ DrawYameEffect(&Posi, &Angle)    YameEffect.cpp:55
  │    ├─ Z-sort (stable depth sort sinEffect_Zdepth4[])
  │    └─ Draw() on each YameEffect slot (cYAMEFACE only; Bone!=0 excluded)
  ├─ cHelpPet.Draw(&Posi, &Angle)
  └─ SetRenderState ZWRITEENABLE TRUE
```

`sinSortEffectDepth` in `src/presentation/effects/sinEffect.cpp` is the shared
stable depth-ordering entry point for SinEffect, SinEffect2, Assa, Yame and
HoEffectMgr. The record's Index is opaque to sorting: SinBaRam callers store
one-based pool indices; HoEffectMgr stores zero-based slots.
Its historical signature accepts the **last occupied index**, so callers pass
`count - 1`; values at or below zero return without accessing the pointer.
The function retains descending signed `ZDepth` order and input order for equal
depths, independently of the stored `Index` values.

Queues of up to 64 entries use stable insertion sorting without scratch storage.
Larger queues use four stable 8-bit radix passes over the 32-bit key
`uint32_t(ZDepth) ^ 0x7fffffff`, mapping signed descending depths to unsigned
ascending keys. A byte with one occupied bucket requires no scatter; forward
scatter and alternating source/destination arrays preserve ties. A final copy
occurs only when the result remains in scratch after skipped passes. The
thread-local scratch vector grows to accommodate the largest queue seen on that
thread and retains its storage across families and frames. Subsequent calls
within that size allocate no memory; the scratch is released on thread exit.
Sorting touches only the occupied range and invokes no draw/update callbacks.

`DrawAssaEffect` resets its complete depth array after every pass. Effects with
`Bone != 0` are excluded from this queue and are not drawn by this entry point.
`DrawYameEffect` also appends eligible slots densely in pool order and clears
its complete array afterward; its per-eligible-slot camera setup and draw-time
owner visibility checks remain independent of Assa's camera preparation.

`src/presentation/effects/AssaEffect.cpp::DrawAssaEffect` builds its depth queue
sequentially in the existing `sinEffect_Zdepth3` storage. Eligible entries are
visited in pool-index order (`effect != nullptr`, `Bone == 0`, `Time > 0`). The
first eligible entry establishes the camera; later entries reuse that matrix.
An empty queue leaves the camera unchanged, including its explicit matrix-mask
behavior. Preparation does not call effect updates or spawn helpers.

The stable descending-depth sort retains pool order for equal depths. Character
`FlagShow` is checked at the original draw boundary, after sorting; it does not
change queue membership. Begin/EndScene and virtual Draw calls remain ordered,
and the complete scratch array is cleared at the end of the pass. This storage
is presentation-thread scratch, not an active simulation list: using it to drive
`MainAssaEffect` would change delayed effects and same-tick effect spawning.

### Effect Spawning

All effects are spawned through `SetAssaEffect` (`src/client/sinbaram/AssaEffect.cpp:348`):

```c
int SetAssaEffect(int MaxTime, char *FileName, smCHAR *pChar,
                  POINT3D *pPosi, int AddHeight=0, int BlendType=0);
```

- Scans `cAssaEffect[0..4999]` for the first null slot. A full pool yields the
  overflow slot (see below) instead of the former `FALSE`, which callers read as
  slot 0 and so reconfigured an unrelated live effect.
- Instantiates `cASSAFACE` (texture .bmp/.tga) or `cASSAMESH` (ASE mesh .ase) based on the text after the first `.` in `FileName` (read in place, with no length limit); the special name `"Bone"` creates a `cASSAFACE` placeholder with `Bone=1`.
- Copies `FileName` into the effect's `szFileName[128]`, truncating to 127 characters. `AssaGetAniFileMat` splits that stored name into prefix, one-digit frame index and extension using buffers of the same size.
- Calls `AssaSearchTexture(FileName, wBlendType)` for billboard textures; mesh instances use `AssaSearchModel` and capture their decoded blend in `SetMesh`.
- Copies `pChar`'s current position into `Posi` and `pPosi` (if non-null) overrides it.
- Sets `CenterPosi = Posi` (the initial position becomes the orbit/gather center).
- Sets `MyPointerFlag = 1` if `pChar == lpCurPlayer`.
- Returns the slot index; callers store it in the global `int Assa` and configure the effect through `cAssaEffect[Assa]->fieldName = value`.

Blend-type mapping (`src/client/sinbaram/AssaEffect.cpp:354–373`): 0 = `SMMAT_BLEND_LAMP`, 1 = `SMMAT_BLEND_ALPHA`, 2 = `SMMAT_BLEND_COLOR`, 3 = `SMMAT_BLEND_SHADOW`, 4 = `SMMAT_BLEND_ADDCOLOR`, 5 = `SMMAT_BLEND_INVSHADOW`.

**Stopping an effect early:** `StopAssaEffect(pEffect)` sets `pEffect->Time = pEffect->Max_Time`, causing deletion on the next `MainAssaEffect` tick (`src/client/sinbaram/AssaEffect.cpp:336`).

**Full pools and the overflow slot.** `cAssaEffect` and `cSinEffect2` carry one
slot beyond their capacity (`cASSAEFFECT_MAX`, `SIN_MAX_EFFECT2`). Every Main,
Draw, sort and code lookup still visits only `0..capacity-1`, so the extra slot
is never advanced or drawn. When no processed slot is free, `GetAssaEffect`,
`SetAssaEffect` and `sinSearchEmptyIndex` return the extra slot instead of −1.
The ~170 unchecked Assa call sites and the `sinEffect2`/`sinPublicEffect`
factories therefore construct, start and configure the new effect in bounds and
simply never run it. This is exactly what happened before, minus the writes
through index −1 into the preceding global. `cSinEffect2`'s extra slot is
value-reset before reuse. The previous Assa occupant is moved to a retained list
(other effects may hold it) that `InitAssaEffect` frees with the pool.

**Held effects.** `cASSAPARTSHOT` keeps a raw pointer to a second pooled effect
(`Effect`): the water shot reads its `Time`/`Max_Time` to stop, and Twist
Javelin moves it and shortens its life. `AssaHoldEffect`/`AssaReleaseEffect`
count such holders in `cASSAEFFECT::Holders`. When `MainAssaEffect` expires an
effect it removes it from the pool on the same tick as before and calls
`AssaRetireEffect`, which deletes it only when no holder remains; otherwise the
last release deletes it. A holder thus still observes the final `Time` and
position on the tick it did before, without reading freed memory.
`InitAssaEffect` retires every pooled and retained effect the same way.

### Character Pointer Validity

`AssaReSetCharPointer()` (`src/client/sinbaram/AssaEffect.cpp:631`, member method of `cASSAEFFECT`) guards against dangling `pChar` pointers:
- If `MyPointerFlag == 1` and `pChar != lpCurPlayer`, updates `pChar = lpCurPlayer` (handles reconnect/relog).
- If `pChar->Flag == 0` or the local player is dead (`sinGetLife()==0`), forces `Time = Max_Time` (kills effect).
- If the character has entered a village field (`StageField[...]->State == FIELD_STATE_VILLAGE`), also kills the effect (except `SKILL_HOLY_REFLECTION` and `ASSA_PARTICLE_UNIONCORE`).

Note: `cYAMEFACE::Main()` has `AssaReSetCharPointer()` in a commented-out block — YameEffect instances never call it, so dangling pChar pointers are not guarded in that system.

---

## Particle Factory Functions

Defined in `src/client/sinbaram/sinAssaParticle.h`, implemented in `src/client/sinbaram/sinAssaParticle.cpp`. Each function is a multi-effect spawner — it calls `SetAssaEffect` multiple times, configures each slot, and returns.

Representative factories:

| Function | Description |
|---|---|
| `AssaParticle_RisingParticle(pPosi, file, size, time, range, count, speedY)` | `count` upward-rising billboard particles in a random `range` cylinder. |
| `AssaParticle_Gather(pPosi, file, range, speed, num)` | `num` particles from `range` radius converging to `pPosi`. Uses `ASSA_MOVE_GATHER`. |
| `AssaParticle_BallLight_Rotate(pPosi, file, range, speed)` | Orbital billboard around `pPosi`. Uses `ASSA_ROTATE`. |
| `AssaParticle_SpecialHit(pPosi, Time)` | 25+ slots: flare streaks, expanding ring, glow pulse. (`src/client/sinbaram/sinAssaParticle.cpp:229`) |
| `AssaParticle_Piercing(pEffect)` | Continuous wave at `pEffect->Posi`; calls `g_NewParticleMgr.SetPos()` to update the HoBaram particle emitter in sync. |
| `AssaParticle_Char_Light(pChar, colorCode, time, maxAlpha, sizeW, sizeH)` | Halo billboard attached to a character via `ASSA_CHAR_POSI`. |
| `AssaParticle_Wave(pPosi, file, size)` | Single expanding ring billboard. |
| `AssaMakeCircle(pPosi, file, radius)` | 36 billboards placed at 10° intervals around a circle. |
| `sinAssaUnionCoreEffect(pChar)` | UnionCore upgrade aura; uses `ASSA_PARTICLE_UNIONCORE` code. |
| `sinEffect_Ratoo_Aura(pChar)` | Boss aura; self-pulsing transparency via `ASSA_EFFECT_RATOO_AURA` code. |

Color codes for `AssaParticle_Char_Light`: `ASSA_COLOR_CODE_YELLOW=1`, `BLUE=2`, `GREEN=3`, `VIOLET=4`, `RED=5`.

---

## AssaParticle7 (Dead Code)

`src/client/sinbaram/AssaParticle7.cpp` and `src/client/sinbaram/AssaParticle7.h` define:
- `sinAssaParticle7Process(cASSAEFFECT *pEffect)` — process function that handles `PARTICLE7_HIT (0x00700001)` effects.
- `AssaParticle7_Hit(POINT3D *pPosi)` — spawns a flare effect using `PARTICLE7_HIT` code.

**Both are dead code:**
1. `sinAssaParticle7Process` is commented out in `MoveAssaEffect` (`src/client/sinbaram/AssaEffect.cpp:143`).
2. `AssaParticle7_Hit` is commented out in `sinAssaParticle7KeyDown` (`src/client/sinbaram/AssaParticle7.cpp:26`) and has no other call sites anywhere in the codebase.
3. `sinAssaParticle7KeyDown` itself is also commented out in `AssaEffectKeyDown` (`src/client/sinbaram/AssaEffect.cpp:27`).

The `PARTICLE7_HIT` code is locally defined in `AssaParticle7.cpp` only (not exported). The larger commented-out block in `AssaParticle7_Hit` (lines 77–157) references `ASSA_PARTICLE_SPECIAL_HIT` which is defined elsewhere — this was apparently an alternate hit effect under development that was never completed.

---

## Skill Effect Launchers

**Per-character skill effects** are in `src/client/sinbaram/sinAssaSkillEffect.cpp`. Each `sinSkillEffect_*` function:
1. Calls one or more `SetAssaEffect` calls for the primary visual (rotating aura, glow, etc.).
2. Spawns a continuous particle emitter via `sinAssaParticle.cpp` factories.
3. Optionally calls into `HoBaram::g_NewParticleMgr` for particle systems (e.g., `sinSkillEffect_Piercing_Attack`).

Available launchers:
- `sinSkillEffect_Brandish(pChar)` – Brandish skill effect
- `sinSkillEffect_Piercing(pChar)` / `sinSkillEffect_Piercing_Attack(pChar)`
- `sinSkillEffect_DrasticSpirit(pChar)`
- `sinSkillEffect_Energy_Shelter(pChar)`
- `sinSkillEffect_Great_Healing(pChar)` / `sinSkillEffect_Great_Healing_Party(pChar)`
- `sinSkillEffect_Holy_Reflection(pChar, Time)` / `sinSkillEffect_Holy_Reflection_Defense(pChar)`
- `sinSkillEffect_HolyMind(pChar, Time)`
- `sinSkillEffect_Soul_Sucker(pChar, DesChar)` – beam between characters
- `sinSkillEffect_Windy(pChar)` / `sinSkillEffect_Windy_Gather(pChar)`

**Per-class skill effects** from `sinSkillEffect.cpp` use `cSINEFFECT2` (the older system). `sinInitSkillEffect()` loads all material handles from `Image\SinImage\Effect\SkillEffect\` subdirectories: Farina (9 frames), HolyBody, MultiSpark (9 frames), Agony (9 frames), HolyMind (4 frames), VigorSpear (7 frames), Zenith (5 frames), FireBolt (3 frames), Bomb (6 frames), SwordBlast (2 frames).

Skill-effect process function `sinSkillEffectMove(pEffect)` handles `cSINEFFECT2` instances with skill-specific `CODE` values (e.g., `SIN_PARTICLE_FARINA = 10000`).

---

## sinEffect2 Status Effects

`src/client/sinbaram/sinEffect2.cpp`. Named constructors:

| Function | CODE | Description |
|---|---|---|
| `sinSetEffect_Stun(pChar, Time)` | `SIN_EFFECT_STUN` | Rotating star billboards above character head. |
| `sinSetEffect_IceVigo(pChar, Time)` | `SIN_EFFECT_ICEVIGO` | 5-frame animated ice texture on character. |
| `setBossMonsterEffect(pChar, ProcessCount)` | `SIN_EFFECT_BOSSAURA` | Ground projection rings for boss monsters. |
| `setBossMonsterEffect2(Posi)` | `SIN_EFFECT_BOSSAURA2` | Pillar effect at position. |

Material arrays: `Matstun` (star), `MatIceVigo[5]`, `MatBossEffect[3]` – all loaded in `InitEffect2()`.

Move kinds for `sinMoveEffect2`: `SIN_MOVE_ROTATE`, `SIN_MOVE_DOWN`, `SIN_MOVE_BOMB`, `SIN_MOVE_TORNADO`, `SIN_MOVE_SPARK`, `SIN_MOVE_LINE`, `SIN_EFFECT_LIGHT`, `SIN_MOVE_SONGPYEUN`.

---

## Interface Particle System (sinParticle)

`src/client/sinbaram/sinParticle.cpp`. Slot pool: `sINTER_EFFECT[300]`. Used for 2-D screen-space animations (crafting, aging, smelting success). Not rendered in 3-D world space — it uses `DIRECTDRAWSURFACE` blitting.

Effect kinds:
- `SIN_INTER_EFFECT_AGING (1)` – aging-tool animation frames
- `SIN_INTER_EFFECT_AGING2 (2)` – alternate aging animation
- `SIN_INTER_EFFECT_AGING_SUCCESS (3)` – success flash

Extern flags: `StartInterEffectAging2`, `sinCraftItemStartFlag`, `sinAgingSuccessFlag2` coordinate UI state with effect playback.

`SetInterEffectAging2` advances one window slot per call through
`sinDelayCount3` (aging and crafting windows, 15 slots), `sinSmeltingDelayCount`
(smelting, 5; manufacture, 4) and `sinMixtureResetDelayCount` (mixture reset, 2).
The index one past the last slot reads as empty, ending the sequence exactly as an
empty slot does; it no longer reads or writes past the window arrays.

---

## AssaEffect Process Dispatch

`MoveAssaEffect(pEffect)` at `src/client/sinbaram/AssaEffect.cpp:138` dispatches in order:
1. `sinAssaSkillEffectProcess(pEffect)` – skill-specific overrides (uses `pEffect->CODE` values like `SKILL_HOLY_REFLECTION`)
2. `sinAssaParticleProcess(pEffect)` – general particle overrides (uses `pEffect->CODE` values like `ASSA_PARTICLE_WINDY`)
3. `sinAssaParticleTestProcess(pEffect)` – test-mode overrides
4. ~~`sinAssaParticle7Process(pEffect)`~~ – disabled (commented out at line 143)
5. `ASSAFACE_SCALE` / `ASSAFACE_TRACE` frame updates
6. Special case: `MOVECODE == ASSA_MOVE_RANDOM_ROTATE` → handle and `return`
7. Special case: `MOVECODE == ASSA_MOVE_SPREAD` → handle and `return`
8. Full MOVECODE bitmask integration (ROTATE, MOVE, ANGLE_ROTATE, MOVE_ANGLE_SPEED, DECRESIZE, INCRESIZE, MOVE_GATHER)
9. Special case: `MOVECODE == ASSA_CHAR_POSI` (exact) → position from character + preserve initial offset

Steps 6–7 use early `return`, bypassing steps 8–9 entirely.

---

## SinBaRam.ini Data File

File: `bin/Client/SinBaRam.ini`
Encoding: EUC-KR

This file contains a single section `*명중률테이블` ("Accuracy Rate Table") with comment "added for search purposes." Its data is **not** read from this INI file at runtime; instead, `sinTable.h` is `#include`d directly into `sinSubMain.cpp` as a C++ initializer list for `Accuracy_Table[][2]`. The INI file is a developer reference copy only.

`sinTable.h` (`src/client/sinbaram/sinTable.h`) defines 49 `{attack_rating_difference, accuracy_percent}` pairs. The table is queried by `sinGetAccuracy()` (declared in `sinSubMain.h`), which maps the difference between attacker's `Attack_Rating` and defender's `Defence` to a hit probability (50–95%).

---

## AssaTestEffectImage INI Parser

`AssaTestEffectImage()` in `src/client/sinbaram/AssaUtil.cpp:1275` reads `image\Sinimage\AssaEffect\AssaTest.INI` at runtime (debug/test mode only). It parses:

| Korean key | Transliteration | Meaning | C++ variable set |
|---|---|---|---|
| `*파일이름` | `*pa-il-i-reum` | Resource filename | Calls `SetAssaEffect(0, strBuff, lpCurPlayer, 0, 0)` |
| `*애니수` | `*ae-ni-su` | Animation frame count | `cAssaEffect[Index]->AniMaxCount` |
| `*애니딜레이타임` | `*ae-ni-dil-le-i-ta-im` | Animation delay | `cAssaEffect[Index]->AniDelayTime` |
| `*높이` | `*nop-i` | Height offset | `cAssaEffect[Index]->Posi.y += value` |

Filenames beginning with `b_` are treated as bone files: `Bone=1` is set, the `b_`-prefixed file is loaded, then the name without prefix is loaded as the mesh body.

This parser is invoked only from debug-mode keyboard input (`AssaEffectKeyDown`, key `'A'`) and is not used in production (`src/client/sinbaram/AssaEffect.cpp:40`).

---

## Public (World/Monster) Effects

`src/client/sinbaram/sinPublicEffect.cpp`. Loaded in `sinInitPublicEffect()` from `Image\SinImage\Effect\PublicEffect\` and `Image\SinImage\Effect\MonsterEffect\`.

Material arrays: `MatLine2[5]`, `MatLight5[5]`, `MatHit2Circle[3]`, `MatMonParticle[10]`, `MatMonVigorRatoo[5]`.

Named effects (all use `cSINEFFECT2`):

| Function | CODE | Description |
|---|---|---|
| `sinEffect_WideLine` | 1001 | Horizontal expanding line |
| `sinEffect_BombParticle` | 1003 | Explosion particles |
| `sinEffect_Light5` | 1004 | 5-layer light bloom |
| `sinEffect_SpoutParticle` | 1005 | Upward-spouting particles |
| `sinEffect_GatherLine` | 1006 | Lines converging to character |
| `sinEffect_Hit2` | 1011 | 3-frame hit circle at position |
| `sinEffect_Sen` | 2000 | "Sen" (vine/root) monster effect |
| `sinEffect_MutentTree_*` | 2002–2009 | Mutant Tree monster visuals |
| `sinEffect_Ratoo` | 2010 | Ratoo monster aura |

---

## Integration with HoBaram

`sinAssaSkillEffect.cpp` includes `HoBaram\HoNewParticleLinkHeader.h` and calls `g_NewParticleMgr.SetPos()` and `g_NewParticleMgr.SetStop()` to synchronize AssaEffect billboard positions with HoBaram's particle emitter positions (notably for the Piercing skill at `src/client/sinbaram/sinAssaParticle.cpp:131–138`). This creates a tight coupling: AssaEffect owns the main visual billboard, HoBaram's NewParticleMgr owns the physics-simulated trail particles.

`HoLogin::Init()` calls `InitAssaEffect()` then starts three `g_NewParticleMgr.Start("Fire", pos)` emitters for login-screen torches, demonstrating that AssaEffect and the HoBaram new-particle system coexist in the same render pass.

Cross-link: `docs/engine/effects-hobaram.md`.

---

## Non-obvious Conventions and Gotchas

1. **Global `int Assa`** (`src/client/sinbaram/AssaEffect.cpp:16`): All callers write to the same global after `SetAssaEffect`. This is not thread-safe and is only safe because the game is single-threaded on the render side.

2. **Time can start negative.** Callers write `cAssaEffect[Assa]->Time = -N` to defer effect activation by `N` ticks. The check `if(cAssaEffect[i]->Time > 0) MoveAssaEffect(...)` in `MainAssaEffect` ensures movement starts only after `Time` crosses zero.

3. **Effect slot deletion is deferred by one tick.** `cAssaEffect[i]->Main()` runs on the tick `Time == Max_Time`, then the slot is deleted. The `Main()` call happens before the check, so a slot that expires cannot update `pChar`; this is fine because `AssaReSetCharPointer` checks life status before modifying anything.

4. **`SetAssaEffect` returns 0 (FALSE) if the pool is full.** No error is surfaced to the caller; the effect is silently dropped.

5. **Bone effects are never rendered.** `cASSAFACE` slots with `Bone != 0` are excluded from `DrawAssaEffect`'s Z-sort (`src/client/sinbaram/AssaEffect.cpp:75`: `!cAssaEffect[i]->Bone`). Their `Draw()` is never called from any code path. They exist as a "marker slot" technique — the bone placeholder occupies a slot while the paired mesh handles rendering separately (UNVERIFIED whether the mesh half has its own draw path; no evidence of it was found).

6. **`ReSize` is auto-computed on first use.** Both `ASSA_DECRESIZE` and `ASSA_INCRESIZE` check `if(!ReSize.w) ReSize.w = Size.w / Max_Time` on the first tick. If `Max_Time` is 0 at that point, division by zero occurs. Callers must always set `Max_Time` before enabling resize codes.

7. **`sinTable.h` is C++ data, not a data file.** Despite the `.h` extension, `sinTable.h` contains only an initializer list with no include guard — it is `#include`d in the middle of a variable declaration. Changing it requires recompiling `sinSubMain.cpp`.

8. **Shared source membership.** `cmake/GameSources.cmake` includes the effect
   translation units in both client and server executables. `_W_SERVER` selects
   role-dependent branches; directory names do not exclude rendering symbols
   from compilation. Client presentation owns drawing. Inspect each caller and
   its role branch before changing a gameplay-triggered effect.

9. **YameEffect is non-functional.** `cYAMEMESH::Main()` and `Draw()` are commented out (`src/client/sinbaram/YameEffect.h:389–493`). `cYAMEFACE::Main()` has all fade/animation logic commented out. `MoveAssaEffect(cYameEffect[i])` is commented out in `MainYameEffect` (`src/client/sinbaram/YameEffect.cpp:107`). `MoveYameEffect` is declared, defined with an empty body (`src/client/sinbaram/YameEffect.cpp:128–131`), and never called. In practice, YameEffect instances: (a) have their Face position synced from `Posi`, (b) render at full alpha with no lifecycle management, and (c) are deleted when `Time >= Max_Time`. The system is scaffolding — structurally complete but never integrated.

10. **Pool initialization owns deletion.** `InitAssaEffect` and
    `InitYameEffect` delete each existing effect and set every pointer slot to
    null. Resource references, poses and trails are released by their owners;
    neither pointer pool is cleared using the size of an effect object.

11. **`D3DRENDERSTATE_ZWRITEENABLE` is globally disabled** during all effect rendering (`sin3D.cpp:94`). This prevents effects from occluding each other or overwriting the depth buffer, at the cost of incorrect depth ordering for mesh effects (`cASSAMESH`) relative to the world geometry.

12. **Animation frame stride is 160 game ticks.** `cASSAMESH::Draw()` submits
    `AniCount * 160`; the native pose converts game ticks with `/4800.0`.
    This preserves the effect's 30 source frames/second independently of the
    imported file representation. Importers express animation times in seconds.

13. **Yame member initialization is independent of Assa layout.**
    `cYAMEEFFECT` initializes its own scalar/aggregate members and allocates its
    own trail. It never overwrites its virtual table or native shared resource
    with a whole-object byte clear.

14. **`AssaParticle7` is entirely dead code.** `sinAssaParticle7Process` is commented out in `MoveAssaEffect` and `AssaParticle7_Hit` has no call sites outside of its own commented-out `KeyDown` handler. The `PARTICLE7_HIT` code constant (`0x00700001`) is defined only locally in `AssaParticle7.cpp` and never referenced elsewhere.

---

## Cross-References

- `docs/engine/effects-hobaram.md` — HoBaram effect system (`HoEffect`, `HoParticle`, `HoNewParticleMgr`); the two systems integrate in `sinAssaParticle.cpp` and `HoLogin.cpp`.
- `src/smLib3d/` — 3-D engine: `smFACE2D`, `smPAT3D`, `smOBJ3D`, `smRender`, `renderDevice`, `CreateTextureMaterial`.
- `src/shared/character.h` — `smCHAR` struct (position fields `pX/pY/pZ`, `Angle`, `Flag`, `FlagShow`, `frame`, `HvRightHand`).
- `src/client/sinbaram/sinSubMain.cpp` — `Accuracy_Table`, `GetRandomPos`, character stat helpers.
- `src/client/sinbaram/sinInvenTory.cpp` — Calls `AssaParticle_*` for upgrade/craft visuals.
- `src/client/sinbaram/sinSkill.cpp` — Calls `sinSkillEffect_*` / `sinEffect_*` on skill activation.
