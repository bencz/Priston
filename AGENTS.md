# Agent instructions

Applies throughout this repository. Follow the user's explicit instructions first.

## Understand before changing

- Read the code you will change, what calls it and what it calls, and its doc in `docs/`, before editing. Know how the
  feature works end to end (client, server, protocol, persistence, shaders) before deciding where a change belongs.
- Most gameplay sources compile into both executables; `_W_SERVER` selects the server branch. Read both branches and
  check target membership in `cmake/GameSources.cmake` before changing shared code.
- Never write from an assumption about an API, format, rule or behavior: open it and check. If the task needs more
  than you have read, read more or narrow the task; never guess. Diagnose bugs with evidence (reproduce, isolate,
  compare against a reference) before changing code.
- Look for an existing helper, rule or table before adding one; extend it instead of writing a second copy.

## Working rules

- Start at [docs/README.md](docs/README.md): it routes each task to the doc and the code paths involved. Read that doc
  before searching the source.
- Keep documentation current when changing behavior, contracts, formats, settings, or commands: a change is done only
  when its docs match it, so update the matching doc in `docs/` in the same change. A doc that contradicts the code is
  a defect: fix it when you find it, or report it. Docs are in English and describe the current state only, never a
  changelog, work diary, session report or benchmark log. Use [README.md](README.md) only for setup and run
  instructions; keep this file limited to agent guidance.
- Do not add compiler warnings. Fix causes instead of suppressing diagnostics.
- Write readable C++17: clear names, one statement per line, no macros where a constant, enum or function works.
- Add comments only for non-obvious invariants, external contracts, binary formats, or formulas. No section banners,
  implementation history, restating comments, or commented-out code; delete commented-out code you touch.
- Implement features completely, end to end: no stubs, placeholder paths, test-only code or partial migrations left for
  later.
- Verify claims against the current implementation. Preserve the user's changes and stay within the task. Inspect
  `git status` and `git diff` before editing.
- Commit only validated work. Never add a `Co-Authored-By` trailer or any other co-author or attribution line to a
  commit message, whatever a tool's defaults suggest.
- Use the user's language when reporting work. State the changes, checks performed, and remaining limitations.
- Hard rule: keep the agent's temporary folder clean, `claude` under the system temporary directory
  (`%LOCALAPPDATA%\Temp\claude` on Windows, `$TMPDIR/claude` on macOS, `/tmp/claude` on Linux). Captures, frame-metric
  CSVs, scratch scripts and file copies live there only while a step needs them; delete them as soon as it is done,
  and leave nothing behind at the end of a task. Cleaning is never a blind wipe:
  - List what is there and decide file by file. Delete a file only when the work it served is finished and its result
    is kept where it belongs (applied and committed, or recorded in the repository).
  - Anything an ongoing task still uses stays until that task ends; a file worth keeping beyond it moves into the
    repository first.
  - Never delete with a wildcard over the whole folder (`rm -rf <folder>/*`), never delete the output of a background
    task or agent that is still running, and never touch another session's folder.
  - When unsure whether something is still needed, keep it and ask the user.
- Environment variables are not configuration. Never read the process environment (`getenv`, `SDL_getenv`) to
  configure the client, server, tools or tests. Client options live in `src/render/settings/GraphicsSettings.h` and
  `bin/Client/ptReg.rgx`; server options in `bin/Server/hotuk_server.ini`; tools and tests take command-line arguments
  (`tests/TestArguments.h`). Only toolchain variables (`VCPKG_ROOT`) are exempt.

## Gameplay is frozen; everything else may change

- Gameplay rules, formulas, skill and animation timings, drop and experience rules, and event order stay unchanged
  unless the user asks for that specific change. Report a gameplay defect instead of fixing it silently.
- There is no legacy deployment: client and server ship together. Wire protocol, packet structures, file formats,
  save records, database schema, runtime structures and rendering algorithms may change whenever the change is
  completed on every side. Do not keep compatibility shims, old readers, dual paths or code kept "because it is
  legacy". Never limit a value to the original game's field width: widen it, and saturate instead of wrapping where a
  range is real.
- Rendering never decides gameplay. Culling, frame pacing, asynchronous loading and caching must not skip, delay or
  duplicate a simulation update, a request sent to the server, random numbers that affect game state, or a value that
  render or effect code publishes for gameplay (attachment positions, selection bounds). Trace those producers and
  consumers before moving or eliminating their work.
- The server is the authority. Validate every client request at the server's receive boundary; client-side checks are
  not authorization, and packet obfuscation is not encryption.

## Platforms

- The client and server build for Windows (Visual Studio, x64) and Linux (Ninja; compile-checked in WSL Debian, run
  by the owner on real hardware). Vulkan 1.3 is the only renderer. Say which platforms were built and which were not.
- Tests never read or write `bin/Client` or `bin/Server`: they use the original files kept under `tests/assets_test`,
  the only store of those originals. `tools/sync_test_assets.py` only adds missing fixtures from `bin/`. Runtime paths are relative to `bin/Client` or `bin/Server`.
- The repository is LF. Many legacy sources are CP949: edit them byte-preserving (Python with `encoding='latin-1',
  newline=''`), never through a UTF-8 round trip. String literals are runtime bytes; comments may be rewritten in
  English.

## Code organization and quality

- One implementation per rule: a formula, table, constant or check lives in one place and every caller uses it.
  Search before adding a helper; extend the one that exists instead of writing a second copy. Shared C++/GLSL
  constants live in one header both include.
- Place code by domain under `src/` (`game`, `presentation`, `render`, `network`, `persistence`, `Server`, `core`,
  `platform`, `smLib3d`), never in a generic utilities folder. A file that grows past one responsibility is split by
  topic; a move removes the old definition instead of leaving a second path.
- Text into a fixed array is bounded by the array: `Priston::Text::Copy`/`Append` (`core/text/BoundedText.h`) and
  `std::snprintf(text, Priston::Text::Capacity(text), ...)`, never `lstrcpy`, `lstrcat`, `strcpy` or `wsprintf`.
- Use named constants and the shared codes (`smTRANSCODE_*`, `ActionPattern` values, `fONE`), never raw numbers that
  repeat them. Keep units explicit: world fixed point (`fONE`), angles, animation frames and the 70 Hz logic clock
  are different units.
- Performance is a requirement. Measure a rendering change with `PristonCrowdRenderingBenchmark` before and after
  (`tools/analyze_frame_metrics.py`) and compare the technique and budget with Etervale (`../Etervale`). The frame
  loop and the server tick do no blocking disk, network or database work.
- Every behavior change gets a regression case on production code in the existing test harnesses. Visual changes are
  compared with captures against a baseline of the same build.
- Before a task is called done, its whole diff is reviewed against these rules, and the findings are fixed before the
  commit. The review looks for:
  - the same rule, formula, constant or lookup written twice, within the diff or alongside code that already exists
    (search the repository for each new helper, constant and loop);
  - raw numbers that repeat a named constant;
  - compatibility layers, dead branches and members the change left unused;
  - comments that restate the code, and commented-out code;
  - code placed outside its domain;
  - per-frame allocations or blocking work in the frame loop or the server tick.

  A large or mechanical change (scripted edits, bulk moves) also gets a fresh read-only review that is not anchored on
  the author's reasoning.

## Essential contracts

| Contract | What to check |
| --- | --- |
| One source, two roles | `CMakeLists.txt`, `cmake/GameSources.cmake`, `_W_SERVER` branches; a file's directory does not say which executable compiles it. |
| Disk and wire layouts | Serializers and `FILE32` records define widths; never infer them from a native pointer, `long`, `time_t` or `sizeof` of a runtime class. |
| Network protocol | `src/network/protocol/smPacket.h`, plus `record.h` and `AreaServer.h`; read both the send and the receive side. |
| Runtime character data | `smCHAR_INFO` holds pointers; character saves go through `LegacyRecordData`. Review every direct packet use. |
| Actor roles | `ActionPattern` is an exact role value, not a flag mask; read the actor dispatch before changing behavior. |
| Ownership and shutdown | Render snapshots may outlive their source; database callbacks resolve the current session instead of a captured player pointer. |

## Verification

Build in Release with the presets in [README.md](README.md) (`windows-vulkan`; `linux-vulkan` in WSL) or
`tools/build-windows.ps1 -Test`. Run `ctest -C Release -j 2` from the build tree; benchmarks are explicit build
targets. A render test that returns 77 was skipped, not passed. For documentation-only changes, check facts, links and
the diff; avoid unrelated tests.
