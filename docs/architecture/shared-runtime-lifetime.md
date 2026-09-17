# Shared runtime ownership

The Windows client uses native Win32 windows and DX11. The Linux client uses
the SDL window host and OpenGL. Both use SDL audio and FFmpeg decoding.
Sharing SDL audio does not require an SDL window or an OpenGL context on Windows.

The renderer already isolates backend resources behind `RenderSystem` and
`GameSurface`. FFmpeg decodes to CPU pixels; `ParkDXPlayer` uploads through
`GameSurface`, which selects the existing renderer. Keep these boundaries:
gameplay and media should not own raw OpenGL objects or DX11 interfaces.

## Lifetime contract

Each consumer owns its handles, releases them explicitly, and can safely repeat
its shutdown. Services must outlive the resources that depend on them. Global
C++ destruction order across source files is not an application shutdown plan.

| Owner | Resources | Must release before |
| --- | --- | --- |
| `CParkPlayer` | FFmpeg decoder worker/contexts, SDL audio device, video surface | SDL audio and renderer teardown |
| `AudioMixer` | SDL callback device and decoded sounds | Its SDL audio reference |
| Effects, sky, pet managers | Patterns and material references | Texture registry and renderer teardown |
| `RenderDevice` / `RenderSystem` | Captured draws, textures, backend objects | Native window/GL context destruction |
| Portable window host | SDL windows, GL context and host subsystems | Final `SDL_Quit()` |

`CloseD3d()` now stops the player, removes its overlay callback, and releases
effects, pets and sky before audio, textures and the rendering device.
The normal game-save acknowledgement still precedes this cleanup.

## SDL references per consumer

The old mixer initialized audio only if `SDL_WasInit()` reported it absent.
The movie player used the same check without holding a matching reference.
Consequently, stopping whichever component first initialized SDL could close
the other component's device, and movie-first startup could leave audio active.

`SdlSubsystemLease` now pairs one successful `SDL_InitSubSystem()` with one
`SDL_QuitSubSystem()` for each consumer. Repeated acquire/reset on the same
lease is safe. Devices must close and workers must stop before releasing the
lease. SDL supplies the reference count; no second global counter is needed.
This follows the documented [SDL2 initialization contract](https://wiki.libsdl.org/SDL2/SDL_Init).
Only final application teardown may call `SDL_Quit()`, which overrides those
references.

The `PristonSdlRuntime` CMake target carries the SDL dependency for consumers
on both platforms. The lifetime test uses SDL's dummy audio driver and keeps
a real audio device open while the other consumer releases its reference,
in both shutdown orders. It also checks repeated cleanup, reinitialization,
scope cleanup, and preservation of an unrelated timer subsystem.

## Remaining work to measure separately

- NPC HTTP audio uses a different worker from the FFmpeg player. Its blocking
  curl transfer/retry path needs a cancellation regression before changing it.
  It was not the cause of the reproduced global-destructor crashes.
- FFmpeg's network initialization currently uses `call_once`; decoder and
  audio lifetimes are explicit, but that process-wide initialization should be
  revisited if multiple independently managed network-media consumers appear.
- Modern effect-resource singletons and other legacy resource caches should
  eventually move under an application-owned resource aggregate. Introducing
  that aggregate requires mapping borrowed references first.
- Test actual device loss, resolution changes and video playback during exit
  on native Windows/DX11 and Linux/OpenGL. Passing offscreen tests does not
  establish compatibility with every GPU or driver.
