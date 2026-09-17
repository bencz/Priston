# D4: application composition, source map and obsolete SDK removal

Branch `modernization/stage-d4-app-render-flow` starts at main `6f71ff5`, the
approved/pushed D3 merge. The user checked the shadows and reported them correct.
D4 is a separate increment for gameplay approval before its merge.

## Delivered

- Replaced recursive C++ source discovery for the game executables with
  `cmake/GameSources.cmake`. Both roles compile the same established inventory,
  with their existing definitions, voice option and database/platform additions.
- Replaced smLib3d discovery with `cmake/MeshSources.cmake`. Existing target
  ownership is preserved; moving a file no longer adds/removes it implicitly.
  Embedded shader discovery remains in its existing build generator.
- Extracted world composition, HUD and pacing from `src/Winmain.cpp`; moved the
  remaining application implementation into `src/app/WinMain.cpp`.
- Added the [current code map](code-map.md), [full source index](source-index.md),
  [machine-readable inventory](source-map.json) and [pipeline map](render-pipeline.md).
  Historical architecture documents now point to these active paths.
- Removed the entire bundled `Dependency/` DX8 SDK, explicitly authorized by
  the user. The current CMake compile/link paths did not reference it.

## Extraction boundary

| Original symbols / block | Destination | Ownership and constraints |
| --- | --- | --- |
| smPlayD3D (354 lines) | `src/app/WorldPresentation.cpp` | Application composition; borrows player, field, camera, lighting and renderer state |
| RestoreInterfaceTexture, VirtualDrawGameState, DrawGameState (784 lines) | `src/presentation/ui/GameHud.cpp` | HUD/labels/retratos and existing Flip/quit handling; still compiled into both game executables |
| PacePresentation | `src/app/PresentationPacing.cpp` | Monotonic presentation deadline, once per application iteration; namespace Priston::App |
| Remaining definitions, bootstrap, WndProc, simulation and input | `src/app/WinMain.cpp` | Retains existing initialization and `_W_SERVER`/language branches |

`ApplicationFrameState.h` explicitly declares the application globals borrowed
across this boundary. Other shared globals remain declared by their existing
owning headers. No game-state copies, new per-frame allocations, workers or
class hierarchy were introduced. World composition stays in `app`, because it
still writes game state; putting it into a graphics-only library would hide that
dependency. Existing global entry symbols remain for this mechanical extraction.

The original file had 5103 lines; its application remainder is about 3960 lines.
The [move manifest](stage-d4-source-moves.json) records original line positions,
byte counts and SHA-256 for each extracted block against `6f71ff5`. The three
blocks remain byte-identical, including preprocessor branches and authored text.
Includes, declarations and namespace placement are explicit outside those blocks.
Simulation, pass order, alpha, shadow parameters and gameplay writes are unchanged.

This does not finish decomposing the message pump, camera, lifecycle or game
domains. Their next boundaries and large-file priorities are in the code map.

## Windows compilation findings

The new translation units expose their Windows API includes explicitly rather
than relying on transitive inclusion: Winsock, COM string types and ShellExecute.
The SDK mouse header uses its lowercase spelling on Windows/MinGW; POSIX retains
the current compatibility header spelling.

The check also exposed an unused `_WSABUF`/WSABUF typedef in `smPacket.h` that
conflicted with winsock2.h. Repository search found no consumers of that typedef;
it was removed in a separate commit. It was not embedded in any packet or record.
The application now uses GWLP_WNDPROC with SetWindowLongPtr. The POSIX window
adapter defines that index as -4 and retains its existing GWL alias. No packet,
file layout or window-procedure pointer width changed.

These are compiler/platform corrections, not a switch of graphics or network
API implementations. Removing the old SDK does not claim that the graphics
state/surface adapter is already gone. The pipeline map identifies remaining
producers that must migrate to typed commands before those interfaces can be
deleted. New application modules are named by domain, not as new Legacy modules.

## Validation

- Before extraction, all 393 compile-database entries and their flags were
  identical after replacing source GLOBs with explicit lists.
- After extraction, both game targets replace only Winmain with the four listed
  translation units; every other target's source membership remains identical.
- Linux Release client/server rebuild without `Dependency/`; 42/42 tests pass.
- 18/18 GPU tests pass on the NVIDIA GTX 1050 Ti with the existing shader code.
- MinGW x64 syntax checks cover the four application/HUD units with Windows
  D3D11 definitions for both client and `_W_SERVER` roles. A native Windows
  linked build/runtime check is still required for platform acceptance.
- Inventory tests cover target membership, comments, local include candidates,
  explicit CMake source references and shader/header classification.

No FPS gain is attributed to this reorganization. Gameplay validation should
cover opening/login, normal HUD, F9, labels/retratos, full-map zoom, daytime
shadows, exit/disconnect and server startup. No fullscreen client was launched
and no sub-agents were used.

## Next implementation boundary

Use the mapped producer -> snapshot -> replay flow to measure and consolidate
duplicated world/shadow capture, then migrate a bounded set of UI/effect producers
away from the DX7/8 state/surface facade. Keep refactoring, measured optimization
and API replacement in separate commits. The renderer cannot reorder producers
that still mutate game state or collapse distinct after-image poses by pointer.
