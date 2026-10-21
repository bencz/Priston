# Modernization Stage A: source and build inventory

Stage A's inventory work creates no new runtime behavior, moves no files,
changes no packet definitions, and changes no CMake target. Run:

```text
python3 tools/audit_source_inventory.py --output docs/reviews/stage-a-source-inventory.json
```

The JSON report is deterministic: paths and collections are sorted, each file
has line count and a SHA-256 of its raw bytes, and compile activity is marked
`active` only when that file appears in `compile_commands.json`. Without a
compilation database, activity is `unknown`; directory names are not treated
as proof of target membership. Headers absent from the database are reported
as `header-not-translation-unit`. The report records CMake references, active
preprocessor domain conditionals, and a conservative domain suggestion.

The current build inventory is intentionally mixed. `src/CMakeLists.txt`
globs the root source tree, appends server sources to both game executable
roles, and applies `_W_SERVER` to the server target. Any future domain folder
must preserve those conditionals and source membership until a later approved
stage proves ownership. Suggested domains are transport, protocol, world,
actors, combat, social, persistence, UI, and platform; they are organizational
boundaries, not client/server partitions.

The fixed validation envelope for later stages is GTX 1050 Ti, i9-11900K,
1080p, quality settings fixed, MSAA 8x, and 100 active actors, on Linux and
Windows.
Each stage is a separate branch with review approval before the next stage.
Packet layout, protocol behavior, game rules, and simulation cadence are hard
constraints. No networking backend replacement belongs in Stage A.

Known pitfalls captured by this stage:

- The legacy source map references conceptual `src/shared` and `src/client`
  paths that do not match the current physical source tree.
- The current CTest registration has five named tests in the normal Linux
  configuration, with some fixture-dependent tests conditional.
- No active queue race is claimed. `PushTransSendSocket` and
  `PushTransRecvSocket` have callers in `smwsock.cpp` (lines 1117 and 1143)
  under the transport critical-section flow; this audit found no proven race.
- A compile database is required before making claims about active target
  membership. CMake globbing and comments alone are insufficient evidence.

`tools/capture_render_baseline.py` creates a separate render evidence manifest
from a required CSV metrics artifact, binary, scene description, and verified
entity count, with optional hashed `ptReg` config and repeatable raw-byte asset
hashes. It records repository identity, dirty diff hash, and Python platform
metadata without embedding artifact contents. Output uses exclusive creation.
This is evidence packaging, not deterministic render replay; replay capture
architecture is deferred to Stage C. The tool does not launch the game, alter
configuration, or access the network.

## Runtime measurements

The optional recorder is enabled by the `DevFrameMetrics` key of
`bin/Client/ptReg.rgx` naming a **new** CSV file. Existing captures are refused.
Remove the key for normal play. `DevMetricsScene` and `DevMetricsEntityCount`
attach operator-supplied scene labels; they do not spawn, count, or change
gameplay entities. See
[developer settings](../data/ini-and-config.md#graphics-settings-ptregrgx).

Example `ptReg.rgx` lines, using your existing windowed configuration:

```text
DevFrameMetrics=/tmp/priston-baseline-01.csv
DevMetricsScene=ricarten-fixed-camera
```

Close the client normally so the writer drains its queue and records completion.
The instrumentation never changes fullscreen, resolution, VSync or MSAA settings.
Record the actual visible entity count separately; resource submissions include
body/equipment/other actor resources and are not a population count.

```sh
python3 tools/analyze_frame_metrics.py /tmp/priston-baseline-01.csv \
  --warmup-seconds 10 --tail-frames 16
```

GPU timestamps are collected asynchronously in a bounded 16-frame query ring.
A busy ring skips measurement rather than overwriting a pending query or stalling
the GPU. Results retain their originating frame ID. World, shadow cascades 0–2,
post-processing and UI are separate scopes in the **existing** submission order.
The current world pass samples previously produced shadow maps; Stage A does not
change that ordering. Scope durations are not a measurement of total GPU frame
latency. Unsupported or invalid query results are absent, never fabricated as zero.
The final pending tail can be excluded explicitly (0–16 frames); interior holes
still fail strict coverage checks. `--cpu-only` allows diagnostic summaries with
partial GPU coverage, but cannot bypass the evidence checks for `--claim-fps`.

CPU samples distinguish accumulated simulation work, render submission, Present,
and the interval between completed presentations. The first interval is omitted
from analysis. Present includes driver/VSync waiting; it is not GPU execution time.
Renderer counters cover world draws, triangles and constant uploads; world-cache
texture bytes are an estimate excluding UI textures, render targets and driver
allocations. Optional collection itself has overhead, including counter traversal
and CSV formatting; compare the same profiling configuration before and after.

The writer has bounded buffering and a background I/O thread. Saturation is
reported as dropped rows and invalidates performance claims; shutdown drains the
queue. The analyzer reports interpolated p50/p95/p99 frame intervals and defines
1% low FPS as 1000 divided by the mean of the slowest ceil(N/100) frame intervals.
It rejects incomplete captures, unavailable required passes, unverified conditions
and unsupported FPS/MSAA claims. No 144 FPS claim is made by this implementation.

## Domain migration map and review gates

| Stage | Source areas | Review evidence |
| --- | --- | --- |
| A — baseline | `engine/Render/profiling`, backend queries, tools and tests | Optional instrumentation, source inventory, evidence manifests; no gameplay changes |
| B — lifetime and binary boundaries | `character.cpp`, `Server/OnSever.cpp`, `record.cpp`, `smLib3d`, packet/file structures | Ownership fixes, explicit disk/wire layouts, x64 checks preserving byte compatibility |
| C — render scene and passes | `Drawsub.cpp`, `playsub.cpp`, `engine/Render/RenderTypes.h`, backend renderers | Extract frame-owned render data, reproducible replay, explicit pass ordering, matching images |
| D — visual quality | `engine/Render/{opengl,d3d}`, shadow/filter shaders | Cascade stability, transparency, lighting, MSAA and regression scenes on actual GPUs |
| E — measured hot paths | `engine/Core`, `smLib3d`, animation/material submission | Profiles first; scalar/SIMD parity and repeated CPU/GPU comparisons |
| F — transport organization | `smwsock.cpp`, `netplay.cpp`, `Server/OnSever.cpp`, platform sockets | Preserve framing, wakeups, ordering and backpressure before epoll/IOCP changes |
| G — legacy façade retirement | `GameRenderDevice`, projected primitives, legacy draw callers | Remove remaining DX7/8 dependency through validated modern contracts |

Destination domains may contain code for both executables. Existing `_W_SERVER`
selection and CMake source membership remain authoritative throughout migration.
Large translation units should be split by proven responsibility and callers,
not solely by line count. Disk/packet fields must retain their original widths
when runtime pointers and ownership migrate to x64-safe representations.

Confirmed candidates for Stage B include array allocations in character/server
cleanup paired with scalar deletion. Audit candidates inside comments or disabled
anti-cheat blocks are not active bugs. No fixes from later stages are included in
this branch. Each stage gets its own branch; merge and continuation require the
owner's approval of the completed stage.

## Validation of this stage

- Release build: client and server compile successfully with GCC 16.2.1.
- `SDL_VIDEODRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1 ctest --test-dir build --output-on-failure`:
  10/10 tests passed, including the GPU timestamp ring test (not skipped).
- Windows x64: MinGW syntax checks passed for the D3D11 profiler, shared
  recorder, integration header and portable recorder tests. This does not replace
  running D3D11 on Windows hardware.
- The owner tested gameplay on the Stage A build and reported it working.
- No fixed-scene hardware FPS baseline or AAA-quality result has been established.
  The current capture tool packages evidence; deterministic scene replay and
  new render-pass/shader implementations remain work for subsequent stages.
