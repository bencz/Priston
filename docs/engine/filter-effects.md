# Filter / Full-Screen Post-Processing Effects

## Current shader-based composition

The active implementation is `src/render/backends/vulkan/VulkanFilterEffect`
(`ModernFilterEffect` in `BackendTypes.h`), running the
`fullscreen.vert` / `filter.frag` source under `src/render/shaders` (compiled at
build time to SPIR-V; see [shader sources](../architecture/render-pipeline.md#shader-sources-and-build-time-compilation)).
Each of its fourteen pass modes is a program of its own (`FilterFragment0` to `FilterFragment13`, the source compiled
with `PRISTON_FILTER_MODE`), and so are the five motion-blur passes (`MotionBlurFragment0..4`, `PRISTON_BLUR_PASS`) and
the six depth-of-field passes (`DepthOfFieldFragment0..5`, `PRISTON_DOF_PASS`): the compiler keeps only the pass's path
instead of branching on a uniform. Measured in the crowd benchmark (Ricarten at noon, 30 actors, panning, depth of
field and camera motion blur on, 200% scale): composition 2.40 to 2.25 ms, depth of field 3.39 to 3.16, motion blur
7.12 to 6.79, the post chain 19.2 to 18.5; the image is bit-identical. The
composition constants are `FilterShaderConstants` in
`src/render/shared/PassConstants.h` (controls, sourceTexel, toneParameters,
bloomParameters, adaptParameters and gradeParameters float4s, then an int
reserved; 112 bytes),
uploaded unchanged to uniform block 0 through the frame's upload ring. They do not use DirectDraw or DX7/8/9
render targets, FVF quads, attached legacy Z surfaces or texture interfaces.
The game-level `src/compat/render/GameFilterEffect` functions configure these
passes; game callers do not select, emulate or name GPU render targets.

### Game-facing state and frame boundary

The effect mask uses bit 0 for motion blur and bit 1 for bright-contrast.
`SetFilterEffect(type, alpha)` clamps alpha to 255, changes the requested mask
bit and its stored alpha, and publishes both effects to RenderDevice. NULL
clears the mask; DEL operations clear only the requested bit. Unknown enum
values leave the settings unchanged. The two effects may be enabled together.

`PostEffectsEnabled()` returns the configuration flag `g_PostEffectsEnabled`,
loaded by fileread's existing MotionBlur setting. It is not an allocation or
capability query. Gameplay camera/skill timers and login brightness transitions
consult this flag before calling SetFilterEffect. Each setting change is
published immediately through RenderDevice::ConfigurePostEffects; there is no
additional target-state or texture-state protocol for callers to maintain.
The backend owns allocation, history validity and shutdown. Composition executes
once at EndFrame/Flip, after scene
replay and before pending UI. Screen fade quads retain their independent
gameplay/UI ordering and are not temporal-history control commands.

### Render targets, formats and resolution

| Resource | Dimensions | Contract |
|---|---|---|
| Scene | W by H, MSAA | RGBA16F color with D24S8 depth (D32S8 where D24S8 is not a depth attachment format); complete scene before UI; colors may exceed one |
| Resolved scene | W by H | RGBA16F single sample, allocated only when the scene is multisampled (at 1x the scene is sampled directly) |
| Two temporal history textures | W by H | RGBA16F single-sample ping-pong; never sample the target currently being written |
| Glow intermediate | max(1,floor(W/4)) by max(1,floor(H/4)) | RGBA16F, single sample, linear sampling and clamped edges |
| Bloom chain | Level i is max(1,W>>(i+1)) by max(1,H>>(i+1)); up to six levels while the smaller side is at least 8 | RGBA16F, single sample, linear sampling and clamped edges |
| Presentation target | W by H | RGBA8; receives the tone-mapped composition, then UI |

History and glow are independently demand-allocated on the first Apply that
enables their effect. A disabled session allocates neither; glow-only needs no
temporal history. The bloom chain is allocated on the first Apply whose HDR
preset has a positive bloom intensity (both current presets). After successful
allocation, temporary effect disable retains storage, avoiding churn during
short gameplay toggles. Resize/reinitialization releases size-dependent storage
and resets allocation attempts/history. An optional allocation failure releases
its partial resources, logs once and skips only that effect (composition without
bloom, for the chain) until resize/reinitialization; the unfiltered scene and any
other available effect remain usable. Requested settings are not overwritten.
The scene, depth and resolve resources remain mandatory for presentation.

OptionalTargetTexels reports allocated single-sample history/glow texels,
excluding scene, depth, MSAA, bloom, swap chain and driver overhead. Thus glow
contributes max(1,floor(W/4))*max(1,floor(H/4)); history contributes 2*W*H.
BloomTargetTexels separately reports the sum of the bloom level areas (about
W*H/3). These are resource dimension counts, not measured device memory or a
frame-time improvement.

There is no 1024x1024 viewport ceiling in this implementation. The backend owns
scene MSAA in its offscreen target and selects the largest of 8, 4, 2 and 1
samples that does not exceed the presentation limit (`MSAASamples` with
`AntiAliasing=msaa`, otherwise one) or the
current video-memory cap and that the device supports for both the RGBA16F
colour and the depth format (`Device::MaxSamples`); the swap chain, temporal
history, glow, bloom and UI remain single-sample. Composition always runs, even
with every legacy effect disabled, because the half-float scene must be
tone-mapped into the 8-bit presentation target.

The scene resolves (`Context::ResolveImage`) into the single-sample resolve
image when multisampled; at 1x it is sampled directly. Missing required
resources or invalid Apply inputs cause an early return, not an implicit
CPU/legacy renderer fallback. Target creation logs failures and releases its
partial allocation. Resize recreates size-dependent targets and invalidates
temporal history; resource ownership remains backend-local.

### Video memory budget

Scene samples dominate size-dependent memory: at 1920x1080 each sample of
RGBA16F color and D24S8 depth costs about 24 MiB
(`FilterEffect::kSceneBytesPerSample` = 12 bytes per pixel), so 8x holds about
190 MiB. When another process fills video memory, the operating system pages
these targets and every frame stalls. `ModernRenderSystem::UpdateSceneSampleCap`
therefore asks the backend for `QueryVideoMemory()` at most every 500 ms, before
`BeginScene`, and passes the result to `SceneSampleGovernor`
(`src/render/shared/VideoMemoryBudget.h`):

`VulkanRenderBackend::QueryVideoMemory` reads `Device::VideoMemoryBudget`:
VMA's `vmaGetHeapBudgets` (backed by `VK_EXT_memory_budget` when the device
exposes it, which the device enables as optional) summed over every
`DEVICE_LOCAL` heap. Headroom is `budget - usage` and is negative when the
process exceeds its budget. With no allocator the status is invalid and the cap
stays at the presentation limit. The governor reacts to budget headroom only (there
is no eviction counter).

- The first valid observation selects the largest count up to the limit whose
  scene bytes plus a 64 MiB reserve fit in the headroom.
- Negative headroom halves the cap, at most once per second.
- The cap doubles again, up to the limit, after the headroom has covered the
  extra bytes of the next count plus the larger of 64 MiB and half of those
  bytes for 10 s, and 10 s after the previous change.
- A lower limit applies at once; the cap never exceeds the presentation limit.

`FilterEffect::SetSampleCap` stores the cap and the next `BeginScene`
reallocates the scene at the new count; `SampleLimit` returns the configured
limit. A change is logged at debug level with usage, budget and headroom, and F9
shows `MSAA xN of xL` plus the reported video memory. The `video-memory-budget`
test (`tests/VideoMemoryBudgetTests.cpp`) covers the governor's decisions; the
post-process resource checks (`tests/PostProcessResourceChecks.h`, run on
Vulkan by `vulkan-shadow-receivers`)
verify that a cap of 1 reallocates the scene single-sampled and that lifting it
restores the previous count.

### Shader equations and history validity

Normalized motion/sharpness strengths are clamped to [0,1] by
`FilterEffectSettings::ApplyFilterSettings`. Disabling motion blur, transitioning
from disabled to enabled, resizing or releasing targets invalidates history.
Republishing an unchanged enabled setting does **not** reset history each frame.
The first enabled frame copies the current scene. Later frames composite the
current scene over the previous accumulated result, then swap read/write indices.

The common operation is applied to RGBA, including alpha:

```text
modulated = (source.rgb, source.a * strength)
result = modulated * modulated.a + destination * (1 - modulated.a)
```

Consequently, the familiar `new*strength + old*(1-strength)` RGB expression
holds only when source alpha is one. This is not velocity-based motion blur,
reprojection, temporal antialiasing or exposure-aware HDR accumulation.

With bright-contrast enabled, the current basis (motion history if enabled,
otherwise raw scene) is first downsampled to the quarter-size texture. The final
shader reads that intermediate at UV offsets +X, +Y, -X, -Y, where X=1/W and
Y=1/H of the **full** scene, not the quarter texture. Each tap uses clamped
linear sampling. The first tap establishes RGB directly with alpha scaled by
63/255; three subsequent taps use the composite equation above at strength
63/255. The sharp basis then composites over this blurred result at the
bright-contrast strength. This sequential weighting is not an equal-weight box
filter and does not implement a brightness threshold or a contrast curve; HDR
bloom is the separate chain described below. At non-opaque alpha the weight
changes per sample.

Full-screen passes are shader-generated triangles (`gl_VertexIndex`, no vertex
buffer). Binding an image as a target unbinds it as a texture, and every draw
transitions its sampled and target subresources from their tracked layouts
(see [vulkan-backend.md](../architecture/vulkan-backend.md)). Post passes disable depth testing/writes and
hardware blending because composition is calculated in the fragment shader; the
only exception is the additive bloom upsample. Subsequent passes bind their own
required state. Scene shadow maps are separate resources and are neither
temporal filter history nor post-process depth attachments.

### Anti-aliasing

The `AntiAliasing` [graphics setting](../data/ini-and-config.md#graphics-settings-ptregrgx)
selects one technique for the world view: `off`, `fxaa`, `smaa`, `msaa` (the
scene target's samples, `MSAASamples`) or `taa` (the temporal resolve below,
which also reconstructs a `RenderScale` below 100). The Low preset uses FXAA;
Medium, High and Ultra use TAA, Medium and High at a reduced render scale.
MSAA and TAA are never combined: the temporal resolve already integrates the
sub-pixel coverage that MSAA would pay for in every world draw.

FXAA and SMAA (`antialiasing.frag`, `VulkanFilterEffect::DrawAntiAliasing`,
GPU span `antiAliasing`) filter the composed, display-encoded world. With
either, the composition writes the tone-mapped, graded and dithered world into
an output-sized RGBA8 image instead of the target, without the overlays, and
its display luma (Rec. 601 weights) in alpha; the final pass reads that image,
filters it, and writes the overlays (the HUD flushed for a portrait, the
portrait) unfiltered over it, as the composition otherwise does. Edges are
found by that luma, so the filters act on what is seen. Each pass is its own
program (`FxaaFragment`, `SmaaEdgesFragment`, `SmaaWeightsFragment`,
`SmaaBlendFragment`, 16 to 29 registers on a GTX 1050 Ti); one program for all
four kept the weights pass's registers in every pass. The 3×3 neighbourhood is
read with two `textureGather` calls of the luma at the pixel's upper-left and
lower-right corners (a corner, not a centre, keeps the 2×2 footprint exact).

- FXAA: after Lottes, FXAA 3.11 with its default thresholds: a local contrast
  test (at least 0.0833, or 16.6% of the brightest neighbour), the edge's
  orientation from the 3×3 luma, a six-step search along it (1, 1, 1.5, 2, 4
  and 8 texels) and the sub-pixel blend (strength 0.75). One pass. The
  thresholds of FXAA's visible limit (0.0312 and 12.5%) sent most of Ricarten's
  textured ground through the edge search, blurring it, for 0.05 ms more.
- SMAA 1x, preset High (`SMAA.hlsl` of Jimenez et al.): luma edge detection
  (threshold 0.1, local contrast adaptation 2) into an RG8 image cleared each
  frame, blending weights from up to 16 search steps, 8 diagonal steps and
  corner rounding of 25% with the precomputed area (160×560 RG8) and search
  (64×16 R8, read with `texelFetch`) tables, then neighbourhood blending into
  the target. The tables are the reference's bytes (`src/render/shaders/smaa`,
  embedded by the shader compiler's `data` entries; licence in
  `smaa/CREDITS.md`).

Cost at 1920x1009 on a GTX 1050 Ti (crowd benchmark, Ricarten noon, Low
preset): FXAA 0.57 ms and SMAA 1.27 ms, of which 0.16 ms is the extra
full-screen read and write a pass-through costs; MSAA 4x costs about 1.2 ms
of world pass at Ultra and TAA 0.82 ms.

Pixels without an edge keep the composition's bytes exactly
(`CheckPostAntiAliasing` in `vulkan-shadow-receivers`: a staircase edge gains
intermediate values in at least 90% of its columns under either filter, every
pixel more than three rows away and every overlay pixel is byte-identical to
the unfiltered composition).

### Temporal antialiasing and motion blur

Sources: `passes/TemporalPass.cpp`, `passes/CameraDepthPass.cpp`,
`render/shared/TemporalAntialiasing.{h,cpp}`, `ModernCameraDepth`,
`ModernTemporalAntialiasing` and `ModernMotionBlur` (the `Vulkan*` classes), shaders
`temporal.frag`, `motion_blur.frag` and the motion variants of the shadow
casters (`MotionVertex`, `MotionSkinnedVertex`, `MotionFragment`: `shadow.vert`,
`shadow_skinned.vert` and `shadow.frag` with `PRISTON_MOTION`).

Activation. The programs exist while `AntiAliasing=taa` and `CameraMotionBlur`
[graphics settings](../data/ini-and-config.md#graphics-settings-ptregrgx) are on; a change applies on the next frame. Only the game's world view asks
for them: `GameRenderDevice`'s stage draw calls `RequestWorldViewEffects` each
frame (which also enables the local reflection probe), so fixtures, the login scene without a stage and interface-only frames
never jitter. The frame decides once, at its first replay or camera depth
(`ResolveTemporalFrame`): temporal antialiasing needs the request, a
screen-space frame and the frame camera; motion vectors are produced when
either effect will run.

Jitter. World draws through the frame camera (`TagFrameView`) get a Halton
(2, 3) sub-pixel offset of eight phases, added in clip space after projection
(`outputParameters.zw`), and a texture level-of-detail bias of -0.5
(`outputParameters.y`, gradient scale 2^-0.5 in every stage and native material
lookup): accumulation filters the extra texture detail that would otherwise
alias. Backdrops, projected effects and screen primitives are not jittered.

Motion vectors. The camera depth draws the casters with the motion programs:
each vertex is projected unjittered by the frame camera and by the previous
frame's camera (`previousViewProjection`); a skinned caster also takes its
previous palette (block `PreviousBonePalette`, binding 3) and origin
(`previousActorOrigin`). The fragment writes the screen motion in target UV,
current minus previous, to an RG16F target. Previous palettes are kept per
instance: the bridge passes the actor's `smLib3d::Pose` (or the stage object)
as the key, combined with the resource. A key drawn twice in one frame is
ambiguous and takes camera motion only, as do a new key, a different bone
count and a root that moved more than 64 units (a teleport).
`InstancePoseHistory` keeps each key's poses of this and the previous
generation (a temporal resolve) in two slots by its parity, so an instance's
entry and its palettes keep their storage while it is drawn; a key drawn in
neither of the last two generations goes. The frame's palettes
(`UploadFramePalettes`) sit in a sorted vector kept between frames, the light
clusters' key in a buffer each thread keeps, and a context's image barriers in
a vector it keeps: the crowd benchmark's frame went from 268 heap allocations
(30 actors) and 1703 (300 actors at night) to 64 and 74, and submission at
night from 3.96 to 3.82 ms and from 13.34 to 13.09 ms. A pose that lives
for one draw (a flying arrow, the castle crown, effect meshes, an attachment
before its persistent pose exists) is drawn with `persistentPose = false`: it
has no key, no LOD fade state and takes camera motion. CPU-deformed and dynamic meshes (pattern shadows, footprints, effect
quads) are already in world space and take camera motion. Pixels without a
camera-depth surface reproject the far plane through the camera matrices.

Resolve (`temporal.frag`, after the MSAA resolve, the volumetric sunlight and
depth of field, at the output's size, two RGBA16F histories). Moments of the 3x3 neighbourhood in YCoCg of max-channel-compressed
color give a variance box (mean ± one deviation); the motion is taken from the
nearest camera-depth surface of the centre and its four neighbours, so edges
move with their foreground; the history is fetched with the five-tap
Catmull-Rom filter and clipped toward the mean; current and history are blended
with Karis's luminance weights, the current frame contributing 8% up to half a
pixel of motion a frame and rising to 35% at three (`kTemporalStillMotionPixels`,
`kTemporalFastMotionPixels`; Etervale `bf876b2`): a camera following a walking
character moves two or three pixels a frame, which with the earlier 20% at 16
pixels kept about 90% of a history resampled frame after frame and blurred the
scene; leaves in the wind and rippling water move a fraction of a pixel and keep
the weight at rest, where a heavier current frame shows the jitter as a pulse. The history is invalid on the first frame,
after a frame without the resolve, after a resize and when the camera moved
more than 400 units (a cut or teleport). The composition then applies AMD's
contrast-adaptive sharpening at strength 0.5, on the output only: sharpening
the history would accumulate.

Render scale (temporal upscaling). With `RenderScale` below 100 the scene
target, its depth, the camera depth and motion, ambient occlusion, volumetric
light and depth of field have that percent of the output's size, rounded
(`sceneWidth_`, `sceneHeight_`), and the resolve reconstructs the output size
(`outputWidth_`, `outputHeight_`). It applies to frames that follow a frame
with the temporal resolve, so interface-only screens (login, loading) keep the
full size; a frame that loses the resolve shows its smaller scene stretched by
the composition. The jitter stays one pixel of the scene. The shader maps each
output pixel to the scene texel whose jittered sample lies nearest its centre
(`TemporalShaderConstants::jitter`: the frame's shift in scene pixels) and
takes that texel's neighbourhood for the variance box and the motion; the
current frame's weight falls with the distance of that sample,
`exp(-2 d^2)` in scene pixels, so the history fills the output pixels the
frame did not sample. Without history the scene is interpolated at the
pixel's unjittered position. World textures take an extra level-of-detail bias
of `log2(scene / output)` so they keep the output's detail. Screen-pixel
geometry replayed into the scene before the world layer closes (projected
effects, interface flushed before any world, depth visibility probes, scissor
rectangles) is scaled to the scene's pixels (`SceneScale`). Overlays keep the
output's pixels: when the world layer closes, the filter enlarges the scene
(bilinear) into an output-sized overlay target with its own cleared depth
(`OverlayTargetActive`), keeps a copy of that start, and every later draw
(the HUD flushed for a portrait, the portrait, labels) goes there unscaled;
pass 12 then separates the overlays at the output's size. Depth visibility
probes issued there expect one sample per pixel. `ClearScene` keeps the frame's
scene size. Without the overlay target the HUD flushed for a portrait was
drawn in output pixels into the smaller scene, so the minimap and the portrait
fell outside it and labels moved. Motion blur follows the resolve at the output size, reading
the motion and depth texels under each output pixel. The legacy motion
accumulation keeps the output's size. Crowd benchmark at night in Ricarten,
GTX 1050 Ti, 1920x1009: at 77% the world costs 8.7 instead of 12.8 ms on
Vulkan (7.7 instead of 11.3 ms on the former Direct3D 11 backend) and the frame 16.4 instead of
21.9 ms; at 67% the world costs 7.0 ms. The Medium preset uses 77%.

Motion blur (`motion_blur.frag`, after the resolve and before the skill echo,
bloom and tone map). Blur vectors are the frame's motion in pixels times a
90-degree shutter (0.25), shortened by a one-pixel dead zone (slow motion stays
sharp and the blur grows from zero) and limited to 1% of the target height (a
180-degree shutter and 2.5% were too strong for the game's turning camera and
running characters). Surfaces that move on their own (characters, monsters,
animated props) blur by 35% of their screen motion: the motion a pixel would
have if it stood still in the world is the camera's reprojection of its depth,
and where the recorded motion departs from it by more than half a pixel the
blur fades toward that share, so the static world keeps the camera's blur, a
character the camera follows stays sharp and animation smears less. A first
full-resolution pass stores each pixel's blur vector and view depth (RGBA16F,
the sky's depth capped at 65000 for half floats), so the tiles and every
reconstruction sample read one texel instead of the depth, the motion and a
reprojection: with a moving camera at 3840x2018 on the GTX 1050 Ti this cut the
blur from 8.0 to 4.6 ms. Tiles of that size store their longest vector, found
in two separable passes (the longest of
each tile-wide row segment, then the longest of each tile's rows), so a fragment
loops over one tile edge instead of the whole tile: with a single pass a
fragment per tile looped over 400 pixels at 1080p and the blur cost 2.0 ms on
the GTX 1050 Ti with a still camera, now 0.5 ms. A 3x3 neighbourhood maximum steers the
reconstruction (McGuire et al. 2012): 16 samples along the dominant vector with
interleaved gradient noise, the tile lookup jittered by up to a quarter tile
(Guertin et al. 2014), colour read bilinearly at each sample's position, and
soft depth comparisons in view depth (derived from the camera matrix's depth
row) so that a moving surface smears over what lies behind it and never over
what covers it. A tile neighbourhood whose longest vector is under half a pixel
keeps the pixel unchanged. No blur follows a camera cut.

Cost on a GTX 1050 Ti at 1920x1009 (crowd benchmark, 8x MSAA): the motion
target adds 0.07 ms to the camera depth and the resolve with sharpening about
0.93 ms; motion blur costs only its tile passes on a still frame.

World layer and overlays. Some interface reaches the scene target before
post-processing: when a target portrait is shown, `DrawEachPlayer` (and the
NPC dialog portrait, `DrawTalkZoom`) calls `FlushUi`, which draws the HUD
gathered so far (the minimap, the bottom bar, labels, the portrait frame) into
the scene, then clears depth and draws the portrait model through its own
camera. Those pixels have no camera-depth surface, so the temporal resolve and
motion blur used to reproject them with the camera's motion, and the minimap
and portrait shook while the camera turned. The first such overlay after the
world closes the world layer (`CaptureWorldLayer`): `FlushUi` with pending
interface, a depth clear, or a world draw whose camera is not the frame camera,
once `CompleteWorld` has replayed the world. The filter copies the scene drawn
so far (the world with its post-world 3D effects; resolved from MSAA, or copied
at one sample) into a layer target. Volumetric light, depth of field, the
temporal resolve and motion blur then run on that layer. Filter pass 12
(`SeparateOverlays`) writes the final scene wherever it differs from the layer,
with alpha one, and zero elsewhere. Both are resolved from the same samples, so
untouched pixels compare exactly equal at half-float precision; an overlay pixel
whose colour exactly equals the world beneath it is taken as world, which the
portrait's opaque frame makes practically impossible. The composition (pass 6)
then composes the world layer alone, so bloom, lens scatter, automatic exposure,
sharpening and bright-contrast read no interface, and shows each overlay pixel
as drawn (`LinearToSrgb` of its colour, `gradeParameters.w` flags the bound
overlay texture): no exposure, tone mapping, scatter, grading or dither, like
the HUD drawn after the composition. `FlushUi` draws the interface with linear
output (`DrawPendingUi(..., SceneLinear())`) since the scene is linear. Before,
it was written display-encoded into the linear scene and then composed with the
world, so its colours were sRGB-encoded twice and the minimap turned pale
whenever a target portrait was shown.
The temporal history and screen reflections hold the world alone. Frames
without such overlays take no copy.

`ModernRenderSystem::CaptureNextComposition` asks the next EndFrame to read
the composed image after post-processing and before the pending interface;
`CapturedComposition` returns it as top-down RGBA rows (the crowd benchmark's
`-composed` evidence). `--pan <units>` slides the benchmark camera
each frame. Tests: `temporal-antialiasing` (jitter phases, reprojection) and
`temporal-antialiasing-render` (on Vulkan: a pan over stripes leaves no
ghost once still, a fast pan blurs its edges while the same view at rest does
not, and a striped portrait drawn after the world through its own camera plus a
textured HUD box flushed into the scene keep every interior pixel exactly as at
rest while the world pans fast; the flushed HUD box matches the same box drawn
after the composition, with bloom, lens scatter and a non-unit exposure on).

### Depth of field

Sources: `TemporalPass.cpp` (`SetViewFocus`, `DepthOfFieldFrame`,
`ResolveTemporalEffects`), `render/shared/DepthOfField.{h,cpp}`,
`ModernDepthOfField` (`VulkanDepthOfField`), shader `depth_of_field.frag`.

Activation. The program exists while the `DepthOfField` graphics setting is on.
`WorldPresentation` passes the player's position to
`RenderDevice::SetViewFocus` each world frame, before the frame begins; EndFrame
consumes it, so fixtures, portraits, the login scene and interface-only frames
(which set no focus) have no depth of field. A frame focuses when it has the
focus, its world view called `RequestWorldViewEffects` and the camera depth was
rendered; the camera depth pass also runs for this reason alone.
`BuildDepthOfFieldConstants` takes the focus depth as the player's clip w through
the frame camera and fails for a focus behind the camera or a camera without
perspective.

Circle of confusion (signed radius in pixels, `DepthOfFieldRadius` on the CPU,
`CircleOfConfusion` in the shader). Surfaces from half the player's depth to
`farStart = max(1.5 * focus, 2400)` units are sharp. The game's camera is low
and close to the player, so a range relative to the player alone would blur the
whole playfield (the first tuning, at 1.5 times the player's depth, blurred
everything above the middle of the screen in game); the 2400-unit floor keeps
every place the player can act on sharp and softens only distant scenery,
already inside the classic fog. Behind that range the radius grows as
`farRadius * (1 - farStart / depth)`, approaching 0.5% of the target height
toward the far plane; in front of it the foreground radius grows as
`nearRadius * (0.5 * focus / depth - 1)` up to 1.6% of the height at a quarter
of the player's depth. Both curves follow the thin-lens law (radius
proportional to the difference of inverse depths), offset to keep the playfield
sharp: roofs, trees and props between the camera and the player soften. The sky
has no camera-depth surface and is never blurred.

Passes (the input is the resolved scene with the volumetric light; the output
replaces it before the temporal resolve):

| Pass | Resolution | Work |
|---|---|---|
| 0 | Half | Copies each 2x2 block with its most foreground radius (the minimum signed radius) in alpha; colour weights favour the pixels of that radius, so the foreground spreads and the background never takes a sharp pixel's colour |
| 1 | Tiles of `ceil(0.8% of height)` half texels (the longest foreground radius) | Largest foreground and background radius of each tile (RG16F) |
| 2 | Tiles | 3x3 neighbourhood maximum: a neighbouring tile's foreground may spread into this one |
| 3 | Half | Background: a Vogel spiral over the texel's own radius; a sample contributes where its own blur and the texel's both reach it, so sharper and foreground surfaces never bleed into the blurred background |
| 4 | Half | Foreground: a spiral over the tile's dilated foreground radius; every foreground sample whose blur reaches the texel spreads its colour, weighted by the inverse of its blur's area, and the summed weight times the disc's area gives coverage (one inside a uniformly blurred surface, a half at its silhouette); stored premultiplied |
| 5 | Full, into the color itself | Pixels whose own radius exceeds one pixel blend toward the bilinear background layer by `radius - 1`; the foreground then covers by its coverage. The pass writes the background and foreground's light and the share of the color they leave, and blending (`ONE`, `SRC_ALPHA`, the color's alpha kept) makes `color * share + light` in place: no full-resolution target of its own, and at 200% render scale (Ricarten, GTX 1050 Ti) the effect went from 3.33 to 2.85 ms |

Gathers take `2 * radius^2` samples (half-resolution texels), from 8 to 32.
The spiral rotates by one of eight angles per jitter phase in a temporally
accumulated frame, which is why depth of field precedes the temporal resolve:
the history integrates eight rotations into one dense spiral.

Bokeh. The gathers sample the lens's aperture rather than a disc, so
out-of-focus highlights take its shape (`DepthOfFieldAperture`, `CatsEye`):

- Six straight blades (`kDepthOfFieldBlades`, a vertex toward
  `kDepthOfFieldBladeRotation`), rounded a quarter of the way toward the disc
  (`kDepthOfFieldRoundness` 0.25): the aperture reaches the blur's circle at
  its vertices and 0.9 of it across the blades. The Vogel spiral's samples are
  stretched to the aperture's extent along their angle, and a sample reaches a
  texel when the texel lies inside its aperture (the distance divided by the
  extent along that direction, `sqrt((i + 0.5) / n)` of the radius for sample
  i of n), in both gathers.
- Mechanical vignetting: toward the image's corners the lens barrel clips the
  aperture with a second circle displaced inward by `kDepthOfFieldCatsEye`
  (0.35) of the radius per unit of normalized distance from the centre, a cat's
  eye narrower along the direction from the centre.

The aperture stays within the blur's circle, so the tile maxima still bound it.

The samples depend only on their count and index and the frame's rotation, so
`BuildDepthOfFieldSpiral` computes them once for a unit aperture: a 500×8
RGBA32F texture (binding 6), one row per rotation, each count's samples from
entry `(n (n - 1) - 56) / 2`, holding the offset and the distance in units of
the aperture's extent. A sample is then one `texelFetch` scaled by the radius
instead of the arctangent, two cosines and a sine it cost per sample and gather
(about 0.35 ms of the 1.55 ms pass at Ultra in Ricarten, the result within one
8-bit level of the per-sample evaluation). A texture, not a uniform array: the
count varies between neighbouring pixels, and divergent indices serialize in
the constant cache.

Cost on a GTX 1050 Ti at 1920x1009 (crowd benchmark, Ricarten noon with 30
actors, Ultra): 1.2 ms (GPU span `depthOfField`). The crowd benchmark focuses on
its camera target.

Limits: one focus (the player); no foreground occlusion of the background
layer's blur; a foreground surface smaller than its blur keeps a sharp core
where its coverage stays below one; the radii are small (at most 1.6% of the
height in front, 0.5% behind), so the aperture shows mostly on bright
foreground highlights; translucent effects drawn in front of the camera depth
take the depth behind them.

Tests: `depth-of-field` checks the radius curve, the tile size, the constants
and the aperture (full extent at every vertex, the rounded blades' extent
between them, never beyond the circle); `depth-of-field-render` (on Vulkan)
draws striped walls at a fifth, one and forty times the focus depth (the last
beyond the 2400-unit floor) and checks, by the energy of the stripes' gradient,
that the focused wall keeps its sharpness while the foreground and background
walls lose it, and that a small bright square in the foreground toward a
corner spreads into a cat's eye (its light's second moment along the
direction from the centre below 0.93 of that across it; 0.87 measured).

### HDR composition

The scene target holds scene-linear HDR light. Outdoor world surfaces write
their photometric light directly (see
[outdoor light](lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting)).
Every other draw computes its color in display terms: indoor Priston materials
keep their authored byte-space light, fog and saturated RGB, effects their
blend inputs. At the output each draw converts that display-referred color to
linear light with the exact sRGB curve (`SceneOutput` in
`stage_constants.glsl`; the projected and UI programs do the same), so the
target stores light and the blend unit adds and mixes light. The conversion is
selected per draw: `StageShaderConstants::outputParameters.x`,
`ProjectedMaterialConstants::outputLinear` and `UiShaderConstants::outputLinear`
are one while the frame's scene target is the HDR target
(`SceneLinear()` of the filter backend) and zero when a draw writes
display-encoded color directly (the interface drawn over the presented image,
and fixtures that draw without a filter or before its scene target exists). BeginScene converts the display-referred clear color
(`DisplayToScene`) the same way.

The power segment of the sRGB curve continues above one, so PBR highlights and
additive effects keep their excess. The shared `BlendFactor` set has only source
factors, so on a float target no inverse factor can turn negative. Opaque
classic surfaces store exactly the light their 8-bit color encodes; translucent
and additive effects now blend in linear light, which makes additive glows
accumulate like light and keeps alpha blends of overbright pixels unclipped.

EndFrame resolves the multisampled scene (`ResolveScene`, once per frame) and,
in a frame whose world asked for world-view effects, adds the
[volumetric sunlight](lighting-and-shadows.md#volumetric-sunlight), applies
[depth of field](#depth-of-field) and runs temporal antialiasing and motion blur
(below); their result replaces the resolved scene as the basis
of `Apply(..., basis)`. Apply performs, in order:

1. Resolve the multisampled scene unless already resolved.
2. Motion accumulation when enabled; its result becomes the basis. This is the
   game's skill echo (Vanish and Vague trails, the camera-mode change): it keeps
   its own history after temporal antialiasing.
3. Bright-contrast quarter downsample when enabled.
4. Bloom. Level 0 is a 13-tap downsample of the basis (five 2x2 groups weighted
   0.5 and 4 x 0.125, each also weighted by 1/(1+luma) so that isolated
   overbright texels cannot flicker), followed by a soft-knee threshold on the
   largest channel (`bloomThreshold`, `bloomKnee`), plus the lens scatter: the
   downsampled level times `lensScatter / bloomIntensity`
   (`outputParameters.w`). Each further level is a
   plain 13-tap downsample of the previous one. From the coarsest level up,
   each level is tent-upsampled (3x3, weights 1-2-1) and added into the next
   finer one with additive hardware blending. The levels hold light only (no
   alpha, never negative) in `B10G11R11_UFLOAT` where the device blends and
   filters it (RGBA16F otherwise): half the bytes of RGBA16F, 1.39 to 1.24 ms at
   200% render scale, the composed image within 0.15 of 255 on average.
5. Final pass into the presentation target: the basis, contrast-adaptive
   sharpened after temporal antialiasing (`gradeParameters.z`), with
   bright-contrast when enabled, times `1 - lensScatter` (`outputParameters.z`),
   plus bloom level 0 times `bloomIntensity / levels`, then the tone map, the
   sRGB encoding, the colour grading table and the output dither; alpha is the
   basis alpha. Motion accumulation, bright-contrast and bloom therefore operate
   on linear light.

Physical bloom. A real lens scatters a small share of all light around it,
not only the light above a threshold. `lensScatter` (0.04) of the scene leaves
the basis and returns through the bloom chain, whose levels average to the
prefiltered energy, so the scattered light is conserved: bright sky edges,
lamps and sunlit walls take a soft veil over the dark around them, uniform
areas are unchanged, and the classic threshold bloom of additive glows and PBR
highlights remains. The share is removed only in a pass that adds the bloom
back, and without a bloom chain (bloom disabled or a scene below the minimum
level size) nothing is scattered (`PopulateOutputParameters`).

Dither. The final pass adds triangular noise of one 8-bit step
(`outputDither`), the sum of two interleaved gradient noises at fixed pixel
offsets, to the encoded colour before the RGBA8 target rounds it: smooth
gradients such as the sky, fog and the volumetric veil keep no bands. The
pattern is fixed per pixel, so a still image stays still.

Tone mapper. The `ToneMapper=agx` [graphics setting](../data/ini-and-config.md#graphics-settings-ptregrgx) selects
AgX (`AgxToneMap`, Sobotka's transform with Wrensch's minimal fit: an inset of
the primaries, a log2 encoding over -12.47 to 4.03 stops around 0.18, a
polynomial sigmoid, the outset and a 2.2 display gamma). It keeps middle grey
near middle grey, leaves headroom below display white and desaturates bright
light like film; classic art authored for display white looks flatter and
less saturated under it, so the default remains the PBR Neutral operator.

The tone map is `ToneMapColor` in `src/render/shared/HdrComposition.h`,
mirrored by `filter.frag`: the Khronos PBR Neutral operator. It multiplies by
`exposure` (and the automatic exposure's multiplier) and replaces negative or
non-finite channels with zero. With `neutralToe` it subtracts the toe offset
`x < 0.08 ? x - 6.25 x^2 : 0.04` (x the smallest channel), removing the 4%
dielectric reflection every lit PBR material adds; outdoor world views take
it as Etervale's display transform does, which keeps the night's blacks deep. If the largest channel is
below `kToneCompressionStart` (0.8 - 0.04 = 0.76) the color is then unchanged;
otherwise the peak becomes `1 - d^2/(peak + d - 0.76)` (d = 0.24), every channel
is scaled by the same ratio, which keeps the hue, and the result moves toward
the compressed gray by `1 - 1/(0.15*(peak - compressed) + 1)`. The output never
reaches one, so nothing clips: a classic linear 1.0 white presents as about
0.88 linear (sRGB 241), and fully saturated values near one desaturate slightly.
Colors below 0.76 linear (sRGB 226) present exactly as authored. The result is
encoded with the exact sRGB curve into the RGBA8 presentation target.

Mesopic vision (the `MesopicVision` look, off by default; Etervale's
PostFinal). Before the tone map, the composition blends the scene and bloom
toward the rods' view: the scotopic luminance (Larson, Rushmeier and Piatko
1997, normalised to one for D65 white) in a blue grey, the moonlight of
`EnvironmentLighting` at unit luminance (`kScotopicTint`), by
`0.04 / (0.04 + Y)` of the absolute luminance Y in cd/m^2 (Krawczyk, Myszkowski
and Seidel 2005). A unit of scene light is `1 / H` cd/m^2 of the frame's
exposure (`EnvironmentLightingFrame::sceneExposure`, see
[photometric lamps and exposure](lighting-and-shadows.md#photometric-lamps-exposure-and-sphere-lamps)),
so by day every pixel keeps its colour and at night the moonlit world turns
blue-grey while the lamp pools keep theirs. World views only
(`EndFrame` sets `HdrCompositionSettings::mesopicLuminance`;
`FilterShaderConstants::mesopicParameters`); `MesopicColor` is the CPU mirror.

Lens effects (the `LensEffects` look, on by default; world views only,
`ApplyLensEffects` from `EndFrame`, `FilterShaderConstants::lensParameters`).
Lateral chromatic aberration reads red with the image 0.15% larger and blue
0.15% smaller at the corners, growing with the squared distance from the
centre (about 1.4 pixels at a 1080p corner). Natural vignetting multiplies the
light before the tone map by `1 - 0.4 (1 - cos^4)` of the field angle, a
corner seen at about 27 degrees, so a corner keeps 86%. Film grain adds
interleaved gradient noise whose cell moves with the frame (64 phases) after
the tone map, 1.5 8-bit steps at mid grey and none at black or white
(`4 t (1 - t)` of the display luminance t), on top of the output dither.
Overlays (HUD, portraits) take none of them.

| Preset | exposure | neutralToe | bloomThreshold | bloomKnee | bloomIntensity | lensScatter |
|---|---|---|---|---|---|---|
| Classic, `HdrCompositionSettings{}` | 1 | no | 1 | 0 | 0.6 | 0.04 |
| Physically based, `PhysicallyBasedHdrComposition()` | 1 | yes | 1 | 0.2 | 0.6 | 0.04 |

Both take `outputDither` 1 and the configured tone mapper; an outdoor world
view adds the automatic exposure and the toe. The thresholds are
in linear light: classic opaque surfaces never exceed one, so only additive
accumulations and PBR highlights take the threshold bloom; every surface takes
the lens scatter. `hdr-composition` checks AgX (middle grey, monotonic, below
one, desaturation) and the output constants; `volumetric-light-render` checks on
Vulkan that the lens scatter lights the dark air above a lit floor.

**Colour grading.** `ModernRenderSystem::Initialize` loads
`image/ColorGrading.png` (relative to the working directory, `bin/Client`) with
`LoadColorGradingStrip` (`render/shared/ColorGrading.{h,cpp}`). The strip is
`size` tiles of `size x size` pixels, `size` 16 to 64 (width size², height
size): inside a tile red grows to the right and green downward, blue selects the
tile. `tools/make_color_grading_strip.py OUTPUT.png [--size 32]` writes the
identity strip; grade a screenshot in an image editor, apply the same
adjustments to the strip and save it at that path. Without the file the
built-in look grades the image (`BuiltInColorGrading`, a 64-texel table); a
file whose dimensions are not a strip logs an error and disables grading. The
table becomes an RGBA8 3D image (`gradingTable`, source texture binding 4 of
`filter.frag`, descriptor binding 12; linear filtering, clamped). The final
pass grades only when `HdrCompositionSettings::colorGrading` is set, which
`ModernRenderSystem` does for the world view while the `ColorGrading` graphics
setting is on (login, character selection and other views without world-view
effects stay ungraded). It samples the table at texel centres,
`encoded * (size - 1) / size + 0.5 / size`, and blends with the encoded color
by `gradeParameters.x`; `ApplyColorGrading` mirrors it on the CPU, and
`PresentedSceneByteColor` (the scene readback) grades under the same flag.

The built-in look is Etervale's default grade (`BuiltInGradeColor`), applied
to the encoded colour of each table texel:

```text
linear    = sRGBDecode(encoded),  Y = Rec. 709 luminance of linear
shadows   = (1 - clamp(4 Y, 0, 1)) * 0.012 * 4
highlights = clamp(2 (Y - 0.35), 0, 1) * 0.012
linear'   = max(Y + (linear - Y) * 1.06, 0) * (1 + (-0.5, 0, 1) * shadows)
            + (1, 0.4, -0.6) * highlights
v         = sRGBEncode(clamp(linear', 0, 1))
graded    = v + (smoothstep(v) - v) * 0.12          (per channel)
```

Six percent more saturation, shadows scaled slightly toward blue (a factor, so
black stays black), highlights offset toward warm white, and a 12% blend toward
a smoothstep S-curve that darkens the lower tones and brightens the upper ones
around mid grey (`kBuiltInGradeSaturation`, `kBuiltInGradeSplitTone`,
`kBuiltInGradeContrast`). Through the 64-texel table the trilinear lookup stays
within two 8-bit steps of the exact look. `hdr-composition` checks that black
stays black, the contrast around mid grey, the saturation, the table against
the look, that a missing strip selects it and that the readback grades only
when the composition does; tests that compare presented light with analytic
values turn the `ColorGrading` setting off.

#### Automatic exposure

An outdoor world view meters its own image (Etervale's `PristonAutoExposure`
and `PostExposure.fx`): `EndFrame` sets `HdrCompositionSettings::autoExposure`
with the frame's incident EV100 and scene exposure (the light the scene was
pre-exposed with, `EnvironmentLightingFrame::ev100` and `exposure`). Before the
final pass the basis is reduced to a metered log luminance
(`kAdaptationLevelChain`): a 256x256 pass (filter pass 7) stores the mean
`log(max(luma, 0.0001))` of four bilinear taps (Rec. 709 weights, linear
values) times a centre weight, a Gaussian of 0.35 image heights
(`kMeterCentreSigma`), and the weight; pass 8 averages both to 64x64; pass 10
writes the weighted histogram of each row of that level over natural-log
luminance -8 to 4 (64 bins, one texel per bin and row, 64 reads each), pass 13
sums the rows into the level's histogram, and pass 11 returns the weighted
mean of the bin centres between the 45th and 95th percentiles
(`kMeterLowPercentile`, `kMeterHighPercentile`; `TrimmedMeanLog` is its CPU
mirror), so the darkest corners and the lamps and sky highlights do not drive
it. Pass 9 adapts, in a 1x1 ping-pong pair (`AdvanceAutoExposure` is its CPU
mirror):

```text
reflected = meanLog / ln 2 - log2(sceneExposure) + log2(100 / 12.5)   (reflected meter, K = 12.5)
weight    = 0.6 * clamp((incident - 4) / 4, 0, 1)                      (the night: the image alone)
target    = clamp(lerp(reflected, incident, weight), -4, 17)
prior     = previous + (incident - previousIncident)                   (the light model's change at once)
ev        = prior + (target - prior) (1 - exp(-seconds / tau)),  tau 0.6 s brighter, 2.2 s darker
multiplier = 2^(comp(ev) - comp(incident) + incident - ev)
```

`comp` is the daylight model's compensation. The tone map multiplies the scene
by the multiplier: by day the image settles near the light model's key, at
night lamp pools darken the moonlit world as an eye adapted to them sees it, and
a sudden change (a flash, leaving a cave) adapts in about a second toward more
light and two toward less, while a dusk falling several stops a minute is
followed at once. The frame time is the steady-clock interval between
compositions, clamped to half a second; the first frame, the first after the
targets are recreated and the first outdoors adopt the target. The targets are
half-float RGBA (the scene format), allocated on first use; the chain costs
about 0.19 ms on a GTX 1050 Ti at 1920x1009. Interiors and views without world
effects keep exposure one. `hdr-composition` checks the weight, the incident
change, the night metering, both time constants, the day's blend and the
trimmed mean; `vulkan-shadow-receivers` that a steady night scene is composed
at the CPU mirror's multiplier and that a sudden brighter one shows brighter
before it adapts.

The preset is an engine decision, not a registry or player setting.
`ModernRenderSystem::SetHdrComposition` sets it for the current frame, and
EndFrame restores the legacy preset after composition. GameRenderDevice selects
the physically based preset whenever it draws a stage whose metallic/roughness
batches hold more than half of its triangles (`StageEntry::physicallyBased`,
computed once when the stage mesh is built): the HD remasters.

`ReadScene` returns the presented bytes of the resolved scene without bloom or
automatic exposure (`PresentedSceneByteColor`): tone map, sRGB encoding and colour
grading for the linear HDR scene, or the stored bytes when the scene was drawn
display-encoded.

Measured on a GTX 1050 Ti at 1920x1009 with 8x MSAA (crowd benchmark,
bright-contrast and motion blur off, on the former Direct3D 11 and OpenGL
backends): the D3D11 composition pass rose from 0.30 ms (8-bit resolve and
copy) to about 0.98 ms (half-float resolve, six bloom levels and the tone-mapped
composition); OpenGL composition cost about 1.0 ms.

The older implementation details below retain exact authored effect equations,
timers and historical layouts. Its DirectDraw allocation/API descriptions and
fixed target sizes are **not current dependencies or implementation instructions**.

## Historical implementation reference

**Historical scope:** The smLib3d post-processing system implemented in
`FilterEffect.cpp` (removed; now `src/compat/render/GameFilterEffect.cpp`) (783 LOC) and `FilterEffect.h` (removed; now `src/compat/render/GameFilterEffect.h`).
This system provides two distinct post-processing effects — **Motion Blur** and
**Bright-Contrast (glow/bloom)** — plus the separate, higher-level **screen-fade**
and **cinema-fade** mechanisms implemented directly in the HoBaram presentation layer.
The original effects used Direct3D 7 / DirectDraw 4 render-to-texture
techniques; no off-card VRAM blit tricks or software pixel loops are used.

---

## Key Files

| Path | Role |
|---|---|
| `FilterEffect.cpp` (removed; now `src/compat/render/GameFilterEffect.cpp`) | All render-target allocation, effect state machine, and composite draw logic (783 LOC) |
| `FilterEffect.h` (removed; now `src/compat/render/GameFilterEffect.h`) | Public API: enums `eNEW_RENDER_TARGET_TYPE`, `eFILTER_EFFECT_TYPE`; extern declarations |
| `smDsx.cpp` (removed) | `RenderDevice` methods called by FilterEffect; Z-pixel-format capture at :395; `CreateNewRenderTarget()` call at :607–608; `ReleaseNewRenderTarget()` call at :243 |
| `smDsx.h` (removed) | Typedef `DIRECTDRAWSURFACE` = `LPDIRECTDRAWSURFACE4`, `DRZTEXTURE2` = `LPDIRECT3DTEXTURE2`; `RenderDevice` class declaration |
| `smrend3d.h` (removed; now `src/render/scene/ProjectedGeometry.h`) | `struct DRZD3DTLVERTEX` (sx,sy,sz,rhw,color,specular,tu,tv) and `D3DFVF_TLVERTEX` macro used by every full-screen quad draw |
| `src/app/config/fileread.cpp` | Reads `HKEY_LOCAL_MACHINE/.../MotionBlur` registry key at :2662–2669 and sets `g_IsCreateFilterEffect` |
| `src/app/WinMain.cpp` | Main game render loop: activates BRIGHT_CONTRAST on mode switch (:3316–3325), manages `dwM_BlurTime` motion-blur timer (:2244–2248, :4315–4322), redirects rendering to `NEW_TARGET_BACK` (:4325–4329), and calls `RenderFilterEffect()` (:4455–4462; `RenderFilterEffect` at :4459) |
| `src/game/actors/character.cpp` | Triggers MOTION_BLUR for Vanish skill (:13267–13270) and Vague skill (:14407–14410) |
| `src/presentation/ui/login/HoLogin.cpp` | Login/character-select render path: BRIGHT_CONTRAST redirect (:2756–2760), `RenderFilterEffect()` call (:2785–2792; `RenderFilterEffect` at :2789); separate `DrawFade()` via `BlackBoxImage` (:3427–3479) |
| `src/presentation/ui/login/HoOpening.cpp` | Opening cinematic render path: BRIGHT_CONTRAST redirect (:521–525), `RenderFilterEffect()` call (:559–566; `RenderFilterEffect` at :563); `DrawCinemaFadeEffect()` (:1180–1191); `DrawFade()` (:1259–1265) |
| `src/presentation/ui/drawing/Drawsub.cpp` | `dsDrawTexImage()` / `dsDrawTexImageFloat()`: the 2D sprite blit used by all fade overlays; blends via `RGBA_MAKE(255,255,255,alpha)` vertex colour with `SRCALPHA`/`INVSRCALPHA` blend (:136–387) |

---

## Constants and Magic Numbers

| Identifier | Value | Location | Meaning |
|---|---|---|---|
| `s_dwBlurRGBAlpha` | `RGBA_MAKE(255,255,255,255/4)` = alpha 63 | `FilterEffect.cpp:38` | Default alpha for each motion-blur accumulation pass (opacity ~25%) |
| `s_texNum` | `1.f / 1024.f` ≈ 0.000977 | `FilterEffect.cpp:39` | UV offset per blur tap — equals exactly one texel on a 1024-pixel texture |
| Render-target size (Primary/Back) | 1024 × 1024 | `FilterEffect.cpp:82` | Fixed; engine rejects creation if viewport or hardware caps are below 1024 in either dimension |
| Render-target size (Rate_Back) | 256 × 256 | `FilterEffect.cpp:133` | Downsampled intermediate target for BRIGHT_CONTRAST glow |
| `AlphaTestDepth` | 60 | `Drawsub.cpp:221,352`, `smDsx.cpp:646` | Global alpha-test threshold also set during 2D sprite draws |
| `dwM_BlurTime` initial duration (camera mode) | `dwPlayTime + 600` ms | `Winmain.cpp:2246` | Motion blur persists 600 ms after camera-mode change |
| MOTION_BLUR alpha (all callers) | 80 | `Winmain.cpp:2247`, `character.cpp:13269,14409` | Passed as `dwAlpha` to `SetFilterEffect()`; stored as `RGBA_MAKE(255,255,255,80)` |
| BRIGHT_CONTRAST alpha (opening) | 180 | `Winmain.cpp:3317` | Used when entering opening/login screen (GameMode=1) |
| BRIGHT_CONTRAST alpha (gameplay) | 160 | `Winmain.cpp:3325,4320` | Used during normal gameplay (GameMode=2) |

`RGBA_MAKE(r,g,b,a)` is defined in
`Dependency/DirectX8/DXSDK/include/d3dtypes.h:78` as
`(D3DCOLOR)(((a)<<24)|((r)<<16)|((g)<<8)|(b))`.

---

## Enumerations

### `eNEW_RENDER_TARGET_TYPE` (`FilterEffect.h:12`)

```
ORG_TARGET        = 1  // The original back buffer (renderDevice.lpDDSBack)
NEW_TARGET_PRIMARY = 2  // 1024×1024 accumulation surface for motion blur
NEW_TARGET_BACK   = 3  // 1024×1024 working surface: scene is rendered here
NEW_TARGET_RATE_BACK = 4  // 256×256 downscale intermediate for glow
```

The logical meaning of "primary" vs "back" is specific to this system and
does not map to DirectDraw primary/back-buffer terminology. Within FilterEffect:
- `NEW_TARGET_BACK` always receives the current-frame scene geometry.
- `NEW_TARGET_PRIMARY` is the motion-blur accumulation buffer (the previous
  blended result).
- `NEW_TARGET_RATE_BACK` is a 1/4-resolution blit of the previous target used
  as the glow source.

### `eFILTER_EFFECT_TYPE` (`FilterEffect.h:23`)

```
FILTER_EFFECT_NULL                = 0  // Clears s_dwFilterEffectWork entirely
FILTER_EFFECT_SET_MOTION_BLUR     = 1  // Sets bit 1 in s_dwFilterEffectWork
FILTER_EFFECT_SET_BRIGHT_CONTRAST = 2  // Sets bit 2 in s_dwFilterEffectWork
FILTER_EFFECT_DEL_MOTION_BLUR     = 3  // Clears bit 1
FILTER_EFFECT_DEL_BRIGHT_CONTRAST = 4  // Clears bit 2
```

`s_dwFilterEffectWork` is a bitmask so both effects can be simultaneously active.
`RenderFilterEffect()` checks all three combinations: blur-only (==1),
glow-only (==2), and both (==3).

---

## Global State Variables (file-scope statics)

All variables are defined in `FilterEffect.cpp`.

| Variable | Type | Initial value | Meaning |
|---|---|---|---|
| `g_IsCreateFilterEffect` | `int` (extern) | 0 | Set from registry "MotionBlur" key; tells `smDsx.cpp` whether to allocate render targets at device-creation time |
| `s_lpDDS_NewTarget_Primary` | `LPDIRECTDRAWSURFACE4` | NULL | 1024×1024 DirectDraw surface — motion-blur accumulation target |
| `s_lpD3D_NewTargetTexture_Primary` | `LPDIRECT3DTEXTURE2` | NULL | D3D texture interface on `s_lpDDS_NewTarget_Primary` |
| `s_lpDDS_NewTargetZ_Primary` | `LPDIRECTDRAWSURFACE4` | NULL | Z-buffer attached to Primary target (same pixel format as main Z, captured at device init) |
| `s_lpDDS_NewTarget_Back` | `LPDIRECTDRAWSURFACE4` | NULL | 1024×1024 surface — receives the 3D scene each frame |
| `s_lpD3D_NewTargetTexture_Back` | `LPDIRECT3DTEXTURE2` | NULL | D3D texture interface on `s_lpDDS_NewTarget_Back` |
| `s_lpDDS_NewTargetZ_Back` | `LPDIRECTDRAWSURFACE4` | NULL | Z-buffer attached to Back target |
| `s_lpDDS_NewTarget_Rate_Back` | `LPDIRECTDRAWSURFACE4` | NULL | 256×256 downscale intermediate for glow |
| `s_lpD3D_NewTargetTexture_Rate_Back` | `LPDIRECT3DTEXTURE2` | NULL | D3D texture interface on Rate_Back |
| `s_lpDDS_NewTargetZ_Rate_Back` | `LPDIRECTDRAWSURFACE4` | NULL | Z-buffer attached to Rate_Back (256×256) |
| `s_TLVertex_NewTarget[4]` | `DRZD3DTLVERTEX` | Computed by `CreateFilterEffectTLVertex()` | Full-screen quad (viewport width × height) mapped into `[0,width/1024]×[0,height/1024]` UV space |
| `s_TLVertex_RateZoomOut[4]` | `DRZD3DTLVERTEX` | Computed by `CreateFilterEffectTLVertex()` | Shrinks full-frame UV into a `width/4 × height/4` screen rect — used to blit the full frame into the 256×256 downscale target |
| `s_TLVertex_RateZoomIn[4]` | `DRZD3DTLVERTEX` | Computed by `CreateFilterEffectTLVertex()` | Expands the 256×256 texture back to full screen, with UV range `[0, (width/4)/256]×[0, (height/4)/256]` |
| `s_eWorkTarget` | `eNEW_RENDER_TARGET_TYPE` | `ORG_TARGET` | Tracks which surface is the current D3D render target |
| `s_dwIsBoolFilterEffect` | `DWORD` | 0 | 1 when all render-target surfaces were successfully allocated |
| `s_dwFilterEffectWork` | `DWORD` | 0 | Bitmask of active effects |
| `s_dwFilterEffectRGBAlpha[3]` | `DWORD[3]` | — | Indexed by `eFILTER_EFFECT_TYPE` (indices 1 and 2 are used); stores `RGBA_MAKE(255,255,255,dwAlpha)` |
| `s_isFirstMotionBlur` | `int` | 0 | Set to 1 by `SetFilterEffect(FILTER_EFFECT_SET_MOTION_BLUR,...)` to mark that the accumulation buffer needs a hard copy on the first frame |
| `s_dwBlurRGBAlpha` | `DWORD` | `RGBA_MAKE(255,255,255,255/4)` | Vertex colour used in every `RenderBlurDraw()` tap |
| `s_texNum` | `float` | `1.f/1024.f` | Per-tap UV offset for the 4-sample box blur |
| `g_ddpfPixelFormatZ` | `DDPIXELFORMAT` | From device enum | Z-buffer pixel format; captured once in `smDsx.cpp:395` during DirectDraw init and used for all FilterEffect Z-surface creation |

---

## Functions

### `CreateNewRenderTarget()` — `FilterEffect.cpp:56`

```cpp
int CreateNewRenderTarget(void);
```

Allocates all six render-target surfaces (Primary 1024, Back 1024, Rate_Back 256)
plus their attached Z-buffers. Called from `RenderDevice::InitD3D()` in
`smDsx.cpp:607–608` immediately after viewport setup, **only** when
`g_IsCreateFilterEffect != 0`.

Allocation conditions that abort with an error return:
- `renderDevice.lpDD == NULL` or no D3D device (`IsDevice() == NULL`)
- Viewport exceeds 1024×1024 (`renderDevice.D3DRect.x2 > 1024 || .y2 > 1024`)
- Hardware texture caps below 1024 in either dimension

Surface descriptor for Primary and Back: copies the current render-target's
pixel format (obtained via `GetRenderTarget()` + `GetSurfaceDesc()`), then
overrides `dwWidth=1024`, `dwHeight=1024`, caps = `DDSCAPS_TEXTURE |
DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY` (hardware) or `DDSCAPS_SYSTEMMEMORY`
(software).

Rate_Back uses the same descriptor except `dwWidth=256`, `dwHeight=256`.

Z-buffers use `g_ddpfPixelFormatZ` (captured during the main DirectDraw
Z-buffer creation at `smDsx.cpp:395`). Each Z-buffer is attached to its colour
target via `AddAttachedSurface()`.

On success sets `s_dwIsBoolFilterEffect = 1` and restores the original back
buffer as the active render target.

**Callers:** `smDsx.cpp:608` (once at device init).

---

### `ReleaseNewRenderTarget()` — `FilterEffect.cpp:243`

```cpp
void ReleaseNewRenderTarget(void);
```

Releases all six surfaces in safe order (texture interface → Z detach and
release → colour surface release) for all three targets. Sets
`s_dwIsBoolFilterEffect = 0`.

**Callers:** `smDsx.cpp:243` (inside `RenderDevice::ReleaseD3D()`); also called
internally from `CreateNewRenderTarget()` on any allocation failure.

---

### `IsCreateNewRenderTarget()` — `FilterEffect.cpp:321`

```cpp
inline int IsCreateNewRenderTarget(void);
```

Returns `s_dwIsBoolFilterEffect`. Used as a precondition check before any
`SetFilterEffect()` call in `Winmain.cpp` and `character.cpp` to avoid
activating effects when render targets could not be allocated.

---

### `GetRenderTarget()` — `FilterEffect.cpp:333`

```cpp
inline int GetRenderTarget(void);
```

Returns the current `eNEW_RENDER_TARGET_TYPE` value. Used in `Winmain.cpp:4455`
and `HoLogin.cpp:2785` to gate the `RenderFilterEffect()` call: the caller
only calls `RenderFilterEffect()` if the render target is still `NEW_TARGET_BACK`
(i.e., a scene was actually drawn there).

---

### `ChangeRenderTarget()` — `FilterEffect.cpp:345`

```cpp
int ChangeRenderTarget( eNEW_RENDER_TARGET_TYPE eRTtype );
```

Calls `renderDevice.SetRenderTarget()` with the appropriate surface pointer and
updates `s_eWorkTarget`. Is a no-op if `s_dwIsBoolFilterEffect == 0` or if the
requested target is already active. Returns 0 on no-op, 1 on success.

The mapping of enum to surface:
- `ORG_TARGET` → `renderDevice.lpDDSBack` (the normal window/fullscreen back buffer)
- `NEW_TARGET_PRIMARY` → `s_lpDDS_NewTarget_Primary`
- `NEW_TARGET_BACK` → `s_lpDDS_NewTarget_Back`
- `NEW_TARGET_RATE_BACK` → `s_lpDDS_NewTarget_Rate_Back`

---

### `GetFilterEffect()` — `FilterEffect.cpp:383`

```cpp
inline int GetFilterEffect(void);
```

Returns `s_dwFilterEffectWork` (the bitmask). Callers use this to check whether
any filter is active (`!= 0`) or to check for a specific flag by equality
(`== FILTER_EFFECT_SET_BRIGHT_CONTRAST`).

---

### `SetFilterEffect()` — `FilterEffect.cpp:395`

```cpp
void SetFilterEffect( eFILTER_EFFECT_TYPE eFEtype, DWORD dwAlpha );
```

Updates `s_dwFilterEffectWork` and the associated per-effect colour:

| `eFEtype` | Action |
|---|---|
| `FILTER_EFFECT_NULL` | `s_dwFilterEffectWork = 0` (clears all effects) |
| `FILTER_EFFECT_SET_MOTION_BLUR` | Sets bit 1; sets `s_isFirstMotionBlur = 1`; stores `RGBA_MAKE(255,255,255,dwAlpha)` in `s_dwFilterEffectRGBAlpha[1]` |
| `FILTER_EFFECT_SET_BRIGHT_CONTRAST` | Sets bit 2; stores `RGBA_MAKE(255,255,255,dwAlpha)` in `s_dwFilterEffectRGBAlpha[2]` |
| `FILTER_EFFECT_DEL_MOTION_BLUR` | Clears bit 1 (`&= ~1`) |
| `FILTER_EFFECT_DEL_BRIGHT_CONTRAST` | Clears bit 2 (`&= ~2`) |

`dwAlpha` is the 0–255 alpha used to blend the effect quad. Higher alpha =
more opaque compositing overlay = stronger effect. `dwAlpha` is **not** clamped
inside this function.

---

### `SetNewTargetTextureState()` — `FilterEffect.cpp:431`

```cpp
void SetNewTargetTextureState(void);
```

Configures D3D texture stage 0 for the full-screen quad draws:
- Min/Mag filter: `D3DTFN_LINEAR` / `D3DTFN_LINEAR` (bilinear, important for
  the upscale in BRIGHT_CONTRAST)
- Address U/V: `D3DTADDRESS_CLAMP` (no tiling; without this, the 1024-texel
  boundary would wrap into garbage pixels)
- COLOROP: `D3DTOP_MODULATE` with `D3DTA_TEXTURE` × `D3DTA_CURRENT`
- ALPHAOP: `D3DTOP_MODULATE` with `D3DTA_TEXTURE` × `D3DTA_CURRENT`
- Stage 1: both COLOROP and ALPHAOP disabled; texture set to NULL
- Render states: `D3DRENDERSTATE_CULLMODE = D3DCULL_NONE`,
  `D3DRENDERSTATE_ZENABLE = FALSE`, `D3DRENDERSTATE_ZWRITEENABLE = FALSE`

The Z disable is critical: the full-screen quads must not interfere with the
depth buffer.

---

### `DefaultsNewTargetTextureState()` — `FilterEffect.cpp:462`

```cpp
void DefaultsNewTargetTextureState(void);
```

Restores texture stage 0 to engine defaults after post-processing:
- Min filter: `D3DTFG_POINT`, Mag filter: `D3DTFG_POINT`
- Address U/V: `D3DTADDRESS_WRAP`

Does **not** restore Z-enable, cull mode, or alpha-blend state. Those are
presumed to be restored by subsequent geometry draw calls or by
`RenderDevice::InitRender()`.

---

### `CreateFilterEffectTLVertex()` — `FilterEffect.cpp:478` (static)

```cpp
static int CreateFilterEffectTLVertex(void);
```

Computes the three static vertex arrays used for all FilterEffect quad draws.
Returns `TRUE`/`FALSE`. Called only from `CreateNewRenderTarget()`.

Pre-condition: `renderDevice.D3DRect.x2 / 4 <= 256 && .y2 / 4 <= 256`.
This means the function requires a viewport of at most 1024×1024, consistent
with the render-target constraint.

All four vertices in every array have `sz = 1.f`, `rhw = 1.f`,
`color = RGBA_MAKE(255,255,255,255)`, `specular = 0`. The `-0.5f` pixel offset
on screen coordinates follows the standard Direct3D 7/8 half-pixel texel-to-pixel
alignment convention to avoid half-texel blur on pixel-exact draws.

**`s_TLVertex_NewTarget[4]`** — full viewport quad:
```
[0] sx=-0.5,   sy=-0.5,                   tu=0,                     tv=0
[1] sx=-0.5,   sy=height-0.5,             tu=0,                     tv=height/1024.f
[2] sx=width-0.5, sy=-0.5,               tu=width/1024.f,          tv=0
[3] sx=width-0.5, sy=height-0.5,         tu=width/1024.f,          tv=height/1024.f
```
Here `width` = `renderDevice.D3DRect.x2`, `height` = `renderDevice.D3DRect.y2`.
The UV does not reach `(1,1)`; it only covers `(width/1024, height/1024)`,
so for a 800×600 viewport: UV ranges are `(0.781, 0.586)`.

**`s_TLVertex_RateZoomOut[4]`** — maps full-frame UV into top-left `width/4 × height/4` screen rect:
```
[0] sx=-0.5,       sy=-0.5,               tu=0,           tv=0
[1] sx=-0.5,       sy=height/4-0.5,       tu=0,           tv=height/1024.f
[2] sx=width/4-0.5, sy=-0.5,             tu=width/1024.f, tv=0
[3] sx=width/4-0.5, sy=height/4-0.5,    tu=width/1024.f, tv=height/1024.f
```
This draws a quarter-size image of the full scene into the 256×256 Rate_Back
surface (which has screen-space [0, width/4] × [0, height/4] as its viewport).

**`s_TLVertex_RateZoomIn[4]`** — maps the 256×256 Rate_Back UV into the full viewport:
```
[0] sx=-0.5,       sy=-0.5,              tu=0,                     tv=0
[1] sx=-0.5,       sy=height-0.5,        tu=0,                     tv=(height/4)/256.f
[2] sx=width-0.5,  sy=-0.5,             tu=(width/4)/256.f,       tv=0
[3] sx=width-0.5,  sy=height-0.5,       tu=(width/4)/256.f,       tv=(height/4)/256.f
```
UV is in `[0, w/4/256]×[0, h/4/256]`. For 800×600: `(0.781, 0.586)` again —
the same fractional range, just interpreted against the 256-texel texture.
Combined with bilinear filtering, this produces the visible upscale blur.

---

### `RenderOriginalDraw()` — `FilterEffect.cpp:591` (static)

```cpp
static void RenderOriginalDraw(DRZTEXTURE2 lpD3D_Texture, DRZD3DTLVERTEX *lpTLVertexBuff);
```

Opaque blit: disables both alpha test and alpha blend, binds `lpD3D_Texture`
to stage 0, draws `D3DPT_TRIANGLESTRIP` with 4 vertices (`D3DFVF_TLVERTEX`).
Used to copy a surface to the render target with no transparency.

---

### `RenderAlphaDraw()` — `FilterEffect.cpp:606` (static)

```cpp
static void RenderAlphaDraw(DRZTEXTURE2 lpD3D_Texture, DRZD3DTLVERTEX *lpTLVertexBuff, DWORD dwRGBAlpha);
```

Alpha-blended blit. Enables alpha blend with `SRCALPHA`/`INVSRCALPHA`.
Temporarily overwrites all four vertex `.color` fields with `dwRGBAlpha`,
draws the quad, then restores the original colours.

Blend equation applied by hardware:
```
out.rgb = src.rgb * src.a + dst.rgb * (1 - src.a)
```
where `src.a` comes from the vertex colour alpha (the `dwAlpha` parameter
originally passed to `SetFilterEffect()`, in range 0–255), scaled by any
alpha in the texture itself (via `D3DTOP_MODULATE`). Because the render-target
textures are captured from the 3D scene and typically have `alpha=255` in all
pixels, the effective `src.a` equals the vertex alpha divided by 255.

---

### `RenderBlurDraw()` — `FilterEffect.cpp:641` (static)

```cpp
static void RenderBlurDraw(DRZTEXTURE2 lpD3D_Texture, DRZD3DTLVERTEX *lpTLVertexBuff);
```

Implements a 4-tap box blur by drawing the texture 4 times with UV shifted by
`±s_texNum` in U or V. The draws are interleaved between opaque and alpha-blend:

1. **First tap** (no alpha blend): U + `s_texNum`, V unchanged. This writes
   the rightward-shifted version as the base.
2. **Second tap** (alpha blend, vertex alpha = `s_dwBlurRGBAlpha` = alpha 63):
   U unchanged, V + `s_texNum`. Blends the downward-shifted version over it.
3. **Third tap** (alpha blend): U - `s_texNum`, V unchanged. Leftward shift.
4. **Fourth tap** (alpha blend): U unchanged, V - `s_texNum`. Upward shift.

Alpha blend is disabled at the end. Original vertex colours and UVs are restored.

The UV shift of `1/1024.f` corresponds to exactly one texel on the 1024-wide
source texture. When the source is the 256-wide Rate_Back (upscaled to full
screen), one texel of source corresponds to 4 screen pixels, producing a
visibly soft 4-pixel-radius kernel.

**Consequence:** `RenderBlurDraw()` is always called on the 256-wide
Rate_Back texture (via `s_TLVertex_RateZoomIn`), never on the full 1024
texture. This means the blur radius is fixed at approximately 4 output pixels
for any viewport size.

---

### `RenderFilterEffect()` — `FilterEffect.cpp:730`

```cpp
void RenderFilterEffect(void);
```

The main compositor. Branches on `s_dwFilterEffectWork`:

#### Branch 1: Motion Blur only (`== FILTER_EFFECT_SET_MOTION_BLUR`)

**Frame N=0 (first frame, `s_isFirstMotionBlur == 1`):**
1. `ChangeRenderTarget(NEW_TARGET_PRIMARY)` — switch to accumulation buffer
2. `ClearViewport(D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET)` — clear it
3. `RenderOriginalDraw(Back texture, NewTarget quad)` — copy current frame into Primary
4. `s_isFirstMotionBlur = 0`
5. `ChangeRenderTarget(ORG_TARGET)` — switch back
6. `RenderOriginalDraw(Primary texture, NewTarget quad)` — display Primary as-is

**Frame N>0:**
1. `ChangeRenderTarget(NEW_TARGET_PRIMARY)` — switch to accumulation buffer
2. `RenderAlphaDraw(Back texture, NewTarget quad, s_dwFilterEffectRGBAlpha[1])` —
   alpha-blend the new frame over the accumulated Primary buffer.
   With alpha=80/255 ≈ 31%, this blends 31% of the new frame with 69% of
   the previous accumulated frame.
3. `ChangeRenderTarget(ORG_TARGET)` — switch back
4. `RenderOriginalDraw(Primary texture, NewTarget quad)` — display accumulated Primary

**Effect:** An exponential moving average of past frames. Decay factor per frame
is `(255 - 80) / 255 ≈ 0.686`. After the blur timer expires, the game calls
`SetFilterEffect(FILTER_EFFECT_DEL_MOTION_BLUR, 0)` and the effect immediately
ceases (no smooth removal).

**Important:** On frame 0, the Primary buffer is cleared then filled with the
current frame (no history). If `NEW_TARGET_BACK` is empty (e.g., the scene
was not rendered to it), the display will show a cleared viewport.

#### Branch 2: Bright-Contrast / Glow only (`== FILTER_EFFECT_SET_BRIGHT_CONTRAST`)

1. `ChangeRenderTarget(NEW_TARGET_RATE_BACK)` — switch to 256×256 intermediate
2. `RenderOriginalDraw(Back texture, RateZoomOut quad)` — blit the current scene
   at 1/4 size into the 256-texel target. Hardware bilinear minification during
   this blit is UNVERIFIED (the texture stage states at this point are those
   set by `SetNewTargetTextureState()` — bilinear linear filter — but the
   ZoomOut draw renders into Rate_Back's 256-texel viewport from a 1024-texel
   source, so the filter applies on the source sampling, not the output).
3. `ChangeRenderTarget(ORG_TARGET)` — switch back to main buffer
4. `RenderBlurDraw(Rate_Back texture, RateZoomIn quad)` — draw the 256-texel
   downscaled scene back at full size with 4-tap box blur. This produces the
   blurry/glow underlay.
5. `RenderAlphaDraw(Back texture, NewTarget quad, s_dwFilterEffectRGBAlpha[2])` —
   alpha-blend the original sharp scene over the blurry underlay.

**Effect:** The blurry underlay is drawn first, then the sharp original is
composited over it at partial opacity. With alpha=160/255 ≈ 63%, the output
is 63% original + 37% blurry. This creates a soft-glow "bloom" around bright
areas visible against dark backgrounds. The downscale/upscale blur radius is
~4 screen pixels.

#### Branch 3: Both effects active (`== 3`)

Combines both: motion-blur accumulation runs first (into Primary), then the
glow pass runs on Primary rather than Back:

1. Motion-blur accumulate into Primary (same logic as Branch 1, frames 0 and N>0)
2. `ChangeRenderTarget(NEW_TARGET_RATE_BACK)` — switch to 256 buffer
3. `RenderOriginalDraw(Primary texture, RateZoomOut quad)` — downscale the
   motion-blurred Primary into Rate_Back (not the raw Back scene)
4. `ChangeRenderTarget(ORG_TARGET)` — switch back
5. `RenderBlurDraw(Rate_Back texture, RateZoomIn quad)` — expand blurry underlay
6. `RenderAlphaDraw(Primary texture, NewTarget quad, s_dwFilterEffectRGBAlpha[2])` —
   composite blurred-motion-blur over the blurry underlay

**Effect:** Bloom is applied to the motion-blurred image, compounding both effects.

---

## Vertex Format

All full-screen quads use `DRZD3DTLVERTEX` (`smrend3d.h:20`):

```cpp
struct DRZD3DTLVERTEX {
    float sx;       // Screen X (pixels, left=0)
    float sy;       // Screen Y (pixels, top=0)
    float sz;       // Depth (always 1.f for 2D quads)
    float rhw;      // Reciprocal homogeneous W (always 1.f for pre-projected)
    D3DCOLOR color;    // Vertex diffuse RGBA — carries the blend alpha
    D3DCOLOR specular; // Always 0 for filter quads
    float tu;       // Texture U coordinate
    float tv;       // Texture V coordinate
};
```

Drawn as `D3DPT_TRIANGLESTRIP` with FVF = `D3DFVF_TLVERTEX` (which resolves
to `D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1`).

---

## Lifecycle and Integration

### Initialization

```
fileread.cpp:2662-2669:
  Read registry HKEY_LOCAL_MACHINE/.../MotionBlur (string "true"/"false")
  → g_IsCreateFilterEffect = 1 or 0

smDsx.cpp:607-608 (inside RenderDevice::InitD3D(), after viewport setup):
  if (g_IsCreateFilterEffect)
      CreateNewRenderTarget()
```

`CreateNewRenderTarget()` will silently fail (return -1 or -2) if the
hardware or viewport does not meet the 1024×1024 requirement. Callers check
`IsCreateNewRenderTarget()` before enabling any effect.

### Per-Frame Render Path (main game, `Winmain.cpp`)

```
// ~line 4325
if (GetFilterEffect()) {
    ClearViewport(ZBUFFER | TARGET)  // clear ORG_TARGET (about to be discarded)
    ChangeRenderTarget(NEW_TARGET_BACK)  // redirect scene rendering
}

ClearViewport(ZBUFFER | TARGET)  // clear NEW_TARGET_BACK

// ... all 3D scene rendering (smRender, stage, characters, effects) ...

// ~line 4455
if (GetFilterEffect() && GetRenderTarget() == NEW_TARGET_BACK) {
    SetNewTargetTextureState()
    BeginScene()
    RenderFilterEffect()   // composites into ORG_TARGET
    EndScene()
    DefaultsNewTargetTextureState()
}

// ... 2D UI overlay (map, interface) drawn to ORG_TARGET ...
```

The `BeginScene()`/`EndScene()` around `RenderFilterEffect()` is separate from
the scene pair used for 3D rendering. The 3D rendering uses its own
`BeginScene()`/`EndScene()` (not shown above; see `Winmain.cpp` around line
4200–4444).

### Motion Blur Timers

In `Winmain.cpp`, the `dwM_BlurTime` global (`DWORD`, line 127) tracks blur
expiry for camera-mode transitions and spell effects:

```cpp
// Camera mode changed (line 2244):
if (!dwM_BlurTime && IsCreateNewRenderTarget()) {
    dwM_BlurTime = dwPlayTime + 600;  // 600ms duration
    SetFilterEffect(FILTER_EFFECT_SET_MOTION_BLUR, 80);
}

// Each frame (line 4315):
if (dwM_BlurTime && IsCreateNewRenderTarget()) {
    if (dwM_BlurTime < dwPlayTime) {
        dwM_BlurTime = 0;
        SetFilterEffect(FILTER_EFFECT_SET_BRIGHT_CONTRAST, 160);  // revert to glow-only
        SetFilterEffect(FILTER_EFFECT_DEL_MOTION_BLUR, 0);
    }
}
```

After motion blur expires, BRIGHT_CONTRAST is re-enabled (if it was the
baseline state). The `character.cpp` callers set `dwM_BlurTime` directly
(via the global) to `dwPlayTime + SKILL_VANISH.Time[point-1]*1000`, meaning the
blur lasts for the skill's full vanish duration in milliseconds.

---

## Screen Fade Effects (HoBaram Layer)

The fade-to-black and fade-from-black effects are **not** part of FilterEffect.
They are implemented in the HoBaram presentation layer using the 2D sprite
draw function `dsDrawTexImage()` (`Drawsub.cpp:136`).

### Mechanism

A full-screen opaque black texture (`BlackBox.tga` or `WhiteBox.tga`) is drawn
with variable alpha over the back buffer inside `BeginScene()`/`EndScene()`.
`dsDrawTexImage(int Mat, int x, int y, int w, int h, DWORD Transp)` resolves
`Transp < 256` as `RGBA_MAKE(255,255,255,Transp)` vertex colour with alpha blend
`SRCALPHA/INVSRCALPHA`. The blend equation is:

```
out.rgb = black.rgb * alpha/255 + dst.rgb * (1 - alpha/255)
          = dst.rgb * (1 - alpha/255)   (since black.rgb = 0)
```

So `alpha=255` produces a fully black screen; `alpha=0` is invisible.

### HoLogin Fade (`HoLogin.cpp`)

Member variables (declared in `HoLogin.h:238-241`):
- `BOOL FadeCurrentState` — `FADE_OUT (TRUE)` = faded to black, visible scene; `FADE_IN (FALSE)` = fully faded in / scene visible. Note: the `BOOL` naming is inverted from intuition; "FADE_OUT" means the black overlay has faded out (scene is visible).

UNVERIFIED: The actual constants `FADE_IN`/`FADE_OUT` are not shown in the header; only the member names. From usage at `HoLogin.cpp:478-479`, both are initialized to `FADE_OUT` (value 1 / TRUE), confirming FADE_OUT = black screen present.

- `int BlendValue` — 0–255; current black-overlay alpha. 0 = clear, 255 = full black.

**`MainFadeIn()` (`HoLogin.cpp:3496`):**
Decrements `BlendValue` by 6 per call until 0, then sets `FadeCurrentState = FadeNextState = FADE_IN`.
Simultaneously ramps `LoginVolume` up by 10 per call to max 350.

**`MainFadeOut()` (`HoLogin.cpp:3520`):**
Increments `BlendValue` by 8 per call until 255, then sets both states to `FADE_OUT`.
`LoginVolume` ramps down by 10.

**`DrawFade()` (`HoLogin.cpp:3427`):**
Called every draw. If `BlendValue > 0 && BlendValue <= 255`:
```cpp
dsDrawTexImage(BlackBoxImage, 0, 0, screenW, screenH, BlendValue);
```
`BlackBoxImage` is loaded as `CreateTextureMaterial("StartImage\\Login\\BlackBox.tga", 0, TRUE, FALSE, FALSE, SMMAT_BLEND_ALPHA)` at `HoLogin.cpp:915`.

Keypress or left mouse click accelerates the fade instantly to completion
(`BlendValue = 0` or `255`) in a single frame.

### HoOpening Fades (`HoOpening.cpp`)

**Screen fade:** `ScreenBlendValue` (0–255) drawn via `dsDrawTexImage(BlackBoxImage, ...)` in `DrawFade()` at `HoOpening.cpp:1262`. `MainFadeIn()` decrements by 2 per call; `MainFadeOut()` increments by 3 per call.

**Cinema (white) fade:** `CinemaBlendValue` (0–255) drawn via `dsDrawTexImage(WhiteBoxImage, ...)` in `DrawCinemaFadeEffect()` at `HoOpening.cpp:1187`. `MainCinemaFadeEffect()` increments by 5 per call during STATE_FADE_IN until 255, then transitions to STATE_FADE_OUT and decrements by 5 per call until 0. This produces a symmetric white flash: fade in to white over 51 frames, immediately fade back out over 51 more frames. Used for cutscene transitions.

**Logo blend:** `LogoBlendValue` (0–255) controls the alpha of the game logo
images (`GameLogo[0..5]`) drawn at `HoOpening.cpp:585–659`.

---

## Implicit and Surprising Behaviors

### 1. Effect activation requires the scene to have been rendered to `NEW_TARGET_BACK`

The outer `if (GetFilterEffect() && GetRenderTarget() == NEW_TARGET_BACK)` guard
in `Winmain.cpp:4455` and `HoLogin.cpp:2785` means that `RenderFilterEffect()` is
only called if `ChangeRenderTarget(NEW_TARGET_BACK)` was actually reached. If
`GetFilterEffect()` returns non-zero but `GetRenderTarget()` is `ORG_TARGET`
(because `IsCreateNewRenderTarget()` was false, so `ChangeRenderTarget` was
never called), `RenderFilterEffect()` is silently skipped. No fallback path
exists.

### 2. First-frame motion blur does a hard copy, not a blend

On the first frame after motion blur is enabled, `s_isFirstMotionBlur == 1`
causes the Primary accumulation buffer to be **cleared** then filled with the
raw current frame. No temporal smoothing occurs on frame 0. This means the
very first frame of blur has no ghost trail. From frame 1 onward, the 31%/69%
blend applies.

### 3. UV clamping is essential

`SetNewTargetTextureState()` sets `D3DTADDRESS_CLAMP`. Without this, the
full-screen quad would sample the 1024-texel texture at UV coordinates up to
`(width/1024, height/1024)` (e.g., 0.781 for 800px), and any wrap artifact
would be invisible — but `RenderBlurDraw()` shifts UVs by `±1/1024`, which
would cause the `s_texNum` offset to briefly hit `width/1024 + 1/1024`. If
wrap were enabled, this would tile from the left edge of the texture. Clamp
prevents this.

### 4. BRIGHT_CONTRAST does not add luminance; it adds softness

Despite the name, the effect does not apply any per-pixel contrast or
brightness curve. It is purely a downscale-upscale-blur-composite. The
"contrast" name is misleading. The visual effect is diffuse softening /
glow bleed.

### 5. `RenderBlurDraw()` uses a non-uniform accumulation strategy

The 4 taps are not weighted equally. The first tap is written with alpha-blend
OFF (opaque), establishing the base. The next three taps are blended with alpha
`255/4 = 63` (≈25%) each. The output is therefore a blend of 4 shifted copies
with weights approximately `[100%, 25%, 25%, 25%]` relative to the first tap,
all further modulated by the hardware MODULATE colour op. The exact combined
weight per pixel depends on the blending chain. This is not a true box filter.

### 6. The `s_dwFilterEffectRGBAlpha` array is indexed by `eFILTER_EFFECT_TYPE` directly

`FILTER_EFFECT_SET_MOTION_BLUR = 1` and `FILTER_EFFECT_SET_BRIGHT_CONTRAST = 2`
are used as direct array indices into `s_dwFilterEffectRGBAlpha[3]`. Index 0 is
never written. `FILTER_EFFECT_DEL_*` values (3 and 4) are never used as indices.
Any call with an enum value outside 0–2 in the switch default path would be a
no-op (no default case). Using indices 3 or 4 would be an out-of-bounds write
on the 3-element array.

### 7. The 256×256 Rate_Back surface has an attached Z-buffer that is never used

`s_lpDDS_NewTargetZ_Rate_Back` is a 256×256 Z-buffer attached to Rate_Back.
`SetNewTargetTextureState()` disables Z-enable, so this buffer is never read or
written during effect compositing. It exists solely because the surface was
created with `DDSCAPS_3DDEVICE` and D3D requires an attached Z when targeting it.

### 8. Motion blur does not fade out gracefully

`SetFilterEffect(FILTER_EFFECT_DEL_MOTION_BLUR, 0)` immediately clears bit 1 of
`s_dwFilterEffectWork`. On the next `RenderFilterEffect()` call, `s_dwFilterEffectWork`
will match a different branch (or 0 = skip). The Primary accumulation buffer
retains its blurred content but is never sampled again until motion blur is
re-enabled. Re-enabling it resets `s_isFirstMotionBlur = 1`, clearing the old
content.

### 9. BRIGHT_CONTRAST is always set at game/opening mode transitions

Every mode switch to GameMode=1 (opening) sets BRIGHT_CONTRAST alpha=180;
every switch to GameMode=2 (gameplay) sets it to alpha=160. There is no way
in the current codebase for gameplay to run without BRIGHT_CONTRAST active
(unless `IsCreateNewRenderTarget()` returned false, i.e., the player disabled
MotionBlur in the registry or hardware limits were exceeded).

---

## Cross-References

- [render-device-and-states.md](render-device-and-states.md) — `RenderDevice`
  class (`smDsx.h`, `smDsx.cpp`); `SetRenderTarget()`, `BeginScene()`,
  `EndScene()`, `ClearViewport()`, `SetRenderState()`, `SetTextureStageState()`,
  `DrawPrimitive()` methods called by FilterEffect.
- [particles-and-shadows.md](particles-and-shadows.md) — `DrawEffect()` and
  particle rendering (`DrawPat2D()`, `cSin3D.Draw()`) are called inside the
  `NEW_TARGET_BACK`-redirected scene pass (before `RenderFilterEffect()`); all
  particle output is captured and post-processed.
- [effects-hobaram.md](effects-hobaram.md) — HoBaram particle and 2D effect
  system; `HoEffect`, `HoParticle`, `HoNewParticleMgr` draw inside the
  redirected render target during the opening cinematic.
