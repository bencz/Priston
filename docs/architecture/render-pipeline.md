# Current Rendering Pipeline

The client uses OpenGL on Linux and can select OpenGL or D3D11 on Windows.
The application retains its authored simulation/presentation ordering while
the modern renderer captures and replays scene commands. A source-level pipeline
description is not proof that every equipment/effect caller has been exercised.

Paths below are relative to `src/` unless stated otherwise. Primary owners are
`app/WorldPresentation.cpp`, `render/bridge/GameRenderDevice.cpp`,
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
2. `app/WorldPresentation.cpp`: check renderer availability, prepare camera/lights,
   clear the target, draw sky, and publish the game-resolved solar direction.
3. Preserve producer order: **DrawPat3D → DisplayStage → DrawPat3D_Alpha →
   DrawPatShadow**. DrawPatShadow also submits weapons, shields, expansion
   effects and footprints; it is not merely a second shadow pass.
4. `render/bridge/GameRenderDevice.cpp` prepares resources and accepts typed draws.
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
| constants / lights | Copied StageShaderConstants and the active prefix of FramePointLights |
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

The light count is clamped to 128 at capture. Only that many 32-byte light
records are copied, not the whole 4,096-byte array; inactive slots may retain
older data and **must never be read beyond count**. The owned active records
remain immutable even if the bridge cache or later submissions change lights.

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
lighting coefficients. Up to eight selected local lights are added to this
component. The fragment stage then performs the material's ordered texture
operations, adds the legacy overflow channel, applies directional visibility,
alpha test and fog. An additive light value is not a physical luminous intensity.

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
modes, avoiding a blanket change to baked lighting.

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

## Shadow culling and sampling cost

All three maps update together when a shadow frame is due. Receiver radii are
350, 1,250 and 5,200 world units; capture radii are 384, 1,344 and 5,376.
Depth extents are 1,800, 3,200 and 7,000. Map allocation requests 3,072 square,
then 2,048 on failure. Failure of both attempts leaves directional shadows
unavailable without disabling ordinary color rendering.

The actor submission pre-test uses the **actual light clip volume** against
captured batch bounds. It must not reject an actor solely because its anchor
lies beyond an XZ distance: large meshes, offset pivots and oblique sunlight
can still intersect a cascade. No batches/unknown bounds fail open; normal
backend per-batch material eligibility and clipping still apply. Fully rejected
skinned submissions do not upload a palette. Stage culling remains per batch.

The receiver's geometric incidence is multiplied by filtered visibility.
When incidence is zero, near/middle receivers return zero without PCF fetches.
The far cascade still returns its smooth fade toward unshadowed coverage;
outside all cascades the result is one. Derivatives are computed before
divergent cascade/alpha branches. The lit path retains the 36 comparisons,
per-texel receiver-plane correction and cross-cascade blending; this shortcut
does not lower filter quality or change bias. Multiplicative authored shadow
masks do not receive directional visibility again.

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
| Skinning | One bone per vertex, up to 128 bones; retained CPU-deformed path | Multi-weight skinning requires a new vertex contract and loader compatibility |
| Materials | Up to eight authored texture stages, signed lighting, seven blend modes, ordered opacity/late passes | Albedo/normal/roughness/metalness/emission are not authored independent PBR inputs |
| Local lights | 128 captured candidates, eight per batch, finite-radius vertex/pixel evaluation | No clustered lists, local-light shadows or physically based BRDF |
| Sun | Three directional maps, geometric incidence, tent PCF and moving-light continuity | No area-light penumbra model, ray tracing or global illumination |
| Textures | Complete mip chain, optional authored levels, trilinear/anisotropic world sampling | Byte-space legacy color is not a globally linear/HDR workflow |
| Composition | RGBA8 scene, MSAA, legacy accumulation blur and quarter-size bright contrast | No HDR exposure/tone mapping, motion vectors, TAA, SSAO or SSR |
| Submission | Immutable frame snapshots, reused capacities and per-draw state/constant caches | Producer functions still mutate gameplay; arbitrary sorting/parallel replay is unsafe |
| Presentation | Capability-selected DXGI flip or compatible fallback; SDL OpenGL swap | Maximum achievable FPS remains scene-, CPU-, GPU- and driver-dependent |

PBR, HDR and temporal techniques therefore require explicit material/asset,
depth/motion and history-validity contracts; a post-effect toggle alone cannot
provide those features. Preserve the legacy path for assets that do not supply
the additional data. Keep UI after composition and invalidate temporal history
on resize/effect transitions before adding history-dependent effects.

## Reproducible renderer checks

`cmake/RenderDomainTests.cmake` registers the active tests. CPU tests cover
light ranking/invalid inputs, mip filtering, animated bounds and projection
continuity. Hidden GPU fixtures exercise static/skinned receivers, cutout
derivatives, grazing contacts, far-cascade fade, coarse-triangle local lights,
signed light color/alpha, resource lifetimes and current-frame shadow ordering.
The Windows presentation fixture covers 1080p initialization, 1440p resize,
repeated Present/BeginFrame and both synchronization policies.

`PristonD3D11ShadowReceiverTests --benchmark` is an opt-in 1080p, single-sample
microbenchmark. It reports the adapter and median GPU time from seven batches
of 16 draws using disjoint/timestamp queries. The shadow reference disables
only the three zero-incidence shortcuts and retains the same shader profile,
gather support and scene data; pixel buffers must match. Separate zero/one/eight
light cases expose vertex-versus-pixel cost. It excludes asset loading, full
gameplay, presentation, MMO population and CPU frame pacing; its reciprocal is
**not client FPS**. Normal CTest runs do not execute this benchmark. Store local
measurements in ignored workspace artifacts, not in project documentation.
