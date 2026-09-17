# Windows x64 / D3D11: first measured performance fixes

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
| `D3D11UiTextureCache.cpp`, `PresentationPass.cpp` | Mutable UI updates recreate immutable textures and can flush captured world work. A candidate for a separately measured resource-reuse change; unchanged here. |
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
