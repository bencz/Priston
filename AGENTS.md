# AGENTS.md

## Working agreement

Complete the requested change within the existing architecture. Success means
the requested behavior or organization is delivered, existing contracts are
preserved unless explicitly changed, and validation supports the result.
Reusing the correct implementation and placing code with its existing owner
are part of correctness in this repository.

Read documentation according to the subsystem and risk involved. Use the
navigation table below and `docs/README.md` as lookup aids; a small local edit
does not require reading every reference or mapping the entire repository.

## Reuse, ownership and local patterns

- Before introducing behavior, look for its existing implementation, related
  helpers and call sites. Search by domain concepts as well as symbols; legacy
  spelling, aliases and backend-independent names can hide an existing path.
  Read plausible matches before deciding to add another implementation.
- Prefer using or extending the current owner when its contracts fit. If reuse
  would violate role, lifetime, threading, encoding or dependency boundaries,
  explain that concrete mismatch and use the smallest compatible alternative.
  Similar-looking code alone does not justify merging distinct responsibilities.
- For a non-trivial implementation, identify a representative existing example
  in the affected subsystem. Match its naming, file organization, interface
  style, error handling and ownership conventions. If several patterns coexist,
  follow the one used by the relevant active call path, subject to the explicit
  contracts in this file. Do not propagate a known bug merely for consistency.
- Choose locations by responsibility, callers and existing dependency direction.
  The navigation table is a starting point, not proof of ownership, reachability
  or target membership. Confirm paths in the current checkout.
- Extend an existing file when it already owns the responsibility. A new file
  is appropriate for a cohesive extraction or new responsibility that fits the
  established module layout. Do not create another owner for behavior already
  implemented elsewhere, or introduce a generic utilities folder to avoid
  deciding which subsystem owns the code.
- A new directory, manager, service, wrapper, compatibility layer or dependency
  needs a concrete requirement that the current structure cannot satisfy.
  For structural changes, briefly name the existing owner, the pattern being
  followed and why any new boundary is necessary in the plan or progress update.
  This is an explanation, not a request for routine approval.
- Preserve the project's C++17 baseline and local conventions. Modernization,
  mass renaming, formatting and cleanup outside the requested scope belong in
  separate work. Do not rewrite neighboring code simply because it is old.

## Scope and execution

- **HARD RULE: always keep the agent temporary directory clean.** This means
  `%LOCALAPPDATA%\Temp\claude` (`AppData/Local/Temp/claude`) on Windows, and
  `$TMPDIR/claude` or `/tmp/claude` on Linux and macOS. Delete the following
  as soon as they are no longer needed, not only when the task ends:
  - scratch files, captures, screenshots and traces;
  - frame-metric CSVs and benchmark outputs;
  - copied executables, scripts and build logs.

  When a task ends, the session's directory is left empty. Never leave
  measurement artifacts behind for a later session. Tests clean their own
  temporary files.
- Inspect the working tree before editing and preserve unrelated user changes.
  Do not reset, overwrite or remove changes you did not make to obtain a clean
  baseline. Distinguish existing failures from failures introduced by this task.
- For work spanning multiple files or responsibilities, maintain a concise plan
  with the intended outcome, affected owners, preserved contracts and relevant
  validation. Ground structural decisions in actual paths and symbols.
- Carry forward the user's corrections and the decisions already accepted.
  If source evidence invalidates a decision, state what changed and adjust the
  plan before proceeding. Do not silently replace the agreed architecture.
- Work in coherent increments. At each meaningful boundary, compare the
  accumulated diff with the intended scope and inspect new symbols, files and
  dependencies for duplication or misplaced responsibility. A boundary should
  follow a responsibility or buildable extraction, not an arbitrary file count.
- Continue through implementation, integration and fixes caused by the change
  until the completion criteria below are met. Routine edits and applicable
  local build/test work within the authorized task do not need repeated approval.
  Respect environment permissions and inspect test configuration before using
  anything that could access live databases, accounts or services.
- Resolve ordinary implementation choices from repository evidence. Ask only
  when an unresolved choice materially changes scope or a required contract and
  the request does not settle it. Continue independent work while it is unresolved.
- Keep optional findings separate from required fixes. An unrelated defect or
  documentation gap is not permission to broaden the implementation.
- For long tasks, retain the goal, decisions, current increment, relevant paths,
  validation results and remaining blockers in the available task state. If a
  local note is necessary, use an ignored workspace location, never `docs`.
  After a context reset or handoff, reconcile that state with the current diff
  and source before editing; do not recreate work from a remembered outline.

## Gameplay preservation and rendering boundaries

Gameplay, game rules and game logic must remain unchanged unless the user
explicitly requests the specific behavioral change. General requests to optimize,
modernize, refactor, remove legacy code, improve visual quality or fix rendering
do not authorize gameplay changes. An explicit gameplay request authorizes only
that change; preserve all other contracts. Do not silently fix an unrelated
gameplay defect discovered during engine work: report it separately.

- Protect combat and damage rules, attack/skill events, cooldowns, animation
  event timing, effect spawning/lifetimes, movement/collision, targeting,
  actor state transitions, inventory/equipment and progression. Preserve NPC
  interaction, shop opening, purchases, trade and their ordering/validation.
  Keep packet generation, server authority and the existing synchronization of
  server-controlled world time, sky and weather. Faster rendering must not
  accelerate, delay, duplicate or suppress simulation events or requests.
- Classify responsibility by actual callers and side effects, not filenames,
  directories or names such as `Draw`, `Render` or `Main`. Rendering and effect
  routines can publish attachment/socket positions, selection bounds, portrait
  state or other values consumed by later gameplay/UI updates. Some effect
  updates also send skill or item-processing requests. Trace these producers
  and consumers before moving, caching, batching or eliminating their work.
- Rendering algorithms, shaders, GPU data layout, material processing and
  submission architecture may be replaced within the requested rendering scope.
  Keeping an implementation merely because it is legacy is not a requirement.
  Preserve gameplay-facing results and their publication order independently
  of GPU execution. Review intentional visual changes explicitly; performance
  comparisons alone do not establish visual or gameplay correctness.
- GPU culling, visibility, frame pacing, asynchronous loading and render jobs
  must not decide whether a gameplay update runs. Preserve simulation clocks,
  event count/order, random-number consumption that affects game state and
  required data lifetimes. Reusing a render result or skipping an invisible draw
  must not skip its required CPU-side publications. Loading/residency changes
  must preserve map activation, collision readiness and lazy-load dependencies;
  do not introduce eager gameplay activation or partially published state.
- Before changing a coupled path, identify its inputs, outputs, mutations,
  callers, consumers, units, ordering and lifetime assumptions. Inspect the
  relevant client and `_W_SERVER` branches and active build membership. Record
  the contracts at risk in the task plan, and keep simulation mutations with
  their existing owner unless an explicitly requested change requires otherwise.
- After every meaningful implementation increment, and immediately after every
  bulk edit, review all changed hunks against the pre-change implementation and
  relevant surrounding control flow. Verify eligibility conditions, early exits,
  arithmetic/conversions, event order, state publication, loading rules and
  both role branches. Use Git history or the original implementation when the
  current diff does not explain a dependency. Do not continue layering changes
  over an unreviewed bulk transformation.
- Validate affected contracts with existing tests and focused runtime or
  differential checks where appropriate; add tests only when they provide
  meaningful coverage. Builds, screenshots, FPS gains and text searches alone
  do not prove unchanged gameplay. Correct unintended changes introduced by
  the task before completion, and state any unverified contract or unavailable
  validation without claiming full equivalence.

## File extraction and repository reorganization

Apply this section when moving code, splitting files or changing directory
layout. A request to organize code authorizes the necessary extractions and
build/reference updates within that scope, while preserving runtime behavior.

- Define a cohesive responsibility for each extraction and use the established
  domain hierarchy. Directory symmetry or shorter files alone are not sufficient
  reasons to separate code that shares invariants and lifetime.
- Identify the declarations, definitions, callers, shared state and build targets
  affected by a move. Keep one authoritative implementation of the responsibility;
  remove the old definition when moving it rather than leaving a second path.
- Separate mechanical moves from intentional semantic changes into reviewable
  increments. Preserve public signatures, serialization, arithmetic, side effects
  and control flow unless their change is explicitly part of the task.
- Inspect translation-unit dependencies: `static` and anonymous-namespace state,
  macros, conditional compilation, include ordering, initialization/destruction
  order, inline/template definitions and linkage. A move must not duplicate
  state, change symbol visibility or create multiple definitions inadvertently.
- Use the smallest interface that preserves encapsulation. Do not solve an
  extraction by scattering `extern` declarations, exposing private state,
  introducing dependency cycles or including implementation `.cpp` files.
  If a safe split requires a wider interface redesign, make that dependency
  explicit before expanding the change.
- Update affected source lists, include paths, registrations, tests, scripts and
  documentation references in the same change. Preserve which targets compile
  each source and the relevant `_W_SERVER` and renderer branches.
- Diagnose compilation failures at the dependency or build-membership boundary.
  Do not make the build pass by dropping required sources, disabling a target,
  suppressing the error, adding a duplicate helper or replacing behavior with a
  stub. A successful build alone does not establish behavioral equivalence.

## What this project is

Priston Tale Classic is a C++17 client/server MMORPG codebase. The current CMake
build requires a **64-bit toolchain** and produces PristonClient and PristonServer,
with runtime output under bin/Client and bin/Server. Gameplay source membership
is shared; _W_SERVER selects server branches. Domain directory names do not
determine which executable compiles a file.

The renderer is Vulkan (1.3) on Windows and Linux; it is the only backend
(`src/render/backends/vulkan`, mapped by `src/render/backends/BackendTypes.h`).
The former Direct3D 11 and OpenGL backends were removed after Vulkan reached
parity; there is no renderer-selection option or definition.
The game rendering bridge uses native typed contracts, with no DX7/8/9 state,
FVF or DirectDraw surface emulation. Preserve frozen material codes only at the
asset decoding boundary; do not reintroduce obsolete graphics SDK interfaces.
Some gameplay function names still contain D3D but are backend independent.
Server persistence uses SQLite or PostgreSQL;
character save files remain a separate persistence boundary.

## Essential contracts before editing

| Contract | Required interpretation |
| --- | --- |
| 64-bit runtime, fixed legacy formats | Inspect explicit serializers and FILE32 layouts. Never infer disk/wire width from a native pointer, long, time_t, or sizeof of a runtime class. |
| One source, two roles | Inspect CMakeLists.txt, src/CMakeLists.txt, cmake/GameSources.cmake and preprocessor branches. _W_SERVER is a target definition. |
| Server authority | Validate client requests on the server. Existing checks are not proof that every path is secure or that every client field is recomputed. |
| Text encoding | Preserve existing source/data bytes and regional keyword aliases. Legacy files may use Korean multibyte encodings; do not transcode entire files incidentally. Not all data is text: SPC, SPP, INX and model files are binary. |
| Fixed-point units | fONE=256 and FLOATNS=8 describe world fixed-point units. Animation float positions, fixed matrices, angles and timestamps have distinct units. |
| Asset ABI | smFileFormat.h defines frozen disk structures. ModelIndex.cpp supports original and extended INX layouts. Native runtime structs are not interchangeable with these records. |
| Network protocol | smPacket.h is the main declaration source, not the only one. Inspect record.h, AreaServer.h and both send/receive implementations as needed. |
| ActionPattern | Exact integer role discriminator, not a flags bitmask. Inspect the relevant actor dispatch before changing behavior. |
| Working directory | Runtime paths are generally relative to bin/Client or bin/Server. Build output alone does not supply assets or configuration. |

## Critical conventions for this codebase

1. Read both role branches and callers before changing shared gameplay. Check
   target membership separately from whether a function is invoked at runtime.
2. Keep server authorization, range validation and session identity checks at
   receive boundaries; client-side UI restrictions are not authorization.
3. Use symbolic smTRANSCODE names. Equal numeric values require inspection of
   conditional definitions and dispatch context; the compiler does not silently
   resolve duplicate switch cases for you.
4. Preserve encoding in existing source and assets. Do not impose a blanket ban
   on wide platform APIs, or silently convert legacy byte-string protocol fields.
5. Keep coordinate, angle, animation-frame and elapsed-time units explicit.
   Legacy 70 Hz logic often uses integer 1000/70 timing; it is distinct from
   presentation pacing and does not imply every loop runs at exactly 70 Hz.
6. Treat binary assets as versioned formats. Update readers, writers, validation,
   fixtures and documentation together; do not rely on removed converters/viewers.
7. Inspect ActionPattern-based actor dispatch and state transitions rather than
   assuming every smCHAR instance is a player.
8. Packet obfuscation is not authenticated encryption. Read both transport
   framing and handler validation before changing cipher or size fields.
9. Runtime smCHAR_INFO contains pointer-bearing state. LegacyRecordData converts
   character-save records explicitly; other direct packet uses must be reviewed
   individually. A corrected save codec does not prove every packet is ABI-safe.
10. Preserve ownership and shutdown ordering. Render snapshots may outlive their
    gameplay/cache source; asynchronous database callbacks must resolve the
    current session rather than blindly dereference a captured player pointer.
11. Treat test results, documentation and lexical inventories as different kinds
    of evidence. A file listing is not a semantic review or a runtime reachability
    proof.

## Runtime configuration

Environment variables are not a configuration mechanism in this project.

- Never add `getenv`, `std::getenv`, `SDL_getenv` or process-environment reads to
  configure rendering, the engine, gameplay, the server, tools or tests. Hidden
  switches accumulate until nobody knows which ones exist or what they enable.
- Every client runtime option (quality presets, VSync, frame-rate limit,
  anti-aliasing, shadows, screen-space effects, tone mapping, diagnostics) is
  declared once in the central registry `src/render/settings/GraphicsSettings.h`
  (`GraphicsSettings`, `DeveloperSettings`), persisted in `bin/Client/ptReg.rgx`
  and documented in `docs/data/ini-and-config.md`. Options a
  player may change are also exposed in the in-game graphics options. Server
  options belong in `bin/Server/hotuk_server.ini`.
- Tools, benchmarks and tests take explicit command-line arguments
  (`tests/TestArguments.h`; for example `--evidence`, `--set Key=Value`) or set
  values through the registry API. They never depend on the caller's environment.
- No `PRISTON_*` runtime variable remains; do not add new ones.
- Only build-environment variables consumed by the toolchain (`VCPKG_ROOT`) are
  exempt.

## Validation and completion

Select validation from the changed behavior and affected build configuration.
Use the commands below as entry points and confirm them against current presets
and test registration. For shared sources, identify both client and server impact;
for renderer or persistence changes, identify the affected backend variants.
Run the applicable checks available in the environment and state any gaps.

- Exercise the changed contract or bug using existing tests where possible.
  Add a focused regression test when it provides meaningful behavioral coverage.
  Pure file moves generally call for affected builds, existing tests and semantic
  diff review, not tests that merely assert filenames or mirror the implementation.
- Investigate failures introduced by the change and rerun affected checks after
  fixing them. Repeat or broaden validation only for a concrete remaining risk,
  a changed input or a repository-required gate. Do not weaken checks to pass.
- Review the complete diff, including newly created files, for duplicate behavior,
  misplaced ownership, stale references, accidental encoding changes and unrelated
  edits. For an extraction, compare old and new definitions and their state/lifetime
  dependencies, not only the resulting folder tree.
- Apply the gameplay-preservation review above before declaring implementation
  complete. For coupled engine/game paths, report which contracts were checked,
  the supporting evidence and any remaining gaps. Identify any intentional
  gameplay change and the explicit user request that authorizes it.
- Tests, source inspection and documentation establish different facts. Do not
  claim that compilation proves compatibility, that a text search proves a path
  unreachable, or that an excluded test passed.

An implementation is complete when the requested result is integrated into the
intended call paths and build targets, required documentation is current, the
diff stays within scope, and applicable validation has passed. If a check is
blocked, report the exact limitation and remaining risk; do not present the
result as fully validated. Finish all unblocked work before handing it back.

The final response should briefly describe the result, meaningful structural
choices, checks actually run and unresolved limitations. Do not stop at a plan
or first draft when implementation was requested. For a planning-only request,
deliver the grounded plan without editing the implementation.

## How to build

Use the root README and current CMake presets, not removed Visual Studio projects.

```sh
cmake --preset linux-vulkan
cmake --build --preset linux-vulkan
ctest --test-dir build/linux-vulkan --output-on-failure
```

Every preset loads the vcpkg toolchain from VCPKG_ROOT. On Linux vcpkg installs
only basisu, meshoptimizer, MikkTSpace, zstd, glslang, SPIRV-Tools,
SPIRV-Cross, Vulkan-Headers, volk and Vulkan Memory Allocator; the other
dependencies (including FreeType) come from system packages (see README.md for
the Debian/Ubuntu list). The presets are windows-vulkan (Visual Studio, x64,
Release), linux-vulkan (Ninja), linux-scalar (linux-vulkan without the optional
x86 SIMD paths) and the server-only server-sqlite and server-postgresql; there
is no macOS preset. On Linux the SDL host creates a Vulkan window and VulkanCore
creates the surface through SDL (docs/architecture/vulkan-backend.md). Linux
builds are compile-checked (WSL Debian); runtime validation on real Linux
hardware is the user's, so do not claim Linux runtime behaviour as verified.
The checked-in Windows build helper is:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1 -Test
```

Run binaries from their asset directories. Read CMake test registration before
claiming a test ran: platform guards, optional targets and missing runtime fixtures
can exclude tests. There are configure/build presets, not CTest test presets.
Render tests run on Vulkan through the generic render API (`Modern*` types,
`RunRenderTest`); `vulkan-core` and `vulkan-shadow-receivers` cover the backend
itself. A render test returns 77 (skipped) without a window or Vulkan 1.3
device; a skip is not a pass.

## Documentation purpose

**`docs` is project documentation, not a work diary.** This rule applies to all
agents and all work in this repository.

- Document the project's architecture, current behavior, APIs, file formats,
  dependencies, build/setup procedures and operating contracts.
- Do not create or update documentation merely because a commit was made or a
  task was completed.
- Do not put conversation summaries, user feedback, session chronology,
  before/after implementation reports, commit summaries, test-run reports or
  ad hoc profiling logs in `docs`.
- Explain changes and validation in commit messages or PR descriptions. Keep
  temporary investigation artifacts in ignored workspace directories.
- Update documentation only when project knowledge needs to be added or
  corrected. Prefer the existing document for the relevant subsystem; describe
  the resulting system directly, without narrating the work that produced it.
- Do not replace removed work diaries with new reports about the cleanup.

## Documentation maintenance

Apply these requirements to the subsystems and contracts affected by the task.
A documentation-only task follows its explicitly requested scope.

- For changes to behavior, architecture or contracts, read the relevant
  subsystem reference before editing. A spelling or formatting correction does
  not require unrelated subsystem research.
- In the **same change**, update documentation whenever behavior, architecture,
  APIs, ownership, threading, configuration, dependencies, build/setup, file
  formats, database schemas, protocol fields or operating contracts change.
  Do not defer required updates to an unspecified future task.
- Documentation prose must be **English** and written as a detailed technical
  reference usable by LLM agents. Preserve literal identifiers, byte encodings
  and data tokens when translation would change their meaning.
- **Preserve technical depth. Do not replace detailed documentation with
  summaries.** Keep and verify field tables, byte offsets, sizes, signedness,
  units, formulas, algorithms, state transitions, examples, edge cases and
  failure behavior. Correct obsolete details in place and fill gaps needed to
  explain the affected behavior or contract.
- A shorter replacement, source-code dump, generated inventory or link to an
  implementation is not a substitute for an existing technical explanation.
  Navigation summaries may supplement, never replace, subsystem references.
- Remove a technical statement only when source evidence establishes it is
  wrong, obsolete or genuinely duplicated with equivalent detail retained at
  a clearly linked canonical location. Do not delete entire sections merely
  because some statements in them need correction.
- For binary formats and protocols, document reader and writer independently:
  field order/width/offset, byte order, packing, version/signature, length/count
  bounds, encoding, units, optional fields, compatibility, validation, failure
  effects and ownership. Separate native memory layout from serialized layout.
- For APIs and subsystems, document entry points, callers, inputs/outputs,
  invariants, lifecycle, concurrency, dependencies and failure semantics.
- Confirm claims in the current implementation and active build configuration.
  Distinguish compiled, invoked, optional, disabled and retained legacy code.
  Mark uncertainty explicitly; do not turn assumptions into guarantees.
- Review the documentation diff for lost technical content as well as stale
  claims. Check referenced paths and links. Tests and generated checks support
  this review; they do not replace it or prove complete semantic coverage.
- Preserve unrelated user changes. Do not perform a broad documentation cleanup,
  relocation or deletion as a side effect of updating a subsystem.
- Resolve contradictions relevant to the changed behavior before claiming that
  behavior is documented. If evidence is unavailable, state the uncertainty.
  Report unrelated gaps separately; do not expand the task into a documentation
  audit unless that audit was requested.

## Subsystem navigation

Use these references for the task at hand. Verify paths against the checkout;
this map does not establish runtime reachability or architectural ownership.
The full documentation index is [docs/README.md](docs/README.md).

| Subsystem | Key paths | Detailed doc |
|---|---|---|
| Build system | `CMakeLists.txt`, `CMakePresets.json`, `cmake/GameSources.cmake` | [docs/architecture/01-build-and-project-structure.md](docs/architecture/01-build-and-project-structure.md) |
| Client/server split | `src/app/config/NetType.h`, `src/Language/language.h`, `src/app/WinMain.cpp` | [docs/architecture/02-client-server-split.md](docs/architecture/02-client-server-split.md) |
| 3D engine | `src/smLib3d/` | [docs/engine/smlib3d-overview.md](docs/engine/smlib3d-overview.md) |
| Binary model format | `src/smLib3d/src/ImportVersion1.cpp`, `src/smLib3d/src/Binary.cpp`, `src/smLib3d/include/smLib3d/Asset.h`, `docs/engine/smd-smb-format.md`, `docs/engine/render-device-and-states.md` | [docs/engine/smd-smb-format.md](docs/engine/smd-smb-format.md) |
| Native SMD/SMB 2.00 codec, streams and importer preparation (weld, MikkTSpace, material pruning) | `src/smLib3d/src/Binary.cpp`, `src/smLib3d/src/Schema.h`, `src/smLib3d/src/MeshPreparation.cpp`, `src/smLib3d/src/Library.cpp`, `tools/AssetInspect.cpp` | [docs/engine/smd-smb-v2-format.md](docs/engine/smd-smb-v2-format.md) |
| Test content (tests never use `bin/`) | `tools/sync_test_assets.py`, `cmake/RuntimeDirectories.cmake`, `tests/assets_test/{Client,Server}` | [docs/architecture/01-build-and-project-structure.md](docs/architecture/01-build-and-project-structure.md) |
| ASE↔SMD conversion | `src/smLib3d/src/ImportAse.cpp`, `src/smLib3d/src/ImportVersion1.cpp` | [docs/engine/ase-to-smd-conversion.md](docs/engine/ase-to-smd-conversion.md) |
| GLB authoring (stages, props, models) and original-content conversion | `src/smLib3d/src/ImportGlb.cpp`, `src/smLib3d/src/ExportGlb.cpp`, `tools/GlbExport.cpp`, `tools/convert_original_assets.py`, `src/smLib3d/src/Library.cpp`, `src/game/world/Stage.cpp` | [docs/engine/glb-authoring.md](docs/engine/glb-authoring.md) |
| Asset decoding and obfuscation | `src/assets/textures/ImageDecode.cpp` | [docs/engine/asset-encryption.md](docs/engine/asset-encryption.md) |
| `.inx` model index & char `.ini` | `src/assets/models/ModelIndex.cpp`, `src/app/config/fileread.cpp`, `bin/Client/char/**/*.ini` | [docs/data/inx-and-model-index-format.md](docs/data/inx-and-model-index-format.md) |
| Character model files | `bin/Client/char/`, `bin/Client/weapons/`, `src/game/actors/playmodel.h` | [docs/data/character-model-files.md](docs/data/character-model-files.md) |
| Effects (HoBaram) | `src/presentation/effects/` | [docs/engine/effects-hobaram.md](docs/engine/effects-hobaram.md) |
| Effects (SinBaRam) | `src/game/`, `src/presentation/` | [docs/engine/effects-sinbaram.md](docs/engine/effects-sinbaram.md) |
| Sound | `src/Sound/Dxwav.cpp`, `src/presentation/audio/effectsnd.cpp` | [docs/engine/sound-system.md](docs/engine/sound-system.md) |
| Fonts & text | `src/presentation/ui/text/FontImage.cpp`, `src/presentation/ui/sinInterFace.cpp` | [docs/engine/fonts-and-text.md](docs/engine/fonts-and-text.md) |
| UI, camera, forms | `src/app/WinMain.cpp`, `src/presentation/ui/login/HoOpening.cpp` | [docs/engine/ui-camera-forms.md](docs/engine/ui-camera-forms.md) |
| Render device & states | `src/render/bridge/GameRenderDevice.cpp` | [docs/engine/render-device-and-states.md](docs/engine/render-device-and-states.md) |
| Vulkan backend: SPIR-V with remapped bindings, core device/context/synchronization layer, milestones | `src/render/backends/vulkan/`, `tools/ShaderCompiler.cpp`, `tests/VulkanCoreTests.cpp` | [docs/architecture/vulkan-backend.md](docs/architecture/vulkan-backend.md) |
| Shaders: single GLSL 4.50 source, build-time compiler (optimized SPIR-V with reflected bindings), bindings and API conventions | `src/render/shaders/`, `src/render/shaders/shaders.txt`, `tools/ShaderCompiler.cpp`, `src/render/backends/vulkan/VulkanCore.cpp` (`Program`), `src/render/shared/PassConstants.h` | [docs/architecture/render-pipeline.md](docs/architecture/render-pipeline.md#shader-sources-and-build-time-compilation) |
| Projected (procedural) geometry | `src/render/scene/ProjectedGeometry.cpp` | [docs/engine/software-render-pipeline.md](docs/engine/software-render-pipeline.md) |
| Materials & blend modes | `src/render/materials/MaterialDescriptor.h`, `src/render/materials/EffectMaterials.cpp` | [docs/engine/materials-and-blend-modes.md](docs/engine/materials-and-blend-modes.md) |
| Vertex lighting & shadows | `src/render/scene/RenderMesh.cpp`, `src/render/shaders/stage.frag`, `src/presentation/effects/makeshadow.cpp` | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md) |
| Screen-space ambient occlusion and contact shadows (GTAO) | `src/render/passes/CameraDepthPass.cpp`, `src/render/shared/AmbientOcclusion.cpp`, `src/render/backends/vulkan/Vulkan{CameraDepth,AmbientOcclusion}.cpp`, `src/render/shaders/ambient_occlusion*.frag`, `src/render/shaders/occlusion_receiver.glsl` | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md#screen-space-ambient-occlusion-and-contact-shadows) |
| Temporal antialiasing, motion vectors, velocity motion blur, composition capture | `src/render/passes/TemporalPass.cpp`, `src/render/shared/TemporalAntialiasing.cpp`, `src/render/backends/vulkan/Vulkan{TemporalAntialiasing,MotionBlur}.cpp`, `src/render/shaders/{temporal,motion_blur}.frag` | [docs/engine/filter-effects.md](docs/engine/filter-effects.md#temporal-antialiasing-and-motion-blur) |
| Depth of field around the player | `src/render/passes/TemporalPass.cpp`, `src/render/shared/DepthOfField.cpp`, `src/render/backends/vulkan/VulkanDepthOfField.cpp`, `src/render/shaders/depth_of_field.frag`, `src/app/WorldPresentation.cpp` (`SetViewFocus`) | [docs/engine/filter-effects.md](docs/engine/filter-effects.md#depth-of-field) |
| Photometric lamps, scene exposure, sphere lamps | `src/presentation/environment/PhotometricExposure.h`, `src/render/shared/PointLightFalloff.h`, `src/app/playmain.cpp` (`SetStageDynLight`), `src/render/shaders/pbr.glsl` (`PbrSphereLight`), `src/smLib3d/src/ImportGlb.cpp` (`ImportLamps`) | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md#photometric-lamps-exposure-and-sphere-lamps) |
| Photometric daylight model, outdoor shading, sky/ground ambient, sky fog, automatic exposure | `src/presentation/environment/PhotometricDaylight.h`, `src/render/shared/Photometry.h`, `src/presentation/environment/EnvironmentLighting.h` (`ResolveEnvironmentLighting`), `src/render/shaders/stage.frag` (`ShadeClassicPhotometric`), `src/render/shaders/stage_constants.glsl` (`SkyAmbient`, `PointLightContribution`), `src/render/shaders/pbr.glsl` (`SceneFogRadiance`), `src/render/shared/HdrComposition.h` (`AdvanceAutoExposure`), `src/render/shaders/filter.frag` | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md#daylight-model) |
| Wind/water displacement, leaf transmission, soft shadows, alpha-coverage mips | `src/render/shaders/stage_constants.glsl` (`SurfaceDisplacement`), `src/render/passes/ShadowMaterialPolicy.h` (`ConfigureSurfaceMotion`, `kShadowSunTangent`), `src/render/shaders/shadow_receiver.glsl` (`SampleSoftShadow`), `src/render/shared/TexturePixels.cpp` (`PreserveAlphaCoverage`) | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md#wind-water-and-leaf-transmission) |
| Volumetric sunlight and light shafts | `src/render/passes/TemporalPass.cpp`, `src/render/shared/VolumetricLighting.cpp`, `src/render/backends/vulkan/VulkanVolumetricLight.cpp`, `src/render/shaders/volumetric.frag` | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md#volumetric-sunlight) |
| Screen-space reflections and the local reflection probe | `src/render/shaders/screen_reflection.glsl`, `src/render/shaders/pbr.glsl`, `src/render/passes/LocalProbePass.cpp`, `src/render/passes/CameraDepthPass.cpp` | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md#local-reflection-probe) |
| Physical sky, HoSky layers and the sky file | `src/presentation/environment/HoSky.cpp`, `src/render/shared/Atmosphere.cpp`, `src/render/passes/AtmospherePass.cpp`, `src/render/backends/vulkan/VulkanAtmosphere.cpp`, `src/render/shaders/atmosphere.frag`, `src/render/shaders/stage.frag` (`AtmosphereRadiance`) | [docs/engine/sky-and-atmosphere.md](docs/engine/sky-and-atmosphere.md) |
| Image-based ambient (environment probe) | `src/render/passes/EnvironmentProbePass.cpp`, `src/render/shared/EnvironmentProbe.cpp`, `src/render/backends/vulkan/VulkanEnvironmentProbe.cpp` | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md#image-based-ambient-environment-probe) |
| Textures & image loading, block compression | `src/render/shared/TexturePixels.cpp`, `src/render/shared/AssetTexturePreparation.cpp`, `src/assets/textures/{ImageDecode,BlockCompression,CompressedTextureFile}.cpp`, `src/render/backends/vulkan/VulkanTextureCache.cpp` | [docs/engine/textures-and-image-loading.md](docs/engine/textures-and-image-loading.md) |
| Geometry, models & skinning | `src/smLib3d/src/Asset.cpp`, `src/smLib3d/src/Pose.cpp`, `src/smLib3d/src/MeshPreparation.cpp` | [docs/engine/geometry-models-and-skinning.md](docs/engine/geometry-models-and-skinning.md) |
| Stage & map system | `src/game/world/Stage.cpp`, `src/game/world/StageObjects.cpp` | [docs/engine/stage-and-map-system.md](docs/engine/stage-and-map-system.md) |
| Engine math & fixed-point | `src/core/GameMath.cpp`, `src/core/GameUnits.h`, `src/smLib3d/src/Math.cpp` | [docs/engine/math-matrix-fixedpoint.md](docs/engine/math-matrix-fixedpoint.md), [core-types](docs/engine/core-types-smtype.md) |
| Filter / full-screen FX, scene-linear HDR composition, PBR Neutral tone map, colour grading, video-memory MSAA cap | `src/compat/render/GameFilterEffect.cpp`, `src/render/backends/vulkan/VulkanFilterEffect.cpp`, `src/render/shared/HdrComposition.h`, `src/render/shared/ColorGrading.cpp`, `src/render/shaders/filter.frag`, `tools/make_color_grading_strip.py`, `src/render/shared/VideoMemoryBudget.h` | [docs/engine/filter-effects.md](docs/engine/filter-effects.md) |
| Frame render loop & draw order | `src/app/playmain.cpp`, `src/presentation/ui/drawing/Drawsub.cpp` | [docs/engine/frame-render-loop.md](docs/engine/frame-render-loop.md) |
| Character system | `src/game/actors/character.h`, `src/game/actors/character.cpp` | [docs/gameplay/character-system.md](docs/gameplay/character-system.md) |
| Player classes & stats | `src/game/items/sinInvenTory.cpp`, `src/game/world/playsub.cpp`, `src/persistence/characters/record.cpp` | [docs/gameplay/players-classes-stats.md](docs/gameplay/players-classes-stats.md) |
| Monsters & AI | `src/game/actors/character.cpp`, `src/Server/OnSever.cpp`, `bin/Server/GameServer/Monster/*.inf` | [docs/gameplay/monsters-ai.md](docs/gameplay/monsters-ai.md) |
| Skills | `src/game/skills/`, `src/game/skills/sinSkill_Info.h` | [docs/gameplay/skills.md](docs/gameplay/skills.md) |
| Combat & damage | `src/game/combat/Damage.cpp`, `src/Server/Svr_Damge.cpp` | [docs/gameplay/combat-damage.md](docs/gameplay/combat-damage.md) |
| Items & inventory | `src/game/items/sinItem.cpp`, `src/game/items/sinItem.h`, `bin/Server/GameServer/OpenItem/` | [docs/gameplay/items.md](docs/gameplay/items.md) |
| Quests & NPCs | `src/game/quests/sinQuest.cpp`, `src/game/quests/HaQuest.cpp`, `bin/Server/GameServer/NPC/` | [docs/gameplay/quests-and-npc.md](docs/gameplay/quests-and-npc.md) |
| Maps & spawning | `src/game/world/field.h`, `src/game/world/field.cpp`, `src/Server/OnSever.cpp`, `bin/Server/GameServer/Field/` | [docs/gameplay/maps-fields.md](docs/gameplay/maps-fields.md) |
| Animation & combat timing | `src/game/world/playsub.cpp`, `src/game/actors/playmodel.h`, `src/game/actors/character.cpp` | [docs/gameplay/animation-and-combat-timing.md](docs/gameplay/animation-and-combat-timing.md) |
| Movement & collision | `src/game/actors/character.cpp`, `src/game/world/field.cpp`, `src/game/world/Stage.cpp` | [docs/gameplay/movement-and-collision.md](docs/gameplay/movement-and-collision.md) |
| Status effects & buffs | `src/network/protocol/smPacket.h`, `src/game/skills/SkillSub.cpp`, `src/Server/Svr_Damge.cpp` | [docs/gameplay/status-effects-and-buffs.md](docs/gameplay/status-effects-and-buffs.md) |
| EXP & progression | `src/game/actors/progression/LevelTable.h`, `src/game/actors/character.cpp`, `src/Server/OnSever.cpp` | [docs/gameplay/experience-and-progression.md](docs/gameplay/experience-and-progression.md) |
| Inventory & equipment | `src/game/items/sinInvenTory.cpp`, `src/game/actors/character.cpp` (`SetItemToChar`) | [docs/gameplay/inventory-and-equipment.md](docs/gameplay/inventory-and-equipment.md) |
| Party & PvP | `src/Server/PartySever.cpp`, `src/Server/Svr_Damge.cpp` | [docs/gameplay/party-and-pvp.md](docs/gameplay/party-and-pvp.md) |
| Clan & castle siege | `src/Server/BlessCastle.h`, `src/Server/database/ServerPersistence.cpp` | [docs/gameplay/clan-and-siege.md](docs/gameplay/clan-and-siege.md) |
| Trade & warehouse | `src/Server/OnSever.cpp` (`rsTradeInvenItem`), `bin/Server/DataServer/warehouse/` | [docs/gameplay/trade-and-warehouse.md](docs/gameplay/trade-and-warehouse.md) |
| Drops & loot | `src/app/config/fileread.cpp` (`CreateDefItem`), `src/Server/OnSever.cpp` | [docs/gameplay/drops-and-loot.md](docs/gameplay/drops-and-loot.md) |
| Server game loop (70 fps) | `src/Server/OnSever.cpp`, `src/network/transport/AreaServer.cpp`, `src/Server/svrEventSpawn.cpp` | [docs/gameplay/server-game-loop.md](docs/gameplay/server-game-loop.md) |
| NPC system & dispatch | `src/Server/Svr_Damge.cpp` (`rsRecvAttackData_Old`), `src/app/playmain.cpp` (`wPlayClass`) | [docs/npc/npc-system-and-dispatch.md](docs/npc/npc-system-and-dispatch.md) |
| NPC services (shop/warehouse/teleport/skills) | `src/Server/OnSever.cpp`, `src/game/`, `src/presentation/` | [docs/npc/npc-services-shops-warehouse.md](docs/npc/npc-services-shops-warehouse.md) |
| NPC dialog, behavior & quests | `src/app/config/fileread.cpp` (`SetNPCMsg`), `src/game/quests/sinHaQuest.cpp`, `src/Server/svrHaQuest.h` | [docs/npc/npc-dialog-behavior-and-quests.md](docs/npc/npc-dialog-behavior-and-quests.md) |
| Network protocol | `src/network/protocol/smPacket.h`, `src/network/transport/smwsock.h`, `src/network/transport/smwsock.cpp` | [docs/networking/protocol-packets.md](docs/networking/protocol-packets.md) |
| Client networking | `src/network/dispatch/netplay.h`, `src/network/dispatch/netplay.cpp` | [docs/networking/client-netplay.md](docs/networking/client-netplay.md) |
| Server architecture | `src/Server/OnSever.cpp`, `src/Server/onserver.h` | [docs/networking/server-architecture.md](docs/networking/server-architecture.md) |
| Wire format & encryption | `src/network/transport/smwsock.cpp`, `src/network/protocol/smPacket.h`, `src/app/config/NetType.h` | [docs/networking/wire-format-and-encryption.md](docs/networking/wire-format-and-encryption.md) |
| Opcode master reference | `src/network/protocol/smPacket.h` | [docs/networking/opcode-reference.md](docs/networking/opcode-reference.md) |
| Packets: login/char-select | `src/Server/openlive.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-connection-login.md](docs/networking/packets-connection-login.md) |
| Packets: character data (DataServer) | `src/persistence/characters/record.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-character-data.md](docs/networking/packets-character-data.md) |
| Packets: world & movement | `src/network/dispatch/netplay.cpp`, `src/Server/OnSever.cpp` | [docs/networking/packets-world-movement.md](docs/networking/packets-world-movement.md) |
| Packets: combat & skills | `src/Server/Svr_Damge.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-combat-skills.md](docs/networking/packets-combat-skills.md) |
| Packets: items/trade/shops | `src/network/dispatch/netplay.cpp`, `src/Server/OnSever.cpp` | [docs/networking/packets-items-trade.md](docs/networking/packets-items-trade.md) |
| Packets: chat/party/clan/NPC | `src/Server/PartySever.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-social-chat-party-clan.md](docs/networking/packets-social-chat-party-clan.md) |
| Packets: anti-cheat/control/billing | `src/Server/database/ServerPersistence.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-anticheat-control.md](docs/networking/packets-anticheat-control.md) |
| Database / SQL | `src/Server/database/`, `src/persistence/characters/record.cpp` | [docs/server/database-and-sql.md](docs/server/database-and-sql.md) |
| Character persistence | `src/persistence/characters/record.h`, `src/persistence/characters/record.cpp`, `bin/Server/DataServer/userdata/` | [docs/systems/record-replay.md](docs/systems/record-replay.md) |
| Anti-cheat / security | `src/Server/ClientFuncPos.cpp`, `src/game/combat/Damage.cpp`, `src/network/dispatch/netplay.cpp` | [docs/systems/anticheat-and-security.md](docs/systems/anticheat-and-security.md) |
| Localization | `src/Language/language.h`, `src/presentation/ui/sinMsg.cpp`, `src/Language/jts.cpp` | [docs/systems/localization.md](docs/systems/localization.md) |
| Web / billing | `src/platform/common/Http.cpp`, `src/game/social/clan/services/isaocheck.cpp` | [docs/web/webserver-billing.md](docs/web/webserver-billing.md) |
| Tools & packaging | `tools/`, `CMakeLists.txt`, `vcpkg.json` | [docs/tools/tools-and-packaging.md](docs/tools/tools-and-packaging.md) |
| Data: monster .inf | `bin/Server/GameServer/Monster/*.inf` | [docs/data/monster-inf-format.md](docs/data/monster-inf-format.md) |
| Data: NPC .npc | `bin/Server/GameServer/NPC/*.npc` | [docs/data/npc-script-format.md](docs/data/npc-script-format.md) |
| Data: item .txt | `bin/Server/GameServer/OpenItem/*.txt` | [docs/data/openitem-format.md](docs/data/openitem-format.md) |
| Data: spawn files | `bin/Server/GameServer/Field/*.spm/.spp/.spc` | [docs/data/spawn-and-drop-formats.md](docs/data/spawn-and-drop-formats.md) |
| Data: config files | `bin/Client/hotuk.ini`, `bin/Server/hotuk_server.ini` | [docs/data/ini-and-config.md](docs/data/ini-and-config.md) |
