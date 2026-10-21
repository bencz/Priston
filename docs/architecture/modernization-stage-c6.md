# C6: explicit world completion and current-frame shadows

C5 was accepted, merged into `main` at `b3c2e67` and pushed. This working
increment was accepted through gameplay testing, merged and pushed to `main`
at `6b155de`. Work continues with [C7 constant uploads](modernization-stage-c7.md).

Solar shadow movement was confirmed in gameplay by the user. The initial report
of stationary solar direction was corrected after rechecking; no reproducible
freeze was found and the solar clock/direction policy was not modified.

## World boundary

`smPlayD3D` now calls `RenderDevice::CompleteWorld` after `DrawPatShadow`, replacing
the old shadow-frame deactivation at that same point. This includes deferred hand
equipment, shields, expansion effects and footprints in collection before the
boundary. The later effect/UI code keeps its original order and shadow policy.

The modern renderer completes all cascades before queued color rendering when
the frame's scene has not yet been replayed. World snapshots capture receiver
eligibility independently of cascade readiness, allowing receivers in the first
frame to use the newly built maps. Their shadow matrices/parameters are populated
at replay while the directional frame is still active. CompleteWorld then closes
that scope. Post-boundary drawings, including portraits, do not inherit receiving
or casting merely because current maps exist. Repeating CompleteWorld is a no-op;
EndFrame does not generate a second shadow update after early completion.

If any scene segment has already executed, CompleteWorld keeps the earlier path:
all color draws use captured previous-map constants and EndFrame updates maps.
This conservative fallback avoids replacing maps midway through color rendering
after an explicit UI/texture/target barrier. Sky submission itself does not force
a replay; it remains a non-receiver before the directional frame is activated.

OpenGL shadow cascades now save, disable and restore scissor state. Previously a
replayed portrait scissor could clip cascade clearing/drawing on the late path.
D3D11 shadow rasterization already disables scissor. Shader sources, sun/clock
calculation, cascade resolution/bias/filtering and game rules are unchanged.

## Diagnostics and checks

The World GPU interval now starts at first scene replay rather than BeginFrame;
it excludes early shadow work and initial capture/uploads. Subsequent scene
segments share that interval through EndFrame. CPU submission timing still spans
capture and rendering. Trace metadata documents the changed measurement scope;
old and new World timing values cannot be interpreted as an FPS improvement.

`DevRenderStatistics=on` (ptReg.rgx) adds `earlyShadowFrames` and `fallbackShadowFrames`, totals
within each 120-frame reporting window. `DevShadowTrace=on` already logs the
world clock, resolved solar direction, cascade updates and matrix delta. These diagnostics can distinguish a constant solar input from a renderer update
problem if another gameplay report occurs.

Validation so far:

- Linux Release client/server build and 28/28 software-offscreen tests pass.
- Receiver pixel comparisons check first-frame shadows, repeated input, changed
  sun, small sun steps, fallback consistency and unshadowed post-world draws.
- Stage/skinned fixtures verify shadow depth before EndFrame, no duplicate update,
  CompleteWorld idempotence and equivalent fallback depth results.
- Pipeline smoke verifies scissor isolation/restoration. Its RGBA remains identical
  to C5: `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.
- Five hidden fixtures pass on GTX 1050 Ti driver 580.178.04: current-frame shadows,
  solar replay, visibility, scene barriers and pipeline smoke.
- MinGW x64 syntax checks pass for changed shared render/resource units and the
  D3D11 compatibility bridge; Windows runtime remains unverified.
- A hidden diagnostic run recorded seven CPU frames and 33 completed GPU pass
  rows, including World and all three cascades. This 64x64, single-sample fixture
  validates instrumentation only, not full-game quality or the 144 FPS target.

Local evidence: `/tmp/priston-stage-c6-build.log`,
`/tmp/priston-stage-c6-tests.log`, `/tmp/priston-stage-c6-small-sun.log`,
`/tmp/priston-stage-c6-nvidia.log`, `/tmp/priston-stage-c6-mingw.log`,
`/tmp/priston-stage-c6-owned-metrics.csv`, `/tmp/priston-stage-c6.rgba`.
The first attempted metrics capture was owned by an unused process-global
compatibility renderer; the fixture now accepts a path argument after startup
to give its active renderer ownership of the diagnostic capture.
