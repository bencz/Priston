# Priston Tale

This repository contains the original Priston Tale client/server gameplay code
being ported to a portable 64-bit build. The current Linux build produces a
playable OpenGL client and a dedicated server while preserving the original
`_W_SERVER` conditionals. Both roles retain shared implementation files;
physical organization follows domains, without separate client/server trees.

The current port provides:

- Linux SDL window/input integration and an OpenGL 3.3 renderer;
- the original client opening, login, character selection and world flow;
- the original dedicated server loop and gameplay handlers;
- normalized account storage with SQLite for local development or PostgreSQL;
- explicit conversion of 32-bit character records and both known `.INX`
  layouts on a 64-bit runtime;
- runtime-selected scalar/SIMD engine paths;
- Windows OpenGL or D3D11 build configuration.

The client and server are functional enough for local integration testing, but
visual parity and 64-bit conversion are still in progress. Known work includes
NPC/HUD rendering, startup responsiveness, remaining legacy file layouts and a
packet-by-packet network protocol migration.

## Code navigation

Start with the [current code map](docs/architecture/code-map.md), the
[render pipeline](docs/architecture/render-pipeline.md) and
[modernization progress](docs/architecture/modernization-progress.md).
The game and mesh C++ targets use explicit CMake source lists. The obsolete
`runmap3d.sln`, `.vcproj`, `.vcxproj` and `.filters` projects were removed; use
`CMakeLists.txt` and the presets below for both platforms. The bundled DX8 SDK (`Dependency/`)
was removed and is not required; migration of remaining graphics-adapter calls
is tracked separately.

## Linux build

Dependencies include CMake 3.21+, a C++17 compiler, SDL2, OpenGL, SQLite,
OpenSSL, libcurl, Lua, zlib and FFmpeg development packages.

```sh
cmake --preset linux-opengl
cmake --build --preset linux-opengl
```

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

Select `server-postgresql`, `windows-opengl` or `windows-d3d11` for the other
configured backends. Build output, runtime assets/databases and the local
`OriginalSource`, `TestEngine` and abandoned port trees are intentionally not
versioned.

Architecture notes live under [`docs/`](docs/). Much of the detailed engine
and gameplay reference was generated from the pristine Win32 source; verify
its historical status against the current files before using line numbers or
migration claims.
