# Vulkan backend

Vulkan is the only renderer, on Windows and Linux. The Direct3D 11 and OpenGL
backends (`src/render/backends/d3d11`, `src/render/backends/opengl`) were
removed once Vulkan reached parity: the full render test suite passes on it and
its image evidence matched Direct3D 11 within the tests' tolerances (the
comparisons below are kept as the record of that parity). There is no renderer
option or renderer definition; `render/backends/BackendTypes.h` maps every
`Modern*` type to its Vulkan class. Presets: `windows-vulkan` (Visual Studio,
x64-windows), `linux-vulkan` (Ninja) and `linux-scalar` (`linux-vulkan` without
the x86 SIMD paths). Vulkan-Headers, volk, the Vulkan Memory Allocator,
SPIRV-Tools, SPIRV-Cross and glslang are plain vcpkg dependencies on every
platform (no manifest feature).

The window surface is platform-specific and created by `VulkanCore`:

- **Windows**: the game's Win32 window, `VK_KHR_win32_surface`
  (`vkCreateWin32SurfaceKHR`; `VK_USE_PLATFORM_WIN32_KHR` is a public
  definition of `PristonVulkanCore`).
- **Linux (every non-Windows build)**: the SDL host
  (`src/platform/sdl/Window.cpp`, target `PristonSdlHost`) creates an
  `SDL_WINDOW_VULKAN` window without a GL context. `VulkanCore` enables the
  instance extensions `SDL_Vulkan_GetInstanceExtensions` reports for it and
  creates the surface with `SDL_Vulkan_CreateSurface`, so `PristonVulkanCore`
  links SDL2 outside Windows.

Linux builds are compile-checked (in WSL Debian); runtime validation on real
Linux hardware and drivers has not been done by the automated workflow and is
left to the user. Treat Linux presentation, swap chain recreation and driver
behaviour as unverified until it is.

## Shaders

Shaders stay single-source GLSL 4.50 (`src/render/shaders`). `PristonShaderCompiler
--manifest shaders.txt --output CompiledShaders.h` compiles every manifest entry
with Vulkan semantics (SPIR-V 1.6, Vulkan 1.3 environment), runs the
SPIRV-Tools performance passes over it (drivers receive the SPIR-V itself; the
optimization made the world pass about 0.2 ms faster at 1080p on a GTX 1050 Ti)
and keeps it:

- The sources give uniform blocks and textures separate binding numbers, a
  convention Vulkan's single binding namespace does not have. Uniform blocks
  keep their source bindings (0-3) and every texture binding is offset by
  `kVulkanTextureBindingBase` (8, `render/shared/CompiledShader.h`). The
  compiler patches the binding decoration's literal in the SPIR-V words
  (SPIRV-Cross `get_binary_offset_for_decoration`); glslang's binding shift
  does not apply to explicit bindings in Vulkan mode.
- `samplerBuffer` texel buffers (the light clusters) carry no sampler and become
  uniform texel buffers. Storage images share the texture numbering (and its
  offset) and become storage image bindings.
- SPIRV-Cross (core library only; no source translation) reflects each stage's
  descriptor bindings into a `ShaderBinding` table in the generated header
  (`CompiledShader::bindings`), with the view type a sampler expects (2D, 2D
  array, cube, 3D); a program's push descriptor set layout is the union of its
  two stages.
- A sampler array is one binding with one element per entry: the material
  stages `uTexture[8]` of the stage and projected programs are elements 0-7
  of binding 8, the shadow cascades `uShadowMap[3]` elements of binding 16.
- Vertex shaders read `gl_VertexIndex` directly; there is no backend macro
  (`common.glsl` defines only `PRISTON_VERTEX_SHADER` or
  `PRISTON_FRAGMENT_SHADER`, plus each manifest line's own defines).

The shaders use clip depth in [0, 1], top-left window and texture origins
(render-target v = 0 at the top row) and downward screen derivatives. The
viewport is flipped (negative height) so that clip y points up.

## Core (`src/render/backends/vulkan/VulkanCore.{h,cpp}`)

`PristonVulkanCore` is the layer every backend class builds on:

- **Device**:
  - Vulkan 1.3 instance and device through volk (header-only, built in
    `VulkanMemory.cpp` with the platform's surface definitions).
  - Required: dynamic rendering, synchronization2, `VK_KHR_push_descriptor`.
    Optional: memory budget and the validation layer (`DevVulkanValidation`
    key; the device counts the layer's error messages, `ValidationErrors`,
    and logs the count at shutdown).
  - VMA allocations.
  - Two frames in flight, each with a command pool, fence, acquire semaphore
    and a 16 MiB host-visible upload ring (uniforms, transient vertices,
    staging) with overflow chunks. Outside frames (loading) a full 128 MiB of
    overflow submits instead of growing.
  - Every submission has a serial. A destroyed resource waits in the retire
    queue until the GPU completes the submission being recorded when it was
    released (`RecordingSerial`, `CompletedSerial`).
  - The window's swap chain (BGRA8/RGBA8 UNORM, three images): FIFO with VSync,
    otherwise immediate (tearing) or mailbox. The frame waits for the acquired
    image only at colour output and transfer (`kSwapchainWriteStages`), so its
    shadow, world and post passes run before the presentation engine releases
    it; the image's first barrier starts from those stages.
  - Outside a frame, commands record into a transient command buffer that
    `Flush` submits and waits for. A flush inside a frame (readbacks) consumes
    the acquire semaphore once and keeps the bound state and the frame's
    uploads.
- **Image**: one image, its default view (cube, array or 2D over every mip and
  layer) and lazily created single-subresource views. Each mip and layer keeps
  the layout, stages and accesses it was last used with.
- **Context**: modelled on the binding model of a Direct3D 11 immediate
  context, which the passes were written against.
  - Render targets, program, blend, raster state, vertex and index buffers,
    uniforms (copied into the ring), textures and texel buffers stay bound.
  - The viewport and scissor rectangle persist across target changes; a draw
    without a viewport covers its targets, and the scissor applies only to
    raster states that enable it (the stage renderer's).
  - Binding an image as a target unbinds it as a texture. Targets can be
    saved and restored around a pass (`SaveTargets`, `RestoreTargets`).
  - Whole images clear outside rendering (`ClearImage`, `ClearDepthImage`).
  - The next draw can count its samples into an occlusion query.
  - A draw transitions every sampled subresource to
    `READ_ONLY_OPTIMAL` and every target to `ATTACHMENT_OPTIMAL` from its
    tracked state (ending dynamic rendering when a barrier is needed), begins
    rendering with `LOAD`/`STORE`, binds the cached pipeline and sets the
    dynamic state. Blend state is set per target or for every target at once,
    as Direct3D 11 did without independent blending.
  - The dynamic state covers viewport, scissor, cull, front face, topology,
    depth test/write/compare and bias.
  - A draw records only what changed since the previous one in the command
    buffer: the pipeline, each dynamic state, vertex and index buffers and the
    descriptor bindings set since their last push (a new pipeline layout pushes
    them all). Preparing ~3,200 draws went from 13 ms to 1.9 ms of CPU per frame.
  - Descriptors are pushed (`vkCmdPushDescriptorSetKHR`). A binding a program
    reads but the caller left empty receives a zeroed 1x1 texture of the view
    type the shader declares (the passes expect an empty slot to read zero), a
    zeroed uniform buffer or an empty texel view.
  - Storage images (`image2D`/`image3D` in a fragment shader, numbered with the
    textures; `SetStorageImage`) enter the general layout before a draw, with a
    barrier after earlier writes; a draw whose program writes one needs it
    bound. The volumetric light writes its froxel volumes this way
    (`fragmentStoresAndAtomics`).
  - Clears use `vkCmdClearAttachments`. Copies, resolves, mip blits (every
    layer of a mip in one blit), image and buffer uploads and readbacks
    transition their subresources the same way.
  - An image whose every subresource is ready for sampling (read-only layout,
    sampled by vertex and fragment shaders, no write pending) is marked so
    (`Image::sampled_`, recomputed whenever a transition changes its state);
    sampling it needs no per-mip and per-layer check. With 30 actors in
    Ricarten that check cost 0.32 ms per frame across the recording threads
    for ~2,500 draws, and costs ~0.1 ms now.
  - `Device::ImageBarriers()` counts the image barriers the contexts recorded;
    the frame's count is the diagnostics' `imageBarriers` (F9 "Uploads" line,
    frame metrics CSV). Ricarten at noon records ~72 per frame.
  - A sequence of independent passes rendering the mips and layers of one
    image (the environment probe's filter) transitions the whole image once
    (`TransitionForRendering`); each subresource's first rendering then needs
    no barrier. Per-pass barriers made that filter 1.07 ms instead of 0.26 ms
    on a GTX 1050 Ti.
- **Pipelines** are cached per program, blend state, attachment formats, sample
  count and alpha-to-coverage; everything else is dynamic. Each context keeps
  the pipelines it used, read without the device's lock; a new pipeline is
  compiled outside it. The recipes of the pipelines a run created let the next
  run compile them in a job as each program is created
  ([render pipeline](render-pipeline.md)).

### Parallel recording

Inside a frame, `Device::BeginParallel(count)` lets several threads record at
once:

- The immediate context (keeping its bound state) and `count` contexts
  `Parallel(0..count-1)` (starting unbound, `Slot()` 1 and up) each record into a
  secondary command buffer from a pool of their own per frame in flight.
  `EndParallel` ends them and runs them in the frame's primary command buffer
  in order: `Parallel(0)` first, the immediate context last; the immediate
  context then continues in the primary with its bound state.
- Each context is used by one thread at a time. Nothing submits meanwhile
  (`Flush` is refused).
- Image state: a context changes an image's tracked state only after claiming
  it for the section; a second context changing the same image is logged as an
  error (`parallel contexts ... both change image`). Reads in the state an image
  is already in change nothing, so contexts share sampled textures (uploads
  leave textures sampled). An image an earlier context writes is declared with
  `AssumeSampled` on every later context before recording starts; its producer
  ends with `TransitionForSampling`, whose barrier orders the later contexts'
  reads, and they sample it without a barrier of their own.
- Shared device state is guarded by one mutex: the upload ring, samplers,
  pipelines, single-subresource views, deferred destruction and image claims.
  In a section each context sub-allocates its uploads from a 64 KiB block of
  the ring it reserved (`Context::AllocateUpload`), so the per-draw uniforms do
  not contend.

`ParallelPasses` (`render/scene`) schedules the world passes on it, one job
per pass ([render pipeline](render-pipeline.md#frame-state-and-completion-conditions)).
The stage renderer keeps its pass state and statistics per context slot and
guards the palette cache and asset samplers it shares; the GPU profiler and
shadow maps accept spans and cascades from several contexts.

`vulkan-core` (`tests/VulkanCoreTests.cpp`) checks, offscreen:

- a clear and its readback;
- a draw with the real UI program, which proves the flipped viewport keeps the
  Direct3D orientation;
- a sampled texture uploaded through the ring; written again, it is transitioned
  for the upload and back for the next draw, and sampling it once more records
  no barrier;
- alpha blending;
- a blit mip chain;
- parallel recording: a parallel context clears an image on another thread
  while the immediate context samples it in the same section, and the result
  shows the clear (the parallel commands run first, the immediate context keeps
  its target); too many contexts are refused;
- program creation for every manifest pair;
- pipeline recipes: a recipe survives its line and malformed lines are refused;
  a device that drew writes its recipes, and the next device precompiles them
  when the program is created, so the same draw creates no pipeline;
- a driver-compiled pipeline for every full-screen program;
- the GPU frame profiler's timestamp ring (`VulkanGpuFrameProfiler`, linked
  into the test): a disabled profiler emits nothing, unmatched or repeated
  markers are dropped, a full 16-frame ring never overwrites a pending frame
  and recovers after polling.

It returns 77 (skipped) without a Vulkan 1.3 device.

## Backend classes (`src/render/backends/vulkan/`)

Each class was ported call for call from its (now removed) Direct3D 11
counterpart over the context; the differences are the ones Vulkan imposes:

- **Render backend**: the swap chain and a D24S8 (else D32S8) back-buffer depth.
  VSync changes the present mode, so the swap chain is recreated on the next
  frame. `ReadPresentation` reads the acquired image during a frame.
- **Meshes**: static meshes upload into device-local buffers through the ring.
  Dynamic meshes write each update into a host-visible generation no
  submission still reads: the replaced one retires with the recording serial
  and is reused once complete (the rename of a Direct3D 11 discard map).
  Captured snapshots keep their generation alive.
- **Texture caches**: decoding uses the portable shared decoders (no WIC), so
  the backend builds on every platform. Levels upload through the ring; a level that
  breaks the halving chain ends the mip chain.
- **Stage renderer**: per-draw uniforms, bone palettes and actor normal
  matrices are ring ranges (identical consecutive constants reuse their range
  within a submission). Light clusters are host-visible texel buffers renamed
  like dynamic meshes.
- **Projected primitives**: occlusion queries come from pools of 256 with host
  reset, read without waiting.
- **GPU profiler**: timestamp pairs per pass in one pool per ring frame,
  converted with the device's timestamp period.

## Performance against Direct3D 11 (before its removal)

Crowd benchmark, Ricarten at night with 30 actors and the props, visible window,
GTX 1050 Ti (2026-10-22): every pass except the world costs the same on both
backends; the world pass is about 1.3 ms slower at 1080p (12.7 against 11.4 ms)
and 2.7 ms at 4K. That is about 7% of the per-pixel cost plus about 0.4 ms
fixed, with the SPIR-V optimized; the driver's code generation from SPIR-V,
not the API work, accounts for it. CPU time per frame is within 1 ms of
Direct3D 11. Rendering the world at 77% of the output (`RenderScale`, temporal
upscaling) brings the Vulkan world pass to 8.7 ms and the frame from 21.9 to
16.4 ms on the same view.

## Ray-traced sun shadows (`RayTracing`)

The device enables `VK_KHR_acceleration_structure`, `VK_KHR_ray_query` and
`VK_KHR_deferred_host_operations` whenever the GPU offers them with buffer
device addresses, a runtime-sized sampled-image array (descriptor indexing)
and vertex-stage stores; `DeviceInfo::rayQuery` reports it and
`Render::RayTracingSupported()` tells the graphics window. Enabling them
costs nothing, so the `RayTracing` key switches the feature at run time. A
GPU without them (the GTX 1050 Ti) keeps the raster cascades and greys the
option out.

`VulkanRayScene` holds one scene per frame in a slot no submission still
reads:

1. After the cascades, `ModernRenderSystem::CaptureRayScene` replays the same
   shadow casters (the far cascade's caster set) with the stage renderer in
   capture mode. Each caster range draws with `RayPoseVertex` or
   `RayPoseSkinnedVertex` (`shadow.vert`/`shadow_skinned.vert` with
   `PRISTON_RAY_POSE`, `ray_pose.glsl`) and rasterizer discard: the vertex
   shader writes the displaced (wind, water) and skinned vertex, relative to
   the shadow receiver origin, with its cutout UV and vertex alpha into the
   pose buffer, with the vertex's authored light packed for reflection hits.
   Each range keeps its base image (`ShadowCascadeReplay::colorTextures`).
   Nothing is rasterized.
2. `Build` copies the ranges' indices into the scene, builds one bottom-level
   structure with a geometry per range (opaque unless it is a cutout;
   `PREFER_FAST_BUILD`) and a top-level structure with one identity instance,
   and fills the scene texture array (descriptor set 1) with the cutouts'
   textures and samplers.
3. While a scene is built, world draws use `StageFragmentRayQuery`
   (`stage.frag` with `PRISTON_RAY_QUERY`, `ray_scene.glsl`): inside the
   cascades' coverage the sun visibility is one ray toward a point of the
   sun's disc chosen by per-pixel noise (temporal antialiasing integrates the
   penumbra), started two pixel footprints off the surface. Candidate hits on
   cutouts fetch the triangle's UVs and apply the alpha test of `shadow.frag`
   (`rayQueryConfirmIntersectionEXT`). The cascades' coverage, far fade,
   incidence and strength are unchanged; volumetric light still reads the
   cascades.
4. The ambient occlusion resolves after the shadow passes; with a scene it
   runs `AmbientOcclusionRayFragment`, four cosine-weighted rays per
   half-resolution texel against the same casters (see
   [ray-traced occlusion](../engine/lighting-and-shadows.md#screen-space-ambient-occlusion-and-contact-shadows)),
   and contact shadows are left to the traced sun ray.
5. Reflections of physically based surfaces trace the reflected ray through
   the scene (`ScreenReflection` in `screen_reflection.glsl`), reusing the
   previous resolved scene where the camera sees the hit and shading the hit
   otherwise (see
   [ray-traced reflections](../engine/lighting-and-shadows.md#screen-space-reflections)).

A frame whose casters do not fit the pose buffer keeps the raster shadows and
grows the buffer for the next frame. The test `ray-traced-shadows` compares
traced and raster shadows of an opaque caster and a half-transparent cutout,
and checks that traced occlusion darkens a floor under a ceiling the camera
clips (nearer than its near plane) while the screen-space occlusion cannot; it
skips on devices without ray queries. Linux's Mesa llvmpipe (lavapipe)
supports ray queries, so WSL runs it (software, slow); the path is validated
for speed only on RT hardware.

## Milestones

| Milestone | Content | State |
|---|---|---|
| M1 | Dependencies, presets, SPIR-V generation with remapped bindings and reflection, core layer, `vulkan-core` | Done |
| M2 | Render backend (swap chain contract), texture and UI caches, meshes, resource backend, UI renderer | Done |
| M3 | Stage renderer, directional and point shadows, projected primitives: the world | Done |
| M4 | HDR composition and the screen-space effects (camera depth, AO, TAA, motion blur, volumetric light, depth of field, probes), GPU timestamps | Done |
| M5 | Every render test on Vulkan, image parity with Direct3D 11, removal of Direct3D 11 and OpenGL | Done |
| M6 | Ray tracing: ray-traced sun shadows, ambient occlusion and reflections (below) | Done |

### Test policy

Render tests run on Vulkan through the generic render API: they drive the
`Modern*` types of `BackendTypes.h`, not backend internals, and read results
through `ReadPresentation` (the presented back buffer), `ReadSceneColor`,
`ReadDirectionalShadowDepth` (a cascade's depth) and
`CaptureNextComposition(true)` (the composed frame with the HUD).
`tests/RenderTestMain.h` (`RunRenderTest`) gives each test its window; on
Windows that is a hidden borderless Win32 window (`tests/RenderTestWindow.h`:
the swap chain takes the client size). A test returns 77 (skipped) when no
window or Vulkan 1.3 device is available. Tests that checked only Direct3D 11
or OpenGL internals (OpenGL object lifetime, Direct3D 11 swap-chain details,
the Direct3D 11 buffer `ByteWidth` bounds) were removed with those backends.
The backend itself is covered by two suites:

- `vulkan-core` (above): the core layer, programs, pipelines and the GPU
  profiler, offscreen.
- `vulkan-shadow-receivers` (`tests/VulkanShadowReceiverTests.cpp`): the
  shared shading checks (`tests/*Checks.h`: local, environment and soft shadow
  lighting, actor presentation, projected materials, post-process resources,
  point shadow receivers) in a fixture that draws into its own RGBA8 target
  outside the swap chain's frames with synthetic cascades and point atlas, with
  MSAA 8x and the rasterized-plane regressions.

Shadow composition, clip volumes, skinned visibility, UI submission, item image
alpha, stage uniform uploads, GPU diagnostics, world frame resources, ambient
occlusion, current-frame shadows, solar shadow replay and world replay barriers
run over the generic API. Porting the scene-level tests found that the
Direct3D 11 and Vulkan backends drew projected primitives and UI outside the
game's scissor rectangle; Vulkan clips both to it.

Image parity (crowd benchmark, Ricarten, 30 actors with props and lamps,
1920x1009, `RenderScale=100`, Direct3D 11 against Vulkan, 2026-10-22): the
composed image differs by 0.34 (day) and 0.11 (night) on average in 8-bit
luminance, with 0.11% and 0.003% of pixels beyond 8 steps; the scene before
the temporal resolve differs beyond 32 steps on 0.016% of pixels, at triangle
edges.
