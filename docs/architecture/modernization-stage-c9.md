# C9: GPU diagnostics and UI submission

C8 was merged and pushed at `37f7876`. This increment completes presentation
diagnostics for stage D, not the 144 FPS target. No sub-agents were used.
After user approval, C9 and D1 were merged and pushed to main at `d911a04`.

## Gameplay evidence

The user's 1920x1011 MSAA 8x captures show 34–37 FPS, CPU submission 10–12 ms
and CPU Present 16–18 ms with swap interval zero, including a slow frame with
no shadow draws. Present duration cannot separate GPU work from compositor waits.
The subsequent F9 screenshot reports GPU spans: frame 26.70 ms, world 24.16 ms,
shadows 0.40/0.62/0.27 ms, post 0.00 ms, UI 1.21 ms, one frame old. This is a
single delayed sample, not a route benchmark. World includes effects, screen
commands and idle gaps. Shadow receiver filtering belongs to world; the three
shadow spans measure map generation only.

## Implementation

F9 requests the existing asynchronous profiler at the next frame boundary,
independently of CSV. Queries are off when both are disabled. Objects are
allocated once on demand and retained until shutdown. Pending ring slots are
skipped, never waited on or overwritten. Newest source IDs win over ring storage
order. A new F9 session excludes old results. The overlay reports sample age and
`n/a` for missing passes, without carrying old shadow timings into night scenes.

The new frame span starts before clearing and ends after final UI, before swap.
Spans can overlap and include GPU idle time; they are not additive busy times.
CSV adds `frame` without changing existing pass indices. D3D11 retains its
non-flushing timestamp/disjoint queries. Native Windows runtime is unverified.

OpenGL UI installs seven vertex attributes once in its owned VAO. Each flush
avoids seven enables, seven pointer definitions and seven disables. Vertex
contents, draw order, blend/depth/alpha state and buffer storage policy remain.

## Validation and limits

GTX 1050 Ti, driver 580.178.04, hidden 64x64 fixture: 256 alternating triangle/
quad batches, 100 frames per sample, seven samples after 50 warmup frames. GPU
completion is forced only at sample boundaries in the benchmark, never runtime.

| Run | Before median ms | After median ms |
| --- | ---: | ---: |
| 1 | 0.246258 | 0.194286 |
| 2 | 0.251957 | 0.193433 |

[Raw samples](../benchmarks/stage-c9-ui-submission.csv). About 0.05–0.06 ms saved
in this synthetic workload does not explain the full gameplay bottleneck.
Pixel hash `6864484826621489027` matches before/after. Fixtures exercise batch
transitions, unrelated VAOs and renderer reinitialization.

Linux Release client/server build, 37/37 software-offscreen tests and 14/14 GPU
tests on NVIDIA pass. MinGW x64 syntax checks pass for changed shared/D3D11 units.
The diagnostics test holds query availability false, saturates the ring, checks
no read/overwrite, toggles F9 mid-frame and verifies source IDs and absent passes.
F9 layout uses real font metrics. Local logs: `/tmp/priston-c9-{build,tests,nvidia,mingw}.log`.

No shader, MSAA, material, sunlight, simulation or game-rule changes in C9.
Stage D now targets world shading/submission and reported shadow waves, with
TestEngine as read-only reference. Remaining stage C capture/replay opportunities
remain on the backlog; they are not claimed complete.
