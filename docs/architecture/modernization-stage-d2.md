# D2: animated visibility and deferred actor uploads

Branch `modernization/stage-d2-actor-submission` starts from main `1e3337d`.
C9/D1 were merged at `d911a04`; the user's pending `.gitignore`, comment-only
`language.h` changes and approved `PLANO.MD` were then committed and pushed.
The user approved D2; it was merged and pushed to main at `4275a99`.
Subsequent wall oscillation reports are tracked in [D3](modernization-stage-d3.md).

## Executed path and implementation

`BuildSkinnedMeshSource` initialized every animated batch with unknown bounds.
The camera clip test therefore always retained these batches. The skinned light
pass did not test batch bounds, and both backends uploaded palettes before they
knew whether a batch could draw. This is confirmed submission waste, not proof
that it explains every population-dependent gameplay slowdown.

`render/scene/SkinnedBounds` caches local boxes for each batch/bone pair while
building immutable geometry. After `GatherPalette`, it transforms those boxes
with the exact current palette and unions them per batch. The one-bone-per-vertex
contract guarantees that enclosing all transformed vertices also encloses their
triangles. This avoids CPU skinning of every vertex; pose updates allocate no
additional bounds storage. Translation, rotation, reflection, shear, scale and
equipment topology changes use the same path. The existing pose cache remains.

Bounds use double intermediates and conservative margins for float/FMA rounding
and one legacy subunit. Bad topology, nonfinite data, unsupported bone indices
or incomplete palettes leave bounds unknown, which retains the draw. Color and
shadow snapshots copy the bounds along with the matching pose, so another use
of a shared pattern cannot overwrite an earlier submission's visibility.

OpenGL and D3D11 now prepare actor palette/lighting buffers and draw state only
after the first surviving batch. Camera culling uses the original world matrix;
each shadow cascade independently tests its own light matrix. Off-camera casters
remain eligible. Material order, transparency, existing shader arithmetic,
animation cadence, shadow resolution/filtering and MSAA settings are unchanged.
The existing broad shadow-caster selection remains unchanged as well.

The F9 overlay adds actor-resource submissions, actual skinned color draws and
skinned cascade batch rejections. These are not unique entity counts. Opt-in
CPU scopes report **raw last-frame** preparation and capture milliseconds:

- Preparation covers `UpdateActorResources`, `UpdateStageObjectResources` and
  `UpdateDeformedResources` (including their pose, bounds, texture and upload work).
- Capture covers the actor `DrawMesh` wrapper, including its world/shadow resource
  snapshots; an immediate replay, if requested by a caller, is included.
- Neither scope measures simulation or isolates individual bones/equipment. They
  perform no clock reads while F9/CSV diagnostics are disabled. These additional
  values are displayed in F9; the existing CSV schema is unchanged.

## Evidence and limits

GTX 1050 Ti, NVIDIA 580.178.04, Linux Release, hidden OpenGL 3.3 context. Synthetic
fixture: 100 actors, 16 bones and 64 triangles each, 128x128 single-sample color,
three 256x256 shadow targets. Each pose/bound is prepared once and reused in all
passes. It is not the game's 1920x1080 MSAA 8x combat workload.

The reference runs the same shader and meshes with unknown bounds, reproducing
the former submission policy. The optimized mode calculates bounds. Both paths
produce identical full color/depth readbacks across four animated poses and two
visibility populations. With 20 camera-visible actors, color draws fall from
100 to 20, shadow draws from 300 to 142 and palette/lighting uploads from
460,800 to 176,128 bytes. A fully rejected actor produces zero palette updates.
The larger light volumes retain casters outside the camera.

| Population | Run | Reference median ms | Bounds median ms |
| --- | ---: | ---: | ---: |
| 20 camera-visible / 100 submitted | 1 | 0.744994 | 0.339774 |
| 20 camera-visible / 100 submitted | 2 | 0.746098 | 0.344854 |
| 100 camera-visible / 100 submitted | 1 | 0.742321 | 0.781468 |
| 100 camera-visible / 100 submitted | 2 | 0.747007 | 0.825449 |

[Raw samples](../benchmarks/stage-d2-skinned-visibility.csv): five samples of 30
frames after 15 warmup frames, two process runs. Timings include CPU preparation,
submission and GPU completion at each measurement boundary, without swap. No
per-frame glFinish or readback occurs during measurement.

The all-visible case has **additional cost**, about 0.04–0.08 ms in these runs,
because bounds cannot remove work there. D2 primarily benefits partial visibility
and cascade rejection; it does not solve the 100-visible-actor 144 FPS target.
Further pose/capture/state optimizations need the new gameplay measurements.

First-pose color hash: `15594057710265413139`. Cascade depth hashes:
`11857471229647655309`, `2554045545012528671`, `7682456028088691613`.

## Validation and next work

- Linux client/server Release build; 41/41 software-offscreen tests pass.
- 17/17 NVIDIA GPU tests pass; subsequent expanded visibility/pose tests also pass
  in targeted software and NVIDIA runs.
- CPU containment test checks 500 affine poses against every referenced vertex,
  including sequential/FMA evaluation and malformed-input fallback.
- Real actor-resource tests check pose/scale updates without geometry rebuilding.
- MinGW x64 syntax checks cover the changed D3D11 renderer/resources and shared
  scene code. Native Windows runtime still needs validation.

No sub-agents, TestEngine edits, gameplay-rule changes or fullscreen game launch.
The client is rebuilt for same-route gameplay checks with F9. Ricarten wall waves
remain an open D-stage issue; this increment changes visibility, not shadow bias.
The next measurement should compare sparse/crowded scenes with the same camera,
sun and quality, using actor preparation/capture, GPU and Present measurements.
Domain organization proceeds through shared scene/profiling components here;
the broader asset/network/game extraction backlog remains in the progress map.
