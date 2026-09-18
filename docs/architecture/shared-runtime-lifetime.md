# Shared runtime ownership

Windows uses native Win32 windows and DX11; Linux uses the SDL window host and
OpenGL. Both platforms use SDL audio and FFmpeg decoding. SDL audio does not
require an SDL window or an OpenGL context.

FFmpeg decodes video to CPU pixels. `CParkPlayer` uploads through `GameSurface`,
which selects the renderer. Gameplay and media code must use these interfaces
rather than own backend-specific OpenGL objects or DX11 interfaces.

## Resource lifetime

Each consumer owns its handles and provides repeatable shutdown. Services must
outlive the resources that depend on them; cross-file global destructor order
must not determine application shutdown.

| Owner | Resources | Release before |
| --- | --- | --- |
| `CParkPlayer` | FFmpeg worker/contexts, SDL audio device, video surface | SDL audio and renderer teardown |
| `AudioMixer` | SDL callback device and decoded sounds | Its SDL audio reference |
| Effects, sky and pet managers | Patterns and material references | Texture registry and renderer teardown |
| `RenderDevice` / `RenderSystem` | Captured draws, textures and backend objects | Native window/GL context destruction |
| Portable window host | SDL windows, GL context and host subsystems | Final `SDL_Quit()` |

`CloseD3d()` stops the player, removes its overlay callback, and releases effects,
pets and sky before audio, textures and the rendering device. The normal game-save
acknowledgement precedes this cleanup.

## SDL subsystem references

`SdlSubsystemLease` pairs each successful `SDL_InitSubSystem()` acquisition with
one `SDL_QuitSubSystem()` release. Repeated acquire/reset on the same lease is
safe. A consumer must stop workers and close devices before releasing its lease.
`SDL_WasInit()` only reports state; it does not acquire a reference for a consumer.
SDL owns the reference count. Only final application teardown may call
`SDL_Quit()`, which overrides subsystem references.

The `PristonSdlRuntime` CMake target supplies the SDL dependency on both platforms.
