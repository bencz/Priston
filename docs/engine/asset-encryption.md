# Asset Encryption and Packing

## Current texture decoding boundary

`src/assets/textures/ImageDecode.cpp` is the active shared BMP/TGA decoder used
by UI and world texture loading. The current checkout includes obfuscated
texture headers; assets must not all be assumed to be plaintext. An A8 BMP
subtracts `i*i` modulo 256 from each of its first 14 bytes; its DIB, palette and
pixels remain unencrypted. C8 is an alternative plain BMP signature. A G8 TGA
subtracts the same sequence from its first 18 bytes. These are header
obfuscation, not encryption of the pixel stream or an archive layer.

BMP DIB and pixels are decoded explicitly rather than through native struct
layout. A8 `bfOffBits` is used when nonzero; if zero, the reader derives the
offset from the 14-byte file header, DIB size and indexed palette size. Bounds
are validated before pixel access. The decoder is a reader only and does not
rewrite assets. UI may preserve authored 32-bit BMP coverage; world BMPs remain
opaque until a separate opacity map is applied. Supported encodings, alpha
interpretation, failure behavior and caller ownership are specified in
[textures and image loading](textures-and-image-loading.md#decode-ownership-and-upload).

## Assets from other distributions

Other Priston Tale clients are content sources. Some XOR every byte of their
asset files with a key: ChinaPT uses 0x82 for models, stages, ASE, INX, textures,
sounds, `.ini`, `.inf`, `.lua` and `.part` files, but leaves its music (`.bgm`),
some images and many texts plain. The decoded files are the original formats
(SMD stage 0.72, SMD model 0.62, A8/G8/plain images); a decoded ChinaPT
`fore-3.smd` is byte-identical to the original. The English ePT client and
PT-Brazil are plain.

`python tools/import_client_assets.py <client root> [--key 0x82|0] [--include
folder]... [--exclude folder]... [--list]` copies what `bin/Client` lacks:
`Field` and `char` also into `bin/Server` (stage collision and monster models),
`Effect`, `image`, `wav`, `StartImage`, `cSelect`, `rain` and `weapons` into the
client only. It never overwrites a file, keeps the case of existing folders,
skips `Thumbs.db`, and with a key decodes a file only when the decoded bytes have
the format's signature (or form CP949 text with spacing) and the raw bytes do
not; undecidable files are listed and not copied. `--key 0` copies a plain
client as is. Sources whose interface text is in another language are imported
with `--include` limited to text-free content (stages, models, effects, sounds,
item and skill icons) after the English and plain sources, since the first
source to supply a file wins.

## Historical protection and packaging reference

The following SDK/import descriptions and old source paths describe the former
build, not current CMake membership or runtime reachability. In particular, its
claims that textures are all plaintext and that only INX has obfuscation do not
apply to the current decoder above. Frozen binary SMD/SMB layouts are defined in
[the current model format reference](smd-smb-format.md), not by the historical
plaintext description below.

### Purpose

This document describes how Priston Tale Classic protects, packs, and loads its game
assets — textures (`.bmp`, `.tga`, `.jpg`), 3D models (`.smd`, `.smb`), compiled model
index files (`.inx`), and data scripts.

Two distinct protection mechanisms apply:

1. **npkcrypt** — an INCA Internet kernel-mode keyboard-encryption driver (`npkcrypt.dll`
   / `npkcrypt.sys`). Its primary job is encrypting keyboard input to thwart key loggers;
   it also performs debugger and IDT-hooker detection. It does **not** encrypt the asset
   files that are already on disk in this source tree; in a retail/shipped client the
   assets may be additionally packed into an `.npk` container by a separate tool not
   present here.

2. **`.inx` file obfuscation** — the engine itself applies a lightweight bit-rotation
   obfuscation (called "keyword encode/decode") to the binary `smMODELINFO` structs it
   caches on disk as `.inx` files. This is the only asset-level obfuscation whose source
   is in the tree.

---

## Key Files

| Path | Role |
|------|------|
| `src/platform/security/npkcrypt.h` | Canonical import-declaration header for the npkcrypt DLL. All 17 exported functions and all constants are declared here. |
| `nprotect/npkcrypt.h` | Byte-identical copy of `src/platform/security/npkcrypt.h`. |
| `nprotect/npkcrypt.lib` | Import library linked into every build configuration (`runmap3d.vcxproj` lines 150, 198, 244, 297). |
| `nprotect/npkcrypt.dll` | User-mode DLL that loads the kernel driver and exposes the API. Shipped to `bin/Client/` and `bin/Server/`. |
| `nprotect/npkcrypt.sys` | Kernel-mode driver (Windows NT/2000/XP). Loaded by the DLL to hook keyboard I/O at ring-0. |
| `nprotect/npkcrypt.vxd` | VxD driver (Windows 9x path). |
| `nprotect/npkcusb.sys` | Companion USB-keyboard variant kernel driver. |
| `nprotect/npkpdb.dll` | Companion DLL shipped alongside `npkcrypt.dll`. Cannot resolve from source — no C++ file in the tree references it by name. Binary strings analysis (`strings npkpdb.dll`) reveals three exports: `NPKPDBCreateExpPrgDb`, `NPKPDBCloseExpPrgDb`, and `NPKPDBIsExpProgram`, plus an import on `nmInitialize` from `SCHKCORE.DLL` and the internal marker `numega_finalcheck_VERSIONCHECK_110455`. This identifies it as an INCA Internet "Prohibited Program Database" module: it maintains a list of blocked programs (cheats, debuggers) and exposes `NPKPDBIsExpProgram` to query whether a given process is prohibited. It is loaded at runtime by `npkcrypt.dll` or the kernel driver — no game source calls it directly. |
| `nprotect/PT_KeyCrypt.h` | Header for `class CKeyCrypt` — RAII wrapper around the npkcrypt driver API. |
| `nprotect/PT_KeyCrypt.cpp` | Implementation of `CKeyCrypt`. All actual `NPK*` API calls live here. |
| `nprotect/rc4.h` / `nprotect/rc4.cpp` | Standalone RC4 implementation (`RC4_KEY`, `RC4_set_key`, `RC4`). Included in the nProtect SDK sample but **not linked or called** from any game source. |
| `Library/npkcrypt.lib` | Copy of the import library used by the VS linker (identical to `nprotect/npkcrypt.lib`). |
| `bin/Client/npkcrypt.dll` | Runtime copy deployed to the client directory. |
| `bin/Server/npkcrypt.dll` | Runtime copy deployed to the server directory. |
| `src/app/config/fileread.cpp` | Contains `smModelDecode`, `AddModelDecode`, `ModelKeyWordEncode`, `ModelKeyWordDecode`, `MotionKeyWordEncode`, `MotionKeyWordDecode` — the `.inx` obfuscation layer and all model/data file loading. |
| `smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`) | Texture registry (`class smTEXTURE`). Defers actual pixel data loading to `new_smCreateTexture`. Handles `.bmp` and `.tga` via DIB / TGA loaders. |
| `smJpeg.cpp` (removed; now `src/assets/textures/ImageDecode.cpp`) | Custom software JPEG decoder (`class CJpeg`). Opens `.jpg` files directly with `_lopen` / `_lread`. |
| `smRead3d.cpp` (removed; now `src/smLib3d/src/ImportVersion1.cpp`) | ASE/SMD reader; also declares `smFindFile` and `smFindPatFile` used by `smModelDecode`. |
| `bin/Tools/HashGen.exe` | Standalone binary-only tool that computes the expected `game.exe` checksum used by the anti-tamper check at startup. No asset encryption role. |
| `bin/Tools/PsUpdate.exe` | Patcher / patch-server client. Downloads updated `game.exe`. No direct asset encryption role. |

---

## npkcrypt API Reference

`src/platform/security/npkcrypt.h` declares every exported function with `extern "C" __declspec(dllimport)`.
The DLL is loaded implicitly via `nprotect\npkcrypt.lib`.

### Type Definitions

```c
// src/platform/security/npkcrypt.h:8
typedef INT HKCRYPT;   // driver handle; > 0 on success, <= 0 on error

// src/platform/security/npkcrypt.h:9
typedef VOID (CALLBACK *FCryptAction)(PVOID pUserData, LPBYTE pData, DWORD dwLen);
// Callback invoked on each keyboard event when registered via NPKRegCryptFunc.
```

### Security Option Flags

```c
// src/platform/security/npkcrypt.h:25-27
#define NPKSECOPT_NONE      0   // No additional options
#define NPKSECOPT_CRYPTRC4  2   // Enable RC4 stream cipher on keyboard data
#define NPKSECOPT_UPPERCASE 4   // Normalise keystrokes to uppercase before delivery
                                // (used for filename/path obfuscation in some builds)
```

**RC4 mode (`NPKSECOPT_CRYPTRC4`):** When set via `NPKSetSecOpt`, the kernel driver
applies an RC4 stream cipher to raw keyboard scan codes before forwarding them to
the game window. This prevents software key loggers from capturing plaintext
keystrokes (e.g. passwords typed in the login screen).

**Uppercase mode (`NPKSECOPT_UPPERCASE`):** Forces all character keys to uppercase.
Its primary documented purpose in INCA Internet materials is obfuscating file-path
strings delivered through the keyboard hook so that a passive observer cannot trivially
reconstruct the string from the hook callback.

### Hook Type Constants

```c
// src/platform/security/npkcrypt.h:11-14
#define KEYHOOK_NONE      0
#define KEYHOOK_INTERRUPT 1   // Hook at interrupt/IDT level (ring-0 trap)
#define KEYHOOK_FILTER    2   // Hook at keyboard filter-driver level
#define KEYHOOK_DEFAULT   (KEYHOOK_INTERRUPT | KEYHOOK_FILTER)  // = 3
```

### Window Message

```c
// src/platform/security/npkcrypt.h:16
#define WM_HOOKNOTIFY  (WM_APP + 14)
// Posted to the registered HWND when a key event arrives (message-based notification path).
```

### Error Codes

These are returned by `GetLastError()` after `NPKOpenDriver` / `NPKOpenDriverEx` fails:

| Constant | Value | Meaning |
|---|---|---|
| `NPK_ERROR_BASE` | `0x20000000` | Base value for the error range |
| `NPK_ERROR_NOTADMIN` | `0xE0010001` | Process is not running as Administrator (driver requires elevation) |
| `NPK_ERROR_DRIVERVERSION` | `0xE0010002` | Installed `npkcrypt.sys` version does not match the expected version |
| `NPK_ERROR_VERIFYVERSION` | `0xE0010003` | Binary integrity verification of the driver failed |
| `NPK_ERROR_KEYSTATUSFAIL` | `0xE0010004` | Keyboard status query from driver failed |

### `KEY_LOGGER_INFO` Structure

```c
// src/platform/security/npkcrypt.h:29-35
typedef struct _KEY_LOGGER_INFO {
    BOOLEAN bExistIdtHooker;   // TRUE if an IDT (Interrupt Descriptor Table) hook
                               // was detected — indicates a ring-0 key logger or debugger
    BOOLEAN bExistDebugger;    // TRUE if a kernel or user-mode debugger is attached
    ULONG   lReserved;         // Reserved; always zero
    UCHAR   szReserved[32];    // Reserved; always zero
} KEY_LOGGER_INFO, *PKEY_LOGGER_INFO;
```

This structure is populated by the driver and delivered to the application via the
`FCryptAction` callback or the `WM_HOOKNOTIFY` message. If either field is `TRUE` the
typical response is to terminate the game process.

### `APPCOMPATFLAG` Enumeration

```c
// src/platform/security/npkcrypt.h:37-44
typedef enum _APPCOMPATFLAG {
    apcfNone     = -1,
    apcfWin95    =  0,
    apcfWin98    =  1,
    apcfWinNT4SP5 = 2,
    apcfWin2000  =  3
} APPCOMPATFLAG, *PAPPCOMPATFLAG;
```

Used by `NPKGetAppCompatFlag` / `NPKSetAppCompatFlag` to record OS-compatibility
shim settings for the executable. `CKeyCrypt::OnLoadKeyCrypt` checks this flag and,
if it is not `apcfNone`, clears it and quits — this prevents the driver from loading
with an unexpected compatibility mode active (`nprotect/PT_KeyCrypt.cpp:37-48`).

### Function Reference Table

| Function | Signature | Purpose |
|---|---|---|
| `NPKOpenDriver` | `HKCRYPT WINAPI NPKOpenDriver()` | Load and start the keyboard-encryption driver using the default hook type (`KEYHOOK_DEFAULT`). Returns a positive handle on success, or ≤ 0 on failure (check `GetLastError()` for `NPK_ERROR_*`). |
| `NPKOpenDriverEx` | `HKCRYPT WINAPI NPKOpenDriverEx(UINT nHookType)` | As `NPKOpenDriver` but with an explicit hook mode (`KEYHOOK_NONE`, `KEYHOOK_INTERRUPT`, `KEYHOOK_FILTER`, or `KEYHOOK_DEFAULT`). |
| `NPKCloseDriver` | `BOOL WINAPI NPKCloseDriver(HKCRYPT hKCrypt)` | Stop the driver and release the handle. Returns `TRUE` on success. |
| `NPKSetDrvPath` | `VOID WINAPI NPKSetDrvPath(PSTR szPath)` | Set the directory path where `npkcrypt.sys` / `.vxd` is located, before calling `NPKOpenDriver`. Must be called first. |
| `NPKLoadAtStartup` | `BOOL WINAPI NPKLoadAtStartup(BOOL bLoadAtStartUp)` | Register (`TRUE`) or unregister (`FALSE`) the driver for automatic loading at Windows startup. `CKeyCrypt` calls this with `TRUE` after a successful `NPKOpenDriver`. |
| `NPKGetLoadStartup` | `BOOL WINAPI NPKGetLoadStartup()` | Query whether the driver is currently registered for startup auto-load. |
| `NPKRegCryptMsg` | `BOOL WINAPI NPKRegCryptMsg(HKCRYPT hKCrypt, HWND hWnd, UINT nCallBackMsg)` | Register a window (`hWnd`) to receive keyboard events as a Windows message (`nCallBackMsg`). `CKeyCrypt` uses `WM_USER + 1094`. The wParam/lParam carry the encrypted key data. |
| `NPKRegCryptFunc` | `BOOL WINAPI NPKRegCryptFunc(HKCRYPT hKCrypt, HWND hWnd, FCryptAction fnCryptAction, PVOID pUserData)` | Register a callback function instead of a window message. The function receives `(pUserData, pData, dwLen)` on each key event. |
| `NPKUnregCrypt` | `BOOL WINAPI NPKUnregCrypt(HKCRYPT hKCrypt, HWND hWnd)` | Unregister a previously registered window from key-event delivery. |
| `NPKSetKeyMode` | `BOOL WINAPI NPKSetKeyMode(DWORD dwMode)` | Set raw key-delivery mode flags. No callers exist in the source tree (declared only in `src/platform/security/npkcrypt.h:71` and `nprotect/npkcrypt.h:71`); purpose inferred from INCA GameGuard documentation. |
| `NPKSetKbdLock` | `BOOL WINAPI NPKSetKbdLock(BOOL bLock)` | Lock (`TRUE`) or unlock (`FALSE`) the keyboard entirely. Intended for use during login to prevent other processes from intercepting input while the password is being typed. |
| `NPKRegNotifyWindow` | `VOID WINAPI NPKRegNotifyWindow(HKCRYPT hkcrypt, HWND hWnd)` | Register a window to receive `WM_HOOKNOTIFY` (= `WM_APP+14`) notifications when the driver detects a key logger or debugger. |
| `NPKGetWindowText` | `INT NPKGetWindowText(HWND hWnd, LPTSTR lpString, INT nMaxCount)` | Driver-aware replacement for `GetWindowText`; routes through the kernel driver to prevent hook-based interception of the text read. Note: this function does **not** have `WINAPI` calling convention in the header (`src/platform/security/npkcrypt.h:86`). |
| `NPKSetSecOpt` | `BOOL WINAPI NPKSetSecOpt(HKCRYPT hKCrypt, HWND hWnd, DWORD dwSecOpt)` | Apply a combination of `NPKSECOPT_*` flags for the registered window. |
| `NPKGetSecOpt` | `DWORD WINAPI NPKGetSecOpt(HKCRYPT hKCrypt, HWND hWnd)` | Query the currently active security options for the registered window. |
| `NPKSetUseMsgType` | `VOID WINAPI NPKSetUseMsgType(int Type)` | Select the notification delivery mode (message vs. callback). No callers exist in the source tree (declared only in `src/platform/security/npkcrypt.h:95` and `nprotect/npkcrypt.h:95`). |
| `NPKGetAppCompatFlag` | `APPCOMPATFLAG WINAPI NPKGetAppCompatFlag(LPCTSTR szFileName)` | Read the OS-compatibility shim flag recorded for `szFileName`. |
| `NPKSetAppCompatFlag` | `BOOL WINAPI NPKSetAppCompatFlag(LPCTSTR szFileName, APPCOMPATFLAG apcfNewValue)` | Write or clear the OS-compatibility shim flag for `szFileName`. |

---

## `CKeyCrypt` — RAII Driver Wrapper

`nprotect/PT_KeyCrypt.h` declares `class CKeyCrypt`; `nprotect/PT_KeyCrypt.cpp`
implements it.

```cpp
// nprotect/PT_KeyCrypt.h:13-35 (condensed)
class CKeyCrypt {
public:
    BOOL OnLoadKeyCrypt();      // Open driver, set path, register for startup
    BOOL OnExitKeyCrypt();      // Close driver handle
    BOOL OnRegisterwindow(HWND hEdit);  // Register hEdit for WM_USER+1094 callbacks
    HKCRYPT m_hKCrypt;          // Driver handle (> 0 = valid)
};
extern class CKeyCrypt KeyCrypt;   // Global instance (defined in PT_KeyCrypt.cpp)
```

### `OnLoadKeyCrypt` sequence (`nprotect/PT_KeyCrypt.cpp:20-109`)

```
1. NPKGetAppCompatFlag(game.exe path)
   → if != apcfNone: call NPKSetAppCompatFlag(..., apcfNone), PostQuitMessage(0), return FALSE
2. NPKGetLoadStartup()            -- query existing startup state
3. NPKSetDrvPath(module_directory) -- point to the directory containing npkcrypt.sys
4. m_hKCrypt = NPKOpenDriver()
   → if <= 0: check GetLastError() for NPK_ERROR_*, PostQuitMessage(0), return FALSE
5. NPKLoadAtStartup(TRUE)         -- register driver for auto-load
6. return TRUE
```

### Status in current source tree

`class CKeyCrypt KeyCrypt` is declared at file scope in `PT_KeyCrypt.cpp` line 40, but
**no code in `src/` instantiates or calls any `CKeyCrypt` method**. The object exists at
link-time but its constructor/destructor are trivial no-ops and `OnLoadKeyCrypt` is never
invoked from game code. The driver import library is nevertheless linked unconditionally,
so `npkcrypt.dll` must be present in the client directory for the process to start (the
OS import loader will fail the process if the DLL is missing).

The `_nProtect_For_Debug` preprocessor macro, when defined, skips the `#include
"npkcrypt.h"` entirely (`nprotect/PT_KeyCrypt.h:9-10`), allowing debug builds to run
without the driver.

---

## Asset Read Path — Transparent Decrypt Diagram

### Overview

The game does **not** implement a transparent file-layer decryption hook (no overridden
`CreateFile` / `fopen`). Assets in the `bin/Client/` tree of this source repository are
stored as **plaintext files on disk**. The npkcrypt system protects the keyboard, not the
file system.

The "encryption" relevant to file assets is:

- **`.inx` files** — binary cache of `smMODELINFO` structs with keyword-obfuscated
  fields (bit-rotation using a filename checksum key). See §below.
- **Retail `.npk` container** — a separate packaging step (tool not in this tree) that
  would bundle assets into an `.npk` archive. The game would open the archive and extract
  files at runtime. No `.npk` files are present in `bin/Client/`, confirming that the
  checked-in client uses raw/unpacked assets.

### Texture Read Path (`.bmp` / `.tga`)

```
smMATERIAL_GROUP::AddMaterial  (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`))
  └── smTexture.Add(filename)  (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`))
        └── smTEXTURE::ReadTexture()  (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`))
              └── new_smCreateTexture(&Texture[cnt])
                    ├── [if .bmp] new_LoadDib(Filename)    -- DIB/BMP loader
                    │     └── fopen / ReadFile (plaintext)
                    └── [if .tga] new_LoadTga(Filename)    -- TGA loader
                          └── fopen / ReadFile (plaintext)
```

Key points:
- `smTexture.Add` (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`)) accepts a filename and an optional
  second filename for the alpha-channel texture (the `nameA` / `MAP_OPACITY` path).
- Texture identity is cached by a fast-path hash called `GetSpeedSum` stored in
  `TexSpeedSum[]` (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`)), which avoids string comparisons on
  every lookup.
- The actual pixel upload is deferred: `smTEXTURE::ReadTexture()` is called once per
  frame tick to upload pending textures to VRAM, eight at a time
  (`smTexture.cpp` (removed; now `src/render/materials/EffectMaterials.cpp`)).
- **No decryption step** occurs. Files are opened directly with standard CRT / Win32 I/O.

### JPEG Texture Read Path (`.jpg`)

```
CJpeg::LoadJPG(FileName)  (`smJpeg.cpp` (removed; now `src/assets/textures/ImageDecode.cpp`))
  ├── _lopen(FileName, OF_READWRITE)   -- Win16-style open; plaintext
  ├── _lread(hFile, m_pBuf, FileSize)  -- read entire file into buffer
  ├── _lclose(hFile)
  └── FindSOI → FindDHT/FindDQT/FindSOF/FindSOS → Decode → ConvertYUV2RGB
        (custom pure-software JFIF baseline decoder)
```

The JPEG decoder (`smJpeg.cpp` (removed; now `src/assets/textures/ImageDecode.cpp`)) is a complete from-scratch software
implementation (Huffman, IDCT, YUV→RGB). It does not call libjpeg. The file is read into
a raw byte buffer and decoded in-place. No encryption wrapping is applied.

`CJpeg::SaveJPG` (`smJpeg.cpp` (removed; now `src/assets/textures/ImageDecode.cpp`)) provides the inverse path for encoding
screenshots or textures back to JPEG.

### SMD/SMB Model Read Path

```
smModelDecode(iniFile, &Info)     (src/app/config/fileread.cpp:967)
  │
  ├── [check for .ase extension] → store szModelFile directly, done
  │
  └── [for i = 0,1,2 (main file, link file, talk-link file)]
        lpFile = smFindFile(szFile, "inx", &dwFileLen)
        │
        ├── [.inx exists AND size == sizeof(smMODELINFO)]
        │     fopen(lpFile, "rb")
        │     fread(&smModelInfo, sizeof(smMODELINFO), 1, fp)
        │     dwCode = GetSpeedSum(lpFile)        -- filename checksum key
        │     ModelKeyWordDecode(dwCode, &smModelInfo)   -- verify & un-obfuscate
        │     MotionKeyWordDecode(dwCode, &smModelInfo)  -- verify & un-obfuscate
        │     memcpy(Info, &smModelInfo, ...)
        │
        └── [.inx missing or wrong size]
              AddModelDecode(szFile, Info)          (src/app/config/fileread.cpp:274)
                fopen(szFile, "rb")                -- read plain-text .ini script
                [parse motion/model script keywords]
                smFindPatFile(szMotionFile, "smb") -- check if .smb exists
                smASE_MergeBone(...)               -- merge bone data from .smb
                ModelKeyWordEncode(dwCode, Info)
                MotionKeyWordEncode(dwCode, Info)
                fopen(szInxFile, "wb")
                fwrite(Info, sizeof(smMODELINFO), 1, fp) -- write obfuscated .inx cache
```

The `.smd` file itself is read by `smRead3d.cpp` (the ASE/SMD text parser) as plaintext.
The `.smb` bone file is similarly plaintext. Only the compiled `.inx` cache has
obfuscation applied.

---

## `.inx` File Obfuscation (Model Keyword Encode/Decode)

### What is obfuscated

The `smMODELINFO` structure written to disk as an `.inx` file contains two categories of
obfuscated fields:

1. **File-type key words** — `FileTypeKeyWord` and `LinkFileKeyWord` fields in
   `smMODELINFO`. These encode the filename checksums of the `.inx` file itself and its
   linked file, using byte-rotation.

2. **Motion frame boundaries** — `MotionKeyWord_1`, `MotionKeyWord_2`, `StartFrame`, and
   `EndFrame` fields in each `smMOTIONINFO` entry. The real frame numbers are scrambled
   with the filename checksum.

### `GetSpeedSum` — the key

`GetSpeedSum(filename)` computes a 32-bit rolling checksum of the filename string. This
value (`dwCode`) is the key used to both encode and verify the `.inx` file. If the file
is renamed the checksum changes, the decode returns `FALSE`, and the game falls back to
re-parsing the source script (`AddModelDecode`).

### `ModelKeyWordEncode` (`src/app/config/fileread.cpp:6364`)

Encodes `smMODELINFO.FileTypeKeyWord` and `LinkFileKeyWord` using nibble-swapping and
byte rotation of `dwFileCode` (and `dwLinkCode` if a linked file exists). The encoding
is reversible only if you know the original filename checksum.

```cpp
// src/app/config/fileread.cpp:6388-6393 (no-link-file branch)
dwCode_1 = ( (dwFileCode & 0x0000ff00) << 16 );
dwCode_2 = ( (dwFileCode & 0xff000000) >> 8 );
dwCode_3 = ( (dwFileCode & 0x000000ff) << 8 );
dwCode_4 = ( (dwFileCode & 0x00ff0000) >> 16 );
lpMODELINFO->FileTypeKeyWord = ( dwCode_1 | dwCode_2 | dwCode_3 | dwCode_4 );
```

### `ModelKeyWordDecode` (`src/app/config/fileread.cpp:6397`)

Applies the inverse rotation and checks that the reconstructed `dwFileCode` matches the
checksum of the file being opened. Returns `FALSE` if the check fails (file corrupted or
renamed).

### `MotionKeyWordEncode` / `MotionKeyWordDecode` (`src/app/config/fileread.cpp:6435`, `6474`)

Similar bit-rotation applied to `StartFrame`/`EndFrame` for each motion entry, with
`MotionKeyWord_1`/`MotionKeyWord_2` storing the scrambled key material. Decode verifies
each entry individually and returns `FALSE` on any mismatch.

**Important:** `MotionKeyWordDecode` is only called for model files that have motion
entries (`MotionCount > CHRMOTION_EXT`). Models with only a single static pose have only
`ModelKeyWordDecode` applied.

---

## What Is Encrypted vs. Plaintext

| Asset Type | On-disk format | Protected? | Notes |
|---|---|---|---|
| `.bmp` textures | Raw Windows BMP | No — plaintext | Opened directly with `fopen`/`ReadFile` |
| `.tga` textures | Raw TGA (Targa) | No — plaintext | Opened directly |
| `.jpg` textures | Standard JFIF JPEG | No — plaintext | Opened with `_lopen` in `CJpeg::LoadJPG` |
| `.smd` model mesh | Plain-text ASE-derived format | No — plaintext | Text parser in `smRead3d.cpp` |
| `.smb` skeleton | Plain-text bone format | No — plaintext | Read by `smASE_MergeBone` |
| `.inx` model cache | Binary `smMODELINFO` struct | Partial — keyword obfuscation | Not encryption; just a tamper/rename check |
| `.ini` / `.txt` data scripts | Plain text | No — plaintext | Read with `fopen`/`fgets` |
| Keyboard I/O | Kernel filter hook | Yes — RC4 via npkcrypt | Only applies while `CKeyCrypt` is active |
| `bin/Client/PristonTale.ini` | Binary scrambled | Yes — custom XOR scramble | Not asset data; persisted settings only |
| `.npk` container (retail) | Binary pack archive | Yes (vendor tool) | No `.npk` files are in this source tree |

### Development vs. Retail

The `bin/Client/` directory in this source tree contains **all assets as raw unpacked
files**. This is the development layout. A retail client shipping to end-users would
typically:

1. Run a vendor packing tool (INCA Internet's NPK packer, not present in this tree)
   to bundle textures and models into one or more `.npk` container archives.
2. The game would be relinked with a version of the I/O library that intercepts
   `fopen`/`CreateFile` and maps filenames to entries within the `.npk` archive.
3. The packer can optionally apply RC4 encryption to file contents within the `.npk`
   container (this is what `NPKSECOPT_CRYPTRC4` relates to in the security-option
   sense — the same RC4 algorithm, applied to archived file data rather than keyboard
   events).

**None of this container-based encryption is implemented in the `src/` tree.** The
`NPKSECOPT_CRYPTRC4` and `NPKSECOPT_UPPERCASE` flags are set via `NPKSetSecOpt` and
apply only to the keyboard encryption driver path, not to file I/O.

---

## Anti-Cheat Coupling

The npkcrypt driver is specifically designed to detect and respond to tampering:

### `KEY_LOGGER_INFO` detection

The `FCryptAction` callback (registered via `NPKRegCryptFunc`) receives a `KEY_LOGGER_INFO`
structure that reports:

- `bExistIdtHooker` — a ring-0 IDT hook (rootkit / kernel debugger) was found on
  the keyboard interrupt handler.
- `bExistDebugger` — a user-mode or kernel-mode debugger is attached.

If either flag is `TRUE`, game code is expected to terminate the process immediately.

### `APPCOMPATFLAG` shim guard

`CKeyCrypt::OnLoadKeyCrypt` (`nprotect/PT_KeyCrypt.cpp:37-48`) checks whether the game
executable has an OS-compatibility shim applied (`NPKGetAppCompatFlag`). If a shim is
found, it is cleared and the process is terminated. This prevents attackers from using
the Windows App Compatibility shim engine to intercept or bypass the driver.

### SoftICE detection (via `nProtect/nProtect.cpp`)

The legacy `class nP` (compiled only when `_npGAME_GUARD` is **not** defined) calls
`NPFindSICEProtect()` which loads `npfgmNT.dll` and queries the exported `nPFindSICE`
function to detect the SoftICE kernel debugger (`nprotect/nProtect.cpp:430-446`).

### Build-time gate

The `_nProtect_For_Debug` preprocessor macro causes `nprotect/PT_KeyCrypt.h` to skip the
`#include "npkcrypt.h"` include entirely, allowing debug builds to run without the driver
present on the machine.

For the full anti-cheat picture including XignCode, XTrap, GameGuard, and SEED-128
packet authentication, see [docs/systems/anticheat-and-security.md](../systems/anticheat-and-security.md).

---

## rc4.cpp / rc4.h (nProtect SDK sample only)

`nprotect/rc4.h` and `nprotect/rc4.cpp` provide a self-contained RC4 implementation:

```c
// nprotect/rc4.h
typedef struct rc4_key_st {
    RC4_INT x, y;
    RC4_INT data[256];
} RC4_KEY;

void RC4_set_key(RC4_KEY *key, int len, const unsigned char *data);
void RC4(RC4_KEY *key, unsigned long len,
         const unsigned char *indata, unsigned char *outdata);
```

This is the sample code included with the INCA Internet nProtect SDK. It is **not
referenced by any `src/` file** and is not linked into the game binary. It is kept in the
tree for reference. The actual RC4 used by the kernel driver is internal to
`npkcrypt.sys`.

---

## Tools and Packaging Cross-Reference

| Tool | Asset encryption role |
|---|---|
| `bin/Tools/HashGen.exe` | Computes `game.exe` checksum for the `*CONNECT_CLIENT_CODE` / `*CLSAFE_CODE` startup anti-tamper check. No effect on asset files. |
| `bin/Tools/PsUpdate.exe` | Downloads replacement `game.exe` from a patch server. Does not touch asset files. |
| `bin/Tools/FINDHACK.EXE` | nProtect standalone scanner; detects memory-resident cheats. Launched by `nP::NProtectRun()` (`nprotect/nProtect.cpp:240`). |
| `bin/copyServer.bat` + `bin/serverCopyExclude.txt` | Copies model/map assets from `bin/Client/` to `bin/Server/` but explicitly **excludes** `.bmp`, `.tga`, `.jpg` textures (the server does not render). |

For a detailed description of all tools and their CLI interfaces see
[docs/tools/tools-and-packaging.md](../tools/tools-and-packaging.md).

---

## Cross-Links

- [docs/systems/anticheat-and-security.md](../systems/anticheat-and-security.md) — Full
  coverage of XignCode, XTrap, GameGuard, SEED-128 packet crypto, `KEY_LOGGER_INFO`
  handling, debugger detection, and the CRC-based anti-tamper checks.
- [docs/tools/tools-and-packaging.md](../tools/tools-and-packaging.md) — Detailed
  description of every file in `bin/Tools/`, the nProtect legacy path (`class nP`),
  `CKeyCrypt`, the GameGuard NPGame SDK, `CSAuth` SEED-128, and XignCode / XTrap SDK
  headers.
- [docs/engine/smd-smb-format.md](smd-smb-format.md) — Binary layout of `.smd` mesh
  and `.smb` skeleton files; read by `smRead3d.cpp`.
- [docs/data/character-model-files.md](../data/character-model-files.md) — How
  `smModelDecode` / `AddModelDecode` load the model configuration scripts that reference
  `.smd`, `.smb`, and texture files; the `.inx` caching lifecycle.
