# HoBaram Effect System

## Purpose

The HoBaram subsystem is the visual-effects engine for Priston Tale Classic.
Its presentation runs on the client. Source membership is separate from runtime
use: `cmake/GameSources.cmake` compiles the effect units into both game targets;
their directory does not exclude them from the server build. HoBaram owns four
overlapping layers of effect rendering:

1. **Legacy billboard/primitive effects** (`HoEffect.cpp`) — 2D camera-aligned quads driven by `.ini` animation sequences.
2. **Old-generation `cASSAEFFECT`/sinbaram particles** (`sinbaram/AssaEffect.h`, `hoAssaParticleEffect.cpp`) — a flat global pool of 5000 sprite objects with per-tick `MOVECODE` flags.
3. **New-generation script-driven particles** (`HoNewParticle.h/.cpp`, `HoNewParticleMgr`) — a text-script particle emitter system (`.part` files) with per-particle event timelines.
4. **NewEffect Lua-scripted mesh/billboard groups** (`NewEffect/HoEffectMain`, `NewEffect/HoEffectManager`) — Lua scripts that describe multi-element effect "groups" made from meshes, billboards, and particle controllers.

All four layers are ticked in `MainEffect()` (`src/presentation/effects/HoEffect.cpp:13794`) and drawn in `DrawEffect()` (`src/presentation/effects/HoEffect.cpp:13487`).

---

## Key Files

### Procedural geometry ownership

Billboard and trail emitters submit to `Priston::Render::projectedGeometry` in
`render/scene/ProjectedGeometry.h/.cpp`. They use `AddRendFace` with their authored
corner order and material index, followed by `AddRendTempTexLink` for each UV
layer. They do not allocate or increment the face buffer directly. The renderer
owns reusable pages for vertices, faces and UV links; clipping can grow these
pages while retaining pointers held by earlier triangles. `Init` resets used
counts, and projected submission copies the resulting typed vertices into scene
commands. Effect tick counters, attachment selection, camera offsets, winding,
UV ordering and controller state transitions remain the emitter's responsibility.
See [procedural geometry](software-render-pipeline.md) for packing, color and
clipping contracts.

### Native controller mesh resources

`src/presentation/effects/controllers/HoEffectResMgr.cpp` owns the controller
mesh cache used by NewEffect, Assa, HoEffect and SinBaram mesh consumers.
`GetResMesh(meshName, boneName, materials, shading)` returns a shared immutable
`HoEffectResMesh` containing a native Model and its resolved image directory.
The cache key includes both source names and the material and shading preparation policies. The asset loader is the existing
`assets/models/PatternCache.cpp::LoadModel`; an explicitly supplied bone name is
passed as the skeleton dependency, independently of the mesh name. There is no
process-global physique selection. Failed loads are logged and cached as absent
until `Clear`. The function-local manager owns the cache through process shutdown;
its destruction releases CPU resources without accessing the render device.
Clearing the manager releases its references while live effects
and captured render commands retain their own ownership.

`HoEffectMeshShading::ZeroNormals` is the default. For meshes whose primitives
all use Priston materials, it preserves the old zero-normal presentation:
normals/tangents are removed and vertex RGBA
becomes `(208/255,208/255,208/255,1)`. Native PBR/unlit meshes retain their authored
vertex attributes. `HoEffectMeshShading::Authored` preserves vertex attributes
for every shading model; it is used by SinBaram effects that did not zero normals.
`HoEffectMeshMaterial` defines four independent material preparation policies:

| Policy | Material preparation |
|---|---|
| `Lamp` (default) | Set every material blend to Lamp. |
| `Authored` | Preserve all decoded material fields. |
| `FirstLamp` | Set material index zero to Lamp; preserve all others. |
| `Shadow` | Set every material blend to Shadow and emissive RGB to `(1,1,1)`, retaining the Shadow Shot source's SelfIllum value. |

These are immutable resource variants; each draw can separately override its
blend. Priston emissive metadata is preserved independently of the legacy
software projected-vertex path's SelfIllum lighting; it is not a claim that
the two lighting pipelines are pixel-identical.
The original shared asset remains immutable.
Each `HoEffectMeshModel`, Magnetic Sphere, Muspell, Regeneration Field and
Phoenix Shot instance owns a Pose. `SMeshRenderInfo` borrows its resource and
Pose only during `HoEffectView::UpdateMesh`. Frame integers are converted to
seconds with `/4800.0`; positions still multiply the effect's floating-point
world coordinates by 256 and truncate before submission, and angles retain the
game's 4096-unit turn convention. The unused scale field does not introduce
a new scaling rule. Existing frame advancement, wrap thresholds, timers,
particle IDs and combat requests remain with their original controllers.

Animated mesh preparation uses the rooted `Pose::Evaluate` overload so sampling
and placement produce one hierarchy/palette update. This applies to
`cASSAEFFECT::UpdateMeshPose`, HoEffect node sampling and mesh draws,
`HoEffectView::UpdateMesh`, and the Magnetic Sphere/Muspell attachment queries.
Each caller retains its own frame conversion and local versus world root;
simulation queries remain in `Main` and do not depend on rendering visibility.
Models without animation use `SetRootTransform` alone, retaining any existing
instance-local constraints instead of resetting the pose to bind transforms.
Draw-success-dependent publication, such as `HoEffectPatGetPos::NodePosition`,
still occurs at its existing submission boundary.

Muspell, Regeneration Field and Phoenix Shot resolve their symbolic names using
`AssaUtil.cpp::AssaSearchModel`, which uses `AssaModelFiles` to read the existing
discovery registry and delegates loading to the same resource cache.
A TYPE_BONE mesh keeps its `b_*.ase` full-name alias and uses the preceding
TYPE_BONE_ANI entry as the explicit skeleton source. Magnetic Sphere binds its
L-02/L-03/L-04 node indices at initialization; Muspell binds Bip01 from the
combined native model. Particle queries evaluate the instance pose at the same
integer frame as before and convert native Y-up translation back to fixed units.
Missing visual resources do not suppress the controllers' existing gameplay
requests. This API does not convert native models back into smPAT3D or smOBJ3D.
The SinEffect and pet families have separate model consumers.

Blend mode is a per-submission value. `RenderDevice::DrawModel` passes the typed
optional override through WorldPass to both world and shadow snapshots. The
override changes only the copied material blend, preserving authored depth,
ordering and alpha policy. It cannot mutate another effect using the same
geometry. Script integer blend codes are decoded by the shared material decoder
before submission. Tint still uses the established signed RGBA adjustment and
is restored after the draw.

| Path | Role |
|------|------|
| `src/presentation/effects/HoEffect.h` | Declares all effect object base classes, `HoEffectMgr`, global `StartEffect*`/`StartSkill*` free functions, magic-number effect codes, and `ChrInEffectObject[]` |
| `src/presentation/effects/HoEffect.cpp` | Implements every class from `HoEffect.h`; also contains `InitEffect()`, `MainEffect()`, `DrawEffect()`, debug key handlers, and the global `EffectMgr`/`PhysicsMgr` singletons (~13 814 lines) |
| `src/HoBaram/HoAnimData.h/.cpp` | `hoAnimFrame`, `HoAnimSequenceData`, `HoAnimImageData`, `HoAnimDataMgr` — loads `.ini` animation sequences and image lists for billboard effects |
| `src/app/HoLinkHeader.h` | Master include header that pulls in all HoBaram headers plus `character.h`, `netplay.h`, `smpacket.h`, etc. Include this instead of individual headers |
| `src/HoBaram/HoPhysics.h/.cpp` | `HoPhysicsObject`, `HoPhysicsDest`, `HoPhysicsParticle`, `HoPhysicsMgr` — simple projectile/particle movement helper used by legacy billboard effects |
| `src/HoBaram/HoLogic.h/.cpp` | `HoEffectPatDest`, `HoEffectShield`, `HoEffectPower`, `HoEffectHitLine`, `HoEffectStun` — complex multi-component skill effects (shield orbits, tornado hit lines, stun stars, etc.) |
| `src/HoBaram/HoParticle.h/.cpp` | `HoParticle`, `HoParticleSystem`, `HoParticleBow`, `HoParticleTornado`, `HoParticleDest`, `HoParticleSpark` — a simple particle system layer over `HoEffectObject` |
| `src/presentation/effects/HoNewParticle.h` | The full new-generation particle system: `HoNewParticle`, `HoNewParticleEventSequence`, `HoNewParticleEmitter`, token parser, all `HoNewParticleEvent_*` subclasses |
| `src/HoBaram/HoNewParticleMgr.h/.cpp` | `HoNewParticleResMgr` (script cache), `HoNewParticleMgr` (pool of `HoNewParticleEmitter`), global `g_NewParticleResMgr` / `g_NewParticleMgr` — defined at `src/presentation/effects/HoNewParticleMgr.cpp:12-13` |
| `src/presentation/effects/HoMinMax.h` | `HoMinMax<T>` template — min/max range with `GetRandomNumInRange()`; used pervasively in particle parameters |
| `src/presentation/effects/HoNewParticleLinkHeader.h` | Lightweight include bridge for new-particle classes |
| `src/presentation/effects/AssaParticle.h` | Declares all "Assa*" composite-effect classes that inherit `cASSAEFFECT` (from sinbaram) or `cASSAFACE` |
| `src/presentation/effects/AssaParticle.cpp` | Implements the `AssaParticle*` / `AssaSkill3*` / `ParkAssa*` effect classes |
| `src/presentation/effects/hoAssaParticleEffect.h` | Public API: ~200 free functions (`AssaParticle_*`, `ParkAssaParticle_*`, `SkillSaint*`, etc.) that gameplay code calls to trigger named effects |
| `src/presentation/effects/hoAssaParticleEffect.cpp` | Implements all `AssaParticle_*` public functions; also `GetAssaEffect()`, `StopAssaCodeEffect()`, `GetAssaUseEffect()`, `GetAssaContinueSkill()`, `AddAssaCodeEffectTime()` (~6 157 lines) |
| `src/presentation/effects/AssaEffect.h` | Defines `cASSAEFFECT`, `cASSAFACE`, `cASSAMESH`, `MOVECODE` flags, and `SetAssaEffect()` — the base layer for old-gen effects (cross-system; see `src/sinbaram/`) |
| `src/game/skills/sinSkill.h` | Declares `sSKILL` struct and `extern sSKILL ContinueSkill[10]` — the active-skill array queried by `GetAssaContinueSkill()` |
| `src/HoBaram/NewEffect/HoEffectMain.h/.cpp` | `HoEffectMain` — Lua-script runner; exposes `LuaBegin/End/Init*` C++ callbacks called from Lua; loads `HoEffectGroup` trees. A script runs once: its `Lua*` calls are recorded with their arguments and later loads of the same path replay them without reading or compiling the file (0.01 ms instead of 0.15 warm, 4.9 cold, for the largest script). The scripts are flat command lists and the state opens only the base library, so every run makes the same calls; `ScriptRuns` counts the executions |
| `src/HoBaram/NewEffect/HoEffectManager.h/.cpp` | `HoEffectManager` (singleton), `HoEffectTypeInterface` and all its subtypes — manages lifetime of NewEffect objects |
| `src/HoBaram/NewEffect/HoEffectController.h/.cpp` | `HoEffectModelControllerInterface`, `HoEffectTextureController`, `HoEffectBillboardAxialController`, `HoEffectMeshController`, `HoEffectParticleController`, `HoEffectGroup`, bounding-volume classes |
| `src/HoBaram/NewEffect/HoEffectModel.h/.cpp` | `HoEffectModelInterface`, `HoEffectTextureModel`, `HoEffectBillboardAxialModel`, `HoEffectMeshModel`, `HoEffectLineListModel`, `HoEffectTextureNameProperty` |
| `src/HoBaram/NewEffect/HoEffectResMgr.h/.cpp` | `HoEffectResManager` (singleton) — texture/mesh resource cache for NewEffect |
| `src/HoBaram/NewEffect/HoNewEffectFunction.h/.cpp` | Thin wrappers like `SkillArchMageMeteo`, `SkillMetalionSphere`, `CelestialChainLighting` that wire class-4-skill calls into `HoEffectManager` |
| `src/HoBaram/NewEffect/Script/PiScript.h/.cpp` | Lua VM bridge; `PiScript::RunScriptFile()` executes Lua scripts that call back into `HoEffectMain`; also registers all Lua global functions via `RegisterFunction()` |
| `src/HoBaram/NewEffect/Script/PiScriptLuaCommand.h/.cpp` | C implementations of each Lua callback (`luaCommand_Begin`, `luaCommand_End`, `luaCommand_InitPos`, etc.) |
| `bin/Client/Effect/AnimationData/*.ini` | Per-sprite animation sequences (frames, delays, alpha) consumed by `HoAnimDataMgr::SequenceLoad` |
| `bin/Client/Effect/ImageData/*.ini` | Texture atlases / animated texture strips consumed by `HoAnimDataMgr::ImageLoad` |
| `bin/Client/Effect/Particle/Script/*.part` | New-generation particle emitter scripts consumed by `HoNewParticleResMgr::LoadScript` |
| `bin/Client/Effect/NewEffect/*.lua` | Lua effect-group scripts consumed by `HoEffectMain::LoadScript` |

---

## Layer 1 — Legacy Billboard / Primitive Effects

### `HoEffectObject` (base)
**File:** `src/presentation/effects/HoEffect.h:11`

```cpp
class HoEffectObject
```

| Field | Type | Meaning |
|-------|------|---------|
| `WorldX/Y/Z` | `float` | World-space anchor |
| `LocalX/Y/Z` | `float` | Local offset added to World for final position |
| `StartFlag` | `int` | Active flag; `0` = dead, non-zero = active |
| `ClassID` | `int` | `CLASS_NONE` (10000), `CLASS_PRIMITIVE_BILLBOARD` (20000), `CLASS_PAT` (30000), `CLASS_ID_PARTICLE_DEST` (40000) |
| `SkillCode` | `int` | Skill/effect numeric code, used for lookup by `GetAssaCodeEffect` |
| `Parent` | `HoEffectObject*` | Optional parent; child follows parent position |
| `Children` | `std::vector<HoEffectObject*>` | Objects whose `Parent` is this object |

`SetParentObject(parent)` unregisters the object from its previous parent's
`Children` and registers it with the new one. The destructor sets every child's
`Parent` to null and unregisters itself, so a child whose parent was freed sees
a null parent, exactly as when a live parent's `StartFlag` cleared and the
child's `Main` detached it. `HoPrimitiveBillboard::Init` and that detach both go
through `SetParentObject(NULL)`.

Key virtual methods: `Main()` (update), `Draw(x,y,z,ax,ay,az)` (render), `SetEffectEnd()` (clears `StartFlag`), `GetPos()` (returns world+local as `POINT3D`), `GetSkillCode()`, `SetSkillCode(int)`.

### `HoPrimitiveBillboard`
**File:** `src/presentation/effects/HoEffect.h:164`

Camera-aligned sprite quad. Loaded from an `.ini` animation sequence via `StartBillRect()`. Optionally driven by a `HoPhysicsObject` for linear or particle motion.

Key fields: `AniDataIndex` (index into `AnimDataMgr.SequenceDataBuffer`), `AniType` (`ANI_NONE`=0 / `ANI_ONE`=100 / `ANI_LOOP`=300), `WorkState` (bitmask: `PRIMITIVE_DEFAULT_RECT`=1, `PRIMITIVE_PATH_RECT`=2, `MOVE_LINE`=0x10, `MOVE_PARTICLE`=0x20, etc.), `CurrentBlendValue`/`BlendStep` (fade), `SizeWidth`/`SizeHeight`, `DirectionVelocity`.

`Draw()` at `src/presentation/effects/HoEffect.cpp:1028` sets the material frame from `AnimDataMgr`, pushes a `smFACE2D` into `smRender`, clips and rasterizes via Direct3D Immediate Mode.

WorkState bitmask constants (defined at `src/presentation/effects/HoEffect.h:144`):

| Constant | Value | Meaning |
|----------|-------|---------|
| `PRIMITIVE_DEFAULT_RECT` | 0x1 | Basic camera-facing billboard |
| `PRIMITIVE_DEFAULT_RECT_STRETCH` | 0x8 | Stretched from center |
| `PRIMITIVE_PATH_RECT` | 0x2 | Moves along a path |
| `PRIMITIVE_PATH_RECT_STRETCH` | 0x4 | Path-following, stretched |
| `MOVE_LINE` | 0x10 | Linear movement |
| `MOVE_PARTICLE` | 0x20 | Particle-style movement |
| `MOVE_ANGLE` | 0x40 | Angle-based rotation movement |

### `HoEffectPat`
**Files:** `src/presentation/effects/HoEffect.h/.cpp` and `HoLogic.h/.cpp`.

`HoEffectPat` owns a shared `HoEffectResMesh` and an optional native Pose.
`HoEffectPatDest` inherits that ownership; `HoEffectPatGetPos` and
`HoNewEffectMove` each own their own resource and pose. Resource assignment
reconstructs only that instance's pose. Destruction releases its references;
the resource cache and render snapshots can retain the model independently.

`StartAni` keeps its initial frame 159, signed blend step -50, and Y angle
`(ANGLE_180-angleY)&ANGCLIP`. Main uses the INI's `AnimationEnd*160-1` threshold,
advances by `FrameStep` (initially 80), and retains the ANI_ONE/loop branches
and the last 15 steps' fade. Draw evaluates seconds as `CurrentFrame/4800.0`,
uses fixed world placement `int(World+Local)`, disables depth writes around
submission and resets the same signed tint components afterward. The Falcon
variant applies only its alpha adjustment before drawing. HoEffectPatDest
retains its independent projectile movement, collision thresholds and blur.

`HoEffectPatGetPos::Main` emits from `NodePosition`, a local fixed-point cache
updated only after a successful draw. It adds World, not Local, at the emission
site, matching its original transform read. At activation the cache starts from
the native frame-zero node transform. It never relies on serialized scratch
matrix bytes. Failed/headless draws do not refresh that cache.

`HoNewEffectMove` binds Object13 for Stygian Lord and root for Shadow Shot.
Its node queries sample the current frame with yaw and zero world placement,
then truncate native Y-up translation to fixed game units. Stygian Lord advances
120 ticks at its existing Main query; destination distance, integer divisions,
velocity changes, fade and particle start/stop decisions remain in the
controller. Drawing samples a separate world placement without changing these
controller clocks.

### `HoEffectPatHawk` / `HoEffectPatFalcon`
**Files:** `src/presentation/effects/HoEffect.h/.cpp`.

Specialized `HoEffectPat` variants for Scout Hawk and Falcon skills. `HoEffectPatFalcon` has a state machine: `FALCON_GATE_START` → `FALCON_START` → `FALCON_KEEP_ON` → `FALCON_ATTACK` → `FALCON_TURN_*`. The falcon leaves when its owner's skill code changes, the owner enters a village, or the owner closes or its slot holds another actor (`CharacterSerial`, taken at the start).

Start methods take one combined native model, with Bip01 resolved at activation.
Scout Hawk samples it with `AngleY`, then advances by 60 ticks and applies the
existing 90/30-frame loop. Falcon samples at the existing gate, return and glow
sites (including frame `160*150-1` for the return transition); its state machine,
timing gate, target checks, `SendFalconDamage` call and final counter increment
are independent of visual resource availability. Missing nodes contribute zero
local translation. Draw and Main no longer mutate another companion's pose.


### `HoNewEffectChrMove`
**File:** `src/presentation/effects/HoEffect.h:818`

A layer-1 object (inherits `HoEffectObject`) that follows a character and manages a new-particle emitter. Fields: `Character` (`smCHAR*`), `PartEmitterID` (slot in `g_NewParticleMgr`), `LiveCount`, `MyCharacterFlag`, `FlagShow`. `Start(smCHAR* chr, int skillCode, int liveCount)`.

### `HoEffectMgr`
**Files:** `src/presentation/effects/HoEffect.h` and `HoEffect.cpp`.

The central manager for legacy billboard effects. Holds:

| Buffer | Capacity | Purpose |
|--------|----------|---------|
| `EffectZSortBuffer[]` | 500 (`MAX_EFFECTOBJECT_BUFFER`) | Effects that need Z-sorting (BMP sprites) |
| `EffectObjectBuffer[]` | 500 | Effects that don't need Z-sort (TGA / additive) |
| `EffectTimeObjectBuffer[]` | 500 | `HoEffectTime` delayed-play containers |
| `MaterialNum[]` | 100 (`MAX_MATERIAL_NUM`) | Loaded material handles |
| `PatObj[]` | 100 (`MAX_OBJECT_NUM`) | Shared immutable native effect model resources |

`Draw` compacts active entries from `EffectZSortBuffer` into a stack-local
`sinEFFECT_ZDEPTH[500]`. Each record stores the original zero-based slot and
the signed depth from the existing `projectedGeometry.GetDepthZ` camera state.
Only the populated prefix is sorted, using the common `sinSortEffectDepth`
routine in `sinEffect.cpp`; its second argument is the last occupied index,
`count - 1`. Equal depths retain ascending source-slot order. Inactive or empty
slots never enter the queue, including after `Main` expires an earlier slot.
No record beyond that prefix is read, even when all 500 slots are active.

Sorted effects draw first, followed by `EffectObjectBuffer` in slot order and
then the delayed containers. Existing activity checks and render-state changes
remain at their respective draw boundaries. Building or sorting this local
queue does not advance animation, expire effects or relocate the owning slots.
The common sort's algorithm and reusable scratch lifetime are documented in
[the SinBaRam depth queue reference](effects-sinbaram.md).

`Init` keeps the dispatch table indices and INI animation endpoints. Mesh slots
5, 15 and 26 load Scout Hawk, Falcon and Golden Falcon with their explicit
skeleton source; the old skeleton-only slots 4, 14 and 25 are empty. Disabled
Fury slots 19 and 20 remain reserved. Golden Falcon uses Falcon's skeleton.
Slots 0/2 use FirstLamp; 1/5/22/23/26 and the separate missile use Authored;
24 uses Shadow; the other populated slots use Lamp. Shutdown clears scheduled
effects before releasing these table references. A subsequent Init reuses the
existing shared cache and cannot invalidate a retained model.

Global singleton: `extern HoEffectMgr EffectMgr;` declared in `HoEffect.h` and defined in `HoEffect.cpp`.

Public `Start()` overloads dispatch by effect-code integer to instantiate the correct `HoEffectObject` subclass into a free buffer slot:

```cpp
// src/presentation/effects/HoEffect.h:795-814
int Start(int x, int y, int z, int effectType, int level = 1);
int Start(int x, int y, int z, int sizeX, int sizeY, int effectType);
int Start(int x, int y, int z, int r, int g, int b, int a, int effectType);
int Start(int x, int y, int z, int effectType, smCHAR *character);
int Start(int x, int y, int z, int effectType, HoEffectObject *parent);
int StartSkillDest(int x, int y, int z, int destX, int destY, int destZ, int skillType, int level);
int StartSkill(int x, int y, int z, int angleX, int angleY, int angleZ, int skillType, int level);
int StartMonsterDest(POINT3D current, POINT3D dest, int effectType);
int StartChrState(smCHAR *chr, int effectType, int liveCount);
```

`EmptyObjectBufferIndex()` (line 3654), `EmptyZSortBufferIndex()` (line 3664), `EmptyTimeObjectBufferIndex()` (line 3674) — private helpers that find a free slot. Return -1 if full.

### `hoChrInfoObject` and `ChrInEffectObject`
**File:** `src/presentation/effects/HoEffect.h:754`

```cpp
struct hoChrInfoObject {
    HoEffectObject *object;
    smCHAR *character;
};
extern hoChrInfoObject ChrInEffectObject[100]; // CHR_IN_EFFECT_OBJECT_MAX=100
```

Used to associate ongoing billboard effects with specific characters for lookup.

### Global free functions
**File:** `src/presentation/effects/HoEffect.h:873`

Gameplay code calls these wrappers rather than `EffectMgr.Start()` directly:

```cpp
int InitEffect();                                          // loads all AnimDataMgr resources
int MainEffect();                                          // ticks all 4 layers
int DrawEffect(int x, int y, int z, int ax, int ay, int az); // draws all 4 layers
int StartEffect(int x, int y, int z, int effecType, int level = 1);
int StartEffect(int x, int y, int z, int sizeX, int sizeY, int effectType);
int StartEffect(int x, int y, int z, int r, int g, int b, int a, int type);
int StartEffect(int x, int y, int z, int effectType, smCHAR *character);
int StartEffect(int x, int y, int z, char *iniName);       // direct .ini load
int StartChildEffect(int x, int y, int z, int effectType, HoEffectObject *parent);
int StartTerrainEffect(int x, int y, int z, int effectType);
int StartSkillDest(int x, int y, int z, int destX, int destY, int destZ, int skillType, int level=0);
int StartSkill(int x, int y, int z, int angleX, int angleY, int angleZ, int skillType, int level=0);
int StartEffectMonsterDest(int x, int y, int z, int destX, int destY, int destZ, int effectType);
int StartEffectMonster(int x, int y, int z, int effectType);
int StartEffectChrState(smCHAR *chr, int effectType, int liveCount);
int StartTracker(POINT3D currentPos, POINT3D destPos);
```

These delegate to `EffectMgr.Start*()`. Source usage: ~192 calls in `src/game/actors/character.cpp`.

---

## Layer 1 — `HoAnimData`: Animation Sequence Data

### `hoAnimFrame`
**File:** `src/assets/animation/HoAnimData.h:29`

Per-frame data loaded from `.ini` files under `bin/Client/Effect/AnimationData/`.

| Field | Type | Meaning |
|-------|------|---------|
| `ImageNum` | `unsigned short` | Which atlas frame to display |
| `Delay` | `unsigned short` | Frame hold time in ticks |
| `AlphaValue` | `BYTE` | Per-frame alpha value (mapped from `BlendValue` ini key) |
| `SizeWidth` | `unsigned short` | Width (used as both width and height in `INFO_ONESIZE` mode) |
| `SizeHeight` | `unsigned short` | Height override |
| `Angle` | `float` | Per-frame rotation angle in degrees (-360 to 360) |
| `ColorRValue`/`G`/`B` | `BYTE` | Per-frame RGB tint |

`InfoFlag` controls which fields are active: `INFO_DEFAULT` (image+delay+alpha), `INFO_ONESIZE` (adds size), `INFO_ONESIZEANGLE` (adds angle).

### `.ini` file format for AnimationData

Example: `bin/Client/Effect/AnimationData/NormalHit1.ini`

```ini
[ANIMATION]
BlendType       = 2          ; smMaterial blend mode
DataFile        = Hit1.ini   ; ImageData ini file to use (looked up by name)
ImageNum        = 0,1,2,2,2  ; frame indices (comma-separated)
Delay           = 3,3,4,8,8  ; per-frame delay ticks
BlendValue      = 180,200,220,100,10  ; per-frame alpha values → AnimFrame[n].AlphaValue
StartBlendValue = 100        ; initial alpha
Size            = 30,40,50,10,5   ; per-frame size (width=height when INFO_ONESIZE)
Angle           = 0,30,60,90,0    ; per-frame rotation (optional)
```

Parser: `HoAnimSequenceData::Load()` at `src/assets/animation/HoAnimData.cpp:46`. Uses `GetPrivateProfileString`/`GetPrivateProfileInt`.

**Key: `BlendValue` → `AlphaValue`** — despite the name "BlendValue" in the .ini, it maps directly to the per-frame `AlphaValue` byte (`src/assets/animation/HoAnimData.cpp:160`).

### `HoAnimDataMgr`
**File:** `src/assets/animation/HoAnimData.h:118`

Global singleton: `HoAnimDataMgr AnimDataMgr;` defined at `src/assets/animation/HoAnimData.cpp:10`.

Capacity: `MAX_IMAGEDATA_BUFFER`=100 `HoAnimImageData` + `MAX_SEQUENCEDATA_BUFFER`=100 `HoAnimSequenceData`.

Loading call pattern in `InitEffect()` (`src/presentation/effects/HoEffect.cpp:12883`):
```cpp
AnimDataMgr.Init();
AnimDataMgr.ImageLoad("Effect\\ImageData\\Hit1.ini");
AnimDataMgr.SequenceLoad("Effect\\AnimationData\\NormalHit1.ini");
```

`InitEffect()` runs twice, for the opening and again for the game, because each has its own material group and the
images register their textures in it. The `.ini` values are read through `CachedProfileString`/`CachedProfileInt`
(`src/platform/ProfileCache.h`), which parse each file once per process with the portable profile rules, and the
particle scripts stay parsed: `InitEffect()` calls `g_NewParticleResMgr.ResetMaterials()`, which forgets only the
particle textures (registered again in the new group when an emitter is restored), and `LoadScript` returns at once
for a script already loaded, before it opens the file.

The game's own reader resolves these relative `.ini` paths from the client directory; the Windows
`GetPrivateProfileString` it replaced looked for them in the Windows directory, found none, and created no
`AnimDataMgr` image material. The opening's message box (`DrawMessage`) drew with whatever material its group created
first, since only the world's entry created the box images; `HoOpening::Load` now creates them in the opening's group
(`InitOpeningMessageBox`), so the box shows `StartImage\MessageBox\NormalBox`.

`GetSearchSequenceData(name)` does a linear scan by filename; the returned index is stored as `AniDataIndex` in billboard objects.

The HoLogic path draws (`HoEffectPatDest::DrawBlur`, `HoEffectShield::Draw`,
`HoEffectHitLine::Draw`, `HoEffectStun::Draw`) take their material from
`AnimDataMgr.GetMaterialNum(AniDataIndex)`, the image of the sequence being
drawn; they formerly also set `TwoSide` on the image slot numbered like the
sequence. Image materials are created two-sided, so the visible result is
unchanged. An image slot that never loaded has material −1: those path draws then
submit nothing, and the shield still draws its billboard and under-pattern.

---

## Layer 2 — Old-Gen `cASSAEFFECT` (sinbaram layer)

### `cASSAEFFECT`
**File:** `src/presentation/effects/AssaEffect.h:57`

The base class for all "Assa" sinbaram-style sprite effects. Instances live in the global C-style pool:

```cpp
// src/presentation/effects/AssaEffect.h:523-524
extern int Assa;                                   // most-recently-allocated slot index
extern cASSAEFFECT *cAssaEffect[cASSAEFFECT_MAX + 1]; // 5000 pooled pointers + unvisited overflow slot
extern int cAssaEffectEnd;                         // one past the highest slot that may hold an effect
```

`GetAssaEffect` (every allocation, `SetAssaEffect` included) returns the first
free slot below `cAssaEffectEnd` or raises it; `MainAssaEffect` lowers it past
the freed slots at its top. The tick, the draw queue and the searches by code
stop there, so an empty pool costs nothing instead of 3.9 microseconds a tick
and frame; a slot filled without `GetAssaEffect` must lie below the end.

Key fields:

| Field | Type | Meaning |
|-------|------|---------|
| `Holders` / `Retired` | `int` / `bool` | Effects holding a raw pointer to this one, and whether the pool released it (see [full pools and held effects](effects-sinbaram.md#effect-spawning)) |
| `MOVECODE` | `DWORD` | Movement mode bitmask (see `ASSA_*` constants) |
| `MOVECODESUB` | `DWORD` | Secondary code when main is already set |
| `CODE` | `DWORD` | Effect identity code; used for lookup/stop |
| `Time` | `int` | Current tick count |
| `Max_Time` | `int` | Total lifetime in ticks (70 ticks = 1 second) |
| `Bone` | `int` | Bone attachment index |
| `szFileName[128]` | `char[]` | Texture filename |
| `Power` | `int` | Effect power level |
| `Face` | `smFACE2D` | 2D sprite face descriptor |
| `Mesh` | `shared_ptr<const HoEffectResMesh>` | Shared immutable native effect model and image directory |
| `MeshPose` | `optional<smLib3d::Pose>` | Independent model animation and placement |
| `MeshBlend` | `Render::BlendMode` | Blend captured for each draw |
| `Mat` | `int` | Material number |
| `Obj` | `smLib3d::Index` | Optional character node, bound to the model pinned by `CharacterPose`; absent = `NoIndex` |
| `CharacterPose` | `optional<smLib3d::Pose>` | Per-effect character attachment sampling |
| `Posi` | `POINT3D` | World position |
| `Angle` | `POINT3D` | Orientation |
| `DesPosi` | `POINT3D` | Destination (for `ASSA_MOVE`) |
| `MoveSpeed` | `POINT3D` | Per-tick movement delta |
| `GatherSpeed` | `int` | Speed for `ASSA_MOVE_GATHER` |
| `Gravity` | `int` | Gravity value |
| `pChar` | `smCHAR*` | Attached character (source) |
| `desChar` | `smCHAR*` | Destination character |
| `Color` / `BackUpColor` | `sASSACOLOR` | RGBA color state {R,G,B,A} |
| `Size` / `ReSize` | `sASSASIZE` | Sprite dimensions {SameSize, w, h} and resize animation |
| `FACE_TYPE` | `int` | `ASSAFACE_BILLBOARD`=0, `ASSAFACE_WORLD`=1, `ASSAFACE_SCALE`=2, `ASSAFACE_TRACE`=3 |
| `AniCount`/`AniDelayTime`/`AniMaxCount`/`AniMatIndex[10]`/`AniReverse` | various | Frame animation state |
| `NotFadeIn` / `NotFadeOut` | `int` | Disable fade-in/fade-out |
| `AlphaAmount` / `MaxAlphaAmount` | `float`/`int` | Current and max alpha |
| `Temp[10]` / `fTemp[10]` | `int[]`/`float[]` | Scratch for subclass-specific state |
| `cAssaTrace` | `cASSATrace*` | Linked list for face trace rendering |
| `MyPointerFlag` | `int` | Whether this effect belongs to the local player |

**`MOVECODE` flag constants** (defined at `src/presentation/effects/AssaEffect.h:14`):

| Constant | Value | Meaning |
|----------|-------|---------|
| `ASSA_ROTATE` | `0x0000000F` | Self-rotation |
| `ASSA_MOVE` | `0x000000F0` | Linear movement |
| `ASSA_ANGLE_ROTATE` | `0x00000F00` | Angular rotation |
| `ASSA_CHAR_POSI` | `0x0000F000` | Track character position |
| `ASSA_MOVE_ANGLE_SPEED` | `0x000F0000` | Move at angle+speed |
| `ASSA_DECRESIZE` | `0x00F00000` | Scale decreasing animation |
| `ASSA_INCRESIZE` | `0x0F000000` | Scale increasing animation |
| `ASSA_MOVE_GATHER` | `0xF0000000` | Attract-to-center particle |
| `ASSA_MOVE_SPREAD` | `0x70000000` | Outward spread (exception bit pattern) |
| `ASSA_MOVE_RANDOM_ROTATE` | `0x70000001` | Ball rotate (exception) |

The base uses explicit member defaults and allocates one `cASSATrace`. Its native shared model/pose members prohibit whole-object byte clearing.

### `cASSAFACE` (inline `Main` + `Draw`)
**File:** `src/presentation/effects/AssaEffect.h:187`

Inherits `cASSAEFFECT`. `Main()` handles fade-in/fade-out over the first and last 25.5% of `Max_Time`, and steps through the `AniMatIndex[]` array at `AniDelayTime` intervals. `Draw()` submits a `smFACE2D` to `smRender` using the Direct3D Immediate Mode path.

### `cASSAMESH`
**File:** `src/presentation/effects/AssaEffect.h:358`

Inherits `cASSAEFFECT`. `Main()` advances the effect's frame counter and signed RGBA fade. `Draw()` preserves the current tint, submits its own native pose through `DrawMesh(AniCount * 160, ...)`, and restores the tint. Resource lifetime, timing units and blend ownership follow [the Assa reference](effects-sinbaram.md#cASSAEFFECT-base-class).

### `SetAssaEffect()`
**File:** `src/presentation/effects/AssaEffect.h:488`

```cpp
int SetAssaEffect(int MaxTime, char *FileName, smCHAR *pChar, POINT3D *pPosi,
                  int AddHeight=0, int BlendType=0);
```

Allocates a slot in `cAssaEffect[]`, loads the texture, sets `Assa` to the index, returns the index. Callers then configure `cAssaEffect[Assa]->MOVECODE`, `MoveSpeed`, `Size`, etc. directly.

### Pool management functions
**File:** `src/presentation/effects/hoAssaParticleEffect.cpp`

```cpp
int  GetAssaEffect();                                      // line 6089: find first NULL slot in pool; returns -1 if full
int  StopAssaCodeEffect(smCHAR *pChar, int code, int setTime=0); // line 6058: accelerate effect to near-end
BOOL GetAssaUseEffect(smCHAR *pChar, int code);           // line 5989: check if pChar has effect with code active
bool GetAssaContinueSkill(int skillCode);                  // line 5995: check ContinueSkill[] table
bool AddAssaCodeEffectTime(smCHAR *pChar, int code, int time); // line 6037: extend/reset effect lifetime
```

`StopAssaCodeEffect` scans the full pool for entries where `pChar` matches and `CODE == code`, then sets:
- `Time = Max_Time - 70*4` when `setTime==0` (forces fade-out with ~4 seconds left)
- `Time = Max_Time - setTime` otherwise

`AddAssaCodeEffectTime` resets `Time` to `0` and sets `Max_Time = time` for matching entries — used to extend or refresh persistent buff effects without re-creating them.

`GetAssaContinueSkill` iterates `ContinueSkill[0..9]` (declared `extern sSKILL ContinueSkill[10]` at `src/game/skills/sinSkill.h:570`) and returns `true` if any entry has `Flag != 0` and `CODE == skillCode`. This bridges effect layer 2 to the sinbaram skill system.

---

## Layer 2 — `Assa*` Composite Effect Classes

These classes in `src/presentation/effects/AssaParticle.h` inherit from `cASSAEFFECT` (or `cASSAFACE`) and add multi-component orchestration. They are instantiated by the `AssaParticle_*` free functions and stored in `cAssaEffect[]` like any other effect.

### `cASSAPARTSHOT`
**File:** `src/presentation/effects/AssaParticle.h`

Projectile effect (Laser, Spark, Water, Fire, Ice, BigFire, ChainLighting). Contains `ShootingAngle`, `DestAngle`, `Velocity`, `ChainLightingFlag`, `CharList[20]`. Shot-type constants: `ASSA_SHOT_LASER`=100, `ASSA_SHOT_SPARK`=120, ..., `ASSA_SHOT_PARKSPARK`=200. The `SetChainLighting(smCHAR**, count)` method enables chain-lightning behavior.

`AssaRayShot(type)` names the ray shots (`ASSA_SHOT_LASER`, `LASER2`, `LASER3`, `RAY3`, `JUDGEMENT`): a ray texture
swept from the start to the destination (`Ray01`, `Ray02`, `Ray03`, `Ray04.bmp`). `AssaParticle_TigerCannon` draws
`RAY3`; `AssaParticle_Judgement(caster, target, start, hit)` draws `JUDGEMENT` from the casting hand to 32 units above
the target with its start script at the hand and its hit at the target (ePT 0x598e4d).

`SetChainLighting` copies `count` native `smCHAR*` elements into the projectile's
own target array, preserving order, then sets `CharCount` and `ChainLightingFlag`.
The copy size is `sizeof(CharList[0]) * count`, not four bytes per target. These
are in-process pointers (eight bytes in the supported builds), not serialized
object IDs. The setter clamps `count` to `0..20` (the array capacity) and keeps
the first targets in order; it does not select targets. Chain Lightning passes
`dmSelected_CharCnt`, which `SKIL_ATTACK_CHAR_MAX` (42) bounds rather than 20, so
the clamp, not the caller, keeps the copy in bounds. Actors are borrowed, not
owned, and must remain valid when the projectile reaches its impact branch.
For `ASSA_SHOT_SPARK`, that branch calls `CelestialChainLighting` only when
`CharCount >= 2`; it still emits the first-impact spark with a single target.

`AssaRunicGuardianBossHit::Start` has the same native-pointer copy contract for
its separate `CharList[100]` when `charCount > 0`, clamping the count to 100.
Its caller owns target selection (Babel passes at most 32). Neither array is a
packet or disk representation; fixed-width target serials remain separate.

### `cASSAPARTSPARK`
**File:** `src/presentation/effects/AssaParticle.h:66`

Spark/burst effect with radial spread.

### `cASSAChar`
**File:** `src/presentation/effects/AssaParticle.h:125`

Persistent character-body effect (enchant glow, class-up particle, etc.). Stores up to 3 `EnchantPartNum[]` particle IDs. `Start(smCHAR*, int code, int maxTime, float delay)`. Code constants are the `ENCHANT_WEAPON*` / `HOLY_ACTION` / etc. values defined at `src/presentation/effects/AssaParticle.h:88`.

**Code constant table** (`src/presentation/effects/AssaParticle.h:88`):

| Constant | Value | Meaning |
|----------|-------|---------|
| `ENCHANT_WEAPON` | 80 | Base weapon enchant glow |
| `ENCHANT_WEAPON_FIRE` | 100 | Fire enchant |
| `ENCHANT_WEAPON_ICE` | 200 | Ice enchant |
| `ENCHANT_WEAPON_LIGHT` | 300 | Lightning enchant |
| `ENCHANT_MEMBER_JIN` | 400 | Member Jin enchant |
| `IMPULSION_LIGHT` | 500 | Impulsion Light effect |
| `HOLY_ACTION` | 700 | Holy action body glow |
| `DRASTIC_ACTION` | 750 | Drastic action body glow |
| `HOLY_VALOR_JANG` | 800 | Holy Valor (caster) |
| `HOLY_VALOR_MEMBER` | 900 | Holy Valor (party member) |
| `DRASTIC_SPIRIT_JANG` | 1000 | Drastic Spirit (caster) |
| `DRASTIC_SPIRIT_MEMBER` | 1100 | Drastic Spirit (member) |
| `WINDY_ACTION` | 1200 | Windy action |
| `HOLY_MIND_ATTACK` | 1300 | Holy Mind Attack |
| `STOP_PART_FLAG` | 1399 | Sentinel: marks end of persistent-part range |
| `AGING_BODY` | 1400 | Aging Body debuff visual |
| `FURY_EYE1` | 1401 | Fury monster eye effect |
| `CLAN_MONSTER_PART1` | 1402 | Clan monster body particle |
| `PIGON_HAND_FIRE` | 1403 | Pigon hand fire |
| `CLASS_UP_PART1` | 1404 | Class-up weapon glow |
| `IRON_MONSTER_CHAINGOLEM1` | 1405 | Chain Golem body effect |
| `IRON_MONSTER_RUNIC_GUARDIAN_HAND1` | 1406 | Runic Guardian hand |
| `SHELLTOM_WEAPON` | 1407 | Shelltom weapon glow |
| `ICE_MONSTER_CHAOSKARA_STAFF` | 1408 | Chaos Kara staff ice |
| `ICE_MONSTER_VALENTO_BODY` | 1409 | Valento body ice |
| `MONSTER_SPIDERTROOPER` | 1410 | Spider Trooper |
| `EFFECT_FIRECRACKER` | 1411 | Firecracker event effect |
| `MONSTER_KELVEZU_CIRCLE` | 1412 | Kelvezu circle |

### `cAssaTraceCharMeshParticle`
**File:** `src/presentation/effects/AssaParticle.h:193`

Traces a mesh that follows a character. `AttachFlag` controls whether position is locked to the character each frame. `LiveTime=-1` means perpetual. Used for persistent weapon or body trails.

### `ActorRef` and `AssaCharacterTrail`
**Files:** `src/presentation/effects/ActorRef.h/.cpp`, `src/presentation/effects/AssaParticle.h/.cpp`

`ActorRef` is how an effect names its actor. `ActorRef::Of(actor)` records the pointer, the actor's
`dwObjectSerial`, and whether it is the local player. `Resolve()` returns the actor only while it is open
(`Flag`), animated (`MotionInfo`) and, for any other actor, still the one the effect started on (same serial in
the slot). A local reference resolves to the current `lpCurPlayer`: about once a minute `PlayPat3D` copies the
player into another object (`SelectRotPlayer`, unless a skill or displayed buff is active), and the previous
object keeps its `Flag` and serial. `smCHAR::Close()` clears `FlagShow`, so the Assa draw loop's `FlagShow`
gate no longer passes for a closed actor either.

`AssaCharacterTrail` is the one trail drawn between two points of an actor over its last 32 animation samples,
30 frames apart (two vertices and two triangles per sample, up to 62 triangles). The sample frame is the
existing unsigned `actor.frame - sample * 30`, clamped to `MotionInfo->StartFrame`. Each instance owns its
vertices, faces, texture links and material, so overlapping trails keep their own textures. `Main` ends the
trail once `Resolve()` fails and otherwise keeps the legacy timing (`LiveTime` effect ticks counted from the
start, `StartDelay` ticks before drawing); `Draw` submits nothing for an unresolved actor and restores the
geometry tint it changed. Two kinds supply the points:

- `cAssaMotionBlur` (monster and NPC swings, `AssaMotionBlur`): two nodes of the body the blur started on,
  evaluated once per sample on a retained Pose through the explicit Pose overload of `smCHAR::GetNodeTransform`,
  then scaled relative to the actor by `Scale`. A later model replacement does not rebind the nodes. It draws
  with tint alpha 0 unless `SetAlpha` gives another.
- `AssaSkillWeaponMotionBlur` (`SkillWeaponTrail`, default texture `ft3_boneCrash.bmp`): the base and tip of the
  right-hand weapon (`HvRightHand.SizeMax`), tilted 9 degrees for two-handed weapons.

### `AssaSkillParticleAura`
**Files:** `src/presentation/effects/AssaParticle.h/.cpp`; `AssaParticle_CharAura`, `AssaParticle_BoneParticles` and
`AssaParticle_ParticleShot` in `hoAssaParticleEffect.cpp`

One to four particle scripts on an actor, followed through an `ActorRef`, for a number of effect ticks. It is
both the ePT aura (0x54382d/0x5438bb) and the ePT tier-5 hand and weapon objects (0x543383 Final Spear, 0x541172
Evade Shot, 0x542110 Holy Benedic, 0x541e52 Crescent Moon), which share its end rule:

- **Anchor.** `AuraAnchor::Feet` keeps the scripts at the actor's position (the ePT aura adds no height).
  `Weapon` uses the `Bip weapon01` node, else `Bip01 R Hand`; `LeftHand` uses `Bip01 L Hand`, evaluated at the
  actor's frame. On a bone the first script follows by position and the others are attached to the emitter.
- **End.** The particles end `FadeTicks` (140, two seconds) before the end, or as soon as the actor cannot be
  resolved (closed, slot reused, no motion), is in the dead motion or stands on a village field. Then the time
  jumps to the fade, the following scripts fast-stop and attached ones stop; the effect keeps following the actor
  during the fade. An extension during the fade restarts the scripts. Destroying the effect stops whatever it
  still holds.
- **Visibility.** Every tick the particles hide with the actor (`FlagShow`).

`AssaParticle_CharAura(names, actor, seconds, code, anchor)` is the skill aura (Power Enhancement's two scripts on
the weapon, ePT 0x540728): `AuraTicks(seconds)` = (seconds + 2) * 70,
and it extends the running aura of that code on that actor instead of starting another.
`AssaSkillParticleAura::Find(actor, code)` looks it up among the live auras; the aura also carries the code in
`CODE` and its resolved actor in `pChar`, and `HasPlayerBuff` (tier 5) refuses a recast of Holy Benedic or Talaria
while it runs. `AssaParticle_BoneParticles(names, actor, ticks, anchor)` is a hand or weapon object: it never merges
with another. Their times: Final Spear `AuraTicks(2)`, Evade Shot and Holy Benedic `AuraTicks(3)`, Crescent Moon
3 * 70 + 40 with two copies of its script.

`AssaParticle_CharParticleAhead(name, actor, distance, height)` plays a one-shot ahead of the actor's facing
(Soul Shock's burst 24 units ahead, ePT 0x5967a0; Evade Shot; Evil Maple).

`AssaParticle_RollingSmashTornado(actor)` is Rolling Smash's third-event tornado (ePT 0x59560d): `Tornado.ASE` 70
units below the caster's feet, three frames of 20 ticks, rising 200 and turning -200 per tick. ePT places it at
the local player for every caster; it plays at the caster here.

`AssaParticle_WeaponOrbit(first, second, actor, seconds, code)` is Hyper Sonic's glow (`AssaSkillWeaponOrbit`, ePT
0x5409e6): the scripts first, second, first, second on two points orbiting the held weapon, the radius swaying
between 500 and 2000 by 5 and the angle turning 140 per tick, for `AuraTicks(seconds)`. It ends at once, particles
hidden, when the weapon leaves the hand, the actor dies, closes or enters a village, or the buff reaches its last
140 ticks; a recast lets the running glow keep two fade spans (ePT 0x59467f). `WeaponOrbitPoints` places the two
points for it and for the class-up glow (`AssaClassUpWeapon`, 1000 to 1600 by 10, turning 70): the blade point by
weapon kind (javelin, sword, claw, wand, bow at 45 degrees, others half the length; a left-hand bow at 90 degrees),
tilted for a two-handed hold and carried by the hand's world matrix. An empty hand or an off-hand weapon other than
a bow ends either glow.

`AssaParticle_LightingJavelin(from, to, hitBurst)` flies the light3 lightning arrow (`AssaSkill3LightingJavelin`)
and bursts `AssaParticle_Sprak(position, burst)` where it lands: five sparks, a flash and the burst script
(`SparkBurst`, `DivineLightning`, by default). Thunder Roop flies it from the weapon to 28 units above the target with
`Skill5ArcherThubderRoopShot2` as the burst (ePT 0x42b8ce, 0x595868).

`AssaMovingParticle` carries one script along a straight line, moving by its velocity and drift each tick for 200
ticks or until the script ends, and stops the script when destroyed (ePT 0x536f3d). `AssaParticle_PrimaIgnis(caster)`
starts it 30 units before the magician, 10000 up, flying a sixth of that offset per tick (ePT 0x5961ec).

`AssaParticle_ParticleShot` can carry a second script that flies with the first and stops on the hit (Piercing Ice:
the ePT projectile 0x542924 owns both).

### Third-tier skill effect classes

All named `AssaSkill3*` in `src/presentation/effects/AssaParticle.h`. Each encapsulates one complex skill visual:

| Class | Skill |
|-------|-------|
| `AssaSkill3Concentration` | Fighter concentration aura |
| `AssaSkill3SwiftAxe` | Fighter Swift Axe blur |
| `AssaSkillWeaponMotionBlur` | Generic weapon motion blur |
| `AssaSkill3BombShot` | Archer Bomb Shot projectile |
| `AssaSkill3BombShotExplision` | Bomb Shot explosion |
| `AssaSkill3ElementalShot` | Elemental Shot (Fire/Lightning) |
| `AssaSkill3Perforation` | Archer Perforation arrow |
| `AssaSkill3MetalArmor` | Mechanic Metal Armor mesh |
| `AssaSkill3SparkShield` | Mechanic Spark Shield |
| `AssaSkill3Vanish` | Mechanic Vanish |
| `AssaSkill3EnergyShield` | Magician Energy Shield |
| `AssaSkill3EnergyShieldDefence` | Energy Shield hit response |
| `AssaSkill3SpiritElemental` | Magician Spirit Elemental |
| `AssaSkill3DancingSword` | Magician Dancing Sword (state machine) |
| `AssaSkill3DivineInhalation` | Knight Divine Inhalation |
| `AssaSkill3HolyIncantationShot` | Knight Holy Incantation projectile |
| `AssaSkill3HolyIncantationPart` | Knight Holy Incantation body |
| `AssaSkill3HolyIncantationPartHand` | Knight Holy Incantation hand glow |
| `AssaSkill3FlameBrandish` | Knight Flame Brandish (7 particles) |
| `AssaSkill3VigorBall` | Priestess Vigor Ball |
| `AssaSkill3ResurrectionShot` | Priestess Resurrection Shot |
| `AssaSkill3ResurrectionPart` | Resurrection body particle |
| `AssaSkill3Extinction` | Priestess Extinction |
| `AssaSkillVirtualLifeMember` | Priestess Virtual Life member |
| `AssaSkillTriumphOfValhallaPart` | Atalanta Triumph of Valhalla aura |
| `AssaSkillTriumphOfValhallaShot` | Triumph of Valhalla shot |
| `AssaSkill3LightingJavelin` | Atalanta Lightning Javelin |
| `AssaSkill3StormJavelin` | Atalanta Storm Javelin |
| `AssaSkill3SplitJavelin` | Atalanta Split Javelin |
| `AssaRunicGuardianShot` | Runic Guardian monster shot |
| `AssaRunicGuardianBossSkill` | Runic Guardian Boss skill |
| `AssaRunicGuardianBossShot` | Runic Guardian Boss shot |
| `AssaRunicGuardianBossHit` | Runic Guardian Boss hit chain |
| `AssaSkyParticle` / `AssaSkyMeteoParticle` | Sky/Meteo area particles |
| `AssaShelltomShot` / `AssaShelltomUpWeapon*` | Shelltom monster projectiles/weapon glows |
| `ParkAssaChaosKaraMeteo` | Chaos Kara Meteo |
| `ParkAssaLizardfolk` | Lizardfolk projectile mesh |
| `AssaClassUpWeapon` | Class-up weapon glow (`WeaponOrbitPoints`) |
| `AssaSkillWeaponOrbit` | Hyper Sonic weapon glow (`WeaponOrbitPoints`) |
| `AssaMovingParticle` | A script carried along a line (Prima Ignis) |
| `AssaNatureSnow` | Nature snow ambient |

### `hoAssaParticleEffect` free functions

**File:** `src/presentation/effects/hoAssaParticleEffect.h`

This is the public API for triggering Assa effects. Each function typically:
1. Calls `GetAssaEffect()` to reserve a slot in `cAssaEffect[]`.
2. `new`s the appropriate `cASSAEFFECT` subclass.
3. Calls `->Start(...)` on it.
4. Assigns `cAssaEffect[i] = effect`.

Selected examples:

```cpp
// Simple positioned particles
int  AssaParticle_LineIn(POINT3D*, char* texName, int continueTime, int speed);
int  AssaParticle_LineOut(POINT3D*, char* texName, int continueTime, int speed);

// Skill/buff body effects
int  AssaParticle_HolyValor_Jang(smCHAR*, int maxTime);
int  AssaParticle_EnchantWeaponFireJang(smCHAR*, int maxTime);
int  AssaParticle_Windy(smCHAR*, int maxTime);

// Shot projectiles
int  AssaParticle_LightShot(POINT3D* pPosi, POINT3D* pDesti);
int  AssaParticle_FireShot(POINT3D*, POINT3D*);
int  AssaParticle_IceShot(POINT3D*, POINT3D*);

// Monster effects
void AssaParticle_MonsterPigonHand(smCHAR*);
void AssaParticle_MonsterIronRunicGuardian(smCHAR*, smCHAR* destChar);

// Class 4 (newest) skills — note: these are defined in hoAssaParticleEffect.cpp,
// NOT in HoNewEffectFunction.cpp (which has a separate CelestialChainLighting without the prefix)
void SkillCelestialChainLighting(smCHAR** pCharList, int charCount); // line 693
void SkillArchMageFlameWave(smCHAR*);
void SkillMetalionSphere(smCHAR*, float time, float attackTime);     // in HoNewEffectFunction.cpp
```

**Note:** `SkillCelestialChainLighting` (`hoAssaParticleEffect.cpp:693`) uses `cASSAPARTSHOT` with `ASSA_SHOT_SPARK` and sets chain-lighting via `SetChainLighting()`. It is separate from `CelestialChainLighting` (no `Skill` prefix) in `HoNewEffectFunction.cpp:663`, which uses `HoEffectType_Attach_AvaterToAvater` and `g_NewParticleMgr`.

---

## Layer 3 — New-Generation Script-Driven Particles

### `HoNewParticle`
**File:** `src/presentation/effects/HoNewParticle.h:445`

Individual particle state. All fields are floats. Key fields:

| Field | Meaning |
|-------|---------|
| `Weight` | Gravity multiplier |
| `Size` / `SizeStep` | Size and per-tick delta |
| `SizeExt` / `SizeExtStep` | Tail-trace length for `TYPE_FOUR` |
| `LifeTime` / `Age` | Lifetime in seconds and elapsed age |
| `EventTimer` | Separate timer for event triggering |
| `Color` / `ColorStep` | RGBA and per-tick delta |
| `WorldPos` | Emitter-relative world origin |
| `LocalPos` / `Dir` / `DirStep` | Local position, velocity, acceleration |
| `PartAngle` / `LocalAngle` | Per-particle and local rotation |
| `TraceList` | `TraceRing<Float3>`, newest first, for `TYPE_FOUR` trace segments: one ring per particle that grows to the trail's length, so a frame's new point and dropped oldest move no memory (1000 trails of 20 points: 3.6 microseconds a frame instead of 31.5 with `std::list`) |
| `CurrentEvent` | Iterator into `HoNewParticleEventSequence::Events` |

`inline bool Main(float timeDelta, int partType)` (`src/presentation/effects/HoNewParticle.h:545`) integrates position, color, size, angles, and handles `TYPE_FOUR` trace recording. Returns `false` when dead (`Age >= LifeTime`).

**Particle types** (`ParticleType` enum, defined at `src/presentation/effects/HoNewParticle.h:436`):

| Constant | Meaning |
|----------|---------|
| `TYPE_ONE` | Camera-facing billboard |
| `TYPE_TWO` | World-aligned, floats upward |
| `TYPE_THREE` | Camera Y-axis only billboard |
| `TYPE_FOUR` | Trace ribbon; `SizeExt` controls trace length |

### `HoNewParticleEvent_*` classes
**File:** `src/presentation/effects/HoNewParticle.h:110+`

Each subclass modifies one particle property at a given time:

| Class | `EVENT_ID` constant | Value | Property modified |
|-------|---------------------|-------|-------------------|
| `HoNewParticleEvent_Alpha` | `EVENT_ID_ALPHA` | 0x01 | Alpha only |
| `HoNewParticleEvent_Color` | `EVENT_ID_COLOR` | 0x02 | Full RGBA color |
| `HoNewParticleEvent_RedColor` | `EVENT_ID_REDCOLOR` | 0x03 | Red channel |
| `HoNewParticleEvent_GreenColor` | `EVENT_ID_GREENCOLOR` | 0x04 | Green channel |
| `HoNewParticleEvent_BlueColor` | `EVENT_ID_BLUECOLOR` | 0x05 | Blue channel |
| `HoNewParticleEvent_Velocity` | `EVENT_ID_VELOCITY` | 0x07 | 3D velocity |
| `HoNewParticleEvent_VelocityX/Y/Z` | `EVENT_ID_VELOCITY[X/Y/Z]` | 0x08/0x09/0x0A | Individual axis velocity |
| `HoNewParticleEvent_EventTimer` | `EVENT_ID_EVENTTIMER` | 0x12 | Resets `EventTimer` (for looping events) |
| `HoNewParticleEvent_Size` | `EVENT_ID_SIZE` | 0x13 | `Size` |
| `HoNewParticleEvent_PartAngle` | `EVENT_ID_PART_ANGLE` | 0x14 | Particle self-rotation |
| `HoNewParticleEvent_PartAngleX/Y/Z` | `EVENT_ID_PART_ANGLE[X/Y/Z]` | 0x15/0x16/0x17 | Per-axis rotation |
| `HoNewParticleEvent_SizeExt` | `EVENT_ID_SIZEEXT` | 0x18 | `SizeExt` (trace length) |
| `HoNewParticleEvent_LocalAngle` | `EVENT_ID_LOCAL_ANGLE` | 0x19 | Local rotation |
| `HoNewParticleEvent_LocalAngleX/Y/Z` | `EVENT_ID_LOCAL_ANGLE[X/Y/Z]` | 0x20/0x21/0x22 | Per-axis local rotation |

Events marked `IsFade()` have a `NextFadeEvent` pointer to the subsequent event of the same type; `DoItToIt()` interpolates between them over time. Events are sorted by `ActualTime` via `SortEvents()`.

### `HoNewParticleEventSequence`
**File:** `src/presentation/effects/HoNewParticle.h:796`

One emitter "sequence" (think: one emitter within a particle system). Key fields:

| Field | Type | Meaning |
|-------|------|---------|
| `Events` | `vector<HoNewParticleEvent*>` | Sorted event list |
| `EmitRate` | `HoMinMax<float>` | Particles per second (range) |
| `Lifetime` | `HoMinMax<float>` | Per-particle lifetime in seconds |
| `Loops` | `int` | 0 = infinite, N = emit N×NumParticles total then stop |
| `NumParticles` | `int` | Pool capacity |
| `SpawnDir` | `HoMinMax<D3DVECTOR>` | Initial direction range |
| `EmitRadius` | `HoMinMax<D3DVECTOR>` | Spawn offset from emitter origin |
| `Gravity` | `HoMinMax<D3DVECTOR>` | Gravity vector range |
| `StrTexFileName` | `string` | Texture file path |
| `SrcBlendMode`/`DestBlendMode` | `int` | D3D blend mode (mapped from `BLEND_*` constants) |
| `ParticleType` | `int` | `TYPE_ONE..TYPE_FOUR` |
| `DelayRunningTime` | `float` | Seconds to wait before first emit |
| `FastStopFlag` | `bool` | Force-kill all particles quickly |

`Main(elapsedTime, timeDelta, pos, fadeStopFlag, attachPosFlag)` iterates alive particles, applies gravity, runs their events, and emits new particles.

`Draw` first bounds the live particles in one sphere (`SequenceInView`): their positions' box, plus how far each
particle's local offset or trail reaches (rotations keep the offset's length) and twice its extent, with 1% and one unit
of room for the fixed-point rotations. When `ProjectedGeometry::SphereInView` finds the sphere short of the near
plane, past the far plane or outside a side plane the vertices clip against, the sequence builds no faces; the
particles go on living in `Main`. No benchmark draws these emitters, so the saving (the face building of off-screen
emitters) is not measured.

### `HoNewParticleEmitter`
**File:** `src/presentation/effects/HoNewParticle.h:1376`

Owns a `vector<HoNewParticleEventSequence*>`. `Compile(const char* strScript)` tokenizes a text script and builds the sequence list. Key methods: `Start(startDelay)`, `FadeStop()`, `FastStop()`, `SetPos(D3DVECTOR)`, `SetAttachPos(D3DVECTOR)`.

**Particle script text format** (`.part` files in `bin/Client/Effect/Particle/Script/`), parsed by `HoNewParticleEmitterTokenizer`:
```
ParticleSystem "name" <version> {
  POSITION = (x, y, z)
  EMITRATE = random(min, max)
  LIFETIME = random(min, max)
  NUMPARTICLES = N
  LOOPS = N
  GRAVITY = xyz(x, y, z)
  DELAY = N
  SOURCEBLENDMODE = BLEND_ADDCOLOR | BLEND_ALPHA | etc.
  PARTICLETYPE = TYPE_ONE | TYPE_TWO | TYPE_THREE | TYPE_FOUR
  EventSequence "seqname" {
    SPAWNDIR = xyz(...)
    EMITRADIUS = xyz(...)
    TEXTURE = "filename.tga"
    ...
    initial SIZE = N
    at 0.5 fade SIZE = M
    at 1.0 final COLOR = color(r, g, b, a)
  }
}
```

Parser source: `HoNewParticleEmitter::Compile()` at `src/presentation/effects/HoNewParticle.h:1539`.

### `HoNewParticleMgr`
**File:** `src/presentation/effects/HoNewParticleMgr.h`

Pool of up to `HoNewParticleMgr::Capacity` = 300 emitters, the ePT client's bound (0x12c). Each slot owns its
`HoNewParticleEmitter` (`std::unique_ptr`; emitters own their event sequences and cannot be copied). Global:
`HoNewParticleMgr g_NewParticleMgr`.

```cpp
[[nodiscard]] int Start(const char *fileName, POINT3D pos, float startDelay = 0.f);
[[nodiscard]] int Start(HoNewParticleScriptRes*, POINT3D, float);
void StartOneShot(const char *fileName, POINT3D pos, float startDelay = 0.f);  // nobody keeps the id
void StartOneShot(HoNewParticleScriptRes*, POINT3D, float);
void SetPos(int partID, Float3 pos);          // update emitter world pos
void SetAttachPos(int partID, Float3 pos);    // update + mark attached
void SetStop(int partID);                     // stop emitting; live particles finish their lives
void SetFastStop(int partID);                 // every live particle jumps to its last 3 s
void SetAngle(int partID, POINT3D angle);
bool GetRunning(int partID);
int  RunningCount() const;
void Init();                                  // stops every emitter
```

A particle id is `slot | generation << 9`. `Start` takes the first slot whose emitter no longer runs (or adds one
while below capacity), bumps that slot's generation and returns the id; -1 means the script is unknown, failed to
compile or every slot runs. Every accessor resolves the id against the slot's current generation, so an id kept
after its emitter ended, was reused by another `Start`, or was stopped by `Init` reaches nothing. `Init` keeps the
generations for that reason.

`Start` is `[[nodiscard]]`: a caller either keeps the id and stops the particle, or calls `StartOneShot`.
`HoNewParticleResMgr::AddScript` classifies each script once: `Endless` when an event sequence has no loop count
(`Loops` <= 0) and a positive emit rate, so it never stops on its own. `StartOneShot` cuts an endless script with
a fast stop after 5 s (the ePT objects that own the endless hand and weapon scripts end them within that time), so
no fire-and-forget start can keep a slot for the rest of the session. Finite scripts are not cut.

### `HoNewParticleResMgr`
**File:** `src/presentation/effects/HoNewParticleMgr.h`

Script + texture resource cache (up to `MAX_TOKEN_VECTORS`=512 parsed token vectors).
The current implementation is `src/presentation/effects/HoNewParticleMgr.cpp`.
`LoadScript(char* path)` opens a `.part` file read-only in text mode and assembles
the complete translated payload in a string. Reads append only the byte count
returned by `fread`: on Windows, CRLF translation can leave bytes after that
count which are not part of the text. The string supplies the terminating NUL;
4096-byte read blocks are an I/O granularity, not a script-length limit.

The cache key is the filename without its extension. Existing cached names are
retained; loading the same name again succeeds without replacing the token
vector or reloading its contents. Open/read failures and registration failure
(including the 1024-script capacity) return false. `FindScript(char* name)`
looks the name up in upper case in an index (`ScriptIndex`), without case:
0.11 microseconds instead of 2.7 for the linear scan over the 602 release
scripts. Pointers into the cache remain valid
until `init()` clears it; the vector reserves its entire allowed capacity.
Global: `HoNewParticleResMgr g_NewParticleResMgr`.

The shared startup list, including Assassin/Shaman particles, contains 297
script-load calls. The capacity includes room for these registrations without
evicting older class or world effects. Duplicate names still reuse one entry;
failed file loads do not consume a slot. The reserve and hard limit use the same
`MAX_TOKEN_VECTORS` constant to prevent vector growth from invalidating cached
script pointers. This limit is separate from the 300-emitter pool.

Successful `LoadScript` means **tokenized and cached**, not semantically compiled.
`HoNewParticleEmitter::AddScript` performs the separate emitter compilation when
the effect is started. Consumers must not treat a cached script as proof of
valid event syntax, complete effect composition, or correct gameplay timing.

`SearchingAddTexture(const char* directory)` (`src/presentation/effects/HoNewParticleMgr.cpp:125`) scans a directory with `FindFirstFile`/`FindNextFile` and calls `AddTexture()` for each file found. This pre-loads the texture name cache. **It is only called conditionally** when `#ifdef _EFFECT_RES_LOADING_` is defined and `HoEffectResLoadingFlag` is true (`src/presentation/effects/HoEffect.cpp:13470-13474`). Under normal gameplay, textures are loaded on demand.

---

## Monster particle scripts

**Files:** `src/presentation/effects/MonsterParticles.h/.cpp`; test `monster-particles` (`tests/MonsterParticleTests.cpp`)

The later monsters (Iron Core, the lizards, Sea of Abyss, Deep Sea Temple, Heart of Fire, Crystal Nest, Land of Nurwn)
have particle scripts in `Effect\Particle\Script\` named after them. The ePT client plays them by sound code from four
places, and `MonsterParticles` holds the same rules as data:

| Moment | ePT | Here | Usual rule |
|---|---|---|---|
| Attack motion begins | BeginAttack 0x41e285 | `BeginAttack_Monster` | Draxos's sword trail on key `H` |
| Skill motion begins | BeginSkill 0x41e3dd | `BeginSkill_Monster` | `<Monster>Start` on the monster, key `J`, with a target |
| Skill event | EventSkill 0x426f06 | `EventSkill_Monster` | `<Monster>Skill` on the target, key `J` |
| Attack event | EventAttack 0x43079b | `EventAttack` | `<Monster>Hit` on the target, key `H` |
| Model ready | actor info 0x41befd | `SetTransCharInfo` | `<Monster>Body` on a bone for the monster's life |
| Dying motion | draw 0x42034e | `ActorRender` dead branch | `WLordDead` once, key `L`, life 0 |

A rule (`Script`) names the sound code, the moment, the motion key (0 for any: the lizards), the motion event (0 for
any; Draxos's skill and Oblanko's hit change script on the second event), the place (the monster or its target), and
whether a target is needed (Acero, Chalybs and Greedy start without one). Every script plays as
`AssaParticle_CharParticle`, 10 units above the feet. Some monsters change script by key: Greedy hits with `GreedyHit1`
on `H` and `GreedyHit2` on `J`, Midranda the other way round, Yagditha, Aragonian and Deius have a second hit on `K`
or `I`. Body scripts (`BodyScript`) follow a bone with `cAssaTraceCharMeshParticle` under one code per monster, so a
monster carries them once; Midranda has five (upper arms, pelvis, both hands), Greedy one on each hand. A player's
summoned Draxos, Greedy or Midranda (`Brood` `smCHAR_MONSTER_USER`) plays no scripts and no body; it strikes with
`MONSTER_HULK_HIT1` 70 units ahead and 42 up instead. `LoadScripts()` registers every named script at `InitEffect`;
the particle resource table holds 1,024 scripts.

Four monsters also run a helper of their own (`PlayHelpers`). Draxos's skill (`J`) and attack (`H`) motions draw a
`cAssaMotionBlur` between `Bip01 Wapon01` and `Bip01 Wapon02` for 70 ticks at scale 1.5 with
`DraxosSwordEffect.bmp` (ePT 0x59f238; the trail picks that texture by Draxos's sound code). Crystal Wraith's skill
bursts `CrystalWrathSkill` at the target's feet (ePT 0x596c47 also makes a shot of type 220 with nothing to draw;
220 is Judgement's ray here, so it is not made). Aragonian's skill fans five `AragonianFlameWave` scripts twice from
30 units ahead and 74000 up (`AssaMovingParticle`, 5 units ahead and 18 or 9 down per tick; ePT 0x596ccb, 0x59707a).
Grangium's attack flies `ASSA_SHOT_SPARK2` (230), the homing spark at width 4000 with no burst on arrival, from 78
units above it to 19 above the target (ePT 0x597429).

Six monsters shoot with the older effect objects, under the ePT codes (`HoEffect.h`, 29008-29017 and 60752), in
their `EventAttack` and `EventSkill_Monster` cases:

| Monster | Moment | Effect |
|---|---|---|
| Inferno (`H`, `J`), Witch Lord (`H`) | attack | `MONSTER_INFERNO_SHOT1` / `MONSTER_WLORD_SHOT1` from 32 above the feet to 24 above the target's, gated like the Imp's shot: the Figon fireball's tracker and `HoParticleSystem` (Witch Lord's blue, 24 to 12 wide); on arrival `MONSTER_INFERNO_HIT1` / `MONSTER_WLORD_HIT1`, the meteor blast with `ParticleMeteo4/5` and `Meteo2` or `ParticleWitchLord1/2` and `Meteo4` (blue light) |
| D-Mystery | attack `H` | `MONSTER_DMYSTERY_SHOT1`, the Shadow Imp's dark shot on `MaterialNum[9]` (`darkM.tga`); on arrival `MONSTER_DMYSTERY_HIT1`, the black hole blast with `RBlackHole` and `ParticleMeteo1_red` |
| D-Mystery | skill `J` | `MONSTER_DMYSTERY_SHOT2`, the Shadow's skill shot (mesh `PatObj[24]`) with `DMysteryParticle1/2` and `DMysterySkill` |
| I-Bomber | attack `H`, skill `J` | `MONSTER_IBOMBER_SHOT`, the Mechanic Bomb's flight with its own mesh (`PatObj[19]`, `MonsterIBomber.ini`) from 30 (60 for the skill, level 10) up to the target's feet; it bursts as the Mechanic Bomb's blast with the `MonsterIBomberHit_*` sprites and a dim light, the bombs 35 wide at level 10 |
| Shogoth | skill `J` | `SKILL_MORTAL_BLOW` (the Fighter's tier-5 effect: Triple Impact with a 600 flash, 1600 speed and 18-wide sparks) 10 above the target, with the swing sound |
| Shogoth | attack `H` | `EFFECT_NORMAL_HIT1` and a dark red light 10 above the target |
| Najan | attack `H` | `AssaParticle_ParticleShot` flying `MonsterNajanHit` onto `MonsterNajanHitEffect` |

Inferno's hands burn as the Figon's (`StartHandEffect`) with `MONSTER_INFERNO_POWER1` (`Power3.ini`, sparks
`MONSTER_INFERNO_PARTICLE1` of `FireParticle3.ini`), it fades when it dies as the Figon does, and D-Mystery's hit lands
at once like the Shadow's (`PlayAttack`). Witch Lord's skill sets `LastSkillParam` 0 when it begins and 1 at its event,
as ePT does. `InitEffect` loads 92 sprite images and 102 sequences; their buffers hold 200 each (a load past the end
fails), which the balance suite's `EffectLoaderTests` checks.

ePT names five scripts no client ships (`LavaArmorStart`, `FlamoHit2`, `QuartzBatBody`, `QuartzSaurusBody`,
`AragonianBody`); they are left out. The test loads every named script from the test client and checks the rules for
keys, events, targets and summoned monsters.

---

## Assassin and Shaman skill resources

`InitEffect()` in `src/presentation/effects/HoEffect.cpp` registers 17 Assassin
and 29 Shaman particle scripts directly through `g_NewParticleResMgr.LoadScript`,
alongside the existing class and world-effect registrations. These calls follow
the existing startup order: particle texture reset, script registration,
then optional texture preloading. They do not belong in the class gameplay
handlers under `src/game/skills/tempskron` or `src/game/skills/morion`.

Registration uses the same cache and lifecycle as all other `.part` effects.
`LoadScript` reports failure as documented above; `InitEffect()` does not check
individual script-load return values or abort startup when a script is missing.
Calls are synchronous on the effect initialization thread; concurrent
loading/reset is not supported. There is no second resource manager, class
discriminator or class-specific resource lookup API.

These calls register particle tokens only. They do not allocate active emitters,
choose attachments, play audio, enable a character, define skill IDs, bind
animations, or execute a combat handler. `Haunt1` is deliberately absent from
startup registration because its event syntax is invalid as described below.
Registering the other components does not make Assombrar complete.

The other parts of a skill retain their existing owners: `sinSkill_Info.h/.cpp`
hold definitions and stat tables, class modules hold `F_*` handlers,
`sinSkill.cpp` owns skill-button mappings and `LoadUseSkillImage`, and
`presentation/audio/effectsnd.cpp` owns `SkillSoundWav`. `SkillSub.cpp` dispatches
gameplay use; `shared/ActorSkillActivation.cpp` and `ActorSkillEvents.cpp` trigger
presentation through `presentation/effects` controllers. Resource registration
does not replace those activation, animation-event or server-validation paths.

### Asset fixtures and validation

`tests/ClassSkillAssetsTests.cpp` owns the T1–T4 resource fixtures for the
`class-skill-assets` test. These are private test data, not a production API or
an alternative skill registration system. They are compiled only into
`PristonCompanionSkillTests`; neither game executable includes the fixtures.
They do not enable character creation, skill activation, server damage
processing, or startup preloading.

Runtime skills follow the existing ownership described in
[`src/game/skills/README.md`](../../src/game/skills/README.md): class handlers
belong to the tribe/class modules, shared actor activation and animation events
dispatch presentation, and the effect managers own resource loading and effect
lifetimes. The fixtures do not replace any of these paths.

| Class fixture | Animation index | Button directory | Skill sound directory |
| --- | --- | --- | --- |
| Assassin | `char/tmABCD/M6bip.inx` | `image/Sinimage/skill/Assassin/Button/` | `wav/Effects/Skill/Tempskron/` |
| Shaman | `char/tmABCD/M7Bip.inx` | `image/Sinimage/skill/Shaman/Button/` | `wav/Effects/Skill/Morion/` |

All paths are relative to `bin/Client`. The test iterates the immutable fixtures
directly; there is no runtime class/name lookup API or fallback selection.

Each class fixture contains 16 entries in skill-button order: four entries per
tier, T1 through T4. Each entry provides a button stem, candidate particle stems,
and candidate sound filenames. Normal buttons append `.bmp`; selected buttons
append `_.bmp`. Particle stems resolve to
`Effect/Particle/Script/<stem>.part` and also name the particle resource-cache
entry. Sound filenames retain the asset pack's spelling, including `Infes`,
`SoulShork`, `AMichal`, and `BloodyKinght`. Resource bundles have room for the
largest recorded bundle (three components); unused entries are null. This is
not a particle-manager capacity or a limit on the eventual skill controller.

Fixture names and array offsets are not numeric `JOBCODE_*`, `JobBitMask`,
`GROUP_*`, `SKILL_PLAY_*`, or wire/save identifiers. The animation check looks
for imported skill references 163–182 in M6 and 183–202 in M7, then verifies
that normalization clears their unsupported bindings. These ranges identify
input records to inspect; they do not bind imported IDs to executable skills.
Unsupported class skill bindings remain disabled in `AnimationSkillCatalog.cpp`.

Particle and sound associations are **candidates inferred from matching resource
names and skill-button labels**. Parser compatibility is tracked separately from
that association. `ParticleExpectation::Compiles` means the component is expected
to compile in the current emitter parser; it does not mean its visual behavior
has been approved in game. Empty bundles record no candidate, not a claim that a
skill has no visual effect. In particular, the mastery entries and Inner Peace
do not substitute an unrelated class's particles.

Components such as `DarkBolt`/`DarkBoltHit`, `FrostWindBegin`/`FrostWindAttack`,
`MigalStart`/`MigalMember`/`MigalEnd`, and `ScratchAura`/`Scratch1`/`Scratch2` are
not automatically played together. Their order in the bundle does not assign
cast, travel, impact, member-buff, attachment, duration, or cancellation behavior.
Those roles require an explicit skill controller and verification against the
animation events. A summon particle such as `RecallBloodyKnight` is not the
summoned actor model or the server-side companion implementation. Lua mesh groups
are also a separate resource system; these fixtures do not infer Lua scripts
from particle names.

`Haunt1` is recorded as `ParticleExpectation::InvalidEventTiming`. Two of its
sequences contain `fade so partanglez = random(500,1000)` without an `at`,
`initial`, or `final` time selector. The current parser rejects it. No corrected
time, substitute particle, or asset rewrite is implied by the fixture. A controller
must resolve this pending component before treating Assombrar's presentation as
complete; `Haunt2` being loadable does not resolve `Haunt1`.

The `class-skill-assets` CTest entry runs from `bin/Client`. It first populates
250 script slots, then loads the candidate scripts through `LoadScript`, checking
that existing pointers survive and repeated loads reuse cached data. It invokes
the resource manager and emitter directly, not the full `InitEffect()` startup.
Only the test loads the invalid `Haunt1` to verify parser rejection.

The test also checks unique
names/button stems within each class fixture; decodes normal/selected buttons and
the texture basenames referenced by tokenized scripts through `DecodeImageFile`;
compares cached tokens against a complete text-mode read; compiles, advances and
stops loadable emitters; and explicitly verifies rejection of known invalid
components. Sound checks cover the `RIFF` or `JODO` signature and `WAVE` form,
not audible playback or full audio decoding. It reads M6/M7 via `ModelIndex::Read`
and checks that normalization still disables unsupported skill bindings. INX and
particle bytes must remain unchanged. These checks do not render the effects,
validate bone attachments or prove attack/cast synchronization.

## Layer 4 — NewEffect Lua-Scripted Groups

### Effect matrix multiplication and CPU selection

`src/presentation/effects/math/MATRIX4.H` defines the effect-local `matrix4`;
`MATRIX4.CPP` implements its matrix products. This is a separate type from
`smFMATRIX`, not an interchangeable object accessed through a cast. Its storage
is 16 contiguous `float` values (64 bytes), row-major, exposed as `m[4][4]` and
`_11` through `_44`. Its alignment is the natural alignment of `float`, not
16 bytes. The default constructor leaves the elements uninitialized; callers
must initialize every element read by an operation.

`operator*(a, b)` returns the full 4×4 product `a * b`, including the fourth
column. Each element sums four products in the order `((p0 + p1) + p2) + p3`.
The SIMD kernel computes the four columns of a result row in parallel with
separate SSE multiply/add instructions, preserving that order rather than
using a pairwise reduction or fused multiply-add. The normal build's
floating-point rules must be retained; reassociation/fast-math is not part of
this contract. The pairwise `smFMatrixMult` SIMD kernel is therefore not a
drop-in replacement. Unaligned loads/stores access exactly four floats per row;
there is no padding requirement, heap allocation, or matrix-format change.

Runtime selection belongs to `Priston::GetCpuFeatures()` in
`src/core/CpuFeatures.cpp`. On the first non-aliased product, the local selector
queries `CpuFeatureSet::sse` and caches either the SSE or scalar function in a
thread-safe function-local static. Later products use that function without
repeating the CPU query. Architecture/compiler guards only determine whether
the SSE intrinsics can be compiled; they do not substitute for that runtime
capability check. With `PRISTON_ENABLE_X86_SIMD=OFF`, or on a non-x64 target,
this implementation compiles only the scalar kernel. It does not require
AVX/FMA, choose instructions based on vendor, or change global CPU detection.
The math has no mutable shared scratch storage; callers remain responsible for
synchronizing concurrent access to their input/output matrices.

`MatMult(a, b, result)` uses the same selected kernel when the destination is
distinct from both inputs. A destination equal to either input retains the
scalar column-first write order, including reads of already-overwritten values.
That behavior is **not a mathematically correct general in-place product**.
Callers needing one must use `a = a * b` or a separate temporary. A null
destination is invalid; this API has no error return or argument validation.

`HoEffectBoundingSphere::GetPos` and `HoEffectBoundingDoughnut::GetPos` in
`presentation/effects/controllers/HoEffectController.h` compose translation
and rotation matrices with `operator*`, then read `GetLoc`. The row-vector
convention stores translation in `_41/_42/_43`; translating then multiplying
by a rotation rotates that translation. `HoEffectParticleController` invokes
these bounding-volume methods when creating particles. Rotation angles remain
radians, and rotation, look-at, inverse, vector multiplication, random sampling
and emitter timing retain their own implementations. The matrix source is
compiled into both game roles through `cmake/GameSources.cmake`; that membership
does not imply the server runs the visual particle controllers.

### Lua Script Format

Scripts live in `bin/Client/Effect/NewEffect/*.lua`. They use C++ callbacks registered by `PiScript::RegisterFunction()` in `src/presentation/effects/script/PiScript.cpp:38`. Typical structure:

```lua
-- SkillArchMageMeteo1.lua
Begin("Parent");       -- creates HoEffectGroup root
InitPos(0, 20, 0);
End();

Begin("Mesh");         -- creates HoEffectMeshController child
InitMeshName("MG_4-42-20.ASE");  -- prepends "Effect\\NewEffect\\" automatically
InitMaxFrame(20);
InitLoop(1);
InitColor(255,255,255,255);
EventFadeColor(0, 0,0,0,0);
EventFadeColor(0.2, 255,255,255,200);
EventFadeColor(0.4, 0,0,0,0);
End();

Begin("Billboard");    -- creates HoEffectTextureController with BILLBOARD mode
InitTextureName("Res\\TextureHit\\B_e20.bmp");
InitSize(15, 25);
InitBlendType("BLEND_ADDCOLOR");
End();

Begin("BillboardAxial");  -- creates HoEffectBillboardAxialController
...
End();

Begin("ParticleSystem");  -- creates HoEffectParticleController
InitParticleNum(50);
InitEmitRate(10);
InitVelocity(x1,x2,y1,y2,z1,z2);
End();
```

**Important:** The Lua keyword for particle effects is `"ParticleSystem"`, NOT `"Particle"`. `LuaBegin("ParticleSystem")` creates an `HoEffectParticleController` (`src/presentation/effects/controllers/HoEffectMain.cpp:92-97`). `"CreateMesh"` creates a texture controller initialized in `CLASS_EFFECT_CREATE_MESH` mode.

Lua callbacks → C++ mapping (registered at `src/presentation/effects/script/PiScript.cpp:38`):

| Lua call | C++ method | Note |
|----------|-----------|------|
| `Begin("Parent")` | `HoEffectMain::LuaBegin("Parent")` | Creates `HoEffectGroup` |
| `Begin("Mesh")` | `LuaBegin("Mesh")` | Creates `HoEffectMeshController` |
| `Begin("Billboard")` | `LuaBegin("Billboard")` | Creates `HoEffectTextureController` (billboard mode) |
| `Begin("CreateMesh")` | `LuaBegin("CreateMesh")` | Creates `HoEffectTextureController` (create-mesh mode) |
| `Begin("BillboardAxial")` | `LuaBegin("BillboardAxial")` | Creates `HoEffectBillboardAxialController` |
| `Begin("ParticleSystem")` | `LuaBegin("ParticleSystem")` | Creates `HoEffectParticleController` |
| `End()` | `LuaEnd` | Finalizes current controller |
| `InitPos(x,y,z)` | `LuaInitPos` | |
| `InitMeshName(mesh, bone)` | `LuaInitMeshName` | Prepends `"Effect\\NewEffect\\"` |
| `InitTextureName(tex)` | `LuaInitTextureName` | |
| `InitAniTextureName(tex, count, delay)` | `LuaInitAniTextureName` | |
| `InitMaxFrame(f)` | `LuaInitMaxFrame` | |
| `InitLoop(n)` | `LuaInitLoop` | |
| `InitStartDelayTime(t)` | `LuaInitStartDelayTime` | |
| `InitEndTime(t)` / `InitEndTime(t1,t2)` | `LuaInitEndTime` | |
| `InitSize(x,y)` / `InitSize(x1,x2,y1,y2)` | `LuaInitSize` | |
| `InitBlendType("BLEND_ADDCOLOR")` | `LuaInitBlendType` | |
| `InitColor(r,g,b,a)` | `LuaInitColor` | |
| `InitParticleNum(n)` | `LuaInitParticleNum` | |
| `InitEmitRate(r)` | `LuaInitEmitRate` | |
| `InitVelocity(x1,x2,y1,y2,z1,z2)` | `LuaInitVelocity` | |
| `InitSpawnBoundingBox(...)` | `LuaInitSpawnBoundingBox` | |
| `InitSpawnBoundingSphere(r1,r2)` | `LuaInitSpawnBoundingSphere` | |
| `InitSpawnBoundingDoughnut(...)` | `LuaInitSpawnBoundingDoughnut` | |
| `InitParticleType("TYPE_ONE")` | `LuaInitParticleType` | |
| `InitVelocityType(...)` | `LuaInitVelocityType` | |
| `InitAxialPos(...)` | `LuaInitAxialPos` | |
| `EventColor(t,r,g,b,a)` | `LuaEventColor` | |
| `EventFadeColor(t,r,g,b,a)` | `LuaEventFadeColor` | |
| `EventSize(t,x,y,z)` | `LuaEventSize` | |
| `EventFadeSize(t,x,y,z)` | `LuaEventFadeSize` | |

### `HoEffectGroup`
**File:** `src/presentation/effects/controllers/HoEffectController.h:482`

A container of `HoEffectModelControllerInterface*`. `Main(elapsed)` drives all children. `UpdateView(x,y,z,ax,ay,az)` repositions. `SetCalcTranslate(trans, ang)` applies a transform from a parent. `CreateFactory(effectType)` allocates the correct `*Controller` subclass based on `CLASS_EFFECT_*` constants.

### `HoEffectManager`
**File:** `src/presentation/effects/controllers/HoEffectManager.h:390`

Singleton (`HoEffectManager::GetInstance()`). Holds three `std::vector<HoEffectTypeInterface*>`:

| Member | Purpose |
|--------|---------|
| `m_PostEffectTypeList` | Effects drawn **before** disabling Z-write (opaque-order effects; rendered first in `UpdateView`) |
| `m_EffectTypeList` | One-shot effects; drawn with `ZWRITEENABLE=FALSE` (transparent/alpha effects) |
| `m_MaintainEffectTypeList` | Persistent effects attached to characters; also drawn with `ZWRITEENABLE=FALSE` |

All three lists are ticked in `Main()` (`src/presentation/effects/controllers/HoEffectManager.cpp:1375`). In `UpdateView()` (line 1349), `m_PostEffectTypeList` is processed first (before `SetRenderState(ZWRITEENABLE, FALSE)`), then `m_EffectTypeList` and `m_MaintainEffectTypeList` are drawn with Z-write disabled. This is the key distinction: `m_PostEffectTypeList` is for effects that must write to the Z-buffer (i.e., solid/semi-opaque effects), while the other two lists are for pure alpha-blended effects.

`SetMaintainEffect(code, pChar, time)` extends or adds a persistent effect. `GetSkillCode(pChar, code)` queries all three lists for active effects by character and code.

Add methods: `AddEffect()` → `m_EffectTypeList`, `AddPostEffect()` → `m_PostEffectTypeList`, `AddMaintainEffect()` → `m_MaintainEffectTypeList`.

### `HoEffectTypeInterface` and subtypes
**File:** `src/presentation/effects/controllers/HoEffectManager.h:13`

| Subtype | Purpose |
|---------|---------|
| `HoEffectType_Default` | Static positioned `HoEffectGroup` |
| `HoEffectType_Attach_Avater` | `HoEffectGroup` and one particle that follow a character (`ActorRef`) until `endTime`, death, a village or the character closing. Berserker and Bloody Berserker tag theirs with their skill code and end each other's (`HoEffectManager::EndSkill`, ePT 0x5ae939/0x5aea18) |
| `HoEffectType_Avater_Shot_Default` | Projectile: SHOT_START→SHOT_PROCESS→SHOT_END state, optional line trail |
| `HoEffectType_Attach_AvaterToAvater` | Chain effect between two characters (e.g., chain lightning bolt); uses `HoEffectBillboardAxialController` |
| `HoEffectType_Avater_Blade_Blur` | Sword motion blur using `smVERTEX` quads from bone position history |
| `HoEffectType_Magnetic_Sphere` | 3-orbit sphere (Metalion skill), own state machine |
| `HoEffectType_PhoneixShot` | Phoenix Shot projectile with mesh + particle trail |
| `HoEffectType_FireShot` | Simple fire projectile |
| `HoEffectType_MusPel` | MusPel summon (state machine: SPAWN→IDLE→ATTACK→DEFENCE→WALK→DEAD) |
| `HoEffectType_RegenerationField` | Celestial Regeneration Field mesh + particle |

---

## Data Flow and Lifecycle

### Initialization

```
WinMain / game startup
  └─ InitEffect()                         src/presentation/effects/HoEffect.cpp:12883
       ├─ AnimDataMgr.Init()
       ├─ AnimDataMgr.ImageLoad(...)       (loads all Effect\ImageData\*.ini)
       ├─ AnimDataMgr.SequenceLoad(...)    (loads all Effect\AnimationData\*.ini)
       ├─ g_NewParticleResMgr.init()       (clears script/texture caches)
       ├─ g_NewParticleMgr.Init()
       ├─ g_NewParticleResMgr.LoadScript(
       │     "Effect\\Particle\\Script\\water.part")  (line 13094)
       │     ... (many more .part files) ...
       │     "Effect\\Particle\\Script\\Skill4CelestialChainLightingLight.part" (line 13380)
       │     ... etc.
       └─ [optional] g_NewParticleResMgr.SearchingAddTexture("Effect\\Particle\\*.*")
              (only when _EFFECT_RES_LOADING_ defined AND HoEffectResLoadingFlag=true)
```

`HoEffectResManager` (singleton, `src/presentation/effects/controllers/HoEffectResMgr.cpp`) lazily caches mesh and texture resources on first use via `std::map<string, ...>`.

### Per-frame update

```
MainEffect()                              src/presentation/effects/HoEffect.cpp:13794
  ├─ HoEffectManager::GetInstance()->Main(1.f/70.f)   (NewEffect layer 4)
  ├─ cSin3D.Main()                        (sinbaram layer 2 — ticks cAssaEffect[])
  ├─ EffectMgr.Main()                     (layer 1 billboard effects)
  ├─ PhysicsMgr.Main()                    (physics update for layer 1)
  ├─ MenuFlame.Main()                     (menu flame effect)
  ├─ g_NewParticleMgr.Main(0.0f, 1/70)   (layer 3 new particles)
  ├─ MainSky()
  ├─ g_MainPetSystem()
  └─ g_PCBang_MainPetSystem()
```

### Per-frame draw

```
DrawEffect(x,y,z, ax,ay,az)              src/presentation/effects/HoEffect.cpp:13487
  ├─ [debug key handlers if smConfig.DebugMode]
  ├─ HoEffectManager::GetInstance()->UpdateView(x,y,z,ax,ay,az)  (line 13782)
  │     ├─ Renders m_PostEffectTypeList (Z-write ON)
  │     ├─ SetRenderState(ZWRITEENABLE, FALSE)
  │     ├─ Renders m_EffectTypeList
  │     ├─ Renders m_MaintainEffectTypeList
  │     └─ SetRenderState(ZWRITEENABLE, TRUE)
  ├─ EffectMgr.Draw(x,y,z,ax,ay,az)
  ├─ g_NewParticleMgr.Draw(x,y,z,ax,ay,az)
  ├─ g_DrawPetSystem(x,y,z,ax,ay,az)
  └─ g_PCBang_DrawPetSystem(x,y,z,ax,ay,az)
```

Frame rate is hardcoded at 70 fps for effect timing (`1.f/70.f` constant at `src/presentation/effects/HoEffect.cpp:13803`). This means all `Max_Time` fields in old-gen effects are in units of 1/70 second (one tick = ~14.3 ms).

### Effect trigger flow from gameplay

**Layer 1/2 example** — hit effect when a character attacks (`src/game/actors/character.cpp:~2822`):
```cpp
StartEffect(chrAttackTarget->pX, chrAttackTarget->pY+22*fONE,
            chrAttackTarget->pZ, EFFECT_CRITICAL_HIT1);
```
→ `StartEffect` → `EffectMgr.Start(x,y,z, EFFECT_CRITICAL_HIT1, 1)` → looks up code, allocates a `HoPrimitiveBillboard` into `EffectObjectBuffer[]`, loads `CriticalHit1.ini` sequence.

**Layer 2 example** — enchant weapon effect on equip (`src/game/actors/character.cpp:~11699`):
```cpp
AssaParticle_EnchantWeaponIceJang(this, cnt);
```
→ `new cASSAChar` → `Start(pChar, ENCHANT_WEAPON_ICE, cnt)` → `SetAssaEffect(...)` → fill `cAssaEffect[i]` fields → index stored in `PartNum`.

**Layer 3 example** — chain lightning particle glow nodes (from `HoNewEffectFunction.cpp:686`):
```cpp
// Called from CelestialChainLighting(), NOT SkillCelestialChainLighting()
int num1 = g_NewParticleMgr.Start("Skill4CelestialChainLightingLight", partCurPos);
int num2 = g_NewParticleMgr.Start("Skill4CelestialChainLightingLight", partDesPos);
// Script file: Effect\Particle\Script\Skill4CelestialChainLightingLight.part
// (loaded in InitEffect at src/presentation/effects/HoEffect.cpp:13380)
```

**Layer 4 example** — Arch Mage Meteo impact (`src/presentation/effects/controllers/HoNewEffectFunction.cpp:395`):
```cpp
HoEffectGroup *effectGroup = MainWindow.LoadScript(
    "Effect\\NewEffect\\SkillArchMageMeteo1.lua");
// then added to HoEffectManager via AddEffect()
```

Note: `SkillArchMageMeteo` (`HoNewEffectFunction.cpp:771`) actually spawns `AssaParticle_TerrainFire()` calls, not a Lua script. The Lua script reference for meteo is at line 395 in the same file, inside a different function.

---

## Effect Code Number Spaces

Magic numbers used as `effectType` / `skillType` in `StartEffect*` / `StartSkill*`. Defined in `src/presentation/effects/HoEffect.h:524`:

| Range | Examples |
|-------|---------|
| 100–850 | `EFFECT_NORMAL_HIT1`=100, `EFFECT_CRITICAL_HIT1`=200, `EFFECT_LEVELUP1`=300, `EFFECT_POTION1`=600, `EFFECT_BROKEN1`=850 |
| 900–5001 | `EFFECT_DAMAGE1`=900, `EFFECT_GAS1`=1000, `EFFECT_BANDI1`=1300, `EFFECT_GATE1`=1350, `EFFECT_SHIELD1_PARTICLE`=5000, `EFFECT_AGING`=5001 |
| 5500–7000 | `SKILL_HOMING`=5500, `SKILL_METEO`=6000, `SKILL_UP1`=6500, `SKILL_TORNADO2/3`=6800/6801, `SKILL_GREAT_SMASH2/3`=6810/6811 |
| 7000–24001 | `EFFECT_PHYSICAL_ABSORB_DAMAGE`=7000, `SKILL_SHIELD1`=20000, `SKILL_SHIELD2`=20001, `EFFECT_SPARK1`=24000 |
| 29000–35635 | Monster-specific ranges (Pigon=29000+, Web=30000+35000, Imp=35100, Mephit=35300, etc.) |
| 40000–60700 | Arrow-of-Rage, Rage-of-Zecram, Ground Pike, Avalanche, Falcon Gate, Terrain Wave, Metal Armor |
| 60601–60741 | Park/Ice-field monsters (FrozenMist, Valento, Poison, Mummy, TurtleCanon, FireCracker, Chimera, BloodKnight) |
| 70000–70011 | Serqbus boss variants |

`SKILL_NONE`=500 (a valid integer in the range but means "no skill selected").

---

## Non-Obvious Conventions and Gotchas

### Random numbers
Effect code never calls `rand()`: `RandomNumber`, `RANDOM_NUM`, the `SIN_RAND_*`
macros and the effect start functions draw from `EffectRandom`
(`src/presentation/effects/EffectRandom.h`), a stream separate from gameplay's
`rand()`, so the number of live effects does not change gameplay's random
sequence (see `docs/engine/effects-sinbaram.md`).

### `fONE` fixed-point scaling
All world positions inside `cASSAEFFECT`, `HoEffectObject`, etc. are in the engine's fixed-point coordinate system (multiply game-units by `fONE`, which is typically 256 for character positions — observable in `CelestialChainLighting` at `HoNewEffectFunction.cpp:690`: `pChar[index]->pX / 256.f`). The `HoNewParticleEmitter::SetPos` divides by `fONE` when converting to D3D world space.

### Frame rate coupling
Old-gen `Max_Time` is in 70-fps ticks. The fade-in/out math in `cASSAFACE::Main()` hard-codes `25.5f` (== 255/10) as the per-tick alpha step during the fade phase, computed from the percentage of lifetime. Effects timed to match character animations rely on the game running at 70 fps. `AddAssaCodeEffectTime()` passes `liveCount*70` (e.g., line 1768: `liveCount*70`) to convert seconds to ticks.

### Pool exhaustion
- `cAssaEffect[5000]` — raw pointer array. If `GetAssaEffect()` returns `-1` (pool full), the caller in `hoAssaParticleEffect.cpp` may crash or silently drop the effect. No graceful fallback exists in most callers.
- `HoNewParticleMgr::Start()` returns `-1` when all 300 emitters run; the effect then shows no particles.
- `HoEffectMgr::EmptyObjectBufferIndex()` silently returns -1 if the 500-slot buffer overflows.

### `MyCharacterFlag` vs `smCHAR*` identity
Many `AssaSkill3*` classes have a `BOOL MyCharacterFlag`. This is set to `TRUE` when the effect's character is `lpCurPlayer` (the local player) so that position updates are only applied on the client that owns the character. Do not confuse this with a server-side check — it is purely a client rendering detail.

### `CODE` field reuse
`cASSAEFFECT::CODE` stores the same values as the `ENCHANT_WEAPON_*` / `HOLY_ACTION` / etc. constants. `StopAssaCodeEffect()` and `GetAssaUseEffect()` match on this field plus `pChar`. Multiple simultaneous effects with identical `CODE` on the same character are all affected by a single `StopAssaCodeEffect` call.

### `SkillCelestialChainLighting` vs `CelestialChainLighting`
There are **two different functions** with similar names:
- `SkillCelestialChainLighting(smCHAR**, int)` in `src/presentation/effects/hoAssaParticleEffect.cpp` creates the initial `cASSAPARTSHOT` above the first selected monster and copies the target list into it. Declared in `hoAssaParticleEffect.h`.
- `CelestialChainLighting(smCHAR**, int)` in `src/presentation/effects/controllers/HoNewEffectFunction.cpp` creates one `HoEffectType_Attach_AvaterToAvater` between each consecutive pair and starts the associated endpoint particles through `g_NewParticleMgr`. Declared in `HoNewEffectFunction.h`.

They are successive stages of the Chain Lightning effect. The skill event in
`game/skills/shared/ActorSkillEvents.cpp` first calls
`dm_SelectDamageChainCount`, which selects the nearest eligible next monster
within range of the previous target, without duplicates. The local actor sends
the existing range-damage request; the effect then retains the selected pointer
order until impact. Server damage validation/formulas and the fixed-width target
serials in that request are independent of the effect's native pointer array.

### Particle script files use `.part` extension
New-particle scripts live under `bin/Client/Effect/Particle/Script/*.part` (not `.prt`). They are loaded by `g_NewParticleResMgr.LoadScript()` using a path like `"Effect\\Particle\\Script\\water.part"`. The `g_NewParticleMgr.Start("ScriptName", pos)` function looks up the registered script **by name** (the string inside the `ParticleSystem "name" {}` block), not by filename.

### `m_PostEffectTypeList` in HoEffectManager
This list contains effects that need to be rendered **before** Z-write is disabled. The draw order in `HoEffectManager::UpdateView()` is:
1. `m_PostEffectTypeList` — rendered with Z-write ON (solid/semi-opaque, writes depth)
2. `renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE)` — disable Z-write
3. `m_EffectTypeList` + `m_MaintainEffectTypeList` — rendered without Z-write (transparent blended)
4. `renderDevice.SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE)` — re-enable

This means `AddPostEffect()` should be called for effects that must occlude/be-occluded correctly in depth, while `AddEffect()` is for pure additive/alpha blended effects.

### Presentation versus server authority
Effect source files and `app/HoLinkHeader.h` participate in the shared gameplay
build for both executables. Native renderer dependencies pass through the current
render bridge, not DirectDraw or old Direct3D surfaces. Compilation into the
server is not authorization to run client effects as gameplay: server-side skill
handlers validate state and damage, and transmitted gameplay state drives the
client presentation. Asset lookup, successful particle compilation, and visual
completion must never stand in for the server's hit or skill validation.

### `AddAssaCodeEffectTime()` is fully implemented
Despite being declared in `hoAssaParticleEffect.h:11`, this function is fully implemented at `hoAssaParticleEffect.cpp:6037`. It finds matching active effects and resets their `Time=0, Max_Time=time` to extend or refresh them without re-creating the effect. This is the primary mechanism for refreshing persistent buff visuals.

### `ContinueSkill[]` array location
`GetAssaContinueSkill()` (`hoAssaParticleEffect.cpp:5995`) queries `ContinueSkill[10]`, which is declared `extern sSKILL ContinueSkill[10]` at `src/game/skills/sinSkill.h:570`. The `sSKILL` struct (line 334) has `Flag` (active/inactive), `CODE` (skill code), `Point` (skill level), `Time[2]` (start/max time), etc. The array is populated by `sinContinueSkillSet()` and `ContinueSkillUse()` in `src/sinbaram/SkillFunction/`.

### `HoEffectResManager` mesh caching
`src/presentation/effects/controllers/HoEffectResMgr.cpp` caches shared native
resources by mesh path, skeleton path and material policy. Pose state belongs
to each effect. When both material and shading policies are `Authored`, the
resource retains the model returned by the shared asset cache directly; it does
not copy geometry or construct a second validated model. Policies that change
materials or vertex attributes create a separate immutable model variant.
Clear releases cache references without invalidating live
effects or captured commands; see [the resource contract](#native-controller-mesh-resources)
for failure caching, material preparation and shutdown ownership.

### NewEffect particle vs. `g_NewParticleMgr` particle
There are **two** separate particle systems:
- `HoEffectParticleController` (inside the NewEffect `HoEffectGroup` tree) — controlled via Lua `Begin("ParticleSystem")` calls
- `g_NewParticleMgr` (`HoNewParticleEmitter`-based) — uses tokenized `.part` text format

They have different file formats and are drawn in different passes. The NewEffect particle system is part of the `HoEffectGroup` hierarchy; the `g_NewParticleMgr` system is standalone and drawn separately in `DrawEffect()`.

### Pet model resources and animation

`game/actors/pets/LowLevelPetSystem.cpp` and `PCBangPetSystem.cpp` own their
respective pet pools and state machines. They obtain immutable native models
through `HoEffectResManager`, selecting `Authored` for both material and shading
policies: pet materials and normals must not inherit the additive, zero-normal
defaults used by many spell effects. Low-level pets load Terry, Nepsys, Io and
Mute geometry with the explicit `Effect/LowLevelPet/Pet_motion.ASE` skeleton.
All four PC-bang variants share the geometry and skeleton authored as
`Effect/PcBangPet/Pet_Phoenimin/Phoenix.ASE`. Role-based asset resolution selects
the `.smd` and `.smb` siblings when those ASE files are absent.

Each active pet retains its resource and its own optional `smLib3d::Pose`.
`SetSpawn`/`SetIdle` replace that resource, recreate the pose, and clear the
cached node index. Manager destruction releases its resource references;
instances and captured render commands retain their own ownership. A missing
mesh suppresses model submission, without suppressing the state machine,
local pet screen projection, attacks or healing. Mesh loading never changes
the animation counters or supplies a gameplay completion signal.

Draw evaluates clip zero at `m_iCurrentFrame / 4800.0` without implicit looping.
The root uses fixed-point `m_CurrentPos`, game angles and scale `336/256` around
the pet origin. Normal facing uses `(ANGLE_180-ownerYaw)&ANGCLIP`. PC-bang attack
facing retains `GetRadian3D(cameraPosition, attackPosition)` as its source of
angles; substituting the pet origin would change existing behavior. Local pet
UI projection still uses height 3000 fixed units and width `44*fONE`.

Animated draw and particle-node queries use the rooted `Pose::Evaluate` overload,
combining placement and animation into one hierarchy update per query. A model
without animation only changes its root, preserving its current local pose.
Draw and skill queries remain separate evaluations: their roots, scales and
sampling points differ, so the last displayed pose cannot replace a skill query.

The PC-bang BurstD particle binds `Bip01` on exit from `SkillPre`. During `Skill`,
its position uses the current frame **before** incrementing it, the owner's yaw
directly, and no draw scale. The evaluated translation is converted back to
fixed units and added to `m_CurrentPos`. Skill exit clears the node index and
stops the particle. The corresponding low-level Mute particle-start block is
disabled in the source and is not activated by native resource preparation.

| Skill cycle | Start frame | Increment per update | Action marker | Return to Idle |
|---|---:|---:|---:|---:|
| Low-level Terry/Nepsys | `240*160` | 160 | `270*160` | `300*160` |
| Low-level Io/Mute | `310*160` | 160 | `340*160` | `370*160` |
| PC-bang BurstP/S/L/D | `150*160` | 80 | `180*160` | `200*160` |

The existing action latch prevents repeats within the cycle. BurstD's local
healing amount remains `10 + short(ownerLevel/2)`; the other variants keep
their existing target checks and damage-request path. These client transitions
do not replace validation in server receive handlers.

---

## Connection to Other Systems

| System | Interaction |
|--------|------------|
| `src/game/actors/character.cpp` | ~192 calls to `StartEffect*`, `AssaParticle_*`, `SkillSaint*`, `ParkAssaParticle_*` on attack hit, skill use, status apply |
| `src/network/dispatch/netplay.cpp` | Receives skill result packets and calls `AssaParticle_*` / `StartSkill*` for network-controlled characters |
| `src/sinbaram/` | Owns `cASSAEFFECT` base class, `InitAssaEffect()`, `DrawAssaEffect()`, `MainAssaEffect()` — `cSin3D.Main()` is called inside `MainEffect()`; also owns `ContinueSkill[]` array |
| `src/game/skills/sinSkill.h` | Declares `sSKILL` and `ContinueSkill[10]` queried by `GetAssaContinueSkill()` |
| `src/smLib3d/` | `smPAT3D`, `smOBJ3D`, `smFACE2D`, `smRender`, `smMaterialGroup` — all rendering primitives consumed by HoBaram |
| `src/HoBaram/HoSky.h/.cpp` | Sky rendering; `MainSky()` called from `MainEffect()` |
| `src/HoBaram/HoParty.h/.cpp` | Party UI (lives in HoBaram directory but is UI, not effects) |
| `src/HoBaram/LowLevelPetSystem.h/.cpp` / `PCBangPetSystem.h/.cpp` | Pet render systems ticked/drawn alongside effects in `MainEffect`/`DrawEffect` |

---

## Cross-References

- **sinbaram effect system** (base classes, `cASSAEFFECT`, `DrawAssaEffect`): `docs/engine/effects-sinbaram.md`
- **Character skill dispatch**: `docs/gameplay/character-system.md` — `src/game/actors/character.cpp` skill state machine that calls into HoBaram
- **Skills system**: `docs/gameplay/skills.md` — `ContinueSkill[]` and `sSKILL` structures
- **smLib3D rendering pipeline** (Direct3D IM, `smRender`, materials): `docs/engine/smlib3d-overview.md`
- **Network skill packets** that trigger client effects: `docs/networking/client-netplay.md`
