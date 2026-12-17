# Sound System

## Active audio and map-music contract

The current CMake build compiles `src/Sound/Dxwav.cpp` and
`src/presentation/audio/effectsnd.cpp` through the shared game source list in
`cmake/GameSources.cmake`, for both roles. Client startup invokes audio; source
membership is not proof that the server opens an audio device. The client uses
the SDL2 mixer on every platform, independently of the Vulkan renderer (on
Windows SDL provides audio only).
There are no DirectSound objects or multimedia streaming timers in this active
implementation. The older implementation reference below is historical: its
`src/client` paths, COM objects, MMIO streaming, line numbers and client-only
build-membership claims do not describe the current executable. Its sound-code
tables and asset names remain useful content references; the active contract in
this section takes precedence for playback, lifetime and transitions.

### Mixer, decoding and lifetime

`InitDirectSound`, `InitDX_Wav2` and `Init_BGM` retain callable game
names but initialize the same `AudioMixer`, not separate devices. It acquires
`SdlSubsystemLease(SDL_INIT_AUDIO)` and opens one SDL playback device requesting
48,000 Hz, interleaved native-endian float32 stereo, 1,024 samples per callback.
Opening failure releases the lease and returns failure. Shutdown pauses and
stops the streaming thread, locks the device, clears voices and sample buffers, closes it and releases its
lease. It must not terminate video or another SDL subsystem owner's lease.

`src/Sound/AudioMixer.{h,cpp}` decodes and mixes; `Dxwav.cpp` owns the device, the slots and their loading.
`ParseWave` walks RIFF/JODO WAVE chunks using explicit little-endian integers and odd-byte chunk padding; every chunk
must fit in the file, which may hold 12 bytes to 512 MiB. It accepts PCM 8/16/24/32-bit and IEEE float32, 1..8
channels, a positive sample rate and a block alignment at least channels times bytes per sample; incomplete final
frames are discarded and extensible format reads its embedded subformat. `DecodeWave` converts the frames once into a
`SoundData`: one or two channels (mono stays mono, wider sources keep their first two), 16-bit integers for 8- and
16-bit sources (an 8-bit sample `s` becomes `(s - 128) * 256`) and floats for 24-bit, 32-bit and float sources
(non-finite floats become zero). The mix reads these values exactly as the former per-sample conversion did.

The callback mixes only the voices in its active list (a play adds its slot, a voice that ended leaves it): each voice
linearly interpolates at its fractional source-frame cursor, with a loop specialized per storage and channel
count, and the sum is clamped to [-1,1]. One-shot voices stop at the end; looping voices wrap, interpolating across
the last/first frames. The `audio-mixer` test compares every format's mix bit for bit with the former per-sample rule;
32 voices cost about 0.11 ms per 1,024-frame callback (0.39 ms before).

Slots load on jobs. The first `PlayWav`/`PlayWav2` of a slot never loaded reads its `sangJuWav` file on a job; the
play starts when it is loaded if that took under 250 ms (a later sound would be out of place). A slot that failed to
load is not read again. `CreateBufferFromWaveFile2` (ambient loops, SoD announcements, NPC talk) checks that the file
opens, then replaces the slot's sound on a job; a play requested meanwhile starts when it is loaded, whatever the
delay. While a slot loads, `IsPlayWav` reports its pending play, `PlayWav_VolChange` updates it and `StopWav` drops
it. `InitDX_Wav2` decodes the startup sounds across the job workers. `TermDX_Wav` waits for outstanding loads before
closing the device. Distance-attenuated sounds that would play at volume 0 (`CharPlaySound`, `WeaponPlaySound`,
`SkillPlaySound`, and `PlayWaponSoundDirect` at 10 or below, which never played) return before their table search, so
nothing is looked up or loaded for them; volume 0 was -40 dB, not silence.

Music streams from its file (`WaveStream`). `OpenBGM(path)` reads only the header chunks (0.2-0.3 ms for the 17 MB
Ricarten track, which took 24-31 ms to read and decode whole) and replaces the previous stream; failure returns FALSE
without replacing it. `PlayBGM()` rewinds the file, reads one block of 4,096 frames and starts the loop; a streaming
thread owned by the mixer keeps a ring of 65,536 stereo float frames filled, returning to the data's beginning at its
end, so the loop and its interpolation across the last/first frames match a decoded loop. A ring that runs dry leaves
the rest of the callback silent and the cursor in place. `StopBGM()` stops it; `Uninit_BGM()` drops the stream.
`SetVolumeBGM(v)` clamps v to 0..400 and applies `gain = pow(10, (v - 400) / 200)`; zero is -40 dB, not digital
silence, and the gain persists across `OpenBGM` and `PlayBGM`. Normal game music uses v=360 (-4 dB). State changes
take the streaming lock and then the device lock to exclude the streaming thread and the SDL callback. Game-level
music requests and updates are owned by the gameplay thread.

### Map transitions and failure behavior

`WinMain.cpp` starts the initial field track using `PlayBGM_Direct`.
`playmain.cpp` periodically requests the current field's nonzero
`sFIELD::BackMusicCode` using `ChangeBGM`; `BGM_Main` runs from the gameplay
update and also drains the existing SoD voice queue. It is not tied to unlimited
presentation FPS. Track codes index `szMusicFile` (0..11); -1 means stop. Other
negative codes, the null sentinel at 12, and larger indices are rejected before
access. Neither these runtime changes nor mixer operation modify assets.

`ChangeBGM` starts a 3,600 ms fade unless the requested track is already playing.
While a fade is pending, a newer destination replaces only the pending track,
not its deadline. Volume is `360 - floor(elapsedMilliseconds / 10)` until the
deadline. A separate active flag allows a fade at timestamp zero; unsigned
32-bit subtraction handles millisecond wrap for this short interval.
At completion the destination is loaded, gain is restored to **360 before
playback**, then the playing index is published. For -1 it stops instead.
Direct playback cancels an outstanding fade and follows the same load/gain/play
sequence. A failed load stops the previous track, records no playing track and
returns failure for a direct request. Periodic requests may retry the same
destination through another fade; a failed filename is never marked playing.
Disabling `smConfig.BGM_Mode` cancels pending playback and stops music at the
next update. Re-enabling allows subsequent map requests to resume it.

The `bgm-transitions` opt-in gameplay test uses the actual transition functions,
asset decoder and SDL dummy audio device. It checks published track/volume
state, repeated transitions, retargeting, invalid indices, missing-file recovery,
clock zero/wrap and disabling during a fade. It does not measure audible output
quality, OS device latency or playback under real device loss.

## Historical implementation and content reference

## Purpose

The sound system provides all audio output for the Priston Tale Classic client: background music (BGM), 3D-attenuated character/monster effect sounds, weapon swing sounds, footsteps, ambient environment loops, skill sounds, UI interaction sounds, and voice-over "talk" sounds. It is a **client-only subsystem** — no server code references any sound API. The entire system is built on top of DirectSound (dsound.h) and Windows Multimedia I/O (mmsystem.h), with no third-party audio middleware. The codebase contains no `#ifdef` guards separating client and server for sound; server compilation simply never includes these translation units.

The system is split into two layers:

1. **Low-level DirectSound wrapper** (`src/Sound/Dxwav.cpp`): manages the DirectSound object, a global flat array of up to 4096 static sound buffers (`NUM_SOUNDS`), and a separate streaming DirectSoundBuffer for BGM.
2. **Effect/game sound manager** (`src/presentation/audio/effectsnd.cpp`): builds the buffer index table from filesystem discovery at startup, and provides high-level play functions for every audio category.

---

## Key Files

| Path | Role |
|---|---|
| `src/Sound/Dxwav.h` | Public API for the low-level DirectSound layer. Declares all `PlayWav*`, `InitDX_Wav*`, buffer management, BGM streaming functions, and the three `WaveHeader*` structs. |
| `src/Sound/Dxwav.cpp` | Implementation of the DirectSound wrapper. Contains `g_lpDS`, `g_lpSounds[]`, the WAV header parser, streaming BGM engine driven by a multimedia timer callback, and the `mouTH` lip-sync helper. |
| `src/Sound/Wave.h` | MMIO-based WAV file open/read/close/write API (Microsoft sample code, adapted). Used exclusively by the BGM streaming engine in `Dxwav.cpp`. |
| `src/Sound/Wave.cpp` | Implementation of Wave.h. Contains `LSEnable` global (BOOL, set TRUE when the BGM DirectSound instance initialises successfully). |
| `src/client/Sound/SHELL.H` | Compile-time constants for the pan/volume/frequency slider ranges used throughout the audio subsystem (e.g. `MINVOL_TB=0`, `MAXVOL_TB=400`, `PAN_CENTER=400`). |
| `src/client/Sound/STREAM.H` | Constants and the `WAVEINFOCA` struct for the BGM streaming engine (segment count `NUM_BUFFER_SEGMENTS=6`, timer period `PLAYBACK_TIMER_PERIOD=200` ms, oversample factor 4). Also defines `VOL_SHIFT`, `VOL_MULT`, `PAN_SHIFT`, `PAN_MULT` etc. — these are `#define`d a second time locally in `Dxwav.cpp` around line 690. |
| `src/presentation/audio/effectsnd.h` | Declares all game-level sound functions, every `snCHAR_SOUND_*` monster/player code constant, every `SKILL_SOUND_*` code constant, BGM code constants, and the talk-sound extern declarations. |
| `src/presentation/audio/effectsnd.cpp` | Game sound manager: index table construction, all high-level play/stop functions, distance-volume calculation, BGM fade logic, ambient environment sound, footstep logic, talk-sound system. |
| `src/app/sinSubMain.cpp` | Defines `sinSoundWav[]` — the UI/inventory click sound path array indexed by `SIN_SOUND_*` constants. Called via `sinPlaySound()`. |
| `src/game/items/sinItem.h` | Defines `SIN_SOUND_*` constants 0–25 (item equip sounds, potion drinks, coin, repair, sheltom failure, interface open/close). |
| `src/WinInt/WavIntHttp.cpp` | HTTP downloader for NPC talk WAV files. Downloads a zipped WAV from a URL base + filename, unzips into `SaveData\TalkWav\`. |
| `src/WinInt/WavIntHttp.h` | Public interface for the HTTP WAV download system: `CreateWavIntHttp`, `WavIntHttpPush`, `MainWavIntHttp`. |
| `src/game/world/field.h` | `sFIELD::BackMusicCode` — per-field BGM index used by `ChangeBGM()`. `sAMBIENT_POS` — ambient sound position/radius entries per field. |
| `smType.h` (removed; now `src/core/GameUnits.h`) | `smCONFIG::BGM_Mode` — global flag; when 0, BGM is suppressed in `PlayBGM_Direct()` and `ChangeBGM()`. |
| `bin/Client/wav/` | All client-side audio assets. ~1711 WAV files plus 11 BGM (streaming) files. |

---

## Global State (Dxwav.cpp module-level)

| Variable | Type | Meaning |
|---|---|---|
| `g_lpDS` | `LPDIRECTSOUND` | Primary DirectSound object for static SFX buffers. Created in `InitDX_Wav2()` by a direct `DirectSoundCreate` call (`src/Sound/Dxwav.cpp:1004`). |
| `g_lpSounds[NUM_SOUNDS]` | `LPDIRECTSOUNDBUFFER[4096]` | Flat array of all loaded static sound buffers. Index 0 is reserved for the legacy BGM slot. In the current path, indices are assigned sequentially starting at 1 during `InitSoundEffect`. |
| `g_bSoundPresent` | `BOOL` | Set TRUE when `g_lpDS` creation succeeds. All `PlayWav*` functions early-exit if FALSE. |
| `g_bSoundPaused` | `BOOL` | Set externally (e.g. on Alt-Tab via `allWAVE_playORstop`). All `PlayWav*` return TRUE without playing when set. |
| `wav_opt` | `BOOL` | Module-global, default TRUE. If set to 0 before `InitDX_Wav`/`InitDX_Wav2`, the entire sound subsystem is disabled and `g_bSoundPresent` is forced FALSE. |
| `sangJuWav[NUM_SOUNDS][64]` | `char[][]` | Path table populated by `InitSoundEffect`. `sangJuWav[i-1]` is the path for buffer slot `i`. |
| `sangJuWav_F[NUM_SOUNDS]` | `int[]` | Load-on-demand flag per slot. Initialised to `{1,}` (first element 1, rest 0 by C++ default). During `InitSoundEffect` all entries are set to 1, then monster/NPC sound slots (CharSoundCode >= 0x1000) are set back to 0. Value 0 = deferred; 1 = loaded or eager. |
| `numSound` | `int` | Legacy count of pre-loaded sounds; not used in the current path. |
| `dataDir[64]` | `char` | Global char array, **zero-initialised** (empty string). Prepended to WAV paths in `BackMusic_Load` and `InitDX_Wav2` via `strcpy(strFilename, dataDir)`. Because it is empty, WAV paths are used as relative strings directly. Not set anywhere in the active code path. |
| `sangJuWav2[NUM_SOUNDS]` | `char*[]` | Hardcoded array of startup WAV paths (rain, thunder, button clicks, login sounds, etc.) copied into `sangJuWav[0..N]` first by `InitSoundEffect`. |
| `wnameBuf[NUM_SOUNDS]` | `char*[]` | Legacy WAV path list used only by the old `InitDX_Wav` path. Contains `bgm0.wav`, `rain01.wav`, etc. Not used in the current `InitDX_Wav2` path. |
| `rval_g_lpDs` | `HRESULT` | Stores HRESULT from `DirectSoundCreate` called in `InitDirectSound()`. Used **only** by the legacy `InitDX_Wav` path to check sound capability. `InitDX_Wav2` does NOT read this; it calls `DirectSoundCreate` independently. |
| `dsrval_lpDirectSound` | `HRESULT` | HRESULT from the second `DirectSoundCreate` in `InitDirectSound()`. Not used anywhere after that call — the object created is leaked when `Init_BGM` creates a new `lpDirectSound`. |
| `lpDirectSound` | `LPDIRECTSOUND` | Second DirectSound object, used exclusively for BGM streaming. Created in `Init_BGM()` via a fresh `DirectSoundCreate` call (`src/Sound/Dxwav.cpp:1844`). |
| `lpDSBStreamBuffer` | `LPDIRECTSOUNDBUFFER` | The single streaming DirectSoundBuffer for BGM playback. |
| `m_wiWave` | `WAVEINFOCA` | State for the BGM streaming engine (MMIO handle, chunk info, buffer size, write offset, loop flag, end detection). |
| `m_bPlaying` | `BOOL` | TRUE while BGM timer is active. |
| `m_bTimerInit` | `BOOL` | TRUE when the multimedia timer has been set (`timeSetEvent`). |
| `m_uTimerID` | `UINT` | Handle from `timeSetEvent`; killed with `timeKillEvent` in `Uninit_BGM`. |
| `m_lInTimer` | `LONG` | Interlocked spinlock preventing re-entrant timer callbacks. |
| `LSEnable` | `BOOL` (Wave.cpp) | Reflects whether the BGM DirectSound instance initialised. `OpenBGM` and `PlayBGM` both check this before acting. |
| `mouThRead` | `int` | Index of the most-recently-loaded static buffer — used as a marker for the lip-sync feature. |
| `mouThdataOfs` | `BYTE*` | Pointer set to the first chunk of PCM data loaded via `ReadData` when `mouThRead==0`. Set only once (on the first `ReadData` call). Used by `getmouTH()` to sample audio amplitude. |

---

## WAV Header Structs

Defined in `src/Sound/Dxwav.h`. The custom parser handles three RIFF variants because some source WAV files have non-standard chunk layout:

| Struct | DATA field size | Detection | Usage |
|---|---|---|---|
| `WaveHeader0` | 18 bytes | First struct read for all files (largest) | Fallback if `DATA[0]` is not `'d'` or `'f'` |
| `WaveHeader1` | 4 bytes (`"data"`) | `DATA[0]=='d' && DATA[1]=='a'` — standard `"data"` chunk | Standard PCM WAV |
| `WaveHeader2` | 16 bytes (`"fact...data"`) | `DATA[0]=='f' && DATA[1]=='a'` — `"fact"` chunk present | Non-PCM or extended WAV |

Detection logic in `CreateBufferFromWaveFile` (`src/Sound/Dxwav.cpp:345`):

1. Read `WaveHeader0` (18-byte DATA field).
2. If `DATA[0,1] == 'd','a'`: seek to 0 and reparse as `WaveHeader1`.
3. If `DATA[0,1] == 'f','a'`: seek to 0 and reparse as `WaveHeader2`.
4. Otherwise use `WaveHeader0` directly.

The `dwDSize` field in the chosen header provides the PCM data size in bytes.

All struct members are packed with `#pragma pack(1)` / `#pragma pack()`.

---

## Volume, Pan, and Frequency Encoding

All three parameters are passed to `PlayWav*` functions in a game-defined unsigned range and converted to DirectSound's signed range at the call site. The conversion constants are defined in `src/client/Sound/STREAM.H` and also `#define`d locally in `Dxwav.cpp:690`:

| Parameter | Game range | DS formula | DS range |
|---|---|---|---|
| Volume (`dwVol`) | 0–400 | `(dwVol + VOL_SHIFT) * VOL_MULT` = `(dwVol - 400) * 10` | -4000 to 0 centibels |
| Pan (`dwPan`) | 0–800 | `(dwPan + PAN_SHIFT) * PAN_MULT` = `(dwPan - 400) * 10` | -4000 (full left) to +4000 (full right) |
| Frequency (`dwfreq`) | 441–4410 | `dwfreq * FRQ_MULT` = `dwfreq * 10` | 4410–44100 Hz |

Default call parameters: `dwVol=400` (maximum, 0 dB), `dwfreq=2205` (×10 = 22050 Hz native playback). Sounds recorded at 44100 Hz cannot be played at true pitch without passing `dwfreq=4410`.

---

## Low-Level API (src/Sound/Dxwav.h / Dxwav.cpp)

### Initialisation and Teardown

```
void InitDirectSound()                 // Called from WinMain before InitSoundEffect.
                                       // Calls DirectSoundCreate TWICE:
                                       //   rval_g_lpDs = DirectSoundCreate(..., &g_lpDS, ...)
                                       //   dsrval_lpDirectSound = DirectSoundCreate(..., &lpDirectSound, ...)
                                       // Purpose: pre-create COM objects to avoid delays
                                       // at first actual use ("pluto channel" optimization).
                                       // CAUTION: InitDX_Wav2 and Init_BGM each call
                                       // DirectSoundCreate again, overwriting g_lpDS and
                                       // lpDirectSound — the objects created here are LEAKED.
                                       // (src/Sound/Dxwav.cpp:1921)

BOOL InitDX_Wav(HWND g_hwnd)          // LEGACY init path. Checks rval_g_lpDs, uses wnameBuf[].
                                       // Not called in the current build; InitSoundEffect calls Wav2.

BOOL InitDX_Wav2(HWND g_hwnd)         // Current init: calls DirectSoundCreate independently
                                       // (ignores rval_g_lpDs), nulls all g_lpSounds[], loads
                                       // sangJuWav[] buffers where F==1, then calls Init_BGM(hwnd).
                                       // (src/Sound/Dxwav.cpp:990)

void TermDX_Wav()                      // Releases legacy path buffers and g_lpDS.
void TermDX_Wav2()                     // Releases all g_lpSounds[] + g_lpDS, calls Uninit_BGM().
                                       // (src/Sound/Dxwav.cpp:1069)
```

`InitSoundEffect(HWND)` in `effectsnd.cpp` is the actual startup entry point. It populates `sangJuWav[]`, then calls `InitDX_Wav2`.

### Buffer Management

```
BOOL CreateBufferFromWaveFile(char* FileName, DWORD dwBuf)
    // Opens FileName, detects header variant, calls CreateSoundBuffer then ReadData.
    // Also sets mouThRead = dwBuf and (on first call when mouThRead==0) sets mouThdataOfs.
    // Returns FALSE silently on file-not-found; buffer slot stays NULL.
    // src/Sound/Dxwav.cpp:345

BOOL CreateBufferFromWavBUF(unsigned char* wavBUf, unsigned int dwBuf)
    // Same logic but reads from in-memory buffer instead of file.
    // src/Sound/Dxwav.cpp:520

BOOL CreateBufferFromWaveFile2(char* FileName, int sbufN)
    // Stops any playing sound at sbufN, frees old buffer, calls CreateBufferFromWaveFile.
    // Used for one-shot replacement (ambient, streaming short sounds, talk WAVs).
    // src/Sound/Dxwav.cpp:1088

BOOL sBufferClear(int sbufN)
    // Releases g_lpSounds[sbufN] and sets it NULL.
    // src/Sound/Dxwav.cpp:1104
```

### Play Functions

```
BOOL PlayWav(DWORD dwSound, DWORD dwFlags=0, DWORD dwVol=400, DWORD dwfreq=2205)
    // Plays only if buffer is NOT already playing. dwFlags=0 → one-shot; dwFlags=1 → loop.
    // Lazy-loads via chk_load_sangJuWav if sangJuWav_F[dwSound-1]==0.
    // Special case: dwSound==0 resets play position to 0 (can restart the legacy BGM slot).
    // src/Sound/Dxwav.cpp:706

BOOL PlayWav2(DWORD dwSound, DWORD dwFlags=0, DWORD dwVol=400, DWORD dwfreq=2205)
    // If already playing, resets position to 0 and replays immediately (no skip).
    // This is the primary play function used by most of effectsnd.cpp.
    // src/Sound/Dxwav.cpp:744

BOOL PlayWav3(DWORD dwSound, DWORD dwFlags=0, DWORD dwVol=400, DWORD dwfreq=2205, DWORD dwPan=400)
    // Like PlayWav2 but also sets stereo pan. dwPan=0 full left, 400 center, 800 full right.
    // src/Sound/Dxwav.cpp:795

BOOL PlayWav_VolChange(DWORD dwSound, DWORD dwVol=400)   // Change volume while playing
BOOL PlayWav_FrequencyChange(DWORD dwSound, DWORD dwfreq=2205) // Change pitch while playing
BOOL PlayWav_PanChange(DWORD dwSound, DWORD dwPan=400)   // Change pan while playing
BOOL IsPlayWav(DWORD dwSound)          // Returns TRUE if buffer is currently playing
BOOL StopWav(int i)                    // Stops buffer i
BOOL StopAllWav()                      // Stops all NUM_SOUNDS buffers
void allWAVE_playORstop(int flag)      // flag=0: stop all; flag≠0: restart buffer 0 (legacy BGM)
```

### Lazy Loading

Monster/character sound buffers are deferred. During `InitSoundEffect`, all monster-category paths (CharSoundCode >= 0x1000) are registered with `sangJuWav_F[slot] = 0`. When `PlayWav` or `PlayWav2` is called for any slot, `chk_load_sangJuWav(dwSound)` fires:

```c
// src/Sound/Dxwav.cpp:59
int chk_load_sangJuWav(int wavN) {
    if(sangJuWav_F[wavN-1] == 1) return 1;  // already loaded
    sangJuWav_F[wavN-1] = 1;
    CreateBufferFromWaveFile(sangJuWav[wavN-1], wavN);
    return 1;
}
```

Note: `chk_load_sangJuWav` is called for EVERY `PlayWav`/`PlayWav2` invocation (not just deferred ones), so it is on the hot path. The early-exit on flag==1 is the common case.

### Lip Sync Helper

```c
BYTE getmouTH()   // src/Sound/Dxwav.cpp:1210
```

Reads a single PCM byte from `mouThdataOfs[pos]` where `pos` is the current play cursor position of `g_lpSounds[0]` (buffer 0, the legacy BGM slot). The raw byte amplitude approximates mouth-open level for a character lip-sync animation system.

Caveats:
- `mouThdataOfs` is set only on the very first `ReadData` call (when `mouThRead==0`). If the first loaded buffer is not buffer 0, the pointer points into a non-BGM buffer's data while `get_pos(0)` queries buffer 0's cursor — a mismatch. In practice, `sangJuWav2[0]` = "wav\\rain01.wav" is the first buffer loaded at index 1, setting `mouThRead=1` and leaving `mouThdataOfs` set from that buffer's PCM data. Buffer 0 is the legacy BGM slot.
- **Dead code**: `getmouTH()` has no callers anywhere in the source tree (confirmed by exhaustive grep across `src/**/*.cpp` and `src/**/*.h`). The function is defined at `src/Sound/Dxwav.cpp:1210` and declared at `src/Sound/Dxwav.h:148` (comment: "입의 움직임을 알기위한것" — "for knowing mouth movement"), but it is never invoked. The lip-sync animation concept was never wired up to the character rendering code.

---

## BGM Streaming Engine

BGM uses a completely separate DirectSound object (`lpDirectSound`, `DSSCL_PRIORITY`) and buffer (`lpDSBStreamBuffer`). It streams WAV data via MMIO and a multimedia timer, supporting seamless looping.

### BGM Files

BGM tracks are stored as `.bgm` files in `bin/Client/wav/BGM/` and `bin/Client/wav/Sod/BGM/`. The `.bgm` extension is cosmetic — they are standard PCM WAV files opened via `mmioOpen`. The streaming engine requires `WAVE_FORMAT_PCM`; non-PCM formats are rejected at `SetupStreamBuffer` (`src/Sound/Dxwav.cpp:1725`).

### Key Functions

```
BOOL Init_BGM(HWND hwnd)
    // Calls DirectSoundCreate to create lpDirectSound (DSSCL_PRIORITY).
    // Sets LSEnable = TRUE on success.
    // Called from InitDX_Wav2 at the end of sound init.
    // src/Sound/Dxwav.cpp:1826

void Uninit_BGM(void)
    // Kills timer, stops/releases stream buffer and lpDirectSound.
    // Busy-waits for timer callback to exit before releasing.
    // src/Sound/Dxwav.cpp:1886

BOOL OpenBGM(LPSTR lpszFileName)
    // Stops existing stream if open, calls SetupStreamBuffer.
    // Returns TRUE even if LSEnable==FALSE (silently does nothing).
    // src/Sound/Dxwav.cpp:1697

void PlayBGM(void)
    // Resets stream to start, calls lpDSBStreamBuffer->Play(LOOPING), starts multimedia timer.
    // src/Sound/Dxwav.cpp:1775

void StopBGM(void)
    // Calls LSStopBackground(0).
    // src/Sound/Dxwav.cpp:1810

void SetVolumeBGM(DWORD dwVol)
    // Applies volume in 0–400 range while playing: SetVolume((dwVol+VOL_SHIFT)*VOL_MULT).
    // src/Sound/Dxwav.cpp:1816
```

### Streaming Buffer Layout

Buffer size = `nAvgBytesPerSec * (NUM_BUFFER_SEGMENTS * PLAYBACK_TIMER_PERIOD / 10) / 100`
= `nAvgBytesPerSec * (6 * 200 / 10) / 100` = `nAvgBytesPerSec * 1.2` seconds.

(`src/Sound/Dxwav.cpp:1739`)

The multimedia timer fires every `PLAYBACK_TIMER_PERIOD / PLAYBACK_OVERSAMPLE = 200 / 4 = 50 ms`. Each callback (`LSTimeRunFuncForDSound`, `src/Sound/Dxwav.cpp:1469`) uses `InterlockedExchange(&m_lInTimer, TRUE)` as a re-entry guard, calculates how much of the buffer has been played since the last call, and fills the consumed region from the MMIO WAVE file. When the file end is reached and `bLoopFile=TRUE` (always set for BGM), `WaveStartDataRead` is called to seek back to the data chunk start. Silence fill value: 128 for 8-bit PCM, 0 for 16-bit PCM.

---

## Effect Sound Manager (src/presentation/audio/effectsnd.cpp)

### Buffer Index Layout

`InitSoundEffect` fills `sangJuWav[]` sequentially starting at `LoadSoundNum=0`. The base indices for each category are stored in module-level `int` variables:

```
LoadSoundNum starts at 0
  → sangJuWav2[] entries (startup WAVs: rain, thunder, button, login, etc.)
  → Monster/NPC/Player effect WAVs discovered by FindFirstFile (snFindEffects table; snFIND_EFFECT_MAX is its size)
  → Weapon swing WAVs (wav\Effects\weapon\*.wav)

sinSoundNum = LoadSoundNum + 1   (base index for sinbaram UI sounds)
  → sinSoundWav[] entries (item equip, potion, coin, interface sounds)

esSoundNum = LoadSoundNum + 1    (base index for esSoundWav[] effects)
  → esSoundWav[] entries (footsteps, events, ambient markers)
  AmbientSoundNum  = esSoundNum + AMBIENT_SOUND_NUM  (= esSoundNum + 9)
  AmbientSoundNum2 = esSoundNum + AMBIENT_SOUND_NUM2 (= esSoundNum + 5)
  ContinueSoundNum = esSoundNum + CONTINUE_SOUND_NUM (= esSoundNum + 17)

SkillSoundNum = LoadSoundNum + 1 (base index for SkillSoundWav[])
  → SkillSoundWav[] entries
```

All category base offsets use `LoadSoundNum + 1` (not +0) to preserve slot 0 for the legacy BGM. Individual sounds are played as `PlayWav2(BaseNum + RelativeIndex, ...)`.

(`src/presentation/audio/effectsnd.cpp:827–854`)

### Effect Sound Tables

```c
// src/presentation/audio/effectsnd.cpp:378
#define snEFFECT_MAX    4096

snEFFECT snEffect[snEFFECT_MAX];       // Monster/player character sounds
int snEffectCnt;

snEFFECT snEffectWeapon[snEFFECT_MAX]; // Weapon swing sounds
int snEffectWeaponCnt;
```

`snEFFECT` struct (`src/presentation/audio/effectsnd.cpp:27`):

| Field | Type | Meaning |
|---|---|---|
| `RealSoundNum` | `DWORD` | Absolute index into `g_lpSounds[]` / `sangJuWav[]` |
| `CharSoundCode` | `DWORD` | `snCHAR_SOUND_*` constant identifying which entity this sound belongs to |
| `MotionState` | `DWORD` | `CHRMOTION_STATE_*` value matched from WAV filename prefix (`attack`, `damage`, `dead`, `neutral`, `move`, `disappear`, `change`, `skill`, `hammer`) |
| `WeaponState` | `DWORD` | Weapon type code 1–18 (only used in `snEffectWeapon`; 0 in `snEffect`) |

### Filesystem Discovery (InitSoundEffect)

For each entry in `snFindEffects` (`snFIND_EFFECT_MAX` entries, the size of its initializer, both declared in
`effectsnd.h`), `FindFirstFile(path + "*.wav")` is called. A folder may serve several codes (the Ice Goblin plays
`HEAVYGOBLIN\`), a code has one folder. Every monster folder under `wav\Effects\monster\` has its code: those of the
later monsters (Ice Mine to Sea of Abyss and their bosses, Heart of Fire, Crystal Nest and the event monsters) are
`snCHAR_SOUND_<FOLDER>` from 0x2500 on, and the server's `dwCharSoundCode[]` names each by its folder, so a monster's
`*효과음` is its folder's name (`CharSoundCodeOfName`). The Land of Nurwn monsters keep theirs in `wav\Effects\<name>\`
(Deius, Grangium, Oblanko, Raeda, Roblanko, Sylers, Tees, Toos; codes 0x2A50 to 0x2AC0). The client loads about 2,500
sounds, under both limits; the test `monster-sounds` checks that every original monster definition whose sound name has
a folder plays it, and that each Land of Nurwn name plays its folder. Discovery stops when `snEffect` or the sound slots are full (no entry is written past either). Every `.wav` found is:

1. Added to `sangJuWav[LoadSoundNum]` with full relative path.
2. Parsed for motion state by matching the filename prefix against `snFindEffectsMotion[9]`:

| Prefix | Motion State |
|---|---|
| `attack` | `CHRMOTION_STATE_ATTACK` |
| `damage` | `CHRMOTION_STATE_DAMAGE` |
| `dead` | `CHRMOTION_STATE_DEAD` |
| `neutral` | `CHRMOTION_STATE_STAND` |
| `move` | `CHRMOTION_STATE_WALK` |
| `disappear` | `CHRMOTION_STATE_WARP` |
| `change` | `CHRMOTION_STATE_WARP` |
| `skill` | `CHRMOTION_STATE_SKILL` |
| `hammer` | `CHRMOTION_STATE_HAMMER` |

(`src/presentation/audio/effectsnd.cpp:290`)

3. Registered in `snEffect[snEffectCnt]` with `RealSoundNum = LoadSoundNum + 1`.
4. If the entity's `CharSoundCode >= 0x1000` (all monsters/NPCs), `sangJuWav_F[slot] = 0` (deferred load).

Weapon sounds are discovered similarly from `wav\Effects\weapon\*.wav` using `snFindEffectsWeapon[18]` for substring-based type matching (`src/presentation/audio/effectsnd.cpp:303`).

### Sound Category Constants

#### Character Sound Codes (`snCHAR_SOUND_*`) — defined in `src/presentation/audio/effectsnd.h`

| Range | Category |
|---|---|
| `0x0001`–`0x0008` | Player classes: Fighter(1), Archer(3), Mechanician(2), Pikeman(4), Atalanta(5), Knight(6), Magician(7), Priestess(8) |
| `0x1000`–`0x10D0` | Zone 1 monsters: Cyclops, HobGoblin, Imp, MiniG, Plant, Skeleton, Zombi, Obit, Hopt, Bargon, Leech, Mushroom, Arma, Scorpion |
| `0x1100`–`0x11E0` | Zone 2 monsters: HeadCutter through Wolverlin |
| `0x1200`–`0x12F0` | Zone 3 monsters: Rabie through Berserker |
| `0x1300`–`0x13F0` | Additional monsters: IronGuard, Fury, Sliver, Hungky, Ratoo, StygianlLord, Omicron, DMachine, Metron, MrGhost, VampiricBat, MireKeeper, Muffin, SolidSnail, Beevil, DireBee |
| `0x1400`–`0x1470` | Castle/dungeon monsters: Nightmare, StoneGolem, ThornCrawler, HeavyGoblin, EvilPlant, HauntingPlant, DarkKnight, GuardianSaint |
| `0x1500`–`0x15F0` | Boss-tier: ChainGolem, DeadZone, Grotesque, HyperMachine, IronFist, Morgon, Mountain, Rampage, RunicGuardian, Sadness, TowerGolem, VampricBee, VampricMachine, Omu, AvelinArcher, AvelinQueen |
| `0x1600`–`0x1680` | Ice zone monsters: Babel, Mystic, IceGoblin, ColdEye, Frozen, IceGolem, Frost, ChaosCara, DeathKnight |
| `0x1700`–`0x1750` | Grendal-call monsters: GreateGreven, Lizardfolk, M_Lord, Spider, Stingray, Strider |
| `0x1800`–`0x18E0` | Phase 2 boss: TurtleCannon, DevilBird, BlizzardGiant, Kelvezu, DarkPhalanx, BloodyKnight, Chimera, FireWorm, HellHound, DarkGuard, DarkMage, Mokova, TempleGuard, Seto, KingSpider |
| `0x18F0`–`0x1990` | Revived player-class enemies + DeadHopt, DeadKingHopy, Gorgon, HoboGolem |
| `0x19B0`–`0x19F0` | Bellatra dungeon: Niken, Mimic, KingBat, GoblinShaman, Hest |
| `0x2100`–`0x2180` | Tower of Babel: Ruca, NazSenior, Igolation, Kakoa, Sprin, UndeadMaple, Xetan, BebéChick, PapaChick |
| `0x1A00` | WorldCup event monster |
| `0x2010`–`0x2030` | NPCs: Morif, Mollywolf, SkillMaster, MagicMaster |
| `0x3010`–`0x3030` | Summon monsters: S_Wolverlin, S_MetalGolem, S_FireElemental |
| `0x5010`–`0x5030` | Castle objects: Door, Crystal_R/G/B/N, Tower_B |
| `0x5100`–`0x5120` | Siege soldiers A/B/C |
| `0x5130` | Watermelon event |
| `0x5140`–`0x53A0` | SoD summon monsters (40+ entries, "S_" prefix variants) |

Each code occupies 0x10 steps to allow up to 16 sub-codes without collision.

#### BGM Codes (`BGM_CODE_*`) — defined in `src/presentation/audio/effectsnd.h`

Mapped to `szMusicFile[]` in `effectsnd.cpp:1571`. The array is **0-indexed** and `BGM_CODE_*` constants equal their array index directly. Index 0 contains "Field - Desert - Pilgrim.bgm" but no BGM_CODE maps to 0 — it is an unreachable phantom entry.

| Code | Value | `szMusicFile[Value]` |
|---|---|---|
| `BGM_CODE_CUSTOM` | -1 | (stop — `PlayBGM_Direct` skips when MusicNum<0) |
| `BGM_CODE_TOWN1` | 1 | `wav\bgm\Town - Tempskron_Stronghold.bgm` |
| `BGM_CODE_TOWN2` | 2 | `wav\bgm\Town 1 - Tempskron_Ricarten - When wind comes-o.bgm` |
| `BGM_CODE_VILLAGE` | 3 | `wav\bgm\wind loop.bgm` |
| `BGM_CODE_FOREST` | 4 | `wav\bgm\Field - Forest - DarkWood.bgm` |
| `BGM_CODE_DUNGEON` | 5 | `wav\bgm\Dungeon - Gloomy Heart.bgm` |
| `BGM_CODE_FILAI` | 6 | `wav\bgm\Town 2 - Morion_Philliy - Voyage above the Clouds.bgm` |
| `BGM_CODE_SOD1` | 7 | `wav\Sod\BGM\Stage_Play1.bgm` |
| `BGM_CODE_SOD2` | 8 | `wav\Sod\BGM\Stage_Play1.bgm` (same as SOD1 — commented "임시 2번 더미" = "temporary #2 dummy") |
| `BGM_CODE_SOD3` | 9 | `wav\Sod\BGM\Stage_Play3.bgm` |
| `BGM_CODE_DESERT` | 10 | `wav\bgm\Field - Desert - Pilgrim.bgm` |
| `BGM_CODE_ICE` | 11 | `wav\bgm\Ice 1.bgm` |

`BGM_CODE_SOD2` deliberately reuses Stage_Play1.bgm. The source comment confirms this is intentional temporary filler, not a bug. `BGM_CODE_DESERT=10` and `szMusicFile[0]` both point to Desert, but only index 10 is reachable via `BGM_CODE_DESERT`.

`sFIELD::BackMusicCode` holds the appropriate `BGM_CODE_*` for each field. `playmain.cpp` reads it and calls `ChangeBGM()` when the player enters a new field.

### BGM Fade Logic (`ChangeBGM` / `BGM_Main`)

`ChangeBGM(MusicNum)` does not immediately switch music. It sets `NextMusicNum` and records `dwFadeStartTime = dwPlayTime` (if not already fading). The per-frame `BGM_Main()` function (called from `playmain.cpp`) then:

1. Computes elapsed fade volume: `vol = 360 - (dwPlayTime - dwFadeStartTime) / 10`.
2. Calls `SetVolumeBGM(vol)` each frame until `vol <= 0`.
3. At fade-out completion, opens and plays `szMusicFile[NextMusicNum]` (or calls `StopBGM()` if `NextMusicNum < 0`).
4. Resets `dwFadeStartTime = 0` and `PlayingBgmNum = NextMusicNum`.

The fade duration is approximately 3.6 seconds (360 vol units × 10 ms/unit = 3600 ms, assuming `dwPlayTime` increments by 1 per millisecond).

`BGM_Main()` also calls `esContSound()` on every invocation (every frame) to drain the SoD sound queue.

(`src/presentation/audio/effectsnd.cpp:1636`)

---

## High-Level Play Functions (effectsnd.cpp)

### Character Sound

```c
int CharPlaySound(smCHAR *lpChar, DWORD motionOverride = 0)
```

Selects which sound to play for a character's current motion state:

The implementation is `src/presentation/audio/effectsnd.cpp`. A zero override
uses `MotionInfo->State`; a nonzero override selects that state for this sound
request only. The network warp/restart effects pass `CHRMOTION_STATE_RESTART`
explicitly. They do not mutate the immutable cached motion record or change the
actor's animation state. Distance, job/monster selection, candidate randomization
and frequency rules below apply to the selected sound state.

1. Computes squared Euclidean distance from `lpCurPlayer` to `lpChar` in fixed-point space, divides by 1100, clamps to 0–400 to get `vol`. Result 400 = at player position; 0 = beyond range.
2. Walk/run sounds are suppressed when `vol < 300` (only very close characters audible while walking).
3. Determines `dwCharSoundCode`: for players (`smCHAR_STATE_USER`) uses `smCharInfo.JOB_CODE`; for monsters uses `smCharInfo.dwCharSoundCode`.
4. If `CHRMOTION_STATE_RESTART`: plays `esSoundWav[6]` (fieldstart.wav) and returns.
5. Walk/run: both map to `CHRMOTION_STATE_WALK` for sound lookup.
6. If motion is `CHRMOTION_STATE_ATTACK` and `wPlayClass[0] == MONSTER_CLASS_HAMMER`, overrides to `CHRMOTION_STATE_HAMMER`.
7. Searches `snEffect[]` for all matching `{CharSoundCode, MotionState}` entries. Collects up to 32 candidates in `CodeBuff[]`.
8. If multiple matches exist, picks one at random with `rand() % CodeBuffCnt`.
9. Frequency is scaled by `wPlayClass[1]` (monster size/scale):
   - Small monsters (`wPlayClass[1] < fONE`): `Feq = 3600` (higher pitch)
   - Large monsters (`wPlayClass[1] > 2*fONE`): `Feq = 1400` (lower pitch)
   - Default: `Feq = 2205`
   - Player with `SizeLevel >= 0x1000`: `Feq = 2800`

```c
int WeaponPlaySound(smCHAR *lpChar)  // effectsnd.cpp:1361
```

Determines weapon type from `dwActionItemCode` and `sItem[].Class`, maps to a weapon state code (1–18 in `snFindEffectsWeapon`), plays a random matching sound from `snEffectWeapon[]`.

On critical hit condition (`AttackCritcal > 0` or `AttackCritcal >= 0` AND `AttackEffect`), additionally plays weapon state 16 ("critical hit"). Miss conditions (`AttackCritcal < 0`) play state 12 or 13 (one-hand or two-hand miss) without entering the weapon-type switch.

### Distance Volume Calculation

```c
int GetDistVolume(int dx, int dy, int dz)   // effectsnd.cpp:1670
```

```c
x = (lpCurPlayer->pX - dx) >> FLOATNS;
y = (lpCurPlayer->pY - dy) >> FLOATNS;
z = (lpCurPlayer->pZ - dz) >> FLOATNS;
vol = (x*x + z*z + y*y) / 1100;
if (vol > 400) vol = 400;
return 400 - vol;
```

Result 400 = at player position (full volume); result 0 = at or beyond audible range.

Companion `GetDistVolume2(dx,dy,dz,round)` subtracts `round*round` from the squared distance before dividing, for circular ambient objects (`src/presentation/audio/effectsnd.cpp:~1040`).

### Skill Sounds

```c
int SkillPlaySound(DWORD dwCode, int x, int y, int z, int Flag=0)  // effectsnd.cpp:1158
```

Searches `SkillSoundWav[]` (a `{szFile, dwCode}` array) for matching `dwCode`, computes distance volume, plays via `PlayWav2(SkillSoundNum + index, Flag, vol, 2205)`. `Flag=1` loops the sound.

Over 130 `SKILL_SOUND_*` constants (defined in `src/presentation/audio/effectsnd.h:317–557`) cover all skills for all classes.

```c
int SkillStopSound(DWORD dwCode)  // effectsnd.cpp:1175
```

Stops the buffer associated with the skill code.

### Footstep Sounds

```c
int PlayFootStep(smCHAR *lpChar)  // effectsnd.cpp:1225
```

Chooses footstep sample set based on `StageField[lpChar->OnStageField]->State` and water height:

| Condition | esPlaySound offset | WAV files |
|---|---|---|
| In water (`WaterHeight` between pY and pY+32*fONE) | 14, 15, or 16 (cycling) | inwater 1/2/3.wav |
| `FIELD_STATE_VILLAGE` or `FIELD_STATE_RUIN` | 2, 3, or 4 (random) | stonerun1/2/3.wav |
| `FIELD_STATE_FOREST` or `FIELD_STATE_DESERT` | 0 or 1 (random) | step01/02.wav |
| `FIELD_STATE_DUNGEON` | 11, 12, or 13 (random) | stone-dun1/2/3.wav |

Water footsteps use `FootStepCount&1` as a gate — only every-other call produces a sound. The cycle index is `(FootStepCount>>1)%3`.

### Ambient Sounds

Two concurrent ambient layers:

**Layer 1 (environment loop):** `esPlayEffectBgm(int Num)` plays `szAmbientSound[Num]` looping at volume 400 in buffer slot `AmbientSoundNum` (= `esSoundNum + 9`). Called from `playmain.cpp` based on field type. `Num=-1` stops it. 13 entries in `szAmbientSound[]`: town, forest-day, forest-night, ruin wind, desert wind, dungeon, temple, cave, dark sanctuary, iron (×2), Babel approach, icewind. (`src/presentation/audio/effectsnd.cpp:448`)

**Layer 2 (object-attached):** `esPlayObjectSound2(AmbNum, round, x, y, z)` plays from `szAmbientSound2[AmbNum]` in slot `AmbientSoundNum2` (= `esSoundNum + 5`), with volume attenuated by `GetDistVolume2`. 27 entries in `szAmbientSound2[]`: stone-mill, dungeon pump/spin sounds, lake, mystic (×2), ship swinging, stream, town bells (×2), town spin, waterfall, etc. (`src/presentation/audio/effectsnd.cpp:953`)

`sFIELD::AmbientPos[]` (up to 80 entries per field) stores object ambient sound positions. `sFIELD::PlayAmbient()` iterates them and calls `esPlayObjectSound2`.

### UI/Inventory Sounds (`sinPlaySound`)

```c
int sinPlaySound(int Num, int Volume=400)  // effectsnd.cpp:875
```

Plays `g_lpSounds[sinSoundNum + Num]` where `sinSoundWav[]` maps `Num` to paths in `Image\SinImage\Sound\`. 26 sounds (0–25) for item equip clicks, potion drinks, coin collect, interface open/close, repair, sheltom failure.

### One-shot Effect Sounds (`esPlaySound`)

```c
int esPlaySound(int Num, int Volume)               // effectsnd.cpp:886
int esPlaySound(int Num, int Volume, int SampleRate) // effectsnd.cpp:895
```

Play `esSoundWav[Num]` via `PlayWav2(esSoundNum+Num, ...)`. 26 entries (0–25): footsteps (0–4), stone-mill ambient (5), field-start fanfare (6), level-up sound (7), hosound (8), tempskron-town (9), Figon impact (10), dungeon footsteps (11–13), water footsteps (14–16), SoD turn (18), SoD item (19), meteo (20–21), sheltom break (22), fireworks (23–25).

(`src/presentation/audio/effectsnd.cpp:394`)

### SoD (Seal of Darkness) Sounds

`esPlayContSound(SoundNum)` enqueues an index into a ring buffer (`ContSoundBuff[8]`, mask `CONT_SOUND_MASK`). `esContSound()` (called from `BGM_Main` every frame; internally it only acts every 8th call via `(ContSoundCount & 0x7) != 0`) dequeues and plays via `szSodSound[]` into buffer slot `ContinueSoundNum`. These are voice-over announcements for SoD rounds and outcomes.

(`src/presentation/audio/effectsnd.cpp:1101`)

### Talk Sounds (NPC Voice-Over)

The talk sound system matches NPC chat text to a pre-recorded WAV file:

```c
int  FindTalkSound(char *lpSrcMessage)  // effectsnd.cpp:1707
void PlayTalkSound(void)                // effectsnd.cpp:1743
void StopTalkSound(void)                // effectsnd.cpp:1765
int  IsPlayTalkSound(void)              // effectsnd.cpp:1728
```

`FindTalkSound` computes `GetSpeedSum(lpSrcMessage)` (a checksum of the message string), converts it to decimal as `g_szTalkSoundName` (e.g., `"12345678.wav"`), and checks if `wav\Talk\<checksum>.wav` exists locally. Note: the constant is misspelled in source: `TALK_SOUND_DIRECOTRY` (missing 'E' in "DIRECTORY"). If found, `PlayTalkSound` calls `CreateBufferFromWaveFile2(g_szTalkSoundFullName, s_TalkSoundBuffNum)` and plays via `PlayWav2`. The buffer slot `s_TalkSoundBuffNum` is allocated lazily from `LoadSoundNum` on first use.

If not found locally, in `netplay.cpp` (confirmed via string search): `WavIntHttpPush(szDownName)` queues the filename for HTTP download to `SaveData\TalkWav\` (zipped format, unzipped by `ZipLib`). The HTTP download system (`CreateWavIntHttp`, `WavIntHttpPush`) requires a non-NULL `g_hInternetOpen` and a URL base. Both are fully configured in the classic build: `src/app/WinMain.cpp:3219` calls `CreateWinIntThread()` unconditionally at startup, which opens `g_hInternetOpen = InternetOpen("WinThrHttp", INTERNET_OPEN_TYPE_PRECONFIG, ...)` (`src/WinInt/WinIntThread.cpp:41`) and then calls `CreateWavIntHttp("http://211.39.144.158/NPCSound/")` (`src/WinInt/WinIntThread.cpp:62`). The URL base is therefore hardcoded to `http://211.39.144.158/NPCSound/` and is active whenever `CreateWinIntThread` succeeds. The server at that IP is not expected to be reachable today (it was the original publisher's internal server), but the download path is unconditionally armed in the shipped binary.

---

## Initialisation Flow

```
WinMain (Winmain.cpp)
  ├─ InitDirectSound()              // Pre-creates g_lpDS and lpDirectSound COM objects
  │                                 // (stored HRESULTs used only by legacy path; both
  │                                 // objects are leaked when InitDX_Wav2/Init_BGM run)
  └─ InitSoundEffect(hwnd)         // effectsnd.cpp:741
       ├─ Set all sangJuWav_F[i] = 1 (eager)
       ├─ Copy sangJuWav2[] (startup WAVs) into sangJuWav[0..N]
       ├─ FindFirstFile loop over snFindEffects[snFIND_EFFECT_MAX]:
       │    for each *.wav: register sangJuWav[], mark F=0 if code≥0x1000, fill snEffect[]
       ├─ FindFirstFile on weapon directory: fill snEffectWeapon[]
       ├─ Copy sinSoundWav[] (UI item sounds) at sinSoundNum
       ├─ Copy esSoundWav[] (footsteps/events) at esSoundNum
       ├─ Copy SkillSoundWav[].szFile at SkillSoundNum
       ├─ Compute AmbientSoundNum, AmbientSoundNum2, ContinueSoundNum offsets
       └─ InitDX_Wav2(hwnd)        // Dxwav.cpp:990
            ├─ DirectSoundCreate → g_lpDS (fresh, independent call)
            ├─ SetCooperativeLevel(DSSCL_NORMAL)
            ├─ CreateBufferFromWaveFile for each sangJuWav[i-1] where F==1
            └─ Init_BGM(hwnd)      // Dxwav.cpp:1826
                 ├─ lpDirectSound = NULL (discards object from InitDirectSound)
                 └─ DirectSoundCreate → lpDirectSound (fresh, DSSCL_PRIORITY)
```

### Shutdown

```
WinMain cleanup
  └─ CloseSoundEffect()            // effectsnd.cpp:865
       └─ TermDX_Wav2()            // Dxwav.cpp:1069
            ├─ PlayWav_VolChange(i, 0) then Release() for all g_lpSounds[]
            ├─ g_lpDS->Release()
            └─ Uninit_BGM()        // Kills timer, releases stream buffer + lpDirectSound
```

---

## Per-Frame Update

`BGM_Main()` must be called once per render frame from `playmain.cpp`. It handles:
1. BGM fade-out/switch logic.
2. `esContSound()` — SoD voice queue drain (acts every 8 calls internally).

`CharPlaySound(lpChar)` is called from `character.cpp` during each character's per-frame update for motion-state sound triggering.

---

## Data File Layout (`bin/Client/wav/`)

```
bin/Client/wav/
├─ BGM/                  # .bgm files (PCM WAV, streaming, ~2–5 MB each)
│                        # Town - Tempskron_Stronghold.bgm
│                        # Town 1 - Tempskron_Ricarten - When wind comes-o.bgm
│                        # wind loop.bgm
│                        # Field - Forest - DarkWood.bgm
│                        # Dungeon - Gloomy Heart.bgm
│                        # Town 2 - Morion_Philliy - Voyage above the Clouds.bgm
│                        # Field - Desert - Pilgrim.bgm
│                        # Ice 1.bgm
├─ Ambient/              # Looping environment .wav files
│                        # tempskron-town.wav, forest-day.wav, forest-night.wav,
│                        # ruin wind.wav, desert wind.wav, dungeon.wav,
│                        # temple_amb.wav, cave_amb.wav, darksanc_amb.wav,
│                        # iron_amb.wav, iron_amb2.wav, Babel Approach.wav, icewind.wav
│                        # (referenced by szAmbientSound[])
│                        # stone-mill.wav, stone-mill2.wav, dungeon_*.wav,
│                        # lake 1.wav, mystic 1/2.wav, ship_swinging_l.wav,
│                        # stream.wav, town_bell 1/2.wav, waterfall.wav, etc.
│                        # (referenced by szAmbientSound2[])
├─ Effects/
│   ├─ FootSteps/        # step01.wav, step02.wav, stonerun1-3.wav,
│   │                    # stone-dun1-3.wav, inwater 1/2/3.wav
│   ├─ event/            # fieldstart.wav, level UP.wav, hosound.wav
│   ├─ Menu/Event/       # meteo 1.wav, meteo 2.wav
│   ├─ Event/            # sheltom_b.wav, firecracker01-03.wav
│   ├─ monster/          # ~120 subdirectories, one per monster type;
│   │                    #   each contains attack*.wav, damage*.wav, dead*.wav,
│   │                    #   neutral*.wav, move*.wav, skill*.wav, etc.
│   ├─ NPC/              # Per-NPC subdirectories (morif, mollywolf, castledoor,
│   │                    #   crystals, etc.)
│   ├─ Player/           # Per-class subdirectories (Fighter, Archer, Knight, etc.)
│   ├─ Skill/
│   │   ├─ Morion/       # Morion-faction skill WAVs (~50 files)
│   │   └─ Tempskron/    # Tempskron-faction skill WAVs (~50 files)
│   └─ weapon/           # Weapon swing WAVs matched by substring of filename
│                        #   (one hand swing axe, two hand swing sword, bow shoot, etc.)
├─ Sod/                  # Round/stage announcement WAVs + SoD BGM stings
│   ├─ BGM/              # Stage_Play1.bgm, Stage_Play3.bgm
│   ├─ turn.wav          # esSoundWav[18]
│   └─ SOD-item.wav      # esSoundWav[19]
├─ Talk/                 # NPC voice WAVs named by message checksum (e.g. 12345678.wav)
└─ (root)                # Legacy: bgm0.wav, rain01.wav, thunder1.wav,
                         # Button.wav, New.wav, CharacterDelete.wav, etc.
                         # (referenced by sangJuWav2[])
```

`Image\SinImage\Sound\` (under the main game directory, not in `bin/Client/wav/`) holds the sinbaram UI click sounds (Axes.wav, Swords.wav, Potion.wav, drink1.wav, etc.).

---

## Gotchas and Non-Obvious Behaviour

1. **Dual DirectSound objects**: The SFX layer (`g_lpDS`, `DSSCL_NORMAL`) and the BGM streaming layer (`lpDirectSound`, `DSSCL_PRIORITY`) are completely separate COM objects created by separate `DirectSoundCreate` calls in `InitDX_Wav2` and `Init_BGM` respectively.

2. **`InitDirectSound()` leaks two COM objects**: It is called early in WinMain to pre-create both `g_lpDS` and `lpDirectSound` (the "pluto channel" optimization to avoid first-use latency). However, `InitDX_Wav2` calls `DirectSoundCreate` again overwriting `g_lpDS`, and `Init_BGM` sets `lpDirectSound=NULL` and calls `DirectSoundCreate` again. The objects created by `InitDirectSound` are never released. The legacy `InitDX_Wav` path (unused) checks `rval_g_lpDs` instead of calling `DirectSoundCreate`.

3. **`dataDir[64]` is zero-initialised, not random**: As a global `char` array, it is zero-initialised to an empty string by C++. `strcpy(strFilename, dataDir)` effectively does nothing, so WAV paths are relative to the process working directory (expected: `bin/Client/`).

4. **Buffer index 0 reservation**: `g_lpSounds[0]` is the legacy BGM buffer slot used by `BackMusic_Load`/`BackMusicPlay`. The current code path uses `lpDSBStreamBuffer` for BGM instead. Do not accidentally use slot 0 for a new effect sound.

5. **`sangJuWav[]` is 1-indexed at the play layer**: `snEffect[].RealSoundNum = LoadSoundNum + 1` before the slot is incremented, so `RealSoundNum` is the correct `g_lpSounds[]` index to pass to `PlayWav2`. The +1 offset preserves slot 0 for legacy BGM.

6. **No true 3D positional audio**: The engine does not use `IDirectSound3DBuffer`. Distance is computed geometrically in game coordinates and applied as a 2D volume scalar. Pan (`PlayWav3`) is available but used only in rare cases, not systematically for all character sounds.

7. **Race condition in timer**: `LSTimeRunFuncForDSound` uses `InterlockedExchange(&m_lInTimer, TRUE)` as a re-entry guard. If the timer fires while the main thread is inside `Uninit_BGM`, the shutdown busy-waits: `while(InterlockedExchange(&m_lInTimer, TRUE)) Sleep(100)`. This can stall the main thread for up to 100 ms per iteration.

8. **File-not-found is silently ignored**: `CreateBufferFromWaveFile` returns FALSE on open failure; `InitDX_Wav2` does not abort on a missing WAV. Missing sounds are simply absent (buffer slot stays NULL). All `PlayWav*` functions guard against NULL buffers.

9. **Frequency parameter unit**: `dwfreq` in `PlayWav*` is in units of `Hz/10`. The default value 2205 → 22050 Hz. Passing `dwfreq=4410` sets 44100 Hz (pitch-normal for 44.1 kHz sources).

10. **`smConfig.BGM_Mode`**: User-settable option for BGM on/off. Checked in `ChangeBGM` and `PlayBGM_Direct` but NOT in `Init_BGM` or the streaming core. The streaming system initialises even when BGM is disabled; it simply never opens a file.

11. **`szMusicFile[0]` phantom**: `szMusicFile[0]` contains "Field - Desert - Pilgrim.bgm" but no `BGM_CODE_*` equals 0. Only `BGM_CODE_DESERT=10` (index 10) reaches Desert BGM. Index 0 is never played via the standard `PlayBGM_Direct`/`ChangeBGM` API.

12. **`BGM_CODE_SOD2=8` intentional duplicate**: `szMusicFile[8]` contains "Stage_Play1.bgm" (same as index 7). The source comment says "임시 2번 더미" (temporary #2 dummy). This is intentional placeholder behaviour.

13. **`TALK_SOUND_DIRECOTRY` typo**: The constant name at `src/presentation/audio/effectsnd.cpp:1692` is spelled `DIRECOTRY` (missing 'E'). The string value `"wav\\Talk\\"` is correct.

14. **`chk_load_sangJuWav` is called on every play**: Both `PlayWav` and `PlayWav2` always call `chk_load_sangJuWav(dwSound)` before checking the buffer. The fast-path `(sangJuWav_F[wavN-1] == 1) return 1` handles the already-loaded case, but the function call overhead exists for every sound play operation.

15. **`getmouTH` pointer mismatch**: `mouThdataOfs` is set from the first `ReadData` call (when `mouThRead==0`, i.e., before any buffer is loaded). In the current init order, `sangJuWav2[0]` = "wav\\rain01.wav" is the first file loaded into slot 1. This sets `mouThRead=1` and `mouThdataOfs` = pointer to rain01.wav PCM data. Meanwhile `getmouTH()` reads `mouThdataOfs[get_pos(0)]` where `get_pos(0)` gets buffer 0's play cursor. The amplitude data is from rain01.wav but the offset is from buffer 0's cursor position. The feature appears to be vestigial.

---

## Cross-References

- `docs/gameplay/character.md` — `smCHAR::smCharInfo.dwCharSoundCode` field; motion state machine driving `CharPlaySound`.
- `docs/engine/field-system.md` (if present) — `sFIELD::BackMusicCode`, `sFIELD::AmbientPos`, field state constants.
- `docs/systems/skills.md` (if present) — `SKILL_SOUND_*` codes and the call sites in `character.cpp` and `netplay.cpp`.
- `docs/networking/netplay.md` (if present) — talk sound download trigger in incoming NPC chat packet handler; `WavIntHttpPush` call in `netplay.cpp`.
