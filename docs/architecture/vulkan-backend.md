# Vulkan backend

The Vulkan renderer replaces the Direct3D 11 and OpenGL backends once it reaches
parity: the full render test suite passes on it and its image evidence matches
Direct3D 11 within the tests' tolerances. Until then the three backends coexist,
selected at configure time (`PRISTON_RENDER_BACKEND=vulkan`, presets
`windows-vulkan` and `linux-vulkan`, vcpkg feature `vulkan`: Vulkan headers,
volk, the Vulkan Memory Allocator and SPIRV-Tools). Every `Modern*` type of `BackendTypes.h`
has a Vulkan class, so the client and the engine build and run on it; window
presentation exists only on Windows so far (`VK_KHR_win32_surface`).

## Shaders

Shaders stay single-source GLSL 4.50 (`src/render/shaders`). `PristonShaderCompiler
--backend vulkan` compiles every manifest entry with Vulkan semantics
(`PRISTON_VULKAN`, SPIR-V 1.6, Vulkan 1.3 environment), runs the SPIRV-Tools
performance passes over it (drivers receive the SPIR-V itself, as FXC optimizes
the Direct3D 11 DXBC; the world pass got about 0.2 ms faster at 1080p on a GTX
1050 Ti) and keeps it:

- GLSL and Direct3D give uniform blocks and textures separate binding
  namespaces; Vulkan does not. Uniform blocks keep their source bindings (0-3)
  and every texture binding is offset by `kVulkanTextureBindingBase` (8,
  `render/shared/CompiledShader.h`). The compiler patches the binding
  decoration's literal in the SPIR-V words (SPIRV-Cross
  `get_binary_offset_for_decoration`); glslang's binding shift does not apply to
  explicit bindings in Vulkan mode.
- `samplerBuffer` texel buffers (the light clusters) carry no sampler and become
  uniform texel buffers.
- SPIRV-Cross reflects each stage's descriptor bindings into a `ShaderBinding`
  table in the generated header (`CompiledShader::bindings`), with the view
  type a sampler expects (2D, 2D array, cube, 3D); a program's push
  descriptor set layout is the union of its two stages.
- A sampler array is one binding with one element per entry: the material
  stages `uTexture[8]` of the stage and projected programs are elements 0-7
  of binding 8, the shadow cascades `uShadowMap[3]` elements of binding 16.
  Direct3D 11 spreads the same arrays over consecutive registers.
- `PRISTON_VERTEX_INDEX` names `gl_VertexIndex` under Vulkan, `gl_VertexID`
  otherwise.

Vulkan follows the Direct3D conventions the shaders are written for: clip depth
in [0, 1], top-left window and texture origins and downward screen derivatives.
The viewport is flipped (negative height) so that clip y points up.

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
    otherwise immediate (tearing) or mailbox.
  - Outside a frame, commands record into a transient command buffer that
    `Flush` submits and waits for. A flush inside a frame (readbacks) consumes
    the acquire semaphore once and keeps the bound state and the frame's
    uploads.
- **Image**: one image, its default view (cube, array or 2D over every mip and
  layer) and lazily created single-subresource views. Each mip and layer keeps
  the layout, stages and accesses it was last used with.
- **Context**: the binding model of a Direct3D 11 immediate context.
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
    as Direct3D 11 does without independent blending.
  - The dynamic state covers viewport, scissor, cull, front face, topology,
    depth test/write/compare and bias.
  - A draw records only what changed since the previous one in the command
    buffer: the pipeline, each dynamic state, vertex and index buffers and the
    descriptor bindings set since their last push (a new pipeline layout pushes
    them all). Preparing ~3,200 draws went from 13 ms to 1.9 ms of CPU per frame.
  - Descriptors are pushed (`vkCmdPushDescriptorSetKHR`). A binding a program
    reads but the caller left empty receives a zeroed 1x1 texture of the view
    type the shader declares (Direct3D 11 reads zero from an empty slot), a
    zeroed uniform buffer or an empty texel view.
  - Clears use `vkCmdClearAttachments`. Copies, resolves, mip blits (every
    layer of a mip in one blit), image and buffer uploads and readbacks
    transition their subresources the same way.
  - A sequence of independent passes rendering the mips and layers of one
    image (the environment probe's filter) transitions the whole image once
    (`TransitionForRendering`); each subresource's first rendering then needs
    no barrier. Per-pass barriers made that filter 1.07 ms instead of 0.26 ms
    on a GTX 1050 Ti.
- **Pipelines** are cached per program, blend state, attachment formats, sample
  count and alpha-to-coverage; everything else is dynamic.

`vulkan-core` (`tests/VulkanCoreTests.cpp`) checks, offscreen:

- a clear and its readback;
- a draw with the real UI program, which proves the flipped viewport keeps the
  Direct3D orientation;
- a sampled texture uploaded through the ring;
- alpha blending;
- a blit mip chain;
- program creation for every manifest pair;
- a driver-compiled pipeline for every full-screen program.

## Backend classes (`src/render/backends/vulkan/`)

Each class ports its Direct3D 11 counterpart call for call over the context;
the differences are the ones Vulkan imposes:

- **Render backend**: the swap chain and a D24S8 (else D32S8) back-buffer depth.
  VSync changes the present mode, so the swap chain is recreated on the next
  frame. `ReadPresentation` reads the acquired image during a frame.
- **Meshes**: static meshes upload into device-local buffers through the ring.
  Dynamic meshes write each update into a host-visible generation no
  submission still reads: the replaced one retires with the recording serial
  and is reused once complete (the rename of a Direct3D 11 discard map).
  Captured snapshots keep their generation alive.
- **Texture caches**: decoding is shared with OpenGL (no WIC), so the backend
  builds on every platform. Levels upload through the ring; a level that
  breaks the halving chain ends the mip chain.
- **Stage renderer**: per-draw uniforms, bone palettes and actor normal
  matrices are ring ranges (identical consecutive constants reuse their range
  within a submission). Light clusters are host-visible texel buffers renamed
  like dynamic meshes.
- **Projected primitives**: occlusion queries come from pools of 256 with host
  reset, read without waiting.
- **GPU profiler**: timestamp pairs per pass in one pool per ring frame,
  converted with the device's timestamp period.

It returns 77 without a Vulkan 1.3 device.

## Performance against Direct3D 11

Crowd benchmark, Ricarten at night with 30 actors and the props, visible window,
GTX 1050 Ti (2026-10-22): every pass except the world costs the same on both
backends; the world pass is about 1.3 ms slower at 1080p (12.7 against 11.4 ms)
and 2.7 ms at 4K. That is about 7% of the per-pixel cost plus about 0.4 ms
fixed, with the SPIR-V optimized; the driver's code generation from SPIR-V,
not the API work, accounts for it. CPU time per frame is within 1 ms of
Direct3D 11. Rendering the world at 77% of the output (`RenderScale`, temporal
upscaling) brings the Vulkan world pass to 8.7 ms and the frame from 21.9 to
16.4 ms on the same view.

## Milestones

| Milestone | Content | State |
|---|---|---|
| M1 | Dependencies, presets, SPIR-V generation with remapped bindings and reflection, core layer, `vulkan-core` | Done |
| M2 | Render backend (swap chain contract), texture and UI caches, meshes, resource backend, UI renderer | Done |
| M3 | Stage renderer, directional and point shadows, projected primitives: the world | Done |
| M4 | HDR composition and the screen-space effects (camera depth, AO, TAA, motion blur, volumetric light, depth of field, probes), GPU timestamps | Done |
| M5 | Every render test on Vulkan, image parity with Direct3D 11; then ray tracing and removal of Direct3D 11 and OpenGL | In progress |

Render tests shared by the backends open a hidden borderless Win32 window on
Direct3D 11 and Vulkan (`tests/RenderTestWindow.h`: the swap chain takes the
client size) and read the back buffer through `ReadPresentation`;
`tests/RenderTestMain.h` (`RunRenderTest`) gives a test that window, or an SDL
OpenGL 4.6 context on OpenGL, so one source runs on every backend. Every test of
the Vulkan tree passes. The scene-level tests that were OpenGL-only (ambient
occlusion, current-frame shadows, solar shadow replay, world replay barriers)
now use it and read through the generic API: `ReadSceneColor`,
`ReadDirectionalShadowDepth` (a cascade's depth) and
`CaptureNextComposition(true)` (the composed frame with the HUD). Porting them
found that Direct3D 11 and Vulkan drew projected primitives and UI outside the
game's scissor rectangle; both now clip to it like OpenGL, whose scissor is
global state. Tests that check one backend's internals (OpenGL object lifetime,
Direct3D 11 swap-chain details) leave with that backend.

The shared shading checks (`tests/*Checks.h`: local, environment and soft
shadow lighting, actor presentation, projected materials, post-process
resources, point shadow receivers) run on Vulkan through
`tests/VulkanShadowReceiverTests.cpp`, a fixture that draws into its own RGBA8
target outside the swap chain's frames with synthetic cascades and point atlas,
with MSAA 8x and the rasterized-plane regressions. Shadow composition, clip
volumes, skinned visibility, UI submission (with the Direct3D 11 UI and texture
update cases), item image alpha, stage uniform uploads, GPU diagnostics and
world frame resources were rewritten over the generic API and run on every
backend.

Image parity (crowd benchmark, Ricarten, 30 actors with props and lamps,
1920x1009, `RenderScale=100`, Direct3D 11 against Vulkan, 2026-10-22): the
composed image differs by 0.34 (day) and 0.11 (night) on average in 8-bit
luminance, with 0.11% and 0.003% of pixels beyond 8 steps; the scene before
the temporal resolve differs beyond 32 steps on 0.016% of pixels, at triangle
edges.
