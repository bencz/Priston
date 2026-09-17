# Modernization progress and current priorities

The approved plan in the repository's `PLANO.MD` remains the scope. This status
distinguishes delivered foundations from unfinished performance work. Gameplay,
14 ms simulation cadence, mixed client/server conditionals and disk/wire layouts
remain protected. Rendering quality improvements do not authorize game-rule edits.
Work now proceeds without sub-agents, as requested.

C9 and D1 are merged and pushed to main (`d911a04`, followed by the user's pending
files at `1e3337d`). [D2](modernization-stage-d2.md) adds pose bounds, independent
animated cascade culling, deferred palette uploads and F9 actor CPU measurements.
D2 was approved, merged and pushed to main at `4275a99`. Its all-visible
benchmark has a small CPU cost, so it is not a universal FPS gain.
[D3](modernization-stage-d3.md), on `modernization/stage-d3-shadow-receivers`,
separates receiver shaders, fixes a reproduced precision defect and avoids
shadow sampling for rejected alpha fragments. The user validated the shadows and approved D3; it was merged and pushed at
`6f71ff5`. [D4](modernization-stage-d4.md) now extracts application/world/HUD
responsibilities and supplies the [current code map](code-map.md) and
[render pipeline](render-pipeline.md).
[D5](modernization-stage-d5.md), stacked on D4, relocates 221 files into game/
presentation/assets/app domains, extracts 45 field definitions and eight class
skill modules, and removes empty source directories plus the user-deleted
smtoase experiment. D4/D5 were approved, merged and pushed to main at `9c1aec0`.
[D6](modernization-stage-d6.md) mechanically extracts loading, lifecycle, equipment,
movement, animation, presentation and world-item methods from character.cpp into
nine units. D6 was approved, merged and pushed at `f28c3f5`.
[D7](modernization-stage-d7.md) extracts 39 actor combat/skill/message/clan
functions into 11 units, reduces character.cpp to 3,503 lines and removes the
six obsolete Visual Studio project/solution/filter files. It also organizes
skills by tribe/class, with explicit shared and monster execution directories. D7 was approved, merged and pushed to main at `5b27eec`.
[D8](modernization-stage-d8.md) relocates all 66 root C++/header files by domain
and extracts 38 definitions from playsub.cpp into six responsibility units.
The root now contains only CMakeLists.txt and .gitignore. D8/D9 were approved,
merged and pushed to main at `20251f4`; organization is not a measured FPS gain.
[D9](modernization-stage-d9-review.md) records structural triage for all 836
inventoried files, targeted analysis for 55 files, the remaining DX7/8 migration,
SIMD dispatch gaps, rendering hypotheses and a Linux readiness microbenchmark.
It does not change runtime or establish an integrated FPS/network speedup.
[D10](modernization-stage-d10.md) extracts model preload, actor appearance/catalog
and generic/potion codecs, and moves chat layout into the existing text domain.
Mechanical equivalence, both Linux binaries, 42 CTest and 20 MinGW checks pass.
The user reported banner shadow patches/trembling and jumps even with a stationary
camera/player, reopening temporal shadow validation after D3.
A [separate projection correction](shadow-solar-continuity.md) now removes a
reproduced one-texel solar snapping discontinuity. 43 tests pass. On 2026-09-17,
the user reported that everything appeared correct and approved merging D10
(`59e62b9`) and the shadow correction (`22ae684`) into main. Continue broader
visual coverage; this acceptance does not establish a performance improvement.

| Area | Delivered | Remaining |
| --- | --- | --- |
| A: evidence | CPU/async GPU CSV, F9 CPU/GPU diagnostics, regression fixtures | Deterministic full-scene playback, representative 100-actor route and 1% lows, detailed world workload attribution |
| B: memory/x64 | Initial ownership and fixed-layout corrections documented in stage B | Complete remaining asset/network/persistence boundary audit |
| C: presentation | One pacing policy, immutable world/resources, ordered replay, current-frame shadows with explicit fallback | Remove unnecessary barriers, improve capture cost, broader pass planning; this is a backlog, not a reason to postpone D |
| D: shading/shadows | Embedded GLSL/HLSL, current-frame cascade ownership; D1 mask composition and text upload corrections; D2 pose bounds and animated cascade culling; D3 receiver precision and alpha rejection | Continue visual coverage after user-approved D3; shader cost, coverage/overdraw, light selection and broader visibility work |
| E: submission/SIMD | Prepared clip planes, equivalent constant reuse, persistent VAO layouts | Measured buffer streaming and state batching, consolidated SIMD dispatch |
| Organization | Real `core`, `assets/textures`, `render/{scene,passes,materials,resources,profiling,backends,shaders}`, `presentation/ui`, `compat/render` domains; D5 adds game actors/world/skills/items/quests/social and effect/audio/media domains | Extract remaining asset/animation/game/network/persistence responsibilities with caller and build-membership audits |

Organization happens alongside the owning subsystem, not after every optimization.
Do not create empty directories or move large files without identifying resource
owners, shared client/server compilation and compatibility boundaries. Network
reactors and game-domain moves remain separate branches from rendering fixes.

## Performance priority after the gameplay captures

At 1920x1011 MSAA 8x, the supplied F9 sample reports GPU spans of 26.70 ms/frame,
24.16 ms/world, 1.29 ms for the three shadow-map updates and 1.21 ms/UI.
The target of 144 FPS corresponds to 6.94 ms/frame; it is **not achieved**.
Spans can contain pipeline idle intervals. Shadow sampling is inside world,
separate from generating the three maps. An isolated VAO benchmark cannot justify
a game FPS claim, and disabling VSync is not itself a rendering optimization.

After D1 was rebuilt, another gameplay view reached 135.7 FPS (GPU frame 3.43 ms,
world 1.55 ms, CPU submission 3.08 ms, Present 4.00 ms), still at MSAA 8x. The user
reports 100–140 FPS varying with actor population. Scenes differ, so this is not
a controlled speedup ratio. The next measurement must separate animation/pose
preparation, palette uploads, equipment draws and presentation waits. Neither
100-actor 1% lows nor stable 144 FPS has been demonstrated.

The user subsequently approved D2 and reported more stable FPS. The supplied
143.2 FPS capture has GPU frame 1.73 ms, world 1.61 ms and **zero shadow draws**
at 01:48; it does not validate daytime shadow cost. The initial report that wall
waves were gone was superseded by new wall/building crops showing oscillations.
D3 reproduces and fixes a receiver-gradient precision failure on the actual
NVIDIA device; the user subsequently checked the shadows, reported them correct and approved
D3. Wider map/camera coverage remains part of ongoing validation.

1. D1 eliminates a confirmed full-screen CPU bitmap upload in the Linux text
   bridge and corrects double application/casting by multiplicative shadow masks.
2. Attribute the remaining world cost: static/skinned draws, projected effects,
   screen barriers, shading and uploads. Compare the same camera/time/entities
   with F9 on/off and CSV captures. Do not infer a compositor cap from Present.
3. Benchmark material shader variants, including no-alpha-test and bounded
   texture-stage variants, preserving every authored operation, alpha, fog and
   interpolation rule. Current generic shaders carry eight UV stages plus
   centered gradients; not every material needs all of them. Hypothesis only.
4. D2 supplies conservative animated bounds and defers GPU palette uploads until
   a batch survives camera/light clipping. CPU pose and snapshot preparation still
   occurs; improving that work safely remains open. Consider smaller spatial
   ranges without reordering translucent triangles or authored material order.
5. Reproduce the wall waves with slope, sun movement, overlapping receivers and
   cascade transitions before changing bias/filtering. D3 now covers receiver
   slopes, tiny footprints, alpha holes and a near/middle handoff; the exact
   gameplay scene and overlapping geometry still need validation. Keep 3072² cascades and
   MSAA 8x while establishing the reference; no hidden quality reduction.
6. Revisit buffer streaming only with equivalent scene evidence. The earlier
   range-based UBO experiment regressed on this GPU; persistent mapping/fences
   must establish benefit and correct lifetime before replacement.

## Read-only TestEngine comparison

Inspected `TestEngine/Engine/Render/{RenderTypes.h,RenderMesh.cpp}`, its
`opengl/OpenGLStageRenderer.cpp`, `Source/Scene/GameScene.cpp` documentation and
the receiver/cascade fixture in `Tests/RegressionTests.cpp`. No TestEngine file
was changed or imported wholesale.

Both renderers already reject bounded batches against camera/cascade frusta and
use 512-unit opaque material cells. The client prepares the clip planes once;
unknown animated bounds remain conservative. The real stage files contain mostly
alpha-blended materials, so opaque-only cell subdivision does not cover every
material. Camera visibility must not become a shadow-caster visibility list.

TestEngine's material fragment path has one legacy UV/color texture plus explicit
PBR maps, directional/ambient lighting and optional point shadows. The client's
generic path preserves eight legacy texture operations and authored vertex
diffuse/specular, plus fog and compatibility effects. TestEngine applies shadows
to direct lighting; the client modulates legacy prelit color. These workloads and
lighting contracts differ; the experiment's high FPS does not establish parity.
Its independent day/night and 60 Hz gameplay host cannot replace the live client's
server-authoritative environment and 14 ms simulation.

The four supplied wall crops contain tens of thousands of changing pixels, not
identical screenshots. The stage material audit found no Shadow/InverseShadow
blend materials in the two base SMDs: Ricarten has 341 Alpha + 1 Additive material;
forest has 751 Alpha + 1 Additive. D1's mask correction is therefore not claimed
to explain all wall waves. Stage objects/actors are separate resources, and
receiver self-shadowing/overlapping geometry still require scene evidence.

See [C9](modernization-stage-c9.md), [D1](modernization-stage-d1.md) and
[D2](modernization-stage-d2.md) and [D3](modernization-stage-d3.md) for measured
changes, validation and outstanding visual checks.
