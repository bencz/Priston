# Current Rendering Pipeline

The client uses OpenGL on Linux and can select OpenGL or D3D11 on Windows.
The application retains its authored simulation/presentation ordering while
the modern renderer captures and replays scene commands. A source-level pipeline
description is not proof that every equipment/effect caller has been exercised.

Paths below are relative to `src/` unless stated otherwise. Primary owners are
`app/WorldPresentation.cpp`, `render/bridge/GameRenderDevice.cpp`,
`render/scene/RenderSystem.cpp`, `render/passes/WorldPass.cpp`,
`render/passes/SceneReplayPass.cpp`, `render/passes/PointShadowPass.cpp`,
`render/passes/DirectionalShadowPass.cpp`, and `render/passes/PresentationPass.cpp`.

## Backend boundary and common implementation

`render/backends/BackendTypes.h` is the single C++ compile-selection boundary
for `PRISTON_RENDER_OPENGL` and `PRISTON_RENDER_D3D11`. CMake chooses the actual
implementation sources and libraries. Passes, scene capture/replay, profiling
and game producers call the selected typed contracts without backend `#if`
branches. This is compile-time selection, not two live renderers or virtual
dispatch for every draw. OS-specific host/input/text branches are a separate
platform boundary, not permission to select a graphics API in gameplay code.

The backend implementations own native handles and GPU commands. Shared code
owns decisions whose meaning must be identical in both APIs:

| Common implementation under `render/shared` | Responsibility / backend boundary |
|---|---|
| ActorResources / StageResources | Resource preparation, actor pose cache, texture scheduling and lifetime; backend traits upload native geometry |
| BatchTextures / TextureResidency | Animated-stage selection, bounded upload progress, owner eviction, snapshot pins and resident-byte accounting |
| TexturePixels / UiTextureStore | Image/mipmap operations and UI texture bookkeeping; native creation/update remains backend-owned |
| ImageMapping | Proportional source/destination rectangle clipping used by CPU image copies and submitted screen quads |
| MeshMetadata / PrimitiveGeometry | Retained CPU metadata, snapshot bounds, typed UV selection and winding-preserving list/strip/fan expansion, independent of buffer handles |
| VisibilityQueries | Scheduling, reuse and expiry; backend queries supply nonblocking coverage |
| ShadowBatchTraversal | Caster eligibility, light-volume rejection, alpha stage and contiguous compatible depth ranges; callbacks bind/draw GPU resources |
| WorldMaterialStages | Stage enablement, UV offsets and shader operations; backends bind the returned native texture handles |
| ProjectedMaterial | Native layer enablement/operation, outline tint and alpha-threshold GPU packing; backends bind native textures/samplers |
| WorldBatchOrder | Allocation-free four-pass material index order shared by static and skinned draws |
| GpuQueryFrameState | Timestamp-scope masks, pending-slot reuse and tick-to-millisecond conversion; APIs own query allocation/readiness/readback |
| StreamDrawStatistics | Issued triangle-list draw and upload-payload counting; backends record native submission events |
| PointShadowCache | Sixteen stable emitter/layer identities, replacement fades, four-light background refresh and same-frame pose invalidation; backends preserve non-updated depth-array layers |
| EnvironmentLighting | Copies the resolved environment frame into identical GPU constants; presentation owns time/weather palette and interpolation |

`WorldBatchOrder` visits ordinary front batches in ascending order, ordinary
rear/late batches in reverse, render_latter front ascending, then render_latter
rear in reverse. Zero-index batches are excluded. It neither sorts by material
nor allocates a reordered list. Missing texture and camera visibility checks
still precede actual draws; opacity draws stay immediately after their base
draw. Do not collapse intentionally repeated actor poses or opacity layers.

`ConfigureTextureStages` returns false for missing output/texture pointers,
an absent/unavailable Priston base stage, or an invalid/missing requested opacity
stage. This Priston requirement applies to native asset batches as well as
procedural materials. A Priston base chain is clamped to eight stages and stops
at its first missing authored or resident texture. PBR/unlit materials can omit
texture semantics and use their authored factors; an authored binding whose GPU
texture failed to load still rejects the draw. Enabled stages copy UV offsets and texture operations;
disabled handles and all four constant components are zeroed. An opacity draw
enables only its requested stage and forces Modulate. Failure does not issue
GPU work or authorize a draw with partially prepared constants.

Shadow maps expose `Initialize(device, resolution, pointAtlas)`,
`BeginCascade(context, index)`, `SetPointFace(context, light, face)`,
`EndCascades(context)` and borrowed `DepthResources()`. Stage renderers accept
immutable skinned geometry by reference rather than requiring passes to unpack
D3D buffers or a GL vertex-array handle. GL adapters use the render thread's
current context; they do not make arbitrary contexts current. All creation,
capture/replay and destruction still require the owning live device/context.

Texture preloading uses `LoadLinear(device, context, texture, owner)` in both
backends. Here linear means a non-sRGB texture resource, preserving authored
byte-space color; it does not change the cache's filtering or ownership policy.
Scene MSAA is reported by `FilterEffect::SampleCount`: the GL default framebuffer
count versus the D3D offscreen scene count, not D3D's single-sample swap chain.
Visibility coverage and diagnostics use the same accessor.

Profiling obtains renderer/vendor/version/swap-interval metadata from the backend,
never from GL or DXGI calls embedded in the recorder. Its 16-slot query ring
refuses to overwrite pending results, begins/ends each pass at most once, and
submits only frames with ended scopes. Invalid pass indices and reversed or
zero-frequency timestamps cannot set valid bits. GL nanosecond timestamps and
D3D disjoint/frequency handling remain in their implementations; neither polling
path waits for completion or flushes merely to obtain a result. Local shadows
have a `pointShadows` scope from the first refreshed light through atlas unbinding,
independent of the three directional-cascade timings. A frame with no refreshed
local light has no local-shadow sample, not a fabricated zero. The scope is also
included in Frame and may overlap World during early-replay fallback; pass
timings must not be summed as total frame cost. Existing pass indices are stable;
the local-shadow scope is appended after Frame.

### Frame counter and trace contract

`PRISTON_FRAME_METRICS` opts into an exclusively created CSV, asynchronously
written through a bounded queue. The existing first fifteen columns keep their
order; CPU rows append the fields below. GPU/metadata rows leave these columns
absent. Consumers must treat absent fields in older captures as unmeasured, not
zero. Each counter is reset at BeginFrame, not at an intermediate replay/UI pass.

| Appended field | Unit and scope |
|---|---|
| uiDraws | Actual UI-renderer draw commands, including ordered screen primitives and final HUD; not UI command count |
| projectedDraws | Actual projected-renderer draw commands, including depth-visibility probes; D3D chunks count independently |
| uiVertexBytes / projectedVertexBytes | Streaming vertex upload payload bytes, excluding driver storage/padding; successful D3D maps count even if a later draw fails |
| shadowDraws / paletteBytes | Existing stage-renderer shadow commands and palette upload payload |
| textureBindings / pipelineStateChanges | Existing world stage-renderer counters; not all API state changes in the frame |
| replaySegments / capturedVertexBytes | Ordered scene replay segments and copied vertex payload, not GPU upload or allocator counts |
| uiTextureBytes | Sum of single-level RGBA8 UI cache dimensions; excludes driver overhead and CPU copies |
| actorPrepareMs | Inclusive CPU milliseconds inside native/dynamic actor resource updates, including deformation, bounds and texture preparation; excludes game pose evaluation and first bridge mesh construction |
| actorCaptureMs | Inclusive CPU milliseconds capturing actor world/shadow submissions; immediate replay is included when scene capture is inactive |
| testedBatches / rejectedBatches | World stage-renderer batch visibility counters for the completed frame, matching the diagnostics overlay |
| pointLightsTested / pointLightsSelected | Existing stage-renderer totals over batch light selections; repeated lights count again in each batch, not unique emitters or shader invocations |
| pointShadowCandidates / pointShadowResidents / pointShadowUpdates | Distinct collected emitters, valid occupied layers with nonzero strength (including retiring layers), and fully refreshed emitters; the same counts as the diagnostics overlay |
| pointShadowDraws | Actual local-shadow draw commands, a subset of shadowDraws; not the number of cube faces or emitters |
| pointShadowCpuMs | Inclusive CPU time in UpdatePointShadows: selection, caster-revision invalidation, scheduling and backend submission. Excludes candidate collection/first atlas allocation and does not wait for GPU completion |

The point-light fields occupy zero-based CSV columns 33--39, after the three
optional CPU-scope columns. Ordinary CPU rows leave columns 30--32 empty.
The local-shadow CPU timer uses the existing opt-in duration scope: it performs
no clock reads when both diagnostics and CSV recording are disabled. Work
counters reset at BeginFrame, including frames that never update a local map.
A frame that does not enter UpdatePointShadows has zero local CPU time and
draw counts. Selection/invalidation can consume CPU time without refreshing a
map. The GPU pointShadows scope is emitted only when refresh work begins; absent
GPU data must not be substituted with zero.

The actor durations are existing opt-in scopes also shown by the diagnostics
overlay. They are subsets of submission work, not additional frame durations to
sum with `submitMs` or GPU times. Rotating a camera can change visibility and
fragment cost without rebuilding actor geometry; compare these scopes and batch
counters with the asynchronous `world`/shadow GPU timings.

Configure with `-DPRISTON_ENABLE_PROJECTED_PROFILING=ON` to compile the optional
fine CPU timing hooks. The default OFF build contains no per-vertex scope or
thread-local sink lookup. In an instrumented build, `PRISTON_PROJECTED_METRICS=1`,
together with `PRISTON_FRAME_METRICS`, enables
fine CPU attribution through the same recorder and `CpuDurationScope`. It emits
`cpuScope` rows using the appended `cpuScope`, `cpuScopeMs`, `cpuScopeCalls`
columns (zero-based indices 30--32). Earlier columns are empty except record type
and source frame ID. The eleven scopes are `GeomVertex2D`, `DxProjectionWork`,
`SetDynamicLight`, `SetDynamicObjLight`, `ClipRendFace`, `BuildProjectedVertices`,
`AddStageVertex`, `AddObjectVertex`, `RenderD3D`, `FindRenderFace2D`, and
`RenderD3DMaterial` (the single-material overload). Each enabled interval emits
all eleven rows, including explicit zero-call rows. Calls count entries, including
early returns; nested times are inclusive and must not be summed.

The recorder attaches a thread-local sink at renderer initialization, consumes
it after each successful presentation, and detaches it at shutdown. This includes
CPU preparation before lazy `BeginFrame`, unlike backend draw counters. The first
interval starts at initialization; failed presentations discard their interval.
Other threads are not measured. These intervals can include simulation work and
are not strictly subsets of `submitMs`. This mode performs per-call clock reads
and is intended for attribution; use a separate capture with the option disabled
for FPS comparisons, built with `PRISTON_ENABLE_PROJECTED_PROFILING=OFF`.
Even inactive compiled hooks can affect hot-loop timings. Metadata reports
`projectedCpuProfilingAvailable`; the analyzer rejects `--claim-fps` for an
instrumented build regardless of the runtime switch.
Ordinary frame capture and the diagnostics HUD do not enable these fine clocks.

The original draws/triangles/constantBytes and textureBytes retain world-only
scope. Texture bytes exclude retired resources retained solely by snapshot pins,
render targets and geometry. These counters are not a measurement of total VRAM
or process allocations. Metadata records these scope limitations. The analyzer
reports sample count, mean, p50/p95/p99 and maximum for each available CPU field,
and per-pass GPU distributions. Optional passes have their own sample count;
their absence must not be filled with zero or their timings summed into Frame.
An unsuccessful presentation emits `failedPresentationFrame` metadata and no
CPU completion row for that frame; any completed GPU query remains a work
measurement, not proof that the frame reached the display. Submission failure
is latched by ModernRenderSystem and stops subsequent bridge work until shutdown.

HLSL shares `d3d11_stage_constants.hlsl` across static, skinned and shadow
programs and `d3d11_world_interface.hlsl` across the color vertex programs.
GLSL uses `opengl_stage_constants.glsl` for its equivalent contract. These
languages also share their respective `*_material` fragment between world and
projected programs, so authored RGB layer equations have one implementation per
language. Projected alpha is always multiplicative; arbitrary fixed-function
argument/alpha-operation interpretation is not part of the shader contract. These
fragments are embedded/concatenated at build/runtime initialization, not loaded
from asset paths. HLSL and GLSL syntax, clip-depth conversion and texture-origin
conventions remain language/API-specific; the shared C++ layout assertions and
receiver tests constrain their behavior. Changes must preserve both sides.

OpenGL world and skinned color submissions cache material sampler bindings
alongside their existing texture/state caches. The eight-entry cache is local to
one `Draw` or `DrawSkinned` replay and starts unknown: UI, projected rendering,
shadow passes, another renderer instance or an external context user may have
changed the bindings. The first accepted material binds every material slot;
subsequent batches bind only changed sampler objects. Priston sampling binds
sampler zero, retaining texture-owned filtering/wrapping; native materials use
their decoded sampling descriptors and the renderer's existing sampler-object
cache. Native-to-Priston and reverse transitions are resolved per slot, including
unused material slots. Exit/error cleanup still clears material sampler bindings.
Shadow samplers on units 8--11 and shadow-material replay retain their own binding
paths. No cache state is shared across submissions or GL contexts, and no
material, light-selection, opacity-pass or transparent-order policy changes.

## From host to GPU

```mermaid
flowchart TD
    Host[SDL ClientMain or native WinMain] --> Loop[app/WinMain: messages and pacing]
    Loop --> Tick[PlayD3D: 14 ms simulation steps]
    Tick --> Camera[Camera preparation]
    Camera --> Opening{Opening mode?}
    Opening -->|yes| Login[DrawOpening and Flip]
    Opening -->|no| World[app/WorldPresentation: smPlayD3D]
    World --> Sky[Clear, lights and sky]
    Sky --> Capture[Actors, stage, alpha and overlays]
    Capture --> Complete[CompleteWorld]
    Complete --> Shadows[Local atlas then cascades if no early replay]
    Shadows --> Replay[Replay commands in order]
    Replay --> Effects[Effects, particles and map]
    Effects --> Hud[GameHud: labels, portraits, HUD and Flip]
    Hud --> End[EndFrame: remaining replay and shadow fallback]
    End --> Post[Composition and resolve]
    Post --> Ui[Pending UI]
    Ui --> Present[Backend Present]
```

This is logical order. Some producers submit primitives to the ordered scene
queue and others accumulate final UI. Calls inside GameHud do not necessarily
execute through the same UI pass.

1. `app/WinMain.cpp`: a message-free iteration applies pacing, enters the
   critical section, executes PlayD3D, processes PlayRecvMessageQue, and exits.
   PlayD3D retains the 14 ms step, lag handling and focus/ParkPlayMode exceptions.
2. `app/WorldPresentation.cpp`: check renderer availability, prepare camera/lights,
   clear the target, draw sky, and publish the game-resolved solar direction
   and outdoor ambient/sun RGB multipliers. Time/color and weather-transition
   policy live in `presentation/environment/EnvironmentLighting.h`, not in an API backend.
3. Preserve producer order: **DrawPat3D → DisplayStage → DrawPat3D_Alpha →
   DrawPatShadow**. DrawPatShadow also submits weapons, shields, expansion
   effects and footprints; it is not merely a second shadow pass.
4. `render/bridge/GameRenderDevice.cpp` prepares resources and accepts typed draws.
   WorldPass captures geometry, materials, textures, constants and poses into
   WorldFrameResources and ShadowFrameResources. SceneCommands retains the
   interleaving of world, projected primitives, screen draws, scissor, depth
   clears and visibility queries.
5. SceneReplayPass::CompleteWorld updates the local atlas and cascades before replay if no early
   replay has occurred, then ends caster collection and clears active outdoor
   environment lighting. Captured draws retain their own values. Authored lighting is
   restored before effects and portraits.
6. Effects, sin3D, DrawPat2D, filters and map retain their call positions.
   GameHud composes labels/portraits/interface and calls Flip. Zoom uses
   VirtualDrawGameState; opening has its own DrawOpening/Flip.
7. Flip transfers UI and calls EndFrame. EndFrame replays remaining commands,
   performs pending shadow fallback, applies composition, draws pending UI and
   presents. Texture increment remains after Flip.

## Actual barriers versus facade names

| Operation | Current effect |
|---|---|
| BeginScene | Starts a frame only if one is not already active, then marks sceneActive |
| EndScene | Clears sceneActive; does not present or force replay |
| CompleteWorld | Idempotent completion guard, resolves eligible shadows/replay, ends caster collection |
| ClearScene | Replays the queue before clearing/reinitializing the scene target |
| UpdateUiTexture | Replays captured scene commands before modifying their texture pixels |
| FlushUi | Replays world before drawing pending UI |
| Resize | Replays world before resizing the backend |
| ClearDepth, Scissor, Visibility | Ordered scene entries during capture; outside capture, flush for immediate execution |
| Flip | Normal frame completion/presentation boundary; opening/recovery have separate call sites |

A barrier before CompleteWorld can draw part of the color scene using previous
shadow maps. The renderer then preserves that map set for the rest of the scene
and updates pending maps in EndFrame for the next presentation. Removing this
latency requires removing/replanning the early barrier, not switching shadow
maps halfway through a partially rendered scene.

### Frame state and completion conditions

BeginFrame clears stage/actor shadow submissions, palettes, shadow/world frame
resources and scene commands. It resets capture/completion/shadow flags and
per-frame submission/replay statistics before calling backend.BeginFrame.
Backend failure returns false with capture inactive. On success it begins
metrics, advances renderFrameIndex, updates visibility-query frame state and
initializes the scene target. Capture becomes active only if BeginScene succeeds.

CompleteWorld first returns if worldCompleted is already true, otherwise sets
it true. Current-world shadow updates run before replay when both conditions hold:

- sceneCaptureActive is true;
- sceneReplaySegments is zero.

Within that scope, point shadows require pendingPointShadows and a ready atlas;
directional updates require pendingShadowFrameValid and ready maps. Enabling
their collection also requires the corresponding active source/focus. The atlas
updates first because directional completion releases their shared caster arena.
Current-point metadata is refreshed from cache ownership and fade state even
when no layer is rendered. Retiring valid owners may fade out; invalid or
reassigned slots cannot keep the old owner's receiver metadata. Matching still
requires the exact authored light identity in the captured batch's light list.

It then FlushWorld, SetDirectionalShadowFrame(nullptr) and
SetPointShadowFocus(nullptr), ending both collection scopes.
The completion guard is reset by BeginFrame, not by an arbitrary FlushWorld.

EndFrame calls FlushWorld, disables capture, ends World timing, and calls
UpdatePointShadows followed by UpdateDirectionalShadows for pending fallback.
Both updates consume the same immutable caster submissions. It then applies post effects
to the backbuffer, draws final pending UI, completes metrics and presents.
Calling BeginFrame again is not a substitute for consuming an unfinished frame:
its initial clear would discard queued scene data.

## Ordered command representation

SceneCommands is a segment ending at a readback, mutable-texture update,
target change or explicit UI flush. It stores an ordered vector of
`Entry { Kind kind; size_t index; }` and separate typed arrays. Indices and
vertex offsets remain valid when vectors grow; stored pointers into vector
storage would not provide that guarantee. No sorting or draw merging is allowed
by this class's contract.

| Kind | Payload / replay behavior |
|---|---|
| World | Index into WorldFrameResources; replay static or skinned snapshot |
| Screen | Copied UiSpriteVertex range, texture reference, blend/depth/sampling/address/alpha state and dimensions |
| Projected | Copied ProjectedPrimitiveVertex range, texture-stage references, projected state, blend/depth/alpha and dimensions |
| ClearDepth | Executes depth clear at that exact position |
| Scissor | Enabled flag and left/top/right/bottom rectangle |
| Visibility | DepthVisibilityProbe consumed by the projected renderer at that position |

The common Primitive fields are offset/count, blend (default Alpha), depth
(default Off), alphaRef (default 0), width and height. Screen defaults to point
sampling and clamp addressing. Projected carries a texture array of
kMaxMaterialTextureStages and ProjectedPrimitiveState.

FlushWorld does nothing for an empty entry vector. Otherwise it begins the
World GPU interval, increments segment/command/vertex-byte statistics and walks
entries in insertion order. World snapshots use captured constants; current
directional shadow constants are populated only when currentWorldShadows is
true and that snapshot receives directional shadows. The local-atlas constants
have an independent currentPointShadows/receivePointShadow gate. Effects and
portraits after world completion do not inherit receiving merely because maps
exist. Replay does not advance actor animation.

After execution it clears SceneCommands and WorldFrameResources. Multiple
segments can exist in one frame; later segments share the World timing interval.
An earlier segment is not automatically replayed again by EndFrame.

## Ownership and repeated work

- The game owns entities, world clock, camera, effects and selection. Mutable
  entity pointers cannot replace captured pose/material versions.
- WorldFrameResources holds resources and copies replay data. Shadow resources
  and palettes retain the versions needed by cascades; color and shadow paths
  can contain repeated CPU copies whose lifetime must be preserved.
- Persistent geometry belongs to backend resources. Color and cascade draws
  consume different views and are not redundant merely because they share a mesh.
- The four material traversals select different groups. Secondary opacity
  layers and after-images can require additional draws.
- DrawPat3D_Alpha temporarily changes frame/alpha to produce after-images,
  then restores them. Deduplicating by character address erases intentional poses.
- The stage-object manager visits each loaded prop once, without relying on the
  inactive software MapPosi scanline table. Camera and shadow traversals reject
  the captured animated batch bounds independently; no duplicate off-camera
  prop submission is needed. CPU deformation precedes those GPU-view tests.
- FlushWorld releases segment commands/snapshots after replay; it is not a
  second automatic replay of the complete frame.

### Thread ownership and parallel-work constraints

The current client does not have a separate render-consumer thread. In the
Windows host loop, `app/WinMain.cpp` calls `PacePresentation`, enters
`cSection_Main`, runs `PlayD3D` (simulation and presentation), drains
`PlayRecvMessageQue`, then leaves the section. The render-thread references in
this document mean that owning host thread and its live graphics context.
`PresentationPacing.cpp` returns immediately when `UsesManualPacing()` is false;
Unlimited disables the application cap, not the CPU/GPU cost of a scene.
GPU timestamps and CPU submit durations overlap in execution and must not be
added together to predict frame time.

Frame snapshots retain resource versions for ordered replay, but do not alone
establish a thread-safe producer/consumer queue. Native `smLib3d::Model` holds
immutable asset/animation data; each `smLib3d::Pose` owns its local, world, skin
and inverse-skin matrices. Independent poses can evaluate a retained shared
model concurrently. Reading a pose while another task evaluates, blends or
constrains that same pose is not valid.

`shared/ActorResources.h::UpdateAsset` accepts a const pose but combines CPU
palette/bounds preparation with GPU geometry creation, texture-cache mutation
and render-owned pose-generation assignment. Its `nextPoseRevision_` is a
non-atomic counter shared by the backend specialization. It is not a worker
entry point. Neither making that counter atomic nor sharing a const model
would make the complete update/capture path concurrent. GPU uploads, resource
capture, texture pins and final GPU-resource release belong to the graphics
context owner.

`GameRenderDevice.cpp::DrawModel` already reuses a `BridgeState::ModelEntry`
for the same model and mesh selection, validating a consistent texture root.
Successive instances overwrite that entry's mutable prepared pose/resources
and capture retained replay state before the next instance is prepared. Jobs
for instances sharing a model must not write that shared entry concurrently;
preserve the existing topology reuse when introducing independent CPU results.

`smCHAR::EvaluateModels` reads live actor state, evaluates body/head/talk poses
and can clear `TalkFrame`. Socket queries maintain a separate per-actor cached
pose; after-image producers temporarily mutate animation/alpha. Selection,
portraits and effect draws also publish state consumed by subsequent updates.
These methods cannot simply run as parallel render jobs. Pure CPU evaluation
requires captured clip/time/root/overlay inputs, exclusive output storage and
publication at the existing consumer boundary. Historical samples and world,
socket and portrait views must retain their distinct sampling contracts.

`game/actors/ActorLoading.cpp::CreateLoaderThread` currently calls
`smLoaderThreadProc(0)` synchronously; its OS thread-creation block is disabled.
The name is not evidence of asynchronous loading: the request also publishes
actor/item models and may preload stage GPU resources before returning its
result. The existing audio callback, network workers, video decoder, HTTP worker
and metrics writer have separate ownership. `DatabaseQueue` owns a database
connection and dispatches completions through the server loop; it is not a
general rendering executor. These workers do not make model caches or scene
producers generally concurrent. A parallel evaluation path must preserve
ordered capture/barriers and publish CPU results before context-owned uploads.
Frozen asset layouts need not change for that boundary.

Environment presentation consumes the synchronized game clock through
`GetInterpolatedGameTimeOfDayMinutes` and the existing weather state.
`EnvironmentLighting.h` resolves colors/direction from those inputs; it does
not advance game time. A parallel frame must capture one coherent environment
sample and use it for sky, lighting and shadow preparation. Worker scheduling
must not establish an independent clock or weather policy.

### WorldFrameResources snapshot contract

| Member | Capture/lifetime |
|---|---|
| mesh | Static/non-skinned mesh snapshot; released by mesh.Shutdown on clear |
| skinnedGeometry | shared_ptr to immutable skinned geometry |
| batches | Captured WorldBatchState, including time-dependent material selection |
| textures | Per-batch captured texture-stage references |
| texturePins | shared_ptr leases from the texture cache, keeping referenced texture resources alive |
| constants / lights | Copied StageShaderConstants and the active prefix of FramePointLights |
| worldAnchor[3] | Copied actor world anchor |
| palette | Copied boneCount × 16 floats for skinned actors |
| boneLighting | Copied boneCount ActorBoneLighting records |
| depthWrite / receiveDirectionalShadow / receivePointShadow | Independent per-submission state |

Skinned capture clamps boneCount to [0, kMaxSkinningBones] and copies palette and
lighting only when count is nonzero and both source pointers exist. Texture
capture pins only stages marked present whose cache lease succeeds; missing
leases leave that stage null. This is resource lifetime retention, not a snapshot
of arbitrarily mutable texture pixels.

Snapshots are kept in a reusable deque with a used count. Clear releases
resources and clears used snapshots' vectors, then resets used to zero; the
container can retain reusable capacity. Get asserts index < used. Capture,
replay and release belong on the render thread with a live device.

The light count is clamped to 128 at capture. Only that many native light
records (eight floats plus castsShadow provenance and native padding) are copied,
not the whole capacity; inactive slots may retain
older data and **must never be read beyond count**. The owned active records
remain immutable even if the bridge cache or later submissions change lights.

### Captured scene draws versus pending UI

Actor selection is frozen in `actorOutlineOffset`/`actorOutlineColor` with the
world snapshot. Replay first draws the underlay using the same retained geometry,
pose, textures and material ordering, then draws the normal actor. No second CPU
deformation, snapshot or shadow caster is created. The bridge converts the
authored pixel displacement to clip XY per W, including the existing distance
ratio; depth adds 0.5 in [0,1]-convention clip space, equivalent to rhw/2 after
division. OpenGL doubles this depth addition after its clip-depth conversion.

The underlay uses vertex diffuse times the captured RGB tint, base-image alpha
point-sampled at mip zero with wrap, the material's alpha threshold/blend/cull,
and normal fog. Texture RGB, overflow light, environmental lighting, shadow
receiving, texture-scroll offsets and secondary opacity passes do not tint the
underlay. Shared `ConfigureTextureStages` enforces the one-image policy for both
APIs; shared shader-constant fragments apply the offset to static and skinned
vertices. The normal draw restores captured constants and disables the underlay
flag. CPU-projected object rendering retains its own existing producer path.

DrawScreenTriangles and DrawProjectedTriangles ignore null/empty input, counts
not divisible by three, or nonpositive viewport dimensions. They copy vertices
into scene arenas and flush immediately when scene capture is inactive.
Invalid screen texture IDs become null references; projected invalid IDs leave
the corresponding texture stage null.

SubmitUi copies commands into pendingUi rather than the ordered scene segment.
DrawPendingUi resolves texture IDs, applies blend/sampling/address state and
draws a quad when triangles is empty or the explicit triangles otherwise.
It clears pendingUi after drawing. These commands normally draw after post
composition onto the backbuffer.

UpdateUiTexture validates its ID, flushes ordered scene commands, then updates
the texture cache. Thus earlier captured projected/screen draws see the old
pixels. Deferred HUD retains its **latest-data** behavior: a copied pending-UI
command does not freeze the texture's pixels. Preserve this distinction when
changing atlas updates or merging submission paths.

### Depth visibility smoothing

TestDepthVisibility clamps depth to [0,1], computes expectedSamples as
64 × sampleCount, and returns 0 for an invalid probe. A valid probe asks the
projected renderer for a query request and its available coverage; it enqueues
Visibility only when request.issue is true. The returned opacity is smoothed
from that coverage, not a synchronous read of the newly queued query.

Query coverage and presentation opacity both initialize to zero, including a
recreated/expired source or a backend query allocation failure. Unknown sources
must not flash through geometry. `shared/VisibilityQueries.h` owns scheduling and
`ResolveVisibilityOpacity`: falling coverage is applied immediately, including
zero elapsed time; rising coverage uses `blend = 1 - exp(-12 * elapsed)` with
elapsed seconds clamped to [0,0.1]. Nonfinite coverage is treated as zero.
Only reappearance interpolates; retaining an old bright value after a confirmed
occlusion is not a permitted aesthetic fade. Values remain in [0,1].

Queries refresh in one of four render-frame slots, selected by `(key >> 4) & 3`.
Initial queries issue immediately; an already pending/reserved query cannot be
reissued. Results are polled only after their issuing frame without a GPU wait
or forced flush. Therefore visibility still contains query completion and
refresh latency (the refresh interval alone is four frames, about 67 ms at
60 fps); the policy does not promise same-frame occlusion. BeginFrame removes
query/fade entries unused for more than 300 render frames. The map-lamp producer
uses a stable source pointer key while the stage is alive, an 8x8 screen probe
and a camera-facing depth proxy; see [lamp compositing](../engine/lighting-and-shadows.md#authored-map-lamps-and-lens-sprites)
for its geometric approximation, source anchoring and non-depth-writing quads.

## Cross-subsystem constraints

| Existing coupling | Consequence |
|---|---|
| smPlayD3D writes ActionGameMode and MoveMode | Do not move the producer to a worker or execute it early without separating state ownership |
| DrawGameState expires messages and changes quit/disconnect state | It is not a pure rendering consumer |
| World/UI queues coexist with texture/clear barriers | Identify barrier causes and replay segments before combining passes |
| Pose/material data is copied for color and shadows | Consolidation must preserve lifetime and submission version |
| Actors intentionally submit multiple poses/passes | Audit by entity + pose/version + state, not address alone |
| Projected effects and some UI still originate as CPU-generated geometry | Use typed SubmitVertices/UiDrawList; further GPU migration is separate from graphics API independence |

Performance comparisons must keep camera, population, sun, MSAA and assets
constant and measure CPU/GPU cost and frame spikes. Neither source-loop count
nor a source inventory proves duplicate GPU work or an FPS improvement.
Useful attribution includes entity/selection/version, material, pass/cascade,
and the cause of each replay barrier.

## Presentation producer entry points

Weather is in `presentation/environment/Weather.cpp`; minimap in
`presentation/ui/maps/Minimap.cpp`; shared textured drawing in
`presentation/ui/drawing/TextureDrawing.cpp`; loading indicator in
`presentation/ui/LoadingIndicator.cpp`. These producers still use the
GameRenderDevice facade; their directory placement does not eliminate the
legacy-style state contracts.

## Temporal continuity of shadow projections

The shadow filter uses a continuous triangular 5×5 distribution, covering
6×6 texel centers between grid positions. Each texel compares against receiver-
plane depth extrapolated to that point, clamped to [0,1] and adjusted by
kShadowReceiverDepthBias. Sharing one reference for all four texels in a bilinear
comparison does not preserve sloped contacts.

D3D11 uses nine gathers at feature level 10.1 or above; OpenGL uses
GL_ARB_texture_gather when available. Non-gather paths perform equivalent point
reads, preserving feature-level-10.0 and OpenGL-3.3 support.

Each cascade retains DirectionalShadowSnapState in ModernRenderSystem.
It accumulates focus displacement along light axes and retains only fractional
texel phase; solar rotation with a stationary focus does not change that phase.
This avoids alignment around a distant origin that can produce one-texel jumps
after walking and stopping. Phase resets when shadows are disabled, the renderer
is destroyed, or texel size changes. Matrices and maps update together, subject
to the same early-replay fallback contract.

See [shadow solar continuity](shadow-solar-continuity.md) for the mathematical
projection/filter contract and [runtime ownership](shared-runtime-lifetime.md)
for application/platform shutdown dependencies.

## Local lighting and material evaluation

The world renderer is a forward compatibility renderer, not a deferred/PBR
renderer. Static mesh vertices retain authored signed light values; skinned
vertices reconstruct the legacy directional component from captured per-bone
lighting coefficients. Outdoors, interpolated base light receives the resolved
sky RGB plus smooth-normal sun incidence times sun RGB and shadow visibility.
Up to eight selected local lights are added **after** this modulation, preserving
their colors and preventing a sun shadow from darkening a lamp's contribution.
The fragment stage then performs the material's ordered texture operations,
adds the legacy overflow channel, alpha-tests and applies fog. With no environment
frame the compatibility path applies directional visibility to combined material
RGB. An additive light value is not a physical luminous intensity.

`PRISTON_POINT_LIGHTING` is read once, on the first world submission:

| Value | Evaluation | Tradeoff |
|---|---|---|
| unset, `pixel`, empty or unrecognized | Per fragment for batches with selected lights | Finite-radius lights cover triangle interiors, independent of tessellation |
| exactly `vertex` | Per vertex | Less fragment arithmetic; small lights can disappear between widely spaced vertices |

The value is case-sensitive and requires restarting the process to change.
WorldPass captures it in `StageShaderConstants::pointLightParameters[1]`.
Direct backend users supply 0 for vertex or 1 for pixel evaluation themselves.
This does not change presentation pacing, simulation timing, shadow resolution,
material blend order or the on-disk model/material format. Batches with no
selected lights retain the original vertex clamp/interpolation path in both
modes when environmental lighting is disabled. Environment mode reconstructs
diffuse/overflow per pixel even without local lights so sun incidence can vary
smoothly across a triangle. In vertex-local mode its diffuse varying carries
raw local RGBA instead; base RGBA is a separate interpolator.

EnvironmentLightingFrame contains ambient RGB, sunlight RGB, toSun XYZ and a
bool enable; it is a native render-thread value, not a disk/wire structure.
SetEnvironmentLightingFrame copies the value; null disables it. WorldPass
captures it per submission, backdrop actors opt out, and BeginFrame,
CompleteWorld and Shutdown clear active state. CompleteWorld clears it after
replay, so portraits/effects cannot inherit daytime or rainy world tint.
Additive and authored shadow-mask batches opt out through the shared material
policy. Invalid/indoor fields publish a disabled frame. The full key table,
cyclic smoothstep, two-second exponential weather blend, transmission factors,
1248-byte shader block and failure behavior are specified in
[outdoor lighting](../engine/lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting).

Color vertex programs now bind WorldVertex normals and transform endpoint
SkinnedVertex normals with the bone inverse-transpose (cofactors with determinant
sign correction). Normals are interpolated and normalized for incidence;
geometric derivatives remain the input to receiver-plane PCF. There is no new
normal palette upload, tessellation, forced higher LOD, or model-format change.
The GLSL varying payload is 63 scalars; the environmental branch reuses the
diffuse interpolator for vertex-local RGBA to avoid adding another float4.

Selection runs after camera-volume rejection for each drawable static or
skinned batch. Valid world-space batch bounds take precedence over an actor
anchor; an anchor is only a fallback for unknown bounds. Animated bounds are
computed from per-bone local boxes and the captured pose, not a fixed-radius
character sphere. Each selected light has finite position/color and a positive,
representable squared radius and reciprocal. Ranking is by maximum absolute
RGB contribution at the closest point of the box; ties retain registration
order. Selection is bounded to the strongest eight and does not allocate.
Unknown geometry with no anchor selects no lights.

The shader attenuation is `max(1 - distanceSquared * inverseRangeSquared, 0)`.
The reciprocal is prepared on the CPU once per selected light. In the GPU
constant buffer, `pointLightPositionRange[i].w` means **1/range²**; in
`RenderPointLight` it means **range in world units**. Confusing these two
representations changes the light radius dramatically. Full formulas, constant
offsets and overflow/alpha semantics are in
[lighting and shadows](../engine/lighting-and-shadows.md).

Pixel-mode map lamps also multiply their contribution by smooth-normal
incidence. The authored-lamp bitmask is carried independently from the shadow
slot mapping, so an emitter without a resident map does not light a back-facing
surface, indoors as well as outdoors. Untyped effects/fill and vertex-local
quality retain distance-only lighting. Shadow gradients always use geometric derivatives,
not the smoothed normals, and point receivers use focus-relative positions.

Static stages explicitly exclude the object-light pool: its illumination is
already baked into their vertices and is neither added again nor subtracted.
Actors that enable object lighting and stage props receive the corresponding
positive, normal-aware dynamic light. An OBJ emitter's atlas visibility therefore
cannot occlude its baked glow on static terrain, even when it shadows models.
The two bridge caches contain world-only or world-plus-object lights; receiver
type controls which list is captured, not a field-number condition. The shader's
`pointLightParameters.w` is reserved zero. SMD emitter metadata cannot provide an
exact decomposition of accumulated baked color; see
[interior torch receivers](../engine/lighting-and-shadows.md#interior-torches-and-baked-stage-receivers)
for the asset counts, receiver split and remaining limitations.

`StageMesh::BuildFromStage(stage, hiddenMaterialMask)` excludes material
`UseState & hiddenMaterialMask` faces from both camera and shadow meshes without
changing the source collision arrays. Normal gameplay uses `sMATS_SCRIPT_NOTVIEW`
(`wall:`, `0x0400`); the debug mask may be zero. The bridge invalidates the stage
mesh cache when that mask changes. No rule depends on a texture filename such
as WALL. Zero-transparency NONE/ALPHA surfaces without render-latter are grouped
by 512-unit XZ centroid cells so distant lamps do not share one map-wide batch.

`game/world/GameTime.h` is the shared server/gameplay schedule; environmental
presentation is a consumer, not another clock. One synchronized minute sample
drives the color gradient, sun/moon direction and directional-shadow eligibility.
The clear sky uses day 04:00..22:00, glow 22:00..23:00 and night otherwise.
HoSky's ordinary outdoor RGB/darkness transition samples that clock together
over ten game minutes. No extra hour of daytime brightness precedes the dawn
sun fade. The cloud/rain dome retains the map's clock-selected base profile;
weather transmission and tint remain independent. Special skies and indoor
overrides retain explicit fallback paths. Exact time/packet ownership, color keys and authored twilight
compensation are specified in the linked outdoor-lighting contract.
Nighttime moonlight transfers a bounded cool part of diffuse sky into the
dominant directional slot and reuses all three cascades. It does not add a
second atlas or change shader layouts. Shadow-enabled nights consequently pay
directional rendering cost as well as local-lamp cost. Ten-minute fades and a
continuous night arc prevent a discontinuity at the synchronized boundaries.

## Shadow culling and sampling cost

All three maps update together when a shadow frame is due. Receiver radii are
350, 1,250 and 5,200 world units; capture radii are 384, 1,344 and 5,376.
Depth extents are 1,800, 3,200 and 7,000. Map allocation requests 3,072 square,
then 2,048 on failure. Failure of both attempts leaves directional shadows
unavailable without disabling ordinary color rendering.
Allocation occurs once on the first enabled directional-frame request, with
failure retained until shutdown. The local atlas is independent and deferred
until a visible eligible authored light is collected. Initialized maps are
retained across temporary disable/enable transitions; unused UI/login sessions
pay neither allocation. See the lifecycle details in
[lighting and shadows](../engine/lighting-and-shadows.md#directional-shadow-lifecycle-and-filter).

The actor submission pre-test uses the **actual light clip volume** against
captured batch bounds. It must not reject an actor solely because its anchor
lies beyond an XZ distance: large meshes, offset pivots and oblique sunlight
can still intersect a cascade. No batches/unknown bounds fail open; normal
backend per-batch material eligibility and clipping still apply. Fully rejected
skinned submissions do not upload a palette. Captured shadow submissions with
at least sixteen batches also carry contiguous group bounds, rejecting whole
groups before per-batch traversal in both backends. Group construction belongs
to `ShadowFrameResources`; `ClipVolume` owns the unchanged clip arithmetic.
Unknown or malformed group bounds retain ordinary per-batch behavior. See
[the shadow traversal contract](../engine/lighting-and-shadows.md#local-point-shadow-atlas-and-scheduling)
for capture lifetime, partial groups, ordering and counter semantics.

The receiver's smooth-normal incidence (geometric fallback) is multiplied by filtered visibility.
When incidence is zero, near/middle receivers return zero without PCF fetches.
The far cascade still returns its smooth fade toward unshadowed coverage;
outside all cascades the compatibility result is one. With environmental
lighting the fade/outside result retains incidence and fades only visibility.
Derivatives are computed before
divergent cascade/alpha branches. The lit path retains the 36 comparisons,
per-texel receiver-plane correction and cross-cascade blending; this shortcut
does not lower filter quality or change bias. Multiplicative authored shadow
masks do not receive directional or local visibility again.

Local shadows retain sixteen resident emitter layers, each with six 512-square
views. The background budget is four updates per frame; pose-dirty residents
also refresh before current-frame receivers, up to sixteen total. Camera-volume influence, not a short
player-distance cutoff, controls candidacy. Non-updated layers stay shadowed;
slot replacement fades over 0.2 seconds and cannot expose the old owner's depth
to the new light. Unchanged layers refresh within four frames at full budget.
Captured actor pose generations and world bounds invalidate affected maps when
geometry moves, appears or disappears, including retiring maps; they do not
force all sixteen lights to refresh in an unchanged scene. The perspective PCF corrects the receiver plane at
each texel; a capped slope bias is not a substitute. See the complete
[local atlas contract](../engine/lighting-and-shadows.md#local-point-shadow-atlas-and-scheduling)
for projection, allocation, slot holes, latency and failure semantics.

## Presentation policy and Windows swap-chain contract

The client supports 1,920×1,080 and larger resolutions without a low-resolution
internal rendering scale. The selected scene dimensions determine rasterization
and post-effect dimensions; quarter-resolution glow is only an intermediate.
For uncapped measurements, configure the existing `ptReg.rgx` keys:

```text
"ScreenSize" "1920x1080"
"PresentationMode" "unlimited"
```

`capped` (the compatibility default) uses manual pacing with `FrameRateLimit`
1..1000, default 144, and swap interval zero. `synchronized` uses interval one
without manual pacing. `unlimited` disables both waits. Driver/compositor
policies can still limit delivery. None of these modes changes the 14 ms
simulation step. Existing installation settings are not overwritten by the
renderer. See [configuration](../data/ini-and-config.md) for parsing and units.

D3D11RenderBackend creates its hardware device with feature levels 11.0, 10.1,
then 10.0. It obtains the DXGI factory through that device's adapter rather
than creating an unrelated factory. The swap-chain selection is:

1. Query IDXGIFactory5 for `DXGI_FEATURE_PRESENT_ALLOW_TEARING`. Missing
   interface or failed query means unsupported.
2. If synchronized, or if tearing is supported, try IDXGIFactory2's
   `CreateSwapChainForHwnd` with `FLIP_DISCARD`, two buffers, RGBA8 UNORM
   and one sample. MSAA remains in the offscreen scene.
3. If the modern path is unavailable or creation fails, use the compatible
   two-buffer `DISCARD` chain. Unsynchronized systems without explicit tearing
   support use this fallback rather than silently imposing flip synchronization.
4. Set `ALLOW_TEARING` on creation only when supported and preserve it on
   every ResizeBuffers call. Present uses `DXGI_PRESENT_ALLOW_TEARING` only
   with interval zero on that chain. Synchronized Present never uses that flag.

DXGI automatic Alt+Enter is disabled: fullscreen remains the application's
window policy, not exclusive swap-chain fullscreen. BeginFrame rebinds the
backbuffer because flip presentation unbinds it. Resize unbinds/releases views,
resizes, recreates depth/color views and viewport, and returns false on failure.
Initialization failure releases partial device/target state. Shutdown resets
flip, tearing, last-present and device-lost state for the next device generation.
`UsesFlipPresentation`, `AllowsTearing` and `LastPresentResult` expose the
selected path and latest result, not a guarantee of physical scanout mode.
Present logs failed results; removed/reset devices set DeviceLost. Automatic
device recreation is not implemented.

The platform requirements follow Microsoft's
[flip-model guidance](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/for-best-performance--use-dxgi-flip-model)
and [tearing/resize contract](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/variable-refresh-rate-displays).
OpenGL continues to request and report its SDL swap interval.

## Quality boundaries and safe extension points

| Subsystem | Current contract | Constraint for extensions |
|---|---|---|
| Visibility | Camera/light clip volumes; animated per-bone bounds; asynchronous effect visibility queries | Shadow casters are not restricted to the camera's visible actors |
| Skinning | Up to four influences per vertex and 256 palette entries on the GPU; normals/tangents and eight UV sets; CPU deformation preserves influences exceeding the GPU limits | GPU palette size fits the OpenGL 3.3 minimum uniform-block capacity; larger rigs require partitioning or another explicit storage contract |
| Materials | Typed Priston, metallic/roughness and unlit models; eight texture bindings, independent normal/roughness/metallic/occlusion/emissive semantics, alpha modes and ordered opacity/late passes | Priston-authored signed lighting and blend equations coexist with the PBR BRDF; additional image channels cannot be inferred from old diffuse textures |
| Local lights | 128 captured candidates, eight per batch, finite-radius vertex/pixel evaluation; sixteen resident shadow emitters, four background refreshes plus pose-dirty residents | No clustered lists; over-budget emitters remain unshadowed; moving actors can require up to sixteen refreshes |
| Sun/moon | Three reused directional maps, smooth-normal incidence, geometric receiver-plane tent PCF, time/weather RGB and moving-light continuity | No area-light penumbra model, simulated lunar phase, ray tracing or indirect light transport |
| Textures | Native assets generate complete mip chains from the resolved base image; procedural texture references can supply authored levels; trilinear/anisotropic world sampling | Priston byte-space color and the PBR shader's linear-light evaluation share a display-encoded LDR target, not a globally linear/HDR workflow |
| Composition | RGBA8 scene, MSAA, legacy accumulation blur and quarter-size bright contrast | No HDR exposure/tone mapping, motion vectors, TAA, SSAO or SSR |
| Submission | Immutable frame snapshots, reused capacities and per-draw state/constant caches | Producer functions still mutate gameplay; arbitrary sorting/parallel replay is unsafe |
| Presentation | Capability-selected DXGI flip or compatible fallback; SDL OpenGL swap | Maximum achievable FPS remains scene-, CPU-, GPU- and driver-dependent |

The PBR shaders evaluate direct metallic/roughness lighting, but the renderer
does not supply image-based lighting or HDR composition. Extending that system
and introducing temporal techniques requires explicit material/asset,
depth/motion and history-validity contracts; a post-effect toggle alone cannot
provide those features. Replacing Priston shading requires an explicit mapping
for its authored blend, signed-light and effect inputs. It does not require
retaining obsolete graphics interfaces. Keep UI after composition and invalidate
temporal history on resize/effect transitions before adding history-dependent effects.

## Reproducible renderer checks

Changes to shared rendering contracts require compilation and regression checks
on both OpenGL and D3D11. `render-api-boundary` enforces the compile-selection
boundary and rejects obsolete graphics API contracts in project-owned C/C++ and
shader files, including excluded files, as well as old graphics link dependencies
in CMake metadata. Detection patterns, preserved format provenance and third-party
attributions are not runtime dependencies. This lexical guard supplements,
but cannot replace, call-path and import inspection. Shared
CPU and backend GPU checks must remain applicable to the affected contracts.

`cmake/RenderDomainTests.cmake` registers the active tests. CPU tests cover
light ranking/invalid inputs, mip filtering, animated bounds and projection
continuity. Hidden GPU fixtures exercise static/skinned receivers, cutout
derivatives, grazing contacts, far-cascade fade, coarse-triangle local lights,
signed light color/alpha, resource lifetimes and current-frame shadow ordering.
The Windows presentation fixture covers 1080p initialization, 1440p resize,
repeated Present/BeginFrame and both synchronization policies.

`PristonD3D11ShadowReceiverTests --benchmark` is an opt-in 1080p, single-sample
microbenchmark. It reports the adapter and median GPU time from seven batches
of 16 draws using disjoint/timestamp queries. Reference/optimized programs are
warmed, measured in alternating order, and compared against identical RGBA
readbacks after each batch. Batch minima/maxima expose measurement spread.
The shadow reference disables
only the three zero-incidence shortcuts and retains the same shader profile,
gather support and scene data; pixel buffers must match. Separate zero/one/eight
light cases expose vertex-versus-pixel cost and effect-versus-authored-light
provenance. The local-light reference disables only the no-atlas/non-authored
fast path, keeping shadow and material equations fixed. It excludes asset loading, full
gameplay, presentation, MMO population and CPU frame pacing; its reciprocal is
**not client FPS**. Normal CTest runs do not execute this benchmark. Store local
measurements in ignored workspace artifacts, not in project documentation.

`PristonCrowdRenderingBenchmark` is an opt-in real-asset diagnostic, declared
with `EXCLUDE_FROM_ALL` in `cmake/RenderDomainTests.cmake` when `BUILD_TESTING`
is enabled. It is not a CTest timing gate and does not require proprietary map
assets for ordinary builds. Build it explicitly in an already configured tree:

```text
cmake --build <build-directory> --config Release --target PristonCrowdRenderingBenchmark
PristonCrowdRenderingBenchmark trace.csv actors props night local [client-assets-root]
python tools/analyze_frame_metrics.py trace.csv --warmup-frames 32 --tail-frames 16
```

Run from the repository root, or pass the client asset root explicitly; its
default is `bin/Client`. `actors` is an integer from 0 through 30, while `props`,
`night` and `local` are 0 or 1. A 30-actor night case with animated map objects
and local shadows uses `trace.csv 30 1 1 1`. Select the executable under the
configuration directory for multi-configuration builds. The output directory
must be writable and the CSV filename must not already exist.

The fixture uses these existing assets, loaded with `MigrationPolicy::ReadOnly`,
texture migration disabled, compiled assets preferred, and explicit SMB binding:

- `field/ricarten/village-2.smd` and its textures;
- `field/ricarten/v-ani01.smd` through `v-ani14.smd` when `props=1`;
- `char/npc/Ahin/Ahin.smd` with `Ahin.smb`, and
  `char/monster/Chimera/kimera_A.smd` with `kimera_A.smb`, when `actors>0`.

Missing image references retain the renderer's normal missing-texture policy
(`PreserveReference`); the benchmark does not substitute new material content.
Inspect texture-load errors and use the same complete asset installation for
paired comparisons. A successful capture alone does not certify asset completeness.

Models are immutable and shared within each actor family; every visual instance
has an independent pose, mesh preparation and GPU resource owner. That last
choice is a fixture boundary: the game's `DrawModel` bridge shares model/mesh
selection entries and captures instances sequentially. The benchmark does not
establish the game's per-actor geometry memory consumption or submission cost.

The scene renders 160 frames at 1920 by 1009 with a fixed camera at
`(-35,653,-16683)` looking toward `(-35,203,-17533)` in world units, FOV 0.8,
near plane 16 and the scene far plane. Alternating Ahin/Chimera instances occupy
a six-column grid with spacing 70. Pose sampling advances 14 ms per frame with
37 ms per-instance phase offsets. The environment resolver supplies a fixed
09:15 day sample (`DarkLevel=0`) or midnight sample (`DarkLevel=145`). Night
lights come from the map's dynamic-light records and retain separate world and
object pools. This deterministic presentation input does not advance, replace
or contact the server's authoritative time/weather system.

The process explicitly enables pixel local lighting and point-shadow support;
`local=0` omits the point-shadow focus. Effective backend/MSAA, scene flags,
entity count, frame timings, draw/triangle counts and local-shadow metrics are
recorded by the existing `FrameMetrics` writer. Compare the same backend,
hardware, sample count, flags and retained frame range across alternating runs;
discard warmup and asynchronous-query tail frames with the analyzer. The
benchmark uses a hidden window, no sky, HUD, gameplay simulation, equipment
assembly or skill traffic. It does not spawn live NPCs, modify accounts or
validate maximum MMO population. Neither GPU-frame reciprocal nor hidden-window
frame cadence is a measurement of client FPS.

For separate image validation, set `PRISTON_TEST_RENDER_EVIDENCE` to a fresh
ignored directory. The final scene color target is resolved/read back and saved
through `RenderEvidence.h` as a lossless BMP; disable this option for timing
runs because readback synchronizes with the GPU. D3D11 and OpenGL use their
existing resource/function bindings without a production capture API. The
program returns 1 on invalid input, loading/rendering/capture failure, missing
GPU samples or an incomplete CSV. An unavailable SDL/OpenGL context returns
77; that exit is not a successful benchmark. A completed run is a diagnostic
result, not a threshold assertion or an image-equivalence assertion.

Set `PRISTON_TEST_RENDER_EVIDENCE` to a fresh ignored output directory when
running either receiver fixture to retain lossless BMP readbacks for selection
underlays, static/skinned equipment composites, smooth environment lighting,
night local-light modes, clear/rain moonlight occlusion and independent overlapping-lamp
occlusion. The shared test helper
normalizes the GL bottom-up readback to top-down rows and reuses CaptureImage.
It rejects an existing evidence filename. Normal CTest runs do not request
files. These controlled shader fixtures are not screenshots of gameplay and
do not establish scene coverage or an MMO performance target.
