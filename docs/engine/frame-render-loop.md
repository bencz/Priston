# Frame Render Loop & Draw Order

## Purpose

This document describes the top-level per-frame assembly that ties the entire smLib3d engine together. It traces the execution path from the Win32 message loop in `src/app/WinMain.cpp` through frame timing, game-logic updates, 3D scene rendering (sky, stage geometry, opaque characters, alpha characters, shadows, particles, special effects), fullscreen post-processing, 2D UI overlay (`sinbaram`), and the final page-flip. This is the integrative document: every subsystem encountered here is cross-referenced to its dedicated engine doc.

---

## Key Files

### Active environment timing contract

The detailed historical pass descriptions below retain the software/DX7-era
names and locations. The active world entry point is `src/app/WorldPresentation.cpp`;
GPU passes are in `src/render`. See [render pipeline](../architecture/render-pipeline.md)
for the modern draw/capture/replay ownership and backend contracts.

The environment's time source is the maintained, server-synchronized game clock
in `app/playmain.cpp`, not presentation FPS or a renderer accumulator. Constants
in `game/world/GameTime.h` are shared with the server. Day begins at 04:00, glow
at 22:00 and night at 23:00. WorldPresentation takes one interpolated minute
sample and derives environmental RGB, the sun/moon direction and shadow enablement
from it. The sun arc has solar noon at 12:00 and runs until 23:00; the moon
returns across the sky until 04:00. Both reuse the directional cascades, with
ten-game-minute fades at the night endpoints and a cool ambient-to-direct
transfer that does not increase the full-incidence night brightness. A sub-minute
read is capped below one minute; it cannot change the shared clock's hour.

During each four-tick ambient update, PlayMain first asks
`HoSky::ApplyOutdoorLighting` to sample ordinary outdoor base lighting.
RGB offsets and darkness move together over ten game minutes using smoothstep;
authored warm color cannot increase `BackColor-DarkLevel` during darkening.
Cloud/rain domes select the current field's clock-dependent base-light profile,
not the dome's daylight darkness; the existing environmental resolver applies
weather transmission/tint. This keeps night lamps active during rain.
Unsupported/special skies and interiors return false and use the
retained per-tick interpolation/override path. Debug darkness is applied after
either path. Sky texture animation, rain effects and gameplay day/night flags
are not advanced by the environmental color resolver. See
[lighting and shadows](lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting)
and [clock ownership](../networking/client-netplay.md#world-clock-ownership)
for exact formulas, source fields, weather behavior and thresholds.

### Native sky models

`presentation/environment/HoSky.cpp` loads dome geometry through
`assets/models/PatternCache.cpp::LoadModel`. Each `skyResInfo` owns an immutable
native Model, a separate Pose and its resolved texture directory. The cached
asset is not mutated: sky preparation creates a presentation variant with
zero normals and constant RGB `(DEFAULT_BRIGHT + 48)/255 = 208/255`, matching
the sky's original zero-normal light baseline, and alpha 1. Opening profile 22
enables double-sided materials to retain both windings of its cloud domes.
The pose is evaluated at frame zero once; texture animation still uses renderer
time during submission.

Drawing retains the sky's existing color/alpha transitions, fog and camera
policy: model root at zero, camera `(0, min(y,150000)/8, 0)`, supplied camera
angles, depth writes disabled during the draw, then enabled. The original loop
reset position and angles before every layer's `SetPosi`, so layers do not
inherit the preceding layer's camera transform. `RenderDevice::DrawModel`
submits the model as a backdrop, disabling distance color clipping and using the
existing backdrop lighting/shadow policy. The old per-object CPU clip flags did
not affect the active GPU pattern path; native submission uses GPU clipping.
The preceding call to `smRender.SetCameraPosi` and restoration of global tint
and alpha-test threshold retain their original order for other producers.

`DestroyRes` releases the Pose before the Model. Captured render snapshots pin
their own resources. Load failure is logged and leaves that dome absent; it does
not change sky selection, weather state or fade timing. The runtime conversion
policy upgrades models/textures in place without source backups, so tests that
load real sky profiles must use an isolated asset copy.

### Historical location mapping

| Path | Role |
|------|------|
| `src/app/WinMain.cpp` | Win32 entry point, message loop, `PlayD3D()`, `smPlayD3D()`, `DrawGameState()`, `VirtualDrawGameState()` |
| `src/app/playmain.cpp` | `PlayMain()` (camera/input/AI update), `PlayPat3D()` (character/item logic), `DrawPat3D()` (opaque character render), `DrawPat3D_Alpha()` (alpha/vanish characters), `DrawPatShadow()` (shadow render), `DrawPat2D()` (motion blur + particles) |
| `src/presentation/effects/HoEffect.cpp` | `DrawEffect()` (particle/effect render), `MainEffect()` (effect logic update) |
| `src/presentation/environment/HoSky.cpp` | `DrawSky()`, `MainSky()`, sky background render |
| `src/app/HoLinkHeader.cpp` | `DrawOpening()`, `MainOpening()` for the login/opening screen |
| `src/app/sinMain.cpp` | `sinMain()` (UI logic update), `sinDraw()` (UI panels render) |
| `src/app/sinSubMain.cpp:180` | `DrawCursor()` |
| `smDsx.cpp` (removed) | `RenderDevice::BeginScene()`, `EndScene()`, `Flip()`, `InitRender()` |
| `smRend3d.cpp` (removed; now `src/render/scene/ProjectedGeometry.cpp`) | `smRENDER3D::RenderD3D()`, blend-mode dispatch (`SetD3DRendState`), `AlphaTestDepth`, `ZWriteAuto` |
| `FilterEffect.cpp` (removed; now `src/compat/render/GameFilterEffect.cpp`) | `RenderFilterEffect()`, `SetFilterEffect()`, render-target management for motion blur/brightness |
| `src/presentation/effects/Particle.cpp` | `DynLightApply()`, `DrawParticle()` |
| `src/presentation/ui/drawing/Drawsub.cpp` | `dsDrawTexImageFloat()`, `dsDrawColorBox()`, raw 2D blit helpers |
| `smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`) | `IncTextureFrame()` — advances animated-texture frame counter at end of render |

---

## Global Variables Controlling Render

| Variable | Type | Location | Meaning |
|----------|------|----------|---------|
| `GameMode` | `int` | `Winmain.cpp:255` | 0=none, 1=login/opening, 2=in-game |
| `fps` | `int` | `Winmain.cpp:1970` | Target logic update rate (default 70) |
| `FPS_TIME` | `#define` | `Winmain.cpp:1967` | `(1000/70)` = 14 ms per logic tick |
| `SimulationTicks` | `TickSchedule` | `WinMain.cpp` | Deadline of the next 14 ms logic tick, on `std::chrono::steady_clock` |
| `DispRender` / `RenderCnt` | `int` | `Winmain.cpp:2313–2431` | Measured render rate per second (display-only counter) |
| `DispMainLoop` / `MainLoopCount` | `int` | `Winmain.cpp:2316–2430` | Measured logic-tick rate per second |
| `DispInterface` | `int` | `Winmain.cpp:181` | If 0, suppress sinDraw UI (hotkey) |
| `DarkLevel` | `int` | `playmain.cpp:76` | Global darkness (0=day, >0=dungeon/night); dims `smRender.Color_R/G/B` by `-DarkLevel` |
| `BackColor_R/G/B` | `int` | `playmain.cpp:77–79` | Per-field colour bias added to `smRender.Color_*` |
| `smRender.Color_R/G/B/A` | `int` | `smRend3d` | Per-frame ambient light bias applied to vertex lighting |
| `smRender.bApplyRendObjLight` | `BOOL` | `smRend3d` | Whether to apply object-level lighting during render |
| `smRender.ZWriteAuto` | `BOOL` | `smRend3d` | When TRUE: auto-disable Z-write for transparent materials (Transparency > 0.2) |
| `smRender.AlphaTestDepth` | `int` | `smDsx.cpp:646` | Alpha-test reference value; default 60 at device init; `Drawsub.cpp:221,352` also sets 60 |
| `smRender.DeviceRendMode` | `BOOL` | `smDsx.cpp:648` | FALSE during D3D BeginScene/EndScene block; TRUE outside (software-path guard) |
| `RestoreFlag` | `int` | `Winmain.cpp:3362` | Triggers full texture restore after surface-lost |
| `ParkPlayMode` | `int` | `Winmain.cpp:2397–2418` | Special cinema/park mode: controls whether frames are actually rendered |
| `dwLastRenderTime` | `DWORD` | `Winmain.cpp:2420` | Timestamp of last render call |

---

## Frame Timing Architecture

### Fixed-Rate Logic + Variable-Rate Render

The engine separates *logic ticks* (fixed at ~70 Hz) from *render calls* (as fast as possible, typically matching logic).

**Logic tick rate:**
```
#define FPS_TIME  (1000/70)   // Winmain.cpp:1967 — 14 ms per tick
int fps = 70;                 // Winmain.cpp:1970
```

**Consequence:** All animation, movement, and AI state advance by exactly one tick per call to `PlayMain()` / `PlayPat3D()`. There is no delta-time scaling. If the machine is slow, ticks are accumulated and `PlayMain()` is called multiple times in a row before a single render.

### The Main Loop

```
WinMain() {                                           // Winmain.cpp:353
    ...
    while (1) {                                       // Winmain.cpp:742
        if (PeekMessage(...))  DispatchMessage(...);  // handle Win32 messages
        else {
            EnterCriticalSection(&cSection_Main);
            PlayD3D();                                // Winmain.cpp:760 — THE render/update function
            PlayRecvMessageQue();                     // process incoming network packets
            LeaveCriticalSection(&cSection_Main);
        }
        if (quit && ...) break;
    }
}
```

The message loop uses `PeekMessage` with `PM_REMOVE`, so it is non-blocking. When no messages are pending, `PlayD3D()` is called on each iteration.

---

## PlayD3D() — The Master Per-Frame Function

**Location:** `src/app/WinMain.cpp:2324`

This function has two distinct phases:
1. **Logic phase** — execute as many fixed-rate ticks as needed to catch up with wall-clock time.
2. **Render phase** — render one frame.

### Phase 1: Logic Accumulator

```cpp
void PlayD3D() {                                    // Winmain.cpp:2324
    DWORD dwTime = GetCurrentTime();
    // speed-hack detection

    const auto frameTime = TickSchedule::Clock::now();
    for (int due = SimulationTicks.Due(frameTime); due > 0; due--) {
        const CameraPose cameraBefore = CurrentCamera();
        switch (GameMode) {
        case 1:                                     // Login / opening screen
            if (MainOpening() == TRUE) SetGameMode(2);  // Winmain.cpp:2368
            break;
        case 2:                                     // In-game
            PlayMain();                             // camera + input + AI (Winmain.cpp:2372)
            sinMain();                              // UI logic (Winmain.cpp:2379)
            MainInterfaceParty(...);                // party invite menu logic
            if (BellatraEffectInitFlag)
                MainBellatraFontEffect();           // Bellatra event text effects
            break;
        }
        CaptureCameraTick(cameraBefore, CurrentCamera());
        MainLoopCount++;
    }
```

**Key consequence:** If the system falls behind (e.g. during a stall), multiple logic ticks are run to catch up, but only ONE render call follows. A frame more than 5 seconds behind runs no tick and starts the schedule over (`TickSchedule::kLongestStall`).

The schedule runs on `std::chrono::steady_clock`, not `GetCurrentTime()`: `GetTickCount` moves in steps of 15 or 16 ms
on Windows, which against 14 ms ticks would run no tick and two by turns. `dwTime` feeds only the speed-hack check and
the render gate.

### Phase 2: Render Gate

```cpp
    // Park/cinema mode: skip render on alternate frames or at intervals
    if (ParkPlayMode) { ... possibly return ... }   // Winmain.cpp:2397-2413
    else if (GetForegroundWindow() != hwnd)
        Sleep(200);                                  // yield when not focused

    // FPS counter update (1-second window)
    // ...

    switch (GameMode) {
    case 1:
        DrawOpening();                               // Winmain.cpp:2436
        renderDevice.Flip();
        return;
    }
```

For `GameMode == 2` (in-game), the render continues into the camera calculation and then calls `smPlayD3D()`.

### Drawing between ticks (GameMode 2 only)

The ticks are 14 ms (`TickSchedule::kStep`, 71.4 Hz) and the display shows frames at its own rate, so a frame
drawn right after the ticks showed one tick's motion or two (at 60 Hz one frame in five jumped two ticks: walking
juddered twelve times a second). `presentation/actors/ActorInterpolation.{h,cpp}` draws between them:

- `CaptureActorTick()` runs before each tick's `PlayMain()` and keeps every actor's (`lpCurPlayer` and the flagged
  `chrOtherPlayer[]`) serial, position, facing, animation frame and motion.
- Before the camera is computed, an `InterpolatedActors` scope covers the rest of `PlayD3D`: it moves each captured
  actor to `SimulationTicks.Share(frameTime)` of the way from its capture to its tick (0 when the last tick is
  due again, 1 when the next one is due), the facing the short way round and the frame only within one motion. An
  actor whose slot changed (another serial), that moved more than 64 units in the tick (a warp) or whose motion
  changed (for the frame) shows its tick.
- The scope's end restores the tick's values unless the drawing set its own (a debug camera turning the player),
  after `UnlockSpeedProtect`, which hashes the frame on both sides of the draw.
- The camera turns, tilts and zooms in the ticks (`any`, `anx`, `ViewAnx`, `dist`, `ViewDist`: the arrow keys, the
  mouse drag's `CaMovAngle`, the wheel's `whAnx`). `CaptureCameraTick` keeps each tick's change and an
  `InterpolatedCamera` scope draws the frame with the share of the last tick's change still to come taken back
  (`ShownCamera`, angles the short way round), restoring the tick's values after unless the frame set its own.

So the camera and every model move smoothly, while the simulation, what is sent to the server and the gameplay socket
queries (`GetAttackPoint`, `GetToolBipPoint`) only ever see whole ticks. Mouse picking takes the drawn positions (what
the player sees). Effects placed in the tick stay at tick positions, within one tick of the drawn actor.

### Camera Calculation (GameMode 2 only)

```cpp
    // Compute offset from player to camera position
    GetMoveLocation(0, 0, -(ViewDist<<FLOATNS), ViewAnx&ANGCLIP, any, 0);
    // ... apply to (pX, pY, pZ)

    // Wave camera effect (Winmain.cpp:2457-2480)
    // ...

    // Anti-cheat: compute skill checksum before render (Winmain.cpp:2543-2557)

    // Lock critical section for rendering
    EnterCriticalSection(&cDrawSection);
    smEnterTextureCriticalSection();

    smPlayD3D(pX, pY, pZ, (ViewAnx&ANGCLIP), (any&ANGCLIP), (anz&ANGCLIP)); // Winmain.cpp:2562

    // Anti-cheat: verify skill checksum unchanged (Winmain.cpp:2564-2585)

    LeaveCriticalSection(&cDrawSection);
    smLeaveTextureCriticalSection();
```

The critical section `cDrawSection` (separate from `cSection_Main`) guards all 3D rendering. Texture operations use a dedicated texture critical section (`smEnterTextureCriticalSection`).

---

## smPlayD3D() — The Scene Assembler

**Location:** `src/app/WinMain.cpp:4227`

This is the single function that assembles every visual layer of the in-game 3D frame. It runs entirely within the `cDrawSection` critical section.

### Preamble: Surface Lost Check

```cpp
void smPlayD3D(int x, int y, int z, int ax, int ay, int az) { // Winmain.cpp:4227
    if (renderDevice.lpDDSBack->IsLost() == DDERR_SURFACELOST || ...) {
        // restore surfaces and disconnect player (Winmain.cpp:4234-4244)
        RestoreFlag = TRUE;
        return;
    }
    if (RestoreFlag) { RestoreAll(); RestoreFlag = FALSE; }
```

`RestoreAll()` calls `RestoreTextures()` + `sinReload()` to reload all DirectDraw surface content after an Alt-Tab or device reset (`Winmain.cpp:3366-3398`).

### UI Render: DrawGameState / VirtualDrawGameState

```cpp
    SetRendSight();                                  // update view-distance (Winmain.cpp:4254)

    if (g_IsDxProjectZoomIn <= 0)
        DrawGameState();                             // Winmain.cpp:4257 — main UI path
    else
        VirtualDrawGameState();                      // Winmain.cpp:4259 — zoom-map mode
```

`DrawGameState()` runs **before** the 3D scene but **after** the back buffer has been prepared. It draws into the back buffer using GDI (`GetDC/ReleaseDC`) and D3D 2D draws for:
- Menu background bitmap (BltFast of `lpDDSMenu`)
- Character selection highlight / target cursor
- Item name labels
- Chat message boxes (sorted by Z depth, farthest-first: `Winmain.cpp:3673`)
- Skill charging bars
- Party UI (`DrawInterfaceParty`)
- `sinDraw()` — all UI panels (see [UI/sinbaram section](#sinbaram-ui-draw-order) below)
- Bellatra font effects
- IME composition display
- Debug overlays (debug build only)
- Disconnect/quit message boxes
- `renderDevice.Flip()` — **the frame is presented at the END of DrawGameState**

`VirtualDrawGameState()` is a stripped version used when the full-zoom-map mode is active (`g_IsDxProjectZoomIn > 0`); it only draws disconnect messages and a cursor, then flips (`Winmain.cpp:3444-3521`).

**Critical observation:** `DrawGameState()` calls `renderDevice.Flip()` at `Winmain.cpp:4218`, which presents the frame to the display. The 3D scene rendering that follows in `smPlayD3D()` is therefore drawing into the *next* frame's back buffer — that is, the 3D scene drawn later in the same `smPlayD3D()` call is presented on the *following* invocation of `DrawGameState()`.

### Ambient Light Setup

```cpp
    smRender.Color_R = -DarkLevel + BackColor_R;    // Winmain.cpp:4310
    smRender.Color_G = -DarkLevel + BackColor_G;
    smRender.Color_B = -DarkLevel + BackColor_B;
```

`DarkLevel` (0..255+) darkens the ambient colour. `BackColor_R/G/B` provides a per-field colour tint. The net value is clamped inside the vertex lighting arithmetic in `smRend3d.cpp`.

### Filter Effect Setup

```cpp
    if (GetFilterEffect()) {
        renderDevice.ClearViewport(D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET);
        ChangeRenderTarget(NEW_TARGET_BACK);         // render to off-screen texture
    }
    renderDevice.ClearViewport(D3DCLEAR_ZBUFFER | D3DCLEAR_TARGET); // Winmain.cpp:4331
```

When a filter effect is active (motion blur or brightness/contrast), the 3D scene is rendered to an off-screen 1024×1024 render target (`s_lpDDS_NewTarget_Back`) instead of the back buffer. A second `ClearViewport` unconditionally clears whichever target is current.

### Camera Matrix

```cpp
    if (ActionGameMode) {
        MakeTraceMatrix(&eTrace, x,y,z, x, lpCurPlayer->pY, 326711*fONE);
        smRender.OpenCameraPosi(x,y,z, &eTrace.eRotMatrix);
    } else if (!DebugPlayer) {
        MakeTraceMatrix(&eTrace, x,y,z, lpCurPlayer->pX, ey, lpCurPlayer->pZ);
        smRender.OpenCameraPosi(x,y,z, &eTrace.eRotMatrix);
    }
```

`MakeTraceMatrix` computes the view rotation matrix for a camera at `(x,y,z)` looking at the player position. `smRender.OpenCameraPosi` stores the camera state in the render system; it is matched by `smRender.CloseCameraPosi()` at the end of `smPlayD3D`.

### Dynamic Light Accumulation

```cpp
    smRender.ClearLight();                           // Winmain.cpp:4387
    // Add player torch/lamp light in darkness:
    if (DarkLevel > 0) {
        ap = DarkLevel + (DarkLevel >> 2);
        if (state == FIELD_STATE_DUNGEON) DarkLightRange = 400*fONE;
        else DarkLightRange = 260*fONE;
        smRender.AddDynamicLight(lpCurPlayer->pX, pY+32*fONE, pZ, ap,ap,ap, 0, DarkLightRange);
    }
    DynLightApply();                                 // Winmain.cpp:4411 — Particle.cpp:462
```

`DynLightApply()` applies particle-system dynamic lights to `smRender`. These are accumulated in `smRender.smRendLight[]` and applied to nearby vertices at render time.

---

## Scene Draw Order (GameMode 2, in-game)

The complete ordered sequence of rendering passes within a single `smPlayD3D()` call is:

### Pass 1: Sky (before BeginScene)

```cpp
    DrawSky(x, y, z, ax, ay, az);                   // Winmain.cpp:4413
```

**Function:** `src/presentation/environment/HoSky.cpp:959`

Draws the sky dome/backdrop. Skips draw for `FIELD_STATE_DUNGEON` and `FIELD_STATE_ROOM` (dungeons have no sky). The sky is rendered before `BeginScene()`, meaning it uses a separate scene (the sky system manages its own `BeginScene`/`EndScene` internally).

**Render states:** The sky background uses additive or alpha blending internally; the exact states depend on `SkyBackGround.Draw()` in `HoSky.cpp`.

### BeginScene Boundary 1

```cpp
    smRender.DeviceRendMode = FALSE;                 // Winmain.cpp:4415
    renderDevice.BeginScene();                       // smDsx.cpp:893
```

This is the primary `BeginScene`/`EndScene` block. `DeviceRendMode = FALSE` signals the software renderer that the D3D device is active.

### Pass 2: Opaque Characters and Items (3D, with per-vertex lighting)

```cpp
    if (smRender.m_FogIsRend && smRender.m_FogMode)
        renderDevice.SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);  // Winmain.cpp:4418

    smRender.bApplyRendObjLight = TRUE;
    DrawPat3D(x, y, z, ax, ay, az);                 // Winmain.cpp:4422
```

**Function:** `src/app/playmain.cpp:3449`

This pass renders the local player and all `chrOtherPlayer[]` entries in OPAQUE mode (i.e., `DisplayAlpha == 0` and `RendAlpha == 0` and `AttackIce == 0` and `!RenderLatter` and `PlayVanish <= 0`). It also renders all ground items (`scItems[]`).

For each character, `lpChar->Draw()` is called, which internally calls `smRENDER3D::RenderD3D()` on all meshes. The smRENDER3D system does:
1. Software transform (fixed-point, `FLOATNS`-shift), clipping, and perspective divide.
2. Vertex lighting against `smRender.smRendLight[]` (dynamic) and `pLight` (static directional).
3. Submission to D3D via `DrawPrimitive(D3DPT_TRIANGLELIST)` with `D3DFVF_TLVERTEX`.

Mouse-over selection is performed here by testing `pCursorPos` against each character's `RendRect2D` bounding box and depth `RendPoint.z`.

**Fog:** Linear fog is enabled via `D3DRENDERSTATE_FOGENABLE` if the device supports fog tables (`smRender.m_FogIsRend`) and a non-zero fog mode is active. Projection is set in `InitD3D()` via `D3D_SetProjectionMatrix` with near=20, far=4000 (`Winmain.cpp:3011`).

### Pass 3: Opaque Stage Geometry

```cpp
    smRender.bApplyRendObjLight = FALSE;
    NumPoly = DisplayStage(x, y, z, ax, ay, az);    // Winmain.cpp:4425
```

**Function:** `src/app/playmain.cpp:917`

Calls `smGameStage[cnt]->DrawStage2()` for up to two loaded stages (indices 0 and 1). For village stages with `DarkLevel > 0`, the ambient light is halved before drawing (`Color_R >>= 1` etc.). After `DrawStage2()`, calls:
- `DrawLightImage(smGameStage[cnt], x,y,z)` — lens flare / light halo sprites
- `smGameStage[cnt]->StageObject->Draw(...)` — stage objects (interactive props)

`ZWriteAuto = TRUE` for stage geometry, so transparent materials auto-disable Z-write.

**MipMap:** If `MipMapModeCreate` is set, `D3DTSS_MIPFILTER = D3DTFP_LINEAR` is applied before stage draw and restored to `D3DTFP_NONE` after (`Winmain.cpp:4980-4988`).

### Pass 4: Alpha/Transparent Characters

```cpp
    smRender.bApplyRendObjLight = TRUE;
    DrawPat3D_Alpha();                               // Winmain.cpp:4428
```

**Function:** `src/app/playmain.cpp:3817`

Draws characters that were deferred from Pass 2 because they have non-zero alpha state:
- `DisplayAlpha != 0` (globally semi-transparent)
- `RendAlpha != 0` (server-set translucency)
- `AttackIce != 0` (ice status effect)
- `RenderLatter = TRUE` (deferred by game logic)
- `PlayVanish > 0` (vanish/cloaking skill)

For vanished characters, `DisplayAlpha = -160` and optionally a second-pass scrolling texture (`SetItem2PassTexture`) is applied to create the shimmer effect.

Shadow-master skill ghost trails are rendered here: up to 6 ghost copies of the character at previous frame positions, each with `DisplayAlpha -= 20` per step.

### Clear Global Light After Alpha Pass

```cpp
    smRender.ClearObjLight();
    if (fog) renderDevice.SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE); // Winmain.cpp:4432
    smRender.ClearLight();
    smRender.Color_A = smRender.Color_R = smRender.Color_G = smRender.Color_B = 0; // Winmain.cpp:4435
```

### Pass 5: Character Shadows

```cpp
    DrawPatShadow(x, y, z, ax, ay, az);             // Winmain.cpp:4442
```

**Function:** `src/app/playmain.cpp:3967`

Draws projected blob shadows for the local player and all opaque characters. Shadow patches are quad geometry with `SMMAT_BLEND_SHADOW` material.

**Shadow blend equation (SMMAT_BLEND_SHADOW):**
```
SRC_BLEND = D3DBLEND_ZERO
DST_BLEND = D3DBLEND_SRCCOLOR
Output = Dest * SrcColor
```
This multiplicatively darkens whatever is already in the framebuffer under the shadow quad, creating a darkening shadow without requiring a shadow map. `smRend3d.cpp:3722-3726`.

For ice-floor fields (`FIELD_STATE_ICE`), `DrawIceFoot()` is called instead of the standard shadow.

Only characters with `DisplayAlpha == 0` and `RendAlpha == 0` get shadows drawn.

### EndScene Boundary 1

```cpp
    renderDevice.EndScene();                         // Winmain.cpp:4444
    smRender.DeviceRendMode = TRUE;
    RestoreInterfaceTexture();                       // Winmain.cpp:4448
```

`RestoreInterfaceTexture()` resets texture stage states to MODULATE defaults and unbinds all textures 1–7. This ensures subsequent 2D draw calls (which set their own states) start from a known state.

### Pass 6: HoBaram Effects (outside D3D scene)

```cpp
    DrawEffect(x, y, z, ax, ay, az);                // Winmain.cpp:4450
```

**Function:** `src/presentation/effects/HoEffect.cpp:13488`

Draws all HoBaram effect particles and new-particle-manager objects. Each effect manages its own `BeginScene`/`EndScene` internally. Internally calls:
- `HoEffectManager::GetInstance()->UpdateView(...)` — frustum update
- `EffectMgr.Draw(...)` — legacy HoBaram effect list
- `g_NewParticleMgr.Draw(...)` — new particle manager
- `g_DrawPetSystem(...)` — pet visual
- `g_PCBang_DrawPetSystem(...)` — PC-bang pet visual

### Pass 7: cSin3D 3D UI Elements

```cpp
    cSin3D.Draw(x, y, z, ax, ay, az);               // Winmain.cpp:4451
```

Draws 3D-world-space UI elements from the sinbaram 3D system (e.g., warp gates rendered in 3D space). Manages its own `BeginScene`/`EndScene`.

### Pass 8: 2D Particle / Motion Blur Pass

```cpp
    DrawPat2D(x, y, z, ax, ay, az);                 // Winmain.cpp:4452
```

**Function:** `src/app/playmain.cpp:4006`

- Calls `chrOtherPlayer[cnt].DrawMotionBlur()` for all characters and `lpCurPlayer->DrawMotionBlur()` — renders motion-blur ghost trails as 2D screen-space quads.
- Calls `DrawParticle(x,y,z, ax,ay,az)` — legacy particle system draw.

### Pass 9: Filter Effect Post-Process (conditional)

```cpp
    if (GetFilterEffect() && GetRenderTarget() == NEW_TARGET_BACK) { // Winmain.cpp:4455
        SetNewTargetTextureState();
        renderDevice.BeginScene();
        RenderFilterEffect();
        renderDevice.EndScene();
        DefaultsNewTargetTextureState();
    }
```

**Function:** `FilterEffect.cpp` (removed; now `src/compat/render/GameFilterEffect.cpp`)

If any filter effect is active, this pass composites the off-screen render target onto the real back buffer:

| Effect flag | Behaviour |
|-------------|-----------|
| `FILTER_EFFECT_SET_MOTION_BLUR` | Blends previous frame at `dwAlpha/255` onto current: `Output = Prev * alpha + Current * (1-alpha)` |
| `FILTER_EFFECT_SET_BRIGHT_CONTRAST` | Downsamples to `NEW_TARGET_RATE_BACK`, upsamples with bilinear blur, then alpha-blends over original to soften/brighten |
| Both | Motion blur applied first, then brightness/contrast on top |

The off-screen render target is a 1024×1024 texture surface created at init time (only if device supports it: max resolution ≤ 1024×1024, `FilterEffect.cpp:64-68`). At `smPlayD3D` entry, if a filter effect is active, `ChangeRenderTarget(NEW_TARGET_BACK)` is called before the scene, redirecting all D3D output to the texture. After the filter compositing pass, the result is in the main back buffer.

`SetNewTargetTextureState()` sets: `MINFILTER=LINEAR`, `MAGFILTER=LINEAR`, `ADDRESSU/V=CLAMP`, `ZENABLE=FALSE`, `ZWRITEENABLE=FALSE`, `CULLMODE=NONE` (`FilterEffect.cpp:431-453`).

### Pass 10: Mini-map or Full Zoom Map

```cpp
    if (g_IsDxProjectZoomIn) {
        DrawFullZoomMap();                           // Winmain.cpp:4467
    } else {
        if (cInterFace.sInterFlags.MapOnFlag && DispInterface)
            DrawFieldMap();                          // Winmain.cpp:4474
    }
```

The mini-map (`DrawFieldMap`) and the full-zoom map (`DrawFullZoomMap`) are 2D overlays drawn directly onto the back buffer using `dsDrawTexImageFloat`. Each manages its own `BeginScene`/`EndScene`.

### Pass 11: Close Camera

```cpp
    smRender.CloseCameraPosi();                      // Winmain.cpp:4493
    IncTextureFrame();                               // Winmain.cpp:4499
```

`CloseCameraPosi()` releases the current camera state from the render system.

`IncTextureFrame()` (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`)) advances the global `MaterialFrame` counter used by animated texture sequences (checked in `smRend3d.cpp` to select the correct animation frame for a material).

---

## sinbaram UI Draw Order

`sinDraw()` is called from `DrawGameState()` at `Winmain.cpp:3910` (when `DispInterface` is true). It performs a sequence of `BeginScene`/`EndScene` pairs for each UI subsystem:

```
sinDraw()  [sinMain.cpp:140]
├── SetRenderState ALPHABLENDENABLE=TRUE, SRCBLEND=SRCALPHA, DSTBLEND=INVSRCALPHA
├── BeginScene + DrawSub() + EndScene           — base sub-window layer
├── BeginScene + cCharStatus.Draw() + EndScene  — character status window
│   cCharStatus.DrawCharText()                  — GDI text for status
├── BeginScene + chaPremiumitem.DrawUp() + EndScene
├── BeginScene + cSkill.Draw() + EndScene       — skill window
├── BeginScene + cSkill.DrawUp() + EndScene
├── BeginScene + cInvenTory.Draw() + EndScene   — inventory window
│   cInvenTory.DrawInvenText()
├── BeginScene + cShop.Draw() + EndScene        — shop window
│   cShop.DrawShopText()
├── BeginScene + cTrade.Draw() + EndScene       — trade window
│   cTrade.DrawTradeText()
├── BeginScene + cInterFace.Draw() + EndScene   — main interface HUD
│   cInterFace.DrawInterText()
├── BeginScene + cItem.Draw() + EndScene        — item pickup/drop
│   cItem.DrawItemText()
├── BeginScene + cSinHelp.Draw() + EndScene     — help overlay
│   cSinHelp.DrawText()
├── BeginScene + cSinWarpGate.Draw() + EndScene — warp gate UI
│   cSinWarpGate.DrawText()
├── sinDrawInterEffect()                         — inter-UI effects
├── ktj_imsi_clanMENU_Draw()                    — clan menu
├── sinDrawText()                                — text layer (skill text, test msgs)
├── BeginScene + cHelpPet.Draw() + EndScene     — help pet
│   cHelpPet.DrawText()
├── BeginScene + cSinSod2.Draw() + EndScene     — SoD 2 UI
│   cSinSod2.DrawText()
├── BeginScene + chaSiege.Draw() + EndScene     — castle siege UI
│   chaSiege.DrawText()
├── BeginScene + chaQuest.Draw() + EndScene     — quest log
├── BeginScene + chaPremiumitem.Draw() + EndScene
│   chaPremiumitem.DrawText()
├── BeginScene + cMessageBox.Draw() + EndScene  — message boxes
│   cMessageBox.DrawMessageText()
└── BeginScene + DrawCursor() + EndScene        — mouse cursor (sinSubMain.cpp:180)
```

**Observation:** Every UI panel is its own `BeginScene`/`EndScene` pair. There are approximately 15–20 D3D scene boundaries within a single `sinDraw()` call. Text rendered by `DrawCharText`, `DrawInvenText`, etc., uses GDI (`GetDC`/`ReleaseDC` on `lpDDSBack`) and is outside any D3D scene boundary.

All sinDraw calls use `ALPHABLENDENABLE=TRUE`, `SRCBLEND=SRCALPHA`, `DSTBLEND=INVSRCALPHA` (standard over-compositing). The `dsARRAY_BOTTOM` / `dsARRAY_TOP` flags in `dsDrawOffset_X/Y` provide a fixed offset for UI elements that must align to the lower-right of non-800×600 screens.

---

## Login / Opening Mode (GameMode 1)

When `GameMode == 1`:

**Logic tick:** `MainOpening()` (`HoLinkHeader.cpp:85`) dispatches to:
- `lpOpening->Main()` (video/cinematic state machine) or
- `lpLogin->Main()` (server connect, character select)

**Render call:**
```cpp
DrawOpening();                // HoLinkHeader.cpp:53
renderDevice.Flip();          // Winmain.cpp:2437
```

`DrawOpening()` dispatches to `lpOpening->Draw()` or `lpLogin->Draw()`. Both manage their own `BeginScene`/`EndScene` pairs. At the very end, a final `BeginScene + DrawCursor() + EndScene` is added (`HoLinkHeader.cpp:66-78`).

The login screen uses many independent `BeginScene`/`EndScene` pairs (e.g. `HoLogin.cpp:2005`, `2020`, `2788`, `2796`, `3053`, `3131`, ...) for individual UI layers (background, character preview, panels, fade overlays).

---

## Render States Reference by Pass

| Pass | BlendEnable | SrcBlend | DstBlend | ZWrite | AlphaTest | AlphaRef |
|------|-------------|----------|----------|--------|-----------|----------|
| Sky | varies (per material) | — | — | typically off | — | — |
| Opaque characters (Pass 2) | Depends on material `BlendType` | — | — | TRUE (auto) | if `MapOpacity` | 60 |
| Stage geometry (Pass 3) | Per material (ZWriteAuto=TRUE) | — | — | auto per transparency | if `MapOpacity` | 60 |
| Alpha characters (Pass 4) | Per material | — | — | FALSE (ZWriteAuto) | if `MapOpacity` | 60 |
| Shadows (Pass 5) | TRUE (SMMAT_BLEND_SHADOW) | ZERO | SRCCOLOR | auto | — | — |
| Effects (Pass 6) | Per effect | varies | varies | typically off | — | — |
| 2D UI (sinDraw) | TRUE | SRCALPHA | INVSRCALPHA | on | if set | 60 |
| Filter post-proc | TRUE (compositing) | SRCALPHA | varies | FALSE | — | — |

**SMMAT blend equations (smRend3d.cpp:3698-3738):**

| BlendType | SrcBlend | DstBlend | Use |
|-----------|----------|----------|-----|
| `SMMAT_BLEND_NONE` | ONE | ONE | AlphaBlend=FALSE; fully opaque |
| `SMMAT_BLEND_ALPHA` | SRCALPHA | INVSRCALPHA | Standard alpha compositing |
| `SMMAT_BLEND_COLOR` | SRCCOLOR | INVSRCCOLOR | Colour-keyed blend |
| `SMMAT_BLEND_ADDCOLOR` | SRCCOLOR | ONE | Additive (glows, sparks) |
| `SMMAT_BLEND_SHADOW` | ZERO | SRCCOLOR | Multiplicative darkening (shadows) |
| `SMMAT_BLEND_LAMP` | SRCALPHA | ONE | Additive with alpha (lamp halos) |
| `SMMAT_BLEND_INVSHADOW` | ZERO | INVSRCCOLOR | Inverse multiplicative (lighten) |

---

## Alpha Test

When a material has `MapOpacity` set (texture has an opacity/punch-through channel), the engine enables:
```
D3DRENDERSTATE_ALPHATESTENABLE = TRUE
D3DRENDERSTATE_ALPHAREF        = AlphaTestDepth  (default 60, set at device init smDsx.cpp:646)
D3DRENDERSTATE_ALPHAFUNC       = D3DCMP_GREATEREQUAL
```
Pixels with alpha < 60 (out of 255) are discarded. This is the color-key threshold for TGA/BMP textures with opacity maps. Source: `smRend3d.cpp:3747-3754`.

The value 60 is also explicitly set in `Drawsub.cpp:221,352` for 2D texture draws, establishing a consistent threshold across all passes.

---

## Z-Buffer Behaviour

- **Default:** Z-test `D3DCMP_LESSEQUAL`, Z-write ON (`InitRender`, `smDsx.cpp:618-620`).
- **`ZWriteAuto = TRUE`** (during stage geometry pass, `playmain.cpp:976`): Z-write is automatically disabled for materials with `Transparency > 0.2f` (`smRend3d.cpp:3756-3761`). This prevents alpha-blended surfaces from occluding geometry behind them.
- **`ZWriteAuto = FALSE`** (character and effect passes): Z-write follows material settings.
- **Lens flare pass** (`DrawLightImage()`): The large lens flare quads explicitly set `RendVertex[cnt].zb = 0.001f` to force them to the near plane (`playmain.cpp:846`), ensuring they are never Z-rejected.
- **Filter post-process:** `ZENABLE = FALSE`, `ZWRITEENABLE = FALSE` — fullscreen quad compositing is unconditional.

Near/far clip planes are `20.0f` / `4000.0f` world units (projection set in `Winmain.cpp:3011`).

---

## PlayMain() — Per-Tick Logic

**Location:** `src/app/WinMain.cpp:1978`

Called once per 14ms tick (GameMode 2). Does NOT render; purely updates game state:

1. Camera angle/distance input (`VRKeyBuff[VK_LEFT/RIGHT/UP/DOWN]`)
2. Mouse-edge camera rotation (Dungeon Siege style, `Winmain.cpp:2038-2072`)
3. Camera distance smoothing (`ViewAnx`, `ViewDist` → `anx`, `dist`, `Winmain.cpp:2139-2177`)
4. `NetWorkPlay()` — incoming packet dispatch
5. `PlayPat3D()` — character/monster AI and movement (`playmain.cpp:2150`)
6. `MainEffect()` — effect system tick (`HoEffect.cpp:13795`), which calls:
   - `HoEffectManager::GetInstance()->Main(1.f/70.f)`
   - `cSin3D.Main()`
   - `EffectMgr.Main()`
   - `PhysicsMgr.Main()`
   - `MenuFlame.Main()`
   - `g_NewParticleMgr.Main(0.0f, 1.f/70.f)`
   - `MainSky()` (sky animation update)
   - `g_MainPetSystem()`
7. `MainFullZoomMap()` (if zoom-map active)
8. `dwPlayTime = GetCurrentTime()` — wall-clock update

Note that `MainEffect()` uses a hard-coded delta time of `1.f/70.f` seconds regardless of actual frame duration, consistent with the fixed-rate design.

---

## Page Flip

**Function:** `RenderDevice::Flip()` (`smDsx.cpp:653`)

```cpp
int RenderDevice::Flip() {
    if (ParkPlaying && (smFlipCount & 1) == 0) {
        updateFrameWin_Video();   // park/cinema mode: software blit
        return TRUE;
    }
    if (WindowMode || (hFocusWnd && (smFlipCount & 1) == 0)) {
        updateFrameWin();         // windowed mode: StretchBlt to window
        return TRUE;
    }
    HRESULT hresult = lpDDSPrimary->Flip(NULL, DDFLIP_WAIT); // fullscreen flip
    if (hresult == DDERR_SURFACELOST) {
        lpDDSPrimary->Restore();
        return FALSE;
    }
    smFlipCount++;
    return TRUE;
}
```

- **Fullscreen mode:** `IDirectDrawSurface7::Flip(NULL, DDFLIP_WAIT)` with blocking wait. The primary surface is a flipping chain.
- **Windowed mode:** `updateFrameWin()` uses `StretchBlt` from back buffer to window client area.
- **Cinema/park mode:** `updateFrameWin_Video()` uses a multi-zone blit for in-game video playback.
- `smFlipCount` is a simple flip counter used by park mode to skip every other flip (`(smFlipCount & 1) == 0`).
- If `Flip()` returns FALSE, `DrawGameState()` sets `DisconnectFlag` and `quit = 1` (`Winmain.cpp:4218-4222`).

---

## Complete Draw Order Summary

The following is the complete, ordered list of all visual operations in a single rendered frame (GameMode 2):

```
PlayD3D()
│
├── [Logic ticks, 0 or more]
│   PlayMain() → camera, input, AI
│   sinMain()  → UI logic
│
├── [Render phase]
│   smPlayD3D(pX,pY,pZ, ax,ay,az)
│   │
│   ├── 0. Surface-lost check / RestoreAll()
│   ├── 0. SetRendSight()
│   ├── [UI PASS] DrawGameState()
│   │   ├── BltFast: lpDDSMenu → lpDDSBack (menu background bitmap)
│   │   ├── GDI: DrawCharacterMessage() for all visible npcs/players/items
│   │   ├── BeginScene/EndScene: DrawStateBar2() for party members
│   │   ├── BeginScene/EndScene: DrawChargingBar() for skill charge
│   │   ├── DrawEachPlayer() / DrawInterfaceParty()
│   │   ├── sinDraw() [15-20 BeginScene/EndScene pairs] → all UI panels
│   │   ├── DrawBellatraFontEffect()
│   │   ├── GDI: IME display, debug text
│   │   ├── DrawMessage() for disconnect/quit boxes
│   │   └── renderDevice.Flip()  ← PRESENTS PREVIOUS 3D FRAME
│   │
│   ├── 1. Ambient light setup (Color_R/G/B = -DarkLevel + BackColor)
│   ├── 2. Filter effect render-target redirect (if active)
│   ├── 3. ClearViewport (Z+Color)
│   ├── 4. Camera matrix (MakeTraceMatrix / OpenCameraPosi)
│   ├── 5. Dynamic light accumulation (DynLightApply)
│   ├── 6. DrawSky() ← sky dome, no Z-buffer dependency
│   ├── 7. [BeginScene #1]
│   ├── 8. (fog enable if applicable)
│   ├── 9. DrawPat3D()    ← opaque characters + items, with vertex lighting
│   ├── 10. DisplayStage() ← stage geometry + stage objects + lens flares
│   ├── 11. DrawPat3D_Alpha() ← semi-transparent / vanishing characters
│   ├── 12. (fog disable)
│   ├── 13. ClearLight / ClearObjLight / reset Color_*
│   ├── 14. DrawPatShadow() ← blob shadows (SMMAT_BLEND_SHADOW)
│   ├── 15. [EndScene #1]
│   ├── 16. RestoreInterfaceTexture()
│   ├── 17. DrawEffect() ← HoBaram effects / new particles / pets
│   ├── 18. cSin3D.Draw() ← 3D-world UI (warp gates etc.)
│   ├── 19. DrawPat2D() ← motion blur ghosts + legacy particles
│   ├── 20. [Filter post-process BeginScene/EndScene] (if active)
│   ├── 21. DrawFullZoomMap() or DrawFieldMap() ← mini-map
│   ├── 22. CloseCameraPosi()
│   └── 23. IncTextureFrame()
```

**Key observation:** `Flip()` is inside `DrawGameState()` (step "UI PASS"), which runs at the TOP of `smPlayD3D`. This means the 3D scene (steps 1–23) is drawn into the back buffer AFTER the previous frame is presented. The back buffer cleared at step 3 is the one that will be shown in the NEXT frame's `Flip()`.

---

## Surprising / Non-Obvious Behaviors

### 1. Flip Timing
The frame is presented (flipped) at the START of the render function, not the end. The 3D scene rendered in the current `smPlayD3D()` call appears on screen in the NEXT invocation. This creates an inherent one-frame display lag for 3D content, while UI elements (drawn before the flip) appear in the same frame as when they are computed. If `DrawGameState()` is skipped (e.g., due to a condition not shown here), the flip also does not occur.

### 2. Multiple Critical Sections
Two separate critical sections are used:
- `cSection_Main`: guards the outer `PlayD3D()` call vs. network thread
- `cDrawSection`: guards the render calls inside `smPlayD3D()` specifically

A third, `smEnterTextureCriticalSection()`, guards texture data access for the asynchronous texture loader.

### 3. Logic vs Render Decoupling
If the machine is slow, multiple logic ticks may fire before a single render. If very fast, `Sleep()` is called to pad to the 14ms boundary. The render always fires exactly once per `PlayD3D()` invocation (when not in park mode).

### 4. Anti-Cheat Checksums Around Render
Skill and quest checksums are computed immediately before and verified immediately after `smPlayD3D()` (`Winmain.cpp:2543-2586`). Any modification of `sinSkill.UseSkill[]` during rendering triggers a hack report.

### 5. Shadow Occluder Test for Lens Flares
`DrawLightImage()` (`playmain.cpp:634`) tests each light's projected 2D position against ALL rendered faces from `smRender.RendFace[]` to determine occlusion. This is a CPU-side iteration over potentially hundreds of rendered triangles per lens flare light source. Lights that pass the test are drawn large; occluded lights are drawn small.

### 6. Character Sort for Chat/Name Boxes
Chat message boxes in `DrawGameState()` are sorted farthest-first by `RendPoint.z` (`Winmain.cpp:3673`), ensuring that closer characters' chat boxes render last (on top). The selected/traced character is always forced to the bottom of the sort (rendered last, visually on top). Up to `OTHER_PLAYER_MAX` characters are in the sort array.

### 7. No Separate Depth-Sort for Alpha
There is no per-triangle depth sort for alpha-blended characters (`DrawPat3D_Alpha`). Characters are rendered in `chrOtherPlayer[]` array order. Incorrect blending artifacts can appear when two semi-transparent characters overlap from certain camera angles.

### 8. sinDraw Multiple BeginScene Pairs
Each UI panel in `sinDraw()` has its own `BeginScene`/`EndScene`. Between panels, GDI text calls (`GetDC`/`ReleaseDC`) operate without a D3D scene active. This pattern is necessary because GDI and D3D cannot simultaneously access the same surface, but it means the D3D command buffer is flushed 15–20 times per frame just for UI.

### 9. Weather / Particles are Pure Effect-Pass
Rain, thunder, and weather effects are all handled inside `HoEffectManager` and `g_NewParticleMgr`, which render in Pass 6 (`DrawEffect`), entirely outside the main `BeginScene`/`EndScene` block. They are thus drawn on top of all 3D geometry (no Z-testing against the stage unless the effect manages it internally).

---

## Cross-References

| Topic | Document |
|-------|----------|
| DirectDraw/D3D7 device, surfaces, render states | `docs/engine/render-device.md` |
| smRENDER3D software transform, vertex lighting, RenderD3D | `docs/engine/software-renderer.md` |
| Texture loading, material structs, blend modes, color-key | `docs/engine/textures-materials.md` |
| Stage/map geometry loading, DrawStage2, collision | `docs/engine/stage-geometry.md` |
| Model/SMD/ASE loading, skinning, animation | `docs/engine/model-animation.md` |
| Character system (smCHAR, Draw, DrawShadow) | `docs/engine/character-system.md` |
| Particle system (smPAT3D, DrawParticle) | `docs/engine/particles.md` |
| Fixed-point math (FLOATNS, fONE) | `docs/engine/fixed-point-math.md` |
| SMD/SMB file format | `docs/engine/smd-smb-format.md` |
| Matrix/TM math | `docs/engine/matrix-math.md` |
