# C5: deferred visibility probes

C3/C4 were accepted through gameplay testing, merged into `main` at `4c198f1`
and pushed. This increment lives on `modernization/stage-c5-visibility-commands`. It was
subsequently accepted and merged/pushed to `main` at `b3c2e67`; work continues
with [C6 world completion](modernization-stage-c6.md).

## Executed path

`DrawLightImage` asks for flare coverage through `RenderDevice::TestDepthVisibility`.
Previously each call flushed the queued scene, polled an occlusion result and
possibly drew a new probe immediately. The result already came from asynchronous
GPU work; the flush was needed only to place the new probe after earlier geometry.

Both OpenGL and D3D11 now separate `PrepareDepthVisibility` from
`IssueDepthVisibility`. Preparation polls a prior-frame pending query without
waiting, returns the available coverage and reserves new work when due. The
render system appends a `DepthVisibilityProbe` to `SceneCommands`. Replay issues
it at its original position among world draws, effects, scissor changes and depth
clears. Asking for coverage no longer forces a scene segment to execute.

The captured command contains the key, position, depth, dimensions and sample
normalization. Its six vertices are generated only when actually issued, rather
than on every visibility request. Probe geometry, radius, depth comparison,
MSAA normalization and no-color/no-depth-write state use the existing behavior.
Neither caller pointers nor references into mutable draw data survive capture.

## Query lifecycle

Queries use an initial probe, four-frame key-based cadence and 300-frame
unused-entry lifetime. Unknown coverage starts hidden; falling coverage is
immediate, with an exponential fade only for reappearance. The authoritative
numeric policy is [depth visibility smoothing](render-pipeline.md#depth-visibility-smoothing).
A query distinguishes CPU-scheduled work from a GPU-pending result:

- A reservation prevents duplicate commands for the same key before replay.
- Issue consumes that reservation and marks the GPU result pending.
- Repeated calls cannot reissue the same key in the same frame, even after an
  explicit flush. A result issued in the current frame is not consumed until a
  later frame. The earlier implementation could consume/reissue within one frame
  if a duplicate call happened after fast GPU completion; this presentation-only
  timing dependency is removed.
- BeginFrame cancels unexecuted reservations along with discarded scene commands.
  GPU-pending work stays pending until availability is reported.
- Query normalization belongs to the issued probe, so a later resize/sample
  setting cannot reinterpret its result. Invalid probes release the reservation
  without issuing GPU work.

OpenGL checks `GL_QUERY_RESULT_AVAILABLE` before fetching the result. D3D11 keeps
`D3D11_ASYNC_GETDATA_DONOTFLUSH`. Production introduces no wait, readback loop or
`glFinish`. Tests deliberately synchronize their small fixtures to assert results.

## Scope and next boundaries

Shader source, gameplay rules, simulation cadence, asset/wire formats, networking
and client/server conditional compilation are unchanged. Color rendering still
uses the previously completed shadow maps. UI flushes, mutable UI texture updates,
target clearing/resizing and frame end remain segment execution boundaries.
The next scheduling work must preserve those semantics and identify the end of
world/caster collection before moving shadows and rebinding receiver constants.

The C4 `sceneCommands`/`sceneSegments` diagnostics now include visibility commands.
`sceneVertexKiB` continues to count copied screen/projected vertices, not the
small visibility records or their replay-time stack vertices. GPU query counts
continue to count actual issue, not reservations. This is a scheduling change;
no measured gameplay FPS improvement or 144 FPS acceptance is claimed.

## Validation

- Release Linux client/server build passes; 27/27 software-offscreen CTest tests
  pass. The new visibility fixture covers reservation cancellation, duplicates,
  cadence, prior-frame consumption, visible/blocked coverage, normalization,
  color/depth preservation, invalid input and expiry.
- The render-system integration fixture checks that a visibility request leaves
  queued geometry unexecuted, then verifies that probes on opposite sides of a
  depth clear see different occlusion results after ordered replay.
- Four graphics fixtures pass on the GTX 1050 Ti, driver 580.178.04: visibility,
  scene replay, stage/skinned solar shadows and pipeline smoke. Only hidden
  offscreen windows were used.
- MinGW x64 syntax checking passes for SceneCommands, RenderSystem,
  SceneReplayPass, PresentationPass and D3D11ProjectedPrimitiveRenderer.
  D3D11 runtime validation still requires Windows.
- Pipeline smoke output remains byte-identical to C4, SHA-256
  `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.

Gameplay acceptance for C5 should focus on lens flares moving behind buildings
and actors, along with the usual shadow/effect/portrait checks. Fixture results
do not establish full-scene quality or performance parity.

Local evidence: `/tmp/priston-stage-c5-build.log`,
`/tmp/priston-stage-c5-tests.log`, `/tmp/priston-stage-c5-visibility-tests.log`,
`/tmp/priston-stage-c5-nvidia.log`, `/tmp/priston-stage-c5-mingw.log`,
`/tmp/priston-stage-c5.rgba`.
