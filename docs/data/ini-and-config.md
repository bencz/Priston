# INI & Config Files

## Purpose

Priston Tale Classic uses a set of custom INI and config files to control runtime behavior for both the client (game.exe) and dedicated server (ServerRelease.exe / DebugServer.exe). These are **not** Windows-API-style `[Section]\nKey=Value` files in the main game config — they use a bespoke line-oriented parser in `src/app/config/fileread.cpp` where each key starts with `*` (asterisk). `smConfigDecode()` reads either `hotuk.ini` (client build) or `hotuk_server.ini` (server build), selected at compile time by `#ifdef _W_SERVER` in `src/app/WinMain.cpp:388-390`. Animation-effect INIs under `bin/Client/Effect/AnimationData/` and `bin/Client/Effect/ObjAnimationData/` are the only group that actually use `GetPrivateProfileString` / `GetPrivateProfileInt`.

All config files are **EUC-KR (Korean) encoded**. Keys appear both in Korean and English aliases; the parser accepts either via `lstrcmp` (case-sensitive, Korean) and `lstrcmpi` (case-insensitive, English alias). Lines beginning with `//` or `#` are comments. Bare values following a key word are read by `GetWord()` which splits on space and TAB.

---

## Key Files

| Path | Side | Role |
|------|------|------|
| `bin/Client/hotuk.ini` | Client | Main client config: display mode, server IPs, texture quality, debug toggle |
| `bin/Server/hotuk_server.ini` | Server | Server config: ODBC credentials, max users, event flags, admin IPs, PK rules |
| `bin/Client/SinBaRam.ini` | Client | Hit-rate (accuracy) lookup table (`*명중률테이블`); pairs of `(attack_rating, hit_percent)`. Design-reference document only — no C++ source opens this file. The live accuracy table is `Accuracy_Table[][2]` hardcoded in `src/game/skills/sinTable.h`, included by `src/app/sinSubMain.cpp:62`. Values in the `.ini` differ from the compiled table. |
| `bin/Client/shortcut.ini` | Client | Quick-chat shortcut messages (10 lines, plain text, EUC-KR) |
| `bin/Client/AssaLoadingFile.txt` | Client | Asset preload manifest: one file path per line, loaded at startup by the Assa effect system |
| `bin/Server/PriTaTor.Config.txt` | Tool | PriTaTor (GM / admin tool) item-selector categories, monster ranges, server path, editor settings |
| `bin/Client/Effect/AnimationData/*.ini` | Client | Per-effect sprite-animation sequences; Windows `[ANIMATION]` section format; parsed by `HoAnimSequenceData::Load()` |
| `bin/Client/Effect/ObjAnimationData/**/*.ini` | Client | Per-effect 3D object animation references; Windows `[3DANIMATION]` section format; parsed inline by `HoEffect.cpp` |
| `bin/Client/savedata/<ServerName>/<account>.ini` | Client | Per-account friend/deny lists; `[FRIEND]` and `[DENY]` sections; Windows INI format |
| `image/clanImage/Help/AutoHelp/LevelSubj.ini` | Client | Level-up help text; `[Level_N]` / `Subj=` key format; parsed by `GuideHelp.cpp` (international builds only) |
| `bin/WebServer/properties.ini` | Tool | XAMPP stack configuration (Apache, MySQL, PHP paths / ports); unrelated to game logic |

---

## Parser Architecture

### `smConfigDecode()` — `src/app/config/fileread.cpp:2775`

```c
smCONFIG *smConfigDecode( char *iniFile )
```

**Called from** `src/app/WinMain.cpp:388-390`:

```c
#ifdef _W_SERVER
    smConfigDecode( "hotuk_server.ini" );
#else
    smConfigDecode("hotuk.ini");
#endif
```

Only **one** of the two filenames is ever called — the choice is made at compile time by `_W_SERVER`. The server build calls `hotuk_server.ini`; the client build calls `hotuk.ini`.

**Flow:**
1. Zeros `smConfig`, `Odbc_Config`, `TransServerList`, `rsServerConfig` (`src/app/config/fileread.cpp:2793-2796`).
2. Sets client defaults: `WinMode=0`, `ScreenSize=800×600`, `ScreenColorBit=16`, `TextureQuality=0`, `NetworkQuality=2`, `BGM_Mode=1`, `WeatherSwitch=0`.
3. Sets initial `MapBright=DEFAULT_BRIGHT` (160) and `MapContrast=DEFAULT_CONTRAST` (300) from `smType.h` (removed; now `src/core/GameUnits.h`).
4. Initializes `rsServerConfig.Enable_PKField=-1`, `Enable_PKField_All=0`.
5. Opens the file with `fopen(iniFile, "rb")`.
6. If the file cannot be opened, falls back to `smConfigReg()` which reads from registry key `HKEY_LOCAL_MACHINE\SOFTWARE\Triglow Pictures\PristonTale` (`src/app/config/fileread.cpp:2833`).
7. Reads lines with `fgets(line, 255, fp)`.
8. Tokenises first word into `decode[]` using `GetWord()` (splits on space / TAB / CR / LF).
9. Compares against `szConfigIniCommand[]` array (index = switch-case dispatch number).
10. Inside `#ifdef _W_SERVER`, before the switch: tries `SetOdbcConfig()`, `SetServerSelectList()`, `SetServerConfig()` in sequence; if any returns non-zero, `break` skips the switch case (`src/app/config/fileread.cpp:2857-2859`).
11. Runs the `switch(CmdNum)` for cases 0–23.
12. After the loop, **hardcodes** `MapBright=130` and `MapContrast=300` (`src/app/config/fileread.cpp:3241,3244`), and computes `MapLightVector` from fixed angles (MapLightAngY=128×16, MapLightAngX=(128-10)×16 → rotated from `z=1.5×fONE`).
13. Client build (not `_W_SERVER`) calls `smConfigReg()` after parsing to overlay registry overrides (`src/app/config/fileread.cpp:3247`).

**Note on initial defaults vs. hardcoded finals:** `DEFAULT_BRIGHT=160` is set at step 3 but then overwritten by the hardcoded `130` at step 12. The net result for `MapBright` is always `130`; the `DEFAULT_BRIGHT` constant only applies during the brief window while the file is being parsed (the INI key handlers for brightness/contrast/lighting are entirely commented out).

### Sub-parsers called within `smConfigDecode` (server only)

| Function | Location | Handles |
|----------|----------|---------|
| `SetOdbcConfig()` | `src/app/config/fileread.cpp:2453` | `*ODBC_*` keys → `Odbc_Config` |
| `SetServerSelectList()` | `src/app/config/fileread.cpp:2517` | `*GAME_SERVER`, `*CLAN_SERVER` → `TransServerList` |
| `SetServerConfig()` | `src/app/config/fileread.cpp:1248` | All remaining server keys → `rsServerConfig` |

### `ReadShotcutMessage()` — `src/app/config/fileread.cpp:3256`

```c
int ReadShotcutMessage( char *szFileName )
```

Called from `src/app/WinMain.cpp:393`:
```c
ReadShotcutMessage( "ShortCut.ini" );
```

Reads `shortcut.ini` — plain text, up to 10 lines. Each line is stored into `szShotCutMessage[0..9]` (global `char[10][100]` in `src/app/config/fileread.cpp:48`). The first line occupies index 1; if there are exactly 10 lines the 10th wraps to index 0. `\\r` inside a line is converted to `\r` (0x0D) to allow embedded carriage returns in chat macros.

---

## `smCONFIG` Struct — `smType.h` (removed; now `src/core/GameUnits.h`)

Populated by `smConfigDecode()`, lives in the global `smConfig` (`src/app/config/fileread.cpp:1088`).

| Field | Type | Default | Meaning |
|-------|------|---------|---------|
| `WinMode` | `int` | 0 | -1 = server headless, 0 = fullscreen, 1 = windowed (only active when `_WINMODE_DEBUG` defined) |
| `ScreenSize` | `POINT` | 800×600 | Render resolution; accepts the legacy preset indices and direct `WIDTHxHEIGHT` values |
| `ScreenColorBit` | `DWORD` | 16 | Color depth; 16 or 32 |
| `TextureQuality` | `int` | 0 | 0=low, 1=medium, 2=high, 3=ultra; passed to `smSetTextureLevel()` |
| `BGM_Mode` | `int` | 1 | 0 = sound off, 1 = sound on |
| `NetworkQuality` | `int` | 2 | Network packet quality level |
| `WeatherSwitch` | `int` | 0 | 0 = no weather effects, 1 = rain/weather enabled |
| `szFile_BackGround[2][64]` | `char[]` | — | Background image paths (key `*배경화면`; case 3 fills both slots). Confirmed dead: no code outside `fileread.cpp` reads this field — a full-source search finds the field declared at `smType.h` (removed; now `src/core/GameUnits.h`) and written at `src/app/config/fileread.cpp:2904–2906` but never consumed by any render path. |
| `szFile_Menu[64]` | `char[]` | — | Menu screen image path (key `*메뉴화면`) |
| `szFile_Player[64]` | `char[]` | — | Player model file (debug only, key `*PLAYERSKIN`/`*캐릭터스킨`) |
| `szFile_Enemy[64]` | `char[]` | — | Enemy model file (debug only, key `*나쁜놈`) |
| `szFile_Stage[64]` | `char[]` | — | Stage/map file (debug only, key `*지형모델`) |
| `szFile_StageObject[100][64]` | `char[]` | — | Stage object file list (keys `*지형물체`, `*지형애니`) |
| `StageObjCnt` | `int` | 0 | Count of loaded stage objects |
| `IsStageAniObject[100]` | `int` | 0 | 1 if corresponding stage object is animated (set by `*지형애니`), 0 if static (set by `*지형물체`) |
| `MapBright` | `int` | 160 initial → **130 final** | Map brightness (hardcoded to 130 after parse at `src/app/config/fileread.cpp:3241`; initial value `DEFAULT_BRIGHT=160` from `smType.h` (removed; now `src/core/GameUnits.h`); INI key commented out) |
| `MapContrast` | `int` | 300 | Map contrast (hardcoded to 300 after parse at `src/app/config/fileread.cpp:3244`; INI key commented out) |
| `MapLightVector` | `POINT3D` | computed | Directional light vector (hardcoded from fixed angles post-parse) |
| `szServerIP[32]` | `char[]` | — | Game server IP (key `*서버주소`; registry `Server2`) |
| `dwServerPort` | `DWORD` | `TCP_SERVPORT` | Game server port (key `*서버포트`); `TCP_SERVPORT` value is language-dependent (see below) |
| `szDataServerIP[32]` | `char[]` | — | Data server IP (key `*데이타서버주소`; registry `Server1`) |
| `dwDataServerPort` | `DWORD` | `TCP_SERVPORT` | Data server port (key `*데이타서버포트`) |
| `szUserServerIP[32]` | `char[]` | — | User/character server IP (key `*캐릭터서버주소`; registry `Server3`) |
| `dwUserServerPort` | `DWORD` | `TCP_SERVPORT` | User server port (key `*캐릭터서버포트`) |
| `szExtendServerIP[32]` | `char[]` | — | Extended server IP (set equal to `szServerIP` by registry path; not a distinct INI key) |
| `dwExtendServerPort` | `DWORD` | `TCP_SERVPORT` | Extended server port |
| `DebugMode` | `DWORD` | 0 | Non-zero enables debug commands (chat `/`, `~`, F8 key); set via secret token in hotuk.ini; protected by `_WINMODE_DEBUG` |
| `szCmdOpenMonster[CONFIG_KEY_MONSTER_MAX][32]` | `char[]` | — | Monster names callable via admin command (key `*MONSTER_KEY`/`*몬스터지정`) |
| `CmdMonsterCount` | `int` | 0 | Count of above |

### `TCP_SERVPORT` — Language-Dependent Port (`src/network/transport/smwsock.h:12-62`)

The default port for all client-server connections is defined per language in `src/network/transport/smwsock.h`:

| Language define | `TCP_SERVPORT` value |
|-----------------|---------------------|
| `_LANGUAGE_KOREAN` (non-test) | 10003 |
| `_LANGUAGE_KOREAN` + `_TEST_SERVER` | 10009 |
| `_LANGUAGE_CHINESE` | 10004 |
| `_LANGUAGE_TAIWAN` | 10005 |
| `_LANGUAGE_JAPANESE` | 10006 |
| `_LANGUAGE_THAI` | 10008 |
| `_LANGUAGE_ENGLISH` (non-Philippines) | 10009 |
| `_LANGUAGE_ENGLISH` + `_LANGUAGE_PHILIPIN` | 10010 |
| `_LANGUAGE_VEITNAM` | 10011 |
| `_LANGUAGE_BRAZIL` | 10012 |
| `_LANGUAGE_ARGENTINA` | 10014 |

The macro `TCP_GAMEPORT` is fixed at **8180** (a separate internal game port, not configurable via INI).

---

## `hotuk.ini` (Client) — Key Reference

File: `bin/Client/hotuk.ini`
Parser: `smConfigDecode("hotuk.ini")` → `szConfigIniCommand[]` switch-case dispatch
Source: `src/app/config/fileread.cpp:1092` (English/non-Korean build array), `src/app/config/fileread.cpp:1184` (Korean build array)

The command array index maps directly to `case N:` in the switch at `src/app/config/fileread.cpp:2863`.

**Two separate `szConfigIniCommand[]` arrays exist** (`#ifndef _LANGUAGE_KOREAN` vs. `#else`). Both have identical case indices; they differ only in whether the key names are English or Korean.

| Index | English Key (`#ifndef _LANGUAGE_KOREAN`) | Korean Key (`#ifdef _LANGUAGE_KOREAN`) | `smCONFIG` Field | Notes |
|-------|------------------------------------------|---------------------------------------|-------------------|-------|
| 0 | `*MODE` | `*화면모드` | `WinMode` | Values: `FULLSCREEN`(0), `WINDOW`(1), `SERVER`(-1 server-only) |
| 1 | `*SCREENSIZE` | `*화면해상도` | `ScreenSize.x`, `ScreenSize.y` | Two integers: width height |
| 2 | `*COLORMODE` | `*화면색상비트` | _(ignored)_ | Read but assignment is commented out (`src/app/config/fileread.cpp:2896`) |
| 3 | _(none)_ | `*배경화면` | `szFile_BackGround[0,1]` | Two filenames; dead code — field is written at `fileread.cpp:2904–2906` but never read by any render path (`smType.h` (removed; now `src/core/GameUnits.h`)). |
| 4 | _(none)_ | `*메뉴화면` | `szFile_Menu` | One filename |
| 5 | `*PLAYERSKIN` | `*캐릭터스킨` | `szFile_Player`, `Posi_Player` | Debug-only (`#ifdef _WINMODE_DEBUG`) |
| 6 | _(none)_ | `*나쁜놈` | `szFile_Enemy`, `Posi_Enemy` | Debug-only |
| 7 | _(none)_ | `*지형모델` | `szFile_Stage`, `Posi_Stage` | Stage mesh filename + position |
| 8 | _(none)_ | `*지형물체` | `szFile_StageObject[N]`, `IsStageAniObject[N]=0` | Static stage object |
| 9 | _(none)_ | `*배경밝기` | _(ignored)_ | Commented out in case handler; brightness is hardcoded |
| 10 | _(none)_ | `*배경선명도` | _(ignored)_ | Commented out |
| 11 | _(none)_ | `*조명각도` | _(ignored)_ | Commented out; light vector is now hardcoded post-parse |
| 12 | _(none)_ | `*서버주소` | `szServerIP` | Game server IP |
| 13 | _(none)_ | `*서버포트` | `dwServerPort` | Game server port (integer) |
| 14 | _(none)_ | `*화면품질` | `TextureQuality` | Values (Korean): `좋음`=0, `보통`=1, `나쁨`=2, `아주나쁨`=3 |
| 15 | _(none)_ | `*관찰자모드` | `DebugPlayer` | Sets global `DebugPlayer=TRUE`; debug-only |
| 16 | _(none)_ | `*데이타서버주소` | `szDataServerIP` | Data server IP |
| 17 | _(none)_ | `*데이타서버포트` | `dwDataServerPort` | Data server port |
| 18 | _(none)_ | `*캐릭터서버주소` | `szUserServerIP` | Character/user server IP |
| 19 | _(none)_ | `*캐릭터서버포트` | `dwUserServerPort` | Character server port |
| 20 | _(secret token A)_ | _(secret token A)_ | `DebugMode = TRUE` | Debug activation: see below |
| 21 | _(secret token B)_ | _(secret token B)_ | `DebugMode = 0x100` | Debug level 2: see below |
| 22 | `*MONSTER_KEY` | `*몬스터지정` | `szCmdOpenMonster[]` | Space-separated quoted monster names |
| 23 | `*지형애니` | `*지형애니` | `szFile_StageObject[N]`, `IsStageAniObject[N]=1` | Animated stage object (same key in both arrays) |

### Debug-mode activation (cases 20–21)

Protected by `#ifdef _WINMODE_DEBUG`. Cases 20 and 21 each hold a language-specific secret token string in the `szConfigIniCommand[]` array. The exact tokens are:

| Language condition | Case 20 token (index 20) | Case 21 token (index 21) |
|-------------------|--------------------------|--------------------------|
| Default (no specific language) | `망사똥꼬팬티속깜장개미` | `핑크색` |
| `_LANGUAGE_ENGLISH` (non-Philippines) | `알렉스*Bobby&이스마엘~-ㅜㅋ` | `파아란` |
| `_LANGUAGE_PHILIPIN` | `나쁜근배Halem$&%Byeㅋㅋ` | `이런x` |
| `_LANGUAGE_CHINESE` | `피터빤쓰속아름다운파랑고양이` | `누런색` |
| `_LANGUAGE_THAI` | `그물똥꼬바지속깜장잠자리` | `붉은색` |
| `_LANGUAGE_BRAZIL` | `아몬드쪼코~원츄>_<` | `초코색` |
| `_LANGUAGE_ARGENTINA` | `정하지$않았다..x더~ㅋ` | `아!직%` |
| `_LANGUAGE_JAPANESE` | `미래offline$#!대쓰요` | `XD1004%선물세트` |
| `_LANGUAGE_VEITNAM` | `왜낵가아엠이를하냐%짜증지대로` | `프테투도즐겨라` |

**Case 20 activation:** Line in hotuk.ini must start with the case-20 token, then repeat it twice, then a suffix starting with `^^`. Example for default: `망사똥꼬팬티속깜장개미 망사똥꼬팬티속깜장개미 망사똥꼬팬티속깜장개미 ^^` → sets `Config->DebugMode = TRUE` (`src/app/config/fileread.cpp:3105-3117`).

**Case 21 activation:** Line must start with case-21 token, then repeat case-20 token, then `/0`. Example for default: `핑크색 망사똥꼬팬티속깜장개미 /0` → sets `Config->DebugMode = 0x100` (`src/app/config/fileread.cpp:3120-3132`).

The shipped `bin/Client/hotuk.ini` contains these activation lines commented out with `#`:
```
#망사똥꼬팬티속깜장개미 망사똥꼬팬티속깜장개미 망사똥꼬팬티속깜장개미 ^^   (commented)
```
And an English build example uncommented:
```
파아란 알렉스*Bobby&이스마엘~-ㅜㅋ /0
```

**After debug activation**, in non-language-specific builds, if `DebugMode` is not set and `WinMode >= 0`, the parser **resets** `WinMode=0`, `ScreenSize=800×600`, `ScreenColorBit=16` to prevent windowed mode without debug access (`src/app/config/fileread.cpp:3190-3205`).

### Registry fallback — `smConfigReg()` (`src/app/config/fileread.cpp:2600`)

If `hotuk.ini` is missing, or (for client builds) after file parse, settings are read from / overridden by `HKEY_LOCAL_MACHINE\SOFTWARE\Triglow Pictures\PristonTale`:

| Registry Value Name | Maps to | Notes |
|---------------------|---------|-------|
| `FullMode` | `WinMode` (value `"off"` = windowed) | Processed by client builds for every language |
| `Graphic` | `TextureQuality` | Integer; texture/weather/effect quality, not character LOD or shadow resolution |
| `ColorBPP` | `ScreenColorBit` | Only 32 is special-cased; anything else leaves 16 |
| `Network` | `NetworkQuality` | Integer |
| `CameraInvert` | global `CameraInvRot` | `"true"` = 1, else 0 |
| `MotionBlur` | global `g_IsCreateFilterEffect` | `"true"` = 1, else 0 |
| `CameraSight` | global `CameraSight` | `"ON"` = 1, else 0 |
| `ScreenSize` | `ScreenSize` | Legacy presets: 0=800×600, 1=1024×768, 2=1280×1024; widescreen presets 3–9; or direct `WIDTHxHEIGHT` |
| `AntiAliasing` and the other graphics keys | `GraphicsSettings` | See [graphics settings](#graphics-settings-ptregrgx) |
| `Sound` | `BGM_Mode` | `"off"` = 0, else 1 |
| `RainMode` | `WeatherSwitch` | `"Off"` = 0, else 1 |
| `Server1` | `szDataServerIP` | |
| `Server2` | `szServerIP`, `szExtendServerIP` | Both set from same value |
| `Server3` | `szUserServerIP` | |

After registry reads, all four port fields (`dwDataServerPort`, `dwServerPort`, `dwUserServerPort`, `dwExtendServerPort`) are set to `TCP_SERVPORT` (`src/app/config/fileread.cpp:2756-2759`).

The server build does **not** call `smConfigReg()` after parsing (guarded by `#ifndef _W_SERVER` at `src/app/config/fileread.cpp:3246`).

### Graphics settings (`ptReg.rgx`)

The client reads its graphics options in `src/app/config/fileread.cpp::smConfigReg`
into the central registry `src/render/settings/GraphicsSettings.{h,cpp}`
(`GraphicsSettings`, `DeveloperSettings`). They are `ptReg.rgx` keys, not
asterisk keys in hotuk.ini, and no option is read from a process environment
variable. When any graphics key is missing at startup the client writes all of
them with their current values, so the file always lists every option. Values
are ASCII case-insensitive; booleans accept `on`/`off`, `true`/`false` and
`1`/`0`. An invalid value keeps the preset's value.

`GraphicsPreset` selects the starting quality values; every other key present
then overrides its option, and the preset reads back as `Custom` when a quality
option differs from it (— in the table: not part of the preset). A file without `GraphicsPreset` starts from `High`, ignoring its other keys,
and is completed with every key. Keys the registry no longer knows (`MSAA` and
`TemporalAA` before `AntiAliasing`) are ignored.

| Key | Values | High (default) | Low | Medium | Ultra | Meaning |
|-----|--------|----------------|-----|--------|-------|---------|
| `GraphicsPreset` | `Low`, `Medium`, `High`, `Ultra`, `Custom` | `High` | | | | Preset the other keys start from |
| `VSync` | boolean | on | — | — | — | Synchronize with the display; off presents immediately (tearing allowed) |
| `FrameRateLimit` | 0-1000 | 0 | — | — | — | Frames per second paced by the frame loop while VSync is off; 0 = unlimited |
| `AntiAliasing` | `off`, `fxaa`, `smaa`, `msaa`, `taa` | taa | fxaa | taa | taa | Anti-aliasing of the world view: FXAA or SMAA 1x on the composed image (overlays stay unfiltered), MSAA of the scene target, or the temporal resolve ([filter effects](../engine/filter-effects.md#anti-aliasing)) |
| `MSAASamples` | `2`, `4`, `8` | 4 | 4 | 4 | 4 | Scene samples with `AntiAliasing=msaa`; the backend uses the largest supported count not above it |
| `RenderScale` | 50-100 | 87 | 100 | 77 | 100 | Percent of the output size the world and its screen effects render at; the temporal resolve reconstructs the output. Needs `AntiAliasing=taa` |
| `AmbientOcclusion` | boolean | on | off | on | on | Screen-space ambient occlusion |
| `ContactShadows` | boolean | on | off | off | on | Screen-space sun contact shadows |
| `ScreenReflections` | boolean | on | off | off | on | Screen-space reflections of physically based materials |
| `IndirectLight` | boolean | on | off | off | on | Screen-space indirect light of physically based materials: the surfaces that occlude them reflect the previous frame's light onto them; needs `AmbientOcclusion` |
| `LocalProbes` | boolean | on | off | on | on | Local reflection probe |
| `VolumetricLight` | `off`, `low`, `high` (booleans: on = high) | high | off | low | high | Volumetric sunlight and lamp light in a froxel grid; low has 32 instead of 64 slices |
| `ShadowQuality` | `low`, `high`, `ultra` | low | low | low | ultra | Filter of the sun's shadow: a 3x3 tent, a 5x5 tent, or the 5x5 tent with contact-hardening penumbrae ([lighting and shadows](../engine/lighting-and-shadows.md)) |
| `DepthOfField` | boolean | off | off | off | on | Depth of field around the player |
| `CameraMotionBlur` | boolean | off | off | off | on | Velocity motion blur of the world view; the skill echo (Vanish, Vague) is unaffected |
| `PointShadows` | boolean | on | off | off | on | Shadows of animated models from the four lamps nearest the player (the stage casts none); needs `PointLighting=pixel` |
| `RayTracing` | boolean | off | off | off | on | Sun shadows traced with ray queries through the frame's casters (exact at every distance, alpha-tested cutouts); needs a GPU with ray queries, otherwise the raster cascades remain |
| `PointLighting` | `pixel`, `vertex` | pixel | vertex | pixel | pixel | Per-pixel or lower-cost per-vertex local lights |
| `ToneMapper` | `neutral`, `agx` | neutral | — | — | — | Khronos PBR Neutral or AgX display transform |
| `MesopicVision` | boolean | off | — | — | — | Night vision look: very dark pixels of the world lose colour toward the rods' blue grey |
| `LensEffects` | boolean | on | — | — | — | Subtle lens of the world view: vignetting, lateral chromatic aberration and film grain |
| `ColorGrading` | boolean | on | — | — | — | Colour grade of the world view: `image/ColorGrading.png`, otherwise the built-in look (saturation, split tone, a gentle S-curve; [filter effects](../engine/filter-effects.md)) |
| `Clouds` | boolean | on | off | on | on | Procedural clouds of physical skies and their shadow on the ground |
| `PhysicalSky` | boolean | on | — | — | — | Open-field skies show the physical atmosphere, sun and procedural clouds (which follow the weather and shadow the ground) behind their painted scenery ([sky and atmosphere](../engine/sky-and-atmosphere.md)); off keeps every sky painted |

Players change these options in the in-game
[graphics options window](../engine/ui-camera-forms.md#9-graphics-options-window)
(System menu, "Graphics"), which saves every key at once. VSync,
`FrameRateLimit`, `ToneMapper`, `MesopicVision`, `LensEffects`, `ColorGrading` and `PhysicalSky` are not part of a preset:
selecting a preset keeps them, and they never make the selection `Custom`.

Changes made through `SetGraphicsSettings` apply on the next frame:
`ModernRenderSystem::BeginFrame` creates or releases the screen-space effects
and passes VSync to the swap chain, the scene sample cap follows
`AntiAliasing` and `MSAASamples`, and the composition's FXAA or SMAA follows
`AntiAliasing`.
A VSync change recreates the Vulkan swap chain at the next frame: VSync on
presents in FIFO mode; VSync off presents immediately (tearing) where the
surface supports it, else in mailbox mode, else FIFO. When VSync is requested
but the backend reports an unsynchronized swap interval, the frame loop paces
itself to the display refresh rate (FIFO is always available on Vulkan, so this
fallback does not normally apply). Presentation never changes the approximately
70 Hz simulation tick, and the actual FPS still depends on workload, GPU,
driver and display. See [presentation policy](../architecture/render-pipeline.md#presentation-policy-and-swap-chain-contract).

Developer diagnostics are `Dev` keys, all off by default and not written
automatically. Benchmarks and tests set them with `SetDeveloperSettings`.

| Key | Values | Effect |
|-----|--------|--------|
| `DevVulkanValidation` | boolean | Khronos validation layer on the Vulkan device when installed; messages in the log and an error count at shutdown |
| `DevRenderDebugView` | `off`, `albedo`, `normals`, `roughness`, `lighting`, `occlusion` | Buffer view of world draws: base colour, shading normal, roughness (classic materials 1), the light on a white albedo, or the screen-space occlusion (`uEnvironmentProbe.z`) |
| `DevCalibrationSpheres` | boolean | An 18% grey diffuse sphere and a smooth chrome sphere 45 units above the player, 60 units apart, drawn with the world |
| `DevRenderStatistics` | boolean | Periodic render statistics in the log |
| `DevShadowTrace` | boolean | Sun shadow focus and cascade trace in the log |
| `DevProjectedMetrics` | boolean | Fine projected-geometry CPU spans (builds with `PRISTON_ENABLE_PROJECTED_PROFILING`) |
| `DevSerialRecording` | boolean | The world passes before the color replay record one after another on the immediate context instead of in parallel on the job system (A/B measurement) |
| `DevShaderStatistics` | boolean | Captures the driver's pipeline statistics (`VK_KHR_pipeline_executable_properties`) and logs registers, stack and instruction counts once per program; see [stage fragment variants](../architecture/render-pipeline.md#stage-fragment-variants) |
| `DevFrameMetrics` | file path | Writes the per-frame metrics CSV to this new file (existing files are refused) |
| `DevMetricsScene` | text | Operator-supplied scene label in the metrics CSV |
| `DevMetricsEntityCount` | text | Operator-supplied entity count in the metrics CSV |

Set ScreenSize to `1920x1080` (preset 6 also selects this size) or a larger
supported size for a minimum 1080p target.

`Graphic` does not select character high/default/low mesh groups. WinMain passes
TextureQuality to smSetTextureLevel: 0 sets TextureSwapMode=false and
TexturHalfSize=0; 1 sets true/0; 2 sets true/1; 3 sets true/2. Other integers do
not enter a switch case. Weather particle code rejects quality >=2 and selected
effect paths distinguish 0/1. These are the retained producer controls, not a
global geometry simplification setting. Actor LOD instead uses camera distance
and authored model-group availability; see
[active model detail](../engine/geometry-models-and-skinning.md#active-gpu-normals-shading-and-model-detail).

Outdoor global colors have no additional ptReg.rgx keys. They consume the
synchronized game clock, resolved DarkLevel and WeatherMode; RainMode's
WeatherSwitch controls whether weather contributes. The presentation palette
uses warm dawn, neutral daytime, orange dusk and cool night, with smoothly
attenuated direct sunlight under cloud/rain. Its exact time keys, transmission
and real-time transition are in
[outdoor lighting](../engine/lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting).
Indoor maps and UI portraits do not inherit this outdoor color frame.

Both point-lighting modes use the same finite-radius lights and strongest-eight
selection. Pixel mode improves small-light response on coarse meshes but adds
fragment work. The point-shadow cache holds sixteen visible authored map
emitters, six 512-square faces each, refreshing at most four lights per frame;
a full stable cache refreshes in four frames and slot replacement uses a
0.2-second visibility fade. Allocation failure leaves local lights unshadowed.
This does not give every particle or city lamp a shadow map. See
[lighting](../engine/lighting-and-shadows.md) and
[pipeline](../architecture/render-pipeline.md) for the rendering contracts.
---

## `hotuk_server.ini` (Server) — Key Reference

File: `bin/Server/hotuk_server.ini`
Parser: `SetServerConfig()` at `src/app/config/fileread.cpp:1248`, called inside `#ifdef _W_SERVER` block within `smConfigDecode`.
Global struct: `rsSERVER_CONFIG rsServerConfig` (declared at `src/app/config/fileread.cpp:1241`, struct defined in `src/network/protocol/smPacket.h`).

Comments in the file use `//`. Values are optional; bare presence of a flag key (no argument) sets the corresponding bool to TRUE.

### General / Identity Keys

| Key | Korean alias | `rsServerConfig` field | Type | Description |
|-----|--------------|------------------------|------|-------------|
| `*MODE` | `*화면모드` | `smConfig.WinMode=-1` | flag | Sets server headless mode. Value token `SERVER` triggers `WinMode=-1`. |
| `*SERVER_CODE` | `*서버코드번호` | `ServerCode` | `DWORD` | Numeric server ID (0-based shard selector) |
| `*SERVER_AUTOPLAY` | `*자동캐릭터사용` | `AutoPlayer` | flag | Enables automated player (bot) support |
| `*SERVER_RECORD_MEM` | `*저장버퍼사용` | `UseRecorMemory` | flag | Enables server-side memory recording |
| `*MAX_USERS` | `*접속제한인원` | `ConnectUserMax` | `DWORD` | Maximum simultaneous connected users |
| `*TEST_SERVER` | `*테스트서버` | `TestSeverMode` | flag/int | Enables test/debug server mode; optional int argument |
| `*VERSION` | `*제한버전` | `LimitVersion`, `LimitVersionMax` | `int` | Required client version (one or two integers) |
| `*SERVER_NAME` | `*서버이름` | `szServerName[64]` | string | Display name sent to clients |

### Network / Topology Keys

| Key | Korean alias | `rsServerConfig` field | Type | Description |
|-----|--------------|------------------------|------|-------------|
| `*GAME_SERVER` | `*접속서버정보` | `TransServerList.ServerInfo[N]` | struct | Format: `Name IP1 IP2 IP3`. Each IP gets default port `TCP_SERVPORT`. Repeatable (max `TRANS_SERVER_MAX`). |
| `*CLAN_SERVER` | `*클랜서버정보` | `TransServerList.ServerInfo[N]` (clan) | struct | Format: `IP1 Port1 IP2 Port2 IP3 Port3`; explicit ports. |
| `*AREA_SERVER` | `*지역서버` | `rsServerConfig.AreaServer.dwIP[]` | `DWORD[]` | Space-separated IP list for area servers (up to `SERVER_MAP_MAX`) |
| `*SERVER_LINK_IP` | `*서버연결IP` | `szLinkServerIP[32]` | string | IP of a linked server for cross-server events |
| `*LOGIN_SERVER_IP` | `*로그인서버IP` | `LoginServerIP[N][0..1]` | IP range | IP range (start, end) for login server; repeatable; counter cap is `LOGIN_IP_MAX` |
| `*TT_DATA_SERVER` | `*토너먼트계정서버` | `TT_DataServer[N]` | struct | Format: `ServerID ServerPath`; external data server entry |

### ODBC / Database Keys

Parsed by `SetOdbcConfig()` at `src/app/config/fileread.cpp:2453`. Fills global `ODBC_CONFIG Odbc_Config`.

| Key | Korean alias | `Odbc_Config` field | Description |
|-----|--------------|---------------------|-------------|
| `*ODBC_NAME` | `*인증접속서비스` | `Dsn` | DSN name or SQL Server IP |
| `*ODBC_ACCOUNT` | `*인증접속이름` | `Name` | Database login username |
| `*ODBC_PASSWORD` | `*인증접속암호` | `Password` | Database login password (plaintext) |
| `*ODBC_TABLE` | `*테이블이름` | `Table` | Account table name |
| `*ODBC_TABLE_IDNAME` | `*테이블계정` | `Table_Id` | Column name for user ID |
| `*ODBC_TABLE_PASSWORD` | `*테이블암호열` | `Table_Password` | Column index for password |
| `*ODBC_TABLE_PLAY` | `*테이블허가열` | `Table_Play` | Play/subscription table column |
| `*LOGIN_TESTER` | `*테스트전용인증` | `CloseAccount=TRUE` | Restricts login to test accounts only |

`*DATABASE <location>` (no Korean alias; parsed in `SetServerConfig`) sets the
`Priston::Database` location through `SetGameDatabaseLocation()`: a SQLite file
or a PostgreSQL libpq connection string; quote values with spaces. Absent, the
SQLite build opens `priston.sqlite3` in the server working directory. Every
configuration reload clears and re-reads it. See
[database configuration](../server/database-and-sql.md#connection-configuration-and-lifetime).

### Admin / Access Control Keys

| Key | Korean alias | `rsServerConfig` field | Description |
|-----|--------------|------------------------|-------------|
| `*ADMIN_COMMAND` | `*관리권한부여` | `szAdminPassword[N][64]` | Admin password (quoted). Repeatable; each entry increments `srAdminCmdCnt`. |
| `*ADMIN_NAME` | `*관리자이름` | `szAdminName[32]` | Admin display name (quoted) |
| `*ADMIN_IP` | `*관리자IP주소` | `szAdminIP[16]` | Admin IP address (legacy single string) |
| `*ADMINISTRATOR_IP` | `*관접속IP` | `AdminIP[N][0..1]` | IP range (start IP, end IP). Repeatable up to `ADMIN_IP_MAX` = **16** (`src/network/protocol/smPacket.h:2428`). |
| `*ADMIN_LOGIN` | `*관리자접속암호` | `szAdminLogPassword[32]` | Admin login password for logging command (quoted) |
| `*SYSTEM_IP` | `*시스템IP` | `SystemIP[N][0..1]` | System-level IP range; repeatable up to `SYSTEM_IP_MAX` = **32** (`src/network/protocol/smPacket.h:2424`). |
| `*DISABLE_IP` | `*접속제한IP` | `DisableIP[N][0..1]` | Banned IP range; repeatable up to `DISABLE_IP_MAX` = **500** (`src/network/protocol/smPacket.h:2426`). |
| `*ENABLE_IP` | `*접속허가IP` | `EnableIP[N][0..1]` | Whitelist IP range; repeatable up to `ENABLE_IP_MAX` = **100** (`src/network/protocol/smPacket.h:2427`). |
| `*DEBUG_IP` | `*디버그IP` | `szDebugIP[N][32]` | IP(s) allowed to use debug commands; repeatable up to 10 |
| `*DEBUG_ID` | `*디버그ID` | `szDebugID[N][32]` | Account ID(s) allowed to use debug commands; repeatable up to 32 |
| `*REC_ADMIN_CMD` | `*관리명령기록` | `RecordAdminCommand` | Number of recent admin commands to log (default 2 if no arg) |

### Anti-Cheat / Integrity Keys

| Key | Korean alias | `rsServerConfig` field | Description |
|-----|--------------|------------------------|-------------|
| `*CONNECT_CLIENT_CODE` | `*접속가능코드` | `dwClientCheckSum[N]`, `ClientCheckSumCount` | Expected client process checksum values (repeatable integers) |
| `*DISCONNECT_CLIENT_BADCODE` | `*코드접속종료` | `ClientCheckOut=TRUE` | Disconnect clients with wrong checksum |
| `*CLSAFE_CODE` | `*내부보호코드` | `dwSafeClientCode[N]`, `SafeClientCodeCount` | Expected client memory-safety codes (repeatable) |
| `*DISCONNECT_CLSAFE_CODE` | `*보호코드오류종료` | `ClientCodeCheckOut=TRUE` | Disconnect clients with wrong safety code |
| `*CLIENT_CHECK_FUNC` | `*펑션검사` | `ClientFuncCheckMode` | Integer; enables function address checking |
| `*GAME_GUARD` | `*게임가드` | `GameGuard_Auth` | GameGuard (nProtect) authentication mode; default 2 if no arg |
| `*XTRAP_GUARD` | `*엑스트랩` | `XTRAP_Timer`, `XTRAP_MaxDealy` | XTrap anti-cheat timer + delay; only active with `#ifdef _XTRAP_GUARD_4_` |
| `*CL_PROTECT` | `*보안검사` | `CheckProtect=TRUE` | nProtect check mode |
| `*REMOVE_PROTECT_TIME` | `*보안제거` | `RemoveNProtectTime` | Time after which nProtect check is removed |
| `*CRAZY_PACKET` | `*크레이지패킷` | `CrazyPacketMode=TRUE` | Enables aggressive packet validation |
| `*CHECK_POTION_COUNT` | `*물약갯수확인` | `Dis_PotionError` | Threshold for potion count anomaly disconnect |
| `*CLIENT_CHECK_PROCESS_TIME` | `*프로세스시간감시` | `ClientProcessTimeChk` | Time window (ms) for client process time check |
| `*CLIENT_PROCESS_TIME_OUT` | `*프로세스시간종료` | `ClientProcessTimeChkOut=TRUE` | Enables client process time-out enforcement |
| `*CHECK_PLAYFIELD` | `*필드지형검사` | `CheckPlayField=TRUE` | Validates player is in a valid field |
| `*CHECK_MODELFILE` | `*모델파일검사` | `CheckModelFile=TRUE` | Validates client model file integrity (anti-skin-hack) |
| `*POTION_MONITOR` | `*물약감시` | `PotionMonitor` | Potion use monitoring mode; default 1 if no arg |

### PK (Player Kill) Keys

| Key | Korean alias | `rsServerConfig` field | Description |
|-----|--------------|------------------------|-------------|
| `*ENABLE_PK` | `*PK허가` | `Enable_PK` | Integer; 0=off, 1=on, 2=special mode. NOTE: if value is 0, it's set to TRUE (1) (`src/app/config/fileread.cpp:1398`) |
| `*PK_FIELD` | `*PK필드` | `Enable_PKField` | Field index where PK is allowed; default 34 (Greedy Lake) if value is 0 |
| `*PK_FIELD_ALL` | `*PK모든필드` | `Enable_PKField_All` | Integer; enables PK in all fields |
| `*PK_LOG` | _(none)_ | `bPK_LOG=true` | Boolean; enables PK action logging (`#ifdef LOG_THE_PK`) |
| `*BLOCK_LEVEL` | `*블럭단계` | `BlockLevel` | Minimum level for block/ban; integer |
| `*BLOCK_LOGOUT` | `*블럭아웃` | `BlockLevel_LogOut=TRUE` | Forces logout on block |
| `*ENABLE_BLOCK_FOREVER` | `*영구블럭허가` | `ForeverBlockMode=TRUE` | Enables permanent account bans |

### User / Level Keys

| Key | Korean alias | `rsServerConfig` field | Description |
|-----|--------------|------------------------|-------------|
| `*FREE_LEVEL` | `*무료레벨` | `FreeLevel`, `szFreeGpCode[32]` | Level at which free-play is allowed; optional GP code |
| `*PRESENT_LEVEL` | `*선물레벨` | `PresentLevel` | Level threshold for item gifts |
| `*DEFAULT_ITEM_USER` | `*신규유저선물` | `StartUser_PresentItem` | Gives default starter items to new users; int or TRUE |
| `*RECORD_JOBCHANGER` | `*전업자기록` | `Record_JobChanger=TRUE` | Logs job change events |
| `*DISABLE_LOGIN` | `*로그인금지` | `Disable_LogIn` | Integer; disables login (value sets severity; default 1) |
| `*DISABLE_LOGQUE` | `*로그큐금지` | `Disable_LogQue=TRUE` | Disables login queue |
| `*DISABLE_CHECK_LOGOUT` | `*로그아웃확인금지` | `Disable_CheckLogOut=TRUE` | Disables logout verification |
| `*DISABLE_LOGINX` | `*로그인차단` | `Disable_LogIn2=TRUE` | Secondary login disable flag |
| `*DISABLE_PCBANG` | `*피시방금지` | `Disable_PCBang=TRUE` | Disables PC-bang (internet cafe) premium mode |
| `*DISABLE_QUEST` | `*퀘스트금지` | `Disable_Quest` | Integer; disables quest system |
| `*DISABLE_DEC_SKILLPOINT` | `*스킬포인트감소불가` | `Disable_DecSkillPoint=TRUE` | Prevents skill point reduction |
| `*DISABLE_THROWITEM` | `*아이템버림금지` | `DisableThrowItem` | Integer; disables item dropping on ground (default 1) |
| `*START_FIELD` | `*시작필드고정` | `FixedStartField` | Override starting field index for new characters |
| `*PERMIT_EXP` | `*경험치오차범위` | `Permit_Exp` | Maximum EXP gain per action; integer |
| `*PERMIT_MONEY` | `*돈오차범위` | `Permit_Money` | Maximum gold per transaction; integer |
| `*ENABLE_SERVER_EXP` | `*서버경험치사용` | `ExpFixMode` | EXP multiplier percentage (default 50 if no value given) |
| `*ENABLE_PARTYITEM` | `*동료아이템출력` | `Enable_PartyItem=TRUE` | Enables party item sharing mode |
| `*SERVER_INVENTORY` | `*서버인벤토리` | `ServerInventoryMode=TRUE` | Enables server-side inventory management |
| `*DISCONNECT_ITEM_ERROR` | `*아이템오류종료` | `ItemCodeOut` | Disconnects clients with item code errors (default 1) |
| `*BACKUP_PATH` | `*백업폴더이름` | `szBackupPath[80]` | UNC or local path for server data backup |
| `*BLOCK_USER_PATH` | `*블럭유저경로` | `szBlockUserPath[64]` | Path for blocked user list file |
| `*NOTICE_URL` | `*통보주소` | `szNoticeURL[256]` | HTTP URL for in-game notice board |
| `*DISP_BILLING_TIME` | `*사용시간표시` | `DispBillingTime` | Billing time display mode; default 1 |

### Dead / Unused Fields in `rsSERVER_CONFIG`

The following fields exist in `rsSERVER_CONFIG` (`src/network/protocol/smPacket.h:2580-2581`) but have **no corresponding INI key** in `SetServerConfig()`. No parser in `src/app/config/fileread.cpp` fills them:

| Field | Type | Note |
|-------|------|------|
| `Enable_ClientModule[ENABLE_MODULE_CHECK_MAX]` | `DWORD[]` | Client module checksum whitelist — struct field only, no INI parser |
| `Enable_ClientModuleCount` | `int` | Counter for above — struct field only, no INI parser |

These are likely a planned but never completed anti-cheat feature.

### Event System Keys

All event keys populate `rsServerConfig` integer fields. Absent key = event disabled (0). An integer value after the key sets the drop rate / chance. The pattern `*EVENT_MANDOO 5` sets `Event_Mandoo=5`.

| Key | Korean alias | `rsServerConfig` field | Default (no arg) | Notes |
|-----|--------------|------------------------|-----------------|-------|
| `*EVENT_MANDOO` | `*송편이벤트` | `Event_Mandoo` | TRUE (1) | Dumpling drop event |
| `*EVENT_HARDCORE` | `*하드코어이벤트` | `Event_HardCore` | 1 | Hardcore mode event |
| `*EVENT_DAMAGEOFF` | `*공격력활인이벤트` | `Event_DamageOff` | 1 | Damage-off event; only active with `#ifdef _LANGUAGE_JAPANESE` |
| `*EVENT_DAMAGEOFF1` | _(none)_ | `Event_DamageOff1` | 1 | Damage-off variant 1 (non-Japanese builds) |
| `*EVENT_DAMAGEOFF2` | _(none)_ | `Event_DamageOff2` | 1 | Damage-off variant 2 (non-Japanese builds) |
| `*EVENT_DEFENSEOFF` | `*방어력할인이벤트` | `Event_DefenseOff` | 1 | Defense disabled event |
| `*EVENT_CHILD` | `*어린이이벤트` | `Event_Child` | 1 | Children's Day event |
| `*EVENT_CRISTAL` | `*크리스탈이벤트` | `Event_Cristal` | 1 | Crystal drop event |
| `*EVENT_POTION` | `*물약이벤트` | `Event_Potion` | _(required)_ | Potion drop event |
| `*EVENT_STARPOINT` | `*별포인트이벤트` | `Event_StarPointTicket` | 40 | Star-point ticket event |
| `*EVENT_BIRTHDAY` | `*생일이벤트` | `Event_ComicBirthDay` | 1 | Birthday event |
| `*EVENT_PUZZLE` | `*퍼즐이벤트` | `Event_Puzzle` | 200 | Puzzle event |
| `*EVENT_BABELHORN` | `*바벨뿔이벤트` | `Event_BabelHorn` | 4 | Babel Horn event; clamped to max 10 |
| `*EVENT_NINEFOX` | `*구미호이벤트` | `Event_NineFox` | 20 | Nine-fox event |
| `*EVENT_CHRISTMAS` | `*크리스마스이벤트` | `EVENT_Christmas` | 100 | Christmas event |
| `*EVENT_VALENTINEDAY` | `*발렌타인데이_이벤트` | `Event_ValentineDay` | 100 | Valentine's Day event |
| `*EVENT_COUPLERING` | `*커플링_이벤트` | `Event_CoupleRing` | 100 | Couple ring event |
| `*EVENT_WATERMELON` | `*수박_이벤트` | `Event_Watermelon` | 100 | Watermelon event |
| `*EVENT_VALENTINE` | `*발렌타인_이벤트` | `Event_Valentine` | 100 | Valentine event (distinct from VALENTINEDAY) |
| `*EVENT_CANDYDAYS` | `*캔디데이즈_이벤트` | `Event_Candydays` | 100 | Candy Days event |
| `*EVENT_STAR` | `*밤하늘소원_이벤트` | `Event_Star` | 100 | Star (night sky wish) event |
| `*EVENT_PRISTON_ALPHABET` | `*알파벳조합_이벤트` | `Event_PristonAlphabet` | 100 | Priston Alphabet collection event |
| `*EVENT_WHITECONTRAST` | `*화이트콘트라스트_이벤트` | `Event_WhiteContrast` | 100 | White Contrast event |
| `*EVENT_BLACKSMITH` | `*대장장이의혼_이벤트` | `Event_BlackSmith` | 100 | Blacksmith event |
| `*EVENT_MAGICALGREEN` | `*매지컬그린_이벤트` | `Event_MagicalGreen` | 100 | Magical Green event |
| `*EVENT_TEAROFKARA` | `*카라의눈물_이벤트` | `Event_TearOfKara` | 100 | Tear of Kara event |
| `*EVENT_WHITEDAY` | `*화이트데이_이벤트` | `Event_WhiteDay` | 100 | White Day event |
| `*EVENT_MORIFSHELTOM` | `*모리프의쉘텀_이벤트` | `Event_MorifSheltom` | 1 | Morif Sheltom event |
| `*EVENT_WORLDCUP` | `*월드컵_이벤트` | `Event_WorldCup` | 5 | World Cup event |
| `*EVENT_WATERMELONMONSTER` | `*수박몬스터_이벤트` | `Event_WarerMelonMonster` | 1 | Watermelon Monster event |
| `*EVENT_MOLLYWOLF` | `*몰리와늑대_이벤트` | `Event_MollyWolf` | 9 | Molly Wolf event |
| `*EVENT_CHICHEN_DAY` | `*복날_이벤트` | `Event_Chichen_Day` | 1 | Boknal (dog day) event |
| `*EVENT_GHOST` | `*고스트_이벤트` | `Event_Ghost` | 2 | Ghost event |
| `*EVENT_SANTAGOBLIN` | `*산타고블린_이벤트` | `Event_SantaGoblin` | 5 | Santa Goblin event |
| `*EVENT_SUMMER_CHICKEN` | `*삼계탕_이벤트` | `Event_SummerChicken` | 5 | Summer Chicken (samgyetang) event |
| `*EVENT_PCBANG_PET` | `*피시방펫_이벤트` | `Event_PCBangPet` | 1 | PC-bang pet event |
| `*EVENT_EXPUP` | `*경험치업_이벤트` | `Event_ExpUp` | 120 | EXP rate multiplier; **clamped** to {100,200,300,400} (`src/app/config/fileread.cpp:1993-2000`) |
| `*EVENT_EXPUP_LATIN` | `*경험치업_이벤트_라틴` | `Event_ExpUp_latin` | 100 | EXP boost for `_LANGUAGE_ARGENTINA` only |
| `*EVENT_HALLOWEEN` | `*선물상자_이벤트` | `Event_GiftBox` | 0 | Gift Box / Halloween event |
| `*EXP_GAMETIME` | `*시간경험치` | `ExpGameTimeMode` | 1 | Time-based EXP mode |
| `*EVENT_BLESSCASTLE` | `*블레스캐슬` | `BlessCastleMode` | 1 | Bless Castle (siege) mode |
| `*EVENT_SIEGE_TIME` | `*공성시간` | `sBlessCastle_StartTime[0,1]` | — | Siege start time: `DAY HOUR` (two integers) |
| `*EVENT_BITMASK` | `*이벤트비트설정` | `EventPlay_BitMask` | — | Bitmask of multiple simultaneous events |

---

## `hotuk_server.ini` — Annotated Sample

The shipped `bin/Server/hotuk_server.ini` (converted from EUC-KR):

```
*MODE        SERVER                             // server headless mode
*SERVER_CODE 0                                  // shard 0
*SERVER_AUTOPLAY                                // flag: allow bot players
*MAX_USERS   100                                // cap at 100 simultaneous
*GAME_SERVER TestServer 127.0.0.1 127.0.0.1 127.0.0.1   // name + 3 IPs
*CLAN_SERVER localhost 8080 localhost 8080               // clan server
*SERVER_NAME TestServer1                        // display name
*ODBC_NAME   127.0.0.1                          // SQL Server IP
*ODBC_ACCOUNT sa                                // SA account
*ODBC_PASSWORD @pi31415                         // password (plaintext)
*VERSION     1800                               // required client version
*PK_LOG                                         // enable PK logging
*REC_ADMIN_CMD 5                                // log 5 recent admin commands
*EXP_GAMETIME 3                                 // EXP gametime mode = 3
*ADMIN_COMMAND "gm1"                            // admin password 1
*ADMIN_COMMAND "gm2"                            // admin password 2
*ADMIN_COMMAND "gm3"                            // admin password 3
*ADMINISTRATOR_IP 127.0.0.1 127.0.0.1          // admin IP range
*ADMIN_LOGIN "alebencz"
*ADMIN_NAME  "alebencz"
*DEBUG_ID alebencz                              // account with debug access
*ENABLE_PARTYITEM                               // flag: party item sharing
*DEFAULT_ITEM_USER                              // flag: give starter items
*EVENT_POTION  5                                // potion event rate = 5
*EVENT_EXPUP  30000   // clamped to 400 (>= 400 range)
*EVENT_DEFENSEOFF 2                             // defense-off event mode 2
*EVENT_BLESSCASTLE                              // flag: enable Bless Castle
*EVENT_SIEGE_TIME 2 15                          // siege: day=2, hour=15
*SERVER_RECORD_MEM                              // enable memory recording
*BLOCK_LEVEL 1                                  // block threshold level = 1
*CHECK_POTION_COUNT 10000                       // potion anomaly threshold
*ENABLE_SERVER_EXP 200                          // server EXP = 200%
```

---

## `SinBaRam.ini` — Hit-Rate Table

File: `bin/Client/SinBaRam.ini`
Encoding: EUC-KR
Section key: `*명중률테이블` (Hit-Rate Table)

This file defines a lookup table mapping attack rating to hit-rate percentage. The note `<----- 검색을위해서 넣어주었음` ("inserted for search purposes") on the first data row means the sentinel `1,1` is a dummy entry to mark the table start.

**Confirmed design-reference only**: No C++ source file opens `SinBaRam.ini`. The runtime accuracy table is `Accuracy_Table[][2]` defined by `#include "sinTable.h"` inside `src/app/sinSubMain.cpp:62`. That inline header (`src/game/skills/sinTable.h`) supplies the 48 compiled entries. The values in `SinBaRam.ini` differ from those in `sinTable.h` (e.g. the `.ini` has `{25,65}` as the first real entry while the header starts at `{-380,50}`), confirming the file was a developer worksheet and is never loaded at runtime.

Format (each subsequent line): `attack_rating, hit_percent`

| Attack Rating | Hit % |
|---------------|-------|
| 1 | 1 (sentinel) |
| 25 | 65 |
| 30 | 66 |
| 35 | 67 |
| 40 | 68 |
| 45 | 69 |
| 50 | 70 |
| 55 | 71 |
| 60 | 72 |
| 65 | 73 |
| 70 | 74 |
| 75 | 75 |
| 80 | 76 |
| 85 | 77 |
| 90 | 78 |
| 100 | 79 |
| 110 | 80 |
| 120 | 81 |
| 150 | 82 |
| 190 | 83 |
| 240 | 84 |
| 300 | 85 |
| 370 | 86 |
| 450 | 87 |
| 540 | 88 |
| 640 | 89 |
| 710 | 90 |
| 900 | 91 |
| 1200 | 92 |
| 1500 | 93 |
| 1800 | 94 |
| 2100 | 95 |

---

## `shortcut.ini` — Chat Shortcuts

File: `bin/Client/shortcut.ini`
Parser: `ReadShotcutMessage("ShortCut.ini")` at `src/app/config/fileread.cpp:3256`; called from `src/app/WinMain.cpp:393`.

Plain text file, one macro per line, up to 10 lines. Lines are stored in `szShotCutMessage[0..9]` (global `char[10][100]` at `src/app/config/fileread.cpp:48`). Storage order: first line → index 1, second → index 2, ..., if a 10th line is present it goes to index 0. `\\r` sequences in a line become real `\r` (0x0D) to support multi-part chat.

The shipped file (EUC-KR):
```
안녕하세요.            // Hello.
축하합니다.            // Congratulations.
죄송합니다.            // I'm sorry.
감사합니다.            // Thank you.
안녕히 가세요.         // Goodbye.
동료좀 해주세요.       // Please be my companion.
도망가세요!            // Run away!
도와주세요!            // Help me!
마을에 다녀오겠습니다.^^  // I'll go to the village.
야호                   // Yahoo
```

---

## `AssaLoadingFile.txt` — Asset Preload Manifest

File: `bin/Client/AssaLoadingFile.txt`
Format: One file path per line (Windows backslash separators), ASCII/EUC-KR.

Lists `.ase` model files and `.bmp`/`.tga` texture files to be loaded at startup by the `AssaEffect` / Sinbaram effect subsystem. Paths are relative to the game client root. Loaded during initialization; the loading system is in `src/sinbaram/`. See `docs/engine/effects-sinbaram.md`.

---

## `Effect/AnimationData/*.ini` — Sprite Animation Sequences

Directory: `bin/Client/Effect/AnimationData/`
Parser: `HoAnimSequenceData::Load()` at `src/assets/animation/HoAnimData.cpp:46`
API: Windows `GetPrivateProfileString` / `GetPrivateProfileInt` (standard INI format)

These are standard Windows INI files with a single `[ANIMATION]` section. They are loaded by `HoAnimDataMgr::SequenceLoad(iniName)` (`src/assets/animation/HoAnimData.cpp:391`).

### `[ANIMATION]` Keys

| Key | Type | Field in `HoAnimSequenceData` | Source line | Description |
|-----|------|-------------------------------|-------------|-------------|
| `DataFile` | string | `DataFileIndex` (lookup) | `src/assets/animation/HoAnimData.cpp:60` | Filename of a sibling `.ini` describing the sprite sheet (`[IMAGE]` section) |
| `BlendType` | int | `BlendType` | `src/assets/animation/HoAnimData.cpp:65` | Blend mode constant (maps to `SMMAT_BLEND_*`) |
| `StartBlendValue` | int | `StartBlendValue` | `src/assets/animation/HoAnimData.cpp:64` | Initial alpha/blend value (0–255) for the first frame |
| `ImageNum` | CSV int list | `AnimFrame[N].ImageNum` | `src/assets/animation/HoAnimData.cpp:70` | Index into sprite sheet for each animation frame |
| `Delay` | CSV int list | `AnimFrame[N].Delay` | `src/assets/animation/HoAnimData.cpp:114` | Frame delay in game ticks for each frame |
| `BlendValue` | CSV int list | `AnimFrame[N].AlphaValue` | `src/assets/animation/HoAnimData.cpp:145` | Alpha value (0–255) for each frame; **required** (returns FALSE if absent) |
| `Size` | CSV int list | `AnimFrame[N].SizeWidth` | `src/assets/animation/HoAnimData.cpp:177` | Render size (pixels) for each frame (optional) |
| `Angle` | CSV float list | `AnimFrame[N].Angle` | `src/assets/animation/HoAnimData.cpp:209` | Rotation angle (degrees) for each frame (optional) |

The referenced `DataFile` is a second INI with section `[IMAGE]` (`src/assets/animation/HoAnimData.cpp:283-284`):

| Key | Type | Description |
|-----|------|-------------|
| `Name` | string | Base texture filename; engine appends `1`, `2`, … `Count` before extension |
| `Count` | int | Number of sprite frames in the animation sheet |

Textures are loaded from `effect\particle\<Name>` directory (`src/assets/animation/HoAnimData.cpp:188`).

The frame count is determined by counting commas in `ImageNum` + 1. All CSV lists must have the same count. Absence of `BlendValue` returns FALSE (load failure). Absence of `Size` and `Angle` determines which `InfoFlag` variant is used (`INFO_DEFAULT`, `INFO_ONESIZE`, `INFO_ONESIZEANGLE`).

---

## `Effect/ObjAnimationData/**/*.ini` — 3D Object Animation References

Directory: `bin/Client/Effect/ObjAnimationData/`
Parser: Inline `GetPrivateProfileString` / `GetPrivateProfileInt` calls in `src/presentation/effects/HoEffect.cpp:3366+`

These are standard Windows INI files with a single `[3DANIMATION]` section. They associate a 3D effect with a `.ase` model file and an animation end frame.

### `[3DANIMATION]` Keys

| Key | Type | Description |
|-----|------|-------------|
| `DataName` | string | Path to the `.ase` model file (e.g., `Effect\\ObjAnimationData\\GameStart\\GameStart1.ase`) |
| `AnimationEnd` | int | Frame number at which the animation ends |

Example — `bin/Client/Effect/ObjAnimationData/GameStart/GameStart1.ini`:
```ini
[3DANIMATION]
DataName = Effect\\ObjAnimationData\\GameStart\\GameStart1.ase
AnimationEnd = 40
```

Known instances loaded by `HoEffect.cpp`:
- `GameStart1.ini`, `GroundPike.ini`, `PhysicalAbsorb.ini`, `PikeWind/bong.ini`, `WindArrow.ini`, `ArrowRage.ini`, `MechanicBomb.ini`, `Roar.ini`, and more.

---

## `savedata/<ServerName>/<account>.ini` — Per-Account Friend/Deny Lists

Directory: `bin/Client/savedata/<ServerName>/`
Format: Standard Windows INI (`[FRIEND]` and `[DENY]` sections)

These are written and read by `HoParty.cpp` using generic `read_INI()` / `save_INI()` helpers (which wrap `GetPrivateProfileString` / `WritePrivateProfileString`). `chatINI_save` writes the keys `ID00`–`ID99` to `[FRIEND]` and to `[DENY]` (blocked player IDs). `chatINI_read` reads the same keys in order, stops at the first missing or empty one and keeps at most 31 characters of each ID, the width of its `fNameb`/`dNameb` rows. The filename matches the logged-in account name.

---

## `PriTaTor.Config.txt` — GM Tool Config

File: `bin/Server/PriTaTor.Config.txt`
Used by: PriTaTor (external GM / admin desktop tool — not part of the server binary)

Standard `key=value` or `key=` format with section headers in plain text. Not parsed by game source; this is for the standalone PriTaTor tool.

### Sections

**`ItemSelector:`** — Defines item category groups for PriTaTor's item browser. Each line is `DisplayName=code1,code2,...`. Item type codes match the item type prefix system (e.g., `da` = armor, `wp` = pike, `or` = ring).

**`MonsterSelector:`** — Monster filter groups. `Name=` (blank = all), `Level=low-high` ranges, `Name=SpecificName`.

**Flat keys** (not in a section):

| Key | Example | Description |
|-----|---------|-------------|
| `Server-Path` | `F:\...\bin\Server` | Absolute path to the server data directory |
| `Max-Exp` | `1000000` | Maximum EXP value displayed in the tool |
| `Max-Gold` | `1000000` | Maximum gold value displayed |
| `Text-Editor` | `C:\WINDOWS\Notepad.exe` | Editor launched for file editing |
| `Drop-warnings` | `DA120,DA220` | Item codes that trigger drop-rate warnings |
| `Monster.zhoon not found` | `True` | Controls missing zhoon error display |
| `Monstereditor: Find maps` | `False` | Monster editor map-finding toggle |
| `Monstereditor: Find Items` | `False` | Monster editor item-finding toggle |

---

## `bin/WebServer/properties.ini` — XAMPP Stack Config

File: `bin/WebServer/properties.ini`
This is a standard XAMPP control panel INI, not related to game runtime. It configures the bundled Apache 2.4 / MySQL 5.5 / PHP web stack used for account management. It is hardcoded to the original developer's path and must be manually updated if deployed elsewhere.

---

## Client vs. Server Differences (`#ifdef _W_SERVER`)

The preprocessor define `_W_SERVER` is set in the server project configurations (see `runmap3d.vcxproj`, `PreprocessorDefinitions` containing `_W_SERVER`). The **filename** passed to `smConfigDecode()` is selected by this define in `src/app/WinMain.cpp:388-390`; the same function handles both but:

- **Client build** (`_W_SERVER` not defined): `smConfigDecode("hotuk.ini")` is called. Only `szConfigIniCommand[]` switch cases 0–23 are processed; server sub-parsers (`SetOdbcConfig`, `SetServerSelectList`, `SetServerConfig`) are compiled out (`#ifdef _W_SERVER` guard). After file parse, `smConfigReg()` is called to overlay registry settings.
- **Server build** (`_W_SERVER` defined): `smConfigDecode("hotuk_server.ini")` is called. `case 0` additionally recognizes `SERVER` mode token and sets `WinMode=-1`. Sub-parsers are compiled in and called before the switch. The server reads `hotuk_server.ini` which primarily contains `*MODE SERVER` as the first line, so most client display keys are absent.

The server does **not** call `smConfigReg()` after parsing (see `#ifndef _W_SERVER` guard at `src/app/config/fileread.cpp:3246`).

---

## Data Flow Summary

```
src/app/WinMain.cpp::GameInit()
  |
  ├─ [#ifdef _W_SERVER] smConfigDecode("hotuk_server.ini")
  |     ├─ zeroes smConfig, rsServerConfig, Odbc_Config, TransServerList
  |     ├─ sets WinMode=-1 (SERVER token in case 0)
  |     ├─ for each line: SetServerConfig() → rsServerConfig.*
  |     ├─ for each line: SetOdbcConfig() → Odbc_Config.*
  |     └─ for each line: SetServerSelectList() → TransServerList.*
  |
  ├─ [#else] smConfigDecode("hotuk.ini")
  |     ├─ zeroes globals
  |     ├─ sets client display/network fields in smConfig
  |     ├─ hardcodes MapBright=130, MapContrast=300, MapLightVector (post-parse)
  |     └─ smConfigReg() overlay from registry
  |
  └─ ReadShotcutMessage("ShortCut.ini") → szShotCutMessage[10][100]

HoBaram effect system (client only)
  ├─ HoAnimDataMgr::SequenceLoad("Effect/AnimationData/Foo.ini")
  |     ├─ GetPrivateProfileString("ANIMATION","DataFile",...) → image INI
  |     ├─ GetPrivateProfileInt("ANIMATION","BlendType",...)
  |     └─ GetPrivateProfileString("ANIMATION","ImageNum",...) → frame list
  └─ HoEffect.cpp (inline) for each 3D effect type
        └─ GetPrivateProfileString("3DANIMATION","DataName","Effect\\ObjAnimationData\\...")
```

---

## Non-obvious Conventions and Gotchas

1. **`smConfigDecode` is NOT called for both files** — a common misreading of the code. `src/app/WinMain.cpp:388-390` uses `#ifdef _W_SERVER / #else`. The server binary never reads `hotuk.ini`; the client binary never reads `hotuk_server.ini`.

2. **`*MODE` is parsed by both client and server** but produces different behavior: the client reads `FULLSCREEN`/`WINDOW`, the server reads `SERVER`. The server build ignores `FULLSCREEN`/`WINDOW`.

3. **The MapBright/MapContrast/MapLightVector INI keys exist in the command array but their case handlers are entirely commented out**. Values in `hotuk.ini` for these keys have no effect. The values are hardcoded at `src/app/config/fileread.cpp:3241-3244`. Additionally, the initial default for `MapBright` (from `DEFAULT_BRIGHT=160` in `smType.h` (removed; now `src/core/GameUnits.h`)) is immediately overwritten to `130` at the end of parsing.

4. **`*COLORMODE` / `*화면색상비트` (case 2) is read but the assignment is commented out** (`src/app/config/fileread.cpp:2898`). The effective color bit depth is either 16 (default) or 32 (only set via registry `ColorBPP=32`). The Korean key name is `*화면색상비트` (color bit), NOT `*화면컬러비트`.

5. **`*ENABLE_SERVER_EXP` with no argument defaults to 50** (not 1 or 100). With argument, the value is stored as-is.

6. **`*EVENT_EXPUP` is clamped** to one of {100, 200, 300, 400} at `src/app/config/fileread.cpp:1993-2000`. The default value (no arg) is 120 which falls in the 100–199 range and is clamped to 100. The sample ini has `30000` which is clamped to 400.

7. **All ODBC credentials are stored in plaintext** in `hotuk_server.ini`. The sample has password `@pi31415`.

8. **`*ADMIN_COMMAND` stores passwords, not command names**. The key name is misleading; the values (`"gm1"`, `"gm2"`, `"gm3"`) are the passwords that unlock GM commands when typed in chat.

9. **`shortcut.ini` storage is 1-based** with index 0 as overflow for a 10th entry: line 1 → `[1]`, line 2 → `[2]`, …, line 10 → `[0]`. This is a subtle off-by-one artifact (`src/app/config/fileread.cpp:3291-3296`).

10. **`AssaLoadingFile.txt` paths use Windows backslashes** and are relative to the game executable directory. On non-Windows systems these would need to be adjusted.

11. **`_WINMODE_DEBUG` controls client windowed mode**. Without this define (production builds), `WinMode` is forced to 0 (fullscreen) regardless of the INI setting — see `src/app/config/fileread.cpp:2882`. Furthermore, without `_WINMODE_DEBUG`, the debug-mode activation tokens (cases 20–21) are silently ignored.

12. **`smConfigReg()` applies `FullMode` only to client builds.** This keeps the portable `ptReg.rgx` setting consistent across languages without changing the headless server mode.

13. **`*PK_FIELD` default when argument is 0**: if the parsed integer value equals 0, it is overridden to 34 (Greedy Lake field index). This means you cannot set `Enable_PKField=0` via INI; use -1 (no PK, which is the startup default from `src/app/config/fileread.cpp:2820`).

14. **`Enable_ClientModule[]` and `Enable_ClientModuleCount` exist in `rsSERVER_CONFIG`** (`src/network/protocol/smPacket.h:2580-2581`) but have no corresponding INI key anywhere in `SetServerConfig()`. These fields are dead/unused.

15. **`SetServerConfig()` is defined twice** in `fileread.cpp`: once for `#ifdef _W_SERVER` at line 1248 (the real implementation) and once as a stub returning NULL at line 2444 (for client builds). The dual definition is controlled by `#ifdef _W_SERVER / #else / #endif`.

---

## Cross-References

- `docs/architecture/01-build-and-project-structure.md` — Preprocessor defines (`_W_SERVER`, `_WINMODE_DEBUG`, `_LANGUAGE_*`) that control which keys are compiled in
- `docs/architecture/02-client-server-split.md` — How the same source tree compiles to both client and server
- `docs/engine/effects-hobaram.md` — `HoAnimDataMgr` and the `[ANIMATION]` INI files
- `docs/engine/effects-sinbaram.md` — AssaLoadingFile.txt preload system
- `docs/data/npc-script-format.md` — The same `*keyword` parser convention is used in NPC script files
- `src/app/config/fileread.cpp` — All config parsers (`smConfigDecode`, `ReadShotcutMessage`, `SetServerConfig`, `SetOdbcConfig`, `SetServerSelectList`, `smConfigReg`)
- `smType.h` (removed; now `src/core/GameUnits.h`) — `smCONFIG` struct definition; `DEFAULT_BRIGHT=160`, `DEFAULT_CONTRAST=300`
- `src/network/protocol/smPacket.h` — `rsSERVER_CONFIG` struct definition with all server event/control fields
- `src/network/transport/smwsock.h` — `TCP_SERVPORT` and `TCP_GAMEPORT` definitions (language-dependent)
- `src/assets/animation/HoAnimData.cpp` — `HoAnimSequenceData::Load()` for `[ANIMATION]` INI files
- `src/presentation/effects/HoEffect.cpp:3366` — Inline `[3DANIMATION]` INI loading for ObjAnimationData
- `src/presentation/ui/party/HoParty.cpp:94` — `read_INI()` / `save_INI()` helpers for `savedata/*.ini`
- `src/app/WinMain.cpp:388` — Startup sequence: `#ifdef _W_SERVER` selects `hotuk_server.ini` vs `hotuk.ini`
