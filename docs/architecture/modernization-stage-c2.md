# C2: resources owned by shadow submissions

Branch: `modernization/stage-c2-frame-ownership`, based on approved C1 `e3f26f6`.
This increment removes the existing shadow queue's dependency on mutable
game/cache objects. It does not yet queue the world color pass or change its
ordering relative to the shadow update.

## Runtime contract

`ShadowFrameResources`, in `render/scene`, captures draw ranges, material flags,
alpha texture selection and animated UV offsets at submission time. Captured
batch metadata contains no legacy material pointer. The existing flat palette
arena still copies each actor pose and the submission copies its world anchor
and alpha reference. Replay reads indices into this frame storage instead of
raw stage/actor resource pointers.

OpenGL and D3D11 mesh snapshots share a reference-counted GPU buffer generation.
An update of a pinned dynamic/deformed mesh allocates a new generation and uploads
the supplied CPU data; it neither modifies the captured buffers nor reads them
back from the GPU. Unpinned updates retain the existing reuse path. Static
skinned geometry has an equivalent lifetime lease. Texture cache entries use
RAII ownership and a handle lookup so a queued texture survives owner eviction
or cache clearing until replay releases its final lease.

The frame pool reuses its containers and vector capacities. It releases GPU
leases after replay, before starting another frame, on the existing early-abort
path and before backend shutdown. Capture, update, replay and release remain on
the render thread with a live graphics context. This is not a multithreaded
resource API. GPU object deletion after submission relies on the backend's
normal lifetime handling; no blocking GPU wait was introduced.

Material resolution now happens once per submission instead of again for each
shadow cascade. This is an operation-count change, not a measured FPS gain.
Copies of metadata, reference counting and extra generations when one live mesh
is updated repeatedly while pinned have costs that need workload measurements.
The texture cache's `ResidentBytes()` still counts cache entries, excluding
evicted entries temporarily retained by a frame; it is not total device memory.

## Boundaries

World rendering, shadow updates, post composition, UI and Present keep their
current order. World rendering still samples the previously completed shadow
maps. GLSL/HLSL, cascade distances, bias, filtering, animation calculations and
gameplay are unchanged. No simulation, networking, disk/wire format or
client/server conditional compilation changes belong to this increment.

Capturing color-pass constants, lights, bone lighting and compatibility barriers
is still required before moving shadow updates ahead of world replay. This
increment should receive gameplay validation before that next step.

## Validation

- Release Linux client/server build passes.
- 22/22 CTest tests pass using offscreen software Mesa.
- Four hidden graphics fixtures pass on the NVIDIA GTX 1050 Ti: pipeline smoke,
  frame-resource snapshots, dynamic-mesh mutation and skinned geometry lifetime.
- The software-Mesa pipeline smoke RGBA is byte-identical to C1, SHA-256
  `daff42a236c650ab4e7d7ee4f0a2b16aa689fbcf210b2b494089b4ac139c2b76`.
- The frame-resource fixture renders and reads shadow depth after destroying its
  source material/texture and releasing the cache/resource owner. Pool clearing
  releases the final GPU leases, and a later capture reuses slot zero.
- Dynamic mesh tests cover shrink with retained capacity, deformation and
  topology uploads while pinned, unchanged captured vertex bytes and buffer
  reuse after releasing snapshots. CPU tests cover animated alpha/UV state and
  destruction of the legacy source objects.
- MinGW x64 syntax checks pass for the changed shared scene/pass units and
  D3D11 mesh, actor, texture-cache and stage renderer units. Windows execution and
  HLSL runtime validation remain outstanding.

These small fixtures do not establish full-scene visual parity, MSAA 8x quality
or 144 FPS at the required actor count. No fullscreen client was launched.
Local logs: `/tmp/priston-stage-c2-build.log`,
`/tmp/priston-stage-c2-tests.log`, `/tmp/priston-stage-c2-mingw.log`, and
`/tmp/priston-stage-c2-nvidia-tests.log`.

## Follow-up: reported stationary solar shadows

Gameplay feedback reported stationary shadows on buildings, trees and actors.
The new `solar-shadow-replay` fixture uses `ModernRenderSystem`, submits an
unchanged caster over three frames, and exercises the game's null-frame marker
before EndFrame. Equal sun directions yield identical depth maps; reversing the
sun direction changes the captured depth. It also checks all three cascades were
updated and casters were drawn. This passes on software Mesa and the GTX 1050 Ti.
It does not reproduce the reported gameplay issue or establish its cause.

The active solar resolver uses the shared server/gameplay schedule: dawn at
04:00, solar noon at 12:00 and sunset at 23:00. Its afternoon arc is longer than
its morning arc; it does not clamp at a separate 20:00 sunset. Color, direction
and shadow eligibility use one synchronized minute sample. See
[environment lighting](../engine/lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting)
for the current timing, sky periods and authored-light transition contracts.

For a real-game reproduction, run from `bin/Client`:

```sh
PRISTON_SHADOW_TRACE=1 ./PristonClient > /tmp/priston-shadow-trace.log 2>&1
```

Every five seconds the opt-in trace records game minutes, solar direction and
enablement, then the replay frame, direction, cascade/draw counts, casters and
the first cascade matrix's maximum change since the previous log. No file
configuration, game-time authority or presentation rules are changed. The
existing window settings apply; this command does not request fullscreen.

Subsequent gameplay testing confirmed that both environment and player shadows
follow the sun. The solar replay fixture now also exercises an actual skinned
actor through UpdateActorResources/DrawMesh, holding its pose fixed while changing
the sun direction. Both stage and actor cases pass offscreen on software Mesa.
No visual behavior change was needed for this report.

Separate audit finding for a later correction: `smCHAR::DrawShadow` initializes
its local `angle` only in the projected-shadow branch, then uses it for deferred
hand patterns outside that branch. Directional-shadow mode skips that
initialization. This predates C2 and affects deferred equipment/effects rather
than the body shadow. The subsequent [C3 increment](modernization-stage-c3.md)
initializes this rotation before the conditional.
