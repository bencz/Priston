# Current Rendering Pipeline

The client renders with Vulkan on Windows and Linux; it is the only renderer
(the Direct3D 11 and OpenGL backends were removed, see
[vulkan-backend.md](vulkan-backend.md)). The application retains its authored simulation/presentation ordering while
the modern renderer captures and replays scene commands. A source-level pipeline
description is not proof that every equipment/effect caller has been exercised.

Paths below are relative to `src/` unless stated otherwise. Primary owners are
`app/WorldPresentation.cpp`, `render/bridge/GameRenderDevice.cpp`,
`render/scene/RenderSystem.cpp`, `render/passes/WorldPass.cpp`,
`render/passes/SceneReplayPass.cpp`, `render/passes/PointShadowPass.cpp`,
`render/passes/DirectionalShadowPass.cpp`, and `render/passes/PresentationPass.cpp`.

## Backend boundary and common implementation

`render/backends/BackendTypes.h` is the single C++ boundary between the passes
and the backend: it maps every `Modern*` type (render backend, resource
backend, stage renderer, filter effect, shadow map, texture caches and so on)
to its Vulkan class under `render/backends/vulkan`. There is no renderer
definition or configure option. Passes, scene capture/replay, profiling and
game producers call these typed contracts without backend `#if` branches and
without virtual dispatch for every draw. OS-specific host/input/text/surface
branches are a separate platform boundary, not permission to call a graphics
API from gameplay code.

The backend implementations own native handles and GPU commands. Shared code
under `render/shared` owns API-independent decisions (kept separate from the
backend so their meaning does not depend on the native API):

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
| WorldBatchOrder | Four-pass material index order shared by static and skinned draws; with a camera, native opaque batches first, nearest first |
| LightClusters | Per-view clustered point-light masks (16x9 tiles, 24 log-distance slices, 128 bits per cluster) and a four-entry cache; the backend uploads the uint buffer as the uniform light table `uClusterLights` (Vulkan binding 36) and the texel buffer `uLightClusterMasks` (source binding 19, `point_shadow.glsl`). See [clustered point lights](../engine/lighting-and-shadows.md#clustered-point-lights) |
| GpuQueryFrameState | Timestamp-scope masks, pending-slot reuse and tick-to-millisecond conversion; APIs own query allocation/readiness/readback |
| StreamDrawStatistics | Issued triangle-list draw and upload-payload counting; backends record native submission events |
| PointShadowCache | Four stable emitter/slot identities (the lamps nearest the player) and replacement fades; a face is redrawn the frame its animated-caster key changes. Lamps cast the shadows of animated models only. Backends (`*PointShadowAtlas`) hold one depth array of one slice per face |
| EnvironmentLighting | Copies the resolved environment frame into identical GPU constants; presentation owns time/weather palette and interpolation |

`WorldBatchOrder` visits ordinary front batches in ascending order, ordinary
rear/late batches in reverse, render_latter front ascending, then render_latter
rear in reverse. Zero-index batches are excluded. Constructed with the camera
position (as the backend's static and skinned draws do), it first visits the
ordinary opaque native batches by ascending distance from the camera to their
bounds, so early depth rejection skips what they hide, and omits them from the
authored passes. Classic (Priston) batches keep the authored order, which their
blended edges depend on. Without a camera it allocates nothing. Missing texture and camera visibility checks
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
native buffer handles. All creation, capture/replay and destruction require
the owning live device and its immediate context; destroyed GPU resources
retire only after the submissions that used them complete.

Texture preloading uses `LoadLinear(device, context, texture, owner)`.
Here linear means a non-sRGB texture resource, preserving authored
byte-space color; it does not change the cache's filtering or ownership policy.
Scene MSAA is reported by `FilterEffect::SampleCount`: the sample count of the
offscreen half-float scene, not the single-sample swap chain. Visibility
coverage and diagnostics use the same accessor.

Profiling obtains renderer/vendor/version/swap-interval metadata from the backend
(`RenderBackendMetadata`), never from native API calls embedded in the
recorder. Its 16-slot query ring
refuses to overwrite pending results, begins/ends each pass at most once, and
submits only frames with ended scopes. Invalid pass indices and reversed or
zero-frequency timestamps cannot set valid bits. Vulkan timestamp pairs live in
one query pool per ring frame and are converted with the device's timestamp
period in `VulkanGpuFrameProfiler`; polling never waits for completion or
flushes merely to obtain a result. Local shadows
have a `pointShadows` scope from the first refreshed light through atlas unbinding,
independent of the three directional-cascade timings. A frame with no refreshed
local light has no local-shadow sample, not a fabricated zero. The scope is also
included in Frame and may overlap World during early-replay fallback; pass
timings must not be summed as total frame cost. Existing pass indices are stable;
the local-shadow scope is appended after Frame and the `ambientOcclusion` scope
(occlusion, screen-space or ray-traced, and its filter; resolved after the shadow
passes) after the local-shadow scope.
Further scopes follow in this order:

| Scope | Covers | Nested in |
|---|---|---|
| `environmentProbe` | Sky probe capture and filtering (`UpdateEnvironmentProbe`; one face, then one filter level, per frame; a whole capture for a new backdrop) | Frame |
| `localProbe` | Local reflection probe faces of this frame (`UpdateLocalProbe`) | Frame |
| `resolve` | Scene MSAA resolve and the overlay/world-layer split | Post |
| `volumetric` | Volumetric sun and lamp scattering and its upsample | Post |
| `depthOfField` | Depth-of-field gathers and composite | Post |
| `temporal` | Temporal antialiasing resolve with CAS | Post |
| `motionBlur` | Velocity motion blur tiles and gather | Post |
| `bloom` | Bloom chain and lens scatter | Post |
| `adaptation` | Eye-adaptation luminance reduction | Post |
| `composition` | Final tone mapping, grading and dither pass | Post |
| `cameraDepth` | Camera depth and motion replay of the casters | Frame |
| `atmosphere` | Physical sky: its lookup tables when they change, the clouds' pass and their shadow map (`UpdateAtmosphere`) | Frame |
| `antiAliasing` | FXAA or SMAA of the composed world and the overlays over it (`AntiAliasing=fxaa` or `smaa`) | Post |

The filter effect records `bloom`, `adaptation` and `composition` through the
`GpuPassTimer` interface it receives from `RenderFrameMetrics`
(`SetPassTimer`). A disabled or skipped effect has no sample for that frame.

### Frame counter and trace contract

The `DevFrameMetrics` developer setting (`DeveloperSettings::frameMetricsPath`,
see [graphics settings](../data/ini-and-config.md#graphics-settings-ptregrgx))
opts into an exclusively created CSV, opened by the first renderer
initialization and asynchronously
written through a bounded queue. The existing first fifteen columns keep their
order; CPU rows append the fields below. GPU/metadata rows leave these columns
absent. Consumers must treat absent fields in older captures as unmeasured, not
zero. Each counter is reset at BeginFrame, not at an intermediate replay/UI pass.

| Appended field | Unit and scope |
|---|---|
| uiDraws | Actual UI-renderer draw commands, including ordered screen primitives and final HUD; not UI command count |
| projectedDraws | Actual projected-renderer draw commands, including depth-visibility probes; D3D chunks count independently |
| uiVertexBytes / projectedVertexBytes | Streaming vertex upload payload bytes, excluding driver storage/padding; successful ring writes count even if a later draw fails |
| shadowDraws / paletteBytes | Existing stage-renderer shadow commands and palette upload payload; the camera depth of the ambient occlusion pass is excluded (`DrawStatistics::depthPrepassDraws`, shown by the diagnostics overlay) |
| textureBindings / pipelineStateChanges | Existing world stage-renderer counters; not all API state changes in the frame |
| replaySegments / capturedVertexBytes | Ordered scene replay segments and copied vertex payload, not GPU upload or allocator counts |
| uiTextureBytes | Sum of single-level RGBA8 UI cache dimensions; excludes driver overhead and CPU copies |
| actorPrepareMs | Inclusive CPU milliseconds inside native/dynamic actor resource updates, including deformation, bounds and texture preparation; excludes game pose evaluation and first bridge mesh construction |
| actorCaptureMs | Inclusive CPU milliseconds capturing actor world/shadow submissions; immediate replay is included when scene capture is inactive |
| testedBatches / rejectedBatches | World stage-renderer batch visibility counters for the completed frame, matching the diagnostics overlay |
| pointLightsTested / pointLightsSelected | Existing stage-renderer totals over batch light selections; repeated lights count again in each batch, not unique emitters or shader invocations |
| pointShadowCandidates / pointShadowResidents / pointShadowUpdates | Distinct collected emitters, valid occupied layers with nonzero strength (including retiring layers), and fully refreshed emitters; the same counts as the diagnostics overlay |
| pointShadowDraws | Actual local-shadow draw commands, a subset of shadowDraws; not the number of cube faces or emitters |
| pointShadowCpuMs | Inclusive CPU time of the point-shadow pass: planning (selection, caster-revision invalidation, scheduling) and recording, which may run on a worker. Excludes candidate collection/first atlas allocation and does not wait for GPU completion |
| waitMs | CPU time blocked before rendering in `BeginFrame`: the wait for the reused frame-in-flight fence plus swap chain image acquisition (`vkAcquireNextImageKHR`); excluded from submitMs |
| imageBarriers | Image layout and access barriers the Vulkan contexts recorded for the frame (`Device::ImageBarriers`), uploads included |

The point-light fields occupy zero-based CSV columns 33--39, after the three
optional CPU-scope columns. Ordinary CPU rows leave columns 30--32 empty.
The local-shadow CPU timer uses the existing opt-in duration scope: it performs
no clock reads when both diagnostics and CSV recording are disabled. Work
counters reset at BeginFrame, including frames that never update a local map.
A frame that does not plan point shadows has zero local CPU time and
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
thread-local sink lookup. In an instrumented build, `DevProjectedMetrics`,
together with `DevFrameMetrics`, enables
fine CPU attribution through the same recorder and `CpuDurationScope`. It emits
`cpuScope` rows using the appended `cpuScope`, `cpuScopeMs`, `cpuScopeCalls`
columns (zero-based indices 30--32). Earlier columns are empty except record type
and source frame ID. The thirteen scopes are `GeomVertex2D`, `DxProjectionWork`,
`SetDynamicLight`, `SetDynamicObjLight`, `ClipRendFace`, `BuildProjectedVertices`,
`AddStageVertex`, `AddObjectVertex`, `RenderD3D`, `FindRenderFace2D`,
`RenderD3DMaterial` (the single-material overload), and the actors' pose evaluation
on the game thread, which `actorPrepareMs` does not include: `EvaluateModels`
(`smCHAR::EvaluateModels`, body, head and talk poses) and `GetNodeTransform` (a
node's chain, or an explicit pose evaluated for a node). Each enabled interval emits
all thirteen rows, including explicit zero-call rows. Calls count entries, including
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

### Shader sources and build-time compilation

Every GPU program is written once, in GLSL 4.50, under `src/render/shaders`, and
the renderer runs the optimized SPIR-V the build generates from it. No shader is
compiled from source text, read from disk or assembled at run time.

**Files.** Each program stage is one `*.vert` or `*.frag` file that `#include`s
shared `*.glsl` fragments (GL_GOOGLE_include_directive; includes resolve against
the including file, then the shader root):

| Fragment | Contents |
|---|---|
| `common.glsl` | `saturate` overloads, `Luminance` (Rec. 709), `InterleavedGradientNoise` (Jimenez 2014) and the API convention helpers below |
| `stage_constants.glsl` | `StageDraw`, `StageLights` and `StageView` blocks (bindings 0, 38, 37), `ReceiverOrigin`, `ApplyActorOutlineOffset`, per-vertex `EvaluatePointLights` |
| `world_interface.glsl` | Stage/actor interpolators, `STAGE_UV(I)`, `WriteWorldOutputs`, `WriteStageCoordinates`, `CascadePosition` |
| `actor_interface.glsl` | `BonePalette` (binding 1) and `ActorNormals` (binding 2) blocks and skinning functions |
| `shadow_receiver.glsl` | Directional cascades (comparison maps at bindings 8–10, raw depths at 27–29), normal-offset tent PCF and soft shadows, incidence |
| `point_shadow.glsl` | Point-shadow atlas (binding 11), clustered light buffer (binding 19 as words, 20 as four-word texels), shadowed local lights |
| `pbr.glsl` | Environment probe (bindings 12–14), local reflection probe (binding 15), metallic/roughness shading, parallax, normal mapping |
| `screen_reflection.glsl` | Screen-space reflections: previous resolved scene (binding 17) and camera depth (binding 18) |
| `occlusion_receiver.glsl` | Scene occlusion (binding 16) and indirect light (22): `SceneOcclusion` bilateral upsample (also fills `gSceneIndirect`), `DisplayOcclusion` |
| `ambient_occlusion_interface.glsl` | `AmbientOcclusionConstants` block shared by the occlusion pass and its filter |
| `material.glsl` | `ApplyTextureOperation`, shared by world and projected programs |
| `ui_interface.glsl`, `projected_interface.glsl`, `shadow_interface.glsl`, `point_shadow_restore_interface.glsl` | Pass-specific blocks and interpolators |

World and projected programs share `material.glsl`, so authored RGB layer
equations have exactly one implementation. Projected alpha is always
multiplicative; arbitrary fixed-function argument/alpha-operation interpretation
is not part of the shader contract.

**Manifest.** `src/render/shaders/shaders.txt` lists one compiled stage per line:
`name stage source [DEFINE...]`. `stage` is `vertex` or `fragment`; each
`DEFINE` is defined to 1, and `NAME=VALUE` to that value. Stage `data` embeds
the source file's bytes as the array `CompiledShaders::name` instead (the SMAA
lookup tables). `#` starts a comment.
Names must be unique. The current programs are UI, fullscreen (filter and
environment probe), point-shadow restore, projected primitives, stage and
skinned stage, the stage fragment and its variants (below), the FXAA and SMAA
passes, the static/skinned shadow casters and their motion variants
(`PRISTON_MOTION`), the screen-space ambient occlusion pass and its filter, the
temporal resolve, the motion blur, the volumetric light and the depth of field.

**Compiler.** `tools/ShaderCompiler.cpp` builds the host tool
`PristonShaderCompiler` (glslang, SPIRV-Tools and the SPIRV-Cross core library
from vcpkg). A custom command runs
`PristonShaderCompiler --manifest shaders.txt
--output <build>/`render/CompiledShaders.h` (generated in the build tree) whenever the
tool, the manifest or any shader file changes. Only the `PristonRenderShaders`
target runs it (`PristonEngine` depends on that target): a custom command listed
by several Visual Studio projects runs once per project, and two parallel runs
failed to rename the same output. For each shader entry it:

1. prepends `PRISTON_VERTEX_SHADER` or `PRISTON_FRAGMENT_SHADER` and the
   entry's defines;
2. compiles the source with glslang (Vulkan client semantics, GLSL 450,
   Vulkan 1.3 environment) to SPIR-V 1.6;
3. runs the SPIRV-Tools performance passes (`RegisterPerformancePasses`);
4. offsets every texture binding by `kVulkanTextureBindingBase` and reflects
   the stage's descriptor bindings with SPIRV-Cross (see
   [vulkan-backend.md](vulkan-backend.md#shaders)).

The generated header defines, in `Priston::Render::CompiledShaders`, one
`CompiledShader` (`render/shared/CompiledShader.h`: SPIR-V code pointer, byte
size, name and its `ShaderBinding` table) per entry. The tool rewrites the
header only when its content changes. A compile, optimization or reflection
error fails the build with the tool's message, so every build compiles the
whole manifest.

The backend creates programs with `Program::Create(device, vertex, fragment,
vertexLayout)` (`backends/vulkan/VulkanCore.h`): one shader module per stage
and a push-descriptor set layout that is the union of the two stages' binding
tables. `vulkan-core` creates every manifest pair and driver-compiles a
pipeline for every full-screen program.

**API conventions.** Sources use clip depth in [0, 1], render-target texture
coordinates with v = 0 at the top row, and window coordinates and screen-space
derivatives growing downward; the Vulkan viewport is flipped (negative height)
so clip y points up. `common.glsl` holds the helpers built on these
conventions: `NdcToTargetUv` (v scale −0.5; used for shadow-map, point-atlas
and fullscreen coordinates), `ScreenDdy`
(`dFdy`, the derivative toward the next row below, so geometric normals and
cotangent frames use one orientation) and `FragmentNdc`
(light-cluster lookup). Raw `gl_FragCoord` is used where only internal
consistency matters: LOD dither, the static point-shadow restore copy and the
environment probe's cube-face rows, which index rows in storage order.
Pixel-space matrices built by the backend (UI and projected ortho) use the
[0, 1] depth mapping.

**Bindings.** The sources number uniform blocks and textures separately; in
the SPIR-V every texture binding *n* becomes descriptor binding
*n* + `kVulkanTextureBindingBase` (8) of set 0 while block binding *n* stays
*n* (see [vulkan-backend.md](vulkan-backend.md#shaders)). Textures at source
bindings 16 and above are read only with `texelFetch` (the Direct3D 11
backend had sixteen sampler registers; the shaders keep that layout), and the
clustered light buffers, which need no sampler, are uniform texel buffers.
Each texture has exactly one sampler state, which the backend binds for its
slot.

| Program | Binding | Resource |
|---|---|---|
| Stage/actor fragment | 0–7 | Material stages: Priston materials use the shared anisotropic wrap sampler; native materials use their authored sampler per stage |
| | 8–10 | Directional cascades, point/clamp sampler |
| | 11 | Point-shadow atlas (2D array), same sampler, read with `textureGather` (2x2 PCF) |
| | 12, 13, 14 | Environment specular cube, irradiance cube, BRDF table |
| | 15 | Local reflection probe's specular cube, with the environment sampler |
| | 16 | Scene occlusion (half-resolution RGBA16F), read with `texelFetch`; no sampler state is bound |
| | 17, 18 | Previous resolved scene and camera depth of the screen-space reflections, read with `texelFetch` (manual bilinear for the scene) |
| | 19, 20 | Light-cluster words and four-word texels (`usamplerBuffer`, uniform texel buffers) |
| | 22 | Screen-space indirect light (half-resolution RGBA16F), read with `texelFetch` like 16 |
| | 23 | The physical sky's clouds (RGBA16F image by azimuth and elevation, a their transmittance), linear sampler wrapping in azimuth, read with a Catmull-Rom spline |
| | 24 | Cloud noise volume (RGBA16F 3D), linear sampler wrapping in every axis: the moon's maria, the stars' Milky Way, the cirrus and the aurora |
| | 25 | Sky view of the physical sky (RGBA16F), linear sampler wrapping in azimuth |
| | 26 | Clouds' shadow map (R8, 6 km around the camera), linear sampler |
| | blocks 0, 38, 37 | `StageDraw`, `StageLights`, `StageView` ↔ the regions of `StageShaderConstants` (608, 560 and 832 bytes; [layout](../engine/lighting-and-shadows.md#shader-data-layout)) |
| Motion skinned caster vertex | block 3 | `PreviousBonePalette` (256 float4x4) |
| Skinned vertex | blocks 1, 2 | `BonePalette` (256 float4x4), `ActorNormals` (256 × 3 float4) |
| Shadow caster fragment | 0 | Cutout base texture: `shadowAlphaSampler` for Priston, the stage-0 authored sampler for native masks |
| Filter | 0–3, block 0 | Primary, secondary, bloom, adaptation (pass 12, overlay restore: effects, final scene, world layer); `FilterConstants` ↔ `FilterShaderConstants` |
| Environment | 0, block 0 | Captured cube; `EnvironmentConstants` ↔ `EnvironmentShaderConstants` |
| Ambient occlusion, filter | 0, 1, block 0 | Camera depth and previous resolved scene (pass), or raw occlusion and raw indirect light (filter), `texelFetch`; the occlusion target, and the indirect light's only in the `PRISTON_AO_INDIRECT` programs; `AmbientOcclusionConstants` ↔ `AmbientOcclusionShaderConstants` |
| Temporal resolve | 0–3, block 0 | Resolved scene, history (linear clamp), motion, camera depth; `TemporalConstants` ↔ `TemporalShaderConstants` |
| Motion blur | 0–4, block 0 | Colour (linear clamp), motion, camera depth, row/tile/neighbourhood maxima, per-pixel blur vector and view depth (pass 0 prepares, passes 1–3 find the maxima, pass 4 reconstructs); `MotionBlurConstants` ↔ `MotionBlurShaderConstants` |
| Depth of field | 0–6, block 0 | Scene colour, camera depth, half-resolution copy, tile maxima, background and foreground layers, the gathers' spiral table (linear clamp; all but the composite's layers read with `texelFetch`); `DepthOfFieldConstants` ↔ `DepthOfFieldShaderConstants` |
| Atmosphere tables | 0–5, block 0 | Transmittance and multiple-scattering tables (linear clamp), read by the later passes; the sky view (wrapping in azimuth) and the cloud noise volume (wrapping), read by the cloud passes; the clouds' history and this frame's marched texels, read by the merge; `AtmosphereConstants` ↔ `AtmosphereShaderConstants` |
| Volumetric light | 0–5, block 0 | Resolved scene, camera depth, half-resolution scattering, the three cascade depths (point sampler without comparison), all `texelFetch`; `VolumetricConstants` ↔ `VolumetricShaderConstants` |
| UI | 0, block 0 | Sprite texture; `UiConstants` ↔ `UiShaderConstants` |
| Projected | 0–7, block 0 | Material stages; `ProjectedConstants` ↔ `ProjectedShaderConstants` |
| Rain drops and splashes | 0, block 0 | The rain occlusion map (R32F uniform texel buffer, read with `texelFetch`); `RainConstants` ↔ `RainShaderConstants` |

Screen-pass block mirrors live in `render/shared/PassConstants.h`;
`ProjectedShaderConstants` lives with `ProjectedMaterialConstants` in
`render/shared/ProjectedMaterial.h`. Every block is laid out by std140 rules and
each C++ mirror keeps those offsets; scalars that share a 16-byte slot are
declared as scalars (never a `vec3` after a scalar).

**Vertex attributes.** Locations are written in the sources and equal the
vertex layouts of `VulkanStageRenderer`: world vertices position 0, light 1,
UV0–7 at 2–9, normal 10, tangent 11; skinned vertices position 0, normal 1,
light 2, UV0–7 at 3–10, tangent 11, joints 12, weights 13, lighting vector 14,
lighting mode 15. Shadow casters read the same locations. Vertex light is
`ivec4`, read as `VK_FORMAT_R16G16B16A16_SINT`. UI uses locations 0–6 and
projected primitives 0–13 in their `UiSpriteVertex` / `ProjectedPrimitiveVertex`
order.

Changes must keep the build compiling the manifest and the GPU fixtures
(`vulkan-core`, `vulkan-shadow-receivers` and the render tests) passing.

The Vulkan context records into the command buffer only the state that changed
since the previous draw (pipeline, dynamic state, vertex/index buffers and
descriptor bindings set since their last push; a new pipeline layout pushes
them all); see the context in [vulkan-backend.md](vulkan-backend.md).
No material, light-selection, opacity-pass or transparent-order policy depends
on that caching.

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
    Complete --> Shadows[Camera depth, occlusion, local atlas, then cascades if no early replay]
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
5. SceneReplayPass::CompleteWorld renders the camera depth (with motion in a
   temporal frame) and its screen-space occlusion, the local atlas and the
   cascades before replay if no early replay has occurred, recording these
   passes and the color replay in parallel (below), and prepares the volumetric
   sunlight from those cascades, then ends caster collection and clears active
   outdoor environment lighting. Captured draws retain their own values.
   Authored lighting is restored before effects and portraits.
6. Effects, sin3D, DrawPat2D, filters and map retain their call positions.
   GameHud composes labels/portraits/interface and calls Flip. Zoom uses
   VirtualDrawGameState; opening has its own DrawOpening/Flip.
7. Flip transfers UI and hands EndFrame to the frame thread (below). EndFrame
   replays remaining commands, performs pending shadow fallback, redraws this
   frame's backdrops into the environment probe and filters it, applies
   composition, draws pending UI and presents. Texture increment remains after
   Flip.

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
| DrawRain | An ordered rain entry after the world (`SceneCommands::Rain`: its constants and splash vertices); replay sets the target's size, the focal length and the temporal jitter, and `VulkanRain` draws the drops and splashes testing the scene's depth |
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
The scene target has the output's size, or the `RenderScale` percent of it when
the previous frame ran the temporal resolve; the temporal resolve then
reconstructs the output (see
[render scale](../engine/filter-effects.md#temporal-antialiasing-and-motion-blur)).
`ClearScene` (a colour clear
during an active frame) re-begins the scene at the size BeginFrame chose.

CompleteWorld first returns if worldCompleted is already true, otherwise sets
it true. Current-world shadow updates run before replay when both conditions hold:

- sceneCaptureActive is true;
- sceneReplaySegments is zero.

Within that scope each pass is planned in order on the calling thread: the
camera depth (`PlanCameraDepth`: a screen-space frame, the camera named by the
first world draw and either the occlusion programs or motion for the frame's
temporal effects), the point shadows (`PlanPointShadows`: pendingPointShadows and
a ready atlas), the cascades and the ray scene's capture
(`PlanDirectionalShadows`: pendingShadowFrameValid and ready maps) and the
occlusion (`PlanAmbientOcclusion`). Enabling their collection also requires the
corresponding active source/focus. Planning makes every decision and sets every
piece of state later passes and the color replay read (cascade matrices and
validity, lamp slots and faces, reflection and occlusion requests, allocated
targets); recording only records commands.

The passes then record in parallel (`ParallelPasses`, `render/scene`): the camera
depth, the point shadows, each cascade and the ray scene's capture record on the
job system's workers into their own contexts
([parallel recording](vulkan-backend.md#parallel-recording)), the occlusion after
the camera depth and the ray scene, and the color replay (`FlushWorld`) on the
calling thread with the immediate context once the occlusion and the ray scene
have recorded, since it reads their results. The GPU runs them in that order,
the color replay last. Each pass leaves the images it writes (camera depth and
motion, both atlas layers, each cascade, the occlusion) sampled, and later passes
sample them without barriers. The parallel contexts' draw statistics are merged
afterwards, and the casters are released once every pass replayed them
(`FinishDirectionalShadows`). `DevSerialRecording` records the same passes one
after another on the immediate context instead; the image is identical. Measured
on an i9-11900K (crowd benchmark, 30 actors with props at night, 960x504):
CompleteWorld takes 2.0 ms in parallel and 2.9 ms serially, about 0.4 ms of
frame CPU time; recording on other cores runs about 40% slower per pass than
on the calling thread (caches), and the color replay (1.3 ms) bounds it.
Current-point metadata is refreshed from cache ownership and fade state even
when no layer is rendered. Retiring valid owners may fade out; invalid or
reassigned slots cannot keep the old owner's receiver metadata. Matching still
requires the exact authored light identity in the captured batch's light list.

It then clears the occlusion request scope, records the passes and FlushWorld,
then SetDirectionalShadowFrame(nullptr) and SetPointShadowFocus(nullptr), ending
the collection scopes.
The completion guard is reset by BeginFrame, not by an arbitrary FlushWorld.

EndFrame calls FlushWorld, disables capture, ends World timing, renders the
camera depth with motion if no earlier pass did (a frame that replayed before
CompleteWorld), and calls UpdatePointShadows followed by
UpdateDirectionalShadows for pending fallback; these plan and record each pass on
the immediate context. Composition starts with the
volumetric sunlight, depth of field, temporal resolve and motion blur of a
world-view frame, applied to the world layer when interface or a portrait was
drawn into the scene after the world, with those overlays restored over the
result (see [world layer and overlays](../engine/filter-effects.md#temporal-antialiasing-and-motion-blur)).
Both updates consume the same immutable caster submissions. It then applies post effects
to the backbuffer, draws final pending UI, completes metrics and presents.
Calling BeginFrame again is not a substitute for consuming an unfinished frame:
its initial clear would discard queued scene data.

## Ordered command representation

SceneCommands is a segment ending at a readback, mutable-texture update,
target change or explicit UI flush. It stores an ordered vector of
`Entry { Kind kind; size_t index; }` and separate typed arrays. Indices and
vertex offsets remain valid when vectors grow; stored pointers into vector
storage would not provide that guarantee. The class never sorts commands.
Replay submits adjacent identical-state Screen ranges as one draw without
reordering them (see FlushWorld below), and likewise consecutive Projected
commands whose vertices are contiguous and whose textures, projected state,
blend, depth, alpha reference and target size match
(`SceneCommands::Projected::SameDraw`): effects submit one billboard per
command, and a draw blends its triangles in submission order, so the merged
draw composes identically.

A run of consecutive Projected commands with one adding or multiplying blend
(Lamp, AddColor, Shadow, InverseShadow) that writes no depth and one target size
(`SceneCommands::Projected::Commutative`) composes the same in any order: replay
(`DrawCommutativeRun`) draws it once per state (`SameState`, looked for among
the run's last 32 states), each state's triangles in submission order. Alpha,
colour and opaque blends keep their order. The effects benchmark's 1000
billboards over six lamp textures draw 6 times instead of 788; recording takes
2.3 ms instead of 3.3 (the grouping copy costs 0.14 ms of it), while the game
thread's submission, sharing memory with that recording, takes 1.6 ms instead
of 1.4.

| Kind | Payload / replay behavior |
|---|---|
| World | Index into WorldFrameResources; replay static or skinned snapshot |
| Screen | Copied UiSpriteVertex range, texture reference, blend/depth/sampling/address/alpha state and dimensions |
| Projected | Copied ProjectedPrimitiveVertex range, texture-stage references, projected state, blend/depth/alpha and dimensions |
| Rain | `RainShaderConstants` but the target's size, focal length and jitter, the near and far drop counts, and the copied splash vertex range |
| ClearDepth | Executes depth clear at that exact position |
| Scissor | Enabled flag and left/top/right/bottom rectangle; world, screen and projected draws all clip to it (the backend sets the whole target while it is off) |
| Visibility | DepthVisibilityProbe consumed by the projected renderer at that position |

The common Primitive fields are offset/count, blend (default Alpha), depth
(default Off), alphaRef (default 0), width and height. Screen defaults to point
sampling and clamp addressing. Projected carries a texture array of
kMaxMaterialTextureStages and ProjectedPrimitiveState.

FlushWorld does nothing for an empty entry vector. Otherwise it begins the
World GPU interval, increments segment/command/vertex-byte statistics and walks
entries in insertion order. Adjacent entries of one kind share renderer state
without being reordered:

- A run of consecutive Projected entries is one projected pass
  (`BeginPass`/`EndPass`). Each draw sets the program, viewport, raster,
  blend, the eight material-stage elements of texture binding 8 and its
  uniforms on the Vulkan context, which records only what changed since the
  previous draw. EndPass releases what a standalone draw releases: the
  material texture binding. Any other entry kind, including Visibility, ends
  the pass first, and the depth probe draws standalone.
- A run of consecutive Screen entries with equal width/height shares one UI
  Begin/End. Each entry still applies its blend, depth, sampling, address and
  alpha-reference state; the UI renderer flushes before any change, so
  adjacent ranges with identical state and texture are submitted as one draw
  with the same triangles in the same order.

Projected uniforms are copied into the frame's upload ring with every draw
(`Context::SetUniform`). Projected and UI
vertices are written into the frame's host-visible upload ring
(`Device::AllocateUpload`, 16 MiB per frame in flight with overflow chunks)
and bound at their ring offset; a projected draw is split into chunks of at
most `kMaxDrawVertices` whole triangles. A ring range is never rewritten
before the GPU completes the frame that used it, so no per-draw fence is
needed; a failed allocation skips the remaining draw.

`ModernRenderSystem::ReadSceneColor` is a synchronous evidence readback for
tests and benchmarks; it returns the scene's size, smaller than the output
under `RenderScale`. It replays pending scene commands (FlushWorld), then the
filter effect resolves an MSAA scene into its resolve image and reads the
half-float image back (`Device::ReadImage`). It converts the half floats to
bytes with the frame's presentation (`PresentedSceneByteColor`: tone map, no
bloom), so colors up to one read back exactly. Rows are returned top-down, as
`tests/RenderEvidence.h` expects. The call stalls the GPU and is not used by
the client frame path. World snapshots use captured constants; current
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
- Pipelines are created on first use of each state key through one
  `VkPipelineCache`. `Vulkan::Device` seeds it from
  `<working directory>/cache/vulkan-pipelines.bin` (the client's
  `bin/Client/cache`), ignored unless its header names this GPU's vendor,
  device and pipeline-cache UUID, and saves it atomically at shutdown when a
  pipeline compiled since the load grew it. Drivers without their own shader
  cache then skip recompiling on the next run.
- Beside it, `vulkan-pipelines.list` holds one recipe per pipeline a run
  created (the program's name, the attachment formats and blend states, the
  depth format, sample count and alpha-to-coverage; `PipelineRecipe`, at most
  4096, written atomically at shutdown when a new one was added). When a program
  is created, a background job (`Program::precompile_`) compiles the recipes of
  its name outside the device's lock, so the frames that first draw with it
  find the pipelines made; destroying the program stops and awaits the job. A
  pipeline the draw needs while the job is still compiling it is created by the
  draw, and the later of the two is discarded. In the crowd benchmark the first
  frame created 30 pipelines on the draw path (27 ms with an empty driver cache,
  7 ms with a warm one); the next run created none there, all 35 precompiled.
  `SetPipelineCacheDirectory` moves both files (tests use a temporary directory).

### Thread ownership and parallel-work constraints

In the Windows host loop, `app/WinMain.cpp` calls `PacePresentation`, enters
`cSection_Main`, runs `PlayD3D` (simulation and presentation), drains
`PlayRecvMessageQue`, then leaves the section. The game thread draws the frame:
every capture, upload, barrier replay and result the game reads (picking
rectangles, `RendSucess`, hand sockets, portraits, depth visibility) stays on
it. The render-thread references in this document mean whichever thread holds
the renderer at that moment, as below.

Frame thread. `RenderDevice::Flip` (`render/bridge/GameRenderDevice.cpp`)
runs the frame overlay callback, transfers the UI list, arms a requested
capture and trims the model cache on the game thread, then hands
`ModernRenderSystem::EndFrame` (and the capture's save) to `FrameThread`, a
dedicated thread, and returns. The game thread goes on with the next frame's
simulation (network dispatch, actors, effects, interface) while the frame
thread records the remaining passes, post-processing and UI, submits and
presents (the present's VSync wait included). One thread at a time uses the
renderer: every bridge path into it (`Impl::Modern()`, `Renderer()` for the
free functions and callbacks, `GetModernRenderSystem()`, the stage and model
resource releases) first waits for the frame in flight (`FrameThread::Await`;
the frame thread itself never waits), and `Presentation::SetSettingsWriteGuard`
makes every graphics, developer or pacing settings change wait the same way,
since the frame reads them. The first renderer call of the next frame
(normally `ClearViewport`'s `BeginFrame`) therefore joins the previous frame,
and nothing the game reads from drawing changes order. `IsDevice` does not
wait: while a frame is in flight it reports the previous frame's outcome, and
a failed frame makes the next `Flip` and `IsDevice` report failure. Code that
keeps a raw `ModernRenderSystem` pointer across `Flip` (tests) must fetch it
again through `GetModernRenderSystem()`. Renderer code takes none of the game's
critical sections, so waiting while the game thread holds `cSection_Main` or
the draw section cannot deadlock. Benchmarks and tests that drive
`ModernRenderSystem` directly keep calling `EndFrame` synchronously.

Recording jobs. Inside `CompleteWorld`, while the game thread holds the
renderer, the camera depth, point shadow, cascade, ray scene and occlusion
passes record on the job system's workers into parallel Vulkan contexts and the
game thread records the color replay; `CompleteWorld` returns only after every
pass has recorded, so no worker touches the renderer outside that call. The
workers read the frame's snapshots and the planned pass state and write only
their own context, their own targets and the stage renderer's per-context
state.
`PresentationPacing.cpp` returns immediately unless the presentation fallback
set a nonzero `pacingRate` (a driver that refused synchronization). Only then
does it wait through `Priston::Platform::SleepUntil`. On Windows it uses a
thread-local waitable timer created with `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`,
because a plain `Sleep`/`sleep_until` rounds up to the process timer tick
(about 15.6 ms unless the process raises its timer resolution), which would
break a 144 Hz rate; without that timer it yields until the deadline. POSIX uses
`std::this_thread::sleep_until`. A timed wait still ends a few tenths of a
millisecond late, so the pacer sleeps to `kSpinMargin` (1 ms) before the
frame's deadline and spins the rest with `pause` (as Etervale's limiter does):
frames limited to 60, 120 or 144 FPS with 6 ms of work deviate by 0.001-0.002 ms
instead of 0.22-0.32 (95th percentile 1 microsecond over the period instead of
0.3-0.55 ms), at the cost of up to a millisecond of spinning a frame.
Simulation timing is unaffected: ticks derive from `GetTickCount`, not from
this wait.
GPU timestamps and CPU submit durations overlap in execution and must not be
added together to predict frame time. CPU submission excludes the wait at
BeginFrame for the reused frame-in-flight fence and the swap chain image
acquisition, reported apart as `waitMs` (F9: "Wait (GPU/display)"): time the
CPU spent idle because the GPU or the display was still busy with earlier
frames. A large wait with a small submission marks a GPU- or VSync-bound
frame.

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
| mesh | Static/non-skinned mesh snapshot (buffers and the generation's shared replay batches); released by mesh.Shutdown on clear |
| skinnedGeometry | shared_ptr to immutable skinned geometry |
| batches | Captured WorldBatchState, including time-dependent material selection |
| textures | Per-batch captured texture-stage references |
| texturePins | shared_ptr leases from the texture cache, keeping referenced texture resources alive |
| constants / lights | Copied StageShaderConstants; the lights as a shared copy of the active prefix of FramePointLights (`Lights()`), one a frame for a list with a revision, shared by every snapshot that captured it |
| worldAnchor[3] | Copied actor world anchor |
| palette | Copied boneCount × `kSkinningPaletteFloats` (12) floats for skinned actors |
| depthWrite / receiveDirectionalShadow / receivePointShadow | Independent per-submission state |

Skinned capture clamps boneCount to [0, kMaxSkinningBones] and copies the palette
only when count is nonzero and the source palette exists. A mesh snapshot shares its
source's replay copy of the batches (`MeshMetadata`: the batches without legacy
material pointers, made at the first capture after the batches change and shared
until they change again) instead of copying the batches at each capture; the world,
shadow and probe captures of a stage once copied all of its batches each. The
batch states (WorldBatchState, ShadowBatchState) are still captured every time, so
time, material and texture changes show at once. In the crowd benchmark (Ricarten
at noon, 30 actors, three alternating runs) CPU submission fell from 4.15, 4.19 and
4.13 ms to 4.07, 3.98 and 4.02 ms. Texture
capture pins only stages marked present whose cache lease succeeds; missing
leases leave that stage null. This is resource lifetime retention, not a snapshot
of arbitrarily mutable texture pixels.

Snapshots are kept in a reusable deque with a used count. Clear releases
resources and clears used snapshots' vectors, then resets used to zero; the
container can retain reusable capacity. Get asserts index < used. Capture,
replay and release belong on the render thread with a live device.

The light count is clamped to 128 at capture. Only that many native light
records (eight floats plus castsShadow provenance and native padding) are copied,
not the whole capacity, and **must never be read beyond count**. A list with a
revision is copied once a frame (`WorldFrameResources::FrameLights`) and its
snapshots share the copy; a list without one (revision zero) is copied for its
snapshot. The copies remain immutable even if the bridge cache or later
submissions change lights; a producer that changes a list gives it another
revision. At night with 300 actors this took submission from 13.80 to 13.54 ms.

### Captured scene draws versus pending UI

Actor selection is frozen in `actorOutlineOffset`/`actorOutlineColor` with the
world snapshot. Replay first draws the underlay using the same retained geometry,
pose, textures and material ordering, then draws the normal actor. No second CPU
deformation, snapshot or shadow caster is created. The bridge converts the
authored pixel displacement to clip XY per W, including the existing distance
ratio; depth adds 0.5 in [0,1]-convention clip space, equivalent to rhw/2 after
division.

The underlay uses vertex diffuse times the captured RGB tint, base-image alpha
point-sampled at mip zero with wrap, the material's alpha threshold/blend/cull,
and normal fog. Texture RGB, overflow light, environmental lighting, shadow
receiving, texture-scroll offsets and secondary opacity passes do not tint the
underlay. Shared `ConfigureTextureStages` enforces the one-image policy; shared shader-constant fragments apply the offset to static and skinned
vertices. The normal draw restores captured constants and disables the underlay
flag. CPU-projected object rendering retains its own existing producer path.

DrawScreenTriangles and DrawProjectedTriangles ignore null/empty input, counts
not divisible by three, or nonpositive viewport dimensions. They copy vertices
into scene arenas and flush immediately when scene capture is inactive.
Invalid screen texture IDs become null references; projected invalid IDs leave
the corresponding texture stage null.

A UiDrawList keeps every command's triangles in one vertex array (`vertices`;
a command names its `firstVertex` and `vertexCount`), and AddTriangles extends
the previous command when its texture, blend, sampling and addressing match, so
a HUD quad from the legacy bridge allocates nothing (2000 quads submit in
0.95 ms instead of 1.13). SubmitUi appends a list's commands and vertices to
pendingUi (`UiDrawList::Append`) rather than the ordered scene segment.
DrawPendingUi resolves texture IDs, applies blend/sampling/address state and
draws a quad when a command has no vertices or its triangles otherwise; the
renderer batches consecutive draws of one state as before.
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

Rain is in `presentation/environment/RainPresentation.cpp` (drawn by `RenderDevice::DrawRain`); minimap in
`presentation/ui/maps/Minimap.cpp`; shared textured drawing in
`presentation/ui/drawing/TextureDrawing.cpp`; loading indicator in
`presentation/ui/LoadingIndicator.cpp`. These producers still use the
GameRenderDevice facade; their directory placement does not eliminate the
legacy-style state contracts.

## Temporal continuity of shadow projections

The shadow filters are continuous triangular tents (5×5 over 6×6 texel
centers, 3×3 over 4×4) whose texels all compare with one reference per
receiver: its light depth after a normal offset, clamped to [0,1] and lowered
by kShadowReceiverDepthBias (`MakeShadowReceiver`). The tents read the texels
with `textureGather` (`ShadowTent` in `shadow_receiver.glsl`); there is no
point-read fallback. The filter per
`ShadowQuality` is described in
[lighting and shadows](../engine/lighting-and-shadows.md).

## Stage fragment variants

`stage.frag` compiles to one full program and ten specializations, each with
only the paths its batches take, so the common surfaces do not pay the
register allocation of the whole shader (`StageFragment` used 128 registers per
thread on a GTX 1050 Ti, a quarter of the warps the variants keep resident):

| Program | Define | Batches | Registers |
|---|---|---|---|
| `StageClassicFragment` | `PRISTON_STAGE_CLASSIC` | classic surfaces without the outdoor photometric model (indoor, shadow masks) | 72 |
| `StageOutdoorLowFragment` | `PRISTON_STAGE_OUTDOOR`, `PRISTON_SHADOW_FILTER=0` | classic outdoor surfaces, `ShadowQuality` low | 56 |
| `StageOutdoorHighFragment` | `PRISTON_STAGE_OUTDOOR`, `PRISTON_SHADOW_FILTER=1` | the same, high | 56 |
| `StageOutdoorUltraFragment` | `PRISTON_STAGE_OUTDOOR`, `PRISTON_SHADOW_FILTER=2` | the same, ultra | 64 |
| `StageClassicTwoFragment`, `StageOutdoor{Low,High,Ultra}TwoFragment` | the same defines and `PRISTON_STAGE_LIMIT=2` | those batches whose material enables no stage beyond the second (most classic materials) | outdoor 56, 56, 64 |
| `StagePbrCoreFragment` | `PRISTON_STAGE_PBR`, `PRISTON_PBR_CORE` | physically based materials without parallax, clearcoat, sheen and diffuse transmission, whose roughness the screen reflections do not reach (`PbrCoreShadingSuffices`); baked ones whatever their layers | 80 |
| `StagePbrFragment` | `PRISTON_STAGE_PBR` | the other physically based materials | 128 |
| `StageBackdropFragment` | `PRISTON_STAGE_BACKDROP` | the sky dome and scenery seen through the air | not drawn by the crowd benchmark |
| `StageFragment` | none | debug views, physically based backdrop batches | 128 |

`VulkanStageRenderer::SurfaceProgram` chooses per batch from its draw
constants (ray-traced programs first, then debug view, backdrop, physically
based material (core or whole), outdoor model by shadow filter, classic, each classic and
outdoor one in its two-stage form when `textureStages[2..7].z` are off), for
static and skinned vertex programs alike. Stages two to seven, skipped at run
time by a uniform branch, still cost their registers and instructions: the
two-stage programs and sampling each stage with its coordinates' own
derivatives and the temporal jitter's level bias (`texture` with
`outputParameters.y` instead of `textureGrad` with scaled derivatives) took the
High world pass in Ricarten at noon from 4.12 to 3.47 ms (crowd benchmark,
GTX 1050 Ti); the image differs only in texture filtering, by 0.7 levels on
average. The core physically based program samples the same way, without
parallax, the layers and the screen reflections (`PbrCoreShadingSuffices`
admits a lit material only when none of them can show, and a baked one
whenever it has no parallax): Ricarten's GLB remake (`village-2.glb`, no
actors or props, 200% render scale) took the world pass from 18.19 to
15.84 ms, the image differing by 0.25 of 255 on average in texture filtering.
The classic variant keeps the run-time filter
choice, because indoor receivers and the receiver fixture draw through it. The
`DevShaderStatistics` developer key captures the driver's statistics
(`VK_KHR_pipeline_executable_properties`) and logs registers, stack and
instruction counts once per program.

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
The local lights reaching the pixel's cluster (eight selected per batch in
vertex-local quality) are added **after** this modulation, preserving
their colors and preventing a sun shadow from darkening a lamp's contribution.
The fragment stage then performs the material's ordered texture operations,
adds the legacy overflow channel, alpha-tests and applies fog. With no environment
frame the compatibility path applies directional visibility to combined material
RGB. An additive light value is not a physical luminous intensity.

The `PointLighting` graphics setting selects the evaluation, read on every
world submission:

| Value | Evaluation | Tradeoff |
|---|---|---|
| `pixel` (default) | Per fragment for batches with selected lights | Finite-radius lights cover triangle interiors, independent of tessellation |
| `vertex` (Low preset) | Per vertex | Less fragment arithmetic; small lights can disappear between widely spaced vertices |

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
geometric derivatives remain the fallback normal for incidence and the
normal offset. There is no new
normal palette upload, tessellation, forced higher LOD, or model-format change.
The stage and actor programs pass nine interpolated vectors
(`world_interface.glsl`): diffuse, legacy light, specular/clip (tangent and
sign for native materials), four UV pairs (centroid under multisampling, whose
derivatives also give the texture level), receiver position with fog amount,
and the shading normal. Pixel-centre copies of the UVs, kept for exact
derivatives at multisampled edges, were removed with MSAA no longer the
default anti-aliasing. The
environmental branch reuses the diffuse interpolator for vertex-local RGBA.
Cascade light-space positions are not interpolated: the fragment shader
transforms the interpolated world position by each orthographic cascade matrix,
which equals interpolating the transformed position.

Selection runs after camera-volume rejection for each drawable static or
skinned batch. Valid world-space batch bounds take precedence over an actor
anchor; an anchor is only a fallback for unknown bounds. Animated bounds are
computed from per-bone local boxes and the captured pose, not a fixed-radius
character sphere. Each selected light has finite position/color and a positive,
representable squared radius and reciprocal. Ranking is by maximum absolute
RGB contribution at the closest point of the box; ties retain registration
order. In vertex-local quality selection is bounded to the strongest eight and does
not allocate; pixel quality uses the clustered list instead.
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
Depth extents are 1,800, 3,200 and 7,000. Map allocation requests 3,072, 3,072
and 1,536 square (near/middle/far), then 2,048, 2,048 and 1,024 on failure.
Failure of both attempts leaves directional shadows unavailable without
disabling ordinary color rendering. The middle and far maps skip casters whose
bounds project inside the previous cascade's blend-free core less the filter
reach; receivers there never sample the outer map (near/middle selection is by
light-space XY only). See
[cascade caster culling](../engine/lighting-and-shadows.md#directional-shadow-lifecycle-and-filter).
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
groups before per-batch traversal. Group construction belongs
to `ShadowFrameResources`; `ClipVolume` owns the unchanged clip arithmetic.
Unknown or malformed group bounds retain ordinary per-batch behavior. Local
cube faces visit only the actor submissions that intersect the light's cube of
influence, and each directional or local update binds pass-invariant shadow
state once per pass instead of once per submission. See
[the shadow traversal contract](../engine/lighting-and-shadows.md#local-point-shadow-atlas-and-scheduling)
for capture lifetime, partial groups, ordering and counter semantics.

The receiver's smooth-normal incidence (geometric fallback) is multiplied by filtered visibility.
When incidence is zero, near/middle receivers return zero without PCF fetches.
The far cascade still returns its smooth fade toward unshadowed coverage;
outside all cascades the compatibility result is one. With environmental
lighting the fade/outside result retains incidence and fades only visibility.
Derivatives are computed before
divergent cascade/alpha branches. The lit path keeps its filter and
cross-cascade blending; this shortcut
does not lower filter quality or change bias. Multiplicative authored shadow
masks do not receive directional or local visibility again.

Measured cost profile (GTX 1050 Ti, 1920×1009, 8× MSAA, crowd benchmark with
30 actors and 14 props, measured on the former Direct3D 11 backend): the three cascades take about 1.3 ms to render
(0.75, 0.43 and 0.09 ms from near to far) and the directional receiver filter
about 1.2 ms of the day world pass; the night world pass adds about 1.1 ms of
local-shadow sampling and 0.8 ms of local-light evaluation. Frames total about
4.5 ms by day and 7.8 ms at night, before HDR composition, which raised the
composition pass from 0.30 to about 0.98 ms. Alpha-tested casters, mostly actor hair and
cloth in the near cascade, produce 9.7 of 16.9 million pixel-shader invocations
per frame; all such legacy casters in that scene carry fully transparent
texels, so they genuinely require the discard shader. Inner-core caster culling
removed 0.68 ms per frame (1,514 to 972 directional draws by day) without
changing the image. Texture fetch bandwidth is not a limiter:
sampling only the smallest mip changed the world pass by at most 0.2 ms.

Two tempting shortcuts are intentionally absent because they are either not
exact or not profitable. Static-caster caching of the cascades cannot be exact:
the sun direction follows the interpolated game minute and changes every
frame. Per-tile minimum/maximum cascade depth cannot prove a footprint lit:
terrain and walls cast into the maps they receive from, so a tile always holds
depth below the receiver's extrapolated plane on sloped or oblique surfaces.
Only fully occluded interiors qualify; building the tiles reads all three maps
(about 0.4 ms), and the measured world pass became slower.

Local shadows keep four resident emitters (`kPointShadowLightCount`), each
with six 512-square faces drawn from the animated models near the lamp.
Camera-volume influence, not a short player-distance cutoff, controls
candidacy. Each face carries a key of its casters (their pose generations and
bounds); a face is redrawn only when its key changes, and a face that a receiver
of this frame samples is redrawn before the color replay, while other changed
faces wait until sampled. A new map draws every face and fades in once
complete; slot replacement fades over 0.2 seconds and cannot expose the old
owner's depth to the new light. An unchanged scene redraws no face. The perspective PCF corrects the receiver plane at
each texel; a capped slope bias is not a substitute. See the complete
[local atlas contract](../engine/lighting-and-shadows.md#local-point-shadow-atlas-and-scheduling)
for projection, allocation, slot holes, latency and failure semantics.

## Mesh level of detail

Stage geometry, animated stage props and actor models (skinned or rigid)
carry up to three simplified index ranges per batch
(`MeshBatch::lods[kMaxBatchLodLevels]`, `lodCount`), stored after the base
indices of the same vertex buffer. Simplification only removes vertices, so
skin weights, UV sets and tangents of the survivors are unchanged. Collision,
floor height, click rectangles and every other gameplay query use the source
asset or legacy pattern data, never these ranges. Authored High/Default/Low
model groups of legacy characters are still selected first; generated levels
apply to whatever group is drawn.

**Eligibility and input** (`render/scene/MeshLod.cpp`). A batch qualifies when
it is opaque, writes depth, is not a late (`renderLatter`) material and has at
least `kMinLodTriangles` (256) triangles. `StageMesh::BuildFromAsset` has
already split local stage materials into 512-unit cells; actor batches are the
model's material runs. For stages, eligible batches (any size) are grouped by
the 512-unit cell of their bounds center, across materials, and a group
qualifies when it holds at least 256 triangles in total. A group whose batches
share no vertex is simplified as one mesh, and each simplified triangle returns
to the batch that owns its vertices; batch borders are open borders and stay
locked. Groups that share a vertex, and actor batches, simplify per batch. `StageMesh::LodInput` and `ActorFrameMesh::LodInput`
copy positions and eight attributes per vertex (normal XYZ, baked light
RGB / 255, UV0) plus each eligible batch's indices. The actor input is captured
right after `InitializeAsset`, in the rest pose. For actors it also assigns
every vertex a region, its strongest skin influence's joint (or the mesh node
for rigid meshes), and locks all corners of every triangle whose corners lie in
different regions. Joint bands, where weights blend, therefore keep their full
deformation detail, while the interior of each bone region simplifies.

**Generation.** `BuildMeshLods` uses meshoptimizer's
`meshopt_simplifyWithAttributes` with `LockBorder | Sparse | ErrorAbsolute`
and the vertex locks. Attribute weights are 8 world units per unit of normal
change, 16 per unit of baked light and 2 per unit of UV, so baked lamp pools and
shading creases resist simplification while flat, evenly lit surfaces collapse.
Level *n* targets 1/2, 1/4 and 1/8 of the base triangles and is simplified from
level *n-1*. A level is kept only when it removes at least 15% of its
predecessor and its error, accumulated over the chain, stays within
`kMaxLodError` (16 world units). Locked borders are the edges of each batch's
own triangle set, so neighbouring cells and material runs keep identical
boundary edges and cannot crack. Results do not depend on the worker count.
Every level's triangles are then put in the post-transform vertex cache's order
(`meshopt_optimizeVertexCache`), as are the opaque, depth-writing batches of every
model (`OptimizeBatchTriangleOrder`, called by `ActorFrameMesh::InitializeAsset` for
actors and stages); a blended batch keeps its authored triangle order, which its
blending shows. On a scattered 32x32 grid the vertices shaded per triangle fall from
3.0 to 0.64 (16-entry cache).
`SubmitMeshLods` submits a copied input as a background job of the
[job system](job-system.md) (`MeshLodJob`), whose batch groups spread over the
pool with `ParallelFor`; the fixed pool keeps loading many models from
oversubscribing the CPU. An input without eligible batches is not
queued. Cancellation is checked between batches; a job's result, or an empty
result on failure or cancellation, is published through `Ready`/`Take`.

**Publication.** The client bridge submits a stage's job when it uploads the
stage, a model entry's job when `DrawModel` first creates it (one per model and
mesh selection, shared by every instance) and a stage prop's job when its mesh
is initialized. Each draw polls the job; geometry keeps its base ranges until
then. `AppendLodLevels` (behind `StageMesh::ApplyLods` and
`ActorFrameMesh::ApplyLods`) appends the levels level-major in batch order: all
level-1 ranges, then level 2, then level 3, so neighbouring batches at one level
stay contiguous. For a stage, `StageResources::UpdateIndices` makes a new
backend mesh generation that shares the vertex buffer and owns a new index
buffer; textures and the stage
revision are unchanged, so point-shadow caches keyed on the base geometry stay
valid. For an actor, `ApplyLods` starts a new `AssetTopologyRevision`, so the
next `UpdateActorResources` uploads the extended skinned (or CPU-deformed)
geometry once. A prop entry also forces that update. Snapshots already captured
keep their own generation. Replacing or releasing a stage, model entry or prop
cancels its job.

**Selection.** `BatchLodState::Apply` runs on the captured world batches of one
drawn instance: the stage entry, a stage prop entry, or, for `DrawModel`, the
pair of model entry and the instance's `smLib3d::Pose` (entries unused for 120
presented frames are discarded with the model cache sweep). Backdrop portrait
draws never use levels. For each batch, `BatchPixelsPerUnit` evaluates clip W at
the eight corners of the batch bounds (skinned batches use their posed bone
bounds) and takes the smallest; a corner within one unit of the camera plane
makes the scale infinite (base level). Pixels per world unit are
`0.5 * max(|clip x row| * width, |clip y row| * height) / W`. A level is used
while `error * pixelsPerUnit <= kLodPixelError` (1 pixel); a coarser level is
entered only below 0.75 of that budget, so a batch cannot oscillate at the
boundary. The error is measured in the rest pose and, for actors, in model
units before the presentation scale; it is a selection metric, not a bound on
posed deviation.

**Cross-fade.** A change of level starts a `kLodFadeSeconds` (0.3 s) fade in
presentation time; elapsed time per draw is clamped to 0.1 s. During the fade
the batch draws both ranges: the incoming level with `lodParameters.x = t` and
the outgoing level with `-t`, where t is the fade progress. The stage/actor
pixel shaders discard by a 4x4 ordered dither: rank `(bayer + 0.5) / 16` is kept
by `t > 0` when below t and by `-t` otherwise, so every pixel is written by
exactly one level (`LodDitherKeeps` mirrors the shader). Zero draws every
pixel. The dropped fragment is rejected with the alpha test (`gLodRejected`),
after the screen derivatives of its quad, so the fragments it keeps never
differentiate across a discarded neighbour. Settled batches draw one range
undithered. The backend's static and skinned draw loops, including the
secondary opacity pass, submit every selected range.

**Shadows.** Directional cascades (`ShadowCascadeReplay::viewLod`) cast each
stage, prop and actor batch with the range its main view drew, or the finer
range during a fade (`ShadowBatchState::viewFirstIndex`/`viewIndexCount`). A
visible receiver is therefore never shadowed by a caster coarser than its own
surface, which would self-shadow terrain in the far cascade. Point shadows keep
the base ranges. The shadow replay's contiguous-range merge also applies to
these ranges.

Measured on the reference host: the original Ricarten village (44,226
unwelded triangles in 2,039 cells, fewer than 256 triangles each) has no
eligible batch and renders unchanged. A synthetic, indexed 1024×1024-quad
terrain around the same camera (2,097,152 triangles, 992 cells) generates its
levels in about 190 ms on worker threads. Visible main-view terrain triangles
fall from 300,980 to 207,492, and frame primitives including shadow cascades
from 1.87 M to 1.51 M, while pixel-shader invocations stay equal. The LOD and
full-detail images differ in 0.8% of bytes (median 1, maximum 29 of 255).
Thirty instances of the HQ `Mythcreature_round_4` glTF creature (47,129
triangles in eight materials, 145 joints, scaled 20×) generate their shared
levels in about 51 ms. Main-view triangles fall from 1,433,155 to 548,755,
frame primitives from 2.88 M to 1.11 M and vertex-shader invocations from
5.53 M to 2.53 M; 181 of 1,937,280 pixels differ by more than 24 of 255.

## Presentation policy and swap-chain contract

The client supports 1,920×1,080 and larger resolutions. With temporal
antialiasing the world and its screen effects render at `RenderScale` percent of
the output size (87 by default) and the temporal resolve reconstructs the
output; otherwise the selected scene dimensions determine rasterization and
post-effect dimensions. Quarter-resolution glow is only an intermediate.
Presentation follows the `VSync` and `FrameRateLimit` graphics settings
(see [graphics settings](../data/ini-and-config.md#graphics-settings-ptregrgx)).
With VSync on, the swap chain presents in `VK_PRESENT_MODE_FIFO_KHR` (one
image per vertical blank). With VSync off it presents in
`VK_PRESENT_MODE_IMMEDIATE_KHR` (tearing) when the surface supports it,
otherwise `VK_PRESENT_MODE_MAILBOX_KHR`, otherwise FIFO; `FrameRateLimit` then
paces the loop, 0 leaving it unlimited. A changed option marks the swap chain
stale and it is recreated at the next `BeginFrame`, without a device reset.
If VSync is requested but the backend reports swap interval zero, the render
device (`RenderDevice::UpdatePresentationPacing`) sets
`PresentationSettings::pacingRate` to the window's display refresh rate
(`Platform::DisplayRefreshRate`, 60 when unknown). FIFO support is mandatory
in Vulkan and the backend reports interval 1 whenever VSync is on, so this
fallback does not trigger on Vulkan. Whenever the pacing rate
is nonzero, `PacePresentation` sleeps with `SleepUntil` and spins to each
frame's deadline; otherwise it never waits. The F9 overlay's cap shows that rate. None of this
changes the 14 ms simulation step. Benchmarks and tests that construct the
renderer directly pass their own synchronization and MSAA arguments, which
hold until the graphics settings change.

With `AntiAliasing=msaa` the `MSAASamples` graphics setting (`2`, `4`, `8`)
bounds the scene sample count; every other anti-aliasing mode, including every
preset, renders the scene single-sampled ([anti-aliasing](../engine/filter-effects.md#anti-aliasing)). The backend applies it to the offscreen
half-float scene; the swap chain is single-sample. The filter still falls back
to the largest count the device supports below the limit, and
`FilterEffect::SampleCount` reports the effective value. Under video memory pressure the renderer lowers
the count below the limit and restores it when memory is free again; see
[Video memory budget](../engine/filter-effects.md#video-memory-budget).

`VulkanCore` (`Device::CreateSwapchain`) builds the swap chain on the window
surface (Win32 on Windows, SDL elsewhere; see
[vulkan-backend.md](vulkan-backend.md)):

1. The first surface format that is `B8G8R8A8_UNORM` or `R8G8B8A8_UNORM` with
   `SRGB_NONLINEAR` colour space; a surface without one fails creation.
   Encoding to sRGB is done by the composition shader, not the format.
2. The present mode above. Immediate and mailbox support are recorded once
   from the surface's present modes.
3. At least three images (`max(minImageCount, 3)`, clamped to
   `maxImageCount`), single-sample, colour attachment and transfer
   source/destination usage, opaque composite alpha, the surface's current
   transform, the previous swap chain as `oldSwapchain`. MSAA remains in the
   offscreen scene. The third image lets a frame that misses a vertical blank
   queue behind the displayed one, so a GPU slower than the refresh rate does
   not halve the synchronized rate.
4. The extent is the surface's current extent, or the requested window size
   when the surface leaves it to the application; a zero extent (minimized
   window) fails creation and the frame is skipped.
5. Two frames are in flight; `BeginFrame` waits on the reused frame's fence,
   acquires the next image (recreating a stale or `VK_ERROR_OUT_OF_DATE_KHR`
   swap chain first) and `EndFrame` presents it. `VK_SUBOPTIMAL_KHR` or
   out-of-date from `vkQueuePresentKHR` marks the swap chain stale for the next
   frame; other failures are logged.

Fullscreen remains the application's window policy, not exclusive swap-chain
fullscreen. `Resize` recreates the swap chain and back-buffer depth at the new
size and returns false on failure. Automatic device recreation after a device
loss is not implemented.

## Quality boundaries and safe extension points

| Subsystem | Current contract | Constraint for extensions |
|---|---|---|
| Visibility | Camera/light clip volumes; animated per-bone bounds; asynchronous effect visibility queries | Shadow casters are not restricted to the camera's visible actors |
| Skinning | Up to four influences per vertex and 256 palette entries on the GPU; normals/tangents and eight UV sets; CPU deformation preserves influences exceeding the GPU limits | GPU palette size (256 float4x4, 16 KiB) fits the Vulkan minimum `maxUniformBufferRange` (16 KiB); larger rigs require partitioning or another explicit storage contract |
| Materials | Typed Priston, metallic/roughness and unlit models; eight texture bindings, independent normal/roughness/metallic/occlusion/emissive/height semantics with parallax occlusion, alpha modes and ordered opacity/late passes; clearcoat, sheen, diffuse transmission and subsurface layers (glTF extensions) whose maps take the free bindings | Priston-authored signed lighting and blend equations coexist with the PBR BRDF; additional image channels cannot be inferred from old diffuse textures; layer maps share the eight bindings; subsurface scattering is a per-channel wrap, not a screen-space diffusion |
| Sky | Open-field skies draw their dome as a physical atmosphere (Hillaire's lookup tables, sun and moon, a bounded sun disc) with procedural volumetric clouds that follow the weather and shadow the ground, a phased moon and stars, behind their painted hills (seen through the air) and haze; special skies stay painted | One cumulus layer, an eighth of the sky rendered per frame; fixed stars; painted haze keeps its colours |
| Ambient and reflections | Backdrop captured into a 128x128 cube each frame, GGX-prefiltered specular mips, irradiance cube and split-sum BRDF for physically based materials, scaled to the time-of-day ambient level; a box-projected local probe of the world around the player, captured one face per frame, which also gives physically based materials one bounce of indirect diffuse light; screen-space reflections from the previous resolved frame; screen-space indirect light of the occluding surfaces from that frame, evaluated with the ambient occlusion's horizons | One local probe (no probe grid or blending between probes); only physically based materials reflect or take dynamic indirect light (classic and baked materials keep their authored light); screen-space indirect light reaches only the 24-unit occlusion radius |
| Local lights | Classic byte lamps and photometric candela lamps with emitting spheres (representative-point specular on physically based materials); 128 captured candidates, eight per batch for vertex light and a clustered list of the frame's lamps for pixel light, finite-radius evaluation; four resident shadow emitters (the nearest the player) whose faces hold the animated models near them, redrawn per face only when those casters change; the stage's occlusion of its lamps is its authored vertex light | Over-budget emitters remain unshadowed; the stage casts no lamp shadows and animated models receive none |
| Overdraw | Captured draws replay in authored order with LESS_EQUAL depth; no depth prepass (the single-sample camera depth of the ambient occlusion pass is not used to reject color fragments) | Legacy materials blend while writing depth (soft cutout edges, hair, cloth). Depth laid for later geometry would hide what such a draw blends over, so an exact prepass must first stencil-mark every such draw's coverage. Measured at 3840×2018: laying all eligible opaque batches removed only 9% of world pixel-shader invocations; the exact marked variant broke even at night and cost 0.35 ms by day |
| Sun/moon | Three directional maps (1536²/1536²/1024² at ShadowQuality=low, 2048²/2048²/1024² at high, 3072²/3072²/1536² at ultra) updated every frame with inner-core caster culling, smooth-normal incidence, normal-offset tent PCF (3×3; 5×5 near/middle with ShadowQuality=high), percentage-closer soft shadows from the sun's angular size on the near/middle maps, leaf transmission through thin cut-outs, GPU wind and water displacement of classic scripts, time/weather RGB and moving-light continuity | No simulated lunar phase, ray tracing or indirect light transport |
| Textures | Native assets generate complete mip chains from the resolved base image; procedural texture references can supply authored levels; trilinear/anisotropic world sampling; physically based and unlit asset textures are prepared on worker threads and stored as BC7/BC5/BC4 through a disk cache | Priston byte-space color is decoded to linear light only at each draw's output (authored lighting stays display-referred); Priston textures stay uncompressed RGBA8 |
| Level of detail | Asynchronously generated stage, prop and actor levels (joint bands locked) selected per instance by projected error with dithered cross-fades; directional shadows follow the main view's level | Legacy High/Default/Low model groups still switch without a fade; unwelded legacy meshes and batches under 256 triangles have no generated level |
| Ambient occlusion | Half-resolution GTAO and screen-space contact shadows from a camera depth of the shadow casters, bilateral upsample in the stage shader, applied to ambient light only where the surface matches that depth; the sampling pattern rotates in temporally accumulated frames | Translucent, additive and post-world draws are not occluded; no bent normals or occlusion of local lights |
| Volumetric light | Single scattering in a froxel grid (square tiles of at least eight pixels, about 64 rows: 17 pixels at 1080p; 64 exponential slices to 3000 units, 32 at Low quality) in exponential height fog: the sun or moon through this frame's directional cascades with a Henyey-Greenstein phase, authored lamps through their point-shadow maps; jittered per frame, accumulated with neighbourhood-clamped reprojection, integrated front to back; before the temporal resolve the scene is attenuated by the integrated transmittance and the scattered light added (a light haze of about 2 km visibility; lamps glow around their core) | No multiple scattering or local fog volumes; shafts are as fine as the tiles; translucent effects are not fogged by it |
| Depth of field | Thin-lens-shaped circle of confusion around the player (sharp from half its depth to 2400 units or 1.5 times its depth, sky never blurred), half-resolution background and foreground gathers with tile dilation through a six-bladed rounded aperture clipped into a cat's eye toward the corners (bokeh), premultiplied foreground coverage, rotation integrated by the temporal resolve | One focus; small radii (the aperture shows on bright foreground highlights); translucent effects take the depth behind them |
| Temporal | Jittered world draws with a -0.5 texture bias, per-instance motion vectors from the camera depth (previous camera and skinning palettes), variance-clipped TAA with Catmull-Rom history and CAS, velocity motion blur after the resolve | Translucent effects take the motion of the surface behind them; CPU-deformed meshes have camera motion only; no upscaling |
| Composition | Scene-linear RGBA16F scene with MSAA; six-level bloom chain with an energy-conserving lens scatter of all light; Khronos PBR Neutral tone mapping (toe for physically based worlds) or AgX (`ToneMapper=agx`), exact sRGB encoding, a 3D colour grading table of the world view (`image/ColorGrading.png`, otherwise the built-in look; `ColorGrading` setting) and triangular output dither; outdoors Etervale's automatic exposure (centre-weighted reflected metering blended with the light model's incident reading); legacy accumulation blur and quarter-size bright contrast; outdoors Etervale's photometric light model (the sun, moon and sky in lux by air mass and colour keys, an incident-metered exposure with a day key and night dimming, the authored vertex light as the albedo's tint, lamps by level^1.4 with an inverse-square falloff); photometric lamps (candela); directional sky/ground ambient; distance fog toward the backdrop sky behind the surface with sun in-scatter | Interiors keep the display-referred classic light; the sky dome stays display-referred, as Etervale's painted domes |
| Submission | Immutable frame snapshots, reused capacities and per-draw state/constant caches; the shadow, camera-depth and occlusion passes record in parallel with the color replay | Producer functions still mutate gameplay; the color replay itself records on one thread; arbitrary sorting is unsafe |
| Presentation | Vulkan swap chain of at least three images: FIFO with VSync, else immediate or mailbox when supported | Maximum achievable FPS remains scene-, CPU-, GPU- and driver-dependent |

The PBR shaders evaluate direct metallic/roughness lighting and an image-based
ambient from the captured backdrop (see
[image-based ambient](../engine/lighting-and-shadows.md#image-based-ambient-environment-probe));
composition is scene-linear HDR (see
[filter effects](../engine/filter-effects.md#hdr-composition)).
Metallic/roughness and unlit materials with a height map (stage 6,
`MaterialDescriptor::heightScale`) run parallax occlusion before any other
lookup: `PbrParallaxShift` builds U/V gradients from screen derivatives,
marches 8-32 layers with gradient sampling, interpolates the crossing and
fades beyond 1/64 tile per pixel; `materialHeight.z` masks the stages
displaced with it (never the lightmap). Extending that system
and adding temporal techniques builds on the camera depth's motion vectors and
the history-validity rules of
[temporal antialiasing](../engine/filter-effects.md#temporal-antialiasing-and-motion-blur);
a post-effect toggle alone cannot provide those inputs. Replacing Priston
shading requires an explicit mapping for its authored blend, signed-light and
effect inputs. It does not require retaining obsolete graphics interfaces. Keep
UI after composition and invalidate any new history on resize and camera cuts.

## Reproducible renderer checks

Changes to shared rendering contracts require compilation and regression checks
on the Vulkan renderer; the render tests run through the generic API (see the
[test policy](vulkan-backend.md#test-policy)). Linux builds are compile-checked;
GPU regression results come from the Windows Vulkan tree unless a Linux run
on real hardware is reported. `render-api-boundary` rejects obsolete graphics
API contracts in project-owned C/C++ and shader files, including excluded
files, as well as old graphics link dependencies in CMake metadata. Detection patterns, preserved format provenance and third-party
attributions are not runtime dependencies. This lexical guard supplements,
but cannot replace, call-path and import inspection. Shared
CPU and backend GPU checks must remain applicable to the affected contracts.

`cmake/RenderDomainTests.cmake` registers the active tests. CPU tests cover
light ranking/invalid inputs, mip filtering, animated bounds and projection
continuity. Hidden GPU fixtures exercise static/skinned receivers, cutout
derivatives, grazing contacts, far-cascade fade, coarse-triangle local lights,
signed light color/alpha, resource lifetimes and current-frame shadow ordering.

`PristonCrowdRenderingBenchmark` is an opt-in real-asset diagnostic, declared
with `EXCLUDE_FROM_ALL` in `cmake/RenderDomainTests.cmake` when `BUILD_TESTING`
is enabled. It is not a CTest timing gate and does not require proprietary map
assets for ordinary builds. Build it explicitly in an already configured tree:

```text
cmake --build <build-directory> --config Release --target PristonCrowdRenderingBenchmark
PristonCrowdRenderingBenchmark [options] trace.csv actors props night local [client-assets-root]
python tools/analyze_frame_metrics.py trace.csv --warmup-frames 32 --tail-frames 16
```

Run from the repository root, or pass the client asset root explicitly; its
default is `bin/Client`. `actors` is an integer from 0 through 600, while `props`,
`night` and `local` are 0 or 1. A 30-actor night case with animated map objects
and local shadows uses `trace.csv 30 1 1 1`. Up to 30 actors stand in the original
six-wide block 70 units apart; a larger crowd fills a 24-wide square 48 units apart
around the same anchor (the 600-actor case, Etervale's crowd measure, at noon on the
GTX 1050 Ti: 41 ms of CPU submission a frame, CPU-bound). The benchmark has no
per-pass pipeline statistics and no HUD or portrait mode yet: Vulkan statistics
queries cannot nest and the World and Post spans contain other passes recorded in
parallel secondaries (`inheritedQueries`), and the fixture drives the render system
without the `RenderDevice` bridge that draws the HUD. Select the executable under the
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

The scene renders 160 frames by default at 1920 by 1009 with a fixed camera at
`(-35,653,-16683)` looking toward `(-35,203,-17533)` in world units, FOV 0.8,
near plane 16 and the scene far plane. Alternating Ahin/Chimera instances occupy
a six-column grid with spacing 70. Pose sampling advances 14 ms per frame with
37 ms per-instance phase offsets. The environment resolver supplies a fixed
09:15 day sample (`DarkLevel=0`) or midnight sample (`DarkLevel=145`). Night
lights come from the map's dynamic-light records and retain separate world and
object pools. This deterministic presentation input does not advance, replace
or contact the server's authoritative time/weather system.

`--frames <n>` overrides the frame count with an integer from 64
through 100000; other values fail before rendering. The default 160 frames
contain only about 1.5 seconds of rendering after asset loading, so an idle GPU
can still be raising its clocks inside the retained range. Paired comparisons
should use a longer run (for example 900 frames with `--warmup-frames 100`) and
alternate the compared executables. `--rain <percent>` (integer 0..100,
default 0) sets both cloud and rain cover of the resolved environment to that
percentage; the value is recorded in the scene metadata. Directional shadow
strength follows `DirectionalShadowOpacity`, as in the client.

`--scale <percent>` (integer 50..400, default 100) multiplies both
render dimensions of 1920×1009, keeping the camera and aspect ratio; the
resulting size is recorded in the scene metadata. At 1920×1009 the fixture is
CPU-bound on mid-range GPUs, so a pass timestamp also contains submission
bubbles; a scale of 200 makes pixel work dominate and isolates GPU cost.
Shadow-map passes do not scale with it. The benchmark has no
pipeline-statistics option; shader-invocation counts quoted elsewhere in this
document were measured earlier with Direct3D 11 pipeline-statistics queries.

`--terrain <quads>` (integer 0..4096, default 0) adds an indexed
metallic/roughness heightfield of that many quads per side, spanning 16,000
units around the village and 80 units below it with rolling relief and rising
distant slopes. It goes through `StageMesh::BuildFromAsset` and, unless
`--lod 0`, synchronous level generation (its time is printed). Its
LOD state advances 1/60 s per frame. `--lod 0` also disables actor
levels. `--actor <path>` (a model path relative to the asset root, for
example a `.glb`) replaces both Ahin and Chimera; its levels are generated once
and shared by every instance. `--actor-scale <percent>` (integer,
default 100) scales every actor's root transform. The scene sample limit
passed to the renderer follows the graphics settings below (`--set
AntiAliasing=msaa --set MSAASamples=4`); the effective count is recorded as
`effectiveMSAA`. All values are recorded in the scene
metadata. The scene defaults to Ricarten: `--stage <path>` (default
`field/ricarten/village-2.smd`) and `--props <pattern>` (a pattern with exactly
one `%02u`, numbered 1..99, missing files skipped; default
`field/ricarten/v-ani%02u.smd`) are paths relative to the asset root, loaded
read-only, the stage with the Stage import role, so a converted or rebuilt `.glb`
stage can be compared with its original. `--focus` and
`--eye` (`x,y,z` in world units) move the camera target and eye; the
eye defaults to 450 units above and 850 behind the focus. `--look x,y,z`
aims the camera and depth of field elsewhere (a model's head, say) while the
focus keeps placing the actors and the point-shadow focus.
`--minute <0..1439>` (game minute, default 555) sets the
daytime clock of day runs; the log prints the resulting sun direction. With
`--evidence <directory>`, the last frame is saved as a BMP in that
directory, which is how remade assets are reviewed in the engine's renderer.
`--backdrop 2` draws the same sphere as the physical sky (see
[sky and atmosphere](../engine/sky-and-atmosphere.md)) and `--backdrop 1`
draws it as an unlit sky sphere (ground, horizon
haze and zenith blue) around the camera as a backdrop, which activates the
environment probe. Before the measured frames the process requests every actor's textures
and waits for asset textures prepared on worker threads (as a stage preload does),
and keeps their compressed forms in `<asset root>/cache/textures`.

The graphics options start from the game's default High preset (pixel local
lighting and point shadows); `--set Key=Value` (repeatable) applies any
[graphics setting](../data/ini-and-config.md#graphics-settings-ptregrgx) key,
for example `--set AntiAliasing=smaa`. The renderer is created unsynchronized;
`local=0` omits the point-shadow focus. Effective backend/MSAA, scene flags,
entity count, frame timings, draw/triangle counts and local-shadow metrics are
recorded by the existing `FrameMetrics` writer. Compare the same backend,
hardware, sample count, flags and retained frame range across alternating runs;
discard warmup and asynchronous-query tail frames with the analyzer. The
benchmark uses a visible borderless window (a Vulkan swap chain presenting to a
hidden window can wait for each frame's GPU work in `vkQueuePresentKHR`, which
serializes the CPU with the GPU), no sky without `--backdrop 1`, no HUD, gameplay simulation, equipment
assembly or skill traffic. It does not spawn live NPCs, modify accounts or
validate maximum MMO population. Neither the GPU-frame reciprocal nor the
benchmark's frame cadence is a measurement of client FPS.

For separate image validation, pass `--evidence` with a fresh
ignored directory. The final scene color target is resolved/read back and saved
through `RenderEvidence.h` as a lossless BMP; disable this option for timing
runs because readback synchronizes with the GPU. The same run also saves the
composed frame (`CaptureNextComposition`, temporal resolve and
post-processing included) as `crowd-<n>-<day|night>-composed`.
`--evidence-frames <n>` saves `n` composed frames instead, `--evidence-step <k>`
frames apart and ending with the last, each suffixed with its frame index
(`-composed-<frame>`), so a change that develops while actors animate can be
compared frame by frame; actors advance 14 ms of animation per frame. `--set`
also accepts the developer keys (`DevRenderDebugView=lighting` and the other
buffer views). The program
returns 1 on invalid input, window/loading/rendering/capture failure, missing
GPU samples or an incomplete CSV. A completed run is a diagnostic
result, not a threshold assertion or an image-equivalence assertion.

`PristonEffectsRenderingBenchmark` (also `EXCLUDE_FROM_ALL`) measures the
procedural effect path through the production bridge rather than a private
renderer: `renderDevice.Create`/`SetDisplayMode` on a hidden window,
`InitMaterial` (5000-slot global material group) and six effect textures from
`Effect\AssaEffect`. Each frame clears, completes the world and draws N
camera-facing billboards with the per-instance cycle of `cASSAFACE` and
`HoPrimitiveBillboard`: typed state setters, `projectedGeometry.Init`,
`SetMaterialGroup`, `SetCameraPosi`, `AddFace2D`, `ClipRendFace`,
`GeomVertex2D` and `RenderD3D`, alternating additive and alpha blending.

```text
PristonEffectsRenderingBenchmark [--metrics trace.csv] [--frames n] [--evidence directory] effects[0..5000] [client-assets-root]
```

It prints the median and 95th percentile of the CPU time spent in that
effect loop (frames after the first 60) and the final `cpuSubmitMs`.
On the GTX 1050 Ti reference host the loop records 1,000 billboards in about
0.72 ms and 5,000 in about 2.6 ms (median of five runs); resolving each
texture slot once rather than per draw removed 17% and 28% respectively.
Of the remaining per-billboard time, projection and clipping take about
0.17 µs, face construction 0.08 µs and typed state setters 0.02 µs; the rest is
material configuration, vertex building and command capture. `cpuSubmitMs`
includes replay (not the frame-latency wait) and varies strongly with other GPU load.
`--frames` sets the frame count (at least 64, default 300). `--metrics` writes
the frame-metrics CSV; the bridge's recorder opens it when `SetDisplayMode`
initializes the renderer. With `--evidence`, the last frame is read
through `ReadSceneColor` and saved as `effects-<N>.bmp`; positions depend only
on the frame index, so equal frame counts produce comparable images.

Pass `--evidence <directory>` with a fresh ignored output directory when
running either receiver fixture to retain lossless BMP readbacks for selection
underlays, static/skinned equipment composites, smooth environment lighting,
night local-light modes, clear/rain moonlight occlusion and independent overlapping-lamp
occlusion. The shared test helper (`tests/RenderEvidence.h`) receives
top-down rows and reuses CaptureImage.
It rejects an existing evidence filename. Normal CTest runs do not request
files. These controlled shader fixtures are not screenshots of gameplay and
do not establish scene coverage or an MMO performance target.
