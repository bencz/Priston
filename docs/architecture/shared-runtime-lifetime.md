# Shared runtime ownership

Windows uses native Win32 windows with D3D11 or OpenGL; Linux uses the SDL window
host and OpenGL. Both platforms use SDL audio and FFmpeg decoding. SDL audio does not
require an SDL window or an OpenGL context.

FFmpeg decodes video to CPU pixels. `CParkPlayer` owns a CPU `UiImage` and submits
it through `RenderDevice::DrawImage`; it does not obtain a backbuffer-like image.
RenderDevice selects the renderer. Gameplay and media code must use these interfaces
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
| Windows OpenGL backend | SDL foreign-window wrapper, GL context and video lease when the host supplies a bare HWND | Borrowed Win32 window destruction |

The Windows OpenGL backend wraps, but never owns, a host HWND. It acquires the
existing SdlSubsystemLease for video, requests a core 3.3 context, 24-bit depth,
8-bit stencil, double buffering and a single-sample pixel format (the SDL-created
window on other platforms makes the same request). Scene MSAA belongs to the
filter's offscreen framebuffer, which applies the `MSAA` presentation limit, so
the window's fixed WGL pixel format never constrains it. The window's actual
sample count is still queried and reported. The foreign-window hint is restored
after use.
The original Win32 window procedure is restored immediately after wrapping:
the host retains input and resize dispatch. SDL's foreign borderless-window
procedure must not intercept `WM_NCCALCSIZE` (its windowed bounds start empty).
The backend uses host-provided viewport dimensions and SDL's native drawable
query; it does not depend on SDL window-event size tracking for a borrowed HWND.
Shutdown deletes backend GL objects, then its context and SDL wrapper, then
releases its video reference; the native HWND remains alive. SDL hosts/tests
may lend their existing SDL window/current context instead. Those borrowed
objects are not destroyed. Initialization failures release acquired resources.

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
