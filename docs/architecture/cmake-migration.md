# CMake and 64-bit migration

> Historical document: several paths and pipeline descriptions below predate the
> current CMake/domain migration. Use [the current code map](code-map.md) and
> [render pipeline](render-pipeline.md) for the active implementation. The bundled
> `Dependency/` SDK was removed; it is not required by the current build.

## Current boundary

This change establishes portable engine, render and persistence modules. **It does not yet build a playable original client or multiplayer server.**
Moving the original files is an ownership inventory, not proof that their platform calls, serialization or client/server branches have been ported.
The root build intentionally reports this boundary during configuration.

The engine reference is `TestEngine/Engine/`. Only corrected smLib3d, CPU kernels, required utilities and rendering are retained in `src/engine/`.
The initial import was too broad; [the corrective review](port-review.md) records removed subsystems and the original gameplay consumers that must remain authoritative.
No production target includes or links `TestEngine/`. That experiment remains unchanged.
`src/smtoase/` is excluded and was restored to its original location at the user's request.

| Location / target | Responsibility |
|---|---|
| `src/engine/`, `PristonEngine` | FILE32 geometry/material loading, legacy math, CPU dispatch, geometric collision queries, logging, engine compatibility types and INX decoding. No SDL, OpenGL, DirectX or database dependency. |
| `src/engine/Assets/`, `PristonAssets` | Experimental version-2 mesh/skeleton/clip data and validated I/O. Experimental animation sampling lives only in `tools/AssetPipeline/`. |
| `src/client/`, `PristonClientRender` | OpenGL or D3D11 rendering and the original `Drawsub.cpp` UI adapter. No experimental character, physics, scene or day/night controller. |
| `src/platform/`, `PristonPlatform` | One portable TCP API; Winsock and POSIX implementations selected by CMake. Linux/macOS socket options have separate translation units. |
| `src/shared/network`, `src/shared/smwsock.*`, `PristonGameNetwork` | Simulation-thread dispatch, owned packets, bounded queues, asynchronous connection setup, common codec and original map/heartbeat wire contracts; no native socket handles or OS branches. |
| `PristonClientNetwork`, `PristonServerNetwork` | Separate bindings to the original client/server callbacks; no `_W_SERVER` selection. Full gameplay handlers remain outside the build. |
| `src/server/game/`, `PristonServerGame` | Server session ownership and original party/money code. Static library only; unresolved original service dependencies still prevent a complete server executable. |
| `src/server/database/`, `PristonServerDatabase` | A SQLite or libpq adapter, transactions and normalized account repository. No engine or window dependency. |
| `src/shared/serialization/`, `PristonShared` | Fixed-width little-endian reading; common build interface. |
| `src/client/` | Original client host, UI, audio and related files awaiting migration. Some old UI tables are also consumed by server code. |
| `src/server/` | Original server implementation awaiting migration and replacement of its DLL-backed services. |
| `src/shared/` | Original gameplay, protocol and saves. There is only one smLib3d, in `src/engine/smLib3d`; the duplicate DirectDraw implementation was removed. |
| `src/shared/Language/` | Original regional tables; English is the configured language. |

`cmake/LegacySourceMap.json` records original paths, current destinations, extracted headers/implementations, replacement/removal status and pre-move SHA-256 hashes.
Original code is organized directly under client/server/shared; there are no `legacy` directories.
Resolvable quoted includes were adjusted for relative paths, case and forward slashes while preserving the legacy text encoding.
The historical Visual Studio project paths and source citations were updated. Those projects still describe the old Windows application, not the portable target graph.
`PristonLegacySources` is an IDE source inventory target; it does not compile the legacy files.

## Build

Requirements: CMake 3.21+, a 64-bit C++17 compiler, SQLite 3.38+ for the default database module, and
meshoptimizer (its CMake package configuration) for PristonEngine's stage LOD generation, and basisu (with zstd)
for its BC7 texture encoder.
OpenGL requires SDL2 development files; functions are resolved through `SDL_GL_GetProcAddress`, so a separate GL loader library is unnecessary.
D3D11 uses Windows SDK libraries. PostgreSQL selects libpq development files instead of SQLite.
Dependencies must be installed for the selected target architecture; CMake does not download them or vendor SDK binaries.

```sh
cmake --preset linux-opengl
cmake --build --preset linux-opengl
xvfb-run -a env SDL_VIDEODRIVER=x11 ctest --preset linux-opengl

cmake --preset linux-scalar
cmake --build --preset linux-scalar
xvfb-run -a env SDL_VIDEODRIVER=x11 ctest --preset linux-scalar

cmake --preset server-sqlite
cmake --build --preset server-sqlite
ctest --preset server-sqlite
```

For a desktop display, `ctest --preset linux-opengl` can run directly. GPU tests return skip code 77 if no core-profile context can be created.
Windows: run `cmake --preset windows-d3d11` and `cmake --build --preset windows-d3d11` from a Visual Studio environment;
`windows-opengl` selects SDL2/OpenGL. macOS uses `macos-opengl` with the host's native x64 or arm64 compiler.
Any 32-bit toolchain fails configuration explicitly. Do not resolve ABI failures by widening fields stored in files or packets.

Useful options are `PRISTON_BUILD_CLIENT_RENDER`, `PRISTON_BUILD_SERVER_DATABASE`, `PRISTON_RENDER_BACKEND`,
`PRISTON_DATABASE_BACKEND` and `PRISTON_ENABLE_X86_SIMD`. Unsupported renderer/database names fail configuration.
Every migrated target selects `_LANGUAGE_ENGLISH` and `_LANGUAGE_ENGLISH_FIELDLEVEL`; `_W_SERVER` is not used to choose a migrated program.

## Runtime locations

Application/tool executables use `priston_set_runtime_directory(target Client|Server)` from `cmake/RuntimeDirectories.cmake`.
Client tools are emitted directly into `bin/Client`; the database tool goes into `bin/Server`. Multi-configuration generators use the same directories.
Visual Studio debugger and Xcode scheme working directories match the executable's role. From a terminal, `cd bin/Client` or `cd bin/Server` before launching so `hotuk.ini`, server configuration and assets resolve relative to the game directory.
MinGW builds copy the selected compiler's runtime DLLs alongside these executables. Other runtime dependencies must be installed for the selected backend/toolchain.
Tests remain in the build tree; the original-asset tests deliberately run from `bin/Client` with relative INX paths. SQLite test fixtures remain in the build tree.
The original client/server executables do not exist in this CMake graph yet; use this same helper when their host targets are enabled. Existing configuration and game data are not copied or overwritten.

## Platform and renderer

Network implementations are selected as translation units by CMake. `platform/network/Network.h` exposes only standard C++ types, owned streams/listeners and readiness results.
`smwsock.h` is the single game-facing connection definition; the original Win32 socket/thread implementation has been replaced.
Original host sources now call role-specific adapters and pump the common service instead of WSA window events. The adapters and dispatch are compiled/tested; the complete original hosts remain outside the build. See the [integration boundaries](port-review.md).
Native window types are isolated in `Platform/NativeWindow.h`; SDL windows also work with the Windows OpenGL build.
The inherited `Platform.h` compatibility shims remain a temporary legacy-engine boundary, not a general Win32 emulation layer for the game.

OpenGL was changed from compatibility GLSL 1.20 to GLSL 3.30 core. A bound vertex array replaces compatibility state;
postprocessing uses `gl_VertexID` and a triangle instead of `glBegin`/`gl_Vertex`.
Lighting, shadow comparison, material derivatives and UI shaders use explicit inputs/outputs and core texture functions.
The host must request OpenGL 3.3 core or newer before creating the SDL window/context. There is no new production host yet.

The D3D11 implementation remains a separate backend. Experimental NativeCharacter/BakedScene adapters and the unused bgfx/Metal selection paths were removed.
Full backend visual parity is not claimed. Shared geometry and shader material support are retained; the original game owns character state, animation selection and world rules.

CPU-specific compiler options are not applied to all gameplay. Imported x86 kernels retain runtime feature checks and a scalar build option.
The MinGW XGETBV path was corrected to use the existing GNU assembly implementation, rather than an intrinsic requiring a global ISA flag.
No performance speedup is claimed: this work ports and validates behavior rather than benchmarking optimization.

`Legacy::SetPositionOccupancyQuery` replaces the demo's dummy `CheckOtherPlayPosi` dependency. The future game host owns the callback context;
register/unregister it on the simulation thread while no stage query is running. Without a callback, only static stage collision is available.

## Files, pointers and 64-bit contracts

Runtime pointers and allocation sizes may be 64-bit. Stored legacy offsets, IDs, flags and fields remain their original 8/16/32-bit widths.
FILE32 pointer slots are serialized offsets/sentinels, never native addresses.
The copied readers validate ranges/counts and rebuild runtime pointers; file records now use explicit-width integers with size and offset assertions.
Assertions additionally cover the 2,236-byte object and 262,260-byte stage records, which had no size assertion in TestEngine.
The existing raw FILE32 engine loaders target the little-endian x64/arm64 platforms in scope; they are not a big-endian port.

`shared/serialization/BinaryReader.h` reads 8/16/32/64-bit little-endian values without unaligned casts or host `long`/pointer-size assumptions.
INX decoding uses this reader and converts fields into runtime `smMODELINFO` only after complete validation:

| Format | Motion item-code slots | Motion bytes | INX bytes |
|---|---:|---:|---:|
| Original | 52 | 120 | 67,084 |
| TestEngine extended | 104 | 172 | 95,268 |

Reading an original INX directly into the extended runtime struct would fail even though all integer fields are still 32-bit.
The reader validates counts, paths and filename-bound keywords, decodes main motion frames, zero-fills added runtime slots and preserves output on failure.
LOD names are fixed 16-byte disk slots, sometimes fully occupied; runtime slots hold 17 bytes to preserve the complete name plus a terminator.
Facial indexes with `TalkMotionCount > 10` retain raw main frames, matching the original writer; they must not pass through the ordinary frame decoder.
The physical filename and original logical asset path are separate arguments; linked files are validated but not automatically merged by this low-level reader.

The [full lexical inventory](legacy-64bit-audit.json) currently contains 169 binary I/O calls, including 88 calls involving `sizeof`,
90 candidate narrowing casts, 113 uses of native-width types and 74 client/server conditional sites in original sources.
These categories overlap and include inactive preprocessor branches. They are candidates for review, not a count of confirmed defects or fixed sites.

```sh
python3 tools/audit_legacy_64bit.py --output docs/architecture/legacy-64bit-audit.json
```

Priority consumers are `shared/record.cpp`, `record.h`, `smPacket.h`, `smwsock.*`, `fileread.cpp`, and `server/OnSever.cpp`.
Character saves, warehouses, compressed inventory records and network packets still need explicit disk/wire layouts and golden fixtures before their runtime port.
For example, `record.cpp` computes a record length by subtracting pointers cast to `DWORD`; this must become bounded byte-offset arithmetic,
with checked narrowing at the 32-bit packet field. Replacing every `DWORD` with `uintptr_t` would corrupt the protocol.

## Versioned SMD/SMB experiment

The experimental encoder/library are retained. `PristonAssetAnimation` contains the sampling/controller experiment only for tools/tests and is not linked to the client renderer. Output filenames use `.smd` for meshes and `.smb` for skeletons.
The byte layout stays compatible with existing experimental files: eight-byte `PTSMD2\r\n` / `PTSMB2\r\n` signatures,
little-endian `uint16` major/minor at offsets 8/10 (currently 2/0), 32-byte header, 64-bit byte length and 40-byte chunk entries.
The `2` in the magic is an existing family signature; readers also validate the explicit version fields. No extension is used as the version discriminator.

`Assets::InspectHeader`/`InspectFile` distinguish the legacy 0.62 model, legacy 0.72 stage, v2 mesh and v2 skeleton families.
A recognized v2 family with an unsupported version is rejected by its reader; it never falls through to the legacy parser.
Renaming `.smd2` to `.smd` or `.smb2` to `.smb` preserves the bytes. No existing game assets were renamed, converted or overwritten.

`tools/AssetPipeline/smd2.py` retains the independent encoder; `blender_export.py` exports `.smd`/`.smb` and normalizes old suffixes in existing Blender asset-path properties.
The module name `smd2` remains internal. The rest of the experiment's scene-generation scripts were not imported.
`PristonAssetTool` supports inspection, round trips, skeleton binding, sampling and animation checks for v2 data.

From `bin/Client`, the header-driven probe can exercise both generations:

```sh
./PristonAssetInspect weapons/arrow.smd
./PristonAssetInspect StartImage/Opening/Map/stage.smd
./PristonAssetInspect index char/tmABCD/M1Bip.inx
```

For an absolute INX path, pass `index /absolute/file.inx char/tmABCD/M1Bip.inx` so the original filename checksum is preserved.
The probe is a diagnostic tool, not the game client. Ported gameplay must route its own resource loading using the same header discriminator.

## Database

`Database::Open` selects the adapter at link time. Both adapters bind `$1`, `$2`, ... values, preserve SQL NULL, reject multiple statements and expose RAII rollback.
SQLite binds parameters by name, so `$2` appearing before `$1` has the same semantics as libpq.
Connections belong to one thread; transactions must not outlive their connection. Nested transactions are rejected. PostgreSQL aborted transactions are rejected at commit instead of treating its `ROLLBACK` response as a successful commit.
SQLite uses foreign keys, WAL, full synchronization and a five-second busy timeout. PostgreSQL defaults to a five-second connect timeout and UTF-8.

The normalized `accounts` schema stores an ASCII case-folded ID, an encoded password hash and enabled/blocked flags.
The repository does not implement password hashing, verification or login. Its schema is independent of the old AGameUser..ZGameUser tables.
Schema initialization is transactional, idempotent for version 1, and refuses unknown versions.
This is not an MDF importer or an implementation of the binary-only billing/clan/log DLLs.

```sh
(cd bin/Server && PRISTON_DATABASE=/tmp/priston.sqlite3 ./PristonDatabaseTool init)
(cd bin/Server && PRISTON_DATABASE=/tmp/priston.sqlite3 ./PristonDatabaseTool check)

cmake --preset server-postgresql
cmake --build --preset server-postgresql
ctest --preset server-postgresql
```

The PostgreSQL test skips unless `PRISTON_TEST_DATABASE` names a **disposable test database**; it recreates its account/schema tables.
SQLite tests write only to the build-tree fixture path. Tests cover parameters/quotes, duplicate IDs, block state, rollback, commit, reopening and schema rejection.
The root CMake graph has no ODBC, SQL Server or anti-cheat SDK dependencies. The original server still contains old DLL/SQL call sites under `src/server/`, awaiting service migration.

## Validation and remaining work

Validated during this change: Linux GCC x64 compilation; SQLite persistence contracts; real original SMD model/stage and INX loading;
OpenGL core-profile shader compilation, shadow target creation, UI/filter pixel readback and teardown; existing v2 asset regression tests;
MinGW x64 compilation of engine, asset tools and D3D11 library; libpq adapter compilation.
The D3D11 regression executable initialized its renderer/shaders/shadow targets under Wine with Xvfb and verified original UI colors and additive brightness by pixel readback.
TCP loopback, nonblocking I/O, partial send queues, packet fragmentation, replay rejection and default/negotiated envelopes passed on Linux and Windows x64 under Wine.
Original item structures compiled with MinGW i686 establish 532-byte `sITEMINFO` and 788-byte `sITEM` fixtures; x64 GCC/MinGW assertions verify sizes and 16/32-bit field offsets. These checks do not certify the other save/packet families.
Common dispatch tests cover EOF ordering, connection identity, asynchronous completion, bounded loading queues and cleanup after callback failure. Role bindings and compact original area maps/heartbeats have separate contracts.
Original money operations have tests for ordinary arithmetic, old bounds and defined handling of signed 32-bit overflow.
Windows x64 engine and v2 asset contract executables passed under Wine. Native Windows/MSVC, macOS/Apple Silicon and PostgreSQL server execution remain unvalidated.

A sweep of all 1,265 original INX files loaded 1,264 successfully. The remaining file, `char/monster/death_night/death_knight.inx`, fails its filename-bound keyword check.
It was not modified and validation was not bypassed. See [INX sweep results](inx-validation.json); all files in this corpus are the 67,084-byte variant.
Synthetic fixtures exercise both 52/104-slot variants, truncation, count limits, full-width names, endianness and output preservation.

Remaining migration work:

1. Split the shared legacy gameplay implementations at actual client/server responsibilities, replacing `_W_SERVER` branches with separate translation units and stable shared types.
2. Define and verify disk/wire layouts for saves, items, warehouses, field data and every packet family before enabling the corresponding x64 callers.
3. Port original client startup, input, audio and draw callers to the native host/render contracts, preserving original gameplay and interface behavior.
4. Compile the adapted original client/server dispatch as part of the real hosts; finish timer loops, migrate login/persistence worker results onto the simulation thread, and port file services; connect authentication/persistence and replace all SQL/DLL-backed account, clan, billing and log operations.
5. Remove remaining proprietary SDK hooks from the ported gameplay, then exercise login, character selection, world entry, movement/combat, inventory and persistence end to end.
6. Validate the resulting executables on native Windows and macOS hardware, including backend parity and Apple Silicon scalar/numerical behavior.

Do not describe the full migration as complete until those original application flows build and run.
