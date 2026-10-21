# D3: receiver precision, alpha rejection and shader organization

Branch `modernization/stage-d3-shadow-receivers` starts from main `4275a99`,
which merges the gameplay-approved D2. The user subsequently validated the
shadows and approved D3; it was merged and pushed to main at `6f71ff5`.
No sub-agents or TestEngine edits were used. Gameplay, simulation cadence, disk
and wire formats, mixed client/server conditionals and translations are unchanged.

## Reproduced defect and correction

The active Linux renderer executes GLSL/OpenGL. HLSL is the matching Windows
D3D11 path, so correcting HLSL alone would not change the supplied captures.
The reported wall/building oscillations remain the visual acceptance case.

`ShadowReceiverGradient` previously differentiated projected coordinates after
light-space translation and depth normalization. With a small screen-to-shadow
footprint, the per-pixel depth difference can fall below float precision around
0.5. The resulting gradient loses the receiver slope: the filter compares
neighboring texels against an incorrect receiver plane and introduces false
self-shadowing. An analytic sloped receiver, without any separate caster,
reproduced this on the GTX 1050 Ti at 1920x1080 MSAA 8x. The old shader fails
the lit-receiver assertion; small projection offsets also change the low-resolution
reference output. This establishes a shader defect, but does not prove it is the
only cause of the user's wall oscillations.

Static and skinned vertices now supply world position relative to the shadow
frame's focus. Fragment derivatives are taken in that local coordinate system,
then transformed by the directional light matrix with w=0. The existing
normalized Jacobian solve produces the depth gradient in shadow UV coordinates.
The HLSL transformation preserves its opposite UV Y convention. This relies on
the existing affine directional-light projection, not a perspective spotlight.

The origin occupies three floats after alphaRef, at byte 148; texture stages
begin at byte 160. Static assertions verify those offsets. The full current
constant block is 1200 bytes, with local-shadow metadata at bytes 784..1151
and environment lighting at bytes 1152..1199;
see the [complete layout](../engine/lighting-and-shadows.md#shader-data-layout).
Both static/skinned vertex paths and both fragment implementations use the same
layout. The receiver-local position uses one float3 interpolator; its origin
occupies the original register's spare three components.

Derivatives execute before alpha rejection and divergent cascade selection.
Rejected cutouts then stop before shadow comparisons. Only cascades actually
sampled by a surviving fragment calculate the transformed gradient; blend bands
still sample both required cascades. OpenGL comparisons explicitly use level zero,
matching the existing D3D11 SampleCmpLevelZero contract and the one-level maps.
This avoids implicit sampling derivatives after divergent control flow.

The receiver bias (0.00022), caster bias, 5x5 tent support with nine bilinear
comparisons, 3072-square game cascades, sun clock, strength, MSAA and material
order are unchanged. The separated-caster regression still produces shadows.

## Physical organization

Commit `7098e98` first separated sources without changing their concatenated
bytes, into per-API files under `render/shaders/glsl` and `render/shaders/hlsl`.
Those files have since been replaced by one GLSL 4.50 source per program,
compiled at build time for both renderers
([shader sources](render-pipeline.md#shader-sources-and-build-time-compilation));
there are no runtime shader-file reads. The extraction's software readbacks were
identical before applying the precision correction.

## Submission and ordering review

The reviewed path is `compat/render/GameRenderDevice.cpp` ->
`render/passes/WorldPass.cpp` -> `render/scene/WorldFrameResources.cpp` and
`SceneCommands.cpp` -> `render/passes/SceneReplayPass.cpp`, with
`DirectionalShadowPass.cpp` and both stage backends.

| Inspected behavior | Finding and implication |
| --- | --- |
| World completion/replay | CompleteWorld guards repeat completion. FlushWorld visits ordered entries, then clears commands and world snapshots. No duplicate replay was found in this path. |
| Shadow generation | Pending shadow work is consumed. Three cascade views and the color view require separate draws; removing these merely because geometry pointers match would be incorrect. |
| Early barriers | If color already replayed, the frame retains its previous shadow maps. Otherwise all current cascades update before world replay. Replacing maps halfway through an early-replayed scene would mix shadow generations. |
| Four material traversal groups | latePass/renderLatter select disjoint groups, preserving reverse traversal where required. Four traversals do not mean four GPU draws of every batch. |
| Secondary opacity layer | Its extra draw implements an existing material operation; equivalence must be demonstrated before merging it. |
| Actor color/shadow eligibility | Color_A exclusions suppress translucent after-images/projected duplicates as casters. Other repeated actor/equipment callers still need a scene-level audit. |
| Off-camera stage objects | The bridge skips objects stamped with the current visible generation before adding nearby off-camera casters. Camera culling cannot replace light-volume culling. |
| CPU capture | World and shadow snapshots separately copy batch/texture state; actor palettes are also retained separately. This is confirmed repeated CPU work, currently protecting immutable submission lifetimes. Consolidation remains open. |
| Screen/projected entries | Ordered entries can each incur begin/end/state/upload work. Adjacent batching is a candidate, subject to alpha, depth, scissor, visibility-query and texture-mutation barriers. |

No general same-pass GPU duplication or ordering failure was established in these
inspected loops. This is not a completed audit of every game/effect caller. A
future deduplication key must include immutable geometry version, pose, transform,
selection, alpha/material/texture state and target pass; an asset pointer alone
can represent different actors or intentional effects.

Next submission work should quantify world/shadow snapshot copying and caller
multiplicity in a fixed crowded daytime view, then consolidate ownership or
remove a proven redundant submission. Material shader variants and adjacent
screen batching remain candidates. No unmeasured speedup is claimed for them.

## GPU evidence

Linux Release, NVIDIA GTX 1050 Ti, driver 580.178.04, hidden OpenGL 3.3 context,
1920x1080 MSAA 8x. The synthetic fixture uses three 256-square depth textures,
one texture stage and four fullscreen receiver layers. It is a shader stress
fixture, not gameplay or the production 3072-square shadow generation workload.

Each process warms up ten frames per coverage case, then takes five samples of
twelve frames. GL_TIME_ELAPSED measures GPU spans; wall time includes CPU and GPU
completion at each measurement boundary. No swap, per-frame finish or per-frame
readback occurs inside a timed sample. Two reference and two D3 process runs:

| Alpha coverage | Reference median GPU ms, runs 1 / 2 | D3 median GPU ms, runs 1 / 2 |
| --- | ---: | ---: |
| Opaque | 3.018923 / 2.733227 | 2.663253 / 2.374912 |
| Checker (half) | 2.672128 / 2.699349 | 2.411947 / 2.533376 |
| Sparse (1/64) | 2.576299 / 2.593024 | 1.156011 / 1.203285 |

[Raw samples](../benchmarks/stage-d3-shadow-receivers.csv) include wall and GPU
times. Run-to-run variation is visible; these measurements do not establish an
in-game FPS ratio or stable 144 FPS. The greatest saving is in the deliberately
sparse alpha workload, where discarded pixels formerly still sampled shadows.

Reference and D3 separated-caster image hashes match at each alpha coverage:
`10169951922963745283`, `11347036489524569411`, `11581650351551075069`.
With D3, all six combinations of receiver footprint (0.8 / 0.0001) and projection
shift (-0.003 / 0 / +0.003) are fully lit; opaque hash `13451172889593893763`,
checker hash `17368553430444872579`, darkest opaque channel 255. The old shader
fails the tiny-footprint case; its timings-only run skips that known failure.

## Validation and limits

- Linux Release client and server rebuilt; 42/42 software-offscreen tests pass.
- 18/18 GPU tests pass on NVIDIA, plus the 1080p MSAA 8x receiver fixture.
- Receiver tests cover subtexel shifts, slopes, alpha holes, separated casters
  and a monotonic near-to-middle cascade handoff.
- Actual D3DCompile under Wine compiles static VS, skinned VS and PS at shader
  model 4.0. MinGW x64 syntax checks cover the modified D3D11/shared C++ code.
  This is not native Windows GPU visual/performance validation.
- Shader embedding and existing scene/barrier/snapshot/culling tests remain in
  the suite. The client executable is ready for the same-wall daytime check.

The user subsequently checked the shadows and reported them correct. Continue
coverage while the sun moves and the camera crosses cascade boundaries; compare identical daytime
sparse/crowded routes with F9 CPU/GPU metrics. Overlapping geometry, authored
material interactions and all equipment/effect callers are not ruled out by
this analytic fixture. The broader folder/domain and x64 backlog remains in
[the progress map](modernization-progress.md).
