# PTClassic Documentation Index

Build entry point: [current CMake targets and contracts](architecture/01-build-and-project-structure.md).
The active runtime is 64-bit, with Vulkan rendering (Windows and Linux) and an in-tree
SQLite/PostgreSQL persistence layer. Historical Windows x86/ODBC references are
not the build or database contract for current targets.

## How to use these docs

Find the subsystem in the code map below, read its document, then the code it names. The documents describe the
current implementation; when a document and the code disagree, the code is right and the document is corrected in the
same change ([AGENTS.md](../AGENTS.md)). Cross-links use relative paths (`../gameplay/character-system.md`).

## Code map

The paths where each subsystem lives and the document that explains it.

| Subsystem | Key paths | Detailed doc |
|---|---|---|
| Build system | `CMakeLists.txt`, `CMakePresets.json`, `cmake/GameSources.cmake` | [architecture/01-build-and-project-structure.md](architecture/01-build-and-project-structure.md) |
| Client/server split | `src/app/config/NetType.h`, `cmake/GameSources.cmake`, `src/app/WinMain.cpp` | [architecture/02-client-server-split.md](architecture/02-client-server-split.md) |
| 3D engine | `src/smLib3d/` | [engine/smlib3d-overview.md](engine/smlib3d-overview.md) |
| Binary model format | `src/smLib3d/src/ImportVersion1.cpp`, `src/smLib3d/src/Binary.cpp`, `src/smLib3d/include/smLib3d/Asset.h`, `docs/engine/smd-smb-format.md`, `docs/engine/render-device-and-states.md` | [engine/smd-smb-format.md](engine/smd-smb-format.md) |
| Native SMD/SMB 2.00 codec, streams and importer preparation (weld, MikkTSpace, material pruning) | `src/smLib3d/src/Binary.cpp`, `src/smLib3d/src/Schema.h`, `src/smLib3d/src/MeshPreparation.cpp`, `src/smLib3d/src/Library.cpp`, `tools/AssetInspect.cpp` | [engine/smd-smb-v2-format.md](engine/smd-smb-v2-format.md) |
| Test content (tests never use `bin/`) | `tools/sync_test_assets.py`, `cmake/RuntimeDirectories.cmake`, `tests/assets_test/{Client,Server}` | [architecture/01-build-and-project-structure.md](architecture/01-build-and-project-structure.md) |
| ASE↔SMD conversion | `src/smLib3d/src/ImportAse.cpp`, `src/smLib3d/src/ImportVersion1.cpp` | [engine/ase-to-smd-conversion.md](engine/ase-to-smd-conversion.md) |
| GLB authoring (stages, props, models) and original-content conversion | `src/smLib3d/src/ImportGlb.cpp`, `src/smLib3d/src/ExportGlb.cpp`, `tools/GlbExport.cpp`, `tools/convert_original_assets.py`, `src/smLib3d/src/Library.cpp`, `src/game/world/Stage.cpp` | [engine/glb-authoring.md](engine/glb-authoring.md) |
| Asset decoding and obfuscation | `src/assets/textures/ImageDecode.cpp` | [engine/asset-encryption.md](engine/asset-encryption.md) |
| `.inx` model index & char `.ini` | `src/assets/models/ModelIndex.cpp`, `src/app/config/fileread.cpp`, `bin/Client/char/**/*.ini` | [data/inx-and-model-index-format.md](data/inx-and-model-index-format.md) |
| Character model files | `bin/Client/char/`, `bin/Client/weapons/`, `src/game/actors/playmodel.h` | [data/character-model-files.md](data/character-model-files.md) |
| Effects (HoBaram) | `src/presentation/effects/` | [engine/effects-hobaram.md](engine/effects-hobaram.md) |
| Effects (SinBaRam) | `src/game/`, `src/presentation/` | [engine/effects-sinbaram.md](engine/effects-sinbaram.md) |
| Sound | `src/Sound/Dxwav.cpp`, `src/presentation/audio/effectsnd.cpp` | [engine/sound-system.md](engine/sound-system.md) |
| Fonts & text | `src/presentation/ui/text/FontImage.cpp`, `src/presentation/ui/sinInterFace.cpp` | [engine/fonts-and-text.md](engine/fonts-and-text.md) |
| UI, camera, forms | `src/app/WinMain.cpp`, `src/presentation/ui/login/HoOpening.cpp` | [engine/ui-camera-forms.md](engine/ui-camera-forms.md) |
| Render device & states | `src/render/bridge/GameRenderDevice.cpp` | [engine/render-device-and-states.md](engine/render-device-and-states.md) |
| Vulkan backend: SPIR-V with remapped bindings, core device/context/synchronization layer, milestones | `src/render/backends/vulkan/`, `tools/ShaderCompiler.cpp`, `tests/VulkanCoreTests.cpp` | [architecture/vulkan-backend.md](architecture/vulkan-backend.md) |
| Shaders: single GLSL 4.50 source, build-time compiler (optimized SPIR-V with reflected bindings), bindings and API conventions | `src/render/shaders/`, `src/render/shaders/shaders.txt`, `tools/ShaderCompiler.cpp`, `src/render/backends/vulkan/VulkanCore.cpp` (`Program`), `src/render/shared/PassConstants.h` | [architecture/render-pipeline.md](architecture/render-pipeline.md#shader-sources-and-build-time-compilation) |
| Projected (procedural) geometry | `src/render/scene/ProjectedGeometry.cpp` | [engine/software-render-pipeline.md](engine/software-render-pipeline.md) |
| Materials & blend modes | `src/render/materials/MaterialDescriptor.h`, `src/render/materials/EffectMaterials.cpp` | [engine/materials-and-blend-modes.md](engine/materials-and-blend-modes.md) |
| Vertex lighting & shadows | `src/render/scene/RenderMesh.cpp`, `src/render/shaders/stage.frag`, `src/presentation/effects/makeshadow.cpp` | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md) |
| Screen-space ambient occlusion and contact shadows (GTAO) | `src/render/passes/CameraDepthPass.cpp`, `src/render/shared/AmbientOcclusion.cpp`, `src/render/backends/vulkan/Vulkan{CameraDepth,AmbientOcclusion}.cpp`, `src/render/shaders/ambient_occlusion*.frag`, `src/render/shaders/occlusion_receiver.glsl` | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md#screen-space-ambient-occlusion-and-contact-shadows) |
| Temporal antialiasing, motion vectors, velocity motion blur, composition capture | `src/render/passes/TemporalPass.cpp`, `src/render/shared/TemporalAntialiasing.cpp`, `src/render/backends/vulkan/Vulkan{TemporalAntialiasing,MotionBlur}.cpp`, `src/render/shaders/{temporal,motion_blur}.frag` | [engine/filter-effects.md](engine/filter-effects.md#temporal-antialiasing-and-motion-blur) |
| Depth of field around the player | `src/render/passes/TemporalPass.cpp`, `src/render/shared/DepthOfField.cpp`, `src/render/backends/vulkan/VulkanDepthOfField.cpp`, `src/render/shaders/depth_of_field.frag`, `src/app/WorldPresentation.cpp` (`SetViewFocus`) | [engine/filter-effects.md](engine/filter-effects.md#depth-of-field) |
| Photometric lamps, scene exposure, sphere lamps | `src/presentation/environment/PhotometricExposure.h`, `src/render/shared/PointLightFalloff.h`, `src/app/playmain.cpp` (`SetStageDynLight`), `src/render/shaders/pbr.glsl` (`PbrSphereLight`), `src/smLib3d/src/ImportGlb.cpp` (`ImportLamps`) | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md#photometric-lamps-exposure-and-sphere-lamps) |
| Photometric daylight model, outdoor shading, sky/ground ambient, sky fog, automatic exposure | `src/presentation/environment/PhotometricDaylight.h`, `src/render/shared/Photometry.h`, `src/presentation/environment/EnvironmentLighting.h` (`ResolveEnvironmentLighting`), `src/render/shaders/stage.frag` (`ShadeClassicPhotometric`), `src/render/shaders/stage_constants.glsl` (`SkyAmbient`, `PointLightContribution`), `src/render/shaders/pbr.glsl` (`SceneFogRadiance`), `src/render/shared/HdrComposition.h` (`AdvanceAutoExposure`), `src/render/shaders/filter.frag` | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md#daylight-model) |
| Wind/water displacement, leaf transmission, soft shadows, alpha-coverage mips | `src/render/shaders/stage_constants.glsl` (`SurfaceDisplacement`), `src/render/passes/ShadowMaterialPolicy.h` (`ConfigureSurfaceMotion`, `kShadowSunTangent`), `src/render/shaders/shadow_receiver.glsl` (`SampleSoftShadow`), `src/render/shared/TexturePixels.cpp` (`PreserveAlphaCoverage`) | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md#wind-water-and-leaf-transmission) |
| Volumetric sunlight and light shafts | `src/render/passes/TemporalPass.cpp`, `src/render/shared/VolumetricLighting.cpp`, `src/render/backends/vulkan/VulkanVolumetricLight.cpp`, `src/render/shaders/volumetric.frag` | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md#volumetric-sunlight) |
| Screen-space reflections and the local reflection probe | `src/render/shaders/screen_reflection.glsl`, `src/render/shaders/pbr.glsl`, `src/render/passes/LocalProbePass.cpp`, `src/render/passes/CameraDepthPass.cpp` | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md#local-reflection-probe) |
| Physical sky, HoSky layers and the sky file | `src/presentation/environment/HoSky.cpp`, `src/render/shared/Atmosphere.cpp`, `src/render/passes/AtmospherePass.cpp`, `src/render/backends/vulkan/VulkanAtmosphere.cpp`, `src/render/shared/Clouds.cpp`, `src/render/shaders/atmosphere.frag`, `src/render/shaders/clouds.glsl`, `src/render/shaders/cloud_image.glsl`, `src/render/shaders/stage.frag` (`AtmosphereRadiance`) | [engine/sky-and-atmosphere.md](engine/sky-and-atmosphere.md) |
| Image-based ambient (environment probe) | `src/render/passes/EnvironmentProbePass.cpp`, `src/render/shared/EnvironmentProbe.cpp`, `src/render/backends/vulkan/VulkanEnvironmentProbe.cpp` | [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md#image-based-ambient-environment-probe) |
| Textures & image loading, block compression | `src/render/shared/TexturePixels.cpp`, `src/render/shared/AssetTexturePreparation.cpp`, `src/assets/textures/{ImageDecode,BlockCompression,CompressedTextureFile}.cpp`, `src/render/backends/vulkan/VulkanTextureCache.cpp` | [engine/textures-and-image-loading.md](engine/textures-and-image-loading.md) |
| Geometry, models & skinning | `src/smLib3d/src/Asset.cpp`, `src/smLib3d/src/Pose.cpp`, `src/smLib3d/src/MeshPreparation.cpp` | [engine/geometry-models-and-skinning.md](engine/geometry-models-and-skinning.md) |
| Stage & map system | `src/game/world/Stage.cpp`, `src/game/world/StageObjects.cpp` | [engine/stage-and-map-system.md](engine/stage-and-map-system.md) |
| Engine math & fixed-point | `src/core/GameMath.cpp`, `src/core/GameUnits.h`, `src/smLib3d/src/Math.cpp` | [engine/math-matrix-fixedpoint.md](engine/math-matrix-fixedpoint.md), [core-types](engine/core-types-smtype.md) |
| SIMD kernels & CPU detection | `src/core/simd/`, `src/core/CpuFeatures.cpp`, `src/core/CpuDetect*.cpp` | [engine/simd-kernels.md](engine/simd-kernels.md) |
| Filter / full-screen FX, scene-linear HDR composition, PBR Neutral tone map, colour grading, video-memory MSAA cap | `src/compat/render/GameFilterEffect.cpp`, `src/render/backends/vulkan/VulkanFilterEffect.cpp`, `src/render/shared/HdrComposition.h`, `src/render/shared/ColorGrading.cpp`, `src/render/shaders/filter.frag`, `tools/make_color_grading_strip.py`, `src/render/shared/VideoMemoryBudget.h` | [engine/filter-effects.md](engine/filter-effects.md) |
| Frame render loop & draw order | `src/app/playmain.cpp`, `src/presentation/ui/drawing/Drawsub.cpp` | [engine/frame-render-loop.md](engine/frame-render-loop.md) |
| Character system | `src/game/actors/character.h`, `src/game/actors/character.cpp` | [gameplay/character-system.md](gameplay/character-system.md) |
| Player classes & stats | `src/game/items/sinInvenTory.cpp`, `src/game/world/playsub.cpp`, `src/persistence/characters/record.cpp` | [gameplay/players-classes-stats.md](gameplay/players-classes-stats.md) |
| Monsters & AI | `src/game/actors/character.cpp`, `src/Server/OnSever.cpp`, `bin/Server/GameServer/Monster/*.inf` | [gameplay/monsters-ai.md](gameplay/monsters-ai.md) |
| Game balance: experience curve and table, monster experience, drops, combat stats, field levels, the class model (`PristonBalanceModel`), the economy (income, potions, gear), monster levels above 110, the new fields' monsters and spawn points, the balancing tool | `tools/balance/`, `tools/BalanceModel.cpp`, `src/game/actors/progression/LevelTable.h`, `bin/Server/GameServer/Monster/*.inf` | [gameplay/game-balance.md](gameplay/game-balance.md) |
| Skills | `src/game/skills/`, `src/game/skills/sinSkill_Info.h` | [gameplay/skills.md](gameplay/skills.md) |
| Combat & damage | `src/game/combat/Damage.cpp`, `src/Server/Svr_Damge.cpp` | [gameplay/combat-damage.md](gameplay/combat-damage.md) |
| Items & inventory | `src/game/items/sinItem.cpp`, `src/game/items/sinItem.h`, `bin/Server/GameServer/OpenItem/` | [gameplay/items.md](gameplay/items.md) |
| Quests & NPCs | `src/game/quests/sinQuest.cpp`, `src/game/quests/HaQuest.cpp`, `bin/Server/GameServer/NPC/` | [gameplay/quests-and-npc.md](gameplay/quests-and-npc.md) |
| Maps & spawning | `src/game/world/field.h`, `src/game/world/field.cpp`, `src/game/world/fields/`, `src/Server/OnSever.cpp`, `bin/Server/GameServer/Field/` | [gameplay/maps-fields.md](gameplay/maps-fields.md) |
| Animation & combat timing | `src/game/world/playsub.cpp`, `src/game/actors/playmodel.h`, `src/game/actors/character.cpp` | [gameplay/animation-and-combat-timing.md](gameplay/animation-and-combat-timing.md) |
| Movement & collision | `src/game/actors/character.cpp`, `src/game/world/field.cpp`, `src/game/world/Stage.cpp` | [gameplay/movement-and-collision.md](gameplay/movement-and-collision.md) |
| Status effects & buffs | `src/network/protocol/smPacket.h`, `src/game/skills/SkillSub.cpp`, `src/Server/Svr_Damge.cpp` | [gameplay/status-effects-and-buffs.md](gameplay/status-effects-and-buffs.md) |
| EXP & progression | `src/game/actors/progression/LevelTable.h`, `src/game/actors/character.cpp`, `src/Server/OnSever.cpp` | [gameplay/experience-and-progression.md](gameplay/experience-and-progression.md) |
| Inventory & equipment | `src/game/items/sinInvenTory.cpp`, `src/game/actors/character.cpp` (`SetItemToChar`) | [gameplay/inventory-and-equipment.md](gameplay/inventory-and-equipment.md) |
| Party & PvP | `src/Server/PartySever.cpp`, `src/Server/Svr_Damge.cpp` | [gameplay/party-and-pvp.md](gameplay/party-and-pvp.md) |
| Clan & castle siege | `src/Server/BlessCastle.h`, `src/Server/database/ServerPersistence.cpp` | [gameplay/clan-and-siege.md](gameplay/clan-and-siege.md) |
| Trade & warehouse | `src/Server/OnSever.cpp` (`rsTradeInvenItem`), `bin/Server/DataServer/warehouse/` | [gameplay/trade-and-warehouse.md](gameplay/trade-and-warehouse.md) |
| Drops & loot | `src/app/config/fileread.cpp` (`CreateDefItem`), `src/Server/OnSever.cpp` | [gameplay/drops-and-loot.md](gameplay/drops-and-loot.md) |
| Server game loop (70 fps) | `src/Server/OnSever.cpp`, `src/network/transport/AreaServer.cpp` | [gameplay/server-game-loop.md](gameplay/server-game-loop.md) |
| NPC system & dispatch | `src/Server/Svr_Damge.cpp` (`rsRecvAttackData_Old`), `src/app/playmain.cpp` (`wPlayClass`) | [npc/npc-system-and-dispatch.md](npc/npc-system-and-dispatch.md) |
| NPC services (shop/warehouse/teleport/skills) | `src/Server/OnSever.cpp`, `src/game/`, `src/presentation/` | [npc/npc-services-shops-warehouse.md](npc/npc-services-shops-warehouse.md) |
| NPC dialog, behavior & quests | `src/app/config/fileread.cpp` (`SetNPCMsg`), `src/game/quests/sinHaQuest.cpp`, `src/Server/svrHaQuest.h` | [npc/npc-dialog-behavior-and-quests.md](npc/npc-dialog-behavior-and-quests.md) |
| Network protocol | `src/network/protocol/smPacket.h`, `src/network/transport/smwsock.h`, `src/network/transport/smwsock.cpp` | [networking/protocol-packets.md](networking/protocol-packets.md) |
| Client networking | `src/network/dispatch/netplay.h`, `src/network/dispatch/netplay.cpp` | [networking/client-netplay.md](networking/client-netplay.md) |
| Server architecture | `src/Server/OnSever.cpp`, `src/Server/onserver.h` | [networking/server-architecture.md](networking/server-architecture.md) |
| Wire format & encryption | `src/network/transport/smwsock.cpp`, `src/network/protocol/smPacket.h`, `src/app/config/NetType.h` | [networking/wire-format-and-encryption.md](networking/wire-format-and-encryption.md) |
| Opcode master reference | `src/network/protocol/smPacket.h` | [networking/opcode-reference.md](networking/opcode-reference.md) |
| Packets: login/char-select | `src/network/dispatch/netplay.cpp` | [networking/packets-connection-login.md](networking/packets-connection-login.md) |
| Packets: character data (DataServer) | `src/persistence/characters/record.cpp`, `src/network/dispatch/netplay.cpp` | [networking/packets-character-data.md](networking/packets-character-data.md) |
| Packets: world & movement | `src/network/dispatch/netplay.cpp`, `src/Server/OnSever.cpp` | [networking/packets-world-movement.md](networking/packets-world-movement.md) |
| Packets: combat & skills | `src/Server/Svr_Damge.cpp`, `src/network/dispatch/netplay.cpp` | [networking/packets-combat-skills.md](networking/packets-combat-skills.md) |
| Packets: items/trade/shops | `src/network/dispatch/netplay.cpp`, `src/Server/OnSever.cpp` | [networking/packets-items-trade.md](networking/packets-items-trade.md) |
| Packets: chat/party/clan/NPC | `src/Server/PartySever.cpp`, `src/network/dispatch/netplay.cpp` | [networking/packets-social-chat-party-clan.md](networking/packets-social-chat-party-clan.md) |
| Packets: anti-cheat/control/billing | `src/Server/database/ServerPersistence.cpp`, `src/network/dispatch/netplay.cpp` | [networking/packets-anticheat-control.md](networking/packets-anticheat-control.md) |
| Database / SQL | `src/Server/database/`, `src/persistence/characters/record.cpp` | [server/database-and-sql.md](server/database-and-sql.md) |
| Character persistence | `src/persistence/characters/record.h`, `src/persistence/characters/record.cpp`, `bin/Server/DataServer/userdata/` | [systems/record-replay.md](systems/record-replay.md) |
| Anti-cheat / security | `src/game/combat/Damage.cpp`, `src/Server/Svr_Damge.cpp`, `src/network/dispatch/netplay.cpp` | [systems/anticheat-and-security.md](systems/anticheat-and-security.md) |
| Localization | `src/Language/language.h`, `src/Language/English/`, `src/core/text/NameCharacters.h` | [systems/localization.md](systems/localization.md) |
| Web / billing | `src/platform/common/Http.cpp`, `src/game/social/clan/services/isaocheck.cpp` | [web/webserver-billing.md](web/webserver-billing.md) |
| Tools & packaging | `tools/`, `CMakeLists.txt`, `vcpkg.json` | [tools/tools-and-packaging.md](tools/tools-and-packaging.md) |
| Data: monster .inf | `bin/Server/GameServer/Monster/*.inf` | [data/monster-inf-format.md](data/monster-inf-format.md) |
| Data: NPC .npc | `bin/Server/GameServer/NPC/*.npc` | [data/npc-script-format.md](data/npc-script-format.md) |
| Data: item .txt | `bin/Server/GameServer/OpenItem/*.txt` | [data/openitem-format.md](data/openitem-format.md) |
| Data: spawn files | `bin/Server/GameServer/Field/*.spm/.spp/.spc` | [data/spawn-and-drop-formats.md](data/spawn-and-drop-formats.md) |
| Data: config files | `bin/Client/hotuk.ini`, `bin/Server/hotuk_server.ini` | [data/ini-and-config.md](data/ini-and-config.md) |

---

## Reading order for a newcomer

1. `architecture/00-system-overview.md` — understand what the project is and how the single source tree produces two executables.
2. `architecture/01-build-and-project-structure.md` — learn how to build it and what every directory contains.
3. `architecture/02-client-server-split.md` — understand the `_W_SERVER` preprocessor split in detail before touching any code.
4. `gameplay/character-system.md` — the `smCHAR` class is the central runtime entity; everything else refers to it.
5. `networking/protocol-packets.md` — the binary protocol that ties client to server.
6. Then read whichever domain-specific doc covers the subsystem you are working on.

---

## Document Catalogue

### Architecture

| Doc | Title | Description |
|---|---|---|
| [architecture/00-system-overview.md](architecture/00-system-overview.md) | System Overview | High-level map of the whole codebase: dual-binary build, all major subsystems, runtime multi-server topology, port assignments, and global conventions. |
| [architecture/01-build-and-project-structure.md](architecture/01-build-and-project-structure.md) | Build & Project Structure | Active CMake targets, presets, options, platform dependencies, runtime directories, shader embedding and test gating; retained Win32 configuration tables are explicitly historical. |
| [architecture/02-client-server-split.md](architecture/02-client-server-split.md) | Client/Server Code Split | How `_W_SERVER` and the secondary macros in `NetType.h`/`language.h` split client and server code paths within the same `.cpp` files. |
| [architecture/job-system.md](architecture/job-system.md) | Job System | The process's worker pool: priorities, dependencies, waits with and without help, ParallelFor, shutdown order and its users. |
| [architecture/render-pipeline.md](architecture/render-pipeline.md) | Current Rendering Pipeline | Backend implementation boundaries and shared algorithms; ordered scene capture/replay, exact barriers, snapshot ownership, local/directional shadow fallback, pending UI and visibility-query behavior. |
| [architecture/shared-runtime-lifetime.md](architecture/shared-runtime-lifetime.md) | Shared Runtime Ownership | SDL subsystem references, FFmpeg/audio/rendering ownership and application shutdown order. |
| [architecture/vulkan-backend.md](architecture/vulkan-backend.md) | Vulkan Backend | The only renderer (Direct3D 11 and OpenGL were removed after parity): Win32/SDL surfaces, SPIR-V generation with remapped bindings, the core device/context/synchronization layer, test policy, milestones and the recorded parity measurements. |

---

### Engine

| Doc | Title | Description |
|---|---|---|
| [engine/smlib3d-overview.md](engine/smlib3d-overview.md) | smLib3d Engine Overview | Native asset import, portable SMD/SMB, immutable Model/Pose ownership and current engine/render/game responsibilities; detailed historical engine reference retained. |
| [engine/smd-smb-format.md](engine/smd-smb-format.md) | Original SMD / SMB Binary File Format | Frozen model/stage FILE32 byte layouts, signatures, offsets, fixed-point conventions, relocation arithmetic, physique skinning, native V1 reader validation and historical writer limitations. |
| [engine/smd-smb-v2-format.md](engine/smd-smb-v2-format.md) | SMD / SMB Version 2 | Portable header and chunk directory, scalar encoding, checksums, limits, version compatibility, automatic import and publication, and Model/Pose ownership. |
| [engine/glb-authoring.md](engine/glb-authoring.md) | GLB Authoring Guide | Export contract for GLB stages, stage objects and models: placement, re-export, container rules, units/axes/winding, vertex data, materials and textures, unlit world lighting, collision/water/ice extras, lamps, single-timeline animation and scene properties, converting original content with `PristonGlbExport`, checklist and import errors. |
| [engine/ase-to-smd-conversion.md](engine/ase-to-smd-conversion.md) | ASE to SMD/SMB Conversion Pipeline | Native ASE import, coordinate/UV/physique conversion, skeleton composition and caching; historical reverse-converter and viewer algorithms retained for interoperability. |
| [engine/asset-encryption.md](engine/asset-encryption.md) | Asset Encryption & NPK Packing | The npkcrypt RC4 + uppercase-obfuscation packing system, full 18-function `npkcrypt.h` driver API, the transparent decrypt read-path for textures/models, what ships encrypted vs plain, and the anti-cheat driver coupling. |
| [engine/effects-hobaram.md](engine/effects-hobaram.md) | HoBaram Effect System | Four-layer client-only visual effects: legacy billboard primitives, old-gen cASSAEFFECT sinbaram-pool particles, new-gen script-driven particles, and Lua-scripted NewEffect groups. |
| [engine/effects-sinbaram.md](engine/effects-sinbaram.md) | SinBaRam Effect System | The five effect subsystems in `src/sinbaram/`: AssaEffect 5000-slot pool, cSINEFFECT2 status effects, YameEffect (incomplete), legacy sinEffect 2-D layer, and interface particles. |
| [engine/sound-system.md](engine/sound-system.md) | Sound System | Two-layer DirectSound architecture: static buffer manager (1700 slots), multimedia-timer BGM streaming, and the game-level effect manager with distance attenuation. |
| [engine/fonts-and-text.md](engine/fonts-and-text.md) | Fonts, Text & Input | Three parallel text-rendering mechanisms (bitmap atlas, Win32 GDI, Bellatra animated), Win32 IME chat input, XOR-obfuscated profanity filter, and the CStrClass string class. |
| [engine/ui-camera-forms.md](engine/ui-camera-forms.md) | UI, Camera & In-Game Forms | Third-person polar camera, cinematic keyframe playback, world-map overlay, side-scroll input, 2-D HoMessage/HoButton dialogs, AVI playback, and DrawSub 2-D helpers. |

**Engine internals (deep reference):**

| Doc | Title | Description |
|---|---|---|
| [engine/render-device-and-states.md](engine/render-device-and-states.md) | Render Device and States | Typed Vulkan submission, screenshots, material/layer decoding, projected vertices, alpha/blend/texture state and lifetime contracts; historical SDK state tables retained as semantic reference. |
| [engine/software-render-pipeline.md](engine/software-render-pipeline.md) | Procedural Geometry and Projected Rendering | ProjectedGeometry ownership, stable paged records, Q8 camera transforms, frustum clipping, vertex lighting, typed color/UV emission, outline validation and ordered material submission. |
| [engine/materials-and-blend-modes.md](engine/materials-and-blend-modes.md) | Materials and Blend Modes | Native model materials and procedural EffectMaterial ownership, texture reference lifetime, all seven frozen blend equations, opacity/coverage passes and metallic/roughness or unlit shader contracts. |
| [engine/lighting-and-shadows.md](engine/lighting-and-shadows.md) | Lighting & Shadows | Active pixel lighting, the 2000-byte shader layout, smooth shading normals, the server-synchronized photometric daylight model ported from Etervale (sun, moon and sky in lux, exposure, vertex light as tint), coupled authored sky transitions, twilight lamp/lens intensity, directional cascades and four cached local-light shadow layers. Retained asset-lighting reference: static directional light `pLight`, the two per-vertex N·L paths, the `sLight` accumulator, baked stage lighting, the 64-slot dynamic light pools, SelfIllum emissive override, the SHADOW/INVSHADOW blend factors, and the fact `makeshadow.cpp` is collision math only (no shadow rendering). |
| [engine/textures-and-image-loading.md](engine/textures-and-image-loading.md) | Textures and Image Loading | Native image import/migration, shared BMP/TGA/PNG/JPEG decoding, opacity composition, procedural TextureRegistry ownership, backend upload/residency and historical image-format behavior. |
| [engine/geometry-models-and-skinning.md](engine/geometry-models-and-skinning.md) | Geometry, Models and Skinning | Immutable native assets, independent actor poses, source-reference skeleton composition, INX ranges, skinning palettes/normals, attachment/talk evaluation and CPU/GPU fallback contracts; original transform algorithms retained. |
| [engine/stage-and-map-system.md](engine/stage-and-map-system.md) | Stage & Map System | Native stage assets, game-owned `Stage` Q8 collision and spatial indexing, GPU batching, baked/point lighting, native `StageObjects` props, loading/lifetime contracts and the historical stage SMD layout. |
| [engine/math-matrix-fixedpoint.md](engine/math-matrix-fixedpoint.md) | Math, Matrices & Fixed-Point | The Q8.8 fixed-point system (`fONE=256`, `FLOATNS=8`), the Q15 camera matrix, the sin/cos lookup families, the 4096-unit angle system, all four matrix types, `smMatrixMult`/`Invert`, quaternion↔matrix, and the offset-encoded vertex normals. |
| [engine/simd-kernels.md](engine/simd-kernels.md) | SIMD Kernels | CPU detection at run time, the kernel table each backend (SSE2 to AVX-512, NEON) fills, bit-for-bit equality with scalar, and the tests. |
| [engine/sky-and-atmosphere.md](engine/sky-and-atmosphere.md) | Sky & Atmosphere | HoSky's sky file (blocks, layers, roles, `Atmosphere:`), hybrid open-field skies, the physical atmosphere's lookup tables, the volumetric clouds (image, march, history, shadow, quality), the sun's disc and aureole, the moon, turning stars and Milky Way, aurora, cirrus and rainbow, the sky's drawing and its coherence with daylight. |
| [engine/filter-effects.md](engine/filter-effects.md) | Filter / Full-Screen Effects | Scene composition: half-float HDR scene, MSAA ownership, bloom chain, engine-selected tone mapping, motion blur and bright-contrast glow, plus the historical DirectDraw effect equations, parameters and gameplay triggers. |
| [engine/frame-render-loop.md](engine/frame-render-loop.md) | Frame Render Loop & Draw Order | The integrative per-frame flow from the game loop down through smLib3d: clear/begin, stage → stage objects → characters (skinning+shadows) → particles/effects → UI/fonts → flip; the exact draw order, the state each pass sets, and frame timing. |
| [engine/core-types-smtype.md](engine/core-types-smtype.md) | Core Types and Constants | Current owners for game units/math, model metadata, procedural geometry/material records and camera keys, plus the detailed historical smType definitions and frozen-format distinctions. |

---

### Gameplay

| Doc | Title | Description |
|---|---|---|
| [gameplay/character-system.md](gameplay/character-system.md) | Character System | The `smCHAR` class: all fields, `ActionPattern` role dispatch, motion-state machine, embedded structs (`smCHAR_INFO`, `smCHAR_MONSTER_INFO`, `smPLAYBUFF`), and all key methods with line references. |
| [gameplay/players-classes-stats.md](gameplay/players-classes-stats.md) | Players, Classes, Levels & Stats | Eleven playable classes and the race rule, five-tier job tables, five primary stats, every derived-stat formula (HP/MP/SP, attack, defence, speed), level/EXP table, and the anti-tamper stat integrity system. |
| [gameplay/monsters-ai.md](gameplay/monsters-ai.md) | Monsters & AI | Monster data pipeline from `.inf` files through `smCharDecode()` to runtime structs, the server-side AI state machine, spawn lifecycle via `STG_AREA::OpenMonster()`, aggro/sight targeting, drops. |
| [gameplay/skills.md](gameplay/skills.md) | Skills System | Full two-phase activation pipeline, SKILL_CODE and AttackSkil bitmask encodings, MP/SP costs, duration buff tracking, mastery accumulation, and anti-cheat mechanisms for the eleven classes. |
| [gameplay/combat-damage.md](gameplay/combat-damage.md) | Combat & Damage Calculation | Client packet construction, server-authoritative damage formulas, elemental resistance, critical hits, PvP reduction, anti-cheat packet checksums, and the old vs new protocol paths. |
| [gameplay/items.md](gameplay/items.md) | Items & Inventory System | 32-bit item CODE layout, `sITEMINFO`/`sITEM`/`sDEF_ITEMINFO` structs, OpenItem file format, dual-layer authentication (client checksum + server hash), aging/enchanting up to MAX_AGING=20, crafting. |
| [gameplay/quests-and-npc.md](gameplay/quests-and-npc.md) | Quests & NPCs | Two quest subsystems (`sinQuest` for job-change, `HaQuest` for tutorial), the `wPlayClass[0]` NPC dispatch code (1001-1022), quest state persistence in `sGAME_SAVE_INFO`, and full network packet flow. |
| [gameplay/maps-fields.md](gameplay/maps-fields.md) | Maps, Fields & Spawning | The `sFIELD` class (54 hardcoded fields in the original client numbering, entry levels and connections), client two-slot stage loading, gate/warp structures, `STG_AREA` spawn pipeline, `.spm`/`.spp`/`.spc` file formats, boss timed spawns, and Bellatra event spawns. |

**Gameplay mechanics (deep reference):**

| Doc | Title | Description |
|---|---|---|
| [gameplay/animation-and-combat-timing.md](gameplay/animation-and-combat-timing.md) | Animation State Machine & Combat Timing | The `CHRMOTION_STATE_*` states & transitions (client vs server ActionPattern paths), the `smMOTIONINFO.EventFrame[4]` hit/footstep/sound/eat events, the `GetAttackSpeedMainFrame` frame formulas, client-server sync, and the anti-cheat guards in `PlayAttack()`. |
| [gameplay/movement-and-collision.md](gameplay/movement-and-collision.md) | Movement, Pathing & Collision | Fixed-point world coords, the `MoveSpeed=250+10*(Move_Speed-1)` formula, `MoveAngle2()`, stage collision via `CheckNextMove()` (spatial hash, capsule probes, step-up limit), char overlap, the `smPLAYBUFF` ring buffer, gate/warp loading, fall damage, and the (non-authoritative) speed-hack check. |
| [gameplay/status-effects-and-buffs.md](gameplay/status-effects-and-buffs.md) | Status Effects, Buffs & Debuffs | The two-layer model: persistent skill-buff timestamps in `rsPLAYINFO` vs transient debuff tick-counters in `smCHAR` (slow/stun/poison/holy/vanish), `GetResistancePower()` duration scaling, per-tick expiry, stat mods, and the `smEFFECT_ITEM` serialization in `smTRANS_PLAYDATA`. |
| [gameplay/experience-and-progression.md](gameplay/experience-and-progression.md) | Experience, Leveling & Progression | The 120-level EXP table, 64-bit XOR-obfuscated EXP, server award pipeline (level-gap scaling, multipliers, packet signing), `PartyExpTable` sharing (up to 222%), level-up effects (5 stat pts, skill pts), death penalty divisor table, and four-tier job advancement gates. |
| [gameplay/inventory-and-equipment.md](gameplay/inventory-and-equipment.md) | Inventory & Equipment | The `cINVENTORY` container, 13-slot equip layout, the 7-phase `SetItemToChar()` stat-derivation pipeline (every formula), placement helpers, equip/unequip, weight, potion stacking, pick-up/drop packets, server integrity checks, and save/load serialization. |
| [gameplay/party-and-pvp.md](gameplay/party-and-pvp.md) | Party System & PvP | Party formation/EXP/gold sharing with exact formulas, the PvP zone/flag gating, the ÷5 PvP damage reduction, the AoE friendly-fire gap, PK scoring for Bless Castle, anti-cheat watermarks, and the `Enable_PKField_All` precedence bug. |
| [gameplay/clan-and-siege.md](gameplay/clan-and-siege.md) | Clan & Castle Siege | Clan membership (creation/ranks/marks/treasury, ClanDB schema, PHP endpoints) and the `rsBLESS_CASTLE` siege state machine (scheduling, crystal/Valhalla towers, ownership/tax, clan skills, soul fountain, mercenaries) plus the `Clan.DLL` API surface. |
| [gameplay/trade-and-warehouse.md](gameplay/trade-and-warehouse.md) | Trade & Warehouse | The player-trade state machine (lock/confirm/key handshake), server-authoritative `rsTradeInvenItem` transfer (anti-replay, `-193` money / `0x5cbc` potion encoding, throw-list logging, ODBC audit), and the 100-slot per-account warehouse wire format. |
| [gameplay/drops-and-loot.md](gameplay/drops-and-loot.md) | Drops & Loot Generation | The `.zhoon` drop tables, the on-death drop-roll algorithm, gold vs item drops, rarity/option/aging rolls at generation (`CreateDefItem`), ownership/looting timers, and the drop→pickup packet flow. |
| [gameplay/server-game-loop.md](gameplay/server-game-loop.md) | Server Game Loop & Area Simulation | The ~70 fps tick and per-tick update order (monster AI → players → skills → buffs → spawns → regen → timed events), area/field partitioning, the monster spawn/respawn lifecycle, and boss/event timers. |

---

### NPC

| Doc | Title | Description |
|---|---|---|
| [npc/npc-system-and-dispatch.md](npc/npc-system-and-dispatch.md) | NPC System & Dispatch | How `smCHAR` represents an NPC (`ActionPattern=12`, `szModelName2` → `.npc`), the full `wPlayClass[0]` dispatch table (0, 1001-1022), the click flow via `smTRANSCODE_ATTACK_DAMAGE`, the 23-step server service dispatch in `Svr_Damge.cpp`, spawn/placement via `STG_AREA::OpenNpc()`, a step-by-step procedure for adding an NPC with a glTF (`.glb`) model (files, encodings, `.spc` record offsets, `.inx`/`.smd` generation, scale, animation mapping, failure symptoms; worked Mythcreature example placed in Ricarten and Forest 1), and 13 gotchas. |
| [npc/npc-services-shops-warehouse.md](npc/npc-services-shops-warehouse.md) | NPC Services (Shops/Warehouse/Teleport/Skills) | Every NPC service: buy/sell shop (price formulas, logging), 100-slot warehouse, repair (`(Price-PureSellPrice)/8`), standard & warp teleport cost arrays, skill master tables, and the secondary services (mix/smelt/aging/etc.) — with the client-computed-cost weakness noted. |
| [npc/npc-dialog-behavior-and-quests.md](npc/npc-dialog-behavior-and-quests.md) | NPC Dialog, Behavior & Quests | The dialog string pool (`SetNPCMsg`) and `smTRANSCODE_WHISPERMESSAGE` delivery, the three idle ActionPattern modes (10/11/12 with `NpcMotionRate`), the `wPlayClass[0]` quest dispatch, the accept/complete flow for `sinQuest`/`HaQuest`, reward granting, and `.zhoon` text localization. |

---

### Networking

| Doc | Title | Description |
|---|---|---|
| [networking/protocol-packets.md](networking/protocol-packets.md) | Network Protocol & Packets | Complete opcode table (~150 `smTRANSCODE_*` constants), every major packet struct, two-tier XOR stream cipher, damage-packet checksums, anti-cheat guard handshakes, and the connection lifecycle. |
| [networking/client-netplay.md](networking/client-netplay.md) | Client Networking (netplay) | The `src/network/dispatch/netplay.cpp` (~12,850 lines) multi-socket architecture (up to 4 TCP connections), 10+30 thread pool, `rsTRANS_SERVER::RecvMessage` dispatch switch, send helpers, and the character load/save lifecycle. |
| [networking/server-architecture.md](networking/server-architecture.md) | Server Architecture | Multi-process server topology (GameServer, DataServer, AreaServer, Login, Clan, PostBox), `rsPLAYINFO` per-connection state, the 70 fps game loop, party system, billing integration, and anti-cheat. |

**Protocol — packet-by-packet (deep reference):**

| Doc | Title | Description |
|---|---|---|
| [networking/wire-format-and-encryption.md](networking/wire-format-and-encryption.md) | Wire Format, Framing & Encryption | The socket/connection model, packet header layout, the 32-bit `smTRANSCODE` numbering scheme decoded, the XOR stream cipher (`_PACKET_PASS_XOR`, `bEncXor`/`bDecXor`), per-packet checksums, buffering/fragmentation, and the send/recv threading model. |
| [networking/opcode-reference.md](networking/opcode-reference.md) | Opcode Master Reference (all 251) | The jump-table: every `smTRANSCODE_*` constant with its 32-bit hex value, category, direction (C→S / S→C / S↔S), payload struct, and client+server handler `file:line`. Links to the per-domain docs for field-level detail. |
| [networking/packets-connection-login.md](networking/packets-connection-login.md) | Packets: Connection, Login & Char Select | The session-establishment sequence: version check, `SYSTEM`/`CONNECTED` handshake, login/auth, server list, character list/create/delete/select, and enter-world — ordered both directions with senders/handlers. |
| [networking/packets-character-data.md](networking/packets-character-data.md) | Packets: Character Data & Persistence | The DataServer protocol: `RECORDDATA`/`GETRECORDDATA`/`INSRECORDDATA`/etc., `ID_GET/SETUSERINFO`, canonical character-record serialization (1776-byte fixed prefix, variable item data, 8160-byte fragment payloads), warehouse/post-box sync, and the GameServer↔DataServer flow. |
| [networking/packets-world-movement.md](networking/packets-world-movement.md) | Packets: World State & Movement | `smTRANS_PLAYDATA` (header + variable `smTRANS_PLAYBUFF[]`), `smPLAYDATA_GROUP`, `TRANS_PLAYPOS`, object spawn/despawn sync on area enter/leave, `WARPFIELD`, and the predict-then-correct authority model. |
| [networking/packets-combat-skills.md](networking/packets-combat-skills.md) | Packets: Combat, Skills & Damage | `ATTACK_DAMAGE`, `DAMAGE`, range/AoE attack, `PROCESS_SKILL`/`CANCEL_SKILL`, `SKILLDELAY`, `DEAD`, `VAMPRIC`, the damage checksum validation, buff propagation, and the `0x50320036` opcode conflict. |
| [networking/packets-items-trade.md](networking/packets-items-trade.md) | Packets: Items, Inventory, Trade & Shops | `PUTITEM`/`GETITEM`/`THROWITEM`, `INVEN_*`, the 3-phase player `TRADE`, NPC `SHOP`, `MYSHOP`, `WAREHOUSE`, `PRIMEITEM_*` item auth, `AGING`, `MANUFACTURE`, `WINGITEM`, and anti-dupe validation. |
| [networking/packets-social-chat-party-clan.md](networking/packets-social-chat-party-clan.md) | Packets: Chat, Party, Clan, NPC & Quests | Chat & `WHISPERMESSAGE`, the 9 `PARTY_*` opcodes, `CLAN_*`, `BLESSCASTLE` siege, NPC service-window packets, and `QUEST` accept/complete — with the party/role state machines. |
| [networking/packets-anticheat-control.md](networking/packets-anticheat-control.md) | Packets: Anti-cheat, Control & Billing | `XTRAP_*`/`XIGNCODE_*`/nProtect handshakes, the removed `FUNCTION_MEM` function-checksum opcodes, `CHECK_*`, `WARNING_*`, `SET_BLACKLIST/2/3`, kick/disconnect, billing/SOD, and `VERSION`/patch. |

---

### Server

| Doc | Title | Description |
|---|---|---|
| [server/database-and-sql.md](server/database-and-sql.md) | Database & SQL Layer | Active SQLite/PostgreSQL API, both schema versions and every runtime table, PBKDF2 account format, category-bounded worker/completions, gameplay operations and tool limitations; detailed ODBC/DLL contracts retained as historical reference. |

---

### Data Formats

| Doc | Title | Description |
|---|---|---|
| [data/inx-and-model-index-format.md](data/inx-and-model-index-format.md) | .inx Model Index & char .ini | Both `.inx` disk layouts (67,084 and 95,268 bytes), full offset tables, 120/172-byte motion records, filename-keyed frame byte permutation, imported skill-code normalization, reader failure behavior and per-character `.ini` grammar. |
| [data/character-model-files.md](data/character-model-files.md) | Character Model File Inventory | Which files compose each character type (player classes, monsters, NPCs, flags, weapons): `.smd`/`.smb`/`.inx`/`.ase`/`.ini`/textures, the `tmABCD` player-part naming scheme, appearance/equipment composition, and the runtime load chain. |
| [data/monster-inf-format.md](data/monster-inf-format.md) | Monster .inf Format | Field-by-field reference for every `*`-prefixed Korean key in monster `.inf` files: the two target C++ structs, loot table format, `.zhoon` locale chain, and multiple parser bugs. |
| [data/npc-script-format.md](data/npc-script-format.md) | NPC Scripts (.npc) | All 81 `.npc` files: every Korean keyword mapped to its `smCHAR_INFO`/`smCHAR_MONSTER_INFO` field, dialog accumulation, shop inventory lists, service flags, quest-trigger codes (1001-1022), and the `.zhoon` locale overlay. |
| [data/openitem-format.md](data/openitem-format.md) | OpenItem Item-Generation (.txt) | Every keyword in `OpenItem/*.txt` with C++ variable mapping and parser line number, `sDEF_ITEMINFO`/`sITEMINFO` structs, the parse-then-roll pipeline, job specialisation mechanics, and `InitItems()` loading flow. |
| [data/spawn-and-drop-formats.md](data/spawn-and-drop-formats.md) | Spawn (.spm/.spp/.spc) and Drops (.zhoon/.inf) | The three server-side field data files (text spawn config, binary spawn-point array, binary NPC placement), drop table format, probability algorithm, respawn timing math, and boss hourly spawn logic. |
| [data/ini-and-config.md](data/ini-and-config.md) | INI & Config Files | The bespoke `*`-keyword INI parser, `smCONFIG` (client), `rsSERVER_CONFIG` (server, ~100 keys), `SinBaRam.ini` hit-rate table, `shortcut.ini`, `AssaLoadingFile.txt`, sprite animation INIs, and GM tool config. |

---

### Systems

| Doc | Title | Description |
|---|---|---|
| [systems/record-replay.md](systems/record-replay.md) | Record / Replay System | Server-authoritative character persistence: chunked network transfer protocol, on-disk layout under `DataServer/`, all key structs (`TRANS_RECORD_DATA`, `sGAME_SAVE_INFO`), anti-cheat validation, warehouse, post-box. |
| [systems/anticheat-and-security.md](systems/anticheat-and-security.md) | Anti-cheat & Security | All protection layers: nProtect GameGuard, XignCode, XTrap D5, crack-window/process scanning, EXE checksums, HackTrap, packet-flood detection, profanity filter. |
| [systems/localization.md](systems/localization.md) | Localization & Language System | Single-language (English) build: `src/Language/English` string tables and the translation unit that includes each, `language.h` build switches, GDI fonts, text encoding (CP949 comments, Shift-JIS leftovers), character/clan name validation, the uncalled profanity filter. |

---

### Web

| Doc | Title | Description |
|---|---|---|
| [web/webserver-billing.md](web/webserver-billing.md) | Web Server, Portal & Billing | XAMPP-based web stack and the PHP clan management API (`htdocs/clanfiles/`); the `ISAOCHECK` C++ client that calls it over HTTP via WinINet; and the ODBC billing plane from the dedicated game server. |

---

### Tools

| Doc | Title | Description |
|---|---|---|
| [tools/tools-and-packaging.md](tools/tools-and-packaging.md) | Tools & Asset Packaging | Pre-built binaries in `bin/Tools/` (HashGen, PsUpdate, HotukMgr, FINDHACK, NPGEClient), nProtect/XignCode/XTrap SDK integration, server config field-by-field, `copyServer.bat` deployment, and the bundled XAMPP stack. |

---

## Known Gaps / Limits of the Source Tree

> The original notes below include historical investigation conclusions and old
> source paths. They are not a claim that every subsystem is currently verified.
> Consult the current domain reference and active source before relying on a
> conclusion about disabled code, missing implementations or binary layouts.

### Detailed compatibility notes

These notes retain useful technical context, but their scope must be checked
against current target membership and the relevant subsystem:

- **Build:** `_W_DATA_SERVER` is referenced only at `src/network/transport/smwsock.h:70-77` and is **never** activated by any `.vcxproj` config (CONNECTMAX stays at its default, not 4096). `XPatchIC_mt.lib` = XTrap auto-patcher (`XPatchStart`), **not linked** in any active build. The `nSprite\nsprtsvr.lib` pragma and include sit inside a block comment at `src/server/DllServer.cpp:2602-2639` — `nSprite_Init()` is a stub returning TRUE. `bin/Database/` ships pre-built `.mdf/.ldf` attach files (no `.sql` scripts).
- **Engine:** `GetSpeedSum()` is a polynomial name-checksum at `src/game/actors/character.cpp:360-388` (the `smrender` stub returning 0 is viewer-only). `smSetMeshReload()` and `getmouTH()` are dead code. `SinBaRam.ini` is a developer worksheet — the live accuracy table is `Accuracy_Table[][2]` hardcoded in `src/game/skills/sinTable.h`. `sFIELD::AmbientPos[FIELD_AMBENT_MAX]` with `FIELD_AMBENT_MAX = 80` (`src/game/world/field.h:3`). The `sinItem.cpp` tooltip color table is at `:4114-4210` (18 colors, item-grade → RGB).
- **Gameplay:** `EventSkill_Monster()` (`character.cpp:12051`) is a ~925-line **client-side** sound/visual dispatcher (no damage logic). `SKILL_VANISH.Range` = {-40,-46,-52,-58,-64,-70,-75,-80,-85,-90} (`SkillTable.h`). `MONSTER_CLASS_GHOST = 300` (`smPacket.h:2761`). `DIST_TRANSLEVEL_CONNECT = 0x120000`, `DIST_TRANSLEVEL_LOW = 0x320000` (`character.h:28,31`). `Move_Speed = 0` → clamped to minimum walk speed 250, not stationary (`character.cpp:4104-4121`). `Resistance[8]` has exactly 8 slots; the `*매직` `.inf` key is silently discarded (never parsed) and no 9th resistance slot exists.
- **Networking:** `smTRANS_PLAYDATA` header is 10 fixed fields + a variable `smTRANS_PLAYBUFF[PlayBuffCnt]` array (`smPacket.h:1797-1819`). `rsPLAYINFO` ≈ 60 fields documented (`smPacket.h:1094-1679`). `NET_LOADING_WAIT_LIMIT = 10000` ms (`netplay.cpp:66`). `BabelPlayField` event traced (`OnSever.cpp:17495-17537`). `rsRECORD_DBASE` persists canonical records with a 1776-byte fixed prefix and variable item data; a native `TRANS_RECORD_DATA` is not a portable file dump (see [record ABI](systems/record-replay.md#canonical-character-record-abi-and-codec)).
- **Server/Data:** `dwChkSum_CharInfo` (from `GetCharInfoCode()`) is computed but **never validated** — a planned-but-unimplemented integrity check (`record.cpp:490,1042,2377,5162`). `EncodeFileName` is dead code (`record.cpp:133`). The retained DLL code targets SoD2DB rather than SodDb; the active in-tree persistence layer writes `sod_events`, not either SQL Server database.

See each domain doc for the full write-ups.

### External artifacts and implementation availability

Distinguish unavailable proprietary internals from implementations that now exist
in tree:

- **External DB/billing DLLs** — `SQL.DLL`, `Clan.DLL`, `URSLogin.DLL`, `ExpGameTime.DLL` ship as binaries only. The imported function **names** are documented (loaded via `GetProcAddress` in `DllServer.cpp:195-261,347-426`, removed in 2026-12; the original is `PTClassic/src/Server/DllServer.cpp` — e.g. Clan.DLL: `GetTicket`, `ClanUserTicKet(s)`, `ClanPointInsert`, `ClanUserMarkNum`; SQL.DLL: 28 logging/billing/siege/rank functions), but the **stored-procedure / table schemas** of `BillingDb`, `GameLogDB`, `ItemLogDB`, `LogDB` can only be *inferred* from those names. This is historical DLL integration only. Active authentication is implemented by `AuthenticateGameAccount` in `src/Server/database/GameDatabase.cpp`; it does not call SQL.DLL.
- **Attack-speed implementation is available:** `GetAttackSpeedMainFrame()` is defined in `src/game/world/playsub.cpp`. Do not classify it as an unavailable precompiled-library function; inspect the implementation and its callers when documenting timing.
- **Helper server processes with no source** — `ControllerUser.exe` (PE32 binary in `bin/Server/`), `FuncBox/` (only `15122.dat`), `BlackUser/` (empty). No `src/` for these.
- **`bellatra.ini` absent** — `Bellatra/bellatra.ini` is not in the repo; the server falls back to the `sHCoreEvent1`..`3` arrays in `src/Server/OnSever.cpp` (see [data/spawn-and-drop-formats.md](data/spawn-and-drop-formats.md)).
- **Third-party security SDK internals** — `NPGameLib.lib` (nProtect GameGuard, incl. SEED-128 internals), XignCode `zwave_sdk_linker.dll` (`ZSWAVE_*` exports), and `XTrap4Client_mt.lib` (`XTrap_C_Start`, `XTrap_CS_Step2`) are binary-only. Their entry points/exports are documented in [systems/anticheat-and-security.md](systems/anticheat-and-security.md), but the proprietary scanning/auth logic cannot be audited from this tree.

For proprietary internals genuinely absent from the tree, identify the missing
artifact explicitly. Do not extend that limitation to active in-tree replacements.
