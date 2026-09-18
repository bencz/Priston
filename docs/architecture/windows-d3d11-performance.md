# Windows x64 / D3D11: first measured performance fixes

## GDI upload buffer reuse, 2026-09-18

`GameSurface::ReleaseDC` previously allocated and initialized a packed RGBA
vector for every screen text upload. Each Windows surface now owns one scratch
vector that grows only when a larger crop is needed. Smaller crops overwrite
the required prefix without shrinking/initializing the unused tail. Resize
releases the old scratch storage; surface destruction releases it normally.
This retains scratch memory between draws in exchange for removing repeated
allocation/free operations.

The upload consumes these CPU bytes synchronously. Deferred HUD commands keep
their existing, separate GPU texture slots, so reusing the CPU scratch vector
does not overwrite earlier labels. Cropping, channel conversion, alpha repair,
row copies, draw order and GPU resource lifetime are unchanged. The production
change is entirely within Windows branches; Linux's atlas text path is unchanged.

The old `PristonWindowsGdiTextTests --benchmark` uses an unattached surface and
does not enter this upload branch. The new `--benchmark-upload` initializes the
real render bridge in a hidden window, submits 32 labels/frame at 1920x1009,
and measures GetDC/GDI text/crop packing/upload. Deferred draws and presentation
are outside the timer. Seven 100-frame samples per run, three runs per version,
alternate baseline/updated ordering. Both binaries use the same fixture and
test-only allocation counter; sample zero is excluded from medians.

| Measurement per 32-label frame | Before | After |
| --- | ---: | ---: |
| Unaligned C++ new calls on the submitting thread, steady state | 32 | 0 |
| Median CPU time for the measured path | 0.720 ms | 0.726 ms |
| CPU sample range, excluding warmup | 0.692-0.762 ms | 0.679-0.762 ms |

The confirmed benefit is removal of repeated C++ allocations after warmup.
Timing ranges overlap; no latency reduction or whole-game FPS gain is claimed.
The counter excludes native GDI/driver allocations, aligned allocations and
background threads. Raw samples:
[windows-gdi-buffer-20260918.csv](../benchmarks/windows-gdi-buffer-20260918.csv).

Existing tests compare glyph pixels/alpha, clipped/black/colored text and
untouched surfaces, including D3D11 pixel readback. A new bridge smoke check
exercises several pending labels, varying crop sizes, empty DCs and surface
resize; it traverses the actual upload path but does not read back the complete
composited bridge frame. This pass still needs live visual validation.
Client and server Release builds succeeded on Windows x64/D3D11 and Linux
x64/OpenGL. All 28 Windows and 48 Linux tests passed, including 18 Linux
GPU-labelled tests with offscreen software OpenGL.

## CPU follow-up, pass 2, 2026-09-18

Scope: reduce diagnostic formatting and repeated UI uploads without changing
game rules, simulation/attack timing, collision, networking, draw order, shaders
or quality settings. The preceding capture identified diagnostic formatting
and UI submission as measurable work. GDI text retention and world-resource
pin deduplication remain separate candidates requiring their own evidence.

### Changes

`FrameMetrics.cpp` now formats numbers with C++17 `std::to_chars`, preserving
the existing nine significant digits, empty nonfinite CPU values and omitted
nonfinite GPU rows. Conversion is locale-independent, as documented in
[Microsoft's charconv reference](https://learn.microsoft.com/en-us/cpp/standard-library/charconv-functions).
Rows reserve their storage and transfer it into the writer queue with a move;
the byte budget, row order, drop accounting, flush protocol and asynchronous
file writer remain unchanged. This optimization benefits opt-in CSV recording
on both Windows and Linux; normal runs with recording disabled do not execute
the formatter.

`D3D11UiRenderer` reuses the existing `ConstantBufferCache` abstraction to skip
byte-identical constant uploads within each UI pass. The HLSL payload is now a
private renderer type with its 80-byte layout assertion. Upload/error handling
is in `UpdateConstants`; `Flush` retains vertex upload, texture binding and
draw order. Changed payloads still use WRITE_DISCARD. Cache validity is committed
only after successful Map/Unmap and reset on every Begin and Shutdown, so a new
pass or command list starts with an upload and restores all pipeline bindings.
Different textures still bind separately even when their constants match.
OpenGL's submission implementation is unchanged.

### Isolated measurements

Windows x64 Release, i9-11900K / GTX 1050 Ti. Exclude sample zero in each run:

| Fixture | Before median | After median | Reduction |
| --- | ---: | ---: | ---: |
| One CPU CSV row + seven GPU rows | 16.905 us/frame | 6.415 us/frame | 62% |
| UI submission with alternating textures and equal constants | 0.2522 us/batch | 0.2099 us/batch | 17% |

`PristonFrameMetricsTests --benchmark` records 1,024 synthetic frames per
sample, seven samples. Queue drains are outside the timed producer calls;
the test checks all 8,192 data rows are present and no drops occurred.
`PristonD3D11UiSubmissionTests --benchmark` submits 65,536 one-pixel quads per
sample, split into 128 passes of 512 texture changes. GPU readback drains each
pass outside the timer. Three runs of seven samples per version alternate
before/after ordering. Both binaries use the same extended pixel tests and
benchmark; the baseline uses the preceding renderer source. This measures CPU
submission in a small fixture, not complete game rendering or GPU throughput.
The short preliminary UI measurement was noisy and is not used for the claim.
Raw samples: [cpu-pass2-20260918.csv](../benchmarks/cpu-pass2-20260918.csv).

### Validation

The CSV test compares complete output with an independent classic-locale
stream reference for 512 deterministic double values, including extreme
finite values, denormals, signed zero, infinities and NaN, with maximum-width
integer counters and a comma-decimal process locale. Existing sustained-write,
flush visibility and no-overwrite checks remain in place.

The UI test reads rendered pixels after alpha-threshold changes, textured and
solid draws, different textures with matching constants, viewport changes,
external ClearState and renderer reinitialization. It passes with both the
baseline and optimized implementations. Full client/server builds succeeded
on Windows x64/D3D11 and Linux x64/OpenGL; all 28 Windows and 48 Linux tests
passed, including the new Windows UI pixel test and 18 Linux GPU-labelled
tests using offscreen software OpenGL. The user subsequently reported no
apparent problems with this pass; no whole-game FPS gain is claimed.

## CPU follow-up, 2026-09-18

The second review follows the frame loop, GDI conversion, mutable UI uploads,
texture ownership/statistics, deferred world capture, actor animation and
fixed-point SIMD. It covers these performance paths, not every gameplay branch.

The user supplied a scene with multiple attacking monsters. A local sampler
captured 1,276 main-thread stacks and 1,279 NVIDIA worker-thread stacks over
approximately 20 seconds. Release linker maps resolve application functions;
inlined calls and driver internals are not individually attributed. These are
wall-time samples, including sleeping, not ETW CPU-running samples. WPR could
not acquire the system profiling privilege even outside the sandbox.

Main-thread observations included 822 stacks in presentation pacing (waiting),
41 leaf samples in `D3D11TextureCache::ResidentBytes`, 54 inclusive samples in
`GameSurface::ReleaseDC`, and 15 first-application frames in UI texture updates.
This supports investigating bookkeeping and resource churn before widening all
math to AVX. An initial CSV capture was unusable because the server inherited
the same exclusive trace path; subsequent launches give only the client its
own trace file. No before/after whole-game CPU percentage is claimed from that
initial capture.

| Area reviewed | Finding and action |
| --- | --- |
| `WinMain.cpp`, `PresentationPacing.cpp` | Simulation deadlines remain separate from presentation. Most wall samples were sleeping; changing the tick rate or FPS cap would change the comparison. |
| `D3D11TextureCache`, `OpenGLTextureCache` | `ResidentBytes()` walked every cached texture and mip level each frame, including with the overlay closed. Cache the result and invalidate on successful load, eviction and clear. Queries in unchanged frames become O(1). Pinned resources retain their existing lifetime and accounting semantics. |
| `D3D11UiTextureCache`, `PresentationPass.cpp` | Mutable images recreated an immutable texture and SRV for every update. Reuse dynamic resources with WRITE_DISCARD when dimensions match; copy each row using the mapped pitch. Resize and conversion from an immutable image replace resources transactionally. Keep the existing world-command flush before mutation. |
| `OpenGLUiTextureCache` | Already reuses storage with `glTexSubImage2D` for unchanged dimensions. Its pixels and upload behavior remain the same; the common call now passes the backend context explicitly. |
| `smmatrix.cpp`, `CpuFeatures.cpp` | Runtime SSE4.1 dispatch already exists. Compute four output columns in SIMD lanes instead of horizontally reducing four separate dot products. Reverse multiplication reuses the same kernel with swapped operands. Preserve wrap, per-product shifts, aliases, scalar fallback and non-x86 compilation. No AVX minimum is introduced. |
| `WorldFrameResources.cpp`, actor resources | Capture reuses vector capacities and pins resources for deferred replay. Pin lookups and batch-state copies remain visible candidates; removing ownership without a replacement would invalidate captured draws. |
| `D3D11StageRenderer`, UI renderer | Stage constant uploads already have an equality cache. UI still uploads constants on each batch flush. Further state caching must respect transitions between world, projected effects, UI and shadow passes. |
| GDI and effects | Rasterization/conversion still consume time. Retaining unchanged text pixels and reducing effect allocations are candidates for the next measured pass. They require visual/order/lifetime coverage; they were not broadly rewritten here. |

### Isolated measurements

On the same i9-11900K / GTX 1050 Ti host, Release x64 MSVC, excluding sample zero:

| Fixture | Previous median | Updated median |
| --- | ---: | ---: |
| Fixed-point 4x4 matrix multiplication, 1 million calls/sample | 14.033 ns | 6.885 ns |
| 256x32 RGBA UI upload, 4,000 updates/sample, hardware D3D11 | 7.165 us | 5.246 us |

The UI fixture compares the former create-texture/create-SRV operation with
same-size dynamic updates; it does not draw a whole game scene. The matrix
fixture exercises the actual runtime-dispatched function. These are local
operation gains, not a claim that game CPU usage or frame time is halved.
Raw samples: [cpu-pass1-20260918.csv](../benchmarks/cpu-pass1-20260918.csv).

`PristonFixedMatrixTests --benchmark` validates 10,000 deterministic matrix
pairs at both fixed-point scales, both multiplication orders, output aliases
and full 32-bit overflow against an independent unsigned reference.
`PristonD3D11TextureUpdateTests --benchmark` validates row-pitch handling,
alpha, queued old/new readbacks, resource reuse, resize, invalid updates and
cache ownership accounting before running the upload measurement. Its default
test path uses WARP; benchmark mode uses hardware. OpenGL snapshot tests also
verify accounting across shared owners, pins, eviction, reload and clear.

### Validation and remaining measurement limits

Release builds succeeded for client and server on Windows x64/D3D11 and
Linux x64/OpenGL. CTest passed 27/27 Windows tests and 48/48 Linux tests,
including 18 GPU-labelled tests with offscreen software OpenGL. The user
confirmed normal text, UI, effects and animation during combat on the updated
Windows client. The last shutdown log recorded 312 ms including save reply.

A second 20-second main-thread capture contained 1,272 stacks: 738 included
presentation pacing, 65 included GDI ReleaseDC, and none resolved to
ResidentBytes. UI texture updates appeared as the first application function
in eight samples. The scene was live combat, not deterministic replay; these
counts demonstrate remaining work, not a controlled percentage speedup.

Ten two-second process CPU samples with foreground checks at both endpoints
ranged from 3.07% to 6.73% of the host's 16 logical processors. Automated tests
ran concurrently during that interval. CSV tracing was enabled only in this
updated run; profiling itself appeared in 93 stacks through RenderFrameMetrics
Poll, including 53 through WriteGpu. The earlier trace had failed to open.
Consequently these process CPU samples cannot substantiate a before/after
comparison. A later attempted process sample after the client exited is invalid
and excluded. Normal launches without PRISTON_FRAME_METRICS avoid CSV work.

The complete CSV contains changing activity/focus and unknown entity counts;
its aggregate FPS is not a fixed combat-scene benchmark. Next measurements
should isolate GDI text work and capture/replay costs with identical capture
settings, FPS cap and scene load, without concurrent build/test work.

Dynamic texture update semantics follow Microsoft's
[dynamic resource guidance](https://learn.microsoft.com/en-us/windows/win32/direct3d11/how-to--use-dynamic-resources).

## Scope and ownership

This review follows the current [code map](code-map.md) and
[render pipeline](render-pipeline.md), including the application loop, GDI
bridge, scene capture/replay, both renderer backends, resource uploads,
profiling, socket dispatch, save acknowledgement and shutdown. It is not a
claim that every gameplay path or all 842 inventoried files have been tested.

| Path | Responsibility and finding |
| --- | --- |
| `app/WinMain.cpp`, `PresentationPacing.cpp` | Fixed simulation deadlines and independent presentation pacing. The limiter sleeps; no busy-wait was found. Inactive windows retain the existing 200 ms throttle. |
| `compat/render/GameRenderDevice.cpp` | Windows GDI produces bitmap overlays; Linux emits font-atlas commands. Whole-screen conversion per Windows DC was the measured bottleneck. |
| `render/scene/RenderSystem.cpp`, `render/passes/*` | Capture preserves world/material ordering; shadows, replay, post-processing and final UI have distinct owners. Removing passes based only on draw counts would change rendering. |
| `D3D11StageRenderer.cpp`, `D3D11Mesh.cpp` | Dynamic constants/palettes/geometry use discard updates; byte-identical stage constants are already cached. Further batching requires matching material, depth, blend, palette and cascade state. |
| `D3D11UiTextureCache.cpp`, `PresentationPass.cpp` | The initial review found mutable UI updates recreating immutable textures. The September 18 follow-up above reuses same-size dynamic resources while preserving the world flush. |
| `D3D11FilterEffect.cpp`, `D3D11ShadowMap.cpp`, HLSL shaders | Scene targets are reused at a stable resolution; MSAA resolve, authored post effects and all three shadow cascades remain enabled. |
| `render/profiling/RenderFrameMetrics.h`, `D3D11GpuFrameProfiler.cpp` | GPU queries are polled with DONOTFLUSH. Timestamp spans include pipeline idle time and are not GPU utilization percentages. |
| `network/dispatch/netplay.cpp`, `persistence/characters/record.cpp` | Exit requests a character save and waits for RECORDRESULT. Save success must remain authoritative; reducing the timeout would hide missing replies. |
| `WinInt/WinIntThread.cpp`, `WavIntHttp.cpp` | Shutdown joins the NPC audio worker. The synchronous HTTP transfer/retry path needs cancellation testing. |

## GDI damage instead of full-screen conversion

Commit `4346c87` restored native Windows text alpha. Its bitmap bridge still
cleared and converted every pixel on every screen GetDC/ReleaseDC. A small
name label on a 1920x1009 screen therefore processed almost two million
pixels twice, and the HUD performs many such calls.

The optimized path enables native GDI damage accumulation with SetBoundsRect.
On release it flushes GDI, obtains the changed rectangle, clips it to the
surface and converts only that region. The next acquisition clears that
previous region. Initial allocation still initializes the full bitmap once.
Explicit CPU surfaces retain the full-bitmap path, and failure to retrieve
damage falls back to it. Per-frame overlay textures keep deferred UI pixels
intact until presentation. Fonts, colors, alpha repair and draw order remain
the same. All implementation changes are inside `_WIN32` branches.

The native API contract is documented by Microsoft:
[SetBoundsRect](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setboundsrect)
and [GetBoundsRect](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getboundsrect).

## Measurements, 2026-09-17

`PristonWindowsGdiTextTests --benchmark` measures 32 native text DC cycles per
synthetic frame at 1920x1009, ten frames/sample, six samples. It exercises CPU
rasterization/conversion without scene rendering, GPU upload or Present.
Font creation is included on both sides. Sample zero includes initial DIB
allocation; the five later samples are the steady-state comparison.

- Before: median **227.72 ms** per synthetic frame.
- After: median **0.554 ms** per synthetic frame.
- Raw samples: [windows-gdi-damage.csv](../benchmarks/windows-gdi-damage.csv).
- Host: i9-11900K, Windows x64, MSVC 19.51 Release. GPU: GTX 1050 Ti,
  driver 581.57, although this CPU fixture does not submit GPU draws.

The user's running client improved from a screenshot of 3.1 FPS / 317.30 ms
CPU submission to 143.1 FPS / 5.81 ms CPU submission, with a 144 FPS cap.
Both screenshots use 1920x1009 and MSAA 8. Camera, world time and draw counts
differ, so they confirm recovery in the game but are not a controlled
same-frame speedup ratio. The second screenshot reports GPU frame 4.32 ms,
world 2.33 ms, post 0.27 ms and UI 0.08 ms.

Six focused process-time samples measured 5.50-6.39% of the host's 16 logical
processors, approximately 0.88-1.02 CPU core equivalents. This is a baseline
for further reductions, not a claim that CPU optimization is complete.

## Validation

- Native Windows regression compares screen and dynamic bitmaps, including
  white/colored/black Comic Sans MS, TextOut and DrawText, clipped/moved text,
  consecutive DCs, untouched alpha and empty contexts.
- D3D11 WARP readback checks the text composited over a colored background.
- Linux x64 Release client/server and tests build with GCC 14.2 in Debian WSL.
  All **43 tests** pass using `SDL_VIDEODRIVER=offscreen` and
  `LIBGL_ALWAYS_SOFTWARE=1`, including 18 GPU-labelled tests. This validates
  compatibility, not native Linux GPU performance.

Next changes should measure repeated UI texture allocation, GDI rasterization
versus retained text, and CPU replay/state submission separately. Do not lower
MSAA, disable shadows or change gameplay timing to report a performance gain.

## Quit Game: crash after the measured cleanup

The in-game trace received the server's successful RECORDRESULT in 16 ms and
finished world/network/graphics cleanup in 250 ms. Nevertheless, a fresh
opening-screen client took 4.6-4.9 seconds to terminate, with exit status
`0xc0000005`. Windows Error Reporting recorded an access violation. This
reproduction required no server login, ruling out a save timeout for that case.

The crash dumps and matching linker maps identified late global destructors:
`SkyBackGround`, `EffectMgr` and, after login, `HoPCBangPetManager`. Their patterns released material references
through `smTexture.Delete()` after the global texture registry had destroyed
its critical section. This is a cross-translation-unit destruction-order bug,
not a DX11-specific graphics call.

`CloseD3d()` now stops the media player and releases effects, both pet systems
and sky while audio, the texture registry and renderer are alive.
`HoEffectMgr::Shutdown()` is repeatable and clears its owned pattern
pointers, so its later destructor has no texture resources left to access.
After the change, the opening-screen reproduction exited in **165 ms with
status 0**. An initial in-world retest exposed the pet owner; after including
both pet systems, the user confirmed a quick Quit Game after entering the world.
The final in-world phase trace measured 281 ms with a successful save reply,
and no new Windows crash dump was produced in that retest.
Server save acknowledgement and its existing timeout remain unchanged.

Run `powershell -File tools/test-windows-client-shutdown.ps1` with assets present
and no client running to repeat the actual-process regression. It checks both
time to process exit and exit status, including global destructors that the
in-process phase trace cannot measure. A logged cleanup duration alone must
never be interpreted as successful process shutdown.

## City CPU baseline, 2026-09-18

At commit `7fa4b9f`, the user stood in town without moving character/camera.
The diagnostic overlay and frame CSV recording were off; the configured 144 FPS
cap and graphics settings were retained. Process CPU time was sampled over
15 two-second intervals, normalized to the machine's 16 logical processors.
The 12 intervals with focus at both boundaries averaged **4.475% total CPU**
(3.883-5.151%). The first three intervals were excluded because focus was absent
or changed. Focus was checked at interval boundaries, not continuously. The
legacy `DispRender` counter read 146-147; it is an approximate game counter,
not a presentation timestamp measurement.

Raw readings: [city baseline CSV](../benchmarks/cpu-city-baseline-20260918.csv).
No builds, tests or stack sampling ran during the CPU collection. A subsequent
wall-time stack capture included background waits and is not a reliable CPU
attribution. This is a baseline, not proof of an optimization gain. The shadow
correction prepared afterwards requires visual acceptance and makes no claim of
reducing CPU consumption; further controlled CPU profiling remains necessary.
