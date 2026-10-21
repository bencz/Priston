# C4: ordered scene commands

This increment is on `modernization/stage-c4-scene-commands`, based on C3 commit
`2cb5018`. C3 and C4 were subsequently accepted through gameplay testing and
merged/pushed to `main` in `4c198f1`. Work continues with
[C5 visibility commands](modernization-stage-c5.md).

## Production integration

`render/scene/SceneCommands` records an ordered segment containing world snapshot
indices, screen primitives, projected primitives, depth clears and scissor changes.
`render/passes/SceneReplayPass.cpp` executes that segment through the existing
OpenGL/D3D11 renderers. `FlushWorld` retains its public name but drains the entire
segment, including effects and state commands. No draw sorting or merging occurs.

Screen/projected vertices are copied into separate flat CPU vectors. Commands
copy dimensions, blend/depth/alpha state, sampling/address modes, texture bindings
and the projected texture combiner. Commands use offsets rather than pointers
into the vectors, so later growth cannot invalidate an earlier draw. Clearing a
segment retains vector capacities for reuse. World mesh, material, light and pose
ownership continues to use C3's snapshots.

Texture bindings resolve at submission. The renderer owns the UI texture cache;
its map nodes remain stable through insertion and are released only at shutdown.
`UpdateUiTexture` drains the segment before mutating GPU pixels or replacing a
D3D11 texture view. Thus a queued effect sees the texture contents it was submitted
with. Deferred HUD lists retain their existing behavior of using current texture
contents when flushed/composited. Shutdown discards commands before clearing the
cache; BeginFrame discards any unfinished previous segment along with world
snapshots. Outside an active scene capture, rendering/state submissions flush
immediately instead of surviving until a later BeginFrame.

## Execution boundaries

| Operation | C4 behavior |
| --- | --- |
| World draw | Capture resource snapshot, append index. |
| Screen/projected effect | Copy primitive data and append command. |
| ClearDepth | Append depth clear at its original position. |
| SetScissorRect | Append rectangle/enable state at its original position. |
| ClearScene / Resize | Execute pending segment before changing target/dimensions. |
| FlushUi | Execute pending segment before drawing the requested UI list. |
| TestDepthVisibility | Execute pending segment before issuing the existing asynchronous GPU query. |
| UpdateUiTexture | Execute pending segment before changing shared texture contents. |
| EndFrame | Execute pending segment before shadows, postprocessing, deferred UI and presentation. |

The first four operations no longer force a segment flush while capture is active.
A direct GPU readback must still call FlushWorld first, including after a queued
ClearDepth or SetScissorRect. Production depth visibility already does this.

Shadow maps are still updated after color rendering and sampled on the following
frame. Moving shadows ahead of color requires capturing the remaining execution
boundaries, separating visibility-result consumption from query issue, preserving
explicit UI flush texture semantics, and binding the correct frame's receiver
constants at replay. C4 does not claim to complete that reordering.

## Measurement and validation

`DevRenderStatistics=on` (ptReg.rgx) now also reports 120-frame averages of `sceneCommands`,
`sceneSegments` and `sceneVertexKiB`. The byte counter measures copied effect
vertices, not total queue allocation, world snapshot bytes or GPU resident memory.
Segments count nonempty executions. These counters expose capture overhead and
remaining fragmentation; fewer executions do not by themselves establish an FPS
improvement. There is an additional CPU copy of projected/screen vertices and
potentially longer retention of world GPU generations. Measure representative
game scenes before tuning capacity or batching.

Validation on this increment:

- Release Linux client/server build passes; 26/26 CTest tests pass on software Mesa.
- Expanded pixel tests cover world/effect/world interleaving with depth off and
  read/write, scissored screen/projected effects, source vertex and combiner-state
  mutation, texture updates between two draws, and the existing clear/UI barriers.
- Four graphics fixtures pass on the NVIDIA GTX 1050 Ti (driver 580.178.04), using
  hidden offscreen windows: replay barriers, world resource ownership, stage/actor
  solar shadow replay and pipeline smoke. No fullscreen game was launched.
- MinGW x64 syntax checks pass for SceneCommands, SceneReplayPass, RenderSystem,
  WorldPass and PresentationPass under the D3D11 configuration. Windows runtime
  execution remains unverified.
- The software pipeline smoke output matches C3 byte for byte: SHA-256
  `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.
  This small fixture does not establish full-scene visual parity.

Gameplay validation is still required for login sky, solar shadows, combat effects
and character/NPC portraits mixed with UI. No changes were made to shader source,
game rules, binary formats, networking or client/server conditional selection.
The 144 FPS target has not been established by these functional tests.

Local evidence: `/tmp/priston-stage-c4-build.log`,
`/tmp/priston-stage-c4-tests.log`, `/tmp/priston-stage-c4-nvidia.log`,
`/tmp/priston-stage-c4-mingw.log`, `/tmp/priston-stage-c4.rgba`.
