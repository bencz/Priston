# Tools & Asset Packaging

> Historical toolchain reference. The root Visual Studio projects and bundled
> DX8 SDK were removed. References below to vcxproj entries describe the old
> build, not current compilation. See [the current code map](../architecture/code-map.md)
> and the repository README for the active CMake targets.

## Purpose

This document covers the operational toolchain surrounding the Priston Tale Classic
source tree: the standalone executables under `bin/Tools/`, the anti-cheat / keyboard
security SDKs (`nprotect/`, `_Xigncode/`, `Xigncode/`, `XTrapSrcD5/`), the deployment
scripts (`bin/copyServer.bat`, `bin/serverCopyExclude.txt`), the encrypted client/server
configuration system (`hotuk.ini` / `hotuk_server.ini`), and the XAMPP-based
web-server stack that backs the clan PHP endpoints and game-notice pages. It also
documents every third-party import library in `Library/` and explains how they are
conditionally activated at compile time.

The "tools" in this project are almost entirely **binary-only** (no tool source
lives in the tree); what does exist is the SDK headers/stubs and config files that
glue them into the game.

---

## Key Files

| Path | Role |
|------|------|
| `bin/Tools/HashGen.exe` | Computes a rolling checksum of `game.exe` modules at runtime. No source in tree. Used for generating the expected checksum values that go into `*CONNECT_CLIENT_CODE` / `*CLSAFE_CODE` in `hotuk_server.ini`. Algorithm similar to `src/client/cracker.cpp:385-403` and `src/client/checkdll.cpp`. |
| `bin/Tools/PsUpdate.exe` | Patch-server/patcher GUI. Connects to an update server, downloads a replacement `game.exe`, and writes it back. See `NPGEClient.LOG` for protocol trace. |
| `bin/Tools/psupdate.patch.exe` | Variant patcher binary (debug / staging build). |
| `bin/Tools/psupdate(test).patch.exe` | Alternate test patcher. |
| `bin/Tools/HotukMgr.exe` | Server management / admin GUI tool. Binary only; manages server settings, connected players, etc. Named after "Hotuk" (a Korean internet café / publishing partner brand visible throughout server window titles in `src/server/OnSever.cpp:584-614`). |
| `bin/Tools/FINDHACK.EXE` | Legacy nProtect standalone hack-scanner. Launched by `nP::NProtectRun()` via `spawnl(P_WAIT, ...)` (`nprotect/nProtect.cpp:240`). Displays the `WWW.NPROTECT.COM` window; sends `WM_NPROTECT_EXIT_TWO` on exit. |
| `bin/Tools/NPGEClient.exe` | **NPGE Client** — a proprietary encrypted file-transfer client used during development (~2003) to push `game.exe` builds from a developer machine to a build server. The log (`bin/Tools/NPGEClient.LOG`) shows TCP login with credentials, file transfer in both directions, and an encrypt step before transfer. Protocol is opaque (binary only). |
| `src/platform/security/npkcrypt.h` | Import declarations for the **nProtect KeyCrypt** keyboard-encryption driver DLL (`npkcrypt.dll`). Declares `NPKOpenDriver`, `NPKCloseDriver`, `NPKSetKbdLock`, `NPKRegCryptMsg`, `NPKSetSecOpt`, `NPKGetAppCompatFlag`, etc. |
| `nprotect/npkcrypt.h` | Identical copy of `src/platform/security/npkcrypt.h`. |
| `nprotect/npkcrypt.lib` | Import library for `npkcrypt.dll`. |
| `nprotect/npkcrypt.dll` | The actual DLL (binary). Shipped to `bin/Client/npkcrypt.dll` and `bin/Server/npkcrypt.dll`. |
| `nprotect/npkcrypt.sys` | Kernel-mode driver (Windows NT). |
| `nprotect/npkcrypt.vxd` | VxD driver (Windows 9x). |
| `nprotect/npkpdb.dll` | Companion DLL shipped alongside `npkcrypt.dll` in both `bin/Client/` and `bin/Server/`. **Confirmed purpose (from binary exports)**: exports `NPKPDBCreateExpPrgDb`, `NPKPDBCloseExpPrgDb`, `NPKPDBIsExpProgram` — a "Program Database" that allows npkcrypt to classify specific executables as excluded/allowed (whitelisted). References to `SCHKCORE.DLL`, `BCCORE.DLL`, `EXCEL`, `WINWORD` in its string table confirm it maintains a blocklist/allowlist of known programs for the kernel-mode keyboard-hook filter. No source in tree includes or dynamically loads it by name — it is loaded by the npkcrypt kernel driver itself, not by game code. |
| `nprotect/nProtect.h` / `nprotect/nProtect.cpp` | `class nP` — legacy nProtect GameHack wrapper (pre-GameGuard path). Loads `NPCHK.DLL`, `NPPSK.DLL`, `NPMON.exe` by XOR-obfuscated names and checks CRCs. Activated only when `_npGAME_GUARD` is **not** defined (see §3). |
| `nprotect/PT_KeyCrypt.h` / `nprotect/PT_KeyCrypt.cpp` | `class CKeyCrypt` — RAII wrapper around the npkcrypt driver; calls `NPKOpenDriver`, `NPKSetDrvPath`, `NPKLoadAtStartup`, `NPKRegCryptMsg` and `NPKCloseDriver`. **No consumer exists in `src/`** — the instance `KeyCrypt` is declared but never instantiated from game code in the current tree. |
| `nprotect/NPGameLib.h` | nProtect **GameGuard 2 (NPGame)** SDK header. Declares `InitNPGameMon`, `CheckNPGameMon`, `CloseNPGameMon`, `SendUserIDToGameMon`, `SendCSAuthToGameMon`, `SendCSAuth2ToGameMon`. Also declares `CNPGameLib` RAII wrapper and `CNPDword` protected-memory wrapper class. |
| `nprotect/NPGameLib.lib` | Import library for NPGameLib (copy also in `Library/`). |
| `nprotect/CSAuth.h` | **SEED-128 challenge/response** authentication between client and server, by INCA Internet. Declares `CCSAuth`, `LoadAuthTable`, `InitPacketProtect`, `EncryptPacket`, `DecryptPacket`, `CSAuth.tab` / `CSAuth.idx`. The `.tab` and `.idx` files ship in `bin/Client/`. |
| `nprotect/rc4.cpp` / `nprotect/rc4.h` | Standalone RC4 implementation (`RC4_KEY` struct, `RC4_set_key`, `RC4`). Part of the nProtect SDK sample. Not linked or called from `src/`. |
| `nprotect/npfgmsdk.h` | Defines `NPFGM_NT "npfgmNT.dll"` / `NPFGM_9X "npfgm9x.dll"` and function-pointer typedefs `EnterProtect`, `ReleaseProtect`, `nPFindSICE`. Used by `nP` class via dynamic `LoadLibrary`/`GetProcAddress`. |
| `Xigncode/Server/zwave_sdk_linker.h` | **XignCode server SDK header** (newer version, actively compiled). Declares `ZSWAVE_Initialize`, `ZSWAVE_Uninitialize`, `ZSWAVE_Open`, `ZSWAVE_Verify`, `ZSWAVE_VerifyEx`, `ZSWAVE_Close`, etc. Compiled directly via `runmap3d.vcxproj:534` as `Xigncode\Server\zwave_sdk_linker.cpp`. |
| `Xigncode/Server/zwave_sdk_linker.cpp` | Implementation stub that loads `zwave_sdk_linker.dll` dynamically. |
| `Xigncode/*.dll` | XignCode server runtime DLLs: `zwave_sdk_linker.dll`, `zwave_sdk_server.dll`, `zwave_sdk_coredb.dll`, `zwave_sdk_helper.dll`, `ncb.dll`, `zcev.dll`, plus x64 variants. These must be deployed to `bin/Server/Xigncode/` (see §6). |
| `Xigncode/ini/config.ini` | XignCode server configuration: `[remote] active=enable port=8080`, `[download] active=disable url=http://www.wellbia.com/zex/xigncode/`, `[filter] blackcode=enable suspicios=enable`, `[server] license=S37cccjcVi8vKR autodelete=disable`. |
| `_Xigncode/Client/zwave_sdk_client.h` | **XignCode client SDK header** (older version 2.0). Declares `ZCWAVE_Init`, `ZCWAVE_Cleanup`, `ZCWAVE_SysEnter`, `ZCWAVE_SysExit`, `ZCWAVE_Probe`. Used in `src/network/dispatch/netplay.cpp`, `src/game/world/playsub.cpp`, `src/app/WinMain.cpp` under `#ifdef _XIGNCODE_CLIENT`. **Note:** the active include path in source is `"Xigncode\Client\..."`, which would map to a `Xigncode/Client/` directory that does not exist in the tree; this is harmless because `_XIGNCODE_CLIENT` is OFF. |
| `_Xigncode/Server/zwave_sdk_linker.h` | Older XignCode server SDK (version 2.0). **NOT compiled** — the build uses `Xigncode/Server/zwave_sdk_linker.cpp` instead. Has different API: includes `ZSWAVE_WaitForStop`, `ZSWAVE_WaitForState`, `ZSWAVE_SetVerifyValue`. Kept for reference. |
| `_Xigncode/` (other DLLs) | Version 2.0 DLLs: `zwave_sdk_server.dll`, `zwave_sdk_server_lib.dll`, `zcoredb.dll`. Superseded by `Xigncode/*.dll`. |
| `_Xigncode/int.2.0.0.0.Pristontale.JP` | XignCode update index for Japanese region (version 2.0). |
| `_Xigncode/ncb.2.0.0.0.Pristontale.JP` | XignCode code database for Japanese region (version 2.0). |
| `_Xigncode/xsg32.exe` / `_Xigncode/XSG.exe` | XignCode signature-generation tools (binary). |
| `XTrapSrcD5/Client/XTrap4Client.h` | **XTrap D5 client** SDK. Declares `XTrap_C_Start`, `XTrap_C_KeepAlive`, `XTrap_C_SetUserInfo`, `XTrap_CS_Step2`. Buffer size constants: `XTRAP_CS4_COMSIZE_PACKDATA=128`, `XTRAP_CS4_BUFSIZE_SESSION=320`. |
| `XTrapSrcD5/ClientExt/XTrap4ClientExt1.h` | XTrap D5 extended client API. |
| `XTrapSrcD5/Launcher/XTrap4Launcher.h` | `XTrap_L_Patch(config_arg, NULL, timeout)` — initialises the XTrap launcher/patcher component. Called in `src/app/WinMain.cpp:369` inside `#ifdef _XTRAP_GUARD_4_CLIENT`. |
| `XTrapSrcD5/Server/ServerXTrap.h` / `XTrapSrcD5/Server/MessageProtocol.h` | XTrap D5 server SDK. |
| `XTrapSrcD5/Server/XTrap4Server.dll` | XTrap D5 server runtime DLL. |
| `Library/npkcrypt.lib` | Import library for npkcrypt (symlink/copy of `nprotect/npkcrypt.lib`). Linked in all four VS configurations (`runmap3d.vcxproj:150,198,244,297`). |
| `Library/NPGameLib.lib` | GameGuard NPGame import library. Linked via `#pragma comment(lib,"nprotect\\NPGameLib.lib")` in `src/client/cracker.cpp:570` under `#ifdef _npGAME_GUARD`. |
| `Library/HanDes.lib` | Korean-input (Hangul descriptor?) library. Listed as `<Library Include="HanDes.lib" />` in `runmap3d.vcxproj:774`. No explicit `#pragma comment` found in `src/`; likely an item-level link entry in the VS project. |
| `Library/Lua.lib` / `Library/lualib.lib` | Lua 5.0.2 (used in `src/HoBaram/NewEffect/Script/`). |
| `Library/ohZipLib.lib` | Zip compression library. **Active caller confirmed**: `src/WinInt/WinIntThread.h:15` has `#pragma comment(lib, "Library\\ohZipLib.lib")`. Used in `src/WinInt/WavIntHttp.cpp` via `ZipLib.h` to decompress downloaded voice WAV files (`UnZipDataToDirectory("SaveData\\TalkWav\\", ...)` at `src/WinInt/WavIntHttp.cpp:160`). |
| `Library/XPatchIC_mt.lib` | **XTrap Patch Interface Core** (MT = multi-threaded) static library. Built from `C:\XTrapPjt\X-Trap_Vista\XPatch\XPatchIC_B5000002\` (confirmed from embedded `.obj` path strings in the archive). Exports `XPatchStart(argv1, gamePath)` / `XPatchStart(argv1, gamePath, timeoutMs)`, `LoadXPatchDll`, `PatchDllBin`, `XPatchURL_Dec`, `XPatchGetPathName`, `CXPatchCallback` (COM-style download progress callback), plus Unipher encryption helpers. Its purpose is to download and apply updated XTrap security modules (the embedded string `"The game security module update has failed [%08X:%08X]"` confirms this). Referenced in the older `XTrapSrc4/XTrap.h:57-58` as optional function signatures; **no `#pragma comment` linking it is found in `src/` or `XTrapSrcD5/`** — the current tree uses `XTrapSrcD5` exclusively and does not call `XPatchStart()`. Orphaned artifact; cannot be removed without breaking any active code. |
| `Library/XTrap4Launcher_mt.lib` | XTrap launcher MT import lib. Linked via `#pragma comment(lib,".\\XTrapSrcD5\\Launcher\\XTrap4Launcher_mt.lib")` in `src/app/WinMain.cpp:366`. |
| `Library/PristonSQLDll.lib` | Import lib for `bin/Server/PristonSQLDll.dll`. The DLL wraps ODBC-based SQL Server access. Linked from `src/Server/` code. |
| `Library/Shared.lib` | Output of `Shared.vcxproj` — shared utility code compiled once and linked into both client and server. |
| `Library/smlib3d.lib` | 3D engine static library — **confirmed inlined into the main project**. `src/smLib3d/*.cpp` files (`FilterEffect.cpp`, `smDsx.cpp`, `smgeosub.cpp`, `smJpeg.cpp`, `smMap3d.cpp`, `smmatrix.cpp`, `smObj3d.cpp`, `smRead3d.cpp`, `smRend3d.cpp`, `smSin.cpp`) are listed as `ClCompile` items directly in `runmap3d.vcxproj:485-494`. `Library/smlib3d.lib` is not listed in any `AdditionalDependencies` or `#pragma comment`; it is an artifact from an older build arrangement and is unused. |
| `Library/nsprite.lib` / `Library/nsprtsvr.lib` | NHN nSprite client / server anti-cheat time-check library. Activated by `#define _nSPRITE` (disabled/commented out in current tree). |
| `src/WinInt/WinIntThread.h` | HTTP download thread for voice WAVs. Pulls in `ohZipLib` via pragma. |
| `src/WinInt/WavIntHttp.cpp` | Implements HTTP download + unzip for `SaveData\TalkWav\` files. |
| `src/WinInt/ZipLib.h` | ZIP API declarations: `ZipData`, `UnZipData`, `ZipFile`, `UnZipFile`, `UnZipDataToDirectory`. Backed by `ohZipLib.lib`. |
| `bin/copyServer.bat` | Post-deployment script. Copies `bin/Client/char/*` and `bin/Client/field/*` to `bin/Server/char/` and `bin/Server/field/`, skipping if target directories already exist. Excludes textures (`.bmp`, `.tga`, `.jpg`) via `bin/serverCopyExclude.txt`. |
| `bin/serverCopyExclude.txt` | `xcopy /EXCLUDE:` file listing extensions to skip: `.bmp`, `.BMP`, `.tga`, `.TGA`, `.jpg`, `.JPG`. |
| `bin/howToUseWebserver.txt` | Four-step setup note: use grepWin to replace all hardcoded absolute path `D:\MyProjects\...\bin\WebServer\` strings in PHP/Apache config files with the local installation path, then run `bin/WebServer/xampp-control.exe`. |
| `guide.txt` | Repository setup note pointing to GitExtensions steps for cloning the repository. |
| `bin/Server/hotuk_server.ini` | **Server runtime configuration** — parsed by `smConfigDecode("hotuk_server.ini")` (`src/app/WinMain.cpp:388`, `src/server/OnSever.cpp:1421`). See §8 for full field reference. |
| `bin/Client/hotuk.ini` | **Client runtime configuration** — plaintext file parsed by `smConfigDecode("hotuk.ini")` (`src/app/WinMain.cpp:390`). Contains a subset of the server keywords (game-server list, version, etc.). |
| `bin/Client/PristonTale.ini` | Encrypted binary — stores client persisted settings (graphics mode, last-login, etc.). Content is binary-scrambled; not directly readable. |
| `bin/WebServer/` | Full XAMPP 1.x stack (Apache + PHP + MySQL + Tomcat + Perl). Only the `htdocs/` and `cgi-bin/` contents are custom Priston Tale code. |
| `bin/Server/PriTaTor.Config.txt` | Configuration for **PriTaTor** (a third-party Priston Tale admin/GM tool, version 1.8.857). Defines item selector categories, monster selector ranges, server path, and misc editor flags. |

---

## 1. Build System & Library Integration

The single `.vcxproj` (`runmap3d.vcxproj`) compiles both client and server. All four
configurations link `nprotect\npkcrypt.lib` unconditionally:

```
<!-- runmap3d.vcxproj:150,198,244,297 -->
<AdditionalDependencies>
  nprotect\npkcrypt.lib;odbc32.lib;odbccp32.lib;winmm.lib;
  ddraw.lib;dxguid.lib;dsound.lib;%(AdditionalDependencies)
</AdditionalDependencies>
```

The library search path (`runmap3d.vcxproj:93,101,109,117`) is:

```
$(SolutionDir)\Library;D:\MyProjects\GameDev\Extern Librarys\DirectX8\DXSDK\lib\
```

The DirectX 8 path is **hardcoded to the original developer's drive letter**. Locally
you must install DirectX 8 SDK (August 2001) or patch the project file.

The vcxproj includes `Xigncode\Server\zwave_sdk_linker.cpp` directly (not via a lib):

```xml
<!-- runmap3d.vcxproj:534 -->
<ClCompile Include="Xigncode\Server\zwave_sdk_linker.cpp" />
```

`HanDes.lib` is included as an item-level library reference (`runmap3d.vcxproj:774`):

```xml
<Library Include="HanDes.lib" />
```

Additional libraries are pulled in via `#pragma comment(lib, ...)` inside `#ifdef`
guards (conditional on anti-cheat defines):

| Source location | Library linked | Guard |
|---|---|---|
| `src/client/cracker.cpp:570` | `nprotect\NPGameLib.lib` | `#ifdef _npGAME_GUARD` |
| `src/client/cracker.cpp:568` (Thai path) | `nprotect\OLD\NPGameLib.lib` | `#ifdef _LANGUAGE_THAI` inside `_npGAME_GUARD` |
| `src/WinInt/WinIntThread.h:15` | `Library\ohZipLib.lib` | Always (included from netplay.cpp, Winmain.cpp, playsub.cpp) |
| `src/server/DllServer.cpp:2606` | `nSprite\nsprtsvr.lib` | `#define _nSPRITE` (disabled) |
| `src/client/cracker.cpp:554` | `nSprite\nsprite.lib` | `#define _nSPRITE` (disabled) |
| `src/app/WinMain.cpp:366` | `XTrapSrcD5\Launcher\XTrap4Launcher_mt.lib` | `#ifdef _XTRAP_GUARD_4_CLIENT` |
| `src/server/OnSever.cpp:20813` | `XTrapSvrSrc/XTrapCC_mt.lib` | `#ifdef _xTrap_GUARD` + `#ifdef _W_SERVER` |

---

## 2. Compile-Time Anti-Cheat Flags (`src/Language/language.h`)

`src/Language/language.h` is the single authoritative switch-board for
all security-related compile-time features. The active state of the current
tree (as committed) is:

| Define | State | Effect |
|--------|-------|--------|
| `_npGAME_GUARD` | **OFF** (not defined anywhere in tree) | GameGuard `CNPGameLib npgl(...)` not instantiated; `NProtectRun/Check/Free` path used instead (currently commented out in practice). |
| `_npGAME_GUARD_AUTH` | **OFF** | CSAuth challenge/response not enabled. |
| `_XIGNCODE_CLIENT` | **OFF** (`language.h:116`) | `ZCWAVE_*` calls in `netplay.cpp` / `Winmain.cpp` compile out. |
| `_XIGNCODE_SERVER` | **ON** (`language.h:119`) | `ZSWAVE_Initialize/Uninitialize/Open/Verify` compiled into server. |
| `_XTRAP_GUARD_4_` | **OFF** (commented out block, `language.h:151`) | All XTrap code compiles out. |
| `_XTRAP_GUARD_4_CLIENT` | **OFF** | `XTrap_C_KeepAlive`, `XTrap_CS_Step2` compile out. |
| `_XTRAP_GUARD_4_SERVER` | **OFF** | `ServerXTrap.h` include block compiles out. |
| `_nSPRITE` | **OFF** | nSprite anti-bot time check compiles out. |
| `_nProtect_For_Debug` | **OFF** | When ON, skips loading npkcrypt driver in `CKeyCrypt`. |
| `_WINMODE_DEBUG` | **ON** (`language.h:113`) | Window mode enabled; inside `_npGAME_GUARD`, GameGuard is NOT skipped in debug (unlike a common assumption — see `src/client/cracker.cpp:712`: `#ifndef _WINMODE_DEBUG CrDebug=0 #endif` means when `_WINMODE_DEBUG` is set, `CrDebug` stays as passed). |
| `_SECURITY_UPDATE` | **ON** (`language.h:197`) | Guards two calls to `rsCheck_LoginServerSafeKey()` in `src/server/OnSever.cpp` at lines 21418 and 21543, inside the `smTRANSCODE_PLAYERINFO` handler. When ON, the server validates the login-server safe-key on every player-info packet; a mismatch calls `DisconnectUser()` immediately. |

Packet XOR byte per locale (obfuscates all packet payloads, `language.h:124-146`):

| Locale define | `_PACKET_PASS_XOR` |
|---|---|
| `_LANGUAGE_CHINESE` | `0xAE` |
| `_LANGUAGE_TAIWAN` | `0xCA` |
| `_LANGUAGE_ENGLISH` (active) | `0xED` |
| `_LANGUAGE_BRAZIL` | `0x6E` |
| `_LANGUAGE_ARGENTINA` | `0x7A` |
| `_LANGUAGE_THAI` | `0x6A` |
| `_LANGUAGE_KOREAN` | **not defined** |
| `_LANGUAGE_JAPANESE` | **not defined** |

`_LANGUAGE_KOREAN` and `_LANGUAGE_JAPANESE` have no `#ifdef` block assigning `_PACKET_PASS_XOR`
in `language.h`. This is **intentional, not an omission**: `src/network/transport/smwsock.cpp:1214-1219` and
`:1359-1364` fall into the `#else` branch and set `bEncXor = 0; bDecXor = 0`, completely
disabling payload XOR for those locales. Korean and Japanese builds shipped without packet
obfuscation.

---

## 3. nProtect Legacy Path (`nprotect/nProtect.cpp`)

When `_npGAME_GUARD` is **not** defined, `src/client/cracker.cpp` uses the `nP` class
(`nprotect/nProtect.h`, `nprotect/nProtect.cpp`).

### `class nP` — key fields

| Field | Type | Meaning |
|---|---|---|
| `rn` | `int` | Return value scratch |
| `result` | `int` | Return code from nProtect calls |
| `nperrcode[10]` | `char[]` | Error code temp buffer |
| `m_hInstDll` | `HINSTANCE` | Handle to loaded `NPCHK.DLL` or `NPPSK.DLL` |
| `pFunc_npchk` | `bool(*)(char*)` | `CheckCRC` function pointer from `NPCHK.DLL` |
| `pFunc_npkill` | `int(*)(char*)` | `KillTask` function pointer from `NPPSK.DLL` |
| `pCheckCRC` | `MYCHECKCRC*` | Second CRC-check pointer via `npchk.dll!CheckCRC` |
| `m_bStart` | `bool` | Whether `EnterProtect` succeeded |
| `IsNT` | `bool` | TRUE if running on Windows NT family |
| `hInstanceNPFSICE` | `HINSTANCE` | Handle to `npfgmNT.dll` for SoftIce detection |
| `hInstanceNPFGM` | `HINSTANCE` | Handle to GameHack DLL (`npfgmNT.dll` or `npfgm9x.dll`) |

### Name obfuscation in `nP`

All sensitive filenames (`FINDHACK.EXE`, `NPCHK.DLL`, `NPPSK.DLL`, `NPMON.EXE`)
are stored XOR-obfuscated by `0xFF` in `securetext[6][20]`
(`nprotect/nProtect.cpp:28-34`). `nP::Init()` decrypts them into
`pass_char[6][20]` (`nprotect/nProtect.cpp:58`):

```cpp
// nprotect/nProtect.cpp:58
for(int j=0;j<6;j++) for(int i=0;i<20;i++) pass_char[j][i] = securetext[j][i] ^ 0xff;
```

Mapping: `pass_char[0]` = FINDHACK.EXE, `[1]` = NPCHK.DLL, `[2]` = CheckCRC,
`[3]` = npmon.exe, `[4]` = NPPSK.DLL, `[5]` = KillTask.

### Key methods

| Method | Signature | Behavior |
|---|---|---|
| `Init()` | `void` | XOR-decrypts all 6 strings by `0xFF` into `pass_char` |
| `NProtectCheck()` | `int` | Loads `NPCHK.DLL`, calls `CheckCRC(npmon.exe)`. Returns 0=OK, 1=DLL load fail, 2=func load fail, 3=CRC mismatch, 4=DLL free fail |
| `NProtectRun()` | `int` | `spawnl(P_WAIT, findhack.exe, ...)` (`nprotect/nProtect.cpp:240`) and sends `WM_NPROTECT_EXIT_TWO` |
| `NProtectFree()` | `int` | Loads `NPPSK.DLL`, calls `KillTask(npmon.exe)` to terminate the monitor |
| `findNPMON()` | `int` | `FindWindow(...)` — 0 if `NPMON.EXE` window found (already running), 1 if not |
| `CheckCRC(path)` | `BOOL` | `LoadLibrary("npchk.dll")`, `GetProcAddress("CheckCRC")`, calls it |
| `NPEnterProtect()` | `BOOL` | Calls `EnterProtect()` via `hInstanceNPFGM` |
| `NPReleaseProtect()` | `BOOL` | Calls `ReleaseProtect()` |
| `NPFindSICEProtect()` | `BOOL` | Detects SoftICE via `nPFindSICE()` |

Return-value legend for `NProtectRun()` (`nprotect/nProtect.cpp:224-233`):
- `-1` = `findhack.exe` not found
- `1024` = no hack tools found in memory (normal)
- `1025` = hack found and cleaned successfully
- `1026` = hack found but user declined treatment or treatment failed
- `1027` = diagnosis program download failed (bad URL / server down)
- `1028` = NPX.DLL registration error or required file missing
- `1029` = exception occurred inside nProtect
- `1030` = user clicked "Exit" button

### Integration into game (`src/client/cracker.cpp`)

```cpp
// src/client/cracker.cpp:638-755
int Start_nProtect(int deMode) {
  CrDebug = deMode;   // set per-locale (lines 644-700)

#ifdef _npGAME_GUARD
  // Force CrDebug=0 unless _WINMODE_DEBUG (line 712-714)
  if (!CrDebug) {
    result = npgl.Init();   // CNPGameLib::Init()
    if (result != NPGAMEMON_SUCCESS) { SetQuitURL_GameGuard(result); return FALSE; }
  }
#else
  // (nP path) — NProtectRun() call is NOW COMMENTED OUT in this tree
  // lines 742-751: empty if(!CrDebug){ } block
#endif
}
```

`Check_nProtect()` (`src/client/cracker.cpp:804`) calls `nProtect.findNPMON()` three
times in a row (triple-check) when not `_npGAME_GUARD` (`src/client/cracker.cpp:809-815`).

---

## 4. nProtect GameGuard Path (`nprotect/NPGameLib.h`, `src/client/cracker.cpp`)

When `_npGAME_GUARD` is defined, `CNPGameLib npgl(game_name)` is instantiated
at file scope in `src/client/cracker.cpp` (lines 579-624). The game name string is
locale-dependent:

| Locale | Game name string | Source line |
|---|---|---|
| Korean | `"PristonTale"` (or `"PristonTaleTest"` for `_TEST_SERVER`) | `cracker.cpp:581-584` |
| Japanese | `"PristonTaleMoriah"` | `cracker.cpp:600` |
| Philippine | `"PristonTalePH"` (under `_LANGUAGE_ENGLISH` + `_LANGUAGE_PHILIPIN`) | `cracker.cpp:605` |
| English | `"PristonTaleEng"` | `cracker.cpp:607` |
| Chinese | `"PristonTaleEng"` (temporary) | `cracker.cpp:613` |
| Brazil, Argentina, Vietnam | `"PristonTaleEng"` | `cracker.cpp:617-623` |
| Thai | `"PristonTaleTA"` | `cracker.cpp:588` |

### `CNPGameLib` wrapper

| Method | C API called | Meaning |
|---|---|---|
| `CNPGameLib(name)` | `PreInitNPGameMon(name)` | Constructor — pre-initialise with game name |
| `~CNPGameLib()` | `CloseNPGameMon()` | Destructor — shut down GameGuard |
| `Init()` | `InitNPGameMon()` | Full init; returns `NPGAMEMON_SUCCESS` (0x0) or error |
| `SetHwnd(hwnd)` | `SetHwndToGameMon(hwnd)` | Set window handle for GameGuard |
| `Check()` | `CheckNPGameMon()` | Periodic health check; call in main loop |
| `Send(id)` | `SendUserIDToGameMon(id)` | Send player ID after login |
| `Auth(value)` | `SendCSAuthToGameMon(value)` | Send CSAuth response |
| `Auth2(pAuth)` | `SendCSAuth2ToGameMon(pAuth)` | Send CSAuth2 challenge response |

### CSAuth protocol (`nprotect/CSAuth.h`, `nprotect/CSAuth.lib`)

CSAuth provides 128-bit SEED-cipher challenge/response between client and server.
Files `CSAuth.tab` (authentication table) and `CSAuth.idx` (key index) ship in
`bin/Client/`.

Key API:

```cpp
// nprotect/CSAuth.h
DWORD LoadAuthTable(LPCSTR path);   // loads CSAuth.tab
DWORD LoadAuthIndex(LPCSTR path);   // loads CSAuth.idx
DWORD SetAuthTable(LPBYTE table, DWORD size);
DWORD SetAuthIndex(DWORD index);
DWORD InitPacketProtect(LPCSTR userKey, DWORD useSeqCheck);
// EncryptPacket / DecryptPacket for packet-level encryption
```

### `NPGameMonCallback` (`src/client/cracker.cpp:928`)

The GameGuard callback is registered in the client. Key message codes:

| Code | Constant | Action |
|---|---|---|
| `1001` | `NPGAMEMON_COMM_ERROR` | Set `DisconnectServerCode=4`; `DisconnectFlag=GetCurrentTime()`; `quit=1`; return false |
| `1002` | `NPGAMEMON_COMM_CLOSE` | Same as COMM_ERROR |
| `1011` | `NPGAMEMON_SPEEDHACK` | `DisconnectServerCode=4`; `DisconnectFlag`; `quit=1`; `SetQuitURL_GameGuard(dwMsg)` |
| `1012` | `NPGAMEMON_GAMEHACK_KILLED` | return true (game continues) |
| `1013` | `NPGAMEMON_GAMEHACK_DETECT` | Disconnect + error URL; quit |
| `1014` | `NPGAMEMON_INIT_ERROR` | Disconnect + error URL; quit |
| `1015` | `NPGAMEMON_GAMEHACK_DOUBT` | Disconnect + error URL; quit |
| `1016` | `NPGAMEMON_CHECK_CSAUTH` | Send `smTRANSCODE_GAMEGUARD_AUTH` packet to server with `dwArg` as `WParam` |

Error URL format (`src/client/cracker.cpp:919`):
```
http://info.pristontale.com/nP_Msg/advice.php?id={ID}&msg={code}&lang={lang}
```
Language code values (`src/client/cracker.cpp:885-912`): 100=KR, 101→104=CN (temporary English settings), 102=JP, 103=TW, 104=EN/CN/BR/AR/VN, 105=TH.

---

## 5. npkcrypt Keyboard Encryption (`src/platform/security/npkcrypt.h`)

npkcrypt is a kernel-mode keyboard-encryption driver from INCA Internet (nProtect).
It intercepts keystrokes at the driver level and delivers encrypted scan-codes to
the game, preventing keyloggers from reading passwords.

### API (exported by `npkcrypt.dll`, declared in `src/platform/security/npkcrypt.h`)

| Function | Signature | Behavior |
|---|---|---|
| `NPKOpenDriver()` | `HKCRYPT WINAPI NPKOpenDriver()` | Load kernel driver; returns handle (>0) or error code |
| `NPKOpenDriverEx(nHookType)` | `HKCRYPT WINAPI NPKOpenDriverEx(UINT)` | Open with explicit hook mode |
| `NPKCloseDriver(hKCrypt)` | `BOOL WINAPI NPKCloseDriver(HKCRYPT)` | Release driver handle |
| `NPKSetDrvPath(szPath)` | `VOID WINAPI NPKSetDrvPath(PSTR)` | Set path where `.sys`/`.vxd` driver files live |
| `NPKLoadAtStartup(bLoad)` | `BOOL WINAPI NPKLoadAtStartup(BOOL)` | Register driver for auto-load at Windows startup |
| `NPKRegCryptMsg(hKCrypt, hWnd, msg)` | `BOOL WINAPI` | Register a window to receive encrypted keystroke messages |
| `NPKRegCryptFunc(hKCrypt, hWnd, fn, pUser)` | `BOOL WINAPI` | Register callback function instead of window message |
| `NPKUnregCrypt(hKCrypt, hWnd)` | `BOOL WINAPI` | Deregister |
| `NPKSetKeyMode(dwMode)` | `BOOL WINAPI` | Set hook mode (`KEYHOOK_NONE/INTERRUPT/FILTER/DEFAULT`) |
| `NPKSetKbdLock(bLock)` | `BOOL WINAPI` | Lock/unlock keyboard |
| `NPKGetAppCompatFlag(szFile)` | `APPCOMPATFLAG WINAPI` | Get application compatibility flag for an EXE |
| `NPKSetAppCompatFlag(szFile, flag)` | `BOOL WINAPI` | Set compatibility flag |
| `NPKRegNotifyWindow(hKCrypt, hWnd)` | `VOID WINAPI` | Register notification window |
| `NPKGetWindowText(hWnd, buf, n)` | `INT` | NPK-safe `GetWindowText` |
| `NPKSetSecOpt(hKCrypt, hWnd, opt)` | `BOOL WINAPI` | Set security options (`NPKSECOPT_NONE/CRYPTRC4/UPPERCASE`) |
| `NPKGetSecOpt(hKCrypt, hWnd)` | `DWORD WINAPI` | Get current security options |
| `NPKSetUseMsgType(type)` | `VOID WINAPI` | Set message type |
| `NPKGetLoadStartup()` | `BOOL WINAPI` | Query whether driver loads at startup |

### Error codes

| Constant | Value | Meaning |
|---|---|---|
| `NPK_ERROR_NOTADMIN` | `0xE0010001` | Not running as administrator |
| `NPK_ERROR_DRIVERVERSION` | `0xE0010002` | Driver version mismatch |
| `NPK_ERROR_VERIFYVERSION` | `0xE0010003` | Verify version mismatch |
| `NPK_ERROR_KEYSTATUSFAIL` | `0xE0010004` | Key status check failed |

### Hook mode flags

| Constant | Value | Meaning |
|---|---|---|
| `KEYHOOK_NONE` | `0` | No hook |
| `KEYHOOK_INTERRUPT` | `1` | Interrupt-level hook |
| `KEYHOOK_FILTER` | `2` | Filter-level hook |
| `KEYHOOK_DEFAULT` | `3` | Both (interrupt + filter) |

### `CKeyCrypt` wrapper (`nprotect/PT_KeyCrypt.h`)

```cpp
class CKeyCrypt {
public:
    HKCRYPT m_hKCrypt;
    BOOL OnLoadKeyCrypt();    // NPKSetDrvPath + NPKOpenDriver + NPKLoadAtStartup(TRUE)
    BOOL OnExitKeyCrypt();    // NPKCloseDriver(m_hKCrypt)
    BOOL OnRegisterwindow(HWND hEdit);  // NPKRegCryptMsg(m_hKCrypt, hEdit, WM_USER+1094)
};
extern CKeyCrypt KeyCrypt;   // defined when PT_NPKCRYPT_CPP is defined
```

**IMPORTANT:** `CKeyCrypt` is declared/defined in `nprotect/PT_KeyCrypt.cpp` but
**no code in `src/` calls `OnLoadKeyCrypt()` or `OnExitKeyCrypt()`**. The keyboard
encryption driver is linked (via `npkcrypt.lib`) but the RAII wrapper is effectively
orphaned in this tree. The driver may still be loaded by the OS on startup if
previously registered, but the game itself does not call `NPKOpenDriver()`.

---

## 6. XignCode Integration

XignCode is a Korean anti-cheat middleware by Wellbia. The project contains **two
distinct versions**:

- **`_Xigncode/`** — Version 2.0 SDK (older). NOT compiled by `runmap3d.vcxproj`.
- **`Xigncode/`** — Newer SDK (no version number in tree). This is what actually
  compiles (`runmap3d.vcxproj:534`).

The server initialises with the path `<exe_dir>\Xigncode\` (`src/server/OnSever.cpp:11050`),
which in deployment maps to `bin/Server/Xigncode/`. **This directory does NOT exist
in the repository** and must be manually created and populated with the DLLs from
`Xigncode/*.dll` before the server starts. This is a confirmed deployment gap.

### Client side (`#ifdef _XIGNCODE_CLIENT`)

Currently **OFF** in this tree (`language.h:116`). If enabled:

1. **Init** (`src/app/WinMain.cpp:604-607`):
   ```cpp
   if(!ZCWAVE_SysEnter("_97cpcxcIB3A", _T("Xigncode"), ZSOPT_USESYSGUARD))
       quit = 1;
   ZCWAVE_Init();  // called at src/network/dispatch/netplay.cpp:6136
   ```

2. **Probe loop** — when a packet `smTRANSCODE_XIGNCODE_PACKET` arrives
   (`src/network/dispatch/netplay.cpp:4288-4291`):
   ```cpp
   XIGNCODE_PACKET *pack = (XIGNCODE_PACKET *)pData->Buff;
   Xigncode_Client_Recv(smWsockDataServer, pack);
   // Xigncode_Client_Recv: ZCWAVE_Probe(pack->data, return_packet.data, size)
   // and sends reply back via smTRANSCODE_XIGNCODE_PACKET
   ```

3. **Start signal** (`src/network/dispatch/netplay.cpp:12807`, inside `Xigncode_Client_Start()`):
   sends `smTRANSCODE_XIGNCODE_START` to server when entering game.

4. **Cleanup** (`src/app/WinMain.cpp:3231`, `src/game/world/playsub.cpp:4868`):
   ```cpp
   ZCWAVE_Cleanup();
   ZCWAVE_SysExit();
   ```

### Server side (`#ifdef _XIGNCODE_SERVER`) — currently **ON**

The server-side SDK header is `Xigncode/Server/zwave_sdk_linker.h` (included from
`src/server/OnSever.cpp:123` as `"..\\Xigncode\Server\zwave_sdk_linker.h"`).

**Flow:**

1. **Init** (`src/server/OnSever.cpp:11044-11058`):
   ```cpp
   TCHAR buf[256];
   GetModuleFileName(NULL, buf, 256);
   TCHAR *ptr = _tcsrchr(buf, '\\');
   *ptr = '\0';
   _tcscat(buf, _T("\\Xigncode\\"));
   if(!ZSWAVE_Initialize(buf)) {
       DWORD err = GetLastError(); /* no fatal error action */
   }
   ```

2. **Client ready flag** (`src/server/OnSever.cpp:25847-25851`): when the server
   receives `smTRANSCODE_XIGNCODE_START`, it sets `lpPlayInfo->Xigncode_tempdata.dwClientReady = lpTransCommand->WParam`.

3. **Periodic challenge loop** (`src/server/OnSever.cpp:10543-10601`): For each
   connected player whose `Xigncode_tempdata.dwClientReady == TRUE`, calls
   `rsXignCode_selected_code_SendPacket()` (`src/server/OnSever.cpp:36389`).
   The function alternates between scan types: starts with `m_type=2` (NC scan),
   then switches to `m_type=1` (CE scan) after NC is done, cycling back after 10
   CE packets.

4. **Verify response** (`src/server/OnSever.cpp:36265-36310`):
   `rsXignCode_resultCode_Verify()` called when client replies with
   `smTRANSCODE_XIGNCODE_PACKET`. Calls `ZSWAVE_Verify()` then `ZSWAVE_VerifyEx()`
   to interpret result codes.

5. **Shutdown** (`src/server/OnSever.cpp:26598-26599`):
   ```cpp
   ZSWAVE_Uninitialize();
   ```

### `Z_SCAN_TYPE_LIST` — scan purpose codes (`Xigncode/Server/zwave_sdk_linker.h`)

**Note:** The active SDK (`Xigncode/`) differs from the older `_Xigncode/` SDK:

| Constant | Value | SDK version | Meaning |
|---|---|---|---|
| `Z_SCAN_TYPE_ANTI_CHEAT_ENGINE` | `1` | Both | Cheat engine detection (CE scan) |
| `Z_SCAN_TYPE_ANTI_NONECLIENTBOT` | `2` | Both | Non-client bot detection (NC scan) |
| `Z_SCAN_TYPE_XIGN_VALID_CHECK` | `3` | New (`Xigncode/`) only | Client integrity verification (replaces `Z_SCAN_TYPE_TEST_CLIENT_INTEGRITY`) |
| `Z_SCAN_TYPE_TEST_CLIENT_INTEGRITY` | `4` | Old (`_Xigncode/`) only | Client integrity verification (not in compiled version) |

### `Z_RETURN` — verify result codes (both SDK versions)

| Constant | Value | Meaning |
|---|---|---|
| `Z_RTN_ERROR` | `-1` | Bad packet |
| `Z_RTN_NONE` | `0` | Normal client |
| `Z_RTN_NONCLIENT` | `1` | Non-client / bot detected |
| `Z_RTN_BLACK_CODE` | `2` | Cheat engine detected |
| `Z_RTN_SUSPICIOUS` | `3` | Suspicious (cheat engine tool found, not confirmed) |
| `Z_RTN_USERDEFINED` | `4` | User-defined scan result |
| `Z_RTN_RESEND` | `5` | Resend packet |

### Client-Server XignCode mismatch in committed tree

`_XIGNCODE_SERVER` is ON but `_XIGNCODE_CLIENT` is OFF. This means:
- The server will set `dwClientReady = TRUE` when it receives `smTRANSCODE_XIGNCODE_START`.
- But since `_XIGNCODE_CLIENT` is OFF, the client **never sends** `smTRANSCODE_XIGNCODE_START`.
- Therefore `dwClientReady` stays `FALSE` for all players, and the periodic challenge
  loop condition `dwClientReady == TRUE` is never met.
- **Result: no disconnects, server-side XignCode challenge loop is silently inactive.**
  The server initializes XignCode (calls `ZSWAVE_Initialize`) but never sends any probes.

---

## 7. XTrap D5 Integration (`XTrapSrcD5/`)

XTrap D5 is by WiseLogic. The game used it for Japanese, Vietnamese, Chinese,
Philippine, Korean, and other regions. It is entirely **disabled** in the committed
tree (the outer `#define _XTRAP_GUARD_4_` block at `src/Language/language.h:151`
is commented out).

### Server config key (`src/app/config/fileread.cpp:1459`)

```ini
*XTRAP_GUARD  <timer_ms> <max_delay>
```

Parsed when `_XTRAP_GUARD_4_` is defined:
- `rsServerConfig.XTRAP_Timer` = first arg (default 200)
- `rsServerConfig.XTRAP_MaxDealy` = second arg (default 1)

### Client init (`src/app/WinMain.cpp:362-372`)

```cpp
#ifdef _LANGUAGE_VEITNAM
#ifdef _XTRAP_GUARD_4_CLIENT
{
    #pragma comment(lib, ".\\XTrapSrcD5\\Launcher\\XTrap4Launcher_mt.lib")
    #pragma comment(lib, "Urlmon.lib")
    #pragma comment(lib, "Wininet.lib")
    XTrap_L_Patch(XTRAP_CONFIG_ARG, NULL, 60);
}
#endif
#endif
```

`XTRAP_CONFIG_ARG` is a per-locale hex string literal defined in
`src/Language/language.h:162-194` (one per region: EN/PH/CN/JP/BR/AR/VN/TH).

### Main-loop keep-alive (`src/app/WinMain.cpp:610-612`)

```cpp
#ifdef _XTRAP_GUARD_4_CLIENT
    XTrap_C_KeepAlive();   // XTrapD5
#endif
```

### Packet handling (`src/network/dispatch/netplay.cpp:4281`)

```cpp
#ifdef _XTRAP_GUARD_4_CLIENT
    case smTRANSCODE_XTRAP_PACKET:
        XTrap_Recv((smTRANS_COMMAND *)pData->Buff, smWsockDataServer);
        break;
#endif
```

`XTrap_Recv` (`src/network/dispatch/netplay.cpp:12514`) dispatches on `smXTRAP_COMMAND_LOGIN`,
`smXTRAP_COMMAND_*` sub-codes, calling `XTrap_CS_Step2` for the challenge/response.

### Server pragma (`src/server/OnSever.cpp:20810-20813`)

```cpp
#ifdef _xTrap_GUARD     // note lowercase 'x' — different define name
#ifdef _W_SERVER
#pragma comment(lib,"XTrapSvrSrc/XTrapCC_mt.lib")
```

The server guard is `_xTrap_GUARD` (lowercase x), not `_XTRAP_GUARD_4_SERVER`.

### `XTRAP_CONFIG_ARG` region lock

These are binary license keys. Each region has a unique hex blob (`language.h:162-194`).
Using the wrong region's config string will cause XTrap init to fail. They have no
effect in the current tree (entire block is inside `/* ... */`).

---

## 8. Server Runtime Configuration (`hotuk_server.ini`)

The server reads `hotuk_server.ini` via `smConfigDecode` at startup
(`src/app/WinMain.cpp:388` under `#ifdef _W_SERVER`, then again at
`src/server/OnSever.cpp:1421` during server init). The file uses `*KEYWORD value`
lines; lines starting with `//` are comments. Korean keyword aliases exist
alongside English aliases. Parsing is in `src/app/config/fileread.cpp` starting at
approximately line 900.

The file is EUC-KR encoded (Korean text in comments).

### Field reference for `hotuk_server.ini`

| `*Keyword` | Type | C++ variable set | Meaning |
|---|---|---|---|
| `*MODE` | string | `smConfig.WinMode` | `SERVER`, `WINDOW`, or `FULLSCREEN` |
| `*SERVER_CODE` | int | `rsServerConfig.ServerCode` | Numeric server ID (0 = default) |
| `*SERVER_AUTOPLAY` | flag | `rsServerConfig.bAutoPlay` | Enable auto-play mode |
| `*MAX_USERS` | int | `smConfig.MaxUsers` | Maximum concurrent connections |
| `*GAME_SERVER` | string × 4 | `TransServerList` entry | `ServerName IP1 IP2 IP3` — defines a game-server entry |
| `*CLAN_SERVER` | string × 4 | `rsServerConfig.ClanServer*` | `ClanHost ClanPort BackupHost BackupPort` |
| `*SERVER_NAME` | string | `rsServerConfig.szServerName` | Display name for this server |
| `*ODBC_NAME` | string | `Odbc_Config.OdbcName` | SQL Server hostname / IP |
| `*ODBC_ACCOUNT` | string | `Odbc_Config.OdbcAccount` | Database login user |
| `*ODBC_PASSWORD` | string | `Odbc_Config.OdbcPassword` | Database login password |
| `*VERSION` | int [int] | `rsServerConfig.LimitVersion` / `LimitVersionMax` | Minimum (and optional maximum) accepted client version numbers |
| `*PK_LOG` | flag | `rsServerConfig.bPK_LOG` | Enable player-kill logging |
| `*XTRAP_GUARD` | int int | `rsServerConfig.XTRAP_Timer` / `XTRAP_MaxDealy` | XTrap heartbeat timer and max delay (only when `_XTRAP_GUARD_4_` defined) |
| `*ADMIN_COMMAND` | string | `srAdminCmdCnt`, `srAdminCmd[]` | GM command prefix strings (multiple allowed) |
| `*ADMINISTRATOR_IP` | IP IP | `rsServerConfig.AdminIP[0/1]` | Two allowed GM client IPs |
| `*ADMIN_LOGIN` | string | `rsServerConfig.szAdminLoginID` | GM login name |
| `*ADMIN_NAME` | string | `rsServerConfig.szAdminName` | GM display name |
| `*DEBUG_ID` | string | `rsServerConfig.szDebugID` | Allow this player ID to log verbose debug output |
| `*ENABLE_PARTYITEM` | flag | `rsServerConfig.bEnablePartyItem` | Enable party item sharing |
| `*DEFAULT_ITEM_USER` | flag | `rsServerConfig.bDefaultItemUser` | Default item ownership on drop |
| `*CHECK_MODELFILE` | flag | `rsServerConfig.bCheckModelFile` | Verify client model file checksums on login |
| `*ENABLE_SERVER_EXP` | int | `rsServerConfig.EnableServerExp` | EXP multiplier (200 = 2× in the sample) |
| `*REC_ADMIN_CMD` | int | `rsServerConfig.Rec_AdminCmd` | Log admin commands (value = repeat interval) |
| `*EXP_GAMETIME` | int | `rsServerConfig.ExpGameTime` | EXP bonus for game time |
| `*BLOCK_LEVEL` | int | `rsServerConfig.BlockLevel` | Anti-cheat block sensitivity level |
| `*CHECK_POTION_COUNT` | int | `rsServerConfig.CheckPotionCount` | Max potions allowed per period |
| `*CONNECT_CLIENT_CODE` | DWORD DWORD | `rsServerConfig.ConnectClientCode[0/1]` | Expected game.exe + GM-client checksum pair (from HashGen) |
| `*DISCONNECT_CLIENT_BADCODE` | flag | `rsServerConfig.bDisconnect_ClientBadCode` | Kick clients with wrong checksum |
| `*CLSAFE_CODE` | DWORD DWORD | `rsServerConfig.CLSafeCode[0/1]` | Expected memory-safety checksum pair |
| `*DISCONNECT_CLSAFE_CODE` | flag | `rsServerConfig.bDisconnect_CLSafeCode` | Kick clients with wrong CLSafe code |
| `*CLIENT_CHECK_FUNC` | int | `rsServerConfig.ClientCheckFunc` | Enable client function-position check |
| `*CLIENT_PROCESS_TIME_OUT` | flag | `rsServerConfig.bClientProcessTimeOut` | Enable client heartbeat timeout |
| `*GAME_GUARD` | flag | `rsServerConfig.bGameGuard` | Enable GameGuard on server side |
| `*ENABLE_PK` | int | `rsServerConfig.EnablePK` | PK (player-kill) mode |
| `*PK_FIELD` | int | `rsServerConfig.PK_Field` | PK-enabled field index |
| `*ENABLE_BLOCK_FOREVER` | flag | `rsServerConfig.bEnableBlockForever` | Permanent bans |
| `*EVENT_BLESSCASTLE` / `*EVENT_SIEGE_TIME` | flag / int int | `rsServerConfig.bBlessCastle` / `rsServerConfig.SiegeTime[0/1]` | Enable Bless Castle siege / siege start-end hour |
| `*SERVER_RECORD_MEM` | flag | `rsServerConfig.bServerRecordMem` | Record memory access patterns |
| `*EVENT_POTION` / `*EVENT_EXPUP` / `*EVENT_DEFENSEOFF` | int | various `rsServerConfig.Event_*` | Event multiplier/rate fields |

The active `bin/Server/hotuk_server.ini` in the repo is a plaintext EUC-KR file
(readable after decoding) configured for a local test server (`127.0.0.1`, `TestServer`).
The `*CONNECT_CLIENT_CODE` and `*CLSAFE_CODE` lines are commented out, meaning
checksum enforcement is disabled in this configuration.

---

## 9. Client Configuration (`hotuk.ini`)

The file `bin/Client/hotuk.ini` is a **plaintext** file (despite what `PristonTale.ini`
suggests about binary settings). `smConfigDecode("hotuk.ini")` (`src/app/WinMain.cpp:390`)
reads it. The same parser as the server is used; only the relevant client keywords
are consumed. Based on the parser in `src/app/config/fileread.cpp`, client-consumed keywords include:

| `*Keyword` | Meaning |
|---|---|
| `*MODE` | `WINDOW` or `FULLSCREEN` |
| `*SERVER_CODE` | Server to auto-connect |
| `*GAME_SERVER` | Game-server address list |
| `*VERSION` | Client version number |

`bin/Client/PristonTale.ini` is the actual encrypted binary settings store (graphics
mode, last login, keybindings) that is binary-scrambled at runtime.

---

## 10. HashGen and Module Checksum Tools

### `bin/Tools/HashGen.exe`

Binary-only tool with no source in the tree. Based on `src/client/cracker.cpp` and
`src/client/checkdll.cpp` it likely generates:

1. **EXE checksum** (similar to `src/client/cracker.cpp:383-406`): opens `game.exe` via
   `CreateFile`, reads into a `DWORD` buffer, computes:
   ```cpp
   // start at offset 0x1000 DWORD, end at (FileLength - 0x8000) / 4
   dwExeCheckSum += szFileBuff[cnt] | (cnt * cnt * szFileBuff[cnt]);
   dwExeCheckSum += (szFileBuff[cnt] >> 16) + (szFileBuff[cnt] << 16);
   if (!dwExeCheckSum) dwExeCheckSum = 1;  // never zero
   ```

2. **Module list checksum** (`src/client/checkdll.cpp:18-93`): enumerates all loaded
   DLLs via `CreateToolhelp32Snapshot(TH32CS_SNAPMODULE)`, skipping `game.exe`
   and IME modules. For each DLL:
   - `filechecksum = sum(mbuf[i] * i)` for `i=1,3,5,...` (odd indices only)
   - `filename = sum(szModule[i] * i)` for full module name
   - `allchecksum = filechecksum + filename`
   - sorts descending by `allchecksum` via bubble sort (`checkdll.cpp:94-133`)
   - final: `allChecksum.x += sumdata[i].allchecksum * i`
   - Returns `POINT {x=combined_checksum, y=file_count}`

**`bin/Tools/HashGen.exe` is a separate third-party tool, NOT compiled from `src/client/checkdll.cpp`.**
Binary string analysis confirms it is "HashGet Version 1.1" by WiseLogic Co.,Ltd. (embedded
in its string table: `"HashGet Version 1.1   WiseLogic Co.,Ltd."`). Its usage is
`HashGen -f<exe> -w<ms> -q<ms>`, outputting a `Hashmap.txt`. This is a distinct product from
`src/client/checkdll.cpp`'s `GetProcessModule()`, which enumerates all loaded DLLs in the running
process and computes a weighted checksum. The two tools solve different problems and share no
source.

### `src/client/checkdll.cpp` — caller status

`GetProcessModule()` is **declared and defined** in `src/client/checkdll.cpp` but as of
this tree has **no caller in `src/`** (the function is orphaned). The server
receives checksums sent by the client (generated by the client-side equivalent
in `cracker.cpp`). The `checkdll.cpp` implementation may be the HashGen tool's
source, compiled separately into `bin/Tools/HashGen.exe`.

---

## 11. PsUpdate / NPGEClient — Patch & Distribution

### `bin/Tools/PsUpdate.exe` / `psupdate.patch.exe`

The Priston Tale patcher. No source in tree. Based on the `NPGEClient.LOG`
trace, the update flow is:

1. **Connect** to a game-file server (TCP).
2. **Login** with developer credentials.
3. **Authentication** — server sends auth response (`id: 4` packet, length 1).
4. **Encrypt** the client sends a file for encryption or the server provides an
   encrypted update.
5. **Request/Transfer** — bidirectional binary file exchange.
6. **File written** — e.g. `game.exe` (2,203,648 bytes uploaded → 2,206,242 bytes
   received after server encryption/wrapping, a ~2594-byte overhead).

The size difference between uploaded and downloaded `game.exe` suggests the server
applies a protection header/footer or encryption envelope.

### `bin/Tools/NPGEClient.exe`

NPGE transfer client used during internal development (2003). Log shows:
- Date: 2003/12/22 and subsequent dates
- Login credential used: `penguinboy`
- Server-side path: `E:\play3d\map3d\game.exe`
- Protocol: TCP with id-based packets. `id: 4` = auth response; `id: 2` = file receive.

Cannot resolve exact protocol framing — `NPGEClient.exe` is binary-only; no source in this repository.

---

## 12. Server Deployment (`bin/copyServer.bat`)

### `bin/copyServer.bat`

```bat
@echo off
cd /d %~dp0
IF EXIST Client\char (
    echo Copying server files...
    IF NOT EXIST Server\char (
        mkdir Server\char
        xcopy /R /D /I /S /Y /EXCLUDE:serverCopyExclude.txt "Client\char\*" "Server\char\*"
    )
    IF NOT EXIST Server\field (
        mkdir Server\field
        xcopy /R /D /I /S /Y /EXCLUDE:serverCopyExclude.txt "Client\field\*" "Server\field\*"
    )
)
echo done
exit 0
```

**Purpose:** The server needs the same character model directories (`char/`) and
map/stage files (`field/`) as the client for collision, spawn, and NPC geometry
checks. However, the server does not need textures. The exclusion file removes
`.bmp`, `.tga`, and `.jpg` files to reduce disk usage.

**When to run:** Once, during initial server setup, before starting `ServerRelease.exe`.
Re-running is safe (no-ops if directories already exist).

**xcopy flags used:**

| Flag | Meaning |
|---|---|
| `/R` | Overwrite read-only files |
| `/D` | Copy only newer files (date-based differential) |
| `/I` | Assume destination is a directory if ambiguous |
| `/S` | Copy subdirectories (non-empty) |
| `/Y` | Suppress overwrite prompts |
| `/EXCLUDE:file` | Skip files matching patterns in the exclude list |

### Deployment checklist (before starting server)

1. Run `bin/copyServer.bat` to populate `bin/Server/char/` and `bin/Server/field/`.
2. Create `bin/Server/Xigncode/` and copy all DLLs from `Xigncode/` into it
   (required when `_XIGNCODE_SERVER` is ON).
3. Edit `bin/Server/hotuk_server.ini`: set `*ODBC_NAME`, `*ODBC_ACCOUNT`,
   `*ODBC_PASSWORD`, `*GAME_SERVER`, and `*ADMINISTRATOR_IP` for the local environment.
4. Update `bin/Server/PriTaTor.Config.txt` `Server-Path` line to local `bin/Server/` path.
5. Start the XAMPP web server if clan features are needed (see §13).

---

## 13. Web Server Stack (`bin/WebServer/`)

### Overview

The web server is a bundled **XAMPP 1.x** distribution (Apache + PHP + MySQL +
Tomcat + FileZilla FTP + Mercury Mail). It backs:

- Clan management PHP endpoints (`htdocs/clanfiles/`)
- Game notice pages (referenced by `szExitInfo_URL` in `src/client/cracker.cpp:919`)
- Possibly billing/registration pages

### Configuration

All XAMPP config files are hardcoded to:
```
D:\MyProjects\GameDev\Pristontale\PublicSource\bin\WebServer\
```

Per `bin/howToUseWebserver.txt`: use grepWin to search-and-replace this string
in all affected config files with the actual installation path, then run
`bin/WebServer/xampp-control.exe`.

### Start/stop scripts

| Script | Effect |
|---|---|
| `bin/WebServer/apache_start.bat` | Start Apache HTTP server |
| `bin/WebServer/apache_stop.bat` | Stop Apache |
| `bin/WebServer/mysql_start.bat` | Start MySQL |
| `bin/WebServer/mysql_stop.bat` | Stop MySQL |
| `bin/WebServer/catalina_start.bat` | Start Apache Tomcat (Java) |
| `bin/WebServer/catalina_stop.bat` | Stop Tomcat |
| `bin/WebServer/filezilla_start.bat` | Start FileZilla FTP server |
| `bin/WebServer/filezilla_stop.bat` | Stop FileZilla |
| `bin/WebServer/ctlscript.bat` | Master control script (start/stop all services) |

### Installing as Windows services

```bat
bin/WebServer/apache/apache_installservice.bat    # install Apache as service
bin/WebServer/apache/apache_uninstallservice.bat  # uninstall
bin/WebServer/tomcat/tomcat_service_install.bat   # install Tomcat as service
bin/WebServer/tomcat/tomcat_service_uninstall.bat
```

### PHP endpoints (`htdocs/clanfiles/`)

| Script | Role |
|---|---|
| `Clan/claninsert.php` | Create new clan |
| `ServerMain/clanChipChange.php` | Update clan chip count |
| `ServerMain/clanInsertClanWon.php` | Insert clan member |
| `ServerMain/clanRemove.php` | Disband clan |
| `ServerMain/ClanSubChipRelease.php` | Release sub-chip |
| `ServerMain/ClanSubChipUpdate.php` | Update sub-chip |
| `ServerMain/ClanWonRelease.php` | Release clan membership |
| `ServerMain/clanWonSelfLeave.php` | Self-leave clan |
| `ServerMain/GetAllMyClanMember.php` | Fetch clan member list |
| `ServerMain/isCheckClanJang.php` | Check if clan leader |
| `ServerMain/isCheckClanName.php` | Validate clan name uniqueness |
| `ServerMain/isCheckClanNum.php` | Check clan number |
| `ServerMain/isCheckClanWon.php` | Check clan member status |
| `ServerMain/isClanMember.php` | Check clan membership |
| `ServerMain/isKFlag.php` / `isPFlag.php` | Check PvP/PK flags |
| `ServerMain/settings.php` | Shared DB connection settings |
| `ServerMain/sod2.php` / `sod2info.php` | SOD2 siege-related endpoints |
| `ClanContent/*.bmp` | Clan emblems (numbered by clan ID) |

The server calls these PHP endpoints via TCP from the clan DLL (`bin/Server/Clan.dll`).

---

## 14. PriTaTor Admin Tool (`bin/Server/PriTaTor_1.8.857.exe`)

PriTaTor is a third-party Priston Tale server administration GUI. Its configuration
(`bin/Server/PriTaTor.Config.txt`) defines:

- **Item selectors** — mapping of display categories to item type prefixes
  (e.g., `Armor=da1`, `Boots=db`, `Pike=wp`, `Ring=or`, etc.)
- **Monster selectors** — level-range filter groups and named monster searches
- **Server-Path** — absolute path to `bin/Server/` (must be updated per-machine)
- **Max-Exp / Max-Gold** — safety caps for the editor
- **Text-Editor** — path to text editor for opening game-data `.inf` / `.zhoon` files

---

## 15. Data Flow Summary: Client Update & Integrity Check

```
Developer build machine
    └── NPGEClient.exe ──[TCP encrypted upload]──> Patch server
                                                        │
                                                        └── (server encrypts/packs game.exe)
                                                               │
Player machine (first run)                                     │
    └── PsUpdate.exe ──[TCP download]──────────────────────────┘
            │
            └── writes game.exe to disk
                    │
                    ├── On launch: cracker.cpp reads game.exe via CreateFile (src/client/cracker.cpp:384)
                    │   → computes dwExeCheckSum (src/client/cracker.cpp:399-402)
                    │   → sends in smTRANSCODE_CONNECT_CODE packet
                    │
                    ├── On launch: checkdll.cpp reads all loaded DLLs
                    │   → computes combined allChecksum (src/client/checkdll.cpp:90)
                    │   → sends as CLSafe code
                    │
                    └── Server (OnSever.cpp): compares vs *CONNECT_CLIENT_CODE
                        and vs *CLSAFE_CODE
                        → kick if mismatch (if *DISCONNECT_CLIENT_BADCODE / *DISCONNECT_CLSAFE_CODE set)
```

---

## 16. Non-Obvious Conventions & Gotchas

1. **`npkcrypt.lib` is always linked** regardless of whether keyboard encryption
   is actually activated in game code. Removing it from `AdditionalDependencies`
   would break the build even in the default English build where `CKeyCrypt` is
   never constructed. This is because `src/platform/security/npkcrypt.h` declares functions with
   `extern "C" __declspec(dllimport)` — the linker picks up the import records
   at link time.

2. **The `_W_SERVER` define is the sole client/server split.** npkcrypt.dll and
   npkpdb.dll ship to *both* `bin/Client/` and `bin/Server/`, even though the
   keyboard encryption is only useful on the client. The server copy exists for
   completeness / historical reasons; no server code calls `NPKOpenDriver`.

3. **hotuk_server.ini is read twice**: once from `src/app/WinMain.cpp:388` (early
   startup) and once from `src/server/OnSever.cpp:1421` (server init). The
   second call re-initialises `rsServerConfig` cleanly.

4. **`bin/copyServer.bat` is idempotent but non-incremental**: once
   `Server/char/` exists it is never re-synced. To update server-side model
   files, the `Server/char/` and `Server/field/` directories must be deleted
   manually first.

5. **XignCode path is relative to server EXE**: `ZSWAVE_Initialize(buf)` where
   `buf = <exe_dir>\Xigncode\`. If the server binary is moved, the XignCode
   DLL directory must move with it. The `Xigncode/` tree in the repo IS the
   development copy; the deployment copy must be manually created at
   `bin/Server/Xigncode/` before running `ServerRelease.exe`. Confirmed deployment gap.

6. **XignCode is enabled server-side (`_XIGNCODE_SERVER`) but not client-side
   (`_XIGNCODE_CLIENT`) in the committed tree.** The client never sends
   `smTRANSCODE_XIGNCODE_START`, so `dwClientReady` is always `FALSE` and the
   server's challenge loop never fires. No disconnects occur. XignCode is
   effectively a no-op despite being compiled in.

7. **Two XignCode SDK directories exist** (`_Xigncode/` and `Xigncode/`). The
   older `_Xigncode/` has different API (`ZSWAVE_WaitForStop`,
   `Z_SCAN_TYPE_TEST_CLIENT_INTEGRITY=4`, `BOOL` return types). The newer
   `Xigncode/` (actually compiled) uses `xbool` types and
   `Z_SCAN_TYPE_XIGN_VALID_CHECK=3`. Do not confuse them.

8. **The `XTRAP_CONFIG_ARG` strings are region-locked hex blobs.** They encode
   the XTrap license key / configuration for each region. Using the wrong region's
   config string with the wrong binary will cause XTrap init to fail. These
   strings are currently inside a `/* ... */` comment block and have no effect.

9. **`bin/Tools/HashGen.exe` generates checksums for a specific build.** Every
   time `game.exe` is rebuilt, new checksums must be generated and placed in
   `hotuk_server.ini` via `*CONNECT_CLIENT_CODE`. Failure to do this means all
   clients will be kicked if `*DISCONNECT_CLIENT_BADCODE` is set. In the repo's
   sample config, both `*CONNECT_CLIENT_CODE` and `*DISCONNECT_CLIENT_BADCODE`
   are commented out, disabling checksum enforcement.

10. **nSprite (`Library/nsprite.lib`, `Library/nsprtsvr.lib`)** is an NHN
    anti-bot time-played reporting library. It was used in the Chinese service
    (`#ifdef _LANGUAGE_CHINESE`) to report play time to the government time-limit
    system. The `#define _nSPRITE` directive is commented out in `src/client/cracker.cpp`
    and `src/server/DllServer.cpp`, so it is fully disabled.

11. **`ohZipLib.lib` is an always-linked library** (not conditional): `#pragma
    comment(lib, "Library\\ohZipLib.lib")` appears in `src/WinInt/WinIntThread.h`
    which is included unconditionally from `src/network/dispatch/netplay.cpp`, `src/app/WinMain.cpp`,
    and `src/game/world/playsub.cpp`. It is used to decompress voice WAV files downloaded
    over HTTP into `SaveData\TalkWav\`.

12. **XTrap server guard define is `_xTrap_GUARD` (lowercase x)**, not
    `_XTRAP_GUARD_4_SERVER`. These are two different macros and the source at
    `src/server/OnSever.cpp:20810` uses the lowercase variant.

13. **`npkpdb.dll` is the nProtect Program Database module** (resolved from binary exports).
    Its three exports — `NPKPDBCreateExpPrgDb`, `NPKPDBCloseExpPrgDb`, `NPKPDBIsExpProgram` —
    indicate it maintains a list of programs that the npkcrypt kernel-mode keyboard-protection
    driver treats as excluded or allowed. String table references to `SCHKCORE.DLL`, `BCCORE.DLL`,
    `EXCEL`, and `WINWORD` are known-safe process names. The DLL is loaded by the kernel driver
    itself; no game source file references it directly.

14. **`XPatchIC_mt.lib` is the XTrap Patch Interface Core library** (resolved from embedded
    `.obj` paths: `C:\XTrapPjt\X-Trap_Vista\XPatch\XPatchIC_B5000002\XPatchIC.cpp`, etc.).
    It implements `XPatchStart()` to download updated XTrap security modules at game launch.
    This code path is not activated in the current tree — `XTrapSrcD5` does not call
    `XPatchStart()`, and there is no `#pragma comment` linking `XPatchIC_mt.lib` from `src/`
    or `XTrapSrcD5/`. Effectively orphaned artifact from an older XTrap integration.

---

## Cross-References

- [docs/systems/anticheat-and-security.md](../systems/anticheat-and-security.md) —
  full in-game anti-cheat logic (crack-window scanning, function-checksum protocol,
  HackTrap, damage-anomaly detection, `cracker.cpp`, `checkdll.cpp`, `ClientFuncPos.cpp`)
- [docs/architecture/01-build-and-project-structure.md](../architecture/01-build-and-project-structure.md) —
  VS solution configurations, preprocessor defines, library paths
- [docs/architecture/02-client-server-split.md](../architecture/02-client-server-split.md) —
  `_W_SERVER` split, `language.h` defines, `NetType.h`
- [docs/networking/protocol-packets.md](../networking/protocol-packets.md) —
  packet structs, transcodes including `smTRANSCODE_GAMEGUARD_AUTH`,
  `smTRANSCODE_XIGNCODE_PACKET`, `smTRANSCODE_XIGNCODE_START`
- [docs/networking/server-architecture.md](../networking/server-architecture.md) —
  server startup, ODBC, game loop
- [docs/web/webserver-billing.md](../web/webserver-billing.md) —
  clan PHP endpoints, billing integration
- [docs/data/ini-and-config.md](../data/ini-and-config.md) —
  `hotuk_server.ini` / `hotuk.ini` full parser reference
