# Fonts, Text & Input

## Purpose

Priston Tale Classic uses a custom bitmap-font pipeline (`FontImage`) for styled
HUD overlays and a platform text path for chat, tooltips and other UI. Windows
GDI rasterizes into a CPU text canvas, never a DirectDraw backbuffer. The portable
path uses FreeType glyph atlases. Windows Edit controls (`hTextWnd`) and IME APIs
handle live input/composition separately from rendering. CurseFilter and
CStrClass operate on the game's byte strings; rendering changes do not transcode
network fields or assets. The build is English-only: every GDI font is
`"Comic Sans MS"` with `DEFAULT_CHARSET`, and there is no language switch (see
[localization.md](../systems/localization.md)).

### Active text ownership and submission

`render/bridge/GameRenderDevice.cpp` owns platform text rasterization and the
device's lazy `UiTextCanvas`. `GetUiTextDC` obtains a context and
`ReleaseUiTextDC` queues the resulting text into the existing UI list. There is
no exported primary/back image, target-kind selector or implicit framebuffer
mapping. Calls use the render thread/drawing critical section and must pair
acquire/release before resize or shutdown. After the backend accepts new dimensions,
the next acquisition resizes CPU text storage while retaining reusable texture
slots/cache keys. Allocation failure preserves the old storage and reports
E_FAIL; it does not silently submit text at the wrong size.

On Windows, the canvas uses a top-down 32-bit BGRA DIB and CPU RGBA storage.
Acquisition clears the previous damage area and writes a 255 sentinel in the
DIB's reserved byte. GDI writes clear that byte; release calls GdiFlush before
examining pixels. A changed RGB value **or** changed sentinel identifies ink,
including black glyphs on transparent black. Painted pixels receive alpha 255;
untouched pixels remain transparent. SetBoundsRect/GetBoundsRect track damage;
LPtoDP converts its corners to device coordinates before clipping. Failure to
obtain reliable damage uses the full bitmap. Only the nonempty ink rectangle
is packed/uploaded, and successive pending labels use distinct texture slots
until the frame is presented. The crop buffer and texture slots retain capacity
between frames. A text-measurement-only DC with no ink queues no quad.

Transient screen acquisition clears RGBA by row and initializes whole BGRA
pixels to `0xff000000`. Release converts independent 32-bit pixels using byte
masks and sets alpha to 255 for every value different from that sentinel.
Byte-buffer reads/writes use `memcpy`, without aliased integer pointers or an
alignment requirement. Ink bounds are reduced from the first and last covered
pixel of each row rather than updated for every glyph pixel. This path relies
on the transparent initial canvas and clearing the previous acquisition's
damage; persistent `UiImage` contexts retain their separate comparison against
existing RGB and preserve untouched alpha. Font selection, GDI rasterization,
codepage interpretation and draw order are unchanged by the conversion.

The F9 overlay and its two actor-name columns share a single text acquisition
in `presentation/ui/GameHud.cpp`. Their union can produce a large, sparse ink
rectangle. The current Windows path still rasterizes and uploads that union on
each draw; enabling the overlay therefore adds CPU text work and texture
traffic as well as enabling frame diagnostics. Frame comparisons must use the
same overlay state. `RenderDebugOverlay.cpp` formats the completed frame's
metrics; displaying those values is not a zero-cost measurement channel.

The portable path stores a native PortableDc and uses the font's 256-entry
glyph table, indexed by unsigned source bytes. Screen TextOut queues atlas
glyph quads; releasing that context does not upload the unused full-screen CPU
bitmap. It does not implement Unicode shaping or guarantee Windows codepage/GDI
metric equivalence. Offscreen `UiImage::GetDC/ReleaseDC` instead rasterizes into
that image's CPU pixels; it never submits UI. `RenderDevice::DrawImage` is the
explicit submission boundary for these images and decoded video frames.
Mapping/reading an image cannot switch the device's text path into framebuffer
emulation. Pixel layout, revisions and image mapping are specified in
[native image contracts](render-device-and-states.md#cpu-images-text-workspace-and-ui-submission).

The detailed language/content tables below retain historical source locations
where indicated; they are not evidence of an active obsolete graphics API.

---

## Key files

| Path | Role |
|---|---|
| `src/presentation/ui/text/FontImage.h` / `FontImage.cpp` | Bitmap atlas and glyph metrics; typed triangle-strip submission. Client rendering caller, shared target membership. |
| `src/presentation/ui/events/BellatraFontEffect.h` / `BellatraFontEffect.cpp` | Animated event banners (scale, rotate, blend) over CPU BMP images and TGA materials; calls `DrawFontImage` for seal names. Client rendering caller, shared target membership. |
| `src/presentation/ui/text/TextMessage.h` / `src/presentation/ui/text/TextMessage.cpp` | Defines the `mg*` UI message globals (`mgRequestTrade`, `mgDiconnect*`, etc.) by `#include`ing `Language/English/e_TextMessage.h` and `e_QuestMsg.h`. |
| `src/platform/input/Ime.h` / `src/platform/input/Ime.cpp` | `ImeClass`: thin wrapper over `imm.h` APIs; reads composition string, candidate list, and IME info. Instantiated as `IMETest`, but no live code calls `GetInfoPerTime()`. |
| `src/game/social/chat/CurseFilter.h` / `src/game/social/chat/CurseFilter.cpp` | Profanity filter: loads XOR-obfuscated word-lists (`.cht`), scans DBCS-aware, masks/replaces matches. Compiled, but nothing loads a list or calls a matcher. |
| `src/shared/STRCLASS.H` / `src/shared/STRCLASS.CPP` | `CStrClass`: a hand-rolled MFC-style string class (heap-allocated `LPTSTR`, copy-on-modify). Used by `ImeClass` and several UI subsystems. |
| `src/presentation/ui/drawing/drawsub.h` / `src/presentation/ui/drawing/Drawsub.cpp` | `dsTextLineOut()`: thin wrapper over Win32 `TextOut` that applies the menu-offset (`dsDrawOffset_X/Y`). The single call-site for all GDI text output in UI. |
| `src/app/sinSubMain.cpp` / `sinSubMain.h` | Defines and creates the three game-UI GDI font handles (`sinFont`, `sinMessageFont`, `sinBoldFont`) in `sinCreatFont()`. Called from `InitSub()` at startup. |
| `src/presentation/ui/sinInterFace.cpp` | Chat input display: reads `hTextWnd` content via `GetWindowText`, draws with `sinFont`/`hFont` + shadow-pass via `dsTextLineOut`. Contains a leftover mid-function `#include "Language/language.h"` in `cINTERFACE::Draw()`. |
| `src/app/WinMain.cpp` | Entry point for font/input init: declares `hFont` (line 288), creates `hTextWnd` (WS_CHILD EDIT, line 637), calls `SetCreateFont()` (line 4583) for the global `hFont`, registers `EditWndProc01` subclass (line 640). |

---

## Font system 1: Bitmap texture-atlas font (`FontImage`)

### Data

The atlas is `image\Bellatra\FontImage.tga` (a single texture loaded via `CreateTextureMaterial`). Glyph layout metadata is in the binary file `image\Bellatra\FontImagePos.dat`, which is a raw dump of two C arrays:

```
SFontImageChInfo s_FontImageChInfo[126];        // ASCII chars 0-125
SFontImageChInfo s_SpecialFontImageChInfo[10];  // special symbols
```

(`src/presentation/ui/text/FontImage.cpp:13-14`: `#define DMAX_FONT_IMAGE 126` and `#define DMAX_SPECIAL_FONT_IMAGE 10`)

### `SFontImageChInfo` struct (`src/presentation/ui/text/FontImage.cpp:22-31`)

| Field | Type | Meaning |
|---|---|---|
| `IsCh` | `int` | Non-zero if this glyph slot is valid |
| `iWidehPixel` | `int` | Glyph width in pixels (at scale 1.0) |
| `fTexSt_x/y` | `float` | UV top-left in the atlas texture |
| `fTexEnd_x/y` | `float` | UV bottom-right in the atlas texture |

All glyphs share a fixed height of `DFONT_HEIGHT_PIXEL = 26.f` pixels (`src/presentation/ui/text/FontImage.cpp:17`).

### Key functions

```cpp
void CreateFontImage(void);   // src/presentation/ui/text/FontImage.cpp:96
```
Called once at game startup from `Winmain.cpp:3127` (inside `playmain`'s init block, after `sinInit()`). Loads the TGA texture as a material, then `fread`s both `SFontImageChInfo` arrays from `FontImagePos.dat`.

```cpp
int DrawFontImage(char *lpStr, int xPos, int yPos, DWORD rgba, float fRatio=1.f);
// src/presentation/ui/text/FontImage.cpp:117
```
Iterates the string byte by byte (single-byte only; **not DBCS-safe**). For each character, looks up `s_FontImageChInfo[lpStr[i]]`. If `IsCh` is set, calls `DrawFontBackToTexture2D` to emit a native `PrimitiveTopology::TriangleStrip` quad scaled by `fRatio`. Space (`lpStr[i] == 32`) advances `retNum` by `int(16*fRatio)` without drawing (but note: `xOffset = retNum` so this also advances position). Wraps the entire loop in `BeginScene`/`EndScene`. Returns the right edge pixel of the last glyph drawn.

```cpp
int DrawSpecialFontImage(int SpecialNum, int xPos, int yPos, DWORD rgba, float fRatio=1.f);
// src/presentation/ui/text/FontImage.cpp:147
```
Renders a single special glyph (0 to `DMAX_SPECIAL_FONT_IMAGE-1`) from `s_SpecialFontImageChInfo`. Guards: `SpecialNum` out of range or `IsCh <= 0` returns 0. Used by `BellatraFontEffect.cpp` to draw team mark icons.

### Internal renderer (`src/presentation/ui/text/FontImage.cpp:48`)

```cpp
static int DrawFontBackToTexture2D(SFontImageChInfo *lpFontInfo, float fPos_x, float fPos_y,
                                    DWORD rgba, float fRatio);
```
Builds four `Priston::Render::ScreenVertex` values in screen space (`rhw=1`,
`sz=0`, packed color, zero overflow and one UV pair). The authored `-0.5f`
position offset is retained. Binds the borrowed asset texture handle using
`renderDevice.SetTexture(0, smMaterial[s_iFontImageMatNum].smTexture[0])`, then
calls `SubmitVertices(PrimitiveTopology::TriangleStrip, tlVertex, 4)`; the array
overload supplies capacity. The bridge performs native triangle expansion and
copies the vertices. There is no SDK vertex flag or interface dereference.
`IsDevice()` is checked before submission. Return remains the right-edge X pixel.

**Gotcha:** This font has 126 slots (indices 0-125), and DrawFontImage indexes
them with an unchecked plain `char`. Values above 125, or negative signed-char
values, can read outside the array; they are **not safely skipped**. Callers must
provide the existing single-byte atlas domain, not multibyte Korean/Japanese
strings. Bellatra uses authored labels such as `"Quake seal"` and `"5000 Point UP"`.
Typed vertex validation does not validate these earlier glyph-table accesses.

---

## Font system 2: Platform text rasterization and UI composition

This is the dominant text path for all in-game UI: chat messages, item tooltips, inventory text, skill descriptions, status display, NPC dialog, quest text.

### Global font handles

Three global `HFONT` handles are central:

| Variable | Declared in | Created in | Used for |
|---|---|---|---|
| `hFont` | `src/app/WinMain.cpp:288` (global), `extern` in `src/app/playmain.h:203` | `SetCreateFont()` in `src/app/WinMain.cpp:4583` | Chat input display (`sinInterFace.cpp:826`), login UI (`HoLogin.cpp`) |
| `sinFont` | `src/app/sinSubMain.cpp:23` / `extern` in `sinSubMain.h:275` | `sinCreatFont()` in `sinSubMain.cpp:815` | Item tooltips, inventory text, skill names, all in-game overlay text |
| `sinMessageFont` | `sinSubMain.cpp:24` / `sinSubMain.h:276` | `sinCreatFont()` | Message-box text |
| `sinBoldFont` | `sinSubMain.cpp:25` / `sinSubMain.h:277` | `sinCreatFont()` | Bold item names, emphasis text |

Additionally, `s_EventScore_Font` (private `static HFONT` in `BellatraFontEffect.cpp:94`) is used to draw Bellatra event team scores.

### Font creation

Every GDI font uses face `"Comic Sans MS"`, `DEFAULT_CHARSET`, `OUT_DEFAULT_PRECIS`, `CLIP_DEFAULT_PRECIS`, `DEFAULT_QUALITY` and `VARIABLE_PITCH`:

| Handle | Created by | Height × width | Weight |
|---|---|---|---|
| `sinFont` | `sinCreatFont()` (`src/app/sinSubMain.cpp`) | 14 × 6 | `FW_NORMAL` |
| `sinMessageFont` | `sinCreatFont()` | 16 × 7 | `FW_NORMAL` |
| `sinBoldFont` | `sinCreatFont()` | 16 × 7 | `FW_ULTRABOLD` |
| `hFont` (global) | `SetCreateFont()` (`src/app/WinMain.cpp`) at start-up | 16 × 0 (default width) | `FW_NORMAL` |
| `hFont` (same global) | `HoLogin::Load()` (`src/presentation/ui/login/HoLogin.cpp`) on entering character select | 16 × 0 | `FW_NORMAL` |
| `s_EventScore_Font` | `BellatraFontEffect.cpp` | 16 × 0 | `FW_NORMAL` |

`HoLogin::Load()` overwrites the global `hFont` without deleting the previous handle; only `WinMain.cpp` deletes `hFont`, at shutdown. `HoLogin` also declares a member `HFONT Font` that it selects into the text DC and deletes in `HoLogin::Close()`, but nothing assigns it and the constructor does not initialise it.

### Rendering pattern

Nearly all UI text follows this exact GDI pattern:

```cpp
HDC hdc;
renderDevice.GetUiTextDC(&hdc);           // Acquire the CPU text workspace
SelectObject(hdc, sinFont);               // or sinBoldFont, hFont, etc.
SetBkMode(hdc, TRANSPARENT);
SetTextColor(hdc, RGB(r, g, b));
dsTextLineOut(hdc, x, y, szText, len);    // wraps TextOut() with offset
// ... more text with color changes ...
renderDevice.ReleaseUiTextDC(hdc);        // Queue the text, without presenting
```

`dsTextLineOut` is defined at `src/presentation/ui/drawing/Drawsub.cpp:13`:
```cpp
int dsTextLineOut(HDC hdc, int x, int y, LPCTSTR lpszString, int nCount) {
    if (dsDrawOffset_X || dsDrawOffset_Y) {
        if (dsDrawOffsetArray & dsARRAY_RIGHT)  x += dsDrawOffset_X;
        if (dsDrawOffsetArray & dsARRAY_BOTTOM) y += dsDrawOffset_Y;
    }
    return TextOut(hdc, x, y, lpszString, nCount);
}
```

The offset variables `dsDrawOffset_X`, `dsDrawOffset_Y`, `dsDrawOffsetArray` (defined in `src/presentation/ui/drawing/Drawsub.cpp:9-11`, declared in `src/presentation/ui/drawing/drawsub.h`) allow the menu system to shift all text output when UI panels are repositioned. The `dsARRAY_RIGHT` / `dsARRAY_BOTTOM` flags in `dsDrawOffsetArray` gate whether each axis is shifted.

### Item tooltip color coding (`src/game/items/sinItem.cpp:4114-4210`)

Item tooltip text uses extensive `SetTextColor` changes to convey quality/type.
All 17 `SetTextColor` calls in the tooltip draw loop are at lines 4114-4210; lines
4214-4259 are the language-conditional `dsTextLineOut` dispatch block, not color
assignments. The full verified color table (evidence: sinItem.cpp line numbers below):

| Color (RGB) | Source line | Meaning |
|---|---|---|
| `RGB(255,255,255)` | `4114` | Default/normal stat text (reset at start of each line) |
| `RGB(128,255,128)` | `4118` | Item name when `UniFlag` is set (unique/special item prefix) |
| `RGB(222,231,255)` | `4120` | Item name when no `UniFlag` and no `sinItemKindFlag` (normal item) |
| `RGB(150,255,255)` | `4125` | Item name when `sinItemKindFlag == ITEM_KIND_CRAFT` |
| `RGB(255,250,0)` | `4128` | Item name when `sinItemKindFlag == ITEM_KIND_AGING` |
| `RGB(132,50,254)` | `4131` | Item name when `sinItemKindFlag == ITEM_KIND_QUEST_WEAPON` (purple) |
| `RGB(255,100,29)` | `4134` | Item name when `sinItemKindFlag == 100` (orange; unnamed type) |
| `RGB(0,0,0)` | `4151` | Aging-bonus level number (`+N`) drawn as shadow when `AgingGageFlag` is set |
| `RGB(255,255,255)` | `4161` | Reset to white before per-line color overrides below |
| `RGB(110,165,250)` | `4164` | Mix/compose stat lines (when `Count+1 == MixItemLine[j]`) |
| `RGB(119,200,254)` | `4167` | Aging stat lines when `AgingGageFlag` is set (when `Count+1 == AgingItemLine[j]`) |
| `RGB(164,199,41)` | `4176` | Special-class stat body lines (when `SpecialItemLine <= Count+2`) |
| `RGB(255,220,0)` | `4180` | Special-class name line and last special-class line (gold) |
| `RGB(255,180,100)` | `4185` | Require-level lines the player does not meet (`RequireLine[j]`) |
| `RGB(255,0,0)` | `4188` | Explicitly flagged red lines (`RedLine[j]`) |
| `RGB(247,243,193)` | `4194` | Last tooltip line when shop is open (private-shop description, cream) |
| `RGB(125,180,175)` | `4203` | Quest-item name line (`QuestItemLine`) |
| `RGB(65,177,255)` | `4210` | Private-shop price line (`MyShopItemPriceLine`) |

`sinBoldFont` is selected for item name headers (line 4143, 4201); `sinFont` for
individual stat lines (line 4197). The two commented-out colors at lines 4124 and
4168-4169 (`RGB(132,240,254)`, `RGB(110,165,250)`, `RGB(255,220,100)`) are
inactive alternatives left in the source.

---

## Font system 3: Bellatra animated font effects (`BellatraFontEffect`)

A separate animation system for Bellatra dungeon event banners (loading, countdowns, round start/end, team scores). Entirely client-side.

### Constants (`src/presentation/ui/events/BellatraFontEffect.h`)

```
BELLATRA_IMAGE_COUNT         = 9    // CPU UiImage objects (BMP)
DMAX_BELLATRA_TEX_IMAGELIST   = 21   // texture materials (TGA)
DMAX_BL_MIN_EFFECT_INFO_SUBNUM = 40  // keyframes per min-effect
DMAX_BL_MIN_EFFECT_INFO        = 50  // total min-effect descriptors
DMAX_BL_EFFECT_INFO_SUBNUM     = 20  // sub-effects per composite
DMAX_BL_EFFECT_INFO            = 40  // total composite effects
DMAX_BL_MIN_EFFECT             = 20  // live instances per priority bucket
DELAY_LOOP = -1   // special sentinel: loop forever
DELAY_STOP = -2   // special sentinel: hold last frame
```

### Effect type enum `EBL_FontEffectType` (`src/presentation/ui/events/BellatraFontEffect.h:25-59`)

32 values (0–31):

| Value | Name | Description |
|---|---|---|
| 0 | `E_BL_ZERO` | Null/invalid |
| 1 | `E_BL_LODING` | Loading bar animation |
| 2 | `E_BL_CHANGE_TRUE` | Team change (success) |
| 3 | `E_BL_CHANGE_FALSE` | Team change (fail) |
| 4 | `E_BL_FONT_ROUND` | Round banner |
| 5-12 | `E_BL_FONT_COUNT_1` – `E_BL_FONT_COUNT_8` | Countdown digits 1-8 |
| 13 | `E_BL_FONT_START` | Round start banner |
| 14 | `E_BL_FONT_STAGE` | Stage banner |
| 15 | `E_BL_FONT_COMPLETE` | Stage complete banner |
| 16 | `E_BL_FONT_FAIL` | Stage fail banner |
| 17 | `E_BL_FONT_CON` | Connect banner |
| 18-24 | `E_BL_QUAKE_SEAL` – `E_BL_POINT_SEAL` | Seal-type image overlays |
| 25-31 | `E_BL_FONT_QUAKE_SEAL` – `E_BL_FONT_POINT_SEAL` | Seal name text (uses `DrawFontImage`) |

### Image type enum `EBL_IMAGE_TYPE` (`src/presentation/ui/events/BellatraFontEffect.h:62-67`)

```
E_BL_SURFACE       = 0  // CPU BMP image submitted through DrawFzmImage
E_BL_MAT_GROUP     = 1  // typed textured quad (TGA material)
E_BL_FONT_MAT_GROUP = 2 // calls DrawFontImage() for ASCII seal name
```

### Priority enum `EBL_FontEffectPriority` (`src/presentation/ui/events/BellatraFontEffect.h:71-76`)

```
E_BL_PRIORITY_1 = 0
E_BL_PRIORITY_2 = 1
E_BL_PRIORITY_3 = 2
```
Priority 3 is drawn first (back-to-front reversed loop in `DrawBellatraFontEffect`).

### Key structs

**`SBL_MinFontEffectInfo`** (`src/presentation/ui/events/BellatraFontEffect.h:100-110`) — static descriptor for one animation sequence (loaded from `Bellatra.dat`):
- `eBL_ImageType` (`EBL_IMAGE_TYPE`): rendering mode
- `MaxFrameNum` (`int`): number of keyframes
- Per-keyframe arrays (indexed 0..MaxFrameNum-1, size `DMAX_BL_MIN_EFFECT_INFO_SUBNUM=40`):
  - `FrameMatBuff[]` (`int`): texture/surface index
  - `DelayTime[]` (`int`): ticks per frame; `DELAY_LOOP`/`DELAY_STOP` are sentinels
  - `PosMove[]` (`POINT`): position target
  - `ScaleNum[]` (`SIZE`): scale target
  - `Rot3d[]` (`POINT3D`): rotation target
  - `BlendNum[]` (`BYTE`): alpha/blend target

**`SBL_MinFontEffect`** (`src/presentation/ui/events/BellatraFontEffect.h:114-147`) — live instance of an animation (one of `DMAX_BL_MIN_EFFECT=20` pooled per priority bucket):
- `lpBL_MinEffectInfo` (`SBL_MinFontEffectInfo*`): pointer to static descriptor
- `eBL_Type` (`EBL_FontEffectType`): effect type
- `Life` (`int`): 0 = dead slot, 1 = active
- `FrameNum`, `FrameTime` (`int`): current keyframe and elapsed ticks within it
- `Pos` (`POINT`), `Size` (`SIZE`): base screen position and size
- `fPos_x/y`, `fScale_x/y`, `fAng_x/y/z`, `fBlend` (`float`): current interpolated values
- `fPosStep_x/y`, `fScaleStep_x/y`, `fAngStep_x/y/z`, `fBlendStep` (`float`): per-tick deltas computed from keyframe targets / `DelayTime`
- `eEventNum` (`EBL_EVENT_TYPE`): triggers `DrawEventScore()` when frame reaches `DELAY_STOP`

**`SBL_FontEffectInfo`** (`src/presentation/ui/events/BellatraFontEffect.h:151-160`) — descriptor for a composite effect (loaded from `Bellatra.dat`):
- `eBL_Type` (`EBL_FontEffectType`)
- `Max_MinEffect_Info` (`int`)
- `MinEffect_InfoBuff[]` (`int[DMAX_BL_EFFECT_INFO_SUBNUM]`): indices into min-effect descriptor table
- `eMinEffect_PriorityBuff[]` (`EBL_FontEffectPriority[]`): priority for each sub-effect
- `Pos[]` (`POINT[]`), `Size[]` (`SIZE[]`): screen positions/sizes per sub-effect

**`SBL_SetFontEffect`** (`src/presentation/ui/events/BellatraFontEffect.h:165-171`) — live composite instance returned to callers; holds pointers into the three priority pools:
- `eBL_Type`, `Max_MinEffect_Info`
- `eMinEffect_PriorityBuff[]` (`EBL_FontEffectPriority[DMAX_BL_EFFECT_INFO_SUBNUM]`)
- `lpMinFontEffectPtrBuff[]` (`SBL_MinFontEffect*[DMAX_BL_EFFECT_INFO_SUBNUM]`): pointers to live slots

**`SBL_EventScore`** (`src/presentation/ui/events/BellatraFontEffect.h:88-96`) — score data for team score display:
- `TeamNum`, `TeamMarkBuff[4]`, `szTeamPointBuff[4][32]`
- `EntryTeamNum`, `EntryTeamMarkBuff[2]`

### Priority pools (`src/presentation/ui/events/BellatraFontEffect.cpp:103-108`)

```cpp
static SBL_MinFontEffect s_BL_MinFontEffectBuff_1[20]; // E_BL_PRIORITY_1
static SBL_MinFontEffect s_BL_MinFontEffectBuff_2[20]; // E_BL_PRIORITY_2
static SBL_MinFontEffect s_BL_MinFontEffectBuff_3[20]; // E_BL_PRIORITY_3
```

### Lifecycle

1. `CreateBellatraFontEffect()` (`src/presentation/ui/events/BellatraFontEffect.cpp:220`) — called from `Winmain.cpp:4922` when entering the Bellatra zone. Reads `image\Bellatra\Bellatra.dat` (raw binary dump of `s_BL_MinFontEffectInfoBuff` + `s_BL_FontEffectInfoBuff`), loads 9 BMP surfaces + 21 TGA materials, creates `s_EventScore_Font` via `CreateFont` (16, `FW_NORMAL`, `DEFAULT_CHARSET`, `"Comic Sans MS"`). After reading the file it validates every composite: `Max_MinEffect_Info` must not exceed 20, each sub-effect priority must be 0-2, each `MinEffect_InfoBuff` index must be below 50, and the referenced descriptor's `MaxFrameNum` must be 0-40. A composite that fails any check never starts.

2. `SetBellatraFontEffect(eBL_Type, ...)` (`src/presentation/ui/events/BellatraFontEffect.cpp:343`) — called by game code to trigger an animation. Finds free slots in priority pools, initializes interpolation steps from frame 0, copies handle into caller's `SBL_SetFontEffect`. Returns 0 if no slots available. A type outside 1-39 (the `smCODE_SOD_EFFECT` packet passes `LParam` directly) or a composite rejected at load is treated like `E_BL_ZERO`: the caller's handle is cleared and 0 is returned.

3. `MainBellatraFontEffect()` (`src/presentation/ui/events/BellatraFontEffect.cpp:443`) — called once per game tick. Advances `FrameTime` for each live instance; transitions keyframes (computing new interpolation deltas on frame advance). Handles `DELAY_LOOP` by resetting to frame 0 with new deltas; handles `DELAY_STOP` by freezing. Kills instances that exhaust `MaxFrameNum`. Sweeps `s_IsSetFontEffectBuff` and calls `CheckBellatraFontEffect` to clean up dead composites.

4. `DrawBellatraFontEffect()` (`src/presentation/ui/events/BellatraFontEffect.cpp`) — renders live instances. For the preserved data discriminator `E_BL_SURFACE=0`: clips bounds and calls `DrawFzmImage` to submit the CPU image with color-keying. For `E_BL_MAT_GROUP`: builds a 4-corner rotation matrix from `fAng_*`, scales `size + fScale`, calls `DrawBellatraBackToTexture2D`. For `E_BL_FONT_MAT_GROUP`: calls `psSetDefaultRenderState()` then `DrawFontImage()` for the seal name string. These enum numbers remain compatible with Bellatra.dat; they do not select obsolete graphics APIs. A keyframe whose `FrameMatBuff` image index is outside the 9 surfaces or 21 materials draws nothing for that frame.

5. `CheckBellatraFontEffect(lpCheckFontEffect, isKill)` (`src/presentation/ui/events/BellatraFontEffect.cpp:786`) — returns 0 (dead/invalid), 1 (all sub-effects stopped/held at `DELAY_STOP`), or 2 (still animating). Pass `isKill=1` to forcibly terminate.

6. `DestroyBellatraFontEffect()` (`src/presentation/ui/events/BellatraFontEffect.cpp:309`) — releases surfaces, closes material group, deletes `s_EventScore_Font` (`src/presentation/ui/events/BellatraFontEffect.cpp:329`).

### `DrawBellatraBackToTexture2D` (`src/presentation/ui/events/BellatraFontEffect.cpp:739`)

Signature: `void DrawBellatraBackToTexture2D(smTEXTUREHANDLE *hTexHandle, int X, int Y, smFMATRIX *lpMatrix, int HalfSize_x, int HalfSize_y, int Blend)`

Renders a texture-mapped quad centered at `(X, Y)` with half-extents `(HalfSize_x, HalfSize_y)`, optionally rotated via a 2x2 sub-matrix `lpMatrix`. Multiplies all positions by `g_fWinSizeRatio_X/Y` for resolution scaling. Delegates to `psDrawTexImage2`.

### Event score display (`DrawEventScore`, `src/presentation/ui/events/BellatraFontEffect.cpp:125`)

Draws team scores using `s_EventScore_Font` and the CPU text context acquired
from `GetUiTextDC`; `ReleaseUiTextDC` submits the result. Calls
`DrawSpecialFontImage` for team marks and `dsTextLineOut` plus `DrawText` for
names/scores. At most four teams are listed; a team mark outside 0-3 shows an
empty name, and the entry-team line is formatted with a bounded `snprintf`. Positions are authored for 800x600 and scaled by
`g_fWinSizeRatio_X/Y` at render time. The context is not a backbuffer mapping.

---

## Input / IME subsystem

### Architecture overview

```
Physical keyboard
    |
    v
Windows EDIT control (hTextWnd)  <-- created at Winmain.cpp:637
    |                                  WS_CHILD|WS_BORDER|ES_LEFT|ES_MULTILINE|ES_WANTRETURN
    |                                  positioned off-screen (10,400,500,40)
    |-- subclassed by EditWndProc01()  (Winmain.cpp:913)
    |      WM_KEYDOWN: no processing (the IMETest calls are commented out)
    |
    v
sinInterFace.cpp:cINTERFACE::Draw() draws the chat box
    - GetWindowText(hTextWnd, strBuff2, 240)   [sinInterFace.cpp:836]
    - Renders at y=584-SubChatHeight with sinFont / hFont
```

The EDIT control is never actually visible on-screen. It acts as a text composition buffer. The game renders its content manually by calling `GetWindowText`. The EDIT control does all DBCS composition, cursor management, and IME integration transparently via Windows.

### `hTextWnd` / `hFocusWnd`

`hTextWnd` is the permanent chat-input EDIT control (`Winmain.cpp:107`, created at line 637). `hFocusWnd` is a pointer to whichever window currently holds focus (login fields may redirect focus to a different control). Chat input is active when `sinChatInputMode != 0` (declared `sinInterFace.cpp:23`) and `hFocusWnd && !usehFocus` check passes (see `sinInterFace.cpp:832`).

Text length is limited to 78 characters: `SendMessage(hTextWnd, EM_SETLIMITTEXT, 78, 0)` at `Winmain.cpp:3174`.

### `SetIME_Mode(BOOL mode)` (`src/app/WinMain.cpp:842`)

Controls whether the IME is in native (multibyte) or alphanumeric mode:

```cpp
if (mode) {    // Enable native input
    DisplayIME = TRUE;
    ImmSetOpenStatus(hImc, TRUE);
    ImmSetConversionStatus(hImc,     IME_CMODE_NATIVE, IME_CMODE_NATIVE);
    ImmSetConversionStatus(hImcEdit, IME_CMODE_NATIVE, IME_CMODE_NATIVE);
} else {       // Force ASCII mode (e.g., during password entry)
    ImmSetConversionStatus(hImc,     IME_CMODE_ALPHANUMERIC, IME_CMODE_ALPHANUMERIC);
    ImmSetConversionStatus(hImcEdit, IME_CMODE_ALPHANUMERIC, IME_CMODE_ALPHANUMERIC);
    ImmSetOpenStatus(hImc, FALSE);  // Note: only hImc is closed, not hImcEdit
    DisplayIME = FALSE;
}
```

This function is called from:
- `Winmain.cpp:646` — on startup (mode=0, initial state)
- `Winmain.cpp:1392, 2810, 2840, 3208` — on keyboard shortcut / ESC (mode=0)
- `Winmain.cpp:4808` — when chat focus is set (mode=1)
- `HoLogin.cpp` — when entering/leaving text fields (mode=1 or 0)

Both `hImc` (main window IME context, `Winmain.cpp:295`) and `hImcEdit` (EDIT control IME context, `Winmain.cpp:296`) are updated together by `ImmSetConversionStatus`, but only `hImc` is opened/closed.

### `ImeClass` (`src/platform/input/Ime.h`, `src/platform/input/Ime.cpp`)

A diagnostic/helper class wrapping `imm.h`. Only instantiated once as `IMETest` (declared in `Winmain.cpp`). Start-up calls `IMETest.SetHWND(hTextWnd)`; every other use in `WinMain.cpp` (`GetInfoPerTime()`, copying `m_szCandList[]` into `szIME_Buff[]`) is commented out, and `GameHud.cpp` only declares it `extern`. The class exposes:

| Member | Type | Content |
|---|---|---|
| `m_hWnd` | `HWND` | Window whose IME context to query |
| `m_hIMC` | `HIMC` | IME context handle (acquired/released per call) |
| `m_szCOMPOSTR` | `CStrClass` | Current composition string (`GCS_COMPSTR`) |
| `m_szCandList[10]` | `CStrClass[10]` | Candidate list entries (formatted `[N] word`) |
| `m_szTitle` | `CStrClass` | IME description string (from `ImmGetDescription`) |
| `m_szConvMode` | `CStrClass` | `"A"` (alphanumeric) or `"한"` (native) |
| `m_szHalfMode` | `CStrClass` | `"전"` (full-shape) or `"반"` (half-shape) |
| `m_szResultReadStr` | `CStrClass` | `GCS_RESULTREADSTR` string |
| `m_szCompReadStr` | `CStrClass` | `GCS_COMPREADSTR` string |
| `nCandListCount` | `int` | Number of candidates in current page |
| `bCandList` | `BOOL` | TRUE if candidate list is showing |
| `nCurrCompLen` / `nPrevCompLen` | `int` | Composition string lengths |

`GetInfoPerTime()` (`src/platform/input/Ime.cpp:40`) acquires `m_hIMC` via `ImmGetContext`, then calls `GetCompositionString()`, `GetCandidateList()`, `GetImeInfo()`, `GetCompositionStringInfo()` in sequence, then releases. All rendering/display code for the candidate list is commented out — the class collects data but **does not draw its own UI**.

### `CheckCode_2Byte(char *Str)` (`src/app/WinMain.cpp`)

Reports whether the character at `Str[0]` is a 1-byte or 2-byte (DBCS) character. It returns 1 unconditionally; the high-bit lead-byte test after the `return` is unreachable. Text is treated as single-byte.

---

## Profanity filter (`CurseFilter`)

### Purpose

Blocks or masks blacklisted words in a string. **No code in the current tree loads a word list or calls the matchers**, so chat and character names are not filtered; the functions below describe the retained implementation. Word lists are XOR-obfuscated on disk. The filter is DBCS-aware: the scanning loop at `IsCurse()` advances 2 bytes for multibyte characters (`src/game/social/chat/CurseFilter.cpp:232`: `sub += *sub < 0 ? 2 : 1`).

### Loading (`src/game/social/chat/CurseFilter.cpp:57`)

`LoadCurses(filename)` / `LoadCursesID(filename)` read a word-list file and return its checksum. Nothing calls them, so both lists stay empty.

**Security mechanism:** The `.cht` files on disk are XOR'd with `0x01` byte-by-byte. `LoadCurses()` decodes them via `PassCode()` (`src/game/social/chat/CurseFilter.cpp:416`):

```cpp
void PassCode(char PassBefore[], char PassAfter[], int number) {
    for (int j = 0; j < number; j++) {
        chksum += PassBefore[j];          // accumulate raw (pre-XOR) byte
        PassAfter[j] = PassBefore[j]^0x1; // XOR decode
    }
}
```

The accumulated sum of pre-XOR bytes is the checksum `LoadCurses` returns; a caller is expected to compare it with a known value and refuse to start on mismatch. `LoadCursesDebug()` (`src/game/social/chat/CurseFilter.cpp:136`) loads without XOR (plain-text) for development. Separate `LoadCursesID` / `PassCodeID` variants maintain a separate checksum (`chksumID`) for the character-name blacklist.

```cpp
static char curse_string[32768];   // chat word blacklist  (src/game/social/chat/CurseFilter.cpp:10)
static char curse_stringID[32768]; // character-name blacklist  (src/game/social/chat/CurseFilter.cpp:12)
```

(`MAX_CURSE_STRING = 32768`, defined at `src/game/social/chat/CurseFilter.cpp:7`)

### Scanning

**`bool IsCurse(const char *str)`** (`src/game/social/chat/CurseFilter.cpp:202`)
- Strips spaces from the input via `filterChar(str, string, " ")` — so users can't bypass with spaces between chars
- Walks the word-list buffer line-by-line (newline-delimited), `getField` extracts tab-delimited first field (the banned word)
- Does a substring scan: advances one logical DBCS character at a time through the **original** `str` (not `string`), comparing against each word. Returns `true` immediately on any match.
- DBCS-safe advance: `sub += *sub < 0 ? 2 : 1`

**`bool IsCurseID(const char *str)`** — identical logic against `curse_stringID`.

**`char *ConvertString(char *str, int max_len)`** (`src/game/social/chat/CurseFilter.cpp:275`)
- First calls `IsCurse(str)` — if no match, returns immediately (optimization: most messages are clean)
- Strips spaces via `filterChar`, then does whole-file scan looking for `curse` (tab-field 1) and `replace` (tab-field 2)
- Uses `strstr` to find each banned word in the filtered string, replaces with the second tab field
- Modified in-place via `strcpy(str, result)` at the end; guards against length overflow

**`char *ConvertStringTHAI(char *str, int max_len)`** (`src/game/social/chat/CurseFilter.cpp:336`)
- Does NOT short-circuit on `IsCurse` result — calls it but ignores return value
- Filters with `filterChar(str, string, "")` (empty filter set — no characters stripped)
- When a match is found, builds a `replace` string of `strlen(string)` asterisks — blanks the **entire message** (not just the word), length equal to the filtered message length

**`ConvertStringTaiwanChat`** (`src/game/social/chat/CurseFilter.cpp:405`) simply calls `ConvertStringTHAI`.

**`BadTaiwanID(const char *str)`** (`src/game/social/chat/CurseFilter.cpp:410`) calls `IsCurseID`.

### `filterChar` internal helper (`src/game/social/chat/CurseFilter.cpp:19`)

Copies `src` to `dst` removing characters listed in `chars`, but passes multi-byte sequences intact by checking for Shift-JIS byte ranges in the previous byte (MSB) and current byte (LSB):
- Hiragana: `msb==0x82` and `lsb` in `(0x9e, 0xf2)` (exclusive)
- Katakana: `msb==0x83` and `lsb` in `(0x3f, 0x97)` (exclusive)
- Kanji group 1: `msb` in `[0x88, 0x9f]` (not 0x7f) and `lsb` in `(0x3f, 0xfd)` (exclusive)
- Kanji group 2: `msb` in `[0xe0, 0xfc]` (not 0x7f) and `lsb` in `(0x3f, 0xfd)` (exclusive)

The check fires when the character being evaluated (at `srcp`) is **in** the filtered set (e.g., a space) AND it appears to be the trail byte of a Shift-JIS sequence. In that case it is passed through even though it is in the filter set.

**Key subtlety:** `filterChar` advances by 1 byte at a time and only protects Shift-JIS trail bytes. It is called with `chars=" "` (just space); CP949 trail bytes are never `0x20`, so the space-only filter does not split Korean text either. See Gotcha #5.

### Usage sites

| Location | Function called | Purpose |
|---|---|---|
| `src/app/WinMain.cpp:710-734` | `LoadCurses`, `LoadCursesID` | Startup initialization |
| `src/network/dispatch/netplay.cpp:3991, 4715, 4734, 5210, 5228, 5247, 11916` | `ConvertString`, `ConvertStringTHAI` | Incoming chat filtering |
| `src/presentation/ui/login/HoLogin.cpp:2338, 2379` | `IsCurseID` | Character-name validation at creation |
| `src/presentation/ui/login/HoLogin.cpp:2635, 2643` | `IsCurse` | Character-name chat validation |
| `src/game/items/sinShop.cpp` (2 references) | `ConvertString` | Private-shop name filtering |
| `src/game/social/clan/cE_Cmake.cpp` (3 references) | Various | Clan name validation |

---

## `CStrClass` string class (`src/shared/STRCLASS.H`, `src/shared/STRCLASS.CPP`)

A custom string class from 1997 (credit: Lee Jon suk at Hicom Corporation). Structurally identical to MFC's `CString` but without shared-buffer reference counting. Used primarily by `ImeClass` members and some UI code.

### Memory layout (`src/shared/STRCLASS.H:117-119`)

```cpp
LPTSTR m_pchData;    // heap-allocated char buffer (zero-terminated)
int    m_nDataLength; // character count (excludes NUL)
int    m_nAllocLength;// buffer capacity (excludes NUL)
```

Empty strings share the sentinel `jazzidChNil` (a static `TCHAR '\0'`), avoiding heap allocation for empty instances.

### Key behaviors

- **No reference counting.** Copy constructor and assignment always allocate a new buffer and `memcpy`.
- **Grows on concatenation.** If `ConcatInPlace` overflows allocated length (`m_nDataLength + nSrcLen > m_nAllocLength`, `src/shared/STRCLASS.CPP:296`), a new buffer is allocated for both strings and the old one freed.
- **`GetBuffer/ReleaseBuffer`** idiom for external fills (like `ImmGetCompositionString`).
- **Unicode support conditional on `_UNICODE`.** Without `_UNICODE`, `operator=(LPCWSTR)` converts via `_wcstombsz` (calls `WideCharToMultiByte(CP_ACP, ...)`). With `_UNICODE`, `operator=(LPCSTR)` converts via `_mbstowcsz` (`MultiByteToWideChar(CP_ACP, ...)`).
- **`Format` method** (`src/shared/STRCLASS.CPP:571`) pre-estimates buffer size by walking the format string and summing item lengths, then calls `va_end` and `va_start` to restart the arg list.

### Critical bug: `CStrClass::Format` does not format

**`CStrClass::Format` at `src/shared/STRCLASS.CPP:571-748` is broken.** After computing `nMaxLen`, it calls:

```cpp
// src/shared/STRCLASS.CPP:744-746
va_start(argList, lpszFormat);  // restart the arg list
GetBuffer(nMaxLen);             // allocates buffer
ReleaseBuffer();                // sets m_nDataLength = strlen(m_pchData)
```

It **never calls `vsprintf`** to write the formatted string into the buffer. `GetBuffer` returns the raw uninitialized buffer pointer, and `ReleaseBuffer` calls `strlen` on it, which may return 0 or garbage. The result is that `CStrClass::Format` only allocates memory but writes nothing.

**Impact:** `Format` is used in `Ime.cpp` (e.g., `sz.Format("GCS_COMPATTR[%s]", szCompStr)` at line 94) for debug strings that are then passed to commented-out `AddString` calls. Since those `AddString` calls are all commented out, the broken formatting has no live gameplay impact. Any future code that un-comments those calls or relies on `Format` will get empty/garbage strings.

---

## Text message table (`TextMessage`)

`src/presentation/ui/text/TextMessage.h` declares `extern char *mg...` pointer globals for all client UI messages. `src/presentation/ui/text/TextMessage.cpp` contains only two includes:

```cpp
#include "Language/English/e_TextMessage.h"
#include "Language/English/e_QuestMsg.h"
```

The included headers define the globals as initialized `char*` pointing to string literals:

```cpp
// from Language/English/e_TextMessage.h:
char *mgRequestTrade = "Sent a trade request to %s";
char *mgDiconnect    = "Connection lost with Server";
```

Notable globals:
- `szAppName` — window title string
- `mgRequestTrade`, `mgRequestTrade2` — trade request messages
- `mgDiconnect` through `mgDiconnect4` — disconnect messages (4 variants)
- `mgCloseGame`, `mgCloseWindow`, `mgCloseBattle` — exit-confirmation messages
- `mgRefuseWhisper`, `mgWeightOver`, `mgYahoo`, `mgContinueChat` — misc chat/status
- `mgRecvItem`, `mgItemTimeOut`, `mgSOD_Clear` — item-received/expiry notifications
- `mgGetQuestItem`, `mgBlessCrystal_01/02/03` — quest and crystal messages
- `g_lpBellatraTeamNameText[]`, `g_lpBellatraResult_Text1/2/3/4` — Bellatra event text

The `mgQuestName[][4]` and `mgHaQuestName[][4]` arrays (quest name, completed name, start-message file, end-message file) are defined in `e_QuestMsg.h`; an older copy of `mgQuestName` in `e_TextMessage.h` (lines 18–70) is inside a `/* ... */` comment.

---

## Data flow: chat input to network

```
User types text
    -> hTextWnd (WS_CHILD EDIT, off-screen)
       - Windows handles WM_CHAR, DBCS composition, IME
       - EditWndProc01 subclass sees WM_KEYDOWN (no processing)
    -> cINTERFACE::Draw() (sinInterFace.cpp:498) reads
       GetWindowText(hTextWnd, strBuff2, 240)  [line 836]
    -> Displays visually via dsTextLineOut with sinFont/hFont
       Shadow pass (offset by +1,+1), then white text on top
    -> On ENTER key confirm (sinChatInputMode triggers):
         Sends via netplay: TransChatMessage packet (no profanity filter)
    -> netplay.cpp on receive:
         Appends to chat history buffer
         Rendered each frame via dsTextLineOut
```

---

## Initialization sequence

```
WinMain / WndProc
  -> CreateWindow("EDIT", ...) = hTextWnd        (Winmain.cpp:637)
  -> OldEditProc01 = SetWindowLong(hTextWnd, ..., EditWndProc01)  (Winmain.cpp:640)
  -> IMETest.SetHWND(hTextWnd)                    (Winmain.cpp:641)
  -> hImc = ImmGetContext(hwnd)                   (Winmain.cpp:643)
  -> hImcEdit = ImmGetContext(hTextWnd)           (Winmain.cpp:644)
  -> SetIME_Mode(0)                               (Winmain.cpp:646)
  -> SetCreateFont()  [creates hFont]             (Winmain.cpp:649, function at 4583)
  ...enter game loop...
  -> sinInit()                                    (Winmain.cpp:3116)
     -> InitSub()                                 (sinMain.cpp:27)
        -> sinCreatFont()                         (sinSubMain.cpp:114)
           [creates sinFont, sinMessageFont, sinBoldFont]
  -> CreateFontImage()                            (Winmain.cpp:3127)
     [loads FontImage.tga + FontImagePos.dat]
  -> SendMessage(hTextWnd, EM_SETLIMITTEXT, 78, 0)  (Winmain.cpp:3174)
  -> CreateBellatraFontEffect()                   (Winmain.cpp:4922, on zone entry)
```

---

## Client vs. server

The rendering entry points above are client presentation paths, but their
files are in shared `cmake/GameSources.cmake` membership and also compile for
PristonServer. `_W_SERVER` and actual callers distinguish execution from
membership. The server's broadcast strings come from
`Language/English/e_ServerMsg.h` (included by `OnSever.cpp` under `_W_SERVER`)
and its party strings `srPartyMsg1`..`5` from `e_PartyMsg.h` (included by
`PartySever.cpp`). Neither client nor server runs the profanity filter on chat.
A claim about server-side filtering requires reviewing server/dispatch
callers, not inferring it from these presentation directory names.

---

## Non-obvious conventions and gotchas

1. **`DrawFontImage` requires byte indices 0-125.** The plain-char index is unchecked; out-of-range and negative values are unsafe, not silently skipped. Never pass multibyte strings to this function.

2. **Several `HFONT` handles for the same conceptual role.** `hFont` (global at `Winmain.cpp:288`, for chat/login), `sinFont`/`sinMessageFont`/`sinBoldFont` (game UI) and the never-assigned `HoLogin::Font` are separate handles with different sizes. They are not interchangeable. Code that uses the wrong handle will render at the wrong size.

3. **`CStrClass::Format` is broken.** It computes the required buffer size correctly but never writes the formatted string into the buffer (`src/shared/STRCLASS.CPP:744-746`). Only affects `ImeClass` debug strings which are currently no-ops (all `AddString` calls commented out). Any future use of `CStrClass::Format` to produce output will silently yield empty or garbage strings.

4. **Curse-word checksum was a tamper check.** The return value of `LoadCurses` is the accumulated checksum of raw (pre-XOR-decode) bytes, meant to be compared with a hard-coded constant by the caller. No caller remains, so no word list is loaded and nothing is checked. `LoadCursesDebug` loads plain-text (non-XOR) files.

5. **`filterChar` assumes Shift-JIS for DBCS trail-byte protection.** The embedded range checks (hiragana, katakana, kanji) in `filterChar` are Shift-JIS byte range constants. `filterChar` is only called with `chars=" "` (space character, `0x20`) in `IsCurse` / `ConvertString`, and CP949 trail bytes are never `0x20`, so nothing is mis-stripped. A future call with a different `chars` string (e.g., including bytes in the 0x3f-0x9f range) could mis-filter multibyte text.

6. **`sinInterFace.cpp` has a `#include "Language/language.h"` inside a function body** (`cINTERFACE::Draw()`). `language.h` is `#pragma once` and contains only `#define`s, so the include is a no-op there; nothing after it depends on it.

7. **Screen resolution scaling.** `BellatraFontEffect` uses `g_fWinSizeRatio_X = WinSizeX / 800.f` and `g_fWinSizeRatio_Y = WinSizeY / 600.f`. All hardcoded pixel positions in the Bellatra system assume an 800x600 baseline. GDI text drawn via `dsTextLineOut` is NOT scaled — it draws at fixed pixel coordinates regardless of resolution, which causes UI overlap at resolutions above 800x600.

8. **Chat display maximum.** The EDIT control is limited to 78 characters (`EM_SETLIMITTEXT` at `Winmain.cpp:3174`). The visual render in `sinInterFace.cpp:844-848` further limits display to 44 characters (showing the rightmost 44 if longer), so long messages are truncated visually regardless of the EDIT control limit.

9. **`ImeClass` is effectively dead.** The EDIT control handles any IME composition natively; `IMETest` only receives `SetHWND`, and its candidate list is read but never filled.

10. **`DELAY_LOOP = -1`, `DELAY_STOP = -2`** are sentinel values stored in the `DelayTime` array alongside normal positive tick counts. Code that reads `DelayTime[N]` must check for these sentinels before treating the value as a positive duration. Arithmetic on `DelayTime` without a sentinel check would produce very large positive deltas (negative int interpreted as large step).

11. **`sinCreatFont` is misspelled** (missing 'e'). This is the actual function name throughout the codebase. `src/app/sinSubMain.h:126` declares `int sinCreatFont();`.

12. **No profanity filtering.** `CurseFilter.cpp` is compiled but never loaded or called (see [Profanity filter](#profanity-filter-cursefilter)).

---

## Cross-references

- `docs/systems/localization.md` — English string tables and their including translation units, `language.h` switches, text encoding, character/clan name validation
- `docs/systems/anticheat-and-security.md` — XOR obfuscation of `.cht` files, checksum verification
- `src/render/bridge/GameRenderDevice.h` and `RenderTypes.h` — native image/text submission, ScreenVertex and PrimitiveTopology used by bitmap-font and Bellatra producers; smMaterial remains owned by smLib3d
- `src/presentation/ui/sinInterFace.cpp` — primary chat input rendering, calling `sinFont`/`hFont`/`dsTextLineOut`
- `src/network/dispatch/netplay.cpp` — receives chat messages
- `src/presentation/ui/login/HoLogin.cpp` — login/character-select font creation and IME mode toggling
