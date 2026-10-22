# Build & Project Structure

## Active CMake build contract

The active build is CMake, C++17, **64-bit only**. Root CMakeLists.txt rejects a
toolchain whose pointer size is not eight bytes. Disk and protocol compatibility
are separate from host pointer width and must be handled by their serializers.

The original Visual Studio/SDK reference is retained later in this document for
interpreting legacy names and dependency assumptions. Its x86 commands, output
names, absolute SDK paths and proprietary-library lists are **not current setup
instructions**. The authoritative build inputs are:

| File | Responsibility |
| --- | --- |
| CMakeLists.txt | Toolchain requirements, options, public definitions, test registration |
| CMakePresets.json | Configure/build presets and generator-specific configuration |
| src/CMakeLists.txt | Executables, database target, shared support, role definitions |
| cmake/GameSources.cmake | Explicit shared gameplay/server source membership and optional voice integration |
| cmake/MeshSources.cmake | Explicit smLib3d source membership |
| cmake/Dependencies.cmake | Package discovery and normalized dependency targets |
| cmake/RuntimeDirectories.cmake | Runtime output paths and debugger working directories |
| src/platform/CMakeLists.txt | Native/compatibility OS adapters and SDL lifetime/host targets |
| src/core/CMakeLists.txt | CPU features and diagnostics |
| src/render/CMakeLists.txt | Shared engine/render sources, the Vulkan backend (PristonVulkanCore + backends/vulkan) and embedded SPIR-V shaders |
| cmake/EmbedRenderShaders.cmake | Shader-source embedding into the generated header |
| vcpkg.json | Dependency manifest: basisu, meshoptimizer, MikkTSpace, zstd, glslang, SPIRV-Tools, SPIRV-Cross, Vulkan-Headers, volk and Vulkan Memory Allocator on every platform; the remaining entries and the optional postgresql feature are Windows-only |
| tools/build-windows.ps1 | Visual Studio discovery, vcpkg workspace and configure/build/test wrapper |

### Options and failure conditions

| Cache option | Default | Meaning / restriction |
| --- | --- | --- |
| PRISTON_BUILD_CLIENT | ON | Build PristonClient |
| PRISTON_BUILD_SERVER | ON | Build PristonServer |
| PRISTON_DATABASE_BACKEND | sqlite | sqlite or postgresql; unknown values fail configuration |
| PRISTON_ENABLE_X86_SIMD | ON | Enable supported runtime-dispatched x86 paths, not unconditional SIMD execution |
| PRISTON_ENABLE_PROJECTED_PROFILING | OFF | Compile optional per-call ProjectedGeometry timing hooks into PristonEngine; runtime capture additionally requires the DevFrameMetrics and DevProjectedMetrics ptReg.rgx keys. Keep OFF for representative FPS measurements. |
| PRISTON_ENABLE_LEGACY_VOICE_CHAT | OFF | Optional vrun.dat Win32 integration; enabling on non-Windows fails |
| BUILD_TESTING | CTest default ON | Enables registered test targets; individual guards still apply |
| PRISTON_BUILD_GAMEPLAY_TESTS | OFF | Optional gameplay regression hosts; requires the client target, and adds a server-role host when the server target is enabled |

Turning off the client does not remove all graphics/media dependencies:
PristonEngine is still defined, both roles share source lists, and the server
still links the define-selected FFmpeg/Lua implementation. Do not describe the
server-sqlite preset as a dependency-free minimal server.

### Preset matrix

| Preset | Generator / configuration | Renderer | Database | Roles |
| --- | --- | --- | --- | --- |
| linux-vulkan | Ninja, RelWithDebInfo | Vulkan | SQLite | both |
| linux-scalar | inherited Linux configuration | Vulkan, x86 SIMD disabled | SQLite | both |
| server-sqlite | Ninja, RelWithDebInfo | Vulkan engine library (not used by the server role) | SQLite | server |
| server-postgresql | inherited server configuration | Vulkan engine library (not used by the server role) | PostgreSQL | server |
| windows-vulkan | Visual Studio 17 2022, x64, x64-windows triplet; Release build preset | Vulkan | SQLite | both |

Vulkan is the only renderer; there is no renderer cache option and no
renderer-selection definition. The Direct3D 11 and OpenGL backends, their
presets (windows-d3d11, windows-opengl, linux-opengl, macos-opengl) and the
vcpkg opengl/vulkan manifest features were removed after the Vulkan backend
reached parity (see [vulkan-backend.md](vulkan-backend.md)). There is no macOS
preset.

The hidden base uses build/<presetName>, loads the vcpkg toolchain from
$env{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake (so every preset, including
Linux and server-only, requires VCPKG_ROOT), exports compile commands
where the generator supports them, and sets RelWithDebInfo. vcpkg installs the
manifest dependencies into build/<presetName>/vcpkg_installed during configure;
on Linux these are only basisu, meshoptimizer, MikkTSpace, zstd, glslang,
SPIRV-Tools, SPIRV-Cross, Vulkan-Headers, volk and Vulkan Memory Allocator,
and every other dependency is discovered from the system. Multi-configuration Visual
Studio generators select configuration at build time; CMAKE_BUILD_TYPE alone
does not select the compiled configuration. These are configure/build presets,
not CTest presets.

### Target graph and transitive dependencies

| Target | Contents / dependencies |
| --- | --- |
| PristonBuildOptions | INTERFACE C++17, locale and platform definitions, warning/compatibility flags |
| PristonPlatform | Asset paths, directories, HTTP, console, native OS or Win32 compatibility; libcurl; Windows dbghelp/ws2_32/winmm (the gameplay clock uses timeGetTime) |
| PristonSdlRuntime | INTERFACE SDL2 dependency and shared include visibility |
| PristonSdlHost | Every non-Windows build: SDL window (`SDL_WINDOW_VULKAN`, no GL context), input and dialog host (`platform/sdl/{Window,Input,Dialogs}.cpp`); platform + SDL2 |
| PristonEngineCore | CpuFeatures, diagnostics (`core/diagnostics/Log`, `GameLog`), byte-script tokens (`core/text/ScriptTokens`) and the [job system](job-system.md) (`core/jobs/JobSystem`); build options + platform + threads |
| PristonVulkanCore | `backends/vulkan/VulkanCore.cpp` and `VulkanMemory.cpp`: instance/device/swapchain, memory, synchronization and pipeline layer; Vulkan-Headers, volk headers, VMA (`VMA_DYNAMIC_VULKAN_FUNCTIONS=1`); `VK_USE_PLATFORM_WIN32_KHR` on Windows, SDL2 elsewhere (surface creation) |
| PristonEngine | Mesh library, scene capture/replay, passes, compatibility graphics, image decode, presentation, the Vulkan backend classes and the generated SPIR-V header; links PristonVulkanCore, and FreeType outside Windows |
| PristonServerDatabase | Database, account repository, game schema, queue, selected SQL adapter and native crypto |
| PristonDatabaseTool | Database administration executable; server runtime output directory |
| PristonClient | Shared game source lists, client host (`platform/sdl/ClientMain.cpp` outside Windows), media/Lua/curl/zlib, database and persistence wrappers |
| PristonServer | Shared game source lists, gameSQL, persistence wrappers, server host (`platform/posix/ServerMain.cpp` outside Windows), media/Lua/zlib/database; _W_SERVER=1 |

Screenshots (Ctrl+Home JPEG, Ctrl+End BMP) are no longer a platform source:
`Capture()` lives in `render/bridge/GameRenderDevice.cpp` and asks the render
device to capture the next presented frame (see
[render-device-and-states.md](../engine/render-device-and-states.md)).

The portable smLib3d sources under `src/smLib3d/src` compile directly into
`PristonEngine` through `cmake/MeshSources.cmake`; there is no separate smLib3d
library target. Its public include root is `src/smLib3d/include`. The stb include
directory is private, and vendor warning settings apply only to the two codec
implementation units. Windows selects `AtomicFileWindows.cpp`; other platforms
select `AtomicFilePosix.cpp`. The package has no dependency on renderer types.
Actors, effects, companions and stage props use native Model/Pose resources.
Terrain also loads native stage assets. `game/world/Stage.cpp` projects their
geometry and authored collision planes into the game's Q8 spatial queries;
`render/scene/AssetMesh.cpp` prepares their native GPU batches.

`PristonEngineCore` also owns `GameUnits.h`, `GameMath.cpp` and `AngleTables.cpp`:
these preserve game coordinate, matrix and angle arithmetic independently of
the asset library's double-precision matrices. `app/config/GameConfig.h` owns
process configuration, while `assets/models/ModelMetadata.h` and `ModelIndex.cpp`
own game INI/INX metadata and its explicit disk decoder.

Native terrain collision/lifetime is owned by `src/game/world/Stage.h/.cpp`;
stage-prop instance storage/evaluation belongs to
`src/game/world/StageObjects.h/.cpp`. Both compile with PristonEngine through
MeshSources.cmake. File loading stays in the existing field-loading translation
unit (`game/world/field.cpp`, shared game source membership). It reuses
`Assets::LoadModel` without introducing an engine-to-character-configuration
dependency, another asset cache or another library target. GPU resources remain
owned by the existing render bridge.

priston_add_game_executable starts from PRISTON_ORIGINAL_SOURCES and appends
PRISTON_SERVER_SOURCES for **both** roles. On Windows it also compiles the Win32
resource script `src/app/resources/Script1.rc` (application/server icons, the
server monitor menu `IDR_MENU1`, dialog `IDD_DIALOG` and loading bitmaps) with
`src/app/resources` on the include path; symbol IDs come from
`src/presentation/ui/resource.h`. A source under Server/ is not proof it
is absent from the client. Similarly, a visual effect implementation can compile
in both executables even when its visual work is only invoked by the client.

The server adds PRISTON_DATABASE_SQLITE=1 or PRISTON_DATABASE_POSTGRESQL=1.
There is no renderer definition: the client and engine always build the
Vulkan backend.
MSVC forces platform/windows/LegacyHeaders.h into game sources. Non-Windows
game targets add platform/win32_compat and force-include windows.h. SDL_MAIN_HANDLED
is set explicitly rather than delegating game entry points to SDL's main wrapper.

With `BUILD_TESTING` and `PRISTON_BUILD_GAMEPLAY_TESTS`,
`PristonCompanionSkillTests` links the client gameplay controllers with a console
entry point. When `PristonServer` is enabled, `PristonServerItemUseTests` links
the actual `_W_SERVER` source branches, role definitions and selected database
dependencies, also with a console entry point. It does not start a listening
server or connect a client. The `server-item-use` CTest runs from
`tests/assets_test/Server` and requires the monster/OpenItem definitions, the
crystal monsters' models and `Field/forest/fore-3.smd`. The `armor-models` test
runs from `tests/assets_test/Client` and uses the body/head/motion assets
through the real local and remote equipment paths. These are content-dependent integration tests, not asset-free
unit tests. Both host executables are emitted under the build tree's `tests`
directory, independently of the production executable locations.

`armor-content` exercises installed armor definitions and asset loading from
`bin/Client`. The `wiki-robes`, `wiki-equipment`, `wiki-accessories`,
`wiki-melee-weapons`, `wiki-ranged-weapons` and `wiki-magic-weapons` test groups
run in both role hosts from `bin/Server`. They use OpenItem text definitions and
their chained locale files, not graphics assets. They verify registrations,
parsed requirements/stat ranges, plain and specialized generation, and the
separation of conditional set bonuses from base attributes. `server-item-use`
compares the loaded definition count with every decodable registered file,
including multiple variants of one CODE, to detect capacity truncation.

`weapon-handedness` uses the native catalogue and the real inventory
`SetTwoHandItem`/`OverlapTwoHandItem` paths without assets. It checks left-hand
placeholders, equipment position normalization, bow attachment preservation and
shield overlap for every added weapon, with a one-handed wand control. All
inventory globals touched by the test are restored. `animation-skills` reads
the installed player INX files and exercises normal attacks for every registered
weapon on the Mechanician, plus every added weapon on its associated supported
class (magic weapons on both Magician and Priestess). It checks compatible
family, handedness and attack mode, as well as the existing skill/event checks;
it does not modify INX files.

`equipment-placement` audits all added catalogue entries against the equipment
presentation route. It calls the real `SetPattern`/`SetTool` methods with a
synthetic skeleton and cache-owned synthetic tool patterns, so no asset files or
renderer are required. It checks town carry policy and hand/back node identity
for new weapons, all registered claws and existing short-weapon/bow/crossbow
controls; checks shield forearm binding and orbital non-rendering without
changing the action weapon; and checks that body/stat-only entries do not enter
the weapon path. It tests policy and binding, not authored mesh geometry or
visual appearance. `armor-models` separately loads all added armor and robe
descriptors through local and remote equipment paths for their supported
classes, including normal/comic body selection.

`item-organization-client` and `item-organization-server` exercise the same
catalogue/layout assertions in both role hosts without loading game assets.
The production catalogue uses native static storage in `ItemTable.cpp`.
`catalog/*.cpp` are separate translation units registered in `GameSources.cmake`;
each owns immutable category records and exposes a pointer/count view through
its header. The common application entry point initializes the mutable table
once before loading configuration. Both console gameplay hosts initialize it
explicitly at the beginning of `main`, since they bypass that entry point.
The [item catalogue contract](../gameplay/items.md#catalogue-indices-and-equipped-appearance)
defines assembly order, capacity failure and repeated-call behavior.

### Dependency discovery and platform differences

`cmake/RenderDomainTests.cmake` also registers three asset-free effect-matrix
hosts: `effect-matrix` links the real CPU detector, `effect-matrix-scalar`
compiles the production matrix source without the optional SIMD definition,
and `effect-matrix-cpu-fallback` keeps the configured SIMD kernel but links a
test-only detector reporting no SSE. The latter verifies cached runtime
selection independently of compile-time exclusion. They compare arithmetic
and alias behavior against an independent scalar reference; `--benchmark` runs
a local matrix microbenchmark without asserting a timing threshold. These hosts
do not start the client/server or require a render context.

| Dependency | Discovery / use |
| --- | --- |
| Threads | CMake Threads::Threads for executables and database queue |
| zlib | find_package(ZLIB REQUIRED) |
| libcurl | MSVC CURL::libcurl; otherwise pkg-config imported libcurl |
| Lua | MSVC find_package(Lua 5.2 REQUIRED) with PristonLua interface; otherwise pkg-config lua |
| FFmpeg | MSVC package with PristonFFmpeg interface; otherwise pkg-config avformat, avcodec, avutil, swscale, swresample |
| SDL2 | Prefer SDL2 CONFIG target; fallback to pkg-config sdl2 aliased as SDL2::SDL2 |
| meshoptimizer | vcpkg on every platform; find_package(meshoptimizer CONFIG REQUIRED) in src/render; linked privately into PristonEngine for stage LOD simplification. The vcpkg x64-windows build deploys meshoptimizer.dll next to each executable; the Linux triplet links it statically |
| MikkTSpace | vcpkg on every platform; find_package(mikktspace CONFIG REQUIRED) in src/render; linked privately into PristonEngine for importer tangent generation |
| basisu | find_package(basisu CONFIG REQUIRED) in src/render; the static `basisu::basisu_encoder` is linked privately into PristonEngine for BC7 encoding and block decoding. vcpkg on every platform. It depends on zstd, whose zstd.dll the vcpkg x64-windows build deploys next to each executable that imports it |
| zstd | vcpkg on every platform (basisu's vcpkg port also builds it); find_package(zstd CONFIG REQUIRED) in src/render; zstd::libzstd is linked privately into PristonEngine for the SMD/SMB 2.00 section codec |
| glslang, SPIRV-Tools, SPIRV-Cross | vcpkg on every platform; find_package(glslang / SPIRV-Tools-opt / spirv_cross_core CONFIG REQUIRED) in src/render; linked only into the build-time tool PristonShaderCompiler (glslang compiles GLSL to SPIR-V, SPIRV-Tools runs the performance passes, the SPIRV-Cross core library only reflects descriptor bindings and locates the texture binding decorations it offsets), never into the game executables |
| Vulkan-Headers, volk, Vulkan Memory Allocator | vcpkg on every platform; find_package(VulkanHeaders / volk / VulkanMemoryAllocator CONFIG REQUIRED) in src/render; PUBLIC dependencies of PristonVulkanCore (header-only volk and VMA). No Vulkan library is linked: volk loads the system Vulkan loader (`vulkan-1.dll` / `libvulkan.so.1`) at run time, so a Vulkan 1.3 driver is a run-time requirement |
| FreeType | Outside Windows only: find_package(Freetype REQUIRED) in cmake/Dependencies.cmake (system package, not vcpkg); Freetype::Freetype is linked into PristonEngine for the GDI text emulation's font rasterization. Windows text uses GDI |
| SQLite | find_package(SQLite3 3.38 REQUIRED), supports either imported target spelling |
| PostgreSQL | find_package(PostgreSQL REQUIRED), PostgreSQL::PostgreSQL |
| Account cryptography on Windows | platform/windows/Crypto.cpp and bcrypt |
| Account cryptography on macOS | platform/macos/Crypto.cpp, Security/CoreFoundation frameworks |
| Account cryptography elsewhere | platform/linux/Crypto.cpp and OpenSSL::Crypto |
| Vulkan surface | Windows: `vkCreateWin32SurfaceKHR` on the game's Win32 window (`VK_USE_PLATFORM_WIN32_KHR`); elsewhere: `SDL_Vulkan_GetInstanceExtensions` / `SDL_Vulkan_CreateSurface` on the `SDL_WINDOW_VULKAN` window, so PristonVulkanCore links SDL2::SDL2 outside Windows |

SDL audio is used on every platform; on Windows SDL provides only audio, while
elsewhere it also provides the window, input and Vulkan surface. The manifest
disables FFmpeg default features and requests avcodec, avformat, swresample and
swscale; curl enables SSL. The manifest feature postgresql adds libpq.
Selecting the PostgreSQL CMake backend must be accompanied by a provider for
libpq; changing only the cache string does not install an absent dependency.

### Build commands and working directories

```sh
cmake --preset linux-vulkan
cmake --build --preset linux-vulkan
ctest --test-dir build/linux-vulkan --output-on-failure

cmake --preset server-sqlite
cmake --build --preset server-sqlite
```

On Windows:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1 -Test
```

The helper requires a discovered Visual Studio C++ x64 installation and CMake
tools. It recognizes VS major 17/18, selects the corresponding generator, uses
VCPKG_ROOT or Visual Studio's VC/vcpkg, and places downloads/buildtrees/packages
under build/vcpkg. -ConfigureOnly skips build/test; -Test runs CTest only after
a successful build; -Jobs accepts 1..64 and defaults to 8. It checks command
exit codes and restores the previous PowerShell location.

For manual Visual Studio use, select the installed generator and Release:

```powershell
cmake --preset windows-vulkan -G "Visual Studio 18 2026"
cmake --build --preset windows-vulkan
ctest --test-dir build/windows-vulkan -C Release --output-on-failure
```

Use the VS 2022 generator name for VS 2022. Do not change a configured directory
to another generator; use a separate build directory/configuration.

Runtime outputs go directly to bin/Client and bin/Server for both single- and
multi-configuration generators; no extra Release subdirectory is appended.
Debugger working directories are set accordingly. Start the game/server from
those directories so relative asset/config/save paths resolve correctly.
PristonDatabaseTool also uses the Server runtime directory.

For MinGW, RuntimeDirectories.cmake locates and copies compiler runtime DLLs
from that toolchain only: libgcc_s_seh-1.dll, libstdc++-6.dll and libwinpthread-1.dll
when present. It must not reuse arbitrary original x86 game DLLs.

### Source membership, generated assets, and adding files

C++ game and mesh membership is explicit. Add a file to the appropriate target
or source-list variable; simply placing it under src/ does not compile it.
Preserve role/feature conditions when moving code between translation units.

Shader sources are the deliberate exception: the render CMake file collects
`src/render/shaders/*.glsl|*.vert|*.frag` using CONFIGURE_DEPENDS, and a custom
command runs PristonShaderCompiler on `shaders.txt` to generate
`build/<preset>/src/render/generated/render/CompiledShaders.h` (optimized
SPIR-V plus the reflected descriptor bindings of every program) whenever a shader, the
manifest or the tool changes. A new
program is added by listing its stage in `shaders.txt`, not in a target. Installed
binaries do not require shader-file lookup from the current working directory.
This does not make other game assets embedded. See
[Shader sources and build-time compilation](render-pipeline.md#shader-sources-and-build-time-compilation).

bin/, build output, local database files, original reference trees and abandoned
experiments are ignored by Git. Their local existence is not proof they are
tracked dependencies or reproducible test fixtures.

### Tests and evidence limits

Tests are registered across the root and included CMake modules. Some root
tests are guarded by BUILD_TESTING AND NOT WIN32; real model fixtures are
registered only when their assets exist. Memory/render/gameplay modules have
additional conditions. Use ctest --test-dir <dir> -N to inspect a configured
graph before selecting test names.

Tests never read or write `bin/`. Content-dependent tests use
`tests/assets_test/Client` and `tests/assets_test/Server` (git-ignored,
`PRISTON_TEST_CLIENT_DIR`/`PRISTON_TEST_SERVER_DIR` in
`cmake/RuntimeDirectories.cmake`): copies of exactly the original files each
test opens, built by `python tools/sync_test_assets.py` from `bin/backup/Client`,
`bin/backup_old/Client` (the DA126 drop model) and the server data in
`bin/Server`. Tests load them as the game does, so the runtime loader may
convert them in place; run the script again to restore the originals, for
example after a native-format change (`--list` prints the plan). Configure
again after the first sync so fixture-gated tests register.

Do not report source-inventory or shader-embedding checks as gameplay coverage,
and do not report a fixture-gated test as passed merely because it was absent.
A stale prebuilt test executable does not prove a new source change compiled.

## Retained original Win32 build reference — inactive

The following detailed reference describes the original project/SDK arrangement,
not the active CMake build. Paths may refer to removed or locally retained
artifacts. Preserve this distinction when interpreting legacy symbols or
comparing old asset assumptions. Do not follow these historical commands to
build the current project.

### Key Files

| Path | Role |
|------|------|
| `runmap3d.sln` | Main Visual Studio solution (VS 2015 format, format version 12.00, VS 14, compatible through VS 2022 v143) |
| `runmap3d.vcxproj` | The **one** project that compiles both client and server (see configurations below) |
| `Shared.vcxproj` | Static library project for shared utilities; outputs `Library/Shared.lib` |
| `smrender/smrender.sln` | Standalone SMD/SMB model viewer (separate solution, Win32 only) |
| `smrender/smrender.vcxproj` | Build file for the model viewer |
| `src/shared/NetType.h` | Global feature-flag header, included everywhere — primary on/off switches |
| `src/shared/Language/language.h` | Locale selector (one `#define _LANGUAGE_*` active at a time) and locale-conditional feature enables |
| `src/client/Winmain.cpp` | Client/server entry point (`WinMain` at line 353); `ServerWinMain` extern declaration at line 299 |
| `src/server/OnSever.cpp` | Server game loop (~36,450 lines); `ServerWinMain` definition at line 26761 |
| `bin/Server/hotuk_server.ini` | Runtime server configuration (parsed by `smConfigDecode`) |
| `bin/Client/hotuk.ini` | Runtime client configuration (encrypted; plaintext equivalent not committed) |
| `bin/copyServer.bat` | Post-build script that copies `bin/Client/char/` and `bin/Client/field/` to `bin/Server/` when they don't exist yet |
| `.gitignore` | Excludes build artifacts (`*.exe`, `*.obj`, `*.pdb`, etc.), `bin/Obj/`, `bin/Debug`, `bin/Release`, and specific PT data paths (`bin/Server/DataServer/**/*.dat`, `bin/Server/FuncBox/*.dat`) |
| `guide.txt` | Short setup note pointing to GitExtensions for cloning |

---

### Solution & Projects

### `runmap3d.sln`

```
Microsoft Visual Studio Solution File, Format Version 12.00
# Visual Studio 14   (VisualStudioVersion = 14.0.25420.1)
# Compatible through VS 2022 via the v143 toolset selected in runmap3d.vcxproj

Projects:
  runmap3d  {07C4E7A3-1D3D-491E-84FE-9917FE9BAA4D}  runmap3d.vcxproj
  Shared    {5D237C68-1C48-4F17-A8FA-D8591DAA4B4A}  Shared.vcxproj
```

Four solution-level configurations are exposed:

| Solution Config | Maps to runmap3d config | Maps to Shared config | Output binary |
|---|---|---|---|
| `ClientDebug\|Win32` | `Debug\|Win32` | `Debug\|Win32` | `bin/Client/DebugClient.exe` |
| `ClientRelease\|Win32` | `ClientRelease\|Win32` | `ClientRelease\|Win32` | `bin/Client/game.exe` |
| `ServerDebug\|Win32` | `DebugServer\|Win32` | `DebugServer\|Win32` | `bin/Server/DebugServer.exe` |
| `ServerRelease\|Win32` | `ServerRelease\|Win32` | `ServerRelease\|Win32` | `bin/Server/ServerRelease.exe` |

The `.vcxproj` also defines `Release|Win32` (legacy, uses absolute `C:\DXSDK\lib\` paths and
outputs to `.\Release\`) and `DebugClient|Win32` (stub with minimal settings, only sets
`Optimization=Disabled`) but these are not exposed at the solution level.

**Platform: Win32 (x86) exclusively.** The engine dumps C++ class layouts with
4-byte pointers and uses 32-bit DirectX 8 SDK libs. x64 builds are not
supported. `/MACHINE:I386` is hardcoded in every linker invocation
(`runmap3d.vcxproj:149,197,243,296,345`).

### `runmap3d.vcxproj` — Configuration Details

All active configurations use `PlatformToolset v143` (VS 2022 Build Tools) and
`CharacterSet MultiByte` (MBCS, not Unicode), which is critical because the
Korean-encoded data files and many string literals use multi-byte characters
(`Culture 0x0412` = Korean in the resource compiler).

| Config | Key preprocessor defines | Optimization | Runtime library | Debug info |
|--------|--------------------------|--------------|-----------------|------------|
| `Debug\|Win32` | `WIN32;_DEBUG;_WINDOWS;_CRT_SECURE_NO_WARNINGS` | Disabled | `MultiThreadedDebug` | EditAndContinue |
| `ClientRelease\|Win32` | `WIN32;_WINDOWS;_CRT_SECURE_NO_WARNINGS` | MaxSpeed | `MultiThreadedDebug` | None |
| `DebugServer\|Win32` | `WIN32;_DEBUG;_WINDOWS;_CRT_SECURE_NO_WARNINGS;`**`_W_SERVER`** | Disabled | `MultiThreadedDebug` | EditAndContinue |
| `ServerRelease\|Win32` | `WIN32;_WINDOWS;_CRT_SECURE_NO_WARNINGS;`**`_W_SERVER`** | MaxSpeed | `MultiThreadedDebug` | None |

The critical client/server split is the preprocessor macro **`_W_SERVER`**,
defined only in the two server configurations. All server-exclusive code in the
shared source tree is guarded by `#ifdef _W_SERVER` (see `src/server/gameSQL.cpp:12`,
`src/server/Gamesql.h:7`). Client-specific code is guarded by `#ifndef _W_SERVER`
or by the absence of `_W_SERVER`. There is no symmetric `_CLIENT` macro; client
code is the default.

**Output directories** (`runmap3d.vcxproj:94-121`):
- Client configs → `$(SolutionDir)\bin\Client\`
- Server configs → `$(SolutionDir)\bin\Server\`
- Intermediate objects → `$(SolutionDir)\bin\Obj\$(Configuration)\`
- `TargetName`:
  - `Debug` → `$(Configuration)Client` = `DebugClient` → `bin/Client/DebugClient.exe`
  - `ClientRelease` → `game` → `bin/Client/game.exe`
  - `DebugServer` → `$(Configuration)` = `DebugServer` → `bin/Server/DebugServer.exe`
  - `ServerRelease` → `$(Configuration)` = `ServerRelease` → `bin/Server/ServerRelease.exe`

**Post-build event** (server configs only, `runmap3d.vcxproj:267,320`):
```
$(SolutionDir)Bin\copyServer.bat
```
This copies `bin/Client/char/` and `bin/Client/field/` into `bin/Server/` the
first time a server build succeeds (excludes `.bmp`, `.tga`, `.jpg` per
`bin/serverCopyExclude.txt`).

**Disabled compiler warnings** (all configs): `C4430` (missing type specifier),
`C4996` (deprecated CRT functions). Warning level is always Level3.

**Additional optimizer flags** (ClientRelease, ServerRelease):
`InlineFunctionExpansion=AnySuitable`, `IntrinsicFunctions=true`,
`FavorSizeOrSpeed=Speed`, `FunctionLevelLinking=true`, `StringPooling=true`.

**Linker: `ImageHasSafeExceptionHandlers false`** — required because the
DirectDraw/D3D Immediate Mode code uses SEH in ways incompatible with SafeSEH.

### `Shared.vcxproj`

Builds as a static library (`ConfigurationType=StaticLibrary`).

- Output: `$(SolutionDir)\Library\` (all configurations output `Shared.lib` to `Library/`)
- Objects: `$(SolutionDir)\bin\Obj\Shared\`
- Source: `Shared/src/Utils/*.cpp` (5 files: `utils_exception.cpp`, `utils_filesystem.cpp`, `utils_logging.cpp`, `utils_string.cpp`, `utils_testing.cpp`)
- The `runmap3d.vcxproj` has a `<ProjectReference>` to Shared (`runmap3d.vcxproj:800`), so MSBuild builds Shared first.
- Note: `Shared/src/common.h` is a header-only umbrella; it is NOT in the `ClCompile` list (no `.cpp` for it).

**Shared utility files** (`Shared/src/`):

| File | Purpose |
|------|---------|
| `common.h` | Umbrella include: `<Shlwapi.h>`, `#pragma comment(lib,"shlwapi.lib")`, then `Utils/utils.h` — included first in virtually every `.cpp` |
| `Utils/utils.h` | Re-exports the four sub-modules; defines `SAFE_RELEASE`, `SAFE_DELETE`, `SAFE_DELETE_ARRAY` |
| `Utils/utils_logging.h/.cpp` | `Utils_Log(level, msg)`, `Utils_DeleteLogFiles()` — writes `debug.log` / `error.log` |
| `Utils/utils_filesystem.h/.cpp` | File/path helpers |
| `Utils/utils_string.h/.cpp` | String utilities |
| `Utils/utils_exception.h/.cpp` | Exception helpers |
| `Utils/utils_testing.h/.cpp` | Lightweight test helpers |

`common.h` is included as the first header in virtually every `.cpp` in the
project (e.g. `src/client/Winmain.cpp:9`, `src/client/HoBaram/HoLogin.cpp:1`,
`src/server/OnSever.cpp:13`).

### `smrender/smrender.sln` & `smrender.vcxproj`

Standalone model/stage viewer used for development. It is **not** part of
`runmap3d.sln`. It has its own local copies of:
- `smLib3d/` (copy of `src/smLib3d/`)
- `Shared/` (copy of `Shared/src/Utils/`)
- `Dependency/DirectX8/DXSDK/` (the same DirectX 8 SDK — used via `$(ProjectDir)Dependency\DirectX8\DXSDK\lib` in LibraryPath, `smrender/smrender.vcxproj:37`)
- `nettype.h` (stub, only defines `MAX_TEXTURE`)
- `glue.cpp` — stubs for symbols the engine expects from the game (`hwnd`, `hFocusWnd`, `dwPlayTime`, font arrays, etc.)
- `main.cpp` — `INT WINAPI WinMain(...)` (`smrender/main.cpp:450`)

Configurations: `Debug|Win32` and `Release|Win32` only.
Runtime: `MultiThreadedDebugDLL` (Debug) / `MultiThreadedDLL` (Release).
Links: `ddraw.lib;dxguid.lib;comdlg32.lib;winmm.lib;shlwapi.lib`.
Output: `smrender/bin/Debug/` or `smrender/bin/Release/`.

See `smrender/README.md` for the viewer's roadmap and usage.

### `src/smtoase/` — SMD-to-ASE Converter

A standalone command-line tool (not integrated into the main solution).
`src/smtoase/build.bat` compiles `smtoase.cpp` directly via `cl.exe` using
C++17, targeting x86 or x64 (x64 is the default). Unlike the game itself,
smtoase is architecture-agnostic because it reads the fixed-layout binary format
via explicit `static_assert`-validated structs rather than relying on pointer size.
See `src/smtoase/README.md` and `src/smtoase/smd_format.h` for the binary format.

---

### Directory Layout

```
PTClassic-master/
├── runmap3d.sln              Main solution
├── runmap3d.vcxproj          Main project (client + server from same sources)
├── runmap3d.vcxproj.filters  VS filter (folder) definitions
├── Shared.vcxproj            Shared utility static lib
├── guide.txt                 Minimal setup note (GitExtensions clone instructions)
├── .gitignore
│
├── src/                      All game source code (~460K LOC C++)
│   ├── Winmain.cpp           WIN32 entry point (INT WINAPI WinMain at line 353)
│   ├── character.cpp/h       Core game entity (~16K lines)
│   ├── netplay.cpp/h         Network protocol (~13K lines)
│   ├── playmain.cpp/h        Main game loop / frame tick
│   ├── playsub.cpp/h         Game subsystem coordinator
│   ├── field.cpp/h           Map/field management
│   ├── fileread.cpp/h        Game-data file parser (*.inf, *.npc, *.ini, etc.)
│   ├── NetType.h             Global feature flags
│   ├── smPacket.h            Network packet structures; also #pragma comment CSAuth.lib (line 11)
│   ├── cracker.cpp           Anti-hack; NPGameLib pragma (lines 568,570) guarded by _npGAME_GUARD (currently DISABLED)
│   ├── Language/
│   │   ├── language.h        Active locale selector + locale-gated features
│   │   ├── jts.h/.cpp        Japanese charset handling
│   │   ├── English/          English string tables (*.h)
│   │   ├── Korean/           Korean string tables
│   │   ├── Chinese/          Chinese string tables
│   │   ├── Japanese/         Japanese string tables
│   │   ├── Brazil/           ...
│   │   ├── Argentina/        ...
│   │   ├── taiwan/           ...
│   │   ├── thai/             ...
│   │   └── veitnam/          ...
│   ├── smLib3d/              Custom 3D engine (DirectDraw4 + D3D Immediate Mode)
│   │   ├── smd3d.h           Umbrella include for the engine
│   │   ├── smDsx.cpp/h       DirectDraw/D3D device, surface management
│   │   ├── smMap3d.cpp/h     Map rendering, projection
│   │   ├── smObj3d.cpp/h     3D object rendering
│   │   ├── smRead3d.cpp/h    SMD/SMB binary loader
│   │   ├── smRend3d.cpp/h    Render pipeline
│   │   ├── smStage3d.cpp/h   Stage (map) geometry
│   │   ├── smTexture.cpp/h   Texture management
│   │   ├── smmatrix.cpp/h    Matrix math
│   │   ├── smSin.cpp/h       Trig table (lookup-based)
│   │   │   (game geometry helpers belong to core/GameMath.cpp/h)
│   │   ├── smJpeg.cpp/h      JPEG loading
│   │   ├── FilterEffect.cpp/h Screen-space filter effects
│   │   └── smType.h          Engine types (includes NetType.h for MAX_TEXTURE)
│   ├── HoBaram/              Particle/effect subsystem, login, party, physics
│   │   ├── NewEffect/        Script-driven effect system (uses Lua)
│   │   │   └── Script/lua/   Lua 5.x headers; libs via pragma lib
│   │   └── ...
│   ├── sinbaram/             UI, inventory, skills, items, quest UI, shop, trading
│   │   ├── SkillFunction/    Morayion.cpp, Tempskron.cpp (skill-specific logic)
│   │   └── ...
│   ├── Server/               Server-only logic (guarded by #ifdef _W_SERVER)
│   │   ├── OnSever.cpp       Server game loop (~36,450 lines); ServerWinMain at line 26761
│   │   ├── gameSQL.cpp/h     ODBC database layer
│   │   ├── DllServer.cpp/h   Billing/logging DLL interface; nSprite block at line 2601 is commented out
│   │   ├── PartySever.cpp    Party management (server side)
│   │   ├── ClientFuncPos.cpp Client position validation
│   │   ├── Svr_Damge.cpp     Server-side damage calculation
│   │   ├── svrEventSpawn.cpp Event spawn system
│   │   ├── openlive.cpp/h    Real-time event broadcasting
│   │   ├── PristonSQLDll.h   DLL import declarations for PristonSQLDll.dll
│   │   ├── DllServer.h       DLL interface: logging codes, bSql_* functions
│   │   ├── Gamesql.h         SQLDATA_BASE class (ODBC wrapper)
│   │   └── SqlStructuresh.h  SQL row structs
│   ├── TJBOY/                Clan system, voice chat, memory-mapped IPC
│   │   ├── clanmenu/         Clan UI and logic (18 .cpp files)
│   │   ├── isaocheck/        ISAO (Korean PC-bang billing) auth
│   │   ├── park/             DirectShow media player
│   │   └── Ygy/              Memory-map IPC, packet utilities
│   ├── Sound/                DirectSound wrapper (Dxwav, Wave)
│   ├── WinInt/               HTTP download thread, zip integration
│   │   ├── WinIntThread.h    Declares #pragma comment for wininet.lib (line 14) and ohZipLib.lib (line 15)
│   │   └── ZipLib.h          ZIP buffer/header types (no pragma; ohZipLib linked via WinIntThread.h)
│   ├── Park/                 HoMessageBox UI component
│   ├── smtoase/              SMD→ASE converter (standalone tool)
│   └── ...                   (individual subsystem files — see source list below)
│
├── Shared/
│   └── src/                  Utility library source (built by Shared.vcxproj)
│       ├── common.h          Umbrella header (not compiled, header only)
│       └── Utils/            5 .cpp + .h pairs (utils_exception, utils_filesystem,
│                             utils_logging, utils_string, utils_testing)
│
├── Library/                  Prebuilt static libraries linked by runmap3d
│   ├── Shared.lib            Built output of Shared.vcxproj
│   ├── smlib3d.lib           Prebuilt static lib — NOT referenced by any vcxproj entry
│   │                         or #pragma comment in active code. Present as artifact only;
│   │                         no duplicate-symbol risk since it is never linked.
│   ├── Lua.lib               Lua VM (linked via #pragma in lua.h:22)
│   ├── lualib.lib            Lua standard libraries (linked via #pragma in lauxlib.h:17)
│   ├── NPGameLib.lib         nProtect GameGuard (linked via #pragma in cracker.cpp:568,570
│   │                         BUT only when _npGAME_GUARD is defined — currently DISABLED)
│   ├── npkcrypt.lib          nProtect packet encryption (explicit in AdditionalDependencies
│   │                         as `nprotect\npkcrypt.lib`)
│   ├── nsprite.lib           nSprite client lib — pragma COMMENTED OUT in cracker.cpp:554;
│   │                         currently NOT linked in any active build
│   ├── nsprtsvr.lib          nSprite server lib — #pragma at DllServer.cpp:2606 is inside
│   │                         a block comment (/* ... */ lines 2602–2639); NOT linked
│   ├── HanDes.lib            Korean character handling — linked via MSBuild
│   │                         `<Library Include="HanDes.lib">` element (vcxproj:774)
│   ├── ohZipLib.lib          ZIP decompression — linked via #pragma in WinIntThread.h:15
│   ├── PristonSQLDll.lib     Import lib for PristonSQLDll.dll — linked via #pragma in
│   │                         DllServer.cpp:45
│   ├── odbc32.lib            Windows ODBC (explicit in AdditionalDependencies)
│   ├── odbcbcp.lib           ODBC bulk-copy (resolved via LibraryPath)
│   ├── odbccp32.lib          ODBC control panel (explicit in AdditionalDependencies)
│   ├── XPatchIC_mt.lib       XPatch auto-updater static lib — NOT referenced by any
│   │                         pragma or vcxproj entry in active configs; appears unused
│   └── XTrap4Launcher_mt.lib XTrap launcher integration — linked via #pragma in
│                             Winmain.cpp:366 only when _XTRAP_GUARD_4_ + _LANGUAGE_VEITNAM
│
├── Dependency/
│   └── DirectX8/
│       └── DXSDK/
│           ├── include/      DirectX 8 SDK headers (ddraw.h, dsound.h, etc.)
│           └── lib/          ddraw.lib, dxguid.lib, dsound.lib, d3dx8.lib, etc.
│           NOTE: This path IS in smrender LibraryPath but is NOT in runmap3d.vcxproj
│           LibraryPath — runmap3d uses the hardcoded developer path instead.
│
├── nprotect/                 nProtect GameGuard SDK
│   ├── nProtect.cpp/h        nP class: GameGuard process launch/check
│   │                         XOR 0xFF obfuscation of DLL names at nProtect.cpp:58
│   ├── PT_KeyCrypt.cpp/h     Packet key cryptography
│   ├── rc4.cpp/h             RC4 cipher implementation
│   ├── npkcrypt.h/.lib/.dll  Packet encryption SDK
│   ├── NPGameLib.h/.lib      GameGuard client SDK
│   └── CSAuth.h/.lib         CS (customer service) auth (pragma in smPacket.h:11)
│
├── XTrapSrcD5/               XTrap anti-cheat SDK (version D5)
│   ├── Client/               XTrap4Client.h, XTrap4Client_mt.lib
│   ├── ClientExt/            XTrap4ClientExt1_st.lib, _mt.lib, _mtdll.lib
│   └── Server/               ServerXTrap.h, XTrap4Server.dll, MessageProtocol.h
│
├── XTrapSrc/                 XTrap SDK (earlier version, .svn present)
├── XTrapSrc4/                XTrap SDK (version 4, .svn present)
├── XTrapSvrSrc/              XTrap server-side source; XTrapCC_mt.lib pragma in OnSever.cpp
│
├── Xigncode/                 Xigncode anti-cheat (zwave SDK)
│   ├── Client/               zwave_sdk_client.h, xtypes.h
│   ├── Server/               zwave_sdk_linker.h, zwave_sdk_linker.cpp (compiled in project)
│   └── ini/                  xigncode config (.zce files)
│
├── _Xigncode/                Alternate/newer Xigncode runtime (ncb.dll etc.)
│   ├── Client/               Client SDKs + stub .inc files
│   └── Server/               Server runtime DLLs
│
├── Resources/                Win32 resource files (.bmp, .ico, .rc)
│   └── Script1.rc            Main resource script (icons, bitmaps, menus)
│
├── smrender/                 Standalone model viewer (own solution)
│   ├── smrender.sln
│   ├── smrender.vcxproj
│   ├── main.cpp              WinMain for viewer (line 450)
│   ├── glue.cpp              Engine symbol stubs
│   ├── nettype.h             Minimal stub (MAX_TEXTURE only)
│   ├── smLib3d/              Copy of src/smLib3d
│   ├── Dependency/           Local copy of DirectX8 SDK (used by smrender only)
│   └── README.md
│
├── UnusedCode/               Dead code excluded from the project (not compiled)
│   └── nSprite/              nsprite.h, nsprtsvr.h — the #include at DllServer.cpp:2605
│                             is inside a block comment and never compiled
│
├── bin/                      Runtime directories (game data + build outputs)
│   ├── Client/               Client binary output + game assets
│   │   ├── game.exe          ClientRelease binary
│   │   ├── DebugClient.exe   Debug binary
│   │   ├── char/             Character/monster/NPC models (SMD/SMB files)
│   │   ├── field/            Map/field data (SMD/SMB + .ini)
│   │   ├── Effect/           Effect data files
│   │   ├── image/            UI bitmaps / textures
│   │   ├── wav/              Sound effects
│   │   ├── sky/              Sky textures
│   │   ├── weapons/          Weapon model data
│   │   ├── savedata/         Local save files
│   │   ├── hotuk.ini         Client config (encrypted)
│   │   ├── PristonTale.ini   Additional client settings
│   │   ├── SinBaRam.ini      UI configuration
│   │   ├── npkcrypt.dll      nProtect runtime
│   │   └── HanDes.dll        Korean font DLL
│   ├── Server/               Server binary output + server data
│   │   ├── ServerRelease.exe ServerRelease binary
│   │   ├── DebugServer.exe   DebugServer binary
│   │   ├── GameServer/       Server game data (read at runtime)
│   │   │   ├── Field/        Spawn/field files (.spm, .spp, .spc)
│   │   │   ├── Monster/      Monster definitions (.inf files)
│   │   │   ├── NPC/          NPC definitions (.npc files)
│   │   │   └── OpenItem/     Drop table files (.txt, EUC-KR encoded)
│   │   ├── DataServer/       Per-character save data (.dat, .war); gitignored
│   │   ├── FuncBox/          Function/event .dat files; gitignored
│   │   ├── PristonSQLDll.dll Database abstraction DLL
│   │   ├── Clan.dll          Clan system DLL
│   │   ├── npkcrypt.dll      nProtect runtime
│   │   ├── pthreadVC.dll     POSIX threads
│   │   └── hotuk_server.ini  Server config (plain text, EUC-KR)
│   ├── Obj/                  Compiler intermediate objects (gitignored via bin/Obj/)
│   ├── Database/             Pre-built SQL Server database files (.mdf/.ldf) and installer binaries (no .sql scripts)
│   ├── Tools/                Admin tools (HotukMgr.exe, PsUpdate.exe, etc.)
│   └── WebServer/            Apache + Tomcat stack for billing/web API
```

---

### Source File Index (Files Compiled by `runmap3d.vcxproj`)

The project compiles exactly these `.cpp` files (from `runmap3d.vcxproj:376-534`).
All paths relative to solution root.

**nprotect/** (2 files):
`nprotect/nProtect.cpp`, `nprotect/PT_KeyCrypt.cpp`

**src/** (root, 33 files):
`ActionGame.cpp`, `AreaServer.cpp`, `avictrl.cpp`, `BellatraFontEffect.cpp`,
`CAutoCamera.cpp`, `character.cpp`, `checkdll.cpp`, `cracker.cpp`,
`CurseFilter.cpp`, `Damage.cpp`, `Drawsub.cpp`, `effectsnd.cpp`, `field.cpp`,
`fileread.cpp`, `FontImage.cpp`, `FullZoomMap.cpp`, `Ime.cpp`,
`makeshadow.cpp`, `mini_dump.cpp`, `netplay.cpp`, `Particle.cpp`,
`pbackground.cpp`, `playmain.cpp`, `playsub.cpp`, `record.cpp`,
`sinHaQuest.cpp`, `SkillSub.cpp`, `smReg.cpp`, `smwsock.cpp`,
`STRCLASS.CPP`, `TextMessage.cpp`, `timer.cpp`, `Winmain.cpp`

**src/HoBaram/** (18 files):
`AssaParticle.cpp`, `HoAnimData.cpp`, `hoAssaParticleEffect.cpp`,
`HoEffect.cpp`, `HoLinkHeader.cpp`, `HoLogic.cpp`, `HoLogin.cpp`,
`HoMinMax.cpp`, `HoNewParticle.cpp`, `HoNewParticleMgr.cpp`, `HoOpening.cpp`,
`HoParticle.cpp`, `HoParty.cpp`, `HoPhysics.cpp`, `HoSky.cpp`,
`HoTextFile.cpp`, `LowLevelPetSystem.cpp`, `PCBangPetSystem.cpp`

**src/HoBaram/NewEffect/** (8 files):
`HoEffectController.cpp`, `HoEffectMain.cpp`, `HoEffectManager.cpp`,
`HoEffectModel.cpp`, `HoEffectResMgr.cpp`, `HoEffectUtil.cpp`,
`HoEffectView.cpp`, `HoNewEffectFunction.cpp`

**src/HoBaram/NewEffect/math/** (4 files):
`COLOR3.CPP`, `COLOR4.CPP`, `MATRIX4.CPP`, `POINT3.CPP`

**src/HoBaram/NewEffect/Script/** (2 files):
`PiScript.cpp`, `PiScriptLuaCommand.cpp`

**src/sinbaram/** (36 files):
`AssaEffect.cpp`, `AssaParticle7.cpp`, `AssaTestParticle.cpp`, `AssaUtil.cpp`,
`HaPremiumItem.cpp`, `HaQuest.cpp`, `sin3D.cpp`, `sinAssaParticle.cpp`,
`sinAssaSkillEffect.cpp`, `sinCharStatus.cpp`, `sinEffect.cpp`, `sinEffect2.cpp`,
`sinEvent.cpp`, `sinHelp.cpp`, `sinHelpPet.cpp`, `sinInterFace.cpp`,
`sinInvenTory.cpp`, `sinItem.cpp`, `sinMain.cpp`, `sinMessageBox.cpp`,
`sinMsg.cpp`, `sinParkPcBangPet.cpp`, `sinParticle.cpp`, `sinPetMessage.cpp`,
`sinPublicEffect.cpp`, `sinQuest.cpp`, `sinShop.cpp`, `sinSkill.cpp`,
`sinSkillEffect.cpp`, `sinSkill_Info.cpp`, `sinSOD2.cpp`, `sinSubMain.cpp`,
`sinTrade.cpp`, `sinUtil.cpp`, `sinWarpGate.cpp`, `YameEffect.cpp`

**src/sinbaram/SkillFunction/** (2 files):
`Morayion.cpp`, `Tempskron.cpp`

**src/Server/** (8 files):
`ClientFuncPos.cpp`, `DllServer.cpp`, `gameSQL.cpp`, `OnSever.cpp`,
`openlive.cpp`, `PartySever.cpp`, `svrEventSpawn.cpp`, `Svr_Damge.cpp`

**src/smLib3d/** (13 files):
`FilterEffect.cpp`, `smDsx.cpp`, `smgeosub.cpp`, `smJpeg.cpp`, `smMap3d.cpp`,
`smmatrix.cpp`, `smObj3d.cpp`, `smRead3d.cpp`, `smRend3d.cpp`, `smSin.cpp`,
`smStage3d.cpp`, `game/world/StageObjects.cpp`, `smTexture.cpp`

**src/Language/** (1 file):
`Language/jts.cpp`

**src/TJBOY/clanmenu/** (18 files):
`BMPsmooth.cpp`, `cE_chatlist.cpp`, `cE_chip.cpp`, `cE_CJoin.cpp`,
`cE_Cmake.cpp`, `cE_CViewClanInfo.cpp`, `cE_deletecha.cpp`,
`cE_isclanmember.cpp`, `cE_Notice.cpp`, `cE_nouser.cpp`, `cE_report.cpp`,
`cE_Updatecldata.cpp`, `cE_user.cpp`, `clan_Enti.cpp`, `GuideHelp.cpp`,
`Help.cpp`, `tjclan.cpp`, `tjScroll.cpp`

**src/TJBOY/isaocheck/** (2 files):
`auth.cpp`, `isaocheck.cpp`

**src/TJBOY/park/** (2 files):
`MicVolume.cpp`, `ParkDXPlayer.cpp`

**src/TJBOY/Ygy/** (4 files):
`memmap/memmap.cpp`, `Packet/Packet.cpp`, `Process/Process.cpp`, `Util.cpp`

**src/WinInt/** (2 files):
`WavIntHttp.cpp`, `WinIntThread.cpp`

**src/Park/** (1 file):
`Park/HoMessageBox.cpp`

**src/Sound/** (2 files):
`Sound/Dxwav.cpp`, `Sound/Wave.cpp`

**Xigncode/Server/** (1 file):
`Xigncode/Server/zwave_sdk_linker.cpp`

---

### Preprocessor Defines & Feature Flags

### `src/shared/NetType.h` — Global Flags

```cpp
#define _NEW_ITEM_FORMCODE_       // New item authentication
#define _NEW_ITEM_FORMCODE2       // Chinese/English server encryption
#define _NEW_ITEM_FORMCODE3       // Thai/Japanese encryption
#define _WINMODE_DEBUG            // Enables _DEBUG_SOCKET
#define _DEBUG_SOCKET             // (derived from _WINMODE_DEBUG)
#define USE_NEW_SQLFUNCTIONS      // New SQL function set
#define USE_NEW_FEATURES          // New feature set
//#define _USE_DYNAMIC_ENCODE     // Dynamic packet encoding (disabled)
//#define _SERVER_MODE_OLD        // Old server mode (disabled)
```

### `src/shared/Language/language.h` — Locale & Features

Only **one** `_LANGUAGE_*` define should be active at a time:

| Define | Region |
|--------|--------|
| `_LANGUAGE_ENGLISH` | English (default, currently active) |
| `_LANGUAGE_KOREAN` | Korea |
| `_LANGUAGE_CHINESE` | China |
| `_LANGUAGE_JAPANESE` | Japan |
| `_LANGUAGE_TAIWAN` | Taiwan |
| `_LANGUAGE_THAI` | Thailand |
| `_LANGUAGE_PHILIPIN` | Philippines |
| `_LANGUAGE_VEITNAM` | Vietnam |
| `_LANGUAGE_ARGENTINA` | Argentina |
| `_LANGUAGE_BRAZIL` | Brazil |

Each locale controls additional feature flags, packet XOR key
(`_PACKET_PASS_XOR`), window mode, and XTrap configuration strings.

Key feature flags derived from locale (examples from language.h, current English config):

| Flag | Value/Status | Meaning |
|------|--------|---------|
| `_LANGUAGE_WINDOW` | defined | Window mode enabled (English, Vietnamese, Chinese) |
| `_PACKET_PASS_XOR` | `0xED` (English) | XOR byte for packet obfuscation. Confirmed per `src/shared/Language/language.h:124–146`: Chinese=`0xAE`, Taiwan=`0xCA`, English=`0xED`, Brazil=`0x6E`, Argentina=`0x7A`, Thai=`0x6A`. Korean, Japanese, and Vietnamese locales have **no** `_PACKET_PASS_XOR` define — XOR is disabled (`bEncXor=0`, `src/shared/smwsock.cpp:1218`). |
| `_ON_PET` | defined | Pet system enabled |
| `_ON_MAP` | defined | In-game map enabled |
| `_ON_PRIVATE_SHOP` | defined | Private shop enabled |
| `_QUEST_CHAOS_WING` | defined | Chaos wing quest enabled |
| `_LANGUAGE_ENGLISH_NEXTUP` | defined | "Next up" feature set |
| `_CUSTOM_FONT` | defined | Custom TTF font rendering |
| `_MODE_EXP64` | defined | 64-bit experience points |
| `_SECURITY_UPDATE` | defined (English) | Security update code paths |
| `_XIGNCODE_SERVER` | defined | Xigncode server-side anti-cheat (active) |
| `_XIGNCODE_CLIENT` | commented out | Xigncode client-side (disabled) |
| `_NEW_PARTRADE` | defined | New party trade system |
| `_WINMODE_DEBUG` | defined | GM/debug mode |
| `ATTACK_RATE` | `70` | Damage reduction factor (global balance constant) |
| `DEFENSE_RATE` | `80` | Defense reduction factor |
| `_npGAME_GUARD` | commented out (in cracker.cpp) | nProtect GameGuard client guard (DISABLED) |

### Server-Specific Defines (from `hotuk_server.ini`)

These are runtime configuration values (not compile-time), parsed by
`smConfigDecode("hotuk_server.ini")` (`src/client/Winmain.cpp:388`):

| INI key | Meaning |
|---------|---------|
| `*MODE SERVER` | Triggers server path when `smConfig.WinMode < 0` |
| `*MAX_USERS 100` | Maximum simultaneous player connections |
| `*ODBC_NAME`, `*ODBC_ACCOUNT`, `*ODBC_PASSWORD` | SQL Server ODBC connection |
| `*GAME_SERVER` | Server name + 3 IP addresses |
| `*CLAN_SERVER` | Clan server host + port (x2) |
| `*SERVER_NAME` | Display name |
| `*VERSION` | Protocol version check (1800) |
| `*ENABLE_SERVER_EXP 200` | Server experience multiplier |
| `*EVENT_BLESSCASTLE` | Enable Bless Castle event |
| `*EVENT_SIEGE_TIME 2 15` | Siege time (hour + minute) |
| `*ADMIN_COMMAND "gm1"` | GM account names |
| `*ADMINISTRATOR_IP` | Allowed admin IPs |
| `*DEBUG_ID` | Account that can use debug commands |
| `*BLOCK_LEVEL 1` | Minimum level for blocking |
| `*PK_LOG` | Enable PK logging |
| `*SERVER_RECORD_MEM` | Enable memory recording |
| `*CHECK_POTION_COUNT 10000` | Anti-abuse: max potion count to check |

---

### Linker Dependencies

### `AdditionalDependencies` (explicit in vcxproj for all active client/server configs)

```
nprotect\npkcrypt.lib   — nProtect packet encryption (relative to solution root)
odbc32.lib              — Windows ODBC driver manager
odbccp32.lib            — ODBC control panel
winmm.lib               — Windows Multimedia (timers, joystick)
ddraw.lib               — DirectDraw 4 (resolved via LibraryPath)
dxguid.lib              — DirectX GUIDs (resolved via LibraryPath)
dsound.lib              — DirectSound (resolved via LibraryPath)
```

Note: the legacy `Release|Win32` config uses absolute paths
`C:\DXSDK\lib\ddraw.lib` and `C:\DXSDK\lib\dxguid.lib` — this is a legacy
remnant and will fail on any machine where DirectX SDK is not at `C:\DXSDK`.
The active configurations use `ddraw.lib`/`dxguid.lib` resolved through
`LibraryPath` which includes `$(SolutionDir)\Library` and
`D:\MyProjects\GameDev\Extern Librarys\DirectX8\DXSDK\lib\` (a hardcoded
developer path). On a fresh machine you must either put the SDK at that path
or override `LibraryPath` in your user `.props` file.

### `Library/` Directory — Prebuilt Static Libraries

Full accounting of how each library is linked:

| Library | Linked via | Active? | Purpose |
|---------|------------|---------|---------|
| `Library/Shared.lib` | Project reference (vcxproj:800) | Yes | Shared utilities |
| `Library/Lua.lib` | `#pragma comment` in `src/client/HoBaram/NewEffect/Script/lua/lua.h:22` | Yes | Lua 5.x VM |
| `Library/lualib.lib` | `#pragma comment` in `lauxlib.h:17` | Yes | Lua standard libraries |
| `Library/NPGameLib.lib` | `#pragma comment` in `src/client/cracker.cpp:568,570` under `#ifdef _npGAME_GUARD` | **No** — `_npGAME_GUARD` is commented out | nProtect GameGuard client |
| `Library/npkcrypt.lib` (in nprotect/) | Explicit in AdditionalDependencies as `nprotect\npkcrypt.lib` | Yes | nProtect encryption |
| `Library/HanDes.lib` | `<Library Include="HanDes.lib">` MSBuild item at vcxproj:774 | Yes | Korean character handling |
| `Library/nsprite.lib` | `#pragma comment` at `src/client/cracker.cpp:554` is **COMMENTED OUT** (`//#pragma`) | **No** | nSprite client rendering |
| `Library/nsprtsvr.lib` | The `#pragma comment(lib,"nSprite\\nsprtsvr.lib")` at `DllServer.cpp:2606` is **inside a block comment** (`/* ... */` spanning lines 2602–2639). The entire nSprite section is commented out. | **No** | nSprite server anti-cheat renderer (Chinese build only); not linked in any active configuration |
| `Library/ohZipLib.lib` | `#pragma comment` in `src/client/WinInt/WinIntThread.h:15` | Yes | ZIP decompression |
| `Library/PristonSQLDll.lib` | `#pragma comment` in `src/server/DllServer.cpp:45` | Yes (server) | Import lib for PristonSQLDll.dll |
| `Library/smlib3d.lib` | **Not referenced anywhere** in vcxproj or source pragmas | **No** | Prebuilt artifact; smLib3d sources are compiled directly instead |
| `Library/odbc32.lib` | Explicit in AdditionalDependencies | Yes | ODBC (local copy of system lib) |
| `Library/odbcbcp.lib` | Resolved via LibraryPath | Yes | ODBC bulk-copy |
| `Library/odbccp32.lib` | Explicit in AdditionalDependencies | Yes | ODBC control panel |
| `Library/XPatchIC_mt.lib` | **Not referenced anywhere** in vcxproj or source pragmas | **No** | XPatch auto-patcher client library (exports `XPatchStart`, `LoadXPatchDll`, `PatchDllBin`, `GetXPatchPath`, etc.); present as an unused artifact — XPatch update integration was never enabled in this build |
| `Library/XTrap4Launcher_mt.lib` | `#pragma comment` in `src/client/Winmain.cpp:366` under `#ifdef _XTRAP_GUARD_4_` + `#ifdef _LANGUAGE_VEITNAM` | **No** (both guards disabled) | XTrap launcher integration |

### Anti-Cheat Libraries (conditional on language/feature flags)

| Library | Condition | Location | Status |
|---------|-----------|----------|--------|
| `XTrapSrcD5/Client/XTrap4Client_mt.lib` | `#ifdef _XTRAP_GUARD_4_CLIENT` | `#pragma comment` in `src/client/Winmain.cpp:61` | Disabled |
| `XTrapSrcD5/ClientExt/XTrap4ClientExt1_st.lib` | `#ifdef _XTRAP_GUARD_4_CLIENT` | `#pragma comment` in `src/client/Winmain.cpp:66` | Disabled |
| `XTrapSrcD5/ClientExt/XTrap4ClientExt1_mt.lib` | `#ifdef _XTRAP_GUARD_4_CLIENT` | `#pragma comment` in `src/client/Winmain.cpp:67` | Disabled |
| `XTrapSrcD5/ClientExt/XTrap4ClientExt1_mtdll.lib` | `#ifdef _XTRAP_GUARD_4_CLIENT` | `#pragma comment` in `src/client/Winmain.cpp:68` | Disabled |
| `XTrapSrcD5/Launcher/XTrap4Launcher_mt.lib` | `#ifdef _XTRAP_GUARD_4_` + `#ifdef _LANGUAGE_VEITNAM` | `#pragma comment` in `src/client/Winmain.cpp:366` | Disabled |
| `XTrapSvrSrc/XTrapCC_mt.lib` | Unconditional `#pragma comment` in `src/server/OnSever.cpp` | Inside OnSever.cpp | Active (server) |

XTrap client guard is currently **disabled** in `language.h` (all `_XTRAP_GUARD_4_*`
defines are commented out). Xigncode server-side (`_XIGNCODE_SERVER`) is active.

Note: `XTrapCC_mt.lib` is the only XTrap lib that appears unconditionally linked (server only).

### System Libraries (via `#pragma comment`)

```cpp
imm32.lib      — IME input method (src/client/Winmain.cpp:136)
vfw32.lib      — Video for Windows (src/client/avictrl.h:4)
strmiids.lib   — DirectShow stream GUIDs (src/client/TJBOY/park/ParkDXPlayer.cpp:5)
dxguid.lib     — DirectX GUIDs (src/client/TJBOY/park/ParkDXPlayer.cpp:6, also in AdditionalDependencies)
shlwapi.lib    — Shell string/path functions (Shared/src/common.h via pragma)
wsock32.lib    — Winsock (src/shared/smwsock.cpp:25)
wininet.lib    — WinINet HTTP (src/client/WinInt/WinIntThread.h:14; also src/client/Winmain.cpp:368 under VEITNAM)
Urlmon.lib     — URL Moniker (src/client/Winmain.cpp:367 under _XTRAP_GUARD_4_ + VEITNAM; disabled)
nprotect/CSAuth.lib — nProtect CS auth (src/shared/smPacket.h:11)
ws2_32.lib     — Winsock 2 (src/client/TJBOY/isaocheck/auth.cpp:1)
tjboy/HookDll.lib — TJBOY hook DLL (src/client/TJBOY/Ygy/Process/Process.cpp)
```

---

### Entry Points

### Client Entry Point

`src/client/Winmain.cpp:353`:
```cpp
INT WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPreInst, LPSTR lpCmdLine, INT nCmdShow)
```

Execution flow:
1. `Utils_Log(LOG_DEBUG, " ------------ WINMAIN ...")` — log start
2. `#ifdef _W_SERVER`: `smConfigDecode("hotuk_server.ini")` (line 388) — read server INI
3. `else`: `smConfigDecode("hotuk.ini")` (line 390) — read client INI
4. `DecodeCmdLine(lpCmdLine)` (line 394) — parse command line (defined at line 4522)
5. `InitializeCriticalSection` x3 at lines 397-399
6. **`#ifdef _W_SERVER`: if `smConfig.WinMode < 0`, call `ServerWinMain(...)` (line 406) and return** — server branch
7. Client path: `#ifdef _DEBUG` → `AllocConsole()` (line 358) → console redirect; then DirectX init, window creation, game loop

### Server Entry Point (`_W_SERVER`)

When `*MODE SERVER` is set in `hotuk_server.ini`, `smConfig.WinMode` is
negative and `WinMain` delegates to `ServerWinMain` declared at
`src/client/Winmain.cpp:299`:
```cpp
extern INT WINAPI ServerWinMain(HINSTANCE hInst, HINSTANCE hPreInst,
                                LPSTR lpCmdLine, INT nCmdShow);
```

**Definition confirmed at `src/server/OnSever.cpp:26761`**:
```cpp
INT WINAPI ServerWinMain(HINSTANCE hInst, HINSTANCE hPreInst, LPSTR lpCmdLine, INT nCmdShow)
```

This is the primary server game loop, driving all server-side logic from within
the 36,450-line `OnSever.cpp`. The `XTrapCC_mt.lib` (XTrap server lib) pragma
is also in this file.

### Debug Console

When `_DEBUG` is defined (Debug configs), `WinMain` calls `AllocConsole()` and
redirects `stdout` to it (`src/client/Winmain.cpp:350-360`), providing a console
window alongside the game window for debug output.

---

### Client/Server Code Separation

The same ~460K LOC source tree compiles both executables. The split is governed
exclusively by `#ifdef _W_SERVER` in server configurations. Key patterns:

```cpp
// Server-only block:
#ifdef _W_SERVER
    // … server code …
#else
    // … client code (or stub) …
#endif
```

```cpp
// Client-only block:
#ifndef _W_SERVER
    // … client code …
#endif
```

Notable files with dual-mode code:
- `src/client/Winmain.cpp` — `WinMain` conditionally invokes `ServerWinMain`
- `src/server/gameSQL.cpp:12` — entire ODBC DB layer is `#ifdef _W_SERVER`
- `src/server/OnSever.cpp` — ~36,450 line server loop with heavy `#ifdef _W_SERVER` sections; `ServerWinMain` at line 26761
- `src/shared/character.cpp` (~16K lines) — entity logic with scattered server/client guards
- `src/shared/netplay.cpp` (~13K lines) — network I/O with client/server packet handlers

---

### Include Path Configuration

Additional include directories for all active configurations (`runmap3d.vcxproj:146,190,240,290`):
```
$(SolutionDir)\Shared\src\
$(SolutionDir)\src\
```

The `smrender` project additionally includes `$(ProjectDir)` and `$(ProjectDir)Shared`
and the DirectX SDK via `$(ProjectDir)Dependency\DirectX8\DXSDK\lib`.

Because `$(SolutionDir)\src\` is an include path, headers are included with
paths relative to `src/`, e.g.:
```cpp
#include "smlib3d\\smd3d.h"       // → src/shared/smLib3d/smd3d.h
#include "sinbaram\\sinlinkheader.h"
#include "Language\\language.h"
#include "hoBaram\\holinkheader.h"
```
Note the Windows-style double backslash in many older includes — these work on
MSVC but would fail with GCC/Clang.

Notable: `src/client/Winmain.cpp:1` defines `#define _SINBARAM` before any includes. This
guards several sinbaram subsystem initializations within Winmain.cpp itself.

---

### Runtime Data Layout

At runtime (after the post-build copy script runs), both client and server find
their game data in their respective `bin/` subdirectories:

```
bin/Client/
    char/           Character/monster/NPC models (.smd, .smb)
    field/          Map geometry + config (.smd, .ini)
    Effect/         Visual effect definitions
    image/          UI textures
    wav/            Sound effects
    hotuk.ini       Encrypted client config
    PristonTale.ini Supplemental settings
    SinBaRam.ini    UI settings

bin/Server/
    GameServer/
        Field/      Spawn files (.spm = monster spawn, .spp = pattern, .spc = castle)
        Monster/    Monster stat files (.inf, EUC-KR)
        NPC/        NPC definition files (.npc, EUC-KR)
        OpenItem/   Drop table files (.txt, EUC-KR)
    DataServer/     Per-character save data (.dat files, .war warzone data); gitignored
    FuncBox/        Function/event .dat files; gitignored
    hotuk_server.ini Server config (plain text, EUC-KR)
    PristonSQLDll.dll  Database layer DLL
    Clan.dll           Clan system DLL
    pthreadVC.dll      POSIX threads runtime
```

The `copyServer.bat` script copies `char/` and `field/` from Client to Server
on first server build because both share the same model/map assets, but the
server must have local copies for path resolution. Image files (`.bmp`, `.tga`,
`.jpg`) are excluded by `serverCopyExclude.txt` since the server does not
render graphics.

---

### Anti-Cheat Integration

Three anti-cheat systems are present in the codebase. Their activation is
controlled by defines in `language.h`:

| System | Client define | Server define | Status |
|--------|--------------|---------------|--------|
| nProtect GameGuard | `_npGAME_GUARD` (in cracker.cpp, commented out) | Unconditionally in nprotect/nProtect.cpp (but `_npGAME_GUARD` gate disabled) | **Disabled** |
| XTrap D5 | `_XTRAP_GUARD_4_CLIENT` | `_XTRAP_GUARD_4_SERVER` | **Disabled** (commented out in language.h) |
| XTrap CC | N/A | Unconditional `#pragma` in `OnSever.cpp` | **Active** (server only) |
| Xigncode (zwave) | `_XIGNCODE_CLIENT` | `_XIGNCODE_SERVER` | Server enabled; client disabled |

The nProtect code in `nprotect/nProtect.cpp` implements process detection,
CRC checking, and encrypted function name tables (obfuscated with XOR `0xff`,
`nprotect/nProtect.cpp:58`). It dynamically loads `NPCHK.DLL`, `npmon.exe`
(misspelled as `findhack.exe` in pass_char[0]), `NPPSK.DLL` via the `nP` class.
The DLL/EXE names are stored as XOR-obfuscated strings in `securetext[6][20]`
and decoded at runtime via the pass_char array.

The `nprotect/nProtect.cpp` also references `nprotect/CSAuth.h` (via `src/shared/smPacket.h:10-11`
pragma: `nprotect\CSAuth.lib`).

---

### Build Requirements

1. **Windows only** — Win32 API, DirectDraw, DirectSound, ODBC.
2. **Visual Studio 2022** (v143 toolset) or any VS that has v143. The `.sln`
   header says VS 14 (2015) but all vcxproj files now specify v143.
3. **Win32 (x86) platform only** — no x64 target exists. The engine binary
   format, pointer sizes in SMD/SMB files, and DirectX 8 SDK assumptions all
   require 32-bit.
4. **DirectX 8 SDK** — must be accessible via `LibraryPath`. The vcxproj
   hardcodes `D:\MyProjects\GameDev\Extern Librarys\DirectX8\DXSDK\lib\` as
   the primary path for active configs, and `C:\DXSDK\lib\` in the legacy
   Release config. Copy or symlink the SDK (available in `Dependency/DirectX8/DXSDK/`)
   to one of those paths, or add the correct path to your user `.props` file
   (`$(UserRootDir)\Microsoft.Cpp.$(Platform).user.props`).
   **Note**: `Dependency/DirectX8/DXSDK/` is used by `smrender` (local LibraryPath)
   but NOT by `runmap3d.vcxproj` — you must use the hardcoded developer path
   or override it.
5. **SQL Server** (or compatible ODBC data source) — the server requires an
   ODBC DSN configured in `hotuk_server.ini` (`*ODBC_NAME`, `*ODBC_ACCOUNT`,
   `*ODBC_PASSWORD`). `bin/Database/DATA/` contains pre-built SQL Server `.mdf`/`.ldf` database files (accountdb, BillingDb, BillingLogDb, ClanDB, GameLogDB, ItemLogDB, LogDB, PCRoom, PCRoomLog, PTClassPortal, SodDb, SoD2DB) — these are binary SQL Server attach-files, **not** SQL scripts. No `.sql` schema scripts are present in the repository; use SQL Server Management Studio to attach these files directly.
6. **Character set: MultiByte (MBCS)** — do not switch to Unicode; Korean
   strings and data file parsing depend on MBCS.

---

### Gotchas & Non-Obvious Conventions

- **`smlib3d.lib` in Library/ is UNUSED**: The prebuilt static library exists
  alongside the smLib3d source but is never referenced by any `#pragma comment`,
  `AdditionalDependencies`, or vcxproj `<Library>` item. The vcxproj compiles
  `src/smLib3d/*.cpp` directly. There is NO duplicate symbol risk. The `.lib`
  is simply an old build artifact.

- **`XPatchIC_mt.lib` in Library/ is UNUSED**: No reference to this library
  exists in any `#pragma comment`, vcxproj `<Library>`, or `AdditionalDependencies`
  in the active build configurations. Confirmed purpose (from exported symbol strings):
  it is an XPatch auto-patcher client library (`XPatchStart`, `LoadXPatchDll`, `PatchDllBin`,
  `GetXPatchPath`). XPatch update integration was never enabled in this build.

- **`ServerWinMain` is confirmed at `src/server/OnSever.cpp:26761`**: The extern
  declaration at `src/client/Winmain.cpp:299` is fulfilled by the definition in
  `OnSever.cpp`. The file is EUC-KR encoded (making text search unreliable in
  UTF-8 tools) and 36,450 lines long.

- **`nSprite` is entirely commented out**: The include `"..\\nSprite\\nsprtsvr.h"` at
  `src/server/DllServer.cpp:2605` and the `#pragma comment(lib,"nSprite\\nsprtsvr.lib")`
  at line 2606 are **both inside a block comment** (`/*...*/` spanning lines 2602–2639 of
  `DllServer.cpp`). The entire nSprite section — originally for the Chinese build
  (`#ifdef _LANGUAGE_CHINESE`) — is dead code. `nSprite_Init()` at line 490 calls
  the stub version (lines 2645–2648) which simply returns `TRUE`. Neither
  `Library/nsprtsvr.lib` nor the headers in `UnusedCode/nSprite/` are used in any
  active build. The path discrepancy (`nSprite\nsprtsvr.lib` vs `Library/nsprtsvr.lib`)
  is moot because the pragma is commented out.

- **`SrcServer/PristonSQLDll.h` referenced but directory missing**: `runmap3d.vcxproj`
  has a `<ClInclude Include="SrcServer\PristonSQLDll.h">` but `SrcServer/` does
  not exist in the repository. The actual header is at `src/server/PristonSQLDll.h`
  (also listed separately). This is a stale/duplicate vcxproj entry.

- **`_npGAME_GUARD` is DISABLED**: The define at `src/client/cracker.cpp` (line ~565)
  is commented out. This means `NPGameLib.lib` is never linked and GameGuard
  client protection is inactive. Do not assume GameGuard is running based on the
  presence of `nprotect/` source.

- **EUC-KR encoding**: Most game-data files and many Korean comments in source
  files use EUC-KR (Korean Code Page 949). The resource compiler is configured
  with `Culture 0x0412` (Korean). If you open source files in UTF-8 editors,
  Korean comments will appear as garbage. Use a hex editor or EUC-KR aware tool
  to read them accurately. `wc -l` and `grep` on raw files are reliable; text
  search for Korean content is not.

- **`RuntimeLibrary MultiThreadedDebug` in ClientRelease**: The ClientRelease
  config uses `MultiThreadedDebug` runtime (not `MultiThreaded`). This is
  unusual and means the release client binary links the debug CRT. It is
  intentional — likely for stability and easier production debugging in this
  aging codebase.

- **`_CRT_SECURE_NO_WARNINGS`**: Defined in all active configurations. The
  codebase extensively uses unsafe CRT functions (`strcpy`, `sprintf`, `gets`,
  etc.) and this suppresses the warnings. Do not remove this define without
  extensive refactoring.

- **`RuntimeTypeInfo false`**: RTTI is disabled in all runmap3d configurations.
  `dynamic_cast` will not work. The codebase uses manual type identification
  via integer codes or virtual function dispatch instead.

- **`IgnoreSpecificDefaultLibraries libc.lib;libcmt.lib`**: These older single-
  threaded CRT libs are excluded to prevent conflicts with the multithreaded CRT.

- **Language string tables in headers**: All locale strings are `#define`
  macros or `extern char*` in header files under `src/Language/English/`,
  `src/Language/Korean/`, etc. There are no `.resx` or externalized string
  resources. To localize, you switch the `_LANGUAGE_*` define and rebuild.

- **`Dependency/DirectX8/DXSDK/` is NOT used by `runmap3d.vcxproj`**: Only
  `smrender/smrender.vcxproj` uses the in-repo SDK via
  `$(ProjectDir)Dependency\DirectX8\DXSDK\lib`. The main project's LibraryPath
  points to `D:\MyProjects\GameDev\Extern Librarys\DirectX8\DXSDK\lib\`. On a
  new machine, copy the `Dependency/DirectX8/DXSDK/lib/` contents to that path
  or add an override in user.props.

- **`_SINBARAM` define**: `src/client/Winmain.cpp:1` defines `#define _SINBARAM` at
  the very top, before any includes. This guards sinbaram subsystem
  initialization blocks within Winmain.cpp. It is not defined globally (not in
  vcxproj preprocessor definitions).

- **`winmm.lib` missing from active configs**: The AdditionalDependencies for
  all active configs includes `winmm.lib` — it is present and resolved via the
  system library path (not `Library/`).

---

### Cross-References

- `docs/engine/` — for `smLib3d` rendering engine internals, SMD/SMB format
- `docs/networking/` — for packet structure, `netplay.cpp`, `smwsock.cpp`
- `docs/server/` — for server loop (`OnSever.cpp`), SQL layer, spawn system
- `docs/data/npc-script-format.md` — for NPC data file format (`.npc`)
- `docs/gameplay/character-system.md` — for `character.cpp/h` entity system
- `docs/systems/anticheat-and-security.md` — for nProtect/XTrap/Xigncode details
- `docs/systems/localization.md` — for locale system and string table details
- `src/smtoase/README.md` — authoritative SMD/SMB binary format reference
- `smrender/README.md` — model viewer build and usage
