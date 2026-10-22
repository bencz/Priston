# Solar shadow projection continuity

The user reports patches/trembling and positional jumps in the banner's shadow,
including with both camera and player stationary. The supplied images do not
establish whether this is the only defect. D10 organization is committed
separately at `59e62b9`; this correction is on `fix/shadow-solar-snap-continuity`.

## Reproduced cause of projection jumps

The previous RenderMath implementation projected focus minus a stored world
origin onto the current light axes, then rounded those coordinates to texels.
After the player moved away from that origin, rotating sunlight changed the
rounded coordinates even with focus stationary. Crossing a half-texel boundary
changed the projection translation by a full texel. Rebasing after 4,096 world
units limited magnitude but did not eliminate this discontinuity.

A CPU reproduction holds focus at (-2592, 327, -18566), with an origin 1,000
units away along X. It advances the solar arc from 0.5 radians by 0.000001 per
sample for 6,000 samples, using 3,072-square maps and the production capture
radii. Projecting that same focus into shadow texels yields:

| Cascade radius | Maximum step before | Maximum step after |
| --- | ---: | ---: |
| 384 | 1.005599 texels | 0.010560 texels |
| 1344 | 0.999719 texels | 0.003931 texels |
| 5376 | 0.999878 texels | 0.000983 texels |

The baseline was compiled from RenderMath.cpp/.h at `59e62b9`. These numbers
measure projection continuity, not FPS or screen-pixel motion. Small remaining
steps include float precision in the final world-space matrix. No full scene
or GPU-performance claim follows from this fixture.

## Correction and ownership

Each cascade owns a DirectionalShadowSnapState. It integrates only actual focus
displacement projected onto the current light axes, retaining the fractional
texel phase in [-0.5, 0.5). With stationary focus, solar rotation does not change
that phase. With fixed sunlight and moving focus, the grid still advances in
whole texels. The bounded phase removes the need to rebase a distant world
origin. Fixed-point coordinate subtraction uses double to avoid overflow across
large teleports and to retain small increments.

The state updates when that cascade is rendered, resets on shadow disable and
renderer shutdown, and reinitializes when the world size of a texel changes.
It is shared C++ math used by the renderer (then OpenGL and D3D11, now Vulkan). Solar direction/time, shader
filtering, biases, resolution, cascade coverage, caster eligibility and the
three-cascade update cadence remain unchanged. No simulation/network change.

## Validation and remaining acceptance

- Client/server Linux Release rebuild and link pass.
- 43/43 CTest pass, including 18 OpenGL tests on software rendering.
- ShadowProjectionTests covers stationary focus/rotating light, moving focus
  with fixed light, repeated identical inputs, out-and-back travel beyond the
  former rebase distance, resolution changes and extreme signed teleports.
- Four MinGW x64 D3D11 syntax checks pass for RenderMath, RenderSystem,
  DirectionalShadowPass and the projection test. This is not native GPU testing.
- The new regression fails with the old snapping calculation; existing receiver,
  caster, current-frame and solar replay tests continue passing.

The local NVIDIA driver was unavailable during implementation, so automated
validation used software rendering. On 2026-09-17 the user subsequently reported
that everything appeared correct and approved merging/pushing the correction
to main. This is user visual acceptance, not a new hardware benchmark. Continue
coverage while walking/stopping and through the solar day; this change corrects
the reproduced projection discontinuity, not every possible source of aliasing.
