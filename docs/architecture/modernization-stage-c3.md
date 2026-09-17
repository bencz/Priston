# C3: world capture and ordered replay barriers

C2 was approved through gameplay testing and merged/pushed to `main` in merge
commit `e47df49`. This increment lives on `modernization/stage-c3-world-capture`.

## Captured color draws

`render/scene/WorldBatchState` resolves texture presence, animation, alpha test,
base/secondary opacity stages and UV offsets while the legacy material is live.
It retains the existing material descriptor, draw ranges and bounds, with the
legacy material pointer removed. OpenGL and D3D11 color renderers now consume
this captured state. They preserve the existing four material passes, reverse
late-pass order, secondary opacity pass, blend/cull/depth rules and empty-batch
fallback. Shader source and binary game/asset layouts are unchanged.

`WorldFrameResources` captures each color submission's shader constants, point
lights, depth-write flag and world anchor. Skinned submissions also copy their
pose and bone-lighting data. GPU geometry generations and texture cache entries
use the ownership leases introduced in C2. Updating or releasing the original
resource cannot change an earlier queued draw. Backdrop/receiver decisions are
applied when constants are captured, using the same policy as before.

`ModernRenderSystem::DrawMesh` now queues those snapshots. `FlushWorld` replays
them in insertion order and releases their leases, retaining container capacities
for later segments/frames. It does not sort, merge or discard draws. BeginFrame
discards an unfinished old queue; shutdown releases it before device teardown.
All capture, mutation, replay and destruction still occur on the render thread.

## Ordering boundaries

The world queue executes before operations that must observe previous draws or
change the target/state for subsequent draws:

| Boundary | Preserved behavior |
| --- | --- |
| ClearDepth | Earlier geometry draws before depth is cleared for portraits/overlays. |
| ClearScene | Earlier submissions cannot reappear after the target is cleared. |
| SetScissorRect | Queued geometry uses the old rectangle before it changes. |
| FlushUi | Earlier world geometry draws before the immediate UI flush. |
| DrawScreenTriangles / DrawProjectedTriangles | Immediate effects retain their position among world draws. |
| TestDepthVisibility | Visibility queries include all earlier queued world geometry. |
| Resize | Earlier geometry uses the old viewport/target dimensions. |
| EndFrame | Remaining world draws finish before shadow updates, post composition and UI. |

SubmitUi intentionally remains deferred: a submitted HUD overlay still appears
after later world draws at EndFrame. A caller doing a direct graphics readback
inside an active frame must explicitly FlushWorld first; the solar fixture does
so before inspecting bound shadow textures. Production depth queries already
pass through a barrier. The screenshot path reads the presented front buffer.

Color draws still sample the previously completed shadow maps. This increment
does **not** move shadow updates ahead of world rendering. That next step also
needs to represent immediate effects and compatibility boundaries in the frame
schedule; simply moving UpdateDirectionalShadows would be incorrect while
these barriers can execute world geometry before all casters are submitted.

## Deferred equipment correction

`smCHAR::DrawShadow` used an uninitialized local rotation for deferred hand
patterns whenever directional shadows disabled its projected-blob branch. The
same existing rotation calculation now runs before that conditional, so both
paths receive initialized values. Equipment selection, animation rules and
gameplay are unchanged.

## Validation and limitations

- Release Linux client/server build passes; 26/26 CTest tests pass offscreen on
  software Mesa.
- Four functional graphics fixtures pass on the GTX 1050 Ti: world replay
  barriers, world frame ownership, solar replay (stage and skinned actor), and
  pipeline smoke.
- Pixel tests check depth clearing, both scissor transitions, target clearing,
  immediate UI flushing and deferred UI composition. They also release a source
  mesh before the queued draw executes and verify its rendered pixels survive.
- Ownership tests mutate source materials/constants/lights between submissions,
  destroy source/cache objects, and update the same skinned resource to another
  position/light direction while checking the earlier palette remains unchanged.
- MinGW x64 syntax checks pass for the new capture units and changed shared
  renderer/pass and D3D11 renderer units. Windows/D3D11 runtime testing remains
  required; these checks do not replace it.
- The software pipeline smoke image matches C2 byte for byte, SHA-256
  `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.

No fullscreen client was launched. Full-scene gameplay parity and the 144 FPS
target have not been established. Capture adds metadata/light/palette copies and
reference-count operations, and may retain more GPU generations until a barrier.
Its reused storage and fewer material lookups are not evidence of an FPS gain.
Measure those costs on representative scenes before further tuning or SIMD work.
The existing World timing interval includes capture and replay before shadows.

Local evidence: `/tmp/priston-stage-c3-build.log`,
`/tmp/priston-stage-c3-tests.log`, `/tmp/priston-stage-c3-mingw.log`,
`/tmp/priston-stage-c3-nvidia.log`, and `/tmp/priston-stage-c3.rgba`.
