# Anti-cheat & Security

The active client/server source has no proprietary XTrap, XignCode,
nProtect/GameGuard or nSprite integration, nor the obsolete window/module
scanners. Authoritative server validation of packets, character state, inventory,
trade and damage remains; names such as `HackTrap` and `RecordHackLogFile` also
refer to these active checks. Existing packet numbers are not reused.

The sections below describe the historical imported implementation, including
components that are not part of the active source or build.

## Purpose

Priston Tale (Classic) layers several independent anti-cheat / anti-tamper
mechanisms. They split into two broad groups:

1. **Third-party commercial protections** integrated through proprietary headers
   and import libs that are **not present in this source tree** (only the
   wrapper calls and `#pragma comment(lib,...)` references remain):
   nProtect GameGuard (+ its CSAuth challenge/response), XignCode (zwave SDK),
   XTrap (D5), and the npkcrypt keyboard-encryption driver.
2. **In-house checks compiled directly into game.exe / ServerRelease.exe**:
   crack-window scanning (`cracker.cpp`), loaded-module / DLL checksums
   (`checkdll.cpp`, `cracker.cpp`), a server-driven **client code-integrity
   checksum protocol** (`Server/ClientFuncPos.cpp` + `netplay.cpp`), the
   `HackTrap` field-NPC validation (`Server/HackTrap.h`), packet-flood and
   speed/damage anomaly detection in the server, the profanity / bad-ID filter
   (`CurseFilter.cpp`), a Win32 crash mini-dump writer (`mini_dump.cpp`), and a
   hardcoded crack-process name list.

Almost every detection path funnels into one of two server actions:
`RecordHackLogFile()` (append a line with a numeric reason code to the daily
hack log) and/or scheduling `dwHopeDisconnectTime` (or `dwTime_Disconnect`) to
kick the client.

> **IMPORTANT FORK CAVEAT:** This is a leaked/reconstructed tree. The
> `_npGAME_GUARD`, `_npGAME_GUARD_AUTH`, `_XIGNCODE_CLIENT/_SERVER`,
> `_XTRAP_GUARD_4_CLIENT/_SERVER` (derived from `_XTRAP_GUARD_4_` in smPacket.h),
> `_nSPRITE` and `_CHECK_MESH` defines are **off** in the normal build, so most
> third-party hooks compile out. The self-checksum core in `Check_CodeSafe` has
> been deliberately **neutered** (see `DRZ_EDIT` comments, `playsub.cpp:279`) by
> hardcoding the result, so the code-integrity comparison still runs but compares
> against a constant. The **live** integrity check in this fork is therefore the
> server-driven function-checksum protocol (§5), not the local self-checksum.

### Verification status of this document

Every `file:line` reference, struct field, transcode value, reason code, and
function signature below was spot-checked against the source on the last
revision. Source files under `bin/`, `src/`, and `src/Server/` are **EUC-KR**
(Korean) encoded; grep over them needs `LC_ALL=C` / binary mode to behave.

---

## Key files

| Path | Role |
|------|------|
| `src/client/cracker.cpp` / `src/client/cracker.h` | Crack-window enumeration, foreground-focus check, EXE/module checksums, GameGuard wrapper (`Start_/Check_/Remove_nProtect`, `npAuth`, `npSetUserID`), GameGuard callback `NPGameMonCallback`. |
| `src/client/checkdll.cpp` | Alternate full module-list checksum (`GetProcessModule`) + descending sort `arrange`. Standalone helper; **no caller in tree** (see §11). |
| `src/assets/models/checkname.h` | Character/ID name validation against per-hash `.txt` blocklists (`c_CheckName`, `c_GetUserCode`, `c_GetFilePath`). Header-only; **included only by `record.cpp`** but the `c_*` functions are never called (orphaned variant of `record.cpp`'s own `GetUserCode`). |
| `src/game/social/chat/CurseFilter.cpp` / `.h` | Profanity filter for chat (`IsCurse`/`ConvertString`) and bad-ID filter for Taiwan (`IsCurseID`/`BadTaiwanID`). Loads XOR-obfuscated word lists `*.cht`. |
| `src/platform/windows/diagnostics/mini_dump.cpp` / `.h` | `SetUnhandledExceptionFilter` crash handler that writes a `.dmp` via `DBGHELP.DLL!MiniDumpWriteDump`, then `TerminateProcess`. Server-only build (`_W_SERVER`). |
| `src/server/HackTrap.h` | `rsHackTrap_FieldNPC[]` table: per field index, the bitmask of NPC functions that are legitimately available there. |
| `src/server/ClientFuncPos.cpp` / `.h` | Server side of the **client function-checksum integrity protocol**: stores per-client-version expected checksums, ships an x86 checksum shellcode to the client, and compares results. |
| `src/platform/security/npkcrypt.h` | Import declarations for nProtect's npkcrypt **keyboard-encryption / anti-keylogger driver** (`NPKOpenDriver`, `NPKSetKbdLock`, ...). Header only; no consumer in `src/` (see §12). |
| `nprotect/PT_KeyCrypt.cpp` / `.h` | `CKeyCrypt` RAII wrapper around the npkcrypt driver (`OnLoadKeyCrypt`, `OnExitKeyCrypt`, `OnRegisterwindow`). No consumer in `src/` (see §12). |
| `nprotect/npfgmsdk.h` | `EnterProtect` / `ReleaseProtect` / `nPFindSICE` function-pointer typedefs for `npfgmNT.dll` / `npfgm9x.dll`. Used by the legacy `nP` class (§2 non-GameGuard path). |
| `nprotect/rc4.cpp` / `.h` | Standalone RC4 implementation (`RC4_set_key`, `RC4`). Included in the nprotect SDK sample but **not linked or called** from `src/`. |
| `src/network/dispatch/netplay.cpp` | Client side: crack scanning hooks, GameGuard auth reply, function-checksum reply, XignCode probe, `SendHackTrapToServer`, `WinFocusCrack` poll. |
| `src/server/OnSever.cpp` | Server side: all security packet handlers, GameGuard CSAuth challenge issuance, HackTrap validation, packet-flood / damage-anomaly detection, `RecordHackLogFile`, XignCode verify. |
| `src/app/WinMain.cpp` | Boot-time init: `Mini_Dump` instance, XTrap launcher/start, XignCode `ZCWAVE_SysEnter`, curse-list loading, `Check_nProtect`, `CheckCrackProcess`. |
| `src/app/playmain.cpp` | Main-loop periodic calls (`CheckDLL_Module`, `Ptect_GetAttackCount`). |
| `src/game/world/playsub.cpp` | `Check_CodeSafe` / `Check_CodeSafe2` self-checksum (neutered in this fork). |
| `src/game/world/playsub.h` | `sinNPC_*` flag definitions (`sinNPC_SHOP`, `sinNPC_MIX`, etc.) used by HackTrap. |
| `src/network/protocol/smPacket.h` | Packet structs + transcodes: `npGAME_GUARD_AUTH_INFO`, `XIGNCODE_PACKET`, `TRANS_FIND_CRACKER`, `rsPLAYINFO` security fields, `CCSAuth csa`. |
| `bin/Client/image/Curse.cht`, `thaicurse.cht`, etc. | XOR-obfuscated profanity/bad-ID word lists loaded by `CurseFilter`. |

Cross-link: the wire codes and packet-encryption referenced here are documented
in [networking/protocol-packets.md](../networking/protocol-packets.md).

---

## 1. Crack-window & process scanning (`cracker.cpp`)

### Hardcoded process blocklist
`cracker.cpp:238-247` — names are offset-obfuscated by `CR_NAME = -9`
(`cracker.cpp:236`):

```c
#define CR_NAME -9
char CrackProcess[][16] = {
    { 'a'+CR_NAME, ... } ,   // "artmoney"
    { 'p'+CR_NAME, ... } ,   // "patch"
    { 0,0 }
};
char MyProcess[16] = { '.'+CR_NAME,'e'+CR_NAME,'x'+CR_NAME,'e'+CR_NAME,0 }; // ".exe"
```

- `CheckProcess(name)` (`cracker.cpp:250`) lowercases, adds `CR_NAME`, and
  `strstr`-matches against the obfuscated `CrackProcess` table (decodes to
  *artmoney*, *patch*).
- `CheckMyProcess(name)` (`cracker.cpp:273`) de-obfuscates `MyProcess`
  (`".exe"`) into `MyProcessName` — it ignores its argument and always
  `return TRUE`.
- `CheckCrackProcess(Flag)` (`cracker.cpp:295`) — main entry; the
  `CreateToolhelp32Snapshot` process enumeration is **commented out**. It
  always calls `CheckMyProcess("game.exe")`; when `Flag!=0` it calls
  `MyEnumModule98()` which computes `dwExeCheckSum` from game.exe on disk. Called
  from `Winmain.cpp:3313` (`CheckCrackProcess(TRUE)`) and `Winmain.cpp:3337`
  (`CheckCrackProcess()`); a non-zero return sets `quit = 1`. **In practice it
  always returns 0** (`FindFlag` stays 0), so this path no longer kicks.

### EXE checksum (`MyEnumModule98`, `cracker.cpp:340`)
Finds the loaded `game.exe` module path, reads the file from disk, and folds
DWORDs `[0x1000 .. (size-0x8000)/4)` into `dwExeCheckSum`
(`cracker.cpp:396-402`):

```c
dCnt = (FileLength-0x8000)/4;           // cracker.cpp:396-397
for( cnt=0x1000; cnt<dCnt; cnt++ ) {    // cracker.cpp:399
    dwExeCheckSum += szFileBuff[cnt]|(cnt*cnt*szFileBuff[cnt]);
    dwExeCheckSum += (szFileBuff[cnt]>>16)+(szFileBuff[cnt]<<16);
}
```

Result exported via globals `dwExeCheckSum` / `szProcessPath`
(`cracker.cpp:15-16`, declared `cracker.h:2-3`). **Magic offsets:** skips first
`0x1000` DWORDs and last `0x8000` bytes (PE header + tail). If the result is 0
it is set to 1 (`cracker.cpp:403`).

### Window-title / class enumeration
- `EnumWndProc` (`cracker.cpp:28-92`) — hardcoded Korean window-name/class pairs
  (classes `#3277`, `TWME1`, `#2770`) flagging known hack tools and a
  "Game Mas"/"GameHack" window. `FindCracker()` (`cracker.cpp:95`) enumerates
  all top-level windows and returns the matched title in `szFindCrackName`.
- `FindCracker(TRANS_FIND_CRACKER*)` (`cracker.cpp:163`) — the **server-driven**
  variant: the server ships a list of (`szName1`,`szName2`,`szClass`) substrings;
  `EnumFindCrackWndProc` (`cracker.cpp:110`) lowercases and substring-matches.
  `FindCrackCont()` (`cracker.cpp:185`) re-runs the last list (guarded by
  `TransFindCracker.code==smTRANSCODE_FINDCRACK`).
- `WinFocusCrack()` (`cracker.cpp:206`) — returns the foreground HWND if a
  non-game window has held focus for >5000 ms (`dwTime_CrackFocus+5000`).
  Resets `hWnd_CrackFocus=0` whenever the game window is foreground again.
  Polled by the client main loop at `netplay.cpp:6436` (gated by
  `(PlayCounter&0x1FF)==0 && !smConfig.DebugMode` and language exclusions for
  Chinese, Vietnam, Philippines, English builds), then `SendCrackWindow(hWnd)`
  (`netplay.cpp:6440` → defined `netplay.cpp:7850`) is sent.

### `GetModuleCheckSum(szModule)` (`cracker.cpp:412`)
Snapshots loaded modules, finds the named module, and sums
`base[cnt]*(cnt&0xFFFF)` over its image (`cracker.cpp:452-453`). Referenced
(commented out) in `playmain.cpp:3069` to checksum `wsock32.dll`.

### `CheckDLL_Module()` (`cracker.cpp:467`)
Detects a **fake/hooked `wsock32.dll`**: enumerates modules, compares the loaded
`wsock32.dll` full path against `%SystemDirectory%\wsock32.dll`. If a
`wsock32.dll` is loaded from outside system32 (`FindFlag[1]>0`), it XOR-obfuscates
the path (`szMessage[cnt] ^= (cnt*0x15)`, `cracker.cpp:525`) and sends
`smTRANSCODE_MODULE_WARNIG` via a `TRANS_CHATMESSAGE` (`cracker.cpp:536-540`).
Returns TRUE only when exactly one system32 wsock32 and no foreign one is found.
Called from `playmain.cpp:1994`.

---

## 2. nProtect GameGuard (`_npGAME_GUARD`, `cracker.cpp:566+`)

When `_npGAME_GUARD` is defined, `cracker.cpp` links `nprotect\NPGameLib.lib`
(or `nprotect\OLD\` for Thai, `cracker.cpp:568-577`) and instantiates a global
`CNPGameLib npgl("<product>")` where the product string varies by `_LANGUAGE_*`
(`PristonTale`, `PristonTaleTest`, `PristonTaleEng`, `PristonTaleMoriah`,
`PristonTalePH`, `PristonTaleTA`; see `cracker.cpp:579-624`). When `_npGAME_GUARD`
is NOT defined, it falls back to a legacy `nP nProtect` object from
`..\nProtect\nprotect.h` (`cracker.cpp:632-633`).

Wrapper functions (all no-op unless built with a protection define), declared in
`cracker.h:22-37`:

| Function | Location | Behavior |
|----------|----------|----------|
| `Start_nProtect(deMode)` | `cracker.cpp:639` | Sets debug flag `CrDebug`; if `_npGAME_GUARD` and `!CrDebug`, `npgl.Init()` and on failure builds an advice URL (`SetQuitURL_GameGuard`) and returns FALSE. Called at boot. Also calls `InitNSprite()` when `_nSPRITE`. |
| `SetHwnd_nProtect(hWnd)` | `cracker.cpp:759` | `npgl.SetHwnd` (skipped for Thai). |
| `Check_nProtectDLL()` | `cracker.cpp:770` | Legacy `nProtect.NProtectCheck()` (only when `_npGAME_GUARD` NOT defined). |
| `Remove_nProtect()` | `cracker.cpp:786` | Legacy path: `nProtect.NProtectFree()`, posts `WM_NPROTECT_FORCEEXIT` to the `WWW.NPROTECT.COM` window. Sets `CrDebug=TRUE`. Guarded by `DisconnectServerCode!=4`. |
| `Check_nProtect()` | `cracker.cpp:804` | Under `_npGAME_GUARD`: `npgl.Check()`; on non-`NPGAMEMON_SUCCESS` sets quit URL + returns FALSE. Without it: calls `nProtect.findNPMON()`. Also (when `_nSPRITE`) periodically sends `smTRANSCODE_NSPRITE` version pings (`cracker.cpp:819-834`). Called from `Winmain.cpp:3077`. |
| `npSetUserID(szID)` | `cracker.cpp:856` | `SendUserIDToGameMon` — tells GameGuard the account. Called `Winmain.cpp:3073`. |
| `npAuth(dwAuthValue)` | `cracker.cpp:864` | `npgl.Auth(dwAuthValue)` — answers a CSAuth challenge. Called on the client at `netplay.cpp:3618` when receiving `smTRANSCODE_GAMEGUARD_AUTH`. |

**GameGuard message constants** (`cracker.h:40-52`): `WM_NPROTECT_FORCEEXIT`
(WM_USER+10010), `WM_NPROTECT_EXIT_TWO` (+10001), `WM_NPROTECT_SPEEDHACK`
(+10011), `WM_NPROTECT_SH_ERROR` (+10012), `WM_NPROTECT_SOFTICE` (+10111).

**`NPGameMonCallback(dwMsg, dwArg)` (`cracker.cpp:928`)** — GameGuard event
callback. On `COMM_ERROR/COMM_CLOSE`, `INIT_ERROR`, `SPEEDHACK`,
`GAMEHACK_DETECT`, `GAMEHACK_DOUBT` it sets `DisconnectServerCode = 4`, records a
debug log (`Utils_Log`), sets `DisconnectFlag = GetCurrentTime()`, builds the
advice URL, sets `quit = 1`, and **returns `false`** (force terminate). On
`CHECK_CSAUTH` (`cracker.cpp:984-995`) it forwards `dwArg` to the server as
`smTRANSCODE_GAMEGUARD_AUTH`. `GAMEHACK_KILLED` returns `true` (continue).

`SetQuitURL_GameGuard(dwMsg)` (`cracker.cpp:880`) writes
`http://info.pristontale.com/nP_Msg/advice.php?id=<id>&msg=<code>&lang=<n>` into
`szExitInfo_URL`. `LangMode`: 100=Korean, 102=Japanese, 103=Taiwan,
104=English/Chinese/Brazil/Argentina/Vietnam, 105=Thai (`cracker.cpp:885-912`).

### Server-side CSAuth challenge/response (`_npGAME_GUARD_AUTH`)
`smPacket.h:9-11` links `nProtect\CSAuth.lib`; `rsPLAYINFO` carries
`CCSAuth csa` (`smPacket.h:1621`) and `npGAME_GUARD_AUTH_INFO npGameGuard`
(`smPacket.h:1622`). Both are inside `#ifdef _npGAME_GUARD_AUTH`.

`npGAME_GUARD_AUTH_INFO` (`smPacket.h:953-958`):

| Field | Type | Meaning |
|-------|------|---------|
| `Auth_Value` | DWORD | Last challenge value sent to the client. |
| `Auth_Time` | DWORD | Next scheduled re-check time (compared against `dwPlayServTime`). |
| `Auth_Count` | DWORD | Total challenge count for this session. |
| `Auth_Retry` | DWORD | Remaining retries (set to 4 when issuing); per Korean comment, must succeed within ~60 s. |

Periodic issuance (`OnSever.cpp:10491-10531`, gated `_npGAME_GUARD_AUTH` +
`rsServerConfig.GameGuard_Auth` + `szID[0]` + `npGameGuard.Auth_Time<dwPlayServTime`):
- If `Auth_Retry==0`: check `csa.IsAuth()`. If **not** authenticated, log reason
  **8710** (`OnSever.cpp:10498`) and set `dwHopeDisconnectTime = +10 s`
  (`:10503`). Otherwise send `smTRANSCODE_GAMEGUARD_AUTH` with
  `csa.GetAuthDword()` (`:10508`), arm `Auth_Retry=4` (`:10513`), store
  `Auth_Value`, increment `Auth_Count`.
- If `Auth_Retry>0`: resend the previous `Auth_Value` and decrement `Auth_Retry`
  (`OnSever.cpp:10519-10527`).
- Either way `Auth_Time = dwPlayServTime + 40*1000` (`:10530`).

Response handling (`OnSever.cpp:25207-25221`): on `smTRANSCODE_GAMEGUARD_AUTH`
from a client, `csa.CheckAuthDword(WParam)`; on FALSE log reason **8700**
(`:25211`) and schedule disconnect `+10 s` (`:25216`). Re-check is then deferred
by `GameGuard_Auth*(60*1000*3)` ms and `Auth_Retry` reset to 0 (`:25219-25220`).

---

## 3. XignCode (`_XIGNCODE_CLIENT` / `_XIGNCODE_SERVER`)

Client uses the zwave SDK (`Xigncode\Client\zwave_sdk_client.h`,
`Winmain.cpp:72-74`), with `ZCWAVE_*` functions. Server uses `ZSWAVE_*`. Packets:

`XIGNCODE_PACKET` (`smPacket.h:999-1003`): `{ int size; int code; BYTE data[512]; }`
(`PACKET_SIZE` = 512, `smPacket.h:995`).
`XIGNCODE_TempData` (`smPacket.h:1005-1013`) holds per-player scan state:
`m_type`, `m_ceComplete`, `dwWaitTime_NC`, `dwWaitTime_CE`, `dwClientReady`,
`xigncode_handle`, `m_pcount`. In `rsPLAYINFO` the instance field is named
`Xigncode_tempdata` (under `#ifdef _XIGNCODE_SERVER`, `smPacket.h:1636`). Transcodes:
`smTRANSCODE_XIGNCODE_PACKET = 0x48470400`,
`smTRANSCODE_XIGNCODE_START = 0x48470500` (`smPacket.h:1016-1017`).

**Client flow:**
- Boot: `ZCWAVE_SysEnter("_97cpcxcIB3A", "Xigncode", ZSOPT_USESYSGUARD)`
  (`Winmain.cpp:605`); on failure `quit=1`.
- After entering game: `Xigncode_Client_Start()` (`Winmain.cpp:3188` →
  `netplay.cpp:12807`) sends `smTRANSCODE_XIGNCODE_START` (WParam=TRUE).
- `Xigncode_Client_Recv()` (`netplay.cpp:12826`, dispatched `netplay.cpp:4289`)
  calls `ZCWAVE_Probe` on a server scan request and replies with
  `smTRANSCODE_XIGNCODE_PACKET`.
- Shutdown: `ZCWAVE_Cleanup(); ZCWAVE_SysExit();` (`Winmain.cpp:3231-3232`).

**Server flow** (`OnSever.cpp`, `_XIGNCODE_SERVER`):
- `ZSWAVE_Initialize(buf)` at startup (`OnSever.cpp:11053`, where `buf` is the
  exe dir + `\Xigncode\`).
- On `XIGNCODE_START` (`OnSever.cpp:25847`) it stores `dwClientReady`
  (`:25849`). The active polling code sends scans via
  `rsXignCode_selected_code_SendPacket(&rsPlayInfo[cnt])` (`:10546`) when
  `Xigncode_tempdata.dwClientReady == TRUE`.
- On `XIGNCODE_PACKET` (`OnSever.cpp:25853`) it calls
  `rsXignCode_resultCode_Verify` (`OnSever.cpp:36265`): `ZSWAVE_Verify` first,
  and on failure `ZSWAVE_VerifyEx` to get a result code:

| Result | Action (`OnSever.cpp:36273-36302`) |
|--------|--------|
| `Z_RTN_NONCLIENT` | log **8930**, `dwHopeDisconnectTime = +5000` (`:36276-36277`) |
| `Z_RTN_BLACK_CODE` | log **8930**, `dwHopeDisconnectTime = +5000` (`:36281-36282`) |
| `Z_RTN_SUSPICIOUS` / `Z_RTN_USERDEFINED` | logging **commented out** (ignored) (`:36287-36292`) |
| `Z_RTN_RESEND` | clear `m_ceComplete`, log **8930** (`:36295-36297`) |
| default (`Z_RTN_ERROR`) | no action |

After verifying, the handle is always closed via `ZSWAVE_Close` (`:36306`).
`rsXignCode_recordLog` (`OnSever.cpp:36313`) maps the result to a textual name
(`Z_RTN_*`) and appends it + the report string to the hack log.

> **NOTE ON ACTIVE CODE:** `rsXignCode_selected_code_SendPacket` at
> `OnSever.cpp:36389` is the **active** implementation (single parameter, reads
> `m_type` from `Xigncode_tempdata`). An earlier version at `OnSever.cpp:36338`
> with different scan-type logic is inside a `/* ... */` block comment and is
> inactive.

---

## 4. XTrap D5 (`_XTRAP_GUARD_4_CLIENT` / `_XTRAP_GUARD_4_SERVER`)

The define `_XTRAP_GUARD_4_` in `smPacket.h:1063` auto-sets
`_XTRAP_GUARD_4_SERVER` (under `_W_SERVER`) or `_XTRAP_GUARD_4_CLIENT`
(client build). Headers/libs: `XTrapSrcD5\Launcher` (Vietnam only),
`\Client`, `\ClientExt` (`Winmain.cpp:50-69`). Calls (all `#ifdef`-gated, libs absent from tree):

- `XTrap_L_Patch(XTRAP_CONFIG_ARG, NULL, 60)` — launcher/auto-patch
  (`Winmain.cpp:369`, `_LANGUAGE_VEITNAM` only).
- `XTrap_C_Start(XTRAP_CONFIG_ARG,NULL)` + `XTrap_CE1_Func10_Init()` — start
  client engine + heap guard (`Winmain.cpp:426-427`).
- `XTrap_C_KeepAlive()` (`Winmain.cpp:611`).
- `XTrap_C_SetUserInfo(UserAccount, szConnServerName, charName, "class name", 1)`
  (`Winmain.cpp:3097`).
- `XTrap_CE1_Func11/12/13_Protect/Free(&sinChar, sizeof(sinChar))` — wraps the
  current character struct in XTrap's protected-memory region around the
  rotation-select code (`Winmain.cpp:3183, 3204-3205`, also `:3268, 3274-3275`).

Server side (`_XTRAP_GUARD_4_SERVER`): `rsPLAYINFO.XTrapCS_Session_Buf`
(`smPacket.h:1631`) and periodic `rsXTrap_SeedKey(&rsPlayInfo[cnt])` when
`XTrapCS_Session_Buf.dwTime` elapses (`OnSever.cpp:10534-10538`).

---

## 5. Client code-integrity checksum protocol (in-house, ACTIVE)

This is the most elaborate in-house mechanism and runs over the normal game
socket. The **server makes the client compute a checksum of selected code
functions and verifies it against a per-version baseline.**

### Baseline registration (client → server, once per version)
`SendClientFuncPos()` (`netplay.cpp:9923`) builds a `TRANS_CLIENT_FUNPOS`
(`smTRANSCODE_CLIENT_FUNCPOS`, set at `netplay.cpp:9932`) from the static table
`dwFuncList[][2]` (`netplay.cpp:9905-9917`). Each entry is
`{ (DWORD)func<<1 , length }` for a sensitive function:

| Index | Function | Length | Notes |
|-------|----------|--------|-------|
| 0 | `funcCheckMemSum` | 512 | the checksum routine itself |
| 1 | `Check_PlaySubReleaseFunc` | 512 | |
| 2 | `PlayPat3D` | 2048 | |
| 3 | `Check_CodeSafe` | 1024 | |
| 4 | `AddExp` | 512 | EXP grant |
| 5 | `sinSetLife` | 512 | HP set |
| 6 | `NetWorkPlay` | 2800 | |
| 7 | `E_Shield_BlockRate` | `(Meteo_UseMana-E_Shield_BlockRate)+10` | a skill-table range |
| 8 | `Code_VRamBuffOpen` | 3600 | |

> **GOTCHA:** addresses are stored **shifted left by 1** (`<<1`) as light
> obfuscation; the client `>>1` shifts them back before use
> (`netplay.cpp:9937-9939, 9948`), and the server stores them already
> right-shifted. `dwFUNC_VALUE_MAX` bounds the loop (`netplay.cpp:9946`).

`funcCheckMemSum(funcPtr,count)` (`netplay.cpp:9868`) folds
`mem[cnt]*xcnt` where `xcnt` is a running accumulator (`xcnt += cnt`):

```c
dwSum = 0; xcnt = 1;
for( cnt=0; cnt<count; cnt++ ) {        // netplay.cpp:9881
    xcnt += cnt;
    dwSum += lpGetPrtectPoint[cnt]*xcnt;
}
```

Server: `rsRecvClientFuncPos()` (`ClientFuncPos.cpp:63`) persists the table to
`FuncBox\<version>.dat` and registers it via `rsAddClientFuncPos`
(`ClientFuncPos.cpp:84`) into `ClientFuncPos[8]` (`CLIENT_FUNC_POS_MAX=8`,
`ClientFuncPos.cpp:39`, keyed by `ClientVersion`).
`rsResetClientFuncPos()` (`ClientFuncPos.cpp:128`) reloads `FuncBox\*.dat` on
boot, **keeping only** versions `>= rsServerConfig.LimitVersion`
(`ClientFuncPos.cpp:153`). Handled (recv) at `OnSever.cpp:24909` (dispatched by
`smTRANSCODE_CLIENT_FUNCPOS`); called at boot from `OnSever.cpp:1447` /
`:11155`.

### Live challenge (server → client → server)
The server periodically picks a function and asks the client to recompute it.
`rsCheckClientFuncMem()` (`ClientFuncPos.cpp:295`) alternates on
`(ClientFunChk1_Count & 1)`:
- even → `rsSendFuncMemToClient2()` (`ClientFuncPos.cpp:250`): uses the **last**
  function in the table, sends with size = `300 + rand()%80` and code
  `smTRANSCODE_FUNCTION_MEM2`.
- odd → `rsSendFuncMemToClient()` (`ClientFuncPos.cpp:213`): uses a **random**
  function, sends with size = `300` and code `smTRANSCODE_FUNCTION_MEM`.

Both ship a `TRANS_FUNC_MEMORY` packet whose `szData` contains
**`BCode_funcCheckMemSum[]`** — a ~200-byte block of raw x86 machine code
(`ClientFuncPos.cpp:193-206`, only populated under `_W_SERVER`; on the client
build it is `{0,0}`, `ClientFuncPos.cpp:209`). `Param[0]=dwFunc`,
`Param[1]=dwLen`.

**Two client receive paths:**

**Path 1 — `smTRANSCODE_FUNCTION_MEM`:** dispatched at `netplay.cpp:3563` →
`RecvMemFuncData(...)` (`netplay.cpp:9966`). **Casts the received shellcode to a
function pointer and executes it** (`netplay.cpp:9970-9974`):
```c
fnChkMem = (LPFN_CheckMem)((void *)TransFuncMem->szData);
fnChkMem( TransFuncMem , &smTransCommand );   // runs server-supplied x86
```
The shellcode fills `smTransCommand.code = smTRANSCODE_FUNCTON_RESULT`
(misspelling preserved from source) and the client sends it back.

**Path 2 — `smTRANSCODE_FUNCTION_MEM2`:** dispatched at `netplay.cpp:3391` →
`RecvMemFuncData2(...)` (`netplay.cpp:999`). Also executes the shellcode via
`fnChkMem2`, but then **overrides** `smTransCommand.code` to
`smTRANSCODE_FUNCTION_MEM2` (`netplay.cpp:1011`) before sending. Also
`ZeroMemory`s the incoming `TransFuncMem` buffer after execution (`netplay.cpp:1007`).

> **SECURITY NOTE:** running attacker-controllable bytes as code is intentional
> here (the bytes come from the trusted server), but security depends entirely on
> the channel; see protocol-packets.md for `smTRANSCODE_ENCODE_PACKET` /
> `DecodePacket` wrapping these.

Server compares via `rsCompClientFuncMem(dwFunc,dwChkSum)`
(`ClientFuncPos.cpp:319`) — path 1; or `rsCompClientFuncMem2(dwFuncCode)`
(`ClientFuncPos.cpp:367`) — path 2, where `dwFuncCode` is low-16-bit packed
`(func&0xFFFF)|(chk<<16)`. On mismatch both call
`rsSendGameServer_FuncError(lpPlayInfo,1,0)` (`ClientFuncPos.cpp:167` →
`smTRANSCODE_FUNCERROR`) and set `dwFuncChkErrorFlag`. **Admin sessions**
(`AdminMode`) are exempt (`ClientFuncPos.cpp:338, 352, 402, 410`).
Success/fail counters (`FuncChkSucessCount1/2`, `FuncChkFailCount1/2`) are
tracked in `rsPLAYINFO`.

### Local self-checksum `Check_CodeSafe` (NEUTERED)
`Check_CodeSafe(dwStartFunc)` (`playsub.cpp:185`) originally walked the function
prologue jump table (`JmpCode`) and summed the code segment. In this fork the
walk is commented out and the result is **hardcoded** (`dwCode = 1697348954;`,
`playsub.cpp:279`, marked `//DRZ_EDIT (manuelly set dwCode for prevent crashing)`).
It still time-mixes the value (`FnCode = dwCode ^ ((dwFuncChkTime<<16)|(dwFuncChkTime&0xFFFF))`,
`playsub.cpp:282`) and stores it to VRAM via `Code_VramSave` (`playsub.cpp:288`)
for later comparison. `Check_CodeSafe2()` (`playsub.cpp:297`) continues the
incremental sum; its callers in `playmain.cpp:2738, 3147` are **commented out**
with `//DRZ_EDIT`.
`Check_CodeSafe` is called at `Winmain.cpp:3031` (`(DWORD)GameInit`) and
`Winmain.cpp:3091` (`(DWORD)CloseD3d`).

`rsPLAYINFO` integrity fields (`smPacket.h`):

| Field | Line | Meaning |
|-------|------|---------|
| `dwClientFuncChk_1` | `1297` | pending challenge #1 function addr |
| `dwClientFuncChk_2` | `1298` | pending challenge #2 function addr |
| `FuncChkFailCount1` | `1299` | failed checksum count (path 1) |
| `FuncChkFailCount2` | `1300` | failed checksum count (path 2) |
| `FuncChkSucessCount1` | `1301` | success count (path 1) |
| `FuncChkSucessCount2` | `1302` | success count (path 2) |
| `dwFuncChkErrorFlag` | `1303` | nonzero → mismatch detected |
| `ClientFunChk1_Count` | `1304` | challenge counter (parity selects path) |
| `RecordWarningCount` | `1309` | persisted warning count |
| `dwClentModulChkSum` | `1314` | client module-list checksum (unused in this fork) |
| `ClentModuleCount` | `1315` | client module count (unused in this fork) |
| `dwDamagePacketKey[2]` | `1317` | damage-packet key (receive) |
| `dwDamagePacketKey2[2]` | `1318` | damage-packet key (send) |
| `WarningCount` | `1249` | general warning gate |

---

## 6. HackTrap — server-side NPC-menu validation (`Server/HackTrap.h`)

Detects clients that opened an NPC service window in a field where that NPC type
does not exist (spoofed menu / out-of-bounds interaction).

### `sinNPC_*` flag values (`src/game/world/playsub.h:38-46`)

| Constant | Value | Meaning |
|----------|-------|---------|
| `sinNPC_SHOP` | `0x00000001` | Shop NPC |
| `sinNPC_MIX` | `0x00000002` | Mix/Compose NPC |
| `sinNPC_AGING` | `0x00000004` | Aging NPC |
| `sinNPC_WARE` | `0x00000008` | Warehouse NPC |
| `sinNPC_SKILL` | `0x00000010` | Skill Master NPC |
| `sinNPC_FORCE` | `0x00000020` | Force NPC |
| `sinNPC_SMELTING` | `0x00000030` | Smelting NPC |
| `sinNPC_MANUFACTURE` | `0x00000040` | Manufacture/Craft NPC |
| `sinNPC_MIXTURE_RESET` | `0x00000080` | Mixture Reset NPC |

> **CRITICAL GOTCHA:** `sinNPC_SMELTING = 0x30 = sinNPC_FORCE|sinNPC_SKILL`
> (0x20|0x10). It is **not a distinct power-of-2 bit**. This means:
> - When a field mask contains both FORCE(0x20) and SKILL(0x10), the bitmask AND
>   against `sinNPC_SMELTING(0x30)` will match even if no Smelting NPC exists.
> - The HackTrap check `(rsHackTrap_FieldNPC[SParam] & LParam) == 0` can
>   therefore produce **false negatives** for Smelting cheats in FORCE+SKILL
>   fields (e.g. field 3, 21, 29).
> - This appears to be a design defect (should have been `0x80` or `0x100`, with
>   `MIXTURE_RESET` at `0x100`).

`rsHackTrap_FieldNPC[]` (`HackTrap.h:9-61`) is an `int[]` indexed by **field
number** (0..50). Selected entries:
- field 0: `SHOP`
- field 3: `SHOP|MIX|WARE|SKILL|FORCE|MANUFACTURE`
- field 6: `SHOP|WARE`
- field 7: `SHOP`
- field 9: `SHOP`
- field 18: `SHOP`
- field 21: `SHOP|AGING|WARE|SKILL|FORCE|SMELTING`
- field 29: `SHOP|WARE|FORCE`
- field 33: `SHOP|WARE`
- All others: `0` (no service NPC).

> **NOTE:** `sinNPC_MIXTURE_RESET` does **not** appear in any field entry of
> `rsHackTrap_FieldNPC[]` in this fork — so a legitimate Mixture-Reset window
> open will log as reason 8900 unless the table is extended.

Client emits: `HackTrap_CheckOpenFlag()` (`netplay.cpp:12637`) watches each
open NPC window flag (`cShop.OpenFlag`, `cWareHouse.OpenFlag`,
`cCraftItem.OpenFlag`/`ForceFlag`, `cAging.OpenFlag`, `SmeltingItem.OpenFlag`,
`ManufactureItem.m_OpenFlag`, `cMixtureReset.OpenFlag`, `SkillMasterFlag`) and,
on first open, calls `SendHackTrapToServer(100, sinNPC_*)`
(call sites `netplay.cpp:12645-12720`; function defined `netplay.cpp:12733`).
`HackTrap_OpenFlagMask` debounces repeats and resets to 0 when all windows close.
The packet (`smTRANSCODE_HACKTRAP = 0x50320A90`) carries `WParam=100`,
`LParam=<NPC flag>`, `SParam=<FieldCode>` (filled from
`StageField[...]->FieldCode`).

Server validates: `rsRecvHackTrap()` (`OnSever.cpp:35530`, case 100): if
`(rsHackTrap_FieldNPC[SParam] & LParam) == 0` the field lacks that service, and
(while `WarningCount<20` or `rsServerConfig.TestSeverMode`) it logs reason
**8900** with the field and flag (`OnSever.cpp:35538-35544`). Dispatched at
`OnSever.cpp:25746`.

> **GOTCHA:** adding a new NPC type requires extending `HackTrap.h` masks AND
> fixing the `sinNPC_SMELTING` overlap, or legitimate use logs as a hack.

---

## 7. Server packet-flood & damage-anomaly detection (`OnSever.cpp`)

Pure server-side heuristics (no client cooperation), all logging via
`RecordHackLogFile`:

- **Packet flood:** the receive loop counts packets per 5 s window in
  `dwPacketAttackCount`; if `>251` (was 120; see `// DRZ - 120 -> 251` comment
  at `OnSever.cpp:20981`) it logs reason **5100** (`:20984`) and
  `DisconnectUser` (`:20989`). Skipped for `SystemLine` connections.
  (`OnSever.cpp:20980-20994`)
- **Damage anomaly:** `rsCompAttackData()` (`OnSever.cpp:15139`) — when
  `Send_AttackCount>255`, it computes `avg1 = Send_AttackDamage/Send_AttackCount`
  and `avg2` from the packet, and if `avg1 > ((avg2*340)>>8)+16` **and**
  `WarningCount<10`, sends `smTRANSCODE_SET_BLACKLIST` (reason **8110**,
  `:15156`) to the data-server and increments `WarningCount`. The
  receive-side variant (reason **8120**) is **commented out** (`:15167-15189`).
  Client feeds the counters via `Ptect_GetAttackCount()` (`playmain.cpp:3076`).
- **`WarningCount`** (`rsPLAYINFO`, `smPacket.h:1249`) gates further punishment;
  `RecordWarningCount` (`smPacket.h:1309`) is the persisted variant.

### Crack-window report handling (server)
`InitCrackFinding()` (`OnSever.cpp:18326`; a stub returning TRUE exists at
`OnSever.cpp:20726` under the `#else` build branch) loads `FindGoodSoft.ini` (via
`ReadCustomCracker`) or the built-in `szFindCrackNames[]` list into
`rsTransFindCracker` and appends `rsServerConfig.szNoticeURL`. Called at boot
(`OnSever.cpp:1450, 11121`). `SendFindCrack(sock)` (`OnSever.cpp:18364`) pushes
the list to a client as `smTRANSCODE_FINDCRACK`. The client runs `CheckCracker(...)`
(`netplay.cpp:7809`, dispatched at `netplay.cpp:3017`) and replies with the
matched window title as `smTRANSCODE_FINDCRACK` (foreground-hold reports use
`smTRANSCODE_FINDCRACK2`). Server handlers:

| Transcode | Value | Server reason / action (`OnSever.cpp`) |
|-----------|-------|----------------------------------------|
| `smTRANSCODE_FINDCRACK` | `0x48470036` | log **1100** (`:24392`), `dwHopeDisconnectTime = +120 s` (`:24403`) |
| `smTRANSCODE_FINDCRACK2` | `0x48470046` | log **1101** (`:24409`), send `smTRANSCODE_CLOSECLIENT` (`:24417`) |
| `smTRANSCODE_MODULE_WARNIG` | `0x48470037` | de-XOR path `^= (cnt*0x15)` (`:24425`), log **8720** (fake wsock32) (`:24428`) |

---

## 8. Profanity / bad-ID filter (`CurseFilter.cpp`)

Loads tab-delimited word lists at boot (`Winmain.cpp:709-735`), one per language
(`Image\Curse.cht`, `thaicurse.cht`, `taiwan_curse.cht`, `taiwan_BadID.cht`,
`brazil_curse.cht`, `chinacurse.cht`, `japancurse.cht`). On load the list bytes
are **XOR-0x1 obfuscated** via `PassCode`/`PassCodeID`
(`CurseFilter.cpp:416-438`: `PassAfter[j] = PassBefore[j]^0x1` and
`chksum += PassBefore[j]`). The boot code asserts an exact magic checksum per
file — **if the file is altered the magic mismatches and `GameInit` returns
FALSE** (tamper / version check on the word list):

| Language | File | Required `LoadCurses[ID]` return | Winmain line |
|----------|------|----------------------------------|--------------|
| Korean | `Curse.cht` | `-81004` | `:711` |
| Thai | `thaicurse.cht` | `98085` | `:714` |
| Taiwan curse | `taiwan_curse.cht` | `-19406` | `:717` |
| Taiwan BadID | `taiwan_BadID.cht` | `-33585` | `:718` |
| Brazil | `brazil_curse.cht` | `240` | `:721-722` |
| China | `chinacurse.cht` | `-92461` | `:729-730` |
| Japan | `japancurse.cht` | `232284` | `:733-734` |

Note: Brazil calls both `LoadCurses` and `LoadCursesID` with the same file and
the same checksum (`240`). Argentina curselist is commented out.

| Function | Location | Behavior |
|----------|----------|----------|
| `filterChar` | `:19` | Strips given chars (e.g. spaces) but preserves Japanese hiragana/katakana/kanji byte ranges to defeat space-splitting evasion. |
| `LoadCurses` / `LoadCursesID` | `:57` / `:96` | Load obfuscated curse / bad-ID list into static `curse_string` / `curse_stringID`; return accumulated checksum. `LoadCursesDebug*` (`:136`/`:169`) load plaintext. |
| `IsCurse(str)` / `IsCurseID(str)` | `:202` / `:239` | Substring match against the list; multibyte-aware (`sub += *sub<0 ? 2:1`). |
| `ConvertString(str,max_len)` | `:275` | Replace each curse with its tab-second-field replacement (masking). |
| `ConvertStringTHAI` / `ConvertStringTaiwanChat` | `:336` / `:405` | Replace matched curse with a `*`-run; Taiwan delegates to THAI. |
| `BadTaiwanID(str)` | `:410` | `IsCurseID` wrapper for ID screening. |
| `PassCode` / `PassCodeID` | `:416` / `:428` | XOR-0x1 de-obfuscation + checksum accumulation. |
| `ChatChkSum` / `ChatChkSumID` | `:440` / `:445` | Return accumulated checksums. |

Used in `HoBaram/HoLogin.cpp` for character-name / ID creation: `IsCurseID`
(`HoLogin.cpp:2338, 2379`) and `IsCurse` (`HoLogin.cpp:2635, 2643`) reject bad
character names before creation.

> **NOTE:** `MAX_CURSE_STRING = 32768` (`CurseFilter.cpp:7`); `IsCurse`,
> `IsCurseID`, `ConvertString*` each declare **three** `char[32768]` buffers on
> the stack — ~96 KB per call; potential stack pressure.

---

## 9. Name-blocklist helper (`checkname.h`) — ORPHANED

`checkname.h` implements a name/ID blocklist lookup against
`<dir>\<code>.txt` files where `code = GetUserCode(name)` (sum of uppercased
chars; the local `c_GetUserCode` is at `checkname.h:20-35`). `c_GetFilePath`
(`checkname.h:1-19`) sanitizes reserved DOS device names (COM0-9, LPT0-9, PRN,
CON) by prefixing a Korean lead byte and appending `.dat`. `c_CheckName(filepath,data)`
(`checkname.h:36-81`) reads the matching `.txt`, splits into 48-byte records,
and returns 0 if the sanitized name matches a record, else 1.

> **RESOLVED / GOTCHA:** `checkname.h` is `#include`d **only by `record.cpp`**,
> which uses its own static `GetUserCode` (`record.cpp:160`) for postbox / user
> / warehouse file paths — **not** `c_GetUserCode`. The `c_CheckName` /
> `c_GetUserCode` / `c_GetFilePath` functions are **never called anywhere** in
> the tree (verified by grep). `c_CheckName` even references a bare
> `GetUserCode(data)` at `checkname.h:50` (resolves to `record.cpp`'s static),
> confirming it was copy-pasted from that file. Treat the `c_*` family as dead
> code.

---

## 10. Crash mini-dump (`mini_dump.cpp`) — SERVER ONLY

`Mini_Dump` (`mini_dump.h`) installs a process-wide
`SetUnhandledExceptionFilter(Handler)` in its constructor
(`mini_dump.cpp:11-19`). On an unhandled exception, `Handler` delegates to
`WriteMiniDump` (`mini_dump.cpp:32`), which loads `DBGHELP.DLL` (next to the exe,
else system), calls `MiniDumpWriteDump(... MiniDumpNormal ...)`
(`mini_dump.cpp:79`) to write `<exepath><exebasename>.dmp`
(`VSetDumpFileName`, `mini_dump.cpp:115-117`), shows a message box on failure, then
**`TerminateProcess(GetCurrentProcess(),0)`** (`mini_dump.cpp:111`). Instantiated as
the global `Mini_Dump CMiniDump;` at `Winmain.cpp:346` (only under `_W_SERVER`).

> **GOTCHA:** singleton enforced by `assert(!gpDumper)` (`mini_dump.cpp:13`); a
> second instance asserts in debug. `VGetUserStreamArray()` returns NULL (no
> extra streams).

---

## 11. `checkdll.cpp` — full module-list checksum (DORMANT)

`GetProcessModule()` (`checkdll.cpp:18`) snapshots all loaded modules
(`TH32CS_SNAPMODULE`), **skips** `game.exe` and any `ime`/`IME` module
(`checkdll.cpp:40-42`), and for each remaining module reads the file from disk
and computes `filechecksum = Σ mbuf[i]*i` over **odd-indexed** DWORDs
(`i=1; i+=2`, `checkdll.cpp:61`), plus a `filename` checksum from the
upper-cased module name (`checkdll.cpp:71`). It stores up to 200 modules,
sorts them **descending by `allchecksum`** via `arrange()` (`checkdll.cpp:94`,
a bubble/selection hybrid sort), then folds the sorted list:
`allChecksum.x += sumdata[i].allchecksum*i` and `allChecksum.y = filecount`
(`checkdll.cpp:90-91`). Returns `POINT{ x=<combined checksum>, y=<module count> }`.

> **DORMANT:** `GetProcessModule()` is **defined only in `checkdll.cpp` and has
> no caller anywhere** in the tree (verified by grep). The intended consumer
> (likely a `dwClentModulChkSum` / `ClentModuleCount` report, cf.
> `smPacket.h:1314-1315`) is absent from this fork. The live module check is
> the `smTRANSCODE_MODULE_WARNIG` path in `cracker.cpp:CheckDLL_Module()` (§1).

---

## 12. npkcrypt (keyboard-encryption driver) — header only

`npkcrypt.h` declares the import API for nProtect's npkcrypt anti-keylogger
kernel driver: `NPKOpenDriver()` / `NPKOpenDriverEx(nHookType)`
(`:47`/`:50`), `NPKCloseDriver` (`:53`), `NPKSetKbdLock(bLock)` (`:74`),
`NPKSetSecOpt`/`NPKGetSecOpt` (`:89`/`:92`; options `NPKSECOPT_CRYPTRC4=2`,
`NPKSECOPT_UPPERCASE=4`, `:25-27`), `NPKRegCryptMsg`/`NPKRegCryptFunc`
(`:62`/`:65`; callbacks via `WM_HOOKNOTIFY = WM_APP+14`, `:16`),
`NPKGetWindowText` (`:86`), etc. Hook types `KEYHOOK_INTERRUPT|KEYHOOK_FILTER`
(`:12-13`). Error codes `NPK_ERROR_NOTADMIN` … `NPK_ERROR_KEYSTATUSFAIL`
(`:20-23`). `KEY_LOGGER_INFO` reports `bExistIdtHooker` / `bExistDebugger`
(`:29-35`).

> **CONFIRMED ABSENT:** no consumer of `npkcrypt.h` exists in `src/` — no
> `NPK*` calls were found anywhere in `src/` (verified by grep). The header is
> present but the integration (typically the login password box) is not present
> in this fork.

`nprotect/PT_KeyCrypt.cpp` (`nprotect/PT_KeyCrypt.h`) implements `CKeyCrypt`,
a thin RAII wrapper around the npkcrypt driver:
- `OnLoadKeyCrypt()`: calls `NPKGetAppCompatFlag(game.exe)` (clears any
  app-compat layer; quits on mismatch), then `NPKSetDrvPath`, `NPKOpenDriver`,
  `NPKLoadAtStartup(TRUE)`.
- `OnExitKeyCrypt()`: `NPKCloseDriver(m_hKCrypt)`.
- `OnRegisterwindow(hEdit)`: **implemented** — calls
  `NPKRegCryptMsg(m_hKCrypt, hEdit, WM_USER+1094)` to register the edit control
  for keyboard interception. (The `// TODO` comment in the file is for the body
  error-handling path; the happy path is complete.)

The global `class CKeyCrypt KeyCrypt` (`PT_KeyCrypt.h:40-44`) is declared as
`extern` in non-definition TUs and as a definition when `PT_NPKCRYPT_CPP` is
defined (i.e. when `PT_KeyCrypt.cpp` is compiled). **Has no consumer in `src/`**
— it was intended for the password-entry `hEdit` box but never wired up.
`nprotect/npfgmsdk.h` declares `EnterProtect` / `ReleaseProtect` / `nPFindSICE`
function typedefs for `npfgmNT.dll` / `npfgm9x.dll` (GameHack/SoftICE detect),
used only by the legacy `nP::NP*` methods in `nprotect/nProtect.cpp` (§2 legacy
path, gated `#ifndef _npGAME_GUARD`).

---

## Hack-log reason-code reference

`RecordHackLogFile(rsPLAYINFO *lpPlayInfo, void *lpBuff)` (`OnSever.cpp:27897`)
writes `HackLogDirectory\<filenameHack>` lines of the form:
```
HH:MM:SS IP-( ip ) ID-( id ) Name-( name ) / ( WParam ) - ( LParam , SParam )
```
Some codes are suppressed in non-test builds, and some also trigger a temporary
ID blacklist via `rsAddBackListID` (`OnSever.cpp:27976`) — e.g. reason 1000 →
~18-minute block.

| Code (WParam) | Meaning | Source |
|---------------|---------|--------|
| 1000 / 1010 | item / warehouse data-error block | `OnSever.cpp:24383`; blacklist near `:27976` |
| 1100 | crack window found (`FINDCRACK`) | `OnSever.cpp:24392` |
| 1101 | foreground-focus crack (`FINDCRACK2`) | `OnSever.cpp:24409` |
| 5100 | packet flood (>251 / 5 s) | `OnSever.cpp:20984` |
| 8110 | damage anomaly (send-avg) | `OnSever.cpp:15156` |
| 8120 | damage anomaly (recv-avg) — **commented out** | `OnSever.cpp:15179` |
| 8700 | CSAuth `CheckAuthDword` failed | `OnSever.cpp:25211` |
| 8710 | GameGuard not authenticated (`csa.IsAuth()` false) | `OnSever.cpp:10498` |
| 8720 | fake/foreign wsock32 module | `OnSever.cpp:24428` |
| 8900 | HackTrap: NPC menu in wrong field | `OnSever.cpp:35541` |
| 8910 | item-mesh code mismatch (`_CHECK_MESH`) | `OnSever.cpp:35568` |
| 8930 | XignCode verify failure (NONCLIENT/BLACK_CODE/RESEND) | `OnSever.cpp:36276, 36281, 36297` |

(Codes are not exhaustive — many more `RecordHackLogFile` call-sites exist
throughout `OnSever.cpp` for item/trade/skill validation; see grep hits at
`OnSever.cpp:11855+`, `12163+`, `13197+`, etc.)

---

## Security-relevant transcodes (quick map)

| Constant | Value | Direction | Defined |
|----------|-------|-----------|---------|
| `smTRANSCODE_SET_BLACKLIST` | `0x48470033` | S→DataS | `smPacket.h:66` |
| `smTRANSCODE_FINDCRACK` | `0x48470036` | both | `smPacket.h:69` |
| `smTRANSCODE_MODULE_WARNIG` | `0x48470037` | C→S | `smPacket.h:70` |
| `smTRANSCODE_FINDCRACK2` | `0x48470046` | C→S | `smPacket.h:79` |
| `smTRANSCODE_CLOSECLIENT` | `0x484700E6` | S→C | `smPacket.h:152` |
| `smTRANSCODE_XIGNCODE_PACKET` | `0x48470400` | both | `smPacket.h:1016` |
| `smTRANSCODE_XIGNCODE_START` | `0x48470500` | C→S | `smPacket.h:1017` |
| `smTRANSCODE_XTRAP_PACKET` | `0x48470300` | both | `smPacket.h:1032/1078` |
| `smTRANSCODE_FUNCERROR` | `0x48478200` | S→Game | `smPacket.h:182` |
| `smTRANSCODE_FUNCTION_MEM2` | `0x48478300` | S→C and C→S reply | `smPacket.h:185` |
| `smTRANSCODE_CLIENT_FUNCPOS` | `0x50320400` | C→S | `smPacket.h:342` |
| `smTRANSCODE_GETCLIENT_FUNCPOS` | `0x50320410` | — | `smPacket.h:344` |
| `smTRANSCODE_FUNCTION_MEM` | `0x50320420` | S→C | `smPacket.h:347` |
| `smTRANSCODE_FUNCTON_RESULT` | `0x50320430` | C→S (path 1 reply) | `smPacket.h:349` |
| `smTRANSCODE_NSPRITE` | `0x50320600` | C→S | `smPacket.h:355` |
| `smTRANSCODE_GAMEGUARD_AUTH` | `0x50320710` | both | `smPacket.h:358` |
| `smTRANSCODE_HACKTRAP` | `0x50320A90` | C→S | `smPacket.h:390` |

(`smTRANSCODE_FUNCTON_RESULT` keeps the misspelling from the source — it is
**not** `_FUNCTION_`.)

See [networking/protocol-packets.md](../networking/protocol-packets.md) for the
`smTRANS_COMMAND` / `smTRANS_COMMAND_DWORD` layout, the
`smTRANSCODE_ENCODE_PACKET` encryption wrapping these payloads, and the full
dispatch in the server's `rsRecvData` / the client's packet loop.

---

## Client-vs-server / `#ifdef` summary

| Define | Effect | Where |
|--------|--------|-------|
| `_npGAME_GUARD` | Use `CNPGameLib npgl`; else legacy `nP nProtect`. | `cracker.cpp:566` |
| `_npGAME_GUARD_AUTH` | Enables CSAuth challenge issuance + `CCSAuth csa`. | `smPacket.h:9`, `OnSever.cpp:10491`, `:25207` |
| `_XTRAP_GUARD_4_` | Master define; auto-sets `_XTRAP_GUARD_4_SERVER` or `_XTRAP_GUARD_4_CLIENT`. | `smPacket.h:1063` |
| `_XTRAP_GUARD_4_CLIENT` / `_4_SERVER` | XTrap D5 client/server hooks. | `Winmain.cpp:59+`, `OnSever.cpp:10534` |
| `_xTrap_GUARD` | Older XTrap variant (different headers/structs). | `smPacket.h:1028` |
| `_XIGNCODE_CLIENT` / `_SERVER` | XignCode zwave probe/verify. | `Winmain.cpp:72`, `OnSever.cpp:25846`, `:36265` |
| `_nSPRITE` | Periodic `smTRANSCODE_NSPRITE` version ping. | `cracker.cpp:705, 819` |
| `_CHECK_MESH` | Item-mesh code check (reason 8910). | `OnSever.cpp:35554` |
| `_W_SERVER` | `Mini_Dump CMiniDump` instance; `BCode_funcCheckMemSum` populated. | `Winmain.cpp:346`, `ClientFuncPos.cpp:191` |
| `_LANGUAGE_*` | Selects GameGuard product string, curse-list file + magic checksum, `LangMode`. | `cracker.cpp:579+`, `Winmain.cpp:709+` |

---

## Open questions / UNVERIFIED

- **Third-party binary status (CONFIRMED):** The proprietary authentication logic
  inside `NPGameLib`, `zwave_sdk_linker` (XignCode/ZSWAVE), and `XTrap4Client_mt`
  cannot be traced from source because **no C/C++ source for any of these three
  components exists in the repository**. Their presence and exported symbols are:

  - **`Library/NPGameLib.lib`** (152,104 bytes) and **`nprotect/NPGameLib.lib`**
    (208,610 bytes): binary-only import libraries for the nProtect GameGuard DLL
    (`NPGameLib.dll`). The `Library/` copy is what the `#pragma comment(lib,...)` at
    `src/client/cracker.cpp:570` links against. Exported symbols confirmed by `strings`:
    `PreInitNPGameMonA`, `InitNPGameMon`, `CheckNPGameMon`, `CloseNPGameMon`,
    `SendUserIDToGameMonA`, `SendCSAuthToGameMon`, `SeedEncrypt`/`SeedDecrypt`
    (SEED-128 cipher blocks), `InitPacketProtect`, `PPEncryptClientPacket`,
    `PPDecryptClientPacket`, `CFileAuthClient::Auth`, `CFileAuthClient::Decrypt`.
    The actual GameGuard enforcement logic (process scanning, memory integrity,
    comm-pipe protocol) lives entirely inside the DLL binary; it is not present
    in this tree.

  - **`Xigncode/zwave_sdk_linker.dll`** (binary, present): The XignCode server
    library. There is **no static `.lib`** for ZSWAVE; instead,
    `Xigncode/Server/zwave_sdk_linker.cpp` (source present, compiled via
    `runmap3d.vcxproj:534`) loads the DLL at runtime via `LoadLibraryW` and
    resolves all `ZSWAVE_*` entry points with `GetProcAddress`. Exported symbols
    confirmed by `strings` on the DLL: `ZSWAVE_InitializeA`, `ZSWAVE_InitializeW`,
    `ZSWAVE_Uninitialize`, `ZSWAVE_Open`, `ZSWAVE_OpenAt`, `ZSWAVE_Close`,
    `ZSWAVE_Verify`, `ZSWAVE_VerifyExA`, `ZSWAVE_VerifyExW`, `ZSWAVE_GetDataCount`,
    `ZSWAVE_GetDataAt`, `ZSWAVE_GetDBConnectionCount`, `ZSWAVE_GetLibraryPathA/W`,
    `ZSWAVE_SetFiltering`, `ZSWAVE_ReloadPolicy`, `ZSWAVE_RegisterCL`,
    `ZSWAVE_GetModuleInfo`, `ZSWAVE_RsaCreate/Close/Encrypt/Decrypt/GenerateKey`,
    `ZSWAVE_Encrypt`, `ZSWAVE_Decrypt`, `ZSWAVE_CheckUpdates`. The scan and
    verification logic inside the DLL is proprietary binary; source is absent.

  - **`XTrapSrcD5/Client/XTrap4Client_mt.lib`** (binary-only, 48,556 bytes):
    Static import library for the XTrap D5 client engine. No source for XTrap4Client
    itself is in the tree (only header declarations at `XTrapSrcD5/Client/XTrap4Client.h`).
    Exported symbols confirmed by `strings`: `XTrap_C_Start`, `XTrap_C_KeepAlive`,
    `XTrap_C_SetUserInfo`, `XTrap_CS_Step2`, `XTrap_C_SetMgrInfo`,
    `XTrap_C_SetModuleOn/Off`, plus internal helpers (`LoadXTrapApi`,
    `SeedKeyGen`, `UniperEncFunc_Buf`, `SHA1Digest_Buf`, x86 disassembler
    symbols `GetAsmLine`, `FindOp`, `GetCodeSize`). The XTrap process-scanning
    and memory-integrity logic is inside the lib binary; it cannot be audited
    from this tree.

- `checkname.h` `c_*` family is dead code (§9, RESOLVED — included by
  `record.cpp` but never invoked).
- `npkcrypt.h` has no consumer in `src/`; `nprotect/PT_KeyCrypt.cpp` wraps it
  (`CKeyCrypt`) but likewise has no consumer in `src/` — only the `nprotect/`
  directory itself uses it (§12, CONFIRMED ABSENT from main build).
- `checkdll.cpp` `GetProcessModule()` / `arrange()` are dormant — defined but
  never called (§11, CONFIRMED). The intended `dwClentModulChkSum` consumer is
  absent.
- `Check_CodeSafe` is hardcoded in this fork (`DRZ_EDIT`, `playsub.cpp:279`), so
  the local self-checksum no longer reflects real code; the server-side
  function-checksum protocol (§5) remains the live integrity check.
- The exact runtime polling cadence for `WinFocusCrack` at `netplay.cpp:6435-6446`
  is **confirmed**: gated by `(PlayCounter&0x1FF)==0` (every 512 frames) and
  `!smConfig.DebugMode`, and excluded for `_LANGUAGE_CHINESE`, `_LANGUAGE_VEITNAM`,
  `_LANGUAGE_PHILIPIN`, and `_LANGUAGE_ENGLISH` builds via four nested `#ifndef` guards
  (`netplay.cpp:6429-6446`). Korean, Japanese, Thai, Brazil, Argentina, Taiwan, and Vietnam
  builds all run this check; English, Chinese, Vietnamese, and Philippines builds do not.
  When triggered, `WinFocusCrack()` scans for suspicious foreground windows and calls
  `SendCrackWindow(hWnd)` if one is found.
- `sinNPC_MIXTURE_RESET` is absent from all `rsHackTrap_FieldNPC[]` entries —
  any legitimate Mixture-Reset window open logs as reason 8900 in this fork.
- `sinNPC_SMELTING = 0x30` overlaps `sinNPC_FORCE|sinNPC_SKILL` — this is a
  pre-existing design defect that creates false negatives for Smelting NPC hack
  detection in fields that have both FORCE and SKILL NPCs.
