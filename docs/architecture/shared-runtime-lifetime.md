# Shared runtime ownership

Windows uses native Win32 windows; Linux uses the SDL window host
(`PristonSdlHost`, `SDL_WINDOW_VULKAN` windows without a GL context). Both
render with Vulkan. Both platforms use SDL audio and FFmpeg decoding. SDL audio
does not require an SDL window.

FFmpeg decodes video to CPU pixels. `CParkPlayer` owns a CPU `UiImage` and submits
it through `RenderDevice::DrawImage`; it does not obtain a backbuffer-like image.
Gameplay and media code must use these interfaces rather than own Vulkan
objects.

## Resource lifetime

Each consumer owns its handles and provides repeatable shutdown. Services must
outlive the resources that depend on them; cross-file global destructor order
must not determine application shutdown.

| Owner | Resources | Release before |
| --- | --- | --- |
| `CParkPlayer` | FFmpeg worker/contexts, SDL audio device, video surface | SDL audio and renderer teardown |
| `AudioMixer` | SDL callback device and decoded sounds | Its SDL audio reference |
| Effects, sky and pet managers | Patterns and material references | Texture registry and renderer teardown |
| `RenderDevice` / `RenderSystem` | Captured draws, textures and backend objects | Vulkan device destruction |
| Vulkan device (`VulkanCore` `Device`) | Instance, window surface, device, VMA allocator, swap chain, frames in flight and retired resources | Destruction of the borrowed native window |
| Portable window host | SDL windows and host subsystems | Final `SDL_Quit()` |

The Vulkan device borrows, but never owns, the native window: the host's HWND
on Windows (`vkCreateWin32SurfaceKHR`) or the SDL host's `SDL_WINDOW_VULKAN`
window elsewhere (`SDL_Vulkan_GetInstanceExtensions` and
`SDL_Vulkan_CreateSurface`, so SDL video must stay initialized while the
surface exists). The host retains input and resize dispatch; the backend uses
host-provided dimensions and the surface's current extent. Scene MSAA belongs
to the filter's offscreen scene, which applies the `MSAA` presentation limit;
the swap chain is single-sample. `Device::Shutdown` waits for the GPU, runs
the retire queue, then destroys the device, the surface and the instance; the
native window remains alive and is destroyed by its host afterwards.
Initialization failures release acquired resources.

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
