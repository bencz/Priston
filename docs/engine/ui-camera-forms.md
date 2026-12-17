# UI, Camera & In-Game Forms

## Purpose

This document covers the client-side UI and camera subsystems of PTClassic. The topics are:

1. **In-game camera** — a free-orbit third-person camera with auto-follow, side-scroll action mode, and a shake effect. Driven every frame from `Winmain.cpp`'s `PlayMain()` / render block.
2. **CAutoCamera** — a keyframed, ASE-imported cinematic camera used exclusively in the opening sequence (`HoOpening`). Not the in-game gameplay camera.
3. **FullZoomMap** — the full-screen world map / minimap overlay, showing all 31 named zones and the player's/party's live position.
4. **ActionGame** — keyboard-driven side-scroll input handler for `FIELD_STATE_ACTION` fields (replaces normal mouse-look movement).
5. **HoMessage / HoButton / HoMessageBox** — reusable 2-D UI primitives used for chat speech bubbles, system/clan message boxes, and NPC shop dialogue.
6. **Video playback** — FFmpeg/SDL player (`CParkPlayer`); historical VFW pixel conversion is retained below as format context, not an active dependency.
7. **DrawSub** — low-level 2-D draw helpers (texture-mapped quads, colored rectangles, text output with window-size offset).
8. **ItemForm / ItemForm2** — item checksum constants (not UI forms in the visual sense; these are server-side integrity fields embedded in `sITEMINFO`).

These visual paths are invoked by the client. Source membership is shared with
PristonServer through `cmake/GameSources.cmake`; `_W_SERVER` and callers, not
the directory name, determine which behavior executes. The historical paths
below are navigation context, not current build-membership evidence.

Current screen drawing accepts CPU-owned `UiImage` objects and explicitly queues
them through `RenderDevice::DrawImage/DrawImageAt`. The map helper is
`DrawFzmImage`, shared by FullZoomMap and Bellatra labels; its image parameter
is a source, never a display surface. There are no primary/back-buffer image
objects. Offscreen image editing and text rasterization are separate operations;
see [render device](render-device-and-states.md) for clipping, lifetime, native
upload generations and the text-canvas contract.

---

## Key Files

| Path | Role |
|------|------|
| `src/presentation/camera/CAutoCamera.h` | `CAutoCamera` class declaration, `SRotAngle` struct |
| `src/presentation/camera/CAutoCamera.cpp` | Cinematic camera: ASE import, binary cache, per-frame interpolation (794 lines) |
| `src/presentation/ui/login/HoOpening.h` | `HoOpening` class — login/opening screen, owns `CAutoCamera` via `s_AutoCamera` |
| `src/presentation/ui/login/HoOpening.cpp` | Opening logic; drives `s_AutoCamera`, reads `opening_camera.ASE` |
| `src/presentation/ui/maps/FullZoomMap.h` | Public API for the world-map overlay |
| `src/presentation/ui/maps/FullZoomMap.cpp` | All full-zoom-map state, structs, draw, mouse/key handling (1660 lines) |
| `src/game/world/action/ActionGame.h` | Minimal header — exports `ActionGameMain()` and key globals |
| `src/game/world/action/ActionGame.cpp` | Arrow-key + SPACE/CTRL input handler for side-scroll fields (421 lines) |
| `src/presentation/ui/drawing/drawsub.h` | Header for 2-D draw helpers |
| `src/presentation/ui/drawing/Drawsub.cpp` | `dsDrawTexImage`, `dsDrawColorBox`, `dsTextLineOut`, cursor adjustment (494 lines) |
| `src/presentation/ui/GraphicsOptionsWindow.cpp` | In-game graphics options window and its System menu entry |
| `src/presentation/media/ParkDXPlayer.h` | Current CParkPlayer interface; the filename does not imply an old DirectX graphics dependency |
| `src/presentation/media/ParkDXPlayer.cpp` | FFmpeg decode, SDL audio, RGBA frame publication and native image-surface upload |
| `src/Park/HoMessageBox.h` | `HoMessage`, `HoButton`, `HoMessageBox` class declarations |
| `src/Park/HoMessageBox.cpp` | Implementations; loads all tile-based message box textures (4217 lines) |
| `src/game/items/ItemForm.h` | Item integrity checksum constants and hash (version 1) |
| `src/game/items/ItemForm2.h` | Item integrity checksum constants and hash (version 2) |
| `src/app/WinMain.cpp` | Main game loop: owns all camera globals, calls all subsystems |
| `src/game/world/field.h` | `ACTION_FIELD_CAMERA` struct, `sFIELD`, `FIELD_STATE_*` constants |
| `smType.h` (removed; now `src/core/GameUnits.h`) | `fONE=256`, `wfONE=32768`, `FLOATNS=8`, `ANGLE_*` constants |

---

## 1. In-Game Camera

### Overview

The in-game camera is a polar-coordinate third-person camera. It is **not** represented by a class; state is held in file-scope globals in `src/app/WinMain.cpp`.

### Camera Globals (`src/app/WinMain.cpp`, lines 163–242)

| Variable | Type | Meaning |
|----------|------|---------|
| `anx` | `int` | Elevation angle (pitch) in smLib3d angle units |
| `any` | `int` | Azimuth angle (yaw) — matches player facing when `AutoCameraFlag` is true |
| `anz` | `int` | Roll (unused during normal play) |
| `dist` | `int` | Camera distance from target (zoom) |
| `pX, pY, pZ` | `int` | Computed camera world position (not the same as player position) |
| `PlayCameraMode` | `int` | 1 = auto-follow behind player; comes from `cInterFace.sInterFlags.CameraAutoFlag` |
| `AutoCameraFlag` | `int (BOOL)` | When TRUE, `TraceCameraMain()` smoothly moves `TraceCameraPosi` toward `TraceTargetPosi` |
| `CameraInvRot` | `int` | When non-zero, left/right arrow keys pan in the reverse direction |
| `CameraSight` | `int` | Adjustable field-of-view / render distance offset |
| `TraceCameraPosi` | `POINT3D` | Smoothed camera focus point (lag-follows the player) |
| `TraceTargetPosi` | `POINT3D` | Desired camera focus (updated each frame from player position) |
| `WaveCameraFlag` | `BOOL` | Screen-shake active flag |
| `WaveCameraFactor` | `int` | Current shake amplitude (modifies `ViewDist` oscillatingly) |
| `WaveCameraDelay` | `int` | Time steps between shake updates |
| `WaveCameraTimeCount` | `int` | Frame counter for shake timing |
| `WaveCameraMode` | `int` | Master enable for the wave/shake system (default TRUE) |

### Camera Mode: Normal Play

Per-frame flow inside `PlayMain()` / the main render block (`src/app/WinMain.cpp`):

1. Arrow keys update `any` (yaw) and `anx` (pitch) only when **not** in `ActionGameMode`. Any key press sets `AutoCameraFlag = FALSE` (src/app/WinMain.cpp:1991–2003).
2. Mouse wheel or keys adjust `dist` (zoom).
3. When character starts moving and `PlayCameraMode==1`, `AutoCameraFlag` is set TRUE and `any` slides toward `lpCurPlayer->Angle.y` at `AC_MOVE_STEP` (= 4 angle units) per frame, wrapping around correctly at 0/360 (src/app/WinMain.cpp:2251–2113).
4. `TraceCameraMain()` (src/app/WinMain.cpp:1885) eases `TraceCameraPosi` toward `TraceTargetPosi` by `CAMERA_MOVE_STEP` (= `8*fONE`) per frame, separately on each axis (Y steps at half speed for a floatier feel).
5. Camera position is finally passed to the renderer: `smRender.OpenCameraPosi(x, y, z, &eTrace.eRotMatrix)` (src/app/WinMain.cpp:4384).

### Camera Mode: Side-Scroll Action Fields

When `StageField[lpCurPlayer->OnStageField]->State == FIELD_STATE_ACTION` (0xB00), which holds for Fall_Game (field 39) and swamp (field 47):

- `ActionGameMode` is set `TRUE` (src/app/WinMain.cpp:4376).
- Camera is fixed to the field's `ACTION_FIELD_CAMERA` struct (`sFIELD::ActionCamera`) (src/game/world/field.h:154).
- Camera X is clamped between `ActionCamera.LeftX` and `ActionCamera.RightX` (world units).
- Camera Y = `ActionCamera.FixPos.y + 80*fONE`.
- Camera Z = `ActionCamera.FixPos.z * fONE`.
- A look-at matrix is built via `MakeTraceMatrix()` toward the player's ground position (src/app/WinMain.cpp:4370).

```cpp
// src/game/world/field.h:111-114
struct ACTION_FIELD_CAMERA {
    POINT3D FixPos;     // Fixed Y and Z camera reference (Z = depth axis)
    int     LeftX;      // World-space left clamp for camera X
    int     RightX;     // World-space right clamp for camera X
};
```

### Camera Shake (Wave Camera)

Triggered from effect/damage code by setting `WaveCameraFlag = TRUE`, `WaveCameraFactor = <magnitude>`, `WaveCameraDelay = <frames>`. Each `WaveCameraDelay` frames, `WaveCameraFactor` is decayed:
- If `WaveCameraDelay > 1` and `WaveCameraFactor < 40`: decayed by ×0.9 (slow path)
- Otherwise: decayed by ×0.8 (fast path)

Sign is flipped each step (oscillating). Applied to `ViewDist` or Z offset (src/app/WinMain.cpp:2457–2479; also used in HoOpening as `WaveCameraFactor*8` added to Z). Shake ends when `|WaveCameraFactor| < 1`.

---

## 2. CAutoCamera — Cinematic Scripted Camera

The current owner is `src/presentation/camera/CAutoCamera.{h,cpp}`.
`CameraPositionKey` and `CameraRotationKey` are declared there, independently of
the native model animation API. References below to `smTM_POS` and `smDTM_ROT`
are historical names for these camera records. Sampling, axis exchange, warp
selection and opening-camera timing retain the formulas described below.
The existing `.cam` cache writes host records: position keys are 16 bytes
(`frame` at 0, three float32 components at 4/8/12); rotation keys are 40 bytes
(`frame` at 0, four float64 components at 8/16/24/32, including four alignment
bytes after the frame). Compile-time assertions retain those x64 offsets.
This cache is separate from SMD/SMB's explicit little-endian serializers; it is
not a portable native-model chunk and its reader/writer still use raw records.

### Purpose

Used exclusively during the opening/login sequence (`HoOpening`). Reads a camera path baked from 3ds Max as an ASE file, stores it as a binary `.cam` cache, and replays it each frame.

### Class: `CAutoCamera` (`src/presentation/camera/CAutoCamera.h`)

| Field | Type | Meaning |
|-------|------|---------|
| `m_Frame` | `int` | Current playback frame (in ASE ticks; 1 game-frame = 160 ticks by default) |
| `m_LastFrame` | `int` | Total animation length in ticks |
| `m_fCameraPos_x/y/z` | `float` | World position interpolated from position keys, scaled by `fONE` (256) — same units as all other world coordinates |
| `m_iCameraRot_x/y/z` | `int` | Euler angles (smLib3d units) interpolated from rotation keys |
| `m_eCameraRotMat` | `smEMATRIX` | Inverted rotation matrix; used directly by `smRender.OpenCameraPosi()` |
| `m_TmPosCnt` | `int` | Count of position keyframes |
| `m_lpTmPos` | `smTM_POS*` | Position keyframe array (frame, x, y, z) |
| `m_RotCnt` | `int` | Count of rotation keyframes |
| `m_lpRotAng` | `SRotAngle*` | Euler angle array for each rotation key |
| `m_lpRotQuat` | `smDTM_ROT*` | Raw quaternion data for each rotation key |
| `m_lpRotMat` | `smEMATRIX*` | Accumulated absolute rotation matrix per key |
| `m_WarpFrameCnt` | `int` | Number of registered warp-frame ranges |
| `m_WarpFrameStBuff[]` | `int[10]` | Start tick of each "warp" (jump-cut) range |
| `m_WarpFrameEndBuff[]` | `int[10]` | End tick of each "warp" range |

### Struct: `SRotAngle` (`src/presentation/camera/CAutoCamera.h:13`)

```cpp
struct SRotAngle {
    int frame;    // ASE tick number
    int Angle_x;  // smLib3d angle units (0..ANGLE_360)
    int Angle_y;
    int Angle_z;
};
```

### Key Methods

**`int ReadASE_AutoCamera(char *lpFileName)`** (src/presentation/camera/CAutoCamera.cpp:106)
- Tries to load a pre-baked `.cam` binary first (`smFindFile()` with extension "cam").
- If not found, parses the text ASE file: reads `*SCENE_LASTFRAME` (multiplied by 160 ticks/frame), then position samples (`*CONTROL_POS_SAMPLE`) and quaternion rotation samples (`*CONTROL_ROT_SAMPLE`).
- Position: ASE `x y z` are read into TmPos as `TmPos[cnt].x`, `TmPos[cnt].z`, `TmPos[cnt].y` — the ASE second value (y in the file) goes into `.z`, and the third (z in file) goes into `.y`. This is the Y/Z axis swap to match the engine's coordinate convention (src/presentation/camera/CAutoCamera.cpp:245–249).
- Rotation: quaternions are accumulated via `smDMatrixFromQuaternion` + `smDMatrixMult` to produce absolute rotation matrices; then converted to Euler angles via an iterative grid search (`CameraMatrixCheckUnit`) at diminishing step sizes (starting at 128, down to 1).
- Samples accumulate in growable buffers, so a track has no fixed key limit, and
  the file is closed on every exit path.
- Saves `.cam` binary cache via `Save_AutoCamera()`.

**`int FrameMain(int FrameStep)`** (src/presentation/camera/CAutoCamera.cpp:606)
- Advances `m_Frame += FrameStep`.
- Returns 0 when `m_Frame >= m_LastFrame` (animation complete).
- Returns 1 during normal playback.
- Returns 2 when `m_Frame >= 166000` (tick threshold) — this signals the caller (`HoOpening::Main`) to begin the cinema fade-out: `CinemaFadeState = STATE_FADE_IN` (src/presentation/ui/login/HoOpening.cpp:1375–1378), leading to transition to the login input screen.
- Key lookup: the first section `[key, key+1)` holding `m_Frame` is used, exactly
  as before, but the search stops at the last key. Outside every section (a
  one-key track, or a frame before the first key) the nearest end key holds as a
  zero-length section (`fUnit` 0), instead of reading past the arrays.
- Warp ranges: if the interpolation bracket `[st, end]` falls inside a registered warp range, the camera jumps instantly to the end-key value rather than interpolating (src/presentation/camera/CAutoCamera.cpp:640–651).
- Position: linear interpolation between adjacent `smTM_POS` keys; result scaled by 256.f (`fONE`) into `m_fCameraPos_x/y/z` (src/presentation/camera/CAutoCamera.cpp:662–668).
- Rotation: linear Euler interpolation for `m_iCameraRot_*`, with special-case handling for wraparound across 0/ANGLE_360; SLERP for `m_eCameraRotMat` using `D3DMath_QuaternionSlerp` then `smEMatrixInvert` (src/presentation/camera/CAutoCamera.cpp:769–783).

**`int SetWarpFrame(int StFrame, int EndFrame)`** (src/presentation/camera/CAutoCamera.cpp:587)
- Registers a jump-cut range (in source frames, internally multiplied by 160 to convert to ticks).
- Max `MAX_WARP_FRAME` (10) entries.

**`int Load_AutoCamera(char*)` / `Save_AutoCamera(char*)`** (src/presentation/camera/CAutoCamera.cpp:484, 525)
- Binary format: sequential `fwrite`/`fread` of `m_Frame`, `m_LastFrame`, `m_TmPosCnt`, `m_RotCnt`, then the four arrays (`smTM_POS`, `SRotAngle`, `smDTM_ROT`, `smEMATRIX`).
- The loader accepts a cache only when both counts are non-negative, the file
  size after the header equals exactly what the counts require, and every read
  succeeds. Anything else is a cache miss: the camera state is left untouched and
  `ReadASE_AutoCamera` parses the ASE instead.

**`void DXtoEMatrixFromFMatrix(smEMATRIX &smEmat, smFMATRIX &smFmat)`** (src/presentation/camera/CAutoCamera.cpp:557)
- Converts a float matrix from Direct3D convention to smLib3d `smEMATRIX` convention.
- Also swaps rows/columns to match the engine's coordinate system (rows 1 and 3 of `smFmat` are swapped).
- Matrix elements are scaled by `wfONE` (32768) — the 15-bit fixed-point scale used by `smEMATRIX`.

### Usage in HoOpening

The active controller is `src/presentation/ui/login/HoOpening.cpp`.
`Load()` must load a `World::Stage` before publishing `smGameStage` or creating
the opening's UI material indices. If both the debug field configuration and
the default `StartImage/Opening/map/stage.ASE` request fail (including its SMD
companion), `Stage` remains null and `Load()` returns false. Debug configuration
must not submit props before a stage exists; its file handle closes exactly once
on EOF or stage-load failure. `Init()`, `Draw()` and `Main()` return false for a
null stage before accessing camera, fade, material or simulation state.

`InitOpening()` in `src/app/HoLinkHeader.cpp` propagates opening initialization
failure and destroys both login controllers. `SetGameMode(1)` then closes its
material group, resets `GameMode` to zero and returns false. Startup checks that
result, logs the failure and returns before entering the main loop. A failed
asset load therefore cannot reach `FastFade()` with uninitialized material IDs.
Successful loading retains the opening's camera timing, fade transitions and
login state machine.

`InitOpening()` constructs the login controller (`HoLogin`) without loading it: the character select
stage (`cSelect\Login.ASE`), its buttons and its images load on the login's first `Init()`
(`ResourcesLoaded`), so the opening shows before the character select scene is read.

```cpp
// src/presentation/ui/login/HoOpening.cpp:16
static CAutoCamera s_AutoCamera;
```

- `s_AutoCamera.ReadASE_AutoCamera("StartImage\\Opening\\opening_camera.ASE")` (HoOpening.cpp:433).
- Warp at frames 472–473 registered by default (HoOpening.cpp:435).
- `m_AutoCameraFrameTime` (default 50) is passed to `s_AutoCamera.FrameMain(m_AutoCameraFrameTime)` once per render frame (HoOpening.cpp:1374).
- Camera world position is read back as `int(s_AutoCamera.m_fCameraPos_x/y/z)` (HoOpening.cpp:534–536); rotation via `s_AutoCamera.m_eCameraRotMat` passed to `smRender.OpenCameraPosi()` (HoOpening.cpp:542).
- `WaveCameraFactor*8` is added to the Z position for any shake effect active during the opening (HoOpening.cpp:536).
- `SetCameraCharPos()` (HoOpening.cpp:213) uses the inverted rotation matrix to compute `lpCurPlayer->pX/Y/Z` so that particle effects can spawn at scene-relative positions during the intro.

**Gotcha — coordinate swap:** ASE second value (ASE file `y`) goes to `TmPos[cnt].z`, ASE third value (ASE file `z`) goes to `TmPos[cnt].y` (src/presentation/camera/CAutoCamera.cpp:247–249). The matrix conversion `DXtoEMatrixFromFMatrix` also rearranges rows/columns (row 2 and 3 of `smFmat` are swapped) to match the engine (src/presentation/camera/CAutoCamera.cpp:559–577).

**Scale factors:** `m_fCameraPos_* *= 256.f` (src/presentation/camera/CAutoCamera.cpp:666–668), where 256 = `fONE` (`smType.h` (removed; now `src/core/GameUnits.h`)). The rotation matrix uses `wfONE = 32768` (15-bit fixed-point). This is the standard smLib3d matrix scale, distinct from the world-coordinate scale.

---

## 3. FullZoomMap — World Map / Minimap

### Overview

A full-screen (800×600) overlay showing the world map. Triggered by the `M` key (via `sinCheck_ShowHelpMap()`) or map button in the UI. Blocked when dead, trading, crafting, or shopping.

### Activation Conditions

- Player alive, no modal UI open (src/app/sinSubMain.cpp:4969–4979).
- Dead characters force-close it: `SetFullZoomMap(0)` called when `CHRMOTION_STATE_DEAD` (src/game/actors/character.cpp:4648).
- `g_IsDxProjectZoomIn` (global, set by `SetFullZoomMap`) gates both drawing and key routing.

### Zone Enumeration (`EFzmNameType`, src/presentation/ui/maps/FullZoomMap.cpp:36)

31 named zones (indices 1–31). Notable entries:

| Enum | Index | Korean Name | English Name |
|------|-------|-------------|--------------|
| `EPilait` | 1 | 필라잇 | Pilait (starting town) |
| `Efallfore_1` | 2 | 바람이 이끄는 곳 | Windforce (Fall Forest 1) |
| `EMcavet` | 5 | 마굴동굴 | Mausoleum Cave |
| `ERuin_3` | 7 | 마이나 광산 | Maina Mine (Ruin 3) |
| `ETcavet` | 12 | 터굴 동굴 | Tunnel Cave |
| `Efore_3` | 13 | 아카샤 숲 | Arcasia (Forest 3) |
| `ERicaT` | 16 | 리카티 | Ricarten (town) |
| `Ede_nv` | 18 | 데브녹스 | Devnox |
| `Esint` | 21 | 살인박사의 연구소 | Sintaros Lab |
| `EDcavet` | 24 | 드래곤 동굴 | Dragon Cave |
| `Eyura_1` | 26 | 유라 사막 | Yura Desert |
| `IceField_1` | 27 | 아이스 필드 | Ice Field 1 |
| `Greedy` | 28 | 그리디 호수 | Greedy Lake |
| `IceField_2` | 29 | 아이스 필드 2 | Ice Field 2 |
| `Lost_1` | 30 | 인스트 로스월드 | Lost Wilds (1) |
| `Lost_2` | 31 | 인스트 땅 | Lost Land (2) |

### Key Structs

```cpp
// src/presentation/ui/maps/FullZoomMap.cpp:72
// Zone metadata entry (one per enum value)
struct SFullZoomMapInfo {
    EFzmNameType    eNameType;         // 1-based zone index
    int             iNamePosX;         // Pixel X of zone name label on world map
    int             iNamePosY;         // Pixel Y of zone name label
    EFzmcpDrawType  eFzmcpDrawType;    // EFZMCP_LEFT_TOP or EFZMCP_LEFT_BOTTOM
    int             iFzmCharPosX;      // Character position dot X offset
    int             iFzmCharPosY;      // Character position dot Y offset
    int             iZoomMapIsCharPos; // 1 = show player dot on this zone's minimap
    float           fRatio;            // Non-zero = override the default 320px scale
};

// src/presentation/ui/maps/FullZoomMap.cpp:87
// Per-zone loaded image data
struct SFullZoomMapImage {
    int                 iCheckWideh;    // Pixel width of zone name BMP
    int                 iCheckHeight;   // Pixel height of zone name BMP
    DIRECTDRAWSURFACE   lpDDS_Name;     // Surface for zone label bitmap
    int                 iMapOffset_x;   // Minimap sub-image X offset
    int                 iMapOffset_y;   // Minimap sub-image Y offset
};

// src/presentation/ui/maps/FullZoomMap.cpp:98
// Stage bounding-box cache (for player-dot positioning)
struct SMapStageInfo {
    RECT    rcStageMapRect;   // Bounding box of field geometry in world coords
    int     iStageWidth;      // rcStageMapRect.right - left
    int     iStageHeight;     // rcStageMapRect.bottom - top
    float   fRatio;           // World units per pixel (computed from zone width/320)
};

// src/presentation/ui/maps/FullZoomMap.cpp:124
// Sprite effect (pulsing glow on zone names and player dot)
struct SFullZoomMapEffect {
    EFzmEffectType          eEffectType;   // NAME_EFFECT, CHAR_POS_EFFECT, CHAR_POS_NAME_EFFECT
    SFullZoomMapEffectInfo *lpEffectInfo;
    int  Life, FrameTime, FrameNum, EventNum;
    POINT Pos;
    int   HalfSize;
    float fBlendNum, fBlendStep;
    float fScaleNum, fScaleStep;
};
```

### Field Code → Zone Mapping

`s_iFzmFieldCodeInfo[FIELD_MAX]` (src/presentation/ui/maps/FullZoomMap.cpp:241) maps `sFIELD::FieldCode` (0-based field index) to a 0-based index into `s_FzmInfo[]`. It lists every defined field, 0–53; a later index reads 0, which is Pilai. Example: FieldCode 21 = Pilai (maps to index 0 in s_FzmInfo, which is `EPilait`). Fields without a world-map zone (SoD 30, the quest arena 32, Bless Castle 33, the Boss field 36, Fall_Game 39, mine-1 44, sod-2 45 and the fields 46–53) map to index 4, the Hive Cave entry: it draws the generic `dun.bmp` detail and has `iZoomMapIsCharPos = 0`, so no player position is shown. The Endless Tower floors, FieldCodes 40, 41 and 43, map to Lost Temple (30) but are special-cased: `SetFullZoomMap` loads the index-4 map for them and `SetFzmCharPos` returns before placing the player dot.

### Player Position on Minimap

Computed in `SetFzmCharPos()` (src/presentation/ui/maps/FullZoomMap.cpp:1010):

```cpp
s_FzmCharPosBuff[n].iXpos = int( float(lpCurPlayer->pX - lpRect->left)   / fRatio );
s_FzmCharPosBuff[n].iYpos = int( float(lpRect->bottom - lpCurPlayer->pZ) / fRatio );
```

Y is inverted because world Z increases northward but bitmap Y increases downward. Party members in the same zone are shown as smaller icons (`s_iFzmPartyLargeMatNum`, "User_P.tga"). Player arrow uses `MatArrow` and rotates to `lpCurPlayer->Angle.y`.

### Image Asset Convention

Zone images live under `image\GuideMap\`. Naming scheme in `s_lpFzmINamePtrBuff[]` (src/presentation/ui/maps/FullZoomMap.cpp:574): each zone has two entries — `[i*2]` = name label BMP, `[i*2+1]` = minimap detail BMP with embedded offset in the filename (e.g., `"town_PLX-40Y-36.bmp"` = X offset -40, Y offset -36). If the minimap entry starts with `@N`, it reuses the detail BMP from zone N (e.g., `"@4"` = reuse zone 4's minimap, used for EMcavet, Edunt, ETcavet, Esint).

Sub-image pixel offsets are also stored as a redundant parallel table in `s_iFzmMapOffset[]` (src/presentation/ui/maps/FullZoomMap.cpp:703).

### Public API

| Function | Signature | Behavior |
|----------|-----------|----------|
| `SetFullZoomMap` | `int SetFullZoomMap(int IsSet)` | IsSet=1: create surfaces, load active zone minimap, spawn effect. IsSet=0: destroy all surfaces, reset state. |
| `DrawFullZoomMap` | `void DrawFullZoomMap(void)` | Blit full map background, minimap detail at (30,15), zone name labels, exit button, call `DrawFzmEffect()`. Called from Winmain render pass when `g_IsDxProjectZoomIn > 0`. |
| `MainFullZoomMap` | `void MainFullZoomMap(void)` | Mouse hit-test on zone labels, exit button, track player movement to switch active zone, call `MainFzmEffect()`, call `SetFzmCharPos()`. Called from `PlayMain()` (Winmain.cpp:2298). |
| `DrawFullZoomMapCharPos` | `void DrawFullZoomMapCharPos(void)` | Renders player and party arrows on the minimap detail. |
| `KeyFullZoomMap` | `int KeyFullZoomMap(WPARAM)` | Returns 1 if the key is safe to pass through while map is open (F1–F8, arrow, End/Home, 1/2/3/Ctrl); returns 0 for all others (which closes the map). |
| `CreateBeforeFullZoomMap` | `void CreateBeforeFullZoomMap(void)` | One-time init during `GameInit()` — loads arrow material, party icon material. |
| `DrawFzmBackToSurface` | `void DrawFzmBackToSurface(...)` | DirectDraw `Blt` with window-size scaling via `g_fWinSizeRatio_X/Y`. |
| `DrawFzmBackToTexture2D` | `void DrawFzmBackToTexture2D(...)` | Draws a rotatable 2-D sprite (for player arrow). |

### Stage Info Binary Cache

`image\GuideMap\StageInfo.dat` caches `s_MapStageInfoBuff[FIELD_MAX]`. Written in debug mode by rebuilding from all field ASE files. On release, the binary is loaded by `SetMapStageInfo()` (src/presentation/ui/maps/FullZoomMap.cpp:938). If missing, player dots will not appear.

---

## 4. ActionGame — Side-Scroll Input

### Purpose

`src/game/world/action/ActionGame.cpp` replaces the normal mouse-look movement when the player is in a `FIELD_STATE_ACTION` field (0xB00). Arrow keys set facing angle; SPACE triggers attack; CTRL triggers right-skill or secondary attack.

### Globals (`src/game/world/action/ActionGame.cpp:31–40`)

| Variable | Meaning |
|----------|---------|
| `ActionDashMode` | TRUE when double-tapping left or right triggers a dash |
| `ActionMouseClick[2]` | Set by mouse button handlers in Winmain; `[0]` = left, `[1]` = right |
| `ActionKeyFlag` | TRUE while any arrow key is held |
| `ActionKeyAngle` | Computed facing angle for current key combination |
| `ActionKeyOld` | Last key pressed (for double-tap detection) |
| `ActionKeyDash` | Key that was last released (for dash window) |
| `dwActionKeyTime` | `dwPlayTime` when last key was released |

### `ActionGameMain()` Flow (src/game/world/action/ActionGame.cpp:47)

1. Build `dwKeyBitFlag` from `VRKeyBuff[VK_UP/DOWN/LEFT/RIGHT]`. Also checks double-tap within 500 ms for dash activation.
2. Convert `dwKeyBitFlag` to `ActionKeyAngle` (one of 8 compass directions in smLib3d angle units: 0, ANGLE_45, ANGLE_90, etc.).
3. Set `lpCurPlayer->Angle.y = ActionKeyAngle` and `lpCurPlayer->MoveFlag = TRUE`.
4. SPACE pressed and not `CHRMOTION_STATE_ATTACK`: try `agFindAttack()`, then `agFindItem()`, then bare attack `SetMotionFromCode(CHRMOTION_STATE_ATTACK)`.
5. CTRL pressed: try skill via `OpenPlaySkill(sinSkill.pRightSkill)`, then `agFindUser()` or `agFindAttack()` depending on skill type.

### Target Finders

**`agFindAttack()`** (src/game/world/action/ActionGame.cpp:282): scans `chrOtherPlayer[0..OTHER_PLAYER_MAX]`, checks:
- `chrOtherPlayer[cnt].Flag && DisplayFlag` (valid, visible)
- Not `CHRMOTION_STATE_DEAD`
- Not `smCHAR_STATE_USER` (not a friendly player target) and not `smCHAR_MONSTER_USER` brood
- `chrOtherPlayer[cnt].RendSucess` (rendered successfully)
- `abs(pZ_delta >> FLOATNS) < 32` (same depth layer in side-scroll; `FLOATNS=8` so this is `abs(z_difference/fONE) < 32`)
- `abs(pX_delta) < AttackRange`
- Facing: `Angle.y < ANGLE_180` means attacking rightward, `>= ANGLE_180` means attacking leftward
- Returns the closest valid enemy in range.

**`agFindUser()`** (src/game/world/action/ActionGame.cpp:333): same structure as `agFindAttack()` but filtered to `smCHAR_STATE_USER` or `smCHAR_MONSTER_USER` (friendly targets for healing skills).

**`agFindItem()`** (src/game/world/action/ActionGame.cpp:384): scans `scItems[0..DISP_ITEM_MAX]`, range 32*fONE with depth tolerance `abs(pZ_delta >> FLOATNS) < 16`. No facing check.

**Magic numbers:**
- Default melee range: `50*fONE` (= 50×256 = 12800 world units) (src/game/world/action/ActionGame.cpp:289).
- Ranged attack uses `lpCurPlayer->smCharInfo.Shooting_Range * fONE`.
- Weapon range adds `lpCurPlayer->AttackToolRange`.
- Default item pickup range: `32*fONE`.
- Depth tolerance (melee): `abs(z) < 32` where z is in world units / fONE.
- Depth tolerance (items): `abs(z) < 16` where z is in world units / fONE.
- Dash double-tap window: 500 ms.

---

## 5. HoMessage / HoButton / HoMessageBox

### Purpose

Provides chat speech bubbles above NPCs and players, clan message banners, shop buy/sell message frames, and modal yes/no dialog boxes. All UI is raster-based (DirectDraw surfaces + GDI `TextOut`).

### `HoMessage` Class (`src/Park/HoMessageBox.h:19`)

Singleton instance `ChatMessage` (file-scope in `HoMessageBox.cpp:4`).

| Field | Type | Meaning |
|-------|------|---------|
| `BoxImage1[9]` | `int` | 9-slice normal message box tile materials (all 9 indices loaded) |
| `BoxImage2[4]` | `int` | 4-corner alternate box materials (indices 0–3 = TL, TR, BL, BR) |
| `BoxImage3[10]` | `int` | 10-tile chat box (speech bubble) materials; ALL 10 indices loaded (MessageBox000–009) |
| `BoxImage4[10]` | `int` | 10-tile selected/active chat box materials; index 4 is NOT loaded (intentional gap — `MessageBoxa004.tga` is skipped) |
| `ClanBoxImage[3]` | `int` | 3-segment horizontal clan name box |
| `ClanBoxImage2[9]` | `int` | 9-slice full clan message box |
| `ShopBoxSellImage1/2[10]` | `int` | Shop "sell" speech bubble tiles; index 4 is NOT loaded in each |
| `ShopBoxByeImage1/2[10]` | `int` | Shop "buy" speech bubble tiles; index 4 is NOT loaded in each |
| `BellaIconImage[3]` | `int` | Bella (premium) icon overlays (indices 0–2) |
| `TextDC` | `HDC` | GDI DC used for text rendering |
| `OldFont` | `HFONT` | Saved font during draw calls |
| `PosX, PosY` | `int` | Last draw position (public, for hit-testing) |
| `DrawMessageBuffer[256]` | `char` | Bubble text: the message after its name prefix or clan-mark spacing, truncated to the buffer's 255 characters |

Key methods:

| Method | Behavior |
|--------|----------|
| `Init()` | Loads all tile textures from `StartImage\MessageBox\*` via `CreateTextureMaterial()`. |
| `DrawMessageBox(x, y, msg, boxAttrib, color)` | Draws a stretched 9-slice box at (x, y), wrapping if it would clip screen edge; writes text via `dsTextLineOut` on a GDI DC from `renderDevice.lpDDSBack->GetDC()`. `boxAttrib` selects BOX_ONE (9-tile) or BOX_TWO (4-corner). |
| `Draw(x, y, msg, lineSize, addLine, boxAttrib)` | Wraps `DrawMessageBox` with line-height calculation. |
| `DrawCharacterMessage(x, y, msg, lineSize, ...)` | Renders a player/NPC chat bubble with optional clan mark and Bella icon. |
| `DrawTwoLineMessage(x, y, msg1, msg2, ...)` | Two-line variant for NPC overhead display. |
| `DrawClanMessage / DrawClanMessageFrame` | Clan-specific message box with 9-slice ClanBoxImage2. |
| `DrawShopSellMessage / DrawShopByeMessage` | Shop-specific colored speech bubbles. |
| `textarrange(char*, bool)` | Splits a multi-byte string into up to 12 lines of 64 bytes each (handles EUC-KR multi-byte). Returns line count. |

**BOX attribute constants** (src/Park/HoMessageBox.h:9–11):

```cpp
#define BOX_ONE   0  // Standard 9-piece border
#define BOX_TWO   1  // 4-corner minimal border
#define BOX_THREE 2  // (unused in rendering code)
```

**BoxImage1 layout (9-slice):** Corners at [0] TL, [2] TR, [6] BL, [8] BR (16×16 px each); top/bottom edge [1],[7] (12×16 px); left/right edge [3],[5] (16×12 px); fill [4] (12×12 px). (src/Park/HoMessageBox.cpp:155–191).

**BoxImage2 layout (4-corner):** [0] TL, [1] TR, [2] BL, [3] BR (all 16×16 px). Edges are still drawn from BoxImage1[1],[7],[3],[5] and fill from BoxImage1[4] even when using BOX_TWO (src/Park/HoMessageBox.cpp:169–191).

**Index 4 gap in BoxImage4 and Shop arrays:** The init code at (src/Park/HoMessageBox.cpp:51–56) explicitly skips `BoxImage4[4]` — it assigns indices 0,1,2,3,5,6,7,8,9. Same gap exists in `ShopBoxByeImage1`, `ShopBoxByeImage2`, `ShopBoxSellImage1`, `ShopBoxSellImage2`. The `MessageBoxa004.tga`, `BMessageBox004.tga`, etc. files are simply absent or skipped. This means `array[4]` holds an uninitialized (0 or garbage) material handle. Any code path that tries to draw tile index 4 from these four arrays will either crash or draw nothing. **`BoxImage3` does NOT have this gap** — all 10 tiles (MessageBox000–009) are loaded correctly.

**`InitMessageBox()`** (src/Park/HoMessageBox.cpp:4043): calls `ChatMessage.Init()`. Called from `GameInit()` (Winmain.cpp:3138) and `HoLogin::Init()`.

### `HoButton` Class (`src/Park/HoMessageBox.h:114`)

Mouse-hover and click tracking for one button with two images (normal / pressed).

| Field | Meaning |
|-------|---------|
| `StateFirstImage` | Material index for normal state |
| `StateThirdImage` | Material index for pressed state (may not be loaded — see `Init()` which only loads `StateFirstImage`) |
| `State` | BUTTON_STATE_NONE / IN / DOWN |
| `ButtonInDownFlag` | Tracks if mouse went down while inside the button |
| `ButtonUseFlag` | Static; global interlock to prevent multiple buttons activating simultaneously |
| `CrashRect` | Screen-coordinate hit rectangle |
| `SizeWidth, SizeHeight` | Dimensions |

`BOOL Main(mouseX, mouseY, downFlag)` — call each frame; returns TRUE on click release.
`BOOL Draw(x, y, BlendFlag)` — renders the button at (x,y).

Note: `HoButton::Init(char* stateFirstImage, char* stateThirdImage)` in practice only calls `CreateTextureMaterial` for `stateFirstImage`; the `stateThirdImage` line is commented out (src/Park/HoMessageBox.cpp:4064–4068). The overload `Init(char*, int, int)` also only loads the first image.

### `HoMessageBox` Class (`src/Park/HoMessageBox.h:146`)

Combines one `HoMessage` with two `HoButton` instances for a modal yes/no dialog.

```cpp
class HoMessageBox {
    HoMessage  Message;
    HoButton   Button[2];   // [0]=OK, [1]=Cancel
public:
    BOOL Flag;              // TRUE while dialog is visible
    BOOL Main(mouseX, mouseY, downFlag);
    BOOL Draw(x, y, msg, color);
    void Init();
};
```

### `HoDrawTexImage()` (src/Park/HoMessageBox.h:15)

Two overloads of a direct blit helper that wraps `dsDrawTexImage` / `HoDrawLinearTexImage`. Used internally by the message box renderers.

---

## 6. Video Playback

### Current player and render boundary

`CParkPlayer` in `src/presentation/media/ParkDXPlayer` uses FFmpeg video/audio
decoders and SDL queued audio. `InitPlayer()` initializes FFmpeg networking once
and registers a frame-overlay callback with RenderDevice. `LoadPlayerFile()`
rejects an empty path, stops any previous playback, opens the resolved source
with interrupt/deadline handling and a 15-second rw_timeout, requires a playable
video stream and initializes its decoder. Audio is optional: an unavailable
audio decoder/device disables audio without rejecting valid video. Failures
close partial media state and return FALSE. The initial destination uses decoded
video dimensions; `PlaySize(x,y,width,height)` rejects nonpositive extents.

`PlayPlayer()` starts a decode worker only when loaded and not already playing.
It joins a finished prior worker, resumes queued audio, and clears playing on
thread-creation failure. `StopPlayer()` requests cancellation, notifies the wait
condition, joins the worker and releases media. Decoded pixels are converted to
RGBA8, not 16-bit RGB555/RGB565. A frame mutex protects pending pixel data,
dimensions and sequence numbers. The worker does not submit GPU commands.

On the rendering side, `Present()` copies a newly published frame under the
mutex, creates/replaces an owned UiImage when dimensions change, maps it,
copies rows using pitchBytes, unmaps to advance the upload revision, and queues
`RenderDevice::DrawImage(destination, image, nullptr, false)`.
The last image can be presented again without decoding/uploading a new frame.
Pixels and texture upload follow [native image contracts](render-device-and-states.md#cpu-images-text-workspace-and-ui-submission).

The unused VFW avictrl implementation and old amstream/DirectDraw header are
not part of the current source/build. Their original pixel conversion details
below are historical; do not restore those APIs for new media integration.

### Historical AVI/VFW reference

### Purpose

Plays intro AVI movies (e.g., company logos, game intro). Uses Windows Video for Windows (VFW) APIs.

### API (`avictrl.h` (removed))

```cpp
int  OpenVideoFile(char *AVIFile);               // Opens stream, returns total frame count
void CloseAVIData();                              // Releases all VFW handles and buffers
void AVIDrawSurface(DIRECTDRAWSURFACE *lpDDSSource, int frame);  // Decode and blit one frame
```

Note: `AVIFrameRead(int frame)` is defined in `avictrl.cpp` but is **not declared in `avictrl.h`**. It is only callable from within `avictrl.cpp` itself. Callers outside that file must use `AVIDrawSurface` directly.

### Global State (`avictrl.cpp` (removed))

| Variable | Type | Meaning |
|----------|------|---------|
| `pas` | `PAVISTREAM` | Open AVI video stream |
| `lFrames` | `LONG` | Total frame count |
| `VideoWidth, VideoHeight` | `int` | Decoded frame dimensions |
| `PlayFrame` | `int` | Last decoded frame index |
| `hic` | `HIC` | Video codec decompressor handle |
| `lpSrcFmt` | `LPBITMAPINFOHEADER` | Source codec format |
| `lpTarget` | `LPBITMAPINFOHEADER` | Target 16-bit RGB format |
| `lpB` | `LPBYTE` | Compressed frame buffer |
| `lpI` | `LPBYTE` | Decompressed 16-bit pixel buffer |

### Pixel Format: RGB555 → RGB565 Conversion

Target format is forced to `SCREEN_BPP = 16` bit (`avictrl.cpp` (removed)). `AVIDrawSurface` applies a per-pixel bit-shift transform (`avictrl.cpp` (removed)):

```c
a = (WORD &)src[cnt<<1];  // read 16-bit pixel
b = a;
b <<= 1;                  // shift all bits left by 1
a &= 0x001F;             // keep bits 0-4 (blue channel, 5 bits — unchanged)
b &= 0xFFE0;             // keep bits 5-15 shifted (now bits 6-15 = G+R in 5-6-5)
(WORD &)dst[cnt<<1] = a | b;
```

This converts a **5-5-5 RGB** (X1R5G5B5) source to **5-6-5 RGB** (R5G6B5): the blue channel (bits 0-4) stays in place; bits 5-14 (green + red in 555) shift left by 1 to become bits 6-15 in 565, creating a 6-bit green field by duplicating the MSB of green. The AVI codec output is thus assumed to be in X1R5G5B5 (Windows standard 15-bit) format.

**Important:** The inner loop hardcodes `cnt < 256` (`avictrl.cpp` (removed)), so only 256 pixels per scanline are processed regardless of `VideoWidth`. Full-width video wider than 256 pixels will be partially drawn.

`AVIFrameRead` skips ahead if `frame - PlayFrame > 15` to avoid stalling (`avictrl.cpp` (removed)).

**AVI pixel format** is **CONFIRMED**: source = X1R5G5B5 (15-bit), target = R5G6B5 (16-bit).

---

## 7. DrawSub — 2-D Rendering Helpers

### Historical API

The table below describes the original DirectDraw/GDI implementation. The compiled
portable adapter in `src/presentation/ui/drawing/Drawsub.cpp` uses `UiDrawList`; its current contract
and remaining host integration are described below.

| Function | Purpose |
|----------|---------|
| `dsTextLineOut(hdc, x, y, str, count)` | `TextOut` with optional window-size offset added based on `dsDrawOffsetArray` flags. |
| `dsGetDrawOffset(sx, sy)` | Adds `dsDrawOffset_X/Y` to `*sx/*sy` based on `dsDrawOffsetArray` flags. |
| `dsMenuCursorPos(lpCursorPos, mode)` | Adjusts cursor coordinates for resolution-scaled menus (shifts from the right/bottom if window > 800×600). |
| `dsDrawColorBox(color, x, y, sizeX, sizeY)` | Untextured colored quad using TL vertices. |
| `dsDrawColorBoxFloat(color, x, y, sizeX, sizeY)` | Float-coordinate variant. |
| `dsDrawTexImage(mat, x, y, w, h, transp)` | Textured quad, integer coords, integer transparency (0–255). |
| `dsDrawTexImageFloat(mat, x, y, w, h, color)` | Float-coordinate textured quad. |
| `dsDrawTexImage(mat, x, y, w, h, surW, surH, tL, tT, tR, tB, transp)` | Sub-texture blit with UV rectangle. |
| `dsDrawTexImageFloat(...)` | Float variant of sub-texture blit. |
| `dsDrawTexImageFloatColor(...)` | Sub-texture blit with explicit DWORD color modulation. |
| `dsDrawTexImageTiled(mat, x, y, w, h, repeatU, repeatV, transp)` | The texture repeated `repeatU` by `repeatV` times over one quad (wrapped, point sampled): the image of that many whole copies side by side. |
| `dsDrawTexBox(materials, x, y, tilesX, tilesY, transp)` | A box of 16-pixel tiles (the item and skill info boxes): corners, whole edges and centre as nine quads (`TexBoxQuads`) instead of one quad a tile; a box narrower than two tiles keeps the tile-by-tile draws. The message box's centre is one repeated quad too. |

### Offset Globals

```cpp
// src/presentation/ui/drawing/Drawsub.cpp:9-11
int dsDrawOffsetArray = 0;  // Bitmask: dsARRAY_RIGHT(1) and/or dsARRAY_BOTTOM(2)
int dsDrawOffset_X    = 0;  // Added to X when dsARRAY_RIGHT is set
int dsDrawOffset_Y    = 0;  // Added to Y when dsARRAY_BOTTOM is set
```

These are set by UI layout code to push elements toward the right/bottom edges in higher-than-800×600 resolution.

**Bitmask constants** (src/presentation/ui/drawing/drawsub.h):
- `dsARRAY_LEFT = 0`, `dsARRAY_TOP = 0` (no-ops)
- `dsARRAY_RIGHT = 1` — add `dsDrawOffset_X` to x coordinate
- `dsARRAY_BOTTOM = 2` — add `dsDrawOffset_Y` to y coordinate

### Resolution Cursor Adjustment

`dsMenuCursorPos` (src/presentation/ui/drawing/Drawsub.cpp:44) compensates for windows wider than 800 px by shifting cursor coordinates inward before passing them to menu hit-tests. Called with `mode=1` to enter menu space, `mode=0` to restore original coordinates. Saves/restores to `BackCursorPos` (static local).

### Portable presentation contract

`UiViewport.h` (removed) maps the original 800×600 design to drawable pixels using
`min(drawableWidth / 800, drawableHeight / 600)`. Both axes use the same scale.
The remaining width or height is exposed to the original right/bottom alignment
rules. Logical extents and offsets retain integer rounding for the existing HUD;
quads and glyphs retain floating-point coordinates through clipping and submission.
At a fractional scale an anchored edge can differ by half a logical unit due to
that rounding; the clipping boundary is always the actual drawable size.

- `UiFrame.width/height` are drawable pixel dimensions. `windowWidth/windowHeight`
  describe input coordinates; zero uses the matching drawable dimension.
- `dsBeginUiFrame` updates the viewport and default logical offsets, clears commands
  and starts drawing. Zero-sized frames emit nothing. `dsEndUiFrame` closes drawing;
  the last valid viewport remains available to input processing.
- The host calls `dsSetUiViewport` on resize before dispatching input, including
  window dimensions when they differ from drawable pixels. `dsUiWidth/Height`
  report logical extents. The original `Winmain.cpp` initialization and the two HUD
  offset setup sites now use this contract; that full translation unit is still
  outside the portable build.
- `dsWindowToUi` converts a window point without menu anchoring. Existing menu
  handlers retain paired `dsMenuCursorPos(cursor, mode)` / `(..., 0)` calls. The
  first converts to logical coordinates and applies the original menu-region
  rules; the second restores the exact window point for world picking. These pairs
  must not nest. Dragged-item and warp-gate exclusions remain part of the adapter.
- Integer draw helpers retain their existing offset behavior. Float helpers take
  already-positioned logical coordinates. Scale is applied once to every emitted
  quad, including font glyphs, followed by pixel clipping with corresponding UV
  interpolation. The renderer consumes this pixel-coordinate command list.
- Text uses the existing bitmap-font loader. Its color argument retains the
  original Win32 `RGB()`/COLORREF layout (`0x00BBGGRR`); colored quads use ARGB.
  Both are converted to the renderer's ABGR command format.

The modern `BuildWorldViewProjection` already uses vertical FOV and drawable aspect
ratio. Regression checks exercise this with large Q8 world positions. The retained
`smPOINT3D::xform2d` and sphere-screen bounds now use 64-bit intermediate products:
`X * viewdistZ` and `Bound * viewdistZ` can overflow 32 bits at high resolutions.
Integer division rounding and stored coordinates remain unchanged; unrepresentable
projected points use the existing `CLIP_OUT` sentinel. `fONE`, `FLOATNS`, file
records, network fields and game readers are unchanged by this presentation work.

Validation on 2026-09-13 covers 640×480, 800×600, 1600×1200, 1920×1080,
2560×1080, 3840×2160, portrait 600×800, repeated resize, minimize, HiDPI input,
right/bottom hit regions and cursor restoration. The original Bellatra font assets
are read from `bin/Client`; glyph scale, color and long-label clipping are checked.
Render tests (OpenGL and D3D11 at the time, Vulkan now) read back pixels inside
and outside a scaled rectangle.
Linux/GCC and MinGW x64 builds are exercised; Windows executables are checked under
Wine, which does not establish native Windows visual parity.

This is adapter and projection validation, **not an in-game HUD acceptance test**.
The portable original client loop is not yet built: remaining GDI/DirectDraw draw
callers, opening screens, world labels/picking, per-frame live interaction state,
tooltip flows and keyboard focus still require integration and execution in the
actual host. No in-game screenshots were captured. Native Windows and macOS/HiDPI
hardware validation remain outstanding.

---

## 8. ItemForm / ItemForm2 — Item Integrity Checksum Constants

### Purpose

`src/game/items/ItemForm.h` and `src/game/items/ItemForm2.h` define the constants used to generate and verify server-side item checksums (`rsGetItem_ServerForm()`). These are **not** visual UI forms.

### Constants

Both headers define the same values:

| Macro | Value | Meaning |
|-------|-------|---------|
| `ITEM_FORM_ADD1` | 1 | Additive constant 1 in hash accumulation |
| `ITEM_FORM_ADD2` | 5 | Additive constant 2 |
| `ITEM_FORM_MULT` | 43 | Multiplier |
| `ITEM_FORM_START_MASK` | `0xF5F5` | AND mask applied to initial seed `(Key*CODE)` |
| `ITEM_FORM_CODE_MASK` | `0xFCF` | AND mask on running counter |
| `ITEM_FORM_CODE_SHIFT` | 14 | Bit shift in final XOR step |

### Version 1 (`ItemForm.h`) vs Version 2 (`ItemForm2.h`)

The constants are identical; the active version is selected by `#ifdef _NEW_ITEM_FORMCODE2`. Version 2 also hashes fields in a different order (ItemForm2 omits `ItemName`/`CODE` from the beginning, adds them at the end).

### `rsGetItem_ServerForm(sITEMINFO *lpItemInfo)` (defined in both headers)

Returns a `DWORD` checksum by:
1. Computing `rsGetRefromItemCode2()` (or v1 equivalent) over key fields of `sITEMINFO`.
2. XOR with aging-protect bytes: `(AgingProtect[0]*7) ^ (AgingProtect[1]*9)`.
3. Adding bits from `dwCreateTime`.
4. Final XOR with `ItemHeader.Head` and a shifted `dwChkSum`.

Called server-side when items are transferred to detect tampering. Cross-referenced in `sITEMINFO` (see `docs/gameplay/character-system.md`).

---

## 9. Graphics Options Window

`src/presentation/ui/GraphicsOptionsWindow.{h,cpp}` (`Priston::Ui::GraphicsOptions`)
is the in-game editor of the [graphics settings](../data/ini-and-config.md#graphics-settings-ptregrgx).

- Entry: while the System menu is open (`ExitButtonClick`, opened with the System
  button, `X` or ESC), a "Graphics" entry is drawn directly above the menu image
  (`(698, 480)` of the bottom-anchored 800x600 layout, 96x20). Clicking it closes
  the System menu and opens the window. The menu's original Option/Help, Replay
  and Exit slots are unchanged.
- Window: the game's help box (`cSINHELP`'s art, drawn the same way): a frame of
  32-pixel tiles 9 columns by 16 rows (352x544, centered) from `HelpBoxCorner`,
  `HelpBoxLine` and `box3`-`box9`, the `Box_Line` separator, the
  `box-test-title.bmp` plate titled "Graphics", and the `box-test-title2.bmp`
  plate with the message box's OK button (grey, yellow under the cursor), which
  closes it. One 17-pixel row per option, its label left and its value right
  in yellow (quality preset, VSync, frame-rate limit, anti-aliasing (Off, FXAA,
  SMAA, MSAA 2x, 4x or 8x, TAA), render resolution (50, 67, 77, 87 or 100%),
  ambient occlusion, contact shadows, screen reflections, indirect light,
  reflection probes, volumetric light (off/low/high), sun shadows
  (low/high/ultra), depth of field, motion blur, lamp shadows, ray-traced
  shadows, lamp lighting, tone mapper, night vision, lens effects, colour
  grading, physical sky, clouds); the row under the cursor is highlighted. A
  click on a row selects the next value, a shift+click or a right click the
  previous one, as the hint line under the rows says. The frame-rate limit is
  greyed while VSync is on, the render resolution unless anti-aliasing is TAA,
  lamp shadows while lamp lighting is per vertex, and ray-traced shadows read
  "Unsupported" (greyed) on a GPU without ray queries.
- A preset row change applies `ApplyQualityPreset` (VSync, frame-rate limit and
  tone mapper are kept); any other change re-selects the preset with
  `MatchingPreset`, so a non-matching combination reads Custom.
- Every change calls `SetGraphicsSettings` (applied by the renderer on the next
  frame, without a device reset) and writes all graphics keys to `ptReg.rgx` in one
  `SetRegStrings` call.
- Input: the window is modal. `sinProc` routes left/right button-down to it first
  and drops button-up and key events while it is open; `StopCharMotion` returns
  TRUE over the window or the entry, so world clicks do not move the character.
  ESC closes it before any other ESC action (WinMain `WM_KEYDOWN`).
- Drawing: `sinDraw` draws its boxes (`dsDrawColorBoxFloat`, screen coordinates)
  inside a `BeginScene`/`EndScene` pair just before the message box, then its
  labels with GDI text on the UI text DC (`sinFont`). Hit tests use
  `pRealCursorPos`, the cursor before the 800x600 menu remapping.

---

## Control Flow / Lifecycle Summary

```
GameInit() [Winmain.cpp:~3120]
  └─ CreateBeforeFullZoomMap()    // one-time zone map materials
  └─ InitMessageBox()             // ChatMessage.Init()

Each game frame:
  PlayMain() [Winmain.cpp:1978]
    ├─ if ActionGameMode → ActionGameMain()    // side-scroll keys
    ├─ else → normal arrow-key camera rotation
    ├─ AutoCameraFlag tracking
    └─ MainFullZoomMap()  (if g_IsDxProjectZoomIn)

  Render pass [Winmain.cpp:~4300]
    ├─ TraceCameraMain() if AutoCameraFlag
    ├─ ActionCamera setup if FIELD_STATE_ACTION
    ├─ smRender.OpenCameraPosi(x,y,z,&rotMat)
    ├─ if g_IsDxProjectZoomIn → DrawFullZoomMap()
    ├─ else if MapOnFlag → DrawFieldMap() (minimap)
    └─ smRender.CloseCameraPosi()

Opening sequence (HoOpening::Main/Draw):
    └─ s_AutoCamera.FrameMain(m_AutoCameraFrameTime)  // advance
         returns 1 → normal play; spawn particles if retval==1
         returns 2 (frame >= 166000) → begin CinemaFadeState=STATE_FADE_IN
         returns 0 → animation ended (clamp at m_LastFrame-1)
    └─ SetCameraCharPos()
    └─ read s_AutoCamera.m_fCameraPos_*, m_eCameraRotMat
    └─ smRender.OpenCameraPosi(x, y, z+WaveCameraFactor*8, &s_AutoCamera.m_eCameraRotMat)
```

### FullZoomMap State Machine

| State | `g_IsDxProjectZoomIn` | Trigger |
|-------|-----------------------|---------|
| Closed | 0 | `SetFullZoomMap(0)`, ESC, death, trading modal |
| Open | 1 | `SetFullZoomMap(1)` from `sinCheck_ShowHelpMap()` (M key) |
| Zone changed | 1 | Player crosses into new field, or user clicks zone label |

---

## Non-Obvious Conventions and Gotchas

1. **Coordinate swap in ASE parsing** — `*CONTROL_POS_SAMPLE` stores `x y z` but the engine reads them as x→x, y→z, z→y (src/presentation/camera/CAutoCamera.cpp:245–249). Fixing a camera path bug requires accounting for this swap.

2. **Angle units** — smLib3d uses integers where `ANGLE_360` is the full rotation. `ANGLE_90`, `ANGLE_45`, etc. are fractions of `ANGLE_360`. The `& ANGLE_MASK` (= `ANGCLIP`) wraps values. All of `m_iCameraRot_*`, `any`, `anx` use these units.

3. **Position scale: 256 = fONE** — `m_fCameraPos_* *= 256.f` (src/presentation/camera/CAutoCamera.cpp:666–668). This 256 is `fONE` (`smType.h` (removed; now `src/core/GameUnits.h`)) — the same world-coordinate fixed-point scale used everywhere in the engine. Camera positions coming out of `FrameMain` are in the same units as `lpCurPlayer->pX/Y/Z`.

4. **Rotation matrix scale: wfONE = 32768** — `smEMATRIX` elements use `wfONE = 32768` as their scale (15-bit fractional). When `DXtoEMatrixFromFMatrix` converts a Direct3D float matrix to `smEMATRIX`, it multiplies by `wfONE`. This is distinct from `fONE`.

5. **Player dot on world map uses world-coord Z for vertical** — `lpCurPlayer->pZ` not `pY`, because the world is a flat plane (Y = height, Z = depth). The minimap renders X→right, Z→up-of-map.

6. **`g_IsDxProjectZoomIn`** — Used as a boolean but is `int`; values > 1 are possible in theory but only 0/1 are set in practice.

7. **Index 4 gap in BoxImage4 and Shop arrays** — `BoxImage4[4]`, `ShopBoxByeImage1[4]`, `ShopBoxByeImage2[4]`, `ShopBoxSellImage1[4]`, `ShopBoxSellImage2[4]` are never initialized in `HoMessage::Init()` (src/Park/HoMessageBox.cpp:51–113). They contain zero/garbage material handles. Accessing them will silently draw nothing or crash. `BoxImage3[4]` IS properly loaded (no gap in BoxImage3).

8. **`HoMessage::MessageFrameSelectFlag`** — Static member, default TRUE. If FALSE, the message box skips drawing the decorative frame. Controlled via `SetMessageFrameSelect()`. Used to hide frames during certain intro states.

9. **AVI pixel format** — Source must be X1R5G5B5 (15-bit RGB555). The per-pixel loop converts to R5G6B5 (16-bit RGB565). Do not pass 32-bit surfaces. The inner loop processes exactly 256 pixels per scanline regardless of video width (`avictrl.cpp` (removed)).

10. **`AVIFrameRead` is internal** — Not declared in `avictrl.h`; only used within `avictrl.cpp`. External callers use only `OpenVideoFile`, `CloseAVIData`, `AVIDrawSurface`.

11. **Server does not compile any of these files** — The entire `src/Park/`, `src/HoBaram/`, `FullZoomMap.cpp`, `ActionGame.cpp`, `CAutoCamera.cpp`, `avictrl.cpp`, `Drawsub.cpp` are client-only. They are absent from the server project files.

12. **HoButton::StateThirdImage never loaded** — In `HoButton::Init(char*, char*)`, the line that would load `stateThirdImage` is commented out (src/Park/HoMessageBox.cpp:4067). Only the normal-state image is ever loaded.

---

## Cross-References

- `docs/gameplay/character-system.md` — `sITEMINFO` struct (referenced by `ItemForm.h`); `smCHAR` / `CHRMOTION_STATE_*` used by `ActionGame`.
- `src/game/world/field.h` — `sFIELD`, `ACTION_FIELD_CAMERA` (at line 111), `FIELD_STATE_ACTION` (0xB00 at line 44) used by the camera mode switch.
- `src/presentation/ui/sinInterFace.cpp` — holds the `sinCheck_ShowHelpMap()` function that calls `SetFullZoomMap(1)`.
- `src/game/actors/character.cpp` — calls `SetFullZoomMap(0)` on player death (line 4648).
- `smType.h` (removed; now `src/core/GameUnits.h`) — `fONE=256`, `wfONE=32768`, `FLOATNS=8`, `ANGLE_*` constants, `smEMATRIX`, `smMATRIX`.
- `src/smLib3d/` — `smTM_POS`, `smDTM_ROT`, `smRender`, `smDMatrixFromQuaternion`, `D3DMath_QuaternionSlerp`, `smEMatrixInvert`, `smEMatrixMult`.
- `src/app/HoLinkHeader.h` — exports `InitMessageBox()`, `extern HoMessage ChatMessage`.
