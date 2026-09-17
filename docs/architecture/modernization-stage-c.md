# Stage C: render domains and frame ownership

Stage B was accepted through gameplay testing, fast-forwarded to `main` at
`930a2ea`, and pushed. Work continues on `modernization/stage-c-render-domains`.
This document records **C1, the first structural increment**. Subsequent work adds
[C2 shadow resource ownership](modernization-stage-c2.md),
[C3 world capture](modernization-stage-c3.md) and
[C4 ordered scene commands](modernization-stage-c4.md), followed by
[C5 deferred visibility probes](modernization-stage-c5.md) and
[C6 current-frame shadows at world completion](modernization-stage-c6.md).
C6 retains a previous-map fallback after early scene execution. Arbitrary frame
scheduling and measured performance tuning remain; these increments do not
establish the 144 FPS acceptance target.

## Physical organization delivered in C1

The old `src/engine` rendering sources now live in their actual domains:

```text
src/
  core/
    CpuFeatures.{h,cpp}
    diagnostics/Log.{h,cpp}
  assets/textures/ImageDecode.{h,cpp}
  render/
    scene/        RenderSystem, RenderMesh, RenderMath, ProjectedPrimitive
    passes/       WorldPass, DirectionalShadowPass, PresentationPass, filter settings
    materials/    MaterialDescriptor and backend-neutral material enums
    resources/    checked buffer sizes and capture image encoding
    profiling/    frame metrics and CPU/GPU timing contracts
    backends/
      BackendTypes.h
      RenderBackend.h
      opengl/
      d3d11/
    shaders/
      glsl/       15 source fragments
      hlsl/       6 source fragments
  presentation/ui/
    UiBitmapFont, UiDrawList, UiSprite
  compat/render/
    GameRenderDevice, GameFilterEffect
```

The folders contain moved production code; empty placeholder domains were not
created. `GameRenderDevice` remains the compatibility bridge for legacy callers.
Its placement makes the remaining dependency explicit; it does not claim that
DX7/8 compatibility has already been retired. Other game, asset codec, networking
and persistence sources migrate alongside their respective work and validation.
The original client/server conditional selection remains intact.

The 985-line `RenderTypes.h` was replaced by `scene/RenderSystem.h` and four
implementation units. Lifecycle/composition, world submission, directional
shadows and UI/projected presentation have separate implementations. The backend
aliases live in `backends/BackendTypes.h`. All 40 original method bodies, including
both mesh overloads and the three remaining inline accessors, were compared
against the approved header; none changed beyond whitespace. Member layout,
default arguments, cascade parameters, draw ordering and math were preserved.

Logging was previously compiled from locally present files under `engine/Log`,
but the repository's generic `Log/` ignore rule excluded those sources from Git.
They are now tracked in `core/diagnostics` with their existing implementation.

## Build and shader contracts

`src/core/CMakeLists.txt` and `src/render/CMakeLists.txt` retain the existing
`PristonEngineCore` and `PristonEngine` targets. The recursive legacy game source
glob excludes these library-owned domains to avoid duplicate compilation and
accidental `_W_SERVER` variants of engine code. The client still has 136 compile
entries and the server 137. Across all targets, the database grows from 353 to
358 entries: four extracted engine implementations and one graphics test.

[stage-c-source-moves.json](stage-c-source-moves.json) maps all 36 relocated C++
source paths, including backend files inactive in a particular configuration.
`tools/check_source_migration.py` compares two compile databases using the active
subset of that map and explicit `--allow-new` paths. It rejects missing sources,
duplicate-count changes, target reassignment and changed compiler definitions.
The Linux comparison passed with no unexpected differences. This compares source
membership and definitions, not every compiler option or every runtime behavior.

Shaders are plain source files, embedded by `cmake/EmbedRenderShaders.cmake` into
a generated C++ header. They are **not loaded from the working directory**. The
build watches shader source edits, preserves exact source bytes, rejects duplicate
identifiers/raw-string delimiter collisions, and only updates the generated
compiler input when its content changes. `.gitattributes` keeps shader line endings
LF on Windows as well. Existing GLSL fragment composition, shader versions,
entry points and compiler flags remain unchanged.

[The extraction manifest](../reviews/render-shader-extraction-manifest.json)
records each old symbol, destination, length and SHA-256 at approved commit
`930a2ea`. All 21 original runtime literals were independently decoded from that
commit and compared byte for byte with the source files and generated arrays.
The manifest is historical migration evidence, not a prohibition on later
intentional shader improvements. `shader-embedding` verifies current source-to-build
equality without freezing future shader changes.

## Frame ownership work that follows C1

The current runtime order remains immediate world rendering, shadow-map updates,
post composition, UI, Present. World rendering therefore samples the previously
completed shadow maps. Moving the shadow update call alone cannot fix this: the
caster submissions are collected as world draws execute.

The next increment must make captured draws independent of mutable game-side
and resource-cache state before changing this ordering:

1. Capture shader constants, lights, world anchor, render time and all presentation
   flags by value. Skinned draws require both palette and bone-lighting snapshots.
2. Retain immutable geometry/material versions or pin their resources until replay
   ends. Current cache release callbacks can invalidate raw submission pointers;
   dynamic meshes and batch textures can change between two draws in one frame.
3. Preserve compatibility barriers: UI flushes, clear-depth, scissor, portraits and
   immediate projected effects must not be silently reordered across queued world
   work. `EndScene` is not the presentation boundary; `Flip` ends the modern frame.
4. Add replay mutation/lifetime/barrier tests, then compare actual game scenes
   before moving shadows ahead of the captured world pass. Update timing labels
   only when the executed pass order changes.

No unused replay abstraction was added as a substitute for integrating those
ownership requirements. SIMD dispatch, networking, simulation cadence, disk/wire
layouts, combat and other game rules are unchanged by C1.

## Validation and limits

- Release client/server build succeeds after migration.
- CTest: 18/18 pass with `SDL_VIDEODRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1`,
  including the existing memory/binary-boundary tests, the source migration checker,
  shader embedding and both GPU functional fixtures.
- The new hidden 64×64 graphics fixture initializes all production GL shader
  families, exercises cascade framebuffer restoration, post composition and UI,
  checks pixels and GL errors, and optionally writes RGBA output. Its before/after
  images are byte-identical: SHA-256
  `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.
- MinGW x64 syntax checks pass for all four extracted implementation units and
  all four D3D11 shader-consuming renderer units. Shader/layout static assertions
  remain active. This does not replace compiling HLSL and running D3D11 on Windows.
- No fullscreen client was launched. Software Mesa validates the small fixture;
  it does not establish hardware performance, full-scene parity, MSAA 8x quality
  or the required 1% low of 144 FPS with 100 actors.

Local validation logs: `/tmp/priston-stage-c-build-final.log`,
`/tmp/priston-stage-c-tests-final.log`, `/tmp/priston-stage-c-windows.log`, and
`/tmp/priston-stage-c-migration-report.json`. Baseline fixture artifacts are in
`/tmp/priston-stage-c-baseline`. These temporary files are not release assets.
