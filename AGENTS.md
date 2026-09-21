# Project instructions

## Documentation — mandatory rule

**`docs` is project documentation, not a work diary.** This rule applies to all
agents and all work in this repository.

- Document the project's architecture, current behavior, APIs, file formats,
  dependencies, build/setup procedures and operating contracts.
- Do not create or update documentation merely because a commit was made or a
  task was completed.
- Do not put conversation summaries, user feedback, session chronology,
  before/after implementation reports, commit summaries, test-run reports or
  ad hoc profiling logs in `docs`.
- Explain changes and validation in commit messages or PR descriptions. Keep
  temporary investigation artifacts in ignored workspace directories.
- Update documentation only when project knowledge needs to be added or
  corrected. Prefer the existing document for the relevant subsystem; describe
  the resulting system directly, without narrating the work that produced it.
- Do not replace removed work diaries with new reports about the cleanup.

## Documentation maintenance — hard rule

This is a mandatory completion condition for every agent and every code change.

- Read the relevant existing documentation before editing a subsystem.
- In the **same change**, update documentation whenever behavior, architecture,
  APIs, ownership, threading, configuration, dependencies, build/setup, file
  formats, database schemas, protocol fields or operating contracts change.
  Do not defer required updates to an unspecified future task.
- Documentation prose must be **English** and written as a detailed technical
  reference usable by LLM agents. Preserve literal identifiers, byte encodings
  and data tokens when translation would change their meaning.
- **Preserve technical depth. Do not replace detailed documentation with
  summaries.** Keep and verify field tables, byte offsets, sizes, signedness,
  units, formulas, algorithms, state transitions, examples, edge cases and
  failure behavior. Correct obsolete details in place and deepen missing areas.
- A shorter replacement, source-code dump, generated inventory or link to an
  implementation is not a substitute for an existing technical explanation.
  Navigation summaries may supplement, never replace, subsystem references.
- Remove a technical statement only when source evidence establishes it is
  wrong, obsolete or genuinely duplicated with equivalent detail retained at
  a clearly linked canonical location. Do not delete entire sections merely
  because some statements in them need correction.
- For binary formats and protocols, document reader and writer independently:
  field order/width/offset, byte order, packing, version/signature, length/count
  bounds, encoding, units, optional fields, compatibility, validation, failure
  effects and ownership. Separate native memory layout from serialized layout.
- For APIs and subsystems, document entry points, callers, inputs/outputs,
  invariants, lifecycle, concurrency, dependencies and failure semantics.
- Confirm claims in the current implementation and active build configuration.
  Distinguish compiled, invoked, optional, disabled and retained legacy code.
  Mark uncertainty explicitly; do not turn assumptions into guarantees.
- Review the documentation diff for lost technical content as well as stale
  claims. Check referenced paths and links. Tests and generated checks support
  this review; they do not replace it or prove complete semantic coverage.
- Preserve unrelated user changes. Do not perform a broad documentation cleanup,
  relocation or deletion as a side effect of updating a subsystem.
- Do not claim the review is complete while required subsystems or contradictory
  documentation remain unreviewed.

## Renderer implementation boundary

- The server is authoritative for world time. Sky selection, environmental
  colors, solar direction, lamp fades and shadow eligibility must consume the
  synchronized game clock and the shared schedule in `game/world/GameTime.h`.
  Never add a renderer-owned day/night clock, change the server's day length,
  or invent different sunrise/sunset hours for a presentation effect. Local
  elapsed time may smooth weather or interpolate within the current synchronized
  minute; it must not advance the world schedule independently.

- Keep graphics-backend selection in `src/render/backends/BackendTypes.h` and
  CMake source selection. Do not add `PRISTON_RENDER_OPENGL`,
  `PRISTON_RENDER_D3D11` or equivalent backend branches inside shared execution
  paths, scene passes, profiling or gameplay callers.
- Implement native graphics operations in their respective `backends/opengl`
  and `backends/d3d11` areas behind matching typed contracts. Put reusable
  API-independent algorithms in `src/render/shared`; do not copy policy or
  traversal logic between backends. Preserve draw order and resource lifetime.
- Verify both compiled backends when changing shared rendering contracts and
  keep `render-api-boundary` and shared/GPU regression checks applicable.
  Consult [render pipeline](docs/architecture/render-pipeline.md) and
  [lighting and shadows](docs/engine/lighting-and-shadows.md) for exact contracts.

## Project orientation and navigation

## What this project is

Priston Tale Classic is a C++17 client/server MMORPG codebase. The current CMake
build requires a **64-bit toolchain** and produces PristonClient and PristonServer,
with runtime output under bin/Client and bin/Server. Gameplay source membership
is shared; _W_SERVER selects server branches. Domain directory names do not
determine which executable compiles a file.

The renderer is selected at configure time: OpenGL or Windows-only D3D11.
The game rendering bridge uses native typed contracts, with no DX7/8/9 state,
FVF or DirectDraw surface emulation. Preserve frozen material codes only at the
asset decoding boundary; do not reintroduce obsolete graphics SDK interfaces.
Some gameplay function names still contain D3D but are backend independent.
Server persistence uses SQLite or PostgreSQL;
character save files remain a separate persistence boundary.

## Essential contracts before editing

| Contract | Required interpretation |
| --- | --- |
| 64-bit runtime, fixed legacy formats | Inspect explicit serializers and FILE32 layouts. Never infer disk/wire width from a native pointer, long, time_t, or sizeof of a runtime class. |
| One source, two roles | Inspect CMakeLists.txt, src/CMakeLists.txt, cmake/GameSources.cmake and preprocessor branches. _W_SERVER is a target definition. |
| Server authority | Validate client requests on the server. Existing checks are not proof that every path is secure or that every client field is recomputed. |
| Text encoding | Preserve existing source/data bytes and regional keyword aliases. Legacy files may use Korean multibyte encodings; do not transcode entire files incidentally. Not all data is text: SPC, SPP, INX and model files are binary. |
| Fixed-point units | fONE=256 and FLOATNS=8 describe world fixed-point units. Animation float positions, fixed matrices, angles and timestamps have distinct units. |
| Asset ABI | smFileFormat.h defines frozen disk structures. ModelIndex.cpp supports original and extended INX layouts. Native runtime structs are not interchangeable with these records. |
| Network protocol | smPacket.h is the main declaration source, not the only one. Inspect record.h, AreaServer.h and both send/receive implementations as needed. |
| ActionPattern | Exact integer role discriminator, not a flags bitmask. Inspect the relevant actor dispatch before changing behavior. |
| Working directory | Runtime paths are generally relative to bin/Client or bin/Server. Build output alone does not supply assets or configuration. |

---

## Where things live

| Subsystem | Key paths | Detailed doc |
|---|---|---|
| Build system | `CMakeLists.txt`, `CMakePresets.json`, `cmake/GameSources.cmake` | [docs/architecture/01-build-and-project-structure.md](docs/architecture/01-build-and-project-structure.md) |
| Client/server split | `src/app/config/NetType.h`, `src/Language/language.h`, `src/app/WinMain.cpp` | [docs/architecture/02-client-server-split.md](docs/architecture/02-client-server-split.md) |
| 3D engine | `src/smLib3d/` | [docs/engine/smlib3d-overview.md](docs/engine/smlib3d-overview.md) |
| Binary model format | `src/smLib3d/smFileFormat.h`, `docs/engine/smd-smb-format.md`, `docs/engine/render-device-and-states.md` | [docs/engine/smd-smb-format.md](docs/engine/smd-smb-format.md) |
| ASE↔SMD conversion | `src/smLib3d/smRead3d.cpp`, `src/smLib3d/smObj3d.cpp` | [docs/engine/ase-to-smd-conversion.md](docs/engine/ase-to-smd-conversion.md) |
| Asset decoding and obfuscation | `src/assets/textures/ImageDecode.cpp`, `src/smLib3d/smFileFormat.h` | [docs/engine/asset-encryption.md](docs/engine/asset-encryption.md) |
| `.inx` model index & char `.ini` | `src/smLib3d/smRead3d.cpp`, `src/app/config/fileread.cpp`, `bin/Client/char/**/*.ini` | [docs/data/inx-and-model-index-format.md](docs/data/inx-and-model-index-format.md) |
| Character model files | `bin/Client/char/`, `bin/Client/weapons/`, `src/game/actors/playmodel.h` | [docs/data/character-model-files.md](docs/data/character-model-files.md) |
| Effects (HoBaram) | `src/presentation/effects/` | [docs/engine/effects-hobaram.md](docs/engine/effects-hobaram.md) |
| Effects (SinBaRam) | `src/game/`, `src/presentation/` | [docs/engine/effects-sinbaram.md](docs/engine/effects-sinbaram.md) |
| Sound | `src/Sound/Dxwav.cpp`, `src/presentation/audio/effectsnd.cpp` | [docs/engine/sound-system.md](docs/engine/sound-system.md) |
| Fonts & text | `src/presentation/ui/text/FontImage.cpp`, `src/presentation/ui/sinInterFace.cpp` | [docs/engine/fonts-and-text.md](docs/engine/fonts-and-text.md) |
| UI, camera, forms | `src/app/WinMain.cpp`, `src/presentation/ui/login/HoOpening.cpp` | [docs/engine/ui-camera-forms.md](docs/engine/ui-camera-forms.md) |
| Render device & states | `src/render/bridge/GameRenderDevice.cpp` | [docs/engine/render-device-and-states.md](docs/engine/render-device-and-states.md) |
| Software render pipeline | `src/smLib3d/smRend3d.cpp` | [docs/engine/software-render-pipeline.md](docs/engine/software-render-pipeline.md) |
| Materials & blend modes | `src/smLib3d/smTexture.cpp`, `src/smLib3d/smFileFormat.h` | [docs/engine/materials-and-blend-modes.md](docs/engine/materials-and-blend-modes.md) |
| Vertex lighting & shadows | `src/smLib3d/smRend3d.cpp`, `src/presentation/effects/makeshadow.cpp` | [docs/engine/lighting-and-shadows.md](docs/engine/lighting-and-shadows.md) |
| Textures & image loading | `src/smLib3d/smTexture.cpp`, `src/smLib3d/smJpeg.cpp` | [docs/engine/textures-and-image-loading.md](docs/engine/textures-and-image-loading.md) |
| Geometry, models & skinning | `src/smLib3d/smObj3d.cpp`, `src/smLib3d/smRead3d.cpp` | [docs/engine/geometry-models-and-skinning.md](docs/engine/geometry-models-and-skinning.md) |
| Stage & map system | `src/smLib3d/smStage3d.cpp`, `src/smLib3d/smMap3d.cpp` | [docs/engine/stage-and-map-system.md](docs/engine/stage-and-map-system.md) |
| Engine math & fixed-point | `src/smLib3d/smmatrix.cpp`, `src/smLib3d/smType.h` | [docs/engine/math-matrix-fixedpoint.md](docs/engine/math-matrix-fixedpoint.md), [core-types](docs/engine/core-types-smtype.md) |
| Filter / full-screen FX | `src/compat/render/GameFilterEffect.cpp` | [docs/engine/filter-effects.md](docs/engine/filter-effects.md) |
| Frame render loop & draw order | `src/app/playmain.cpp`, `src/presentation/ui/drawing/Drawsub.cpp` | [docs/engine/frame-render-loop.md](docs/engine/frame-render-loop.md) |
| Character system | `src/game/actors/character.h`, `src/game/actors/character.cpp` | [docs/gameplay/character-system.md](docs/gameplay/character-system.md) |
| Player classes & stats | `src/game/items/sinInvenTory.cpp`, `src/game/world/playsub.cpp`, `src/persistence/characters/record.cpp` | [docs/gameplay/players-classes-stats.md](docs/gameplay/players-classes-stats.md) |
| Monsters & AI | `src/game/actors/character.cpp`, `src/Server/OnSever.cpp`, `bin/Server/GameServer/Monster/*.inf` | [docs/gameplay/monsters-ai.md](docs/gameplay/monsters-ai.md) |
| Skills | `src/game/skills/`, `src/game/skills/sinSkill_Info.h` | [docs/gameplay/skills.md](docs/gameplay/skills.md) |
| Combat & damage | `src/game/combat/Damage.cpp`, `src/Server/Svr_Damge.cpp` | [docs/gameplay/combat-damage.md](docs/gameplay/combat-damage.md) |
| Items & inventory | `src/game/items/sinItem.cpp`, `src/game/items/sinItem.h`, `bin/Server/GameServer/OpenItem/` | [docs/gameplay/items.md](docs/gameplay/items.md) |
| Quests & NPCs | `src/game/quests/sinQuest.cpp`, `src/game/quests/HaQuest.cpp`, `bin/Server/GameServer/NPC/` | [docs/gameplay/quests-and-npc.md](docs/gameplay/quests-and-npc.md) |
| Maps & spawning | `src/game/world/field.h`, `src/game/world/field.cpp`, `src/Server/OnSever.cpp`, `bin/Server/GameServer/Field/` | [docs/gameplay/maps-fields.md](docs/gameplay/maps-fields.md) |
| Animation & combat timing | `src/game/world/playsub.cpp`, `src/game/actors/playmodel.h`, `src/game/actors/character.cpp` | [docs/gameplay/animation-and-combat-timing.md](docs/gameplay/animation-and-combat-timing.md) |
| Movement & collision | `src/game/actors/character.cpp`, `src/game/world/field.cpp`, `src/smLib3d/smStage3d.cpp` | [docs/gameplay/movement-and-collision.md](docs/gameplay/movement-and-collision.md) |
| Status effects & buffs | `src/network/protocol/smPacket.h`, `src/game/skills/SkillSub.cpp`, `src/Server/Svr_Damge.cpp` | [docs/gameplay/status-effects-and-buffs.md](docs/gameplay/status-effects-and-buffs.md) |
| EXP & progression | `src/game/actors/progression/LevelTable.h`, `src/game/actors/character.cpp`, `src/Server/OnSever.cpp` | [docs/gameplay/experience-and-progression.md](docs/gameplay/experience-and-progression.md) |
| Inventory & equipment | `src/game/items/sinInvenTory.cpp`, `src/game/actors/character.cpp` (`SetItemToChar`) | [docs/gameplay/inventory-and-equipment.md](docs/gameplay/inventory-and-equipment.md) |
| Party & PvP | `src/Server/PartySever.cpp`, `src/Server/Svr_Damge.cpp` | [docs/gameplay/party-and-pvp.md](docs/gameplay/party-and-pvp.md) |
| Clan & castle siege | `src/Server/BlessCastle.h`, `src/Server/database/ServerPersistence.cpp` | [docs/gameplay/clan-and-siege.md](docs/gameplay/clan-and-siege.md) |
| Trade & warehouse | `src/Server/OnSever.cpp` (`rsTradeInvenItem`), `bin/Server/DataServer/warehouse/` | [docs/gameplay/trade-and-warehouse.md](docs/gameplay/trade-and-warehouse.md) |
| Drops & loot | `src/app/config/fileread.cpp` (`CreateDefItem`), `src/Server/OnSever.cpp` | [docs/gameplay/drops-and-loot.md](docs/gameplay/drops-and-loot.md) |
| Server game loop (70 fps) | `src/Server/OnSever.cpp`, `src/network/transport/AreaServer.cpp`, `src/Server/svrEventSpawn.cpp` | [docs/gameplay/server-game-loop.md](docs/gameplay/server-game-loop.md) |
| NPC system & dispatch | `src/Server/Svr_Damge.cpp` (`rsRecvAttackData_Old`), `src/app/playmain.cpp` (`wPlayClass`) | [docs/npc/npc-system-and-dispatch.md](docs/npc/npc-system-and-dispatch.md) |
| NPC services (shop/warehouse/teleport/skills) | `src/Server/OnSever.cpp`, `src/game/`, `src/presentation/` | [docs/npc/npc-services-shops-warehouse.md](docs/npc/npc-services-shops-warehouse.md) |
| NPC dialog, behavior & quests | `src/app/config/fileread.cpp` (`SetNPCMsg`), `src/game/quests/sinHaQuest.cpp`, `src/Server/svrHaQuest.h` | [docs/npc/npc-dialog-behavior-and-quests.md](docs/npc/npc-dialog-behavior-and-quests.md) |
| Network protocol | `src/network/protocol/smPacket.h`, `src/network/transport/smwsock.h`, `src/network/transport/smwsock.cpp` | [docs/networking/protocol-packets.md](docs/networking/protocol-packets.md) |
| Client networking | `src/network/dispatch/netplay.h`, `src/network/dispatch/netplay.cpp` | [docs/networking/client-netplay.md](docs/networking/client-netplay.md) |
| Server architecture | `src/Server/OnSever.cpp`, `src/Server/onserver.h` | [docs/networking/server-architecture.md](docs/networking/server-architecture.md) |
| Wire format & encryption | `src/network/transport/smwsock.cpp`, `src/network/protocol/smPacket.h`, `src/app/config/NetType.h` | [docs/networking/wire-format-and-encryption.md](docs/networking/wire-format-and-encryption.md) |
| Opcode master reference | `src/network/protocol/smPacket.h` | [docs/networking/opcode-reference.md](docs/networking/opcode-reference.md) |
| Packets: login/char-select | `src/Server/openlive.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-connection-login.md](docs/networking/packets-connection-login.md) |
| Packets: character data (DataServer) | `src/persistence/characters/record.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-character-data.md](docs/networking/packets-character-data.md) |
| Packets: world & movement | `src/network/dispatch/netplay.cpp`, `src/Server/OnSever.cpp` | [docs/networking/packets-world-movement.md](docs/networking/packets-world-movement.md) |
| Packets: combat & skills | `src/Server/Svr_Damge.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-combat-skills.md](docs/networking/packets-combat-skills.md) |
| Packets: items/trade/shops | `src/network/dispatch/netplay.cpp`, `src/Server/OnSever.cpp` | [docs/networking/packets-items-trade.md](docs/networking/packets-items-trade.md) |
| Packets: chat/party/clan/NPC | `src/Server/PartySever.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-social-chat-party-clan.md](docs/networking/packets-social-chat-party-clan.md) |
| Packets: anti-cheat/control/billing | `src/Server/database/ServerPersistence.cpp`, `src/network/dispatch/netplay.cpp` | [docs/networking/packets-anticheat-control.md](docs/networking/packets-anticheat-control.md) |
| Database / SQL | `src/Server/database/`, `src/persistence/characters/record.cpp` | [docs/server/database-and-sql.md](docs/server/database-and-sql.md) |
| Character persistence | `src/persistence/characters/record.h`, `src/persistence/characters/record.cpp`, `bin/Server/DataServer/userdata/` | [docs/systems/record-replay.md](docs/systems/record-replay.md) |
| Anti-cheat / security | `src/Server/ClientFuncPos.cpp`, `src/game/combat/Damage.cpp`, `src/network/dispatch/netplay.cpp` | [docs/systems/anticheat-and-security.md](docs/systems/anticheat-and-security.md) |
| Localization | `src/Language/language.h`, `src/presentation/ui/sinMsg.cpp`, `src/Language/jts.cpp` | [docs/systems/localization.md](docs/systems/localization.md) |
| Web / billing | `src/platform/common/Http.cpp`, `src/game/social/clan/services/isaocheck.cpp` | [docs/web/webserver-billing.md](docs/web/webserver-billing.md) |
| Tools & packaging | `tools/`, `CMakeLists.txt`, `vcpkg.json` | [docs/tools/tools-and-packaging.md](docs/tools/tools-and-packaging.md) |
| Data: monster .inf | `bin/Server/GameServer/Monster/*.inf` | [docs/data/monster-inf-format.md](docs/data/monster-inf-format.md) |
| Data: NPC .npc | `bin/Server/GameServer/NPC/*.npc` | [docs/data/npc-script-format.md](docs/data/npc-script-format.md) |
| Data: item .txt | `bin/Server/GameServer/OpenItem/*.txt` | [docs/data/openitem-format.md](docs/data/openitem-format.md) |
| Data: spawn files | `bin/Server/GameServer/Field/*.spm/.spp/.spc` | [docs/data/spawn-and-drop-formats.md](docs/data/spawn-and-drop-formats.md) |
| Data: config files | `bin/Client/hotuk.ini`, `bin/Server/hotuk_server.ini` | [docs/data/ini-and-config.md](docs/data/ini-and-config.md) |

---

## How to build

Use the root README and current CMake presets, not removed Visual Studio projects.

```sh
cmake --preset linux-opengl
cmake --build --preset linux-opengl
ctest --test-dir build/linux-opengl --output-on-failure
```

Server-only presets are server-sqlite and server-postgresql. linux-scalar disables
the optional x86 SIMD paths. Windows presets are windows-d3d11 and windows-opengl;
they use x64 and the vcpkg toolchain. The checked-in Windows build helper is:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1 -Test
```

Run binaries from their asset directories. Read CMake test registration before
claiming a test ran: platform guards, optional targets and missing runtime fixtures
can exclude tests. There are configure/build presets, not CTest test presets.

---

## Critical conventions & gotchas for LLMs editing this code

1. Read both role branches and callers before changing shared gameplay. Check
   target membership separately from whether a function is invoked at runtime.
2. Keep server authorization, range validation and session identity checks at
   receive boundaries; client-side UI restrictions are not authorization.
3. Use symbolic smTRANSCODE names. Equal numeric values require inspection of
   conditional definitions and dispatch context; the compiler does not silently
   resolve duplicate switch cases for you.
4. Preserve encoding in existing source and assets. Do not impose a blanket ban
   on wide platform APIs, or silently convert legacy byte-string protocol fields.
5. Keep coordinate, angle, animation-frame and elapsed-time units explicit.
   Legacy 70 Hz logic often uses integer 1000/70 timing; it is distinct from
   presentation pacing and does not imply every loop runs at exactly 70 Hz.
6. Treat binary assets as versioned formats. Update readers, writers, validation,
   fixtures and documentation together; do not rely on removed converters/viewers.
7. Inspect ActionPattern-based actor dispatch and state transitions rather than
   assuming every smCHAR instance is a player.
8. Packet obfuscation is not authenticated encryption. Read both transport
   framing and handler validation before changing cipher or size fields.
9. Runtime smCHAR_INFO contains pointer-bearing state. LegacyRecordData converts
   character-save records explicitly; other direct packet uses must be reviewed
   individually. A corrected save codec does not prove every packet is ABI-safe.
10. Preserve ownership and shutdown ordering. Render snapshots may outlive their
    gameplay/cache source; asynchronous database callbacks must resolve the
    current session rather than blindly dereference a captured player pointer.
11. Treat test results, documentation and lexical inventories as different kinds
    of evidence. A file listing is not a semantic review or a runtime reachability
    proof.

---

## Read the docs first

For anything non-trivial — a new feature, a bug that spans multiple files, or any change to a wire-format struct or data file format — **read the relevant doc in `docs/` before making changes**.

Full documentation index: [docs/README.md](docs/README.md)

Use the index to select the subsystem reference. Verify its claims against current
source before relying on an ABI, build command, lifecycle or validation guarantee.
