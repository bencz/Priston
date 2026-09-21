# Current Rendering Pipeline

The client uses OpenGL on Linux and can select OpenGL or D3D11 on Windows.
The application retains its authored simulation/presentation ordering while
the modern renderer captures and replays scene commands. A source-level pipeline
description is not proof that every equipment/effect caller has been exercised.

Paths below are relative to `src/` unless stated otherwise. Primary owners are
`app/WorldPresentation.cpp`, `compat/render/GameRenderDevice.cpp`,
`render/scene/RenderSystem.cpp`, `render/passes/WorldPass.cpp`,
`render/passes/SceneReplayPass.cpp`, and `render/passes/PresentationPass.cpp`.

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
    Complete --> Shadows[Current cascades if no early replay]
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
2. `app/WorldPresentation.cpp`: recover surfaces, prepare camera/lights,
   clear the target, draw sky, and publish the game-resolved solar direction.
3. Preserve producer order: **DrawPat3D → DisplayStage → DrawPat3D_Alpha →
   DrawPatShadow**. DrawPatShadow also submits weapons, shields, expansion
   effects and footprints; it is not merely a second shadow pass.
4. `compat/render/GameRenderDevice.cpp` prepares resources and translates calls.
   WorldPass captures geometry, materials, textures, constants and poses into
   WorldFrameResources and ShadowFrameResources. SceneCommands retains the
   interleaving of world, projected primitives, screen draws, scissor, depth
   clears and visibility queries.
5. SceneReplayPass::CompleteWorld updates cascades before replay if no early
   replay has occurred, then ends caster collection. Authored lighting is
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
it true. Current-world shadows are updated only when all four conditions hold:

- sceneCaptureActive is true;
- sceneReplaySegments is zero;
- shadowFrameActive is true;
- pendingShadowFrameValid is true.

It then FlushWorld and SetDirectionalShadowFrame(nullptr), ending collection.
The completion guard is reset by BeginFrame, not by an arbitrary FlushWorld.

EndFrame calls FlushWorld, disables capture, ends World timing, and calls
UpdateDirectionalShadows for the pending fallback. It then applies post effects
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
true and that snapshot receives shadows. Replay does not advance actor animation.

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
- The bridge excludes already-marked visible-generation casters before adding
  nearby off-camera stage objects. Shadow light volumes are independent of the
  camera frustum.
- FlushWorld releases segment commands/snapshots after replay; it is not a
  second automatic replay of the complete frame.

### WorldFrameResources snapshot contract

| Member | Capture/lifetime |
|---|---|
| mesh | Static/non-skinned mesh snapshot; released by mesh.Shutdown on clear |
| skinnedGeometry | shared_ptr to immutable skinned geometry |
| batches | Captured WorldBatchState, including time-dependent material selection |
| textures | Per-batch captured texture-stage references |
| texturePins | shared_ptr leases from the texture cache, keeping referenced texture resources alive |
| constants / lights | Copied StageShaderConstants and FramePointLights |
| worldAnchor[3] | Copied actor world anchor |
| palette | Copied boneCount × 16 floats for skinned actors |
| boneLighting | Copied boneCount ActorBoneLighting records |
| depthWrite / receiveDirectionalShadow | Per-submission state |

Skinned capture clamps boneCount to [0, kMaxSkinningBones] and copies palette and
lighting only when count is nonzero and both source pointers exist. Texture
capture pins only stages marked present whose cache lease succeeds; missing
leases leave that stage null. This is resource lifetime retention, not a snapshot
of arbitrarily mutable texture pixels.

Snapshots are kept in a reusable deque with a used count. Clear releases
resources and clears used snapshots' vectors, then resets used to zero; the
container can retain reusable capacity. Get asserts index < used. Capture,
replay and release belong on the render thread with a live device.

### Captured scene draws versus pending UI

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
64 × sampleCount, and returns 1 for an invalid probe. A valid probe asks the
projected renderer for a query request and its available coverage; it enqueues
Visibility only when request.issue is true. The returned opacity is smoothed
from that coverage, not a synchronous read of the newly queued query.

Elapsed seconds are clamped to [0,0.1]. The response coefficient is 10 when
coverage rises and 7 when it falls; blend = 1 - exp(-response × elapsed).
Opacity is interpolated toward clamped coverage and returned in [0,1].
BeginFrame removes fade entries unused for more than 300 render frames.

## Cross-subsystem constraints

| Existing coupling | Consequence |
|---|---|
| smPlayD3D writes ActionGameMode and MoveMode | Do not move the producer to a worker or execute it early without separating state ownership |
| DrawGameState expires messages and changes quit/disconnect state | It is not a pure rendering consumer |
| World/UI queues coexist with texture/clear barriers | Identify barrier causes and replay segments before combining passes |
| Pose/material data is copied for color and shadows | Consolidation must preserve lifetime and submission version |
| Actors intentionally submit multiple poses/passes | Audit by entity + pose/version + state, not address alone |
| DX7/8-style surface/state facade still has callers | Migrate producers to typed commands/UiDrawList before removing the facade |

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
