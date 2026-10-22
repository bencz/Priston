# Vulkan backend

The Vulkan renderer replaces the Direct3D 11 and OpenGL backends once it reaches
parity: the full render test suite passes on it and its image evidence matches
Direct3D 11 within the tests' tolerances. Until then the three backends coexist,
selected at configure time (`PRISTON_RENDER_BACKEND=vulkan`, presets
`windows-vulkan` and `linux-vulkan`, vcpkg feature `vulkan`: Vulkan headers,
volk and the Vulkan Memory Allocator). Every `Modern*` type of `BackendTypes.h`
has a Vulkan class, so the client and the engine build and run on it; window
presentation exists only on Windows so far (`VK_KHR_win32_surface`).

## Shaders

Shaders stay single-source GLSL 4.50 (`src/render/shaders`). `PristonShaderCompiler
--backend vulkan` compiles every manifest entry with Vulkan semantics
(`PRISTON_VULKAN`, SPIR-V 1.6, Vulkan 1.3 environment) and keeps the SPIR-V:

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
    Optional: memory budget and the validation layer.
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
  - Descriptors are pushed (`vkCmdPushDescriptorSetKHR`). A binding a program
    reads but the caller left empty receives a zeroed 1x1 texture of the view
    type the shader declares (Direct3D 11 reads zero from an empty slot), a
    zeroed uniform buffer or an empty texel view.
  - Clears use `vkCmdClearAttachments`. Copies, resolves, mip blits, image and
    buffer uploads and readbacks transition their subresources the same way.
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
client size) and read the back buffer through `ReadPresentation`. Every test of
the Vulkan tree passes; the remaining M5 work ports the tests written against
one backend's classes (the `D3D11*` and OpenGL-only render tests) to Vulkan.
