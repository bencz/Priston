# Priston Tale

This repository contains the original Priston Tale client/server gameplay code
being ported to a portable 64-bit build. The current Windows and Linux builds
produce a Vulkan client and a dedicated server while preserving the original
`_W_SERVER` conditionals. Both roles retain shared implementation files;
physical organization follows domains, without separate client/server trees.

The current port provides:

- a Vulkan 1.3 renderer, the only graphics backend, on Windows (Win32 window)
  and Linux (SDL window/input integration and an SDL-created Vulkan surface);
- the original client opening, login, character selection and world flow;
- the original dedicated server loop and gameplay handlers;
- normalized account storage with SQLite for local development or PostgreSQL;
- explicit conversion of 32-bit character records and both known `.INX`
  layouts on a 64-bit runtime;
- runtime-selected scalar/SIMD engine paths;
- Windows x64 (Visual Studio) and Linux (Ninja) build presets.

The client and server are functional enough for local integration testing, but
visual parity and 64-bit conversion are still in progress. Known work includes
NPC/HUD rendering, startup responsiveness, remaining legacy file layouts and a
packet-by-packet network protocol migration.

## Download client/server assets:

https://drive.google.com/file/d/1E5dtRBwz3ahBFBz0zfIwyHiKJXwdElIX

## Code navigation

Start with [AGENTS.md](AGENTS.md), the [current code map](docs/architecture/code-map.md) and the
[render pipeline](docs/architecture/render-pipeline.md).
The game and mesh C++ targets use explicit CMake source lists. The obsolete
`runmap3d.sln`, `.vcproj`, `.vcxproj` and `.filters` projects were removed; use
`CMakeLists.txt` and the presets below for both platforms. The bundled DX8 SDK (`Dependency/`)
was removed and is not required. Project-owned rendering uses native typed
geometry/material contracts and CPU UI images, not obsolete graphics API or
display-surface emulation; frozen asset codes remain at the decoding boundary.
See the render pipeline reference for ownership, backend validation and limits,
and the [Vulkan backend](docs/architecture/vulkan-backend.md) reference for the
renderer itself (the former Direct3D 11 and OpenGL backends were removed).

## Linux build

SDL2, FreeType, SQLite, OpenSSL, libcurl, Lua, zlib and FFmpeg come from the
distribution. The mesh, texture, shader and Vulkan libraries (basisu,
meshoptimizer, MikkTSpace, zstd, glslang, SPIRV-Tools, SPIRV-Cross,
Vulkan-Headers, volk and Vulkan Memory Allocator) come from vcpkg, pinned to
the same baseline as Windows: distributions either do not package them or ship
older, API-incompatible versions. Only those libraries are installed by vcpkg on
Linux; the remaining `vcpkg.json` entries are Windows-only. No Vulkan library is
linked: the client loads the system Vulkan loader (`libvulkan.so.1`) at run
time and needs a Vulkan 1.3 driver. There is no macOS preset.

On Debian/Ubuntu, install the toolchain, vcpkg prerequisites and system
libraries:

```sh
sudo apt-get install build-essential cmake ninja-build pkg-config git curl zip unzip tar \
    libsdl2-dev libfreetype-dev libsqlite3-dev libssl-dev \
    libcurl4-openssl-dev liblua5.4-dev zlib1g-dev \
    libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libswresample-dev
```

Add `libpq-dev` for the PostgreSQL server backend. CMake 3.21+ and a C++17
compiler are required. To run the client, the Vulkan loader and a driver must be
installed (for example `libvulkan1` and `mesa-vulkan-drivers`, or the GPU
vendor's driver). Linux builds are compile-checked; the client's runtime on real
Linux hardware has not been validated by the automated workflow.

Clone and bootstrap vcpkg once, and export `VCPKG_ROOT` (for example in
`~/.bashrc`); every preset loads the vcpkg toolchain from it:

```sh
git clone https://github.com/microsoft/vcpkg.git ~/vcpkg
~/vcpkg/bootstrap-vcpkg.sh -disableMetrics
export VCPKG_ROOT=~/vcpkg
```

Then configure and build. The first configure compiles the vcpkg libraries
into `build/<preset>/vcpkg_installed`; later configures reuse vcpkg's binary
cache.

```sh
cmake --preset linux-vulkan
cmake --build --preset linux-vulkan
ctest --test-dir build/linux-vulkan --output-on-failure
```

`linux-scalar` is the same configuration without the optional x86 SIMD paths.

Executables are written directly to the asset directories:

```sh
cd bin/Server
./PristonServer

cd bin/Client
./PristonClient
```

The programs must run from their respective directories because the original
game resolves configuration and assets relative to the working directory.

To build only the SQLite server, use:

```sh
cmake --preset server-sqlite
cmake --build --preset server-sqlite
```

Select `server-postgresql` for the other database backend.

## Windows x64 / Vulkan build

Install Visual Studio 2022 or 2026 with **Desktop development with C++**, the
Windows SDK, CMake tools and vcpkg. From PowerShell in the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1 -Test
```

The script selects the installed Visual Studio, configures `windows-vulkan`
for **x64**, installs the dependencies declared in `vcpkg.json`, builds
**Release**, and runs CTest. Omit `-Test` to just build, or use `-ConfigureOnly`
to install dependencies and generate the solution. The first run downloads
and compiles the dependencies, including FFmpeg, and takes longer. If using a
standalone vcpkg installation, set `$env:VCPKG_ROOT` to its directory first.
The execution policy option applies only to this PowerShell process.

SDL2 is needed for audio (the Windows client uses its own Win32 window and
Vulkan surface). The build uses Lua, SQLite, zlib, libcurl, FFmpeg, basisu,
meshoptimizer, MikkTSpace, zstd, glslang, SPIRV-Tools, SPIRV-Cross,
Vulkan-Headers, volk and Vulkan Memory Allocator from vcpkg; the client needs a
Vulkan 1.3 driver (`vulkan-1.dll` is loaded at run time);
the old x86 `Library/*.lib` files are not used. Generated files and dependency installations stay under `build/`.
Required dependency DLLs are copied beside the executables by vcpkg.

Run each executable from its asset directory, in separate terminals:

```powershell
cd bin/Server
./PristonServer.exe
```

```powershell
cd bin/Client
./PristonClient.exe
```

For manual CMake usage, use a CMake version supporting your Visual Studio
generator, set `VCPKG_ROOT`, then run:

```powershell
cmake --preset windows-vulkan
cmake --build --preset windows-vulkan --parallel 8
ctest --test-dir build/windows-vulkan -C Release --output-on-failure
```

The preset uses `Visual Studio 18 2026`; for VS 2022 add `-G "Visual Studio 17 2022"`. Multi-configuration Visual Studio
builds select Release through `--config Release` (already set in the build
preset), rather than `CMAKE_BUILD_TYPE` alone.

Build output, runtime assets/databases and the local
`OriginalSource`, `TestEngine` and abandoned port trees are intentionally not
versioned.

Architecture notes live under [`docs/`](docs/). Much of the detailed engine
and gameplay reference was generated from the pristine Win32 source; verify
its historical status against the current files before using line numbers or
migration claims.
