# C8: prepared clip volumes and in-game presentation diagnostics

C7 was accepted, merged and pushed to `main` at `d74886f`. This increment lives
on `modernization/stage-c8-clip-volumes`, merged and pushed at `37f7876`.
Work continues with [C9 GPU diagnostics](modernization-stage-c9.md).
The F9 layout and presentation policy were added following gameplay feedback
during this increment. Monster/NPC translation was explicitly left to the user;
no GameServer configuration or canonical entity name is modified.

## Clip preparation

`render/scene/ClipVolume` now owns the six planes derived from a draw matrix.
OpenGL/D3D11 world and skinned color draws construct it once and reuse it for
their existing bounded-batch tests. Static shadow draws construct it once per
invocation/cascade. Skinned shadows retain their existing behavior; no new
culling, animated bounds, visibility range or draw ordering is introduced.

The one-shot `BatchIntersectsClip` API remains available, moved out of
`RenderMesh.cpp`. It retains the unbounded/null-matrix early return. Six planes,
support-vertex selection, xyz accumulation order and strict `distance < -0.01f`
rejection are unchanged. There is no plane normalization, center/extents rewrite,
SIMD dispatch or fast-math change. The OpenGL path continues to test the shared
D3D [0,1] matrix before the shader's depth remapping. Both depth conventions,
NaNs, infinities, signed zero and reversed bounds are checked against the frozen
original algorithm. Renderer tested/rejected counters retain their meaning.

The CPU benchmark includes construction once per simulated draw/frame and varies
the matrix each frame. The old reference remains out of line and cannot be
specialized by GCC IPA. Two runs contain five samples per case after warmup on
the i9-11900K, Linux x64 Release, GCC 16.2.1. A frame here is just the culling
workload, not a game frame. Selected medians in microseconds:

| Batches / distribution | Original | Prepared |
| --- | ---: | ---: |
| 1 / inside | 0.013 | 0.018 |
| 1 / outside | 0.005 | 0.0135 |
| 8 / mixed | 0.065 | 0.049 |
| 256 / inside | 3.0365 | 1.7165 |
| 256 / outside | 1.254 | 0.716 |
| 256 / mixed | 2.107 | 1.1855 |
| 4096 / mixed | 33.741 | 19.687 |

Preparation costs several extra nanoseconds for single batches. Unbounded
batches do not benefit; at 256 unbounded batches medians were 0.221 versus
0.2285 microseconds. This tradeoff and all sample variation are retained in
[the raw CSV](../benchmarks/stage-c8-clip-volumes.csv). These results do not
establish a full-game FPS gain or the 144 FPS 1% low target.

```sh
build/PristonClipVolumeTests --benchmark
```

## F9 diagnostics and layout

`render/profiling/RenderDiagnostics` receives a snapshot after presentation.
The compatibility renderer exposes that completed frame to
`presentation/ui/RenderDebugOverlay`. No environment variable or GPU query is
needed. FPS derives from the mean interval between completed presentations, not
from simulation updates. Frame interval, CPU submission and CPU Present duration
are averaged over approximately 250 ms; counts and target dimensions are from
the latest completed frame. First-frame timing is explicitly unavailable.

The panel shows frame rate, frame time, CPU submission, CPU Present, world draws
and triangles, shadow draws, tested/rejected batches, constant/palette uploads,
texture-cache residency, drawable resolution, effective MSAA and its configured
limit (`MSAA xN of xL`), swap interval and configured FPS cap. When the backend
reports it, a `Video memory: <usage> of <budget>` line follows; OpenGL through
`GL_ATI_meminfo` reports only free memory, so that line is omitted there. CPU
Present can include synchronization waits; it is not GPU execution time.
Texture cache residency is not total GPU memory consumption.

The previous fixed `World Time` and model coordinates overlapped. The panel now
uses measured text widths, sequential line placement and wrapping of long paths.
The helper uses the same HDC/font as actual text drawing, with binary search for
fitting prefixes. The colored monster/NPC list starts at the left below the
panel, with width bounded before the player list on the right. Grouping and
names remain unchanged. Legacy source encoding was preserved byte-for-byte
outside the edited ASCII regions.

## One presentation policy

The reported 60 FPS ceiling had a confirmed client-side cause:
`RenderDevice::SetDisplayMode` always passed `true` for VSync while Winmain also
paced presentation to 144 Hz. The default is now `capped` at 144 FPS with swap
interval zero. `presentation/PresentationSettings` controls both backend VSync
and the existing presentation pacer through one policy. Optional `ptReg.rgx`
keys (restart the client after changing them):

```text
"PresentationMode" "capped"
"FrameRateLimit" "144"
```

- `capped`: VSync off, manual pacing at FrameRateLimit (1..1000, default 144).
- `synchronized`: VSync on, manual pacing disabled.
- `unlimited`: VSync off, manual pacing disabled, useful for measurements.

Missing/invalid modes use capped; missing/invalid limits use 144. Configuration is separate from smCONFIG,
so existing binary structures are unchanged. OpenGL logs the requested/effective
swap interval; F9 displays the effective interval reported by SDL (the selected
Present interval on D3D11). Driver/compositor behavior and rendering cost can
still limit achieved FPS. No graphics-quality setting is reduced. The original
14 ms simulation step, networking, sunlight and combat rules are untouched.

## Validation

- Linux Release client/server build passes, with 35/35 software-offscreen tests
  and all 12 GPU fixtures also passing on the GTX 1050 Ti (580.178.04).
- Frozen-reference CPU equivalence across 20,000 randomized matrices/bounds in
  both depth conventions, explicit boundary and exceptional-value cases.
- Hidden GPU world/cascade tests verify inside/outside/inside matrix changes,
  pixel/depth output and draw/rejection counts. Existing solar and skinned tests
  retain coverage of animation and current-frame shadows.
- F9 layout uses real font metrics/rasterization in a memory surface at widths
  800, 1920 and 2560, with 13/18-pixel fonts and long model paths; assertions check
  width, vertical separation, shadow alignment and path preservation.
- Presentation-policy tests cover defaults, all modes, case handling and invalid
  limits. Diagnostics tests cover averaging, first-frame state and reset.
- MinGW x64 syntax checks cover shared render, D3D11 and UI units. Native Windows
  rendering/performance remains unverified.
- Pipeline smoke RGBA remains identical to C7:
  `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.

Local artifacts: `/tmp/priston-stage-c8-{build,tests,nvidia,mingw}.log`,
`/tmp/priston-stage-c8-clip-benchmark-{1,2}.log`,
`/tmp/priston-stage-c8-f9.png` (synthetic layout fixture, not a gameplay FPS sample).
The user confirmed the initial F9 layout in a gameplay screenshot; the subsequent
list-position and presentation-policy adjustments still require a new game run.
