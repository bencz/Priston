# Revisão estrutural arquivo por arquivo

Gerado por `tools/review_source_structure.py`. Cobertura: `src/`.
Cada linha é triagem lexical/estrutural, não aprovação semântica nem medição de desempenho.
Comentários/literais são excluídos; ramos condicionais desabilitados continuam contados.
Funções/linhas são candidatos heurísticos. As decisões aprofundadas estão na [revisão D9](modernization-stage-d9-review.md).

No JSON: todos os candidatos a funções, linhas, hashes, sinais e justificativas individuais.

| Arquivo | Linhas | Build/artefato | Maior função candidata | DX7/8 / SIMD / aloc. | Triagem |
| --- | ---: | --- | --- | ---: | --- |
| [src/app/ApplicationFrameState.h](../../src/app/ApplicationFrameState.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/config/fileread.cpp](../../src/app/config/fileread.cpp) | 6638 | unknown | SetServerConfig @ 1191 (1100) | 0 / 0 / 1 | candidato-a-extracao + análise dirigida (JSON) |
| [src/app/config/fileread.h](../../src/app/config/fileread.h) | 199 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/config/GameConfig.h](../../src/app/config/GameConfig.h) | 48 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/config/NetType.h](../../src/app/config/NetType.h) | 26 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/HoLinkHeader.cpp](../../src/app/HoLinkHeader.cpp) | 566 | unknown | hoDrawTexImageFloat @ 372 (102) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/app/HoLinkHeader.h](../../src/app/HoLinkHeader.h) | 195 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/playmain.cpp](../../src/app/playmain.cpp) | 5038 | unknown | DrawEachPlayer @ 4422 (511) | 0 / 0 / 5 | candidato-a-extracao + análise dirigida (JSON) |
| [src/app/playmain.h](../../src/app/playmain.h) | 301 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/PresentationPacing.cpp](../../src/app/PresentationPacing.cpp) | 44 | unknown | PacePresentation @ 25 (19) | 0 / 1 / 0 | manter-ate-evidencia |
| [src/app/PresentationPacing.h](../../src/app/PresentationPacing.h) | 12 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/sinLinkHeader.h](../../src/app/sinLinkHeader.h) | 86 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/sinMain.cpp](../../src/app/sinMain.cpp) | 545 | unknown | sinProc @ 326 (191) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/sinMain.h](../../src/app/sinMain.h) | 88 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/sinSubMain.cpp](../../src/app/sinSubMain.cpp) | 4552 | unknown | sinWingItemQuestServer @ 3617 (615) | 0 / 0 / 1 | candidato-a-extracao |
| [src/app/sinSubMain.h](../../src/app/sinSubMain.h) | 312 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/sinUtil.cpp](../../src/app/sinUtil.cpp) | 141 | unknown | haStringCenter @ 122 (20) | 0 / 0 / 3 | manter-ate-evidencia |
| [src/app/sinUtil.h](../../src/app/sinUtil.h) | 43 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/timer.cpp](../../src/app/timer.cpp) | 29 | unknown | GetSkipFrame @ 20 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/timer.h](../../src/app/timer.h) | 15 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/WinMain.cpp](../../src/app/WinMain.cpp) | 3298 | unknown | WndProc @ 694 (775) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/app/WorldPresentation.cpp](../../src/app/WorldPresentation.cpp) | 507 | unknown | smPlayD3D @ 126 (382) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/app/WorldPresentation.h](../../src/app/WorldPresentation.h) | 5 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/animation/HoAnimData.cpp](../../src/assets/animation/HoAnimData.cpp) | 447 | unknown | HoAnimSequenceData::Load @ 49 (197) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/assets/animation/HoAnimData.h](../../src/assets/animation/HoAnimData.h) | 151 | unknown | GetAnimInfo @ 72 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/checkname.h](../../src/assets/models/checkname.h) | 81 | unknown | c_CheckName @ 36 (46) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/assets/models/FieldModels.cpp](../../src/assets/models/FieldModels.cpp) | 161 | unknown | PreloadFieldModels @ 123 (28) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/FieldModels.h](../../src/assets/models/FieldModels.h) | 21 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/ModelIndex.cpp](../../src/assets/models/ModelIndex.cpp) | 269 | unknown | ConvertLegacy @ 194 (34) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/ModelIndex.h](../../src/assets/models/ModelIndex.h) | 20 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/ModelMetadata.h](../../src/assets/models/ModelMetadata.h) | 113 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/ModelPreload.cpp](../../src/assets/models/ModelPreload.cpp) | 413 | unknown | LoadOftenFullPattern @ 99 (76) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/assets/models/PatternCache.cpp](../../src/assets/models/PatternCache.cpp) | 504 | unknown | BuildCharacter @ 330 (85) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/models/PatternCache.h](../../src/assets/models/PatternCache.h) | 61 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/textures/BlockCompression.cpp](../../src/assets/textures/BlockCompression.cpp) | 273 | unknown | DecompressBlocks @ 238 (34) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/textures/BlockCompression.h](../../src/assets/textures/BlockCompression.h) | 37 | unknown | BlockLevelBytes @ 21 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/textures/CompressedTextureFile.cpp](../../src/assets/textures/CompressedTextureFile.cpp) | 183 | unknown | WriteCompressedTexture @ 86 (48) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/textures/CompressedTextureFile.h](../../src/assets/textures/CompressedTextureFile.h) | 45 | unknown | Bytes @ 29 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/textures/ImageDecode.cpp](../../src/assets/textures/ImageDecode.cpp) | 334 | unknown | DecodeBmp @ 74 (124) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/assets/textures/ImageDecode.h](../../src/assets/textures/ImageDecode.h) | 42 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/compat/render/GameFilterEffect.cpp](../../src/compat/render/GameFilterEffect.cpp) | 57 | unknown | SetFilterEffect @ 33 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/compat/render/GameFilterEffect.h](../../src/compat/render/GameFilterEffect.h) | 18 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/AngleTables.cpp](../../src/core/AngleTables.cpp) | 69 | unknown | initSinCos @ 45 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/AngleTables.h](../../src/core/AngleTables.h) | 48 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/CpuDetect.h](../../src/core/CpuDetect.h) | 16 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/CpuDetectArm64.cpp](../../src/core/CpuDetectArm64.cpp) | 17 | unknown | DetectArchitecture @ 9 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/CpuDetectNone.cpp](../../src/core/CpuDetectNone.cpp) | 15 | unknown | DetectArchitecture @ 9 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/CpuDetectX86.cpp](../../src/core/CpuDetectX86.cpp) | 66 | unknown | DetectArchitecture @ 15 (51) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/CpuFeatures.cpp](../../src/core/CpuFeatures.cpp) | 89 | unknown | SimdBackendName @ 55 (13) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/core/CpuFeatures.h](../../src/core/CpuFeatures.h) | 55 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/core/CpuIdGnu.cpp](../../src/core/CpuIdGnu.cpp) | 23 | unknown | CpuIdQuery @ 7 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/CpuIdMsvc.cpp](../../src/core/CpuIdMsvc.cpp) | 16 | unknown | CpuIdQuery @ 7 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/diagnostics/GameLog.cpp](../../src/core/diagnostics/GameLog.cpp) | 68 | unknown | Utils_Log @ 19 (39) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/diagnostics/GameLog.h](../../src/core/diagnostics/GameLog.h) | 20 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/diagnostics/Log.cpp](../../src/core/diagnostics/Log.cpp) | 101 | unknown | Log::output @ 72 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/diagnostics/Log.h](../../src/core/diagnostics/Log.h) | 14 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/GameMath.cpp](../../src/core/GameMath.cpp) | 1452 | unknown | PointInTri @ 809 (131) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/core/GameMath.h](../../src/core/GameMath.h) | 163 | unknown | SaturateShort @ 118 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/GameUnits.h](../../src/core/GameUnits.h) | 76 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/jobs/JobSystem.cpp](../../src/core/jobs/JobSystem.cpp) | 250 | unknown | JobSystem::ParallelFor @ 219 (31) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/jobs/JobSystem.h](../../src/core/jobs/JobSystem.h) | 69 | unknown | JobHandle @ 30 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/Random.cpp](../../src/core/Random.cpp) | 27 | unknown | Below @ 16 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/Random.h](../../src/core/Random.h) | 11 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdBackend.h](../../src/core/simd/SimdBackend.h) | 51 | unknown | LowestBit @ 24 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdBackendsArm64.cpp](../../src/core/simd/SimdBackendsArm64.cpp) | 11 | unknown | CompiledBackends @ 5 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdBackendsNone.cpp](../../src/core/simd/SimdBackendsNone.cpp) | 11 | unknown | CompiledBackends @ 6 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdBackendsX86.cpp](../../src/core/simd/SimdBackendsX86.cpp) | 11 | unknown | CompiledBackends @ 5 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdKernels.cpp](../../src/core/simd/SimdKernels.cpp) | 50 | unknown | Build @ 10 (26) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdKernels.h](../../src/core/simd/SimdKernels.h) | 86 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdKernelsAvx2.cpp](../../src/core/simd/SimdKernelsAvx2.cpp) | 382 | unknown | ConvertTextRow @ 246 (43) | 0 / 214 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdKernelsAvx512.cpp](../../src/core/simd/SimdKernelsAvx512.cpp) | 360 | unknown | BoneBoxesBounds @ 180 (51) | 0 / 217 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdKernelsNeon.cpp](../../src/core/simd/SimdKernelsNeon.cpp) | 393 | unknown | ConvertTextRow @ 272 (45) | 0 / 36 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdKernelsSse2.cpp](../../src/core/simd/SimdKernelsSse2.cpp) | 250 | unknown | ConvertTextRow @ 166 (44) | 0 / 138 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdKernelsSse41.cpp](../../src/core/simd/SimdKernelsSse41.cpp) | 78 | unknown | BgraToRgba @ 47 (21) | 0 / 43 / 0 | manter-ate-evidencia |
| [src/core/simd/SimdScalar.cpp](../../src/core/simd/SimdScalar.cpp) | 247 | unknown | BoneBoxBounds @ 98 (23) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/text/BoundedText.h](../../src/core/text/BoundedText.h) | 40 | unknown | CopyBounded @ 17 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/text/NameCharacters.h](../../src/core/text/NameCharacters.h) | 15 | unknown | FirstInvalidNameCharacter @ 5 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/text/ScriptTokens.cpp](../../src/core/text/ScriptTokens.cpp) | 43 | unknown | GetWord @ 3 (20) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/text/ScriptTokens.h](../../src/core/text/ScriptTokens.h) | 7 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/core/text/STRCLASS.CPP](../../src/core/text/STRCLASS.CPP) | 919 | unknown | CStrClass::Format @ 591 (196) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/core/text/STRCLASS.H](../../src/core/text/STRCLASS.H) | 161 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorAnimation.cpp](../../src/game/actors/ActorAnimation.cpp) | 507 | unknown | smCHAR::SetMotionFromCode @ 301 (190) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorAppearance.cpp](../../src/game/actors/ActorAppearance.cpp) | 515 | unknown | ChangeModelSkin @ 199 (116) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/game/actors/ActorEquipment.cpp](../../src/game/actors/ActorEquipment.cpp) | 333 | unknown | smCHAR::SetTool @ 159 (174) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorGameplayState.h](../../src/game/actors/ActorGameplayState.h) | 33 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorInternalState.h](../../src/game/actors/ActorInternalState.h) | 23 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorLifecycle.cpp](../../src/game/actors/ActorLifecycle.cpp) | 377 | unknown | smCHAR::Init @ 62 (281) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorLoading.cpp](../../src/game/actors/ActorLoading.cpp) | 326 | unknown | smLoaderThreadProc @ 140 (97) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorLoadingState.h](../../src/game/actors/ActorLoadingState.h) | 31 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorModelCatalog.cpp](../../src/game/actors/ActorModelCatalog.cpp) | 1731 | unknown | GetJobFaceTable @ 1372 (18) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/game/actors/ActorMovement.cpp](../../src/game/actors/ActorMovement.cpp) | 345 | unknown | smCHAR::MoveAngle2 @ 130 (183) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/ActorSlots.h](../../src/game/actors/ActorSlots.h) | 196 | unknown | Mark @ 89 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/AnimationItems.cpp](../../src/game/actors/AnimationItems.cpp) | 197 | unknown | WeaponIndices @ 95 (38) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/AnimationItems.h](../../src/game/actors/AnimationItems.h) | 28 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/character.cpp](../../src/game/actors/character.cpp) | 3541 | unknown | smCHAR::Main @ 417 (2961) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/actors/character.h](../../src/game/actors/character.h) | 864 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/pets/LowLevelPetSystem.cpp](../../src/game/actors/pets/LowLevelPetSystem.cpp) | 1027 | unknown | HoLowLevelPet::OnEvent @ 139 (551) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/actors/pets/LowLevelPetSystem.h](../../src/game/actors/pets/LowLevelPetSystem.h) | 176 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/pets/PCBangPetSystem.cpp](../../src/game/actors/pets/PCBangPetSystem.cpp) | 971 | unknown | HoPCBangPet::OnEvent @ 149 (462) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/actors/pets/PCBangPetSystem.h](../../src/game/actors/pets/PCBangPetSystem.h) | 199 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/playmodel.h](../../src/game/actors/playmodel.h) | 33 | unknown | JobTierFaceRow @ 10 (4) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/game/actors/progression/Experience.cpp](../../src/game/actors/progression/Experience.cpp) | 398 | unknown | DeadPlayerExp @ 293 (52) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/progression/Experience.h](../../src/game/actors/progression/Experience.h) | 61 | unknown | Percent @ 39 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/progression/LevelTable.h](../../src/game/actors/progression/LevelTable.h) | 181 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/RemotePlayback.cpp](../../src/game/actors/RemotePlayback.cpp) | 49 | unknown | RemotePlaybackPace::Entries @ 28 (16) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/RemotePlayback.h](../../src/game/actors/RemotePlayback.h) | 42 | unknown | Margin @ 35 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/sinCharStatus.cpp](../../src/game/actors/sinCharStatus.cpp) | 1360 | unknown | cCHARSTATUS::Main @ 344 (96) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/sinCharStatus.h](../../src/game/actors/sinCharStatus.h) | 120 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/actors/sinMonster.h](../../src/game/actors/sinMonster.h) | 24 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/combat/ActorAttack.cpp](../../src/game/combat/ActorAttack.cpp) | 959 | unknown | smCHAR::PlayAttack @ 351 (553) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/combat/ActorAttackEvents.cpp](../../src/game/combat/ActorAttackEvents.cpp) | 1169 | unknown | smCHAR::EventAttack @ 49 (1120) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/combat/ActorAttackMessages.cpp](../../src/game/combat/ActorAttackMessages.cpp) | 648 | unknown | smCHAR::SendTransAttack @ 85 (518) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/combat/CombatRules.h](../../src/game/combat/CombatRules.h) | 53 | unknown | WeaponCanCritical @ 17 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/combat/Damage.cpp](../../src/game/combat/Damage.cpp) | 1159 | unknown | dm_SendTransDamage @ 233 (147) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/game/combat/damage.h](../../src/game/combat/damage.h) | 54 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/economy/Fees.h](../../src/game/economy/Fees.h) | 90 | unknown | ForceOrbFee @ 42 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Accessories.cpp](../../src/game/items/catalog/Accessories.cpp) | 302 | unknown | Accessories @ 298 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Accessories.h](../../src/game/items/catalog/Accessories.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Armors.cpp](../../src/game/items/catalog/Armors.cpp) | 103 | unknown | Armors @ 99 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Armors.h](../../src/game/items/catalog/Armors.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Consumables.cpp](../../src/game/items/catalog/Consumables.cpp) | 140 | unknown | Consumables @ 136 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Consumables.h](../../src/game/items/catalog/Consumables.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Crafting.cpp](../../src/game/items/catalog/Crafting.cpp) | 55 | unknown | Crafting @ 51 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Crafting.h](../../src/game/items/catalog/Crafting.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Currency.cpp](../../src/game/items/catalog/Currency.cpp) | 24 | unknown | Currency @ 20 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Currency.h](../../src/game/items/catalog/Currency.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Equipment.cpp](../../src/game/items/catalog/Equipment.cpp) | 143 | unknown | Equipment @ 139 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Equipment.h](../../src/game/items/catalog/Equipment.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/ItemCategory.h](../../src/game/items/catalog/ItemCategory.h) | 15 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Robes.cpp](../../src/game/items/catalog/Robes.cpp) | 89 | unknown | Robes @ 85 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Robes.h](../../src/game/items/catalog/Robes.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/SpecialItems.cpp](../../src/game/items/catalog/SpecialItems.cpp) | 508 | unknown | SpecialItems @ 504 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/SpecialItems.h](../../src/game/items/catalog/SpecialItems.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Weapons.cpp](../../src/game/items/catalog/Weapons.cpp) | 495 | unknown | Weapons @ 491 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/catalog/Weapons.h](../../src/game/items/catalog/Weapons.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/HaPremiumItem.cpp](../../src/game/items/HaPremiumItem.cpp) | 1877 | unknown | cHaPremiumItem::UsePremiumItem @ 665 (679) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/items/HaPremiumItem.h](../../src/game/items/HaPremiumItem.h) | 165 | unknown | SetThirdEyesTime @ 135 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/ItemConstants.h](../../src/game/items/ItemConstants.h) | 392 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/ItemController.h](../../src/game/items/ItemController.h) | 91 | unknown | SetTooltipDisplay @ 32 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/ItemForm.h](../../src/game/items/ItemForm.h) | 129 | unknown | rsGetRefromItemCode2 @ 41 (61) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/ItemForm2.h](../../src/game/items/ItemForm2.h) | 124 | unknown | rsGetRefromItemCode2 @ 37 (60) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/ItemTable.cpp](../../src/game/items/ItemTable.cpp) | 138 | unknown | InitializeItemTable @ 66 (28) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/ItemTable.h](../../src/game/items/ItemTable.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/ItemTypes.h](../../src/game/items/ItemTypes.h) | 247 | unknown | ClearItemImages @ 216 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/sinCraftItem_Client.h](../../src/game/items/sinCraftItem_Client.h) | 27 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/sinCraftItem_Server.h](../../src/game/items/sinCraftItem_Server.h) | 27 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/sinInvenTory.cpp](../../src/game/items/sinInvenTory.cpp) | 10918 | unknown | cINVENTORY::SetItemToChar @ 5247 (1338) | 0 / 0 / 1 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/items/sinInvenTory.h](../../src/game/items/sinInvenTory.h) | 605 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/sinItem.cpp](../../src/game/items/sinItem.cpp) | 356 | unknown | cITEM::Init @ 67 (80) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/game/items/sinItem.h](../../src/game/items/sinItem.h) | 55 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/sinMakeItem.h](../../src/game/items/sinMakeItem.h) | 10 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/sinShop.cpp](../../src/game/items/sinShop.cpp) | 2644 | unknown | cSHOP::Draw @ 415 (386) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/items/sinShop.h](../../src/game/items/sinShop.h) | 313 | unknown | HasPendingPotionSale @ 198 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/tooltip/ItemTooltip.cpp](../../src/game/items/tooltip/ItemTooltip.cpp) | 1613 | unknown | cITEM::ShowItemInfo @ 8 (1578) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/items/tooltip/ItemTooltipRender.cpp](../../src/game/items/tooltip/ItemTooltipRender.cpp) | 404 | unknown | cITEM::DrawItemText @ 163 (240) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/items/tooltip/ItemTooltipSpecial.cpp](../../src/game/items/tooltip/ItemTooltipSpecial.cpp) | 478 | unknown | cITEM::ShowItemInfo2 @ 6 (471) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/items/WorldItem.cpp](../../src/game/items/WorldItem.cpp) | 243 | unknown | scITEM::Draw @ 162 (82) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/ChangeJob3Quest.h](../../src/game/quests/ChangeJob3Quest.h) | 75 | unknown | Weapon @ 33 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/ChangeJob5Quest.cpp](../../src/game/quests/ChangeJob5Quest.cpp) | 72 | unknown | Restore @ 54 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/ChangeJob5Quest.h](../../src/game/quests/ChangeJob5Quest.h) | 122 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/ChangeJob5QuestClient.cpp](../../src/game/quests/ChangeJob5QuestClient.cpp) | 307 | unknown | ChangeJob5QuestReceive @ 223 (77) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/ChangeJob5QuestClient.h](../../src/game/quests/ChangeJob5QuestClient.h) | 32 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/EliteQuest.cpp](../../src/game/quests/EliteQuest.cpp) | 193 | unknown | Restore @ 178 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/EliteQuest.h](../../src/game/quests/EliteQuest.h) | 183 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/EliteQuestClient.cpp](../../src/game/quests/EliteQuestClient.cpp) | 242 | unknown | EliteQuestReceive @ 193 (37) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/EliteQuestClient.h](../../src/game/quests/EliteQuestClient.h) | 18 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/FuryOfPhantomQuest.h](../../src/game/quests/FuryOfPhantomQuest.h) | 20 | unknown | Weapon @ 12 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/HaQuest.cpp](../../src/game/quests/HaQuest.cpp) | 809 | unknown | cHaQuest::HaCheckQuestElementary @ 110 (88) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/HaQuest.h](../../src/game/quests/HaQuest.h) | 121 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/HaQuestBoard.h](../../src/game/quests/HaQuestBoard.h) | 404 | unknown | SetQuestBoard @ 8 (395) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/sinHaQuest.cpp](../../src/game/quests/sinHaQuest.cpp) | 9 | unknown | sinHaQuest::sinHaQuest @ 3 (3) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/sinHaQuest.h](../../src/game/quests/sinHaQuest.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/sinQuest.cpp](../../src/game/quests/sinQuest.cpp) | 1900 | unknown | CheckChangeJob3QuestItem @ 720 (332) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/quests/sinQuest.h](../../src/game/quests/sinQuest.h) | 302 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/AnimationSkillCatalog.cpp](../../src/game/skills/AnimationSkillCatalog.cpp) | 370 | unknown | IsImportedCatalog @ 312 (26) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/AnimationSkillCatalog.h](../../src/game/skills/AnimationSkillCatalog.h) | 14 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/CompanionSkills.cpp](../../src/game/skills/CompanionSkills.cpp) | 169 | unknown | FindNearMonster @ 25 (47) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/CompanionSkills.h](../../src/game/skills/CompanionSkills.h) | 76 | unknown | AdvanceReturn @ 42 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/monsters/MonsterSkillExecution.cpp](../../src/game/skills/monsters/MonsterSkillExecution.cpp) | 1130 | unknown | smCHAR::EventSkill_Monster @ 231 (899) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/skills/morion/atalanta/AtalantaSkills.cpp](../../src/game/skills/morion/atalanta/AtalantaSkills.cpp) | 149 | unknown | F_T_Of_Valhalla @ 66 (13) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/atalanta/AtalantaSkills.h](../../src/game/skills/morion/atalanta/AtalantaSkills.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/knight/KnightSkills.cpp](../../src/game/skills/morion/knight/KnightSkills.cpp) | 148 | unknown | F_Holy_Valor @ 33 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/knight/KnightSkills.h](../../src/game/skills/morion/knight/KnightSkills.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/magician/MagicianSkills.cpp](../../src/game/skills/morion/magician/MagicianSkills.cpp) | 178 | unknown | F_Agony @ 4 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/magician/MagicianSkills.h](../../src/game/skills/morion/magician/MagicianSkills.h) | 23 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/MorionSkills.h](../../src/game/skills/morion/MorionSkills.h) | 35 | unknown | VisTenusRefused @ 25 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/priestess/PriestessSkills.cpp](../../src/game/skills/morion/priestess/PriestessSkills.cpp) | 137 | unknown | F_Virtual_Life @ 75 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/priestess/PriestessSkills.h](../../src/game/skills/morion/priestess/PriestessSkills.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/shaman/ShamanSkills.cpp](../../src/game/skills/morion/shaman/ShamanSkills.cpp) | 466 | unknown | EventShamanSkill @ 348 (76) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/morion/shaman/ShamanSkills.h](../../src/game/skills/morion/shaman/ShamanSkills.h) | 42 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/ActorSkillActivation.cpp](../../src/game/skills/shared/ActorSkillActivation.cpp) | 719 | unknown | smCHAR::BeginSkill @ 80 (600) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/skills/shared/ActorSkillEvents.cpp](../../src/game/skills/shared/ActorSkillEvents.cpp) | 1811 | unknown | smCHAR::EventSkill @ 48 (1763) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/skills/shared/ClassSkillTable.h](../../src/game/skills/shared/ClassSkillTable.h) | 34 | unknown | FindByCode @ 20 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/ContinuousSkills.cpp](../../src/game/skills/shared/ContinuousSkills.cpp) | 375 | unknown | sinCheckSkillUseOk @ 142 (100) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/SkillUseState.cpp](../../src/game/skills/shared/SkillUseState.cpp) | 315 | unknown | CheckContinueSkill @ 121 (151) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/SkillUseState.h](../../src/game/skills/shared/SkillUseState.h) | 9 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/TierFiveSkills.cpp](../../src/game/skills/shared/TierFiveSkills.cpp) | 844 | unknown | EventTierFiveSkill @ 489 (315) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/shared/TierFiveSkills.h](../../src/game/skills/shared/TierFiveSkills.h) | 20 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/sinSkill.cpp](../../src/game/skills/sinSkill.cpp) | 5688 | unknown | cSKILL::ShowSkillInfo @ 2083 (2343) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/skills/sinSkill.h](../../src/game/skills/sinSkill.h) | 408 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/sinSkill_Info.h](../../src/game/skills/sinSkill_Info.h) | 6 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/sinTable.h](../../src/game/skills/sinTable.h) | 48 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/SkillCodes.h](../../src/game/skills/SkillCodes.h) | 547 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/SkillPlays.h](../../src/game/skills/SkillPlays.h) | 216 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/SkillSlots.h](../../src/game/skills/SkillSlots.h) | 35 | unknown | IsEliteSkillSlot @ 20 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/SkillSub.cpp](../../src/game/skills/SkillSub.cpp) | 3593 | unknown | PlaySkillAttack @ 1303 (1971) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/skills/SkillSub.h](../../src/game/skills/SkillSub.h) | 19 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/SkillTable.h](../../src/game/skills/SkillTable.h) | 1388 | unknown | SkillRowIndex @ 1344 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/SpellDamage.h](../../src/game/skills/SpellDamage.h) | 10 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/archer/ArcherSkills.cpp](../../src/game/skills/tempskron/archer/ArcherSkills.cpp) | 421 | unknown | F_Scout_Hawk @ 6 (57) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/archer/ArcherSkills.h](../../src/game/skills/tempskron/archer/ArcherSkills.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/assassin/AssassinSkills.cpp](../../src/game/skills/tempskron/assassin/AssassinSkills.cpp) | 396 | unknown | EventAssassinSkill @ 292 (74) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/assassin/AssassinSkills.h](../../src/game/skills/tempskron/assassin/AssassinSkills.h) | 45 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/fighter/FighterSkills.cpp](../../src/game/skills/tempskron/fighter/FighterSkills.cpp) | 449 | unknown | F_Raving @ 22 (60) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/fighter/FighterSkills.h](../../src/game/skills/tempskron/fighter/FighterSkills.h) | 25 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/martialartist/MartialArtistSkills.cpp](../../src/game/skills/tempskron/martialartist/MartialArtistSkills.cpp) | 477 | unknown | EventMartialArtistSkill @ 371 (70) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/martialartist/MartialArtistSkills.h](../../src/game/skills/tempskron/martialartist/MartialArtistSkills.h) | 43 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/mechanician/MechanicianSkills.cpp](../../src/game/skills/tempskron/mechanician/MechanicianSkills.cpp) | 526 | unknown | F_Physical_Absorption @ 123 (64) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/mechanician/MechanicianSkills.h](../../src/game/skills/tempskron/mechanician/MechanicianSkills.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/pikeman/PikemanSkills.cpp](../../src/game/skills/tempskron/pikeman/PikemanSkills.cpp) | 423 | unknown | F_Jumping_Crash @ 119 (55) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/pikeman/PikemanSkills.h](../../src/game/skills/tempskron/pikeman/PikemanSkills.h) | 22 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/skills/tempskron/TempskronSkills.h](../../src/game/skills/tempskron/TempskronSkills.h) | 38 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/ActorClan.cpp](../../src/game/social/clan/ActorClan.cpp) | 76 | unknown | UpdateCastleMasterClan @ 48 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/BMPsmooth.cpp](../../src/game/social/clan/BMPsmooth.cpp) | 194 | unknown | bmpSAVE @ 93 (102) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/BMPsmooth.h](../../src/game/social/clan/BMPsmooth.h) | 9 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_chatlist.cpp](../../src/game/social/clan/cE_chatlist.cpp) | 1878 | unknown | CLANEntity_chatting::Main @ 337 (517) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_chatlist.h](../../src/game/social/clan/cE_chatlist.h) | 177 | unknown | SetBoxDraw @ 110 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_chip.cpp](../../src/game/social/clan/cE_chip.cpp) | 6351 | unknown | CLANEntity_chip::Main @ 62 (3471) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/clan/cE_chip.h](../../src/game/social/clan/cE_chip.h) | 74 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_CJoin.cpp](../../src/game/social/clan/cE_CJoin.cpp) | 849 | unknown | CLANEntity_JOIN::Main @ 50 (486) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_CJoin.h](../../src/game/social/clan/cE_CJoin.h) | 52 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_Cmake.cpp](../../src/game/social/clan/cE_Cmake.cpp) | 1728 | unknown | CLANEntity_make::Main @ 59 (994) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_Cmake.h](../../src/game/social/clan/cE_Cmake.h) | 43 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_CViewClanInfo.cpp](../../src/game/social/clan/cE_CViewClanInfo.cpp) | 1136 | unknown | CViewClanInfo::SearchClan @ 378 (192) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_CViewClanInfo.h](../../src/game/social/clan/cE_CViewClanInfo.h) | 121 | unknown | GetFlag @ 59 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_deletecha.cpp](../../src/game/social/clan/cE_deletecha.cpp) | 700 | unknown | CLANEntity_deletecha::Main @ 57 (451) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/social/clan/cE_deletecha.h](../../src/game/social/clan/cE_deletecha.h) | 65 | unknown | GetHowDeleteChaFlag @ 39 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_isclanmember.cpp](../../src/game/social/clan/cE_isclanmember.cpp) | 318 | unknown | CLANEntity_IsClanMember::Main @ 55 (241) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_isclanmember.h](../../src/game/social/clan/cE_isclanmember.h) | 41 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_Notice.cpp](../../src/game/social/clan/cE_Notice.cpp) | 664 | unknown | CLANEntity_Notice::Main @ 52 (207) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_Notice.h](../../src/game/social/clan/cE_Notice.h) | 63 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_nouser.cpp](../../src/game/social/clan/cE_nouser.cpp) | 386 | unknown | CLANEntity_nouser::menuInit @ 67 (315) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_nouser.h](../../src/game/social/clan/cE_nouser.h) | 40 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_report.cpp](../../src/game/social/clan/cE_report.cpp) | 161 | unknown | CLANEntity_report::Main @ 46 (48) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_report.h](../../src/game/social/clan/cE_report.h) | 52 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_Updatecldata.cpp](../../src/game/social/clan/cE_Updatecldata.cpp) | 66 | unknown | g_UpdateCldata_Close @ 49 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_Updatecldata.h](../../src/game/social/clan/cE_Updatecldata.h) | 21 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/cE_user.cpp](../../src/game/social/clan/cE_user.cpp) | 2810 | unknown | CLANEntity_user::Main @ 57 (1616) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/clan/cE_user.h](../../src/game/social/clan/cE_user.h) | 55 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/clan_Enti.cpp](../../src/game/social/clan/clan_Enti.cpp) | 3089 | unknown | CLANEntity::Main @ 129 (1077) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/clan/clan_Enti.h](../../src/game/social/clan/clan_Enti.h) | 180 | unknown | setParent @ 27 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/GuideHelp.cpp](../../src/game/social/clan/GuideHelp.cpp) | 2071 | unknown | CGuideHelp::Main @ 151 (427) | 0 / 0 / 2 | candidato-a-extracao |
| [src/game/social/clan/GuideHelp.h](../../src/game/social/clan/GuideHelp.h) | 138 | unknown | GetHelpN @ 72 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/Help.cpp](../../src/game/social/clan/Help.cpp) | 1391 | unknown | CHelp::dsDrawTexImageFloat @ 973 (193) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/game/social/clan/Help.h](../../src/game/social/clan/Help.h) | 102 | unknown | GetHelpN @ 43 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/services/auth.cpp](../../src/game/social/clan/services/auth.cpp) | 4528 | unknown | WebDB_Thread::AUTH_proc_Updatcldata_Result @ 2872 (96) | 0 / 0 / 1 | candidato-a-extracao |
| [src/game/social/clan/services/auth.h](../../src/game/social/clan/services/auth.h) | 368 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/services/isaocheck.cpp](../../src/game/social/clan/services/isaocheck.cpp) | 3791 | unknown | ISAOCHECK::read_ClanImage @ 3158 (119) | 0 / 0 / 4 | candidato-a-extracao |
| [src/game/social/clan/services/isaocheck.h](../../src/game/social/clan/services/isaocheck.h) | 196 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/tjclan.cpp](../../src/game/social/clan/tjclan.cpp) | 3182 | unknown | CLAN_MENU::Draw @ 1576 (412) | 0 / 0 / 1 | candidato-a-extracao |
| [src/game/social/clan/tjclan.h](../../src/game/social/clan/tjclan.h) | 1268 | unknown | setReturnValue @ 419 (3) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/tjclanDEF.h](../../src/game/social/clan/tjclanDEF.h) | 19 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/tjScroll.cpp](../../src/game/social/clan/tjScroll.cpp) | 155 | unknown | TJBscrollWheel @ 23 (20) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/clan/tjScroll.h](../../src/game/social/clan/tjScroll.h) | 44 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/social/trade/sinTrade.cpp](../../src/game/social/trade/sinTrade.cpp) | 8676 | unknown | cTRADE::LButtonDown @ 1236 (887) | 0 / 0 / 3 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/social/trade/sinTrade.h](../../src/game/social/trade/sinTrade.h) | 624 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/action/ActionGame.cpp](../../src/game/world/action/ActionGame.cpp) | 436 | unknown | ActionGameMain @ 59 (236) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/action/ActionGame.h](../../src/game/world/action/ActionGame.h) | 6 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/events/sinEvent.cpp](../../src/game/world/events/sinEvent.cpp) | 71 | unknown | sinSendEventItem @ 30 (41) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/events/sinEvent.h](../../src/game/world/events/sinEvent.h) | 23 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/events/sinSOD2.cpp](../../src/game/world/events/sinSOD2.cpp) | 2560 | unknown | cHASIEGE::DrawText @ 2205 (309) | 0 / 0 / 0 | candidato-a-extracao |
| [src/game/world/events/sinSOD2.h](../../src/game/world/events/sinSOD2.h) | 301 | unknown | cSINSIEGE @ 60 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/field.cpp](../../src/game/world/field.cpp) | 1100 | unknown | InitField @ 555 (135) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/field.h](../../src/game/world/field.h) | 266 | unknown | IsSnowSky @ 86 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/FieldLevelTable.h](../../src/game/world/FieldLevelTable.h) | 55 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/fields/AncientW.cpp](../../src/game/world/fields/AncientW.cpp) | 33 | unknown | ConfigureAncientW @ 5 (28) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/AncientW.h](../../src/game/world/fields/AncientW.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Boss.cpp](../../src/game/world/fields/Boss.cpp) | 28 | unknown | ConfigureBoss @ 5 (23) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Boss.h](../../src/game/world/fields/Boss.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Castle.cpp](../../src/game/world/fields/Castle.cpp) | 39 | unknown | ConfigureCastle @ 5 (34) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Castle.h](../../src/game/world/fields/Castle.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/CrystalNest.cpp](../../src/game/world/fields/CrystalNest.cpp) | 16 | unknown | ConfigureCrystalNest @ 5 (11) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/CrystalNest.h](../../src/game/world/fields/CrystalNest.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dcave.cpp](../../src/game/world/fields/Dcave.cpp) | 41 | unknown | ConfigureDcave @ 5 (36) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dcave.h](../../src/game/world/fields/Dcave.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert1.cpp](../../src/game/world/fields/Desert1.cpp) | 24 | unknown | ConfigureDesert1 @ 5 (19) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert1.h](../../src/game/world/fields/Desert1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert2.cpp](../../src/game/world/fields/Desert2.cpp) | 21 | unknown | ConfigureDesert2 @ 5 (16) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert2.h](../../src/game/world/fields/Desert2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert3.cpp](../../src/game/world/fields/Desert3.cpp) | 29 | unknown | ConfigureDesert3 @ 5 (24) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert3.h](../../src/game/world/fields/Desert3.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert4.cpp](../../src/game/world/fields/Desert4.cpp) | 29 | unknown | ConfigureDesert4 @ 5 (24) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Desert4.h](../../src/game/world/fields/Desert4.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon1.cpp](../../src/game/world/fields/Dungeon1.cpp) | 26 | unknown | ConfigureDungeon1 @ 5 (21) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon1.h](../../src/game/world/fields/Dungeon1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon2.cpp](../../src/game/world/fields/Dungeon2.cpp) | 31 | unknown | ConfigureDungeon2 @ 5 (26) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon2.h](../../src/game/world/fields/Dungeon2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon3.cpp](../../src/game/world/fields/Dungeon3.cpp) | 25 | unknown | ConfigureDungeon3 @ 5 (20) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon3.h](../../src/game/world/fields/Dungeon3.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon4.cpp](../../src/game/world/fields/Dungeon4.cpp) | 92 | unknown | ConfigureDungeon4 @ 5 (87) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon4.h](../../src/game/world/fields/Dungeon4.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon5.cpp](../../src/game/world/fields/Dungeon5.cpp) | 76 | unknown | ConfigureDungeon5 @ 5 (71) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon5.h](../../src/game/world/fields/Dungeon5.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon6.cpp](../../src/game/world/fields/Dungeon6.cpp) | 60 | unknown | ConfigureDungeon6 @ 5 (55) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon6.h](../../src/game/world/fields/Dungeon6.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon7.cpp](../../src/game/world/fields/Dungeon7.cpp) | 28 | unknown | ConfigureDungeon7 @ 5 (23) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon7.h](../../src/game/world/fields/Dungeon7.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon8.cpp](../../src/game/world/fields/Dungeon8.cpp) | 28 | unknown | ConfigureDungeon8 @ 5 (23) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon8.h](../../src/game/world/fields/Dungeon8.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon9.cpp](../../src/game/world/fields/Dungeon9.cpp) | 28 | unknown | ConfigureDungeon9 @ 5 (23) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Dungeon9.h](../../src/game/world/fields/Dungeon9.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/FallGame.cpp](../../src/game/world/fields/FallGame.cpp) | 32 | unknown | ConfigureFallGame @ 5 (27) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/FallGame.h](../../src/game/world/fields/FallGame.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/FieldDefinitionContext.h](../../src/game/world/fields/FieldDefinitionContext.h) | 33 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest1.cpp](../../src/game/world/fields/Forest1.cpp) | 26 | unknown | ConfigureForest1 @ 5 (21) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest1.h](../../src/game/world/fields/Forest1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest2.cpp](../../src/game/world/fields/Forest2.cpp) | 38 | unknown | ConfigureForest2 @ 5 (33) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest2.h](../../src/game/world/fields/Forest2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest3.cpp](../../src/game/world/fields/Forest3.cpp) | 48 | unknown | ConfigureForest3 @ 5 (43) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Forest3.h](../../src/game/world/fields/Forest3.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForestVillage.cpp](../../src/game/world/fields/ForestVillage.cpp) | 31 | unknown | ConfigureForestVillage @ 5 (26) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForestVillage.h](../../src/game/world/fields/ForestVillage.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall1.cpp](../../src/game/world/fields/ForeverFall1.cpp) | 65 | unknown | ConfigureForeverFall1 @ 5 (60) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall1.h](../../src/game/world/fields/ForeverFall1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall2.cpp](../../src/game/world/fields/ForeverFall2.cpp) | 37 | unknown | ConfigureForeverFall2 @ 5 (32) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall2.h](../../src/game/world/fields/ForeverFall2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall3.cpp](../../src/game/world/fields/ForeverFall3.cpp) | 44 | unknown | ConfigureForeverFall3 @ 5 (39) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall3.h](../../src/game/world/fields/ForeverFall3.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall4.cpp](../../src/game/world/fields/ForeverFall4.cpp) | 47 | unknown | ConfigureForeverFall4 @ 5 (42) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/ForeverFall4.h](../../src/game/world/fields/ForeverFall4.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Greedy.cpp](../../src/game/world/fields/Greedy.cpp) | 55 | unknown | ConfigureGreedy @ 5 (50) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Greedy.h](../../src/game/world/fields/Greedy.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/HeartOfFire.cpp](../../src/game/world/fields/HeartOfFire.cpp) | 18 | unknown | ConfigureHeartOfFire @ 5 (13) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/HeartOfFire.h](../../src/game/world/fields/HeartOfFire.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice1.cpp](../../src/game/world/fields/Ice1.cpp) | 36 | unknown | ConfigureIce1 @ 5 (31) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice1.h](../../src/game/world/fields/Ice1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice2.cpp](../../src/game/world/fields/Ice2.cpp) | 28 | unknown | ConfigureIce2 @ 5 (23) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ice2.h](../../src/game/world/fields/Ice2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/IceUra.cpp](../../src/game/world/fields/IceUra.cpp) | 28 | unknown | ConfigureIceUra @ 5 (23) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/IceUra.h](../../src/game/world/fields/IceUra.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron1.cpp](../../src/game/world/fields/Iron1.cpp) | 44 | unknown | ConfigureIron1 @ 5 (39) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron1.h](../../src/game/world/fields/Iron1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron2.cpp](../../src/game/world/fields/Iron2.cpp) | 42 | unknown | ConfigureIron2 @ 5 (37) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Iron2.h](../../src/game/world/fields/Iron2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LandOfNurwn.cpp](../../src/game/world/fields/LandOfNurwn.cpp) | 19 | unknown | ConfigureLandOfNurwn @ 5 (14) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LandOfNurwn.h](../../src/game/world/fields/LandOfNurwn.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostIsland.cpp](../../src/game/world/fields/LostIsland.cpp) | 37 | unknown | ConfigureLostIsland @ 5 (32) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostIsland.h](../../src/game/world/fields/LostIsland.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostTemple.cpp](../../src/game/world/fields/LostTemple.cpp) | 21 | unknown | ConfigureLostTemple @ 5 (16) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/LostTemple.h](../../src/game/world/fields/LostTemple.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Mine1.cpp](../../src/game/world/fields/Mine1.cpp) | 26 | unknown | ConfigureMine1 @ 5 (21) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Mine1.h](../../src/game/world/fields/Mine1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/MorionCave.cpp](../../src/game/world/fields/MorionCave.cpp) | 49 | unknown | ConfigureMorionCave @ 5 (44) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/MorionCave.h](../../src/game/world/fields/MorionCave.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Office.cpp](../../src/game/world/fields/Office.cpp) | 20 | unknown | ConfigureOffice @ 5 (15) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Office.h](../../src/game/world/fields/Office.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Pilai.cpp](../../src/game/world/fields/Pilai.cpp) | 92 | unknown | ConfigurePilai @ 5 (87) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Pilai.h](../../src/game/world/fields/Pilai.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/QuestIV.cpp](../../src/game/world/fields/QuestIV.cpp) | 21 | unknown | ConfigureQuestIV @ 5 (16) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/QuestIV.h](../../src/game/world/fields/QuestIV.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ricarten.cpp](../../src/game/world/fields/Ricarten.cpp) | 53 | unknown | ConfigureRicarten @ 5 (48) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ricarten.h](../../src/game/world/fields/Ricarten.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin1.cpp](../../src/game/world/fields/Ruin1.cpp) | 27 | unknown | ConfigureRuin1 @ 5 (22) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin1.h](../../src/game/world/fields/Ruin1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin2.cpp](../../src/game/world/fields/Ruin2.cpp) | 31 | unknown | ConfigureRuin2 @ 5 (26) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin2.h](../../src/game/world/fields/Ruin2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin3.cpp](../../src/game/world/fields/Ruin3.cpp) | 23 | unknown | ConfigureRuin3 @ 5 (18) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin3.h](../../src/game/world/fields/Ruin3.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin4.cpp](../../src/game/world/fields/Ruin4.cpp) | 22 | unknown | ConfigureRuin4 @ 5 (17) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Ruin4.h](../../src/game/world/fields/Ruin4.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/SeaA.cpp](../../src/game/world/fields/SeaA.cpp) | 32 | unknown | ConfigureSeaA @ 5 (27) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/SeaA.h](../../src/game/world/fields/SeaA.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Slab.cpp](../../src/game/world/fields/Slab.cpp) | 20 | unknown | ConfigureSlab @ 5 (15) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Slab.h](../../src/game/world/fields/Slab.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod1.cpp](../../src/game/world/fields/Sod1.cpp) | 37 | unknown | ConfigureSod1 @ 5 (32) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod1.h](../../src/game/world/fields/Sod1.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod2.cpp](../../src/game/world/fields/Sod2.cpp) | 19 | unknown | ConfigureSod2 @ 5 (14) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Sod2.h](../../src/game/world/fields/Sod2.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Stemple.cpp](../../src/game/world/fields/Stemple.cpp) | 19 | unknown | ConfigureStemple @ 5 (14) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Stemple.h](../../src/game/world/fields/Stemple.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Swamp.cpp](../../src/game/world/fields/Swamp.cpp) | 19 | unknown | ConfigureSwamp @ 5 (14) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/Swamp.h](../../src/game/world/fields/Swamp.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/TempskronCave.cpp](../../src/game/world/fields/TempskronCave.cpp) | 46 | unknown | ConfigureTempskronCave @ 5 (41) | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/fields/TempskronCave.h](../../src/game/world/fields/TempskronCave.h) | 5 | unknown | — | 0 / 0 / 0 | manter-definicao-de-field |
| [src/game/world/GameTime.h](../../src/game/world/GameTime.h) | 53 | unknown | TimeOfDayMinutes @ 22 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/playsub.cpp](../../src/game/world/playsub.cpp) | 3789 | unknown | GetItemAbsorb @ 1612 (388) | 0 / 0 / 1 | candidato-a-extracao + análise dirigida (JSON) |
| [src/game/world/playsub.h](../../src/game/world/playsub.h) | 318 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/sinWarpGate.cpp](../../src/game/world/sinWarpGate.cpp) | 421 | unknown | cSINWARPGATE::LButtonDown @ 212 (87) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/sinWarpGate.h](../../src/game/world/sinWarpGate.h) | 84 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/Stage.cpp](../../src/game/world/Stage.cpp) | 1032 | unknown | Stage::CheckNextMove @ 458 (146) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/Stage.h](../../src/game/world/Stage.h) | 106 | unknown | Ready @ 32 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/StageObjects.cpp](../../src/game/world/StageObjects.cpp) | 114 | unknown | StageObject::StageObject @ 17 (28) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/StageObjects.h](../../src/game/world/StageObjects.h) | 60 | unknown | Model @ 24 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/WeatherSchedule.cpp](../../src/game/world/WeatherSchedule.cpp) | 87 | unknown | WeatherAt @ 51 (36) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/game/world/WeatherSchedule.h](../../src/game/world/WeatherSchedule.h) | 52 | unknown | Raining @ 47 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_HoTextFile.h](../../src/Language/English/e_HoTextFile.h) | 63 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_JobCode.h](../../src/Language/English/e_JobCode.h) | 70 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_PartyMsg.h](../../src/Language/English/e_PartyMsg.h) | 6 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_QuestMsg.h](../../src/Language/English/e_QuestMsg.h) | 111 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_ServerMsg.h](../../src/Language/English/e_ServerMsg.h) | 304 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_sinCraftItem.h](../../src/Language/English/e_sinCraftItem.h) | 769 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_sinMsg.h](../../src/Language/English/e_sinMsg.h) | 887 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_sinSkill_Info.h](../../src/Language/English/e_sinSkill_Info.h) | 1259 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_TextMessage.h](../../src/Language/English/e_TextMessage.h) | 101 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/English/e_TimeLimit.h](../../src/Language/English/e_TimeLimit.h) | 7 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Language/language.h](../../src/Language/language.h) | 12 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/dispatch/ActorPlayReceive.cpp](../../src/network/dispatch/ActorPlayReceive.cpp) | 776 | unknown | smCHAR::RecvPlayData2 @ 50 (448) | 0 / 0 / 0 | candidato-a-extracao |
| [src/network/dispatch/netplay.cpp](../../src/network/dispatch/netplay.cpp) | 11753 | unknown | ThrowItemToServer @ 5937 (507) | 0 / 0 / 3 | candidato-a-extracao + análise dirigida (JSON) |
| [src/network/dispatch/netplay.h](../../src/network/dispatch/netplay.h) | 482 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/protocol/ActorInfoMessages.cpp](../../src/network/protocol/ActorInfoMessages.cpp) | 377 | unknown | smCHAR::FormSetPlayerInfo @ 51 (245) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/protocol/ActorPlayBuffers.cpp](../../src/network/protocol/ActorPlayBuffers.cpp) | 358 | unknown | smCHAR::MakePlayBuffFromRecvData @ 197 (131) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/protocol/ActorPlaySend.cpp](../../src/network/protocol/ActorPlaySend.cpp) | 844 | unknown | smCHAR::MakeTransPlayData @ 208 (507) | 0 / 0 / 0 | candidato-a-extracao |
| [src/network/protocol/smPacket.h](../../src/network/protocol/smPacket.h) | 2666 | unknown | GetAddExpProtectCode @ 2147 (5) | 0 / 0 / 0 | candidato-a-extracao |
| [src/network/protocol/TranscodeNames.cpp](../../src/network/protocol/TranscodeNames.cpp) | 768 | unknown | GetTranscodeNameByOpcode @ 496 (273) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/protocol/TranscodeNames.h](../../src/network/protocol/TranscodeNames.h) | 5 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/transport/AreaServer.cpp](../../src/network/transport/AreaServer.cpp) | 345 | unknown | AreaServer_ControlThread @ 80 (234) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/transport/AreaServer.h](../../src/network/transport/AreaServer.h) | 11 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/network/transport/smwsock.cpp](../../src/network/transport/smwsock.cpp) | 3126 | unknown | smTransRecvThreadProc @ 411 (290) | 0 / 0 / 2 | candidato-a-extracao + análise dirigida (JSON) |
| [src/network/transport/smwsock.h](../../src/network/transport/smwsock.h) | 306 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/Park/HoMessageBox.cpp](../../src/Park/HoMessageBox.cpp) | 2877 | unknown | HoMessage::DrawCharacterMessage @ 1339 (199) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/Park/HoMessageBox.h](../../src/Park/HoMessageBox.h) | 180 | unknown | SetMessageFrameSelect @ 90 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/persistence/characters/PotionRecordDecode.cpp](../../src/persistence/characters/PotionRecordDecode.cpp) | 131 | unknown | DecodeCompress_ItemPotion @ 58 (74) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/persistence/characters/record.cpp](../../src/persistence/characters/record.cpp) | 5827 | unknown | rsRECORD_DBASE::ResotrRecordData @ 1356 (884) | 0 / 0 / 3 | candidato-a-extracao + análise dirigida (JSON) |
| [src/persistence/characters/record.h](../../src/persistence/characters/record.h) | 408 | unknown | SetSaveTotalExp @ 158 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/persistence/FileWriteQueue.cpp](../../src/persistence/FileWriteQueue.cpp) | 91 | unknown | FileWriteQueue::Run @ 49 (20) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/persistence/FileWriteQueue.h](../../src/persistence/FileWriteQueue.h) | 48 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/AtomicFile.h](../../src/platform/AtomicFile.h) | 19 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/AssetPath.cpp](../../src/platform/common/AssetPath.cpp) | 132 | unknown | smFindFile @ 90 (43) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/Directory.cpp](../../src/platform/common/Directory.cpp) | 34 | unknown | ListDirectoryNames @ 9 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/Http.cpp](../../src/platform/common/Http.cpp) | 103 | unknown | HttpGet @ 65 (38) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/ProfileCache.cpp](../../src/platform/common/ProfileCache.cpp) | 129 | unknown | Parse @ 46 (28) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/common/ServerConsole.cpp](../../src/platform/common/ServerConsole.cpp) | 133 | unknown | ReportServerWorldLoaded @ 71 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/CrashHandler.h](../../src/platform/CrashHandler.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Crypto.h](../../src/platform/Crypto.h) | 14 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Directory.h](../../src/platform/Directory.h) | 11 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/FileSystem.h](../../src/platform/FileSystem.h) | 27 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Http.h](../../src/platform/Http.h) | 29 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/input/Ime.cpp](../../src/platform/input/Ime.cpp) | 385 | unknown | ImeClass::OnButtonChangemode @ 300 (86) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/input/Ime.h](../../src/platform/input/Ime.h) | 72 | unknown | SetHWND @ 40 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Input.h](../../src/platform/Input.h) | 16 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/linux/Crypto.cpp](../../src/platform/linux/Crypto.cpp) | 31 | unknown | DerivePasswordKey @ 15 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Network.h](../../src/platform/Network.h) | 59 | unknown | FormatIPv4 @ 48 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Platform.h](../../src/platform/Platform.h) | 12 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/AtomicFile.cpp](../../src/platform/posix/AtomicFile.cpp) | 143 | unknown | WriteFileAtomically @ 77 (51) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/CrashHandler.cpp](../../src/platform/posix/CrashHandler.cpp) | 92 | unknown | InstallCrashHandler @ 71 (21) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/FileSystem.cpp](../../src/platform/posix/FileSystem.cpp) | 72 | unknown | ResolveCaseInsensitivePath @ 23 (48) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/Network.cpp](../../src/platform/posix/Network.cpp) | 144 | unknown | WaitForSocket @ 63 (45) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/platform/posix/ServerMain.cpp](../../src/platform/posix/ServerMain.cpp) | 65 | unknown | main @ 27 (39) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/posix/System.cpp](../../src/platform/posix/System.cpp) | 68 | unknown | LocalTimeNow @ 14 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/ProfileCache.h](../../src/platform/ProfileCache.h) | 10 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/ClientMain.cpp](../../src/platform/sdl/ClientMain.cpp) | 75 | unknown | QuoteArgument @ 15 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/Dialogs.cpp](../../src/platform/sdl/Dialogs.cpp) | 24 | unknown | MessageBox @ 7 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/Input.cpp](../../src/platform/sdl/Input.cpp) | 79 | unknown | CopyTextComposition @ 62 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/SubsystemLease.h](../../src/platform/sdl/SubsystemLease.h) | 39 | unknown | Reset @ 26 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/sdl/Window.cpp](../../src/platform/sdl/Window.cpp) | 1493 | unknown | EditControlProcedure @ 478 (149) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/security/npkcrypt.h](../../src/platform/security/npkcrypt.h) | 100 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/ServerConsole.h](../../src/platform/ServerConsole.h) | 24 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/settings/smReg.cpp](../../src/platform/settings/smReg.cpp) | 261 | unknown | LoadRegistryFile @ 90 (47) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/settings/smreg.h](../../src/platform/settings/smreg.h) | 11 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/System.h](../../src/platform/System.h) | 28 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Types.h](../../src/platform/Types.h) | 50 | unknown | RuntimePointerKey32 @ 45 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/FileApi.cpp](../../src/platform/win32_compat/FileApi.cpp) | 318 | unknown | FindFirstFile @ 232 (50) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/platform/win32_compat/Handle.h](../../src/platform/win32_compat/Handle.h) | 28 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/Imm.cpp](../../src/platform/win32_compat/Imm.cpp) | 147 | unknown | ImmSetCompositionWindow @ 110 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/imm.h](../../src/platform/win32_compat/imm.h) | 105 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/io.h](../../src/platform/win32_compat/io.h) | 17 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/process.h](../../src/platform/win32_compat/process.h) | 7 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/Profile.cpp](../../src/platform/win32_compat/Profile.cpp) | 254 | unknown | WritePrivateProfileString @ 190 (65) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/tchar.h](../../src/platform/win32_compat/tchar.h) | 44 | unknown | _tcsrev @ 40 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/ThreadApi.cpp](../../src/platform/win32_compat/ThreadApi.cpp) | 366 | unknown | CreateThread @ 192 (42) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/platform/win32_compat/Win32Core.h](../../src/platform/win32_compat/Win32Core.h) | 200 | unknown | lstrcpyn @ 170 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/windows.h](../../src/platform/win32_compat/windows.h) | 894 | unknown | WideCharToMultiByte @ 507 (58) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/platform/win32_compat/Winsock.cpp](../../src/platform/win32_compat/Winsock.cpp) | 319 | unknown | Run @ 111 (54) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/platform/win32_compat/Winsock.h](../../src/platform/win32_compat/Winsock.h) | 95 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/win32_compat/ZMOUSE.H](../../src/platform/win32_compat/ZMOUSE.H) | 8 | unknown | GET_WHEEL_DELTA_WPARAM @ 5 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/Window.h](../../src/platform/Window.h) | 28 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/AtomicFile.cpp](../../src/platform/windows/AtomicFile.cpp) | 125 | unknown | WriteFileAtomically @ 50 (59) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/CrashHandler.cpp](../../src/platform/windows/CrashHandler.cpp) | 58 | unknown | InstallCrashHandler @ 32 (26) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/Crypto.cpp](../../src/platform/windows/Crypto.cpp) | 43 | unknown | DerivePasswordKey @ 15 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/diagnostics/mini_dump.cpp](../../src/platform/windows/diagnostics/mini_dump.cpp) | 118 | unknown | Mini_Dump::WriteMiniDump @ 32 (82) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/diagnostics/mini_dump.h](../../src/platform/windows/diagnostics/mini_dump.h) | 28 | unknown | VGetUserStreamArray @ 17 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/Display.cpp](../../src/platform/windows/Display.cpp) | 17 | unknown | DisplayRefreshRate @ 5 (12) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/FileSystem.cpp](../../src/platform/windows/FileSystem.cpp) | 28 | unknown | EnsureDirectory @ 14 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/LegacyHeaders.h](../../src/platform/windows/LegacyHeaders.h) | 9 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/Network.cpp](../../src/platform/windows/Network.cpp) | 117 | unknown | WaitForSocket @ 47 (34) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/platform/windows/System.cpp](../../src/platform/windows/System.cpp) | 85 | unknown | WaitMessageUntil @ 67 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/actors/ActorEffects.cpp](../../src/presentation/actors/ActorEffects.cpp) | 629 | unknown | smCHAR::DrawMotionBlurTool @ 318 (175) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/actors/ActorInterpolation.cpp](../../src/presentation/actors/ActorInterpolation.cpp) | 159 | unknown | InterpolatedActors::InterpolatedActors @ 119 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/actors/ActorInterpolation.h](../../src/presentation/actors/ActorInterpolation.h) | 57 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/actors/ActorRender.cpp](../../src/presentation/actors/ActorRender.cpp) | 1049 | unknown | smCHAR::Draw @ 450 (420) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/actors/ActorRenderSupport.h](../../src/presentation/actors/ActorRenderSupport.h) | 27 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/audio/effectsnd.cpp](../../src/presentation/audio/effectsnd.cpp) | 1979 | unknown | WeaponPlaySound @ 1537 (187) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/audio/effectsnd.h](../../src/presentation/audio/effectsnd.h) | 763 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/camera/CAutoCamera.cpp](../../src/presentation/camera/CAutoCamera.cpp) | 845 | unknown | CAutoCamera::ReadASE_AutoCamera @ 143 (290) | 0 / 0 / 8 | manter-ate-evidencia |
| [src/presentation/camera/CAutoCamera.h](../../src/presentation/camera/CAutoCamera.h) | 90 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/ActorRef.cpp](../../src/presentation/effects/ActorRef.cpp) | 25 | unknown | ActorRef::Resolve @ 12 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/ActorRef.h](../../src/presentation/effects/ActorRef.h) | 21 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/AssaEffect.cpp](../../src/presentation/effects/AssaEffect.cpp) | 712 | unknown | MoveAssaEffect @ 209 (193) | 0 / 0 / 3 | manter-ate-evidencia |
| [src/presentation/effects/AssaEffect.h](../../src/presentation/effects/AssaEffect.h) | 539 | unknown | Main @ 204 (92) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/effects/AssaParticle.cpp](../../src/presentation/effects/AssaParticle.cpp) | 9555 | unknown | cASSAPARTSHOT::Main @ 233 (362) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/presentation/effects/AssaParticle.h](../../src/presentation/effects/AssaParticle.h) | 1407 | unknown | AssaRayShot @ 34 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/AssaTestParticle.cpp](../../src/presentation/effects/AssaTestParticle.cpp) | 79 | unknown | sinAssaParticleTestKeyDown @ 39 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/AssaTestParticle.h](../../src/presentation/effects/AssaTestParticle.h) | 26 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/AssaUtil.cpp](../../src/presentation/effects/AssaUtil.cpp) | 1010 | unknown | AssaAddFaceWorld @ 557 (165) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/AssaUtil.h](../../src/presentation/effects/AssaUtil.h) | 94 | unknown | AddData @ 59 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectController.cpp](../../src/presentation/effects/controllers/HoEffectController.cpp) | 810 | unknown | HoEffectParticleController::Main @ 621 (62) | 0 / 0 / 7 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectController.h](../../src/presentation/effects/controllers/HoEffectController.h) | 531 | unknown | GetPos @ 356 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectEvent.h](../../src/presentation/effects/controllers/HoEffectEvent.h) | 101 | unknown | SetFadeNextEvent @ 62 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectMain.cpp](../../src/presentation/effects/controllers/HoEffectMain.cpp) | 567 | unknown | HoEffectMain::LuaBegin @ 101 (47) | 0 / 0 / 5 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectMain.h](../../src/presentation/effects/controllers/HoEffectMain.h) | 95 | unknown | ScriptText @ 37 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectManager.cpp](../../src/presentation/effects/controllers/HoEffectManager.cpp) | 1400 | unknown | HoEffectType_MusPel::OnEvent @ 673 (191) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectManager.h](../../src/presentation/effects/controllers/HoEffectManager.h) | 409 | unknown | HoEffectType_MusPel @ 338 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectModel.cpp](../../src/presentation/effects/controllers/HoEffectModel.cpp) | 285 | unknown | HoEffectTextureModel::UpdateView @ 132 (41) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectModel.h](../../src/presentation/effects/controllers/HoEffectModel.h) | 201 | unknown | HoEffectTextureNameProperty @ 36 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectResMgr.cpp](../../src/presentation/effects/controllers/HoEffectResMgr.cpp) | 151 | unknown | HoEffectResManager::GetResMesh @ 58 (58) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectResMgr.h](../../src/presentation/effects/controllers/HoEffectResMgr.h) | 107 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectUtil.cpp](../../src/presentation/effects/controllers/HoEffectUtil.cpp) | 50 | unknown | RandomNumber @ 37 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectUtil.h](../../src/presentation/effects/controllers/HoEffectUtil.h) | 54 | unknown | HoEffectMinMax @ 25 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectView.cpp](../../src/presentation/effects/controllers/HoEffectView.cpp) | 622 | unknown | UpdateCreateMesh @ 249 (161) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoEffectView.h](../../src/presentation/effects/controllers/HoEffectView.h) | 129 | unknown | SBillboardRenderInfo @ 72 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoNewEffectFunction.cpp](../../src/presentation/effects/controllers/HoNewEffectFunction.cpp) | 910 | unknown | SkillMetalionImpulsionHit @ 13 (115) | 0 / 0 / 39 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoNewEffectFunction.h](../../src/presentation/effects/controllers/HoNewEffectFunction.h) | 69 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/controllers/HoNewEffectHeader.h](../../src/presentation/effects/controllers/HoNewEffectHeader.h) | 6 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/EffectRandom.cpp](../../src/presentation/effects/EffectRandom.cpp) | 42 | unknown | EffectRandom @ 20 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/EffectRandom.h](../../src/presentation/effects/EffectRandom.h) | 17 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/EffectResourceFiles.cpp](../../src/presentation/effects/EffectResourceFiles.cpp) | 32 | unknown | ExistAseFile @ 9 (24) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/EffectResourceFiles.h](../../src/presentation/effects/EffectResourceFiles.h) | 4 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/hoAssaParticleEffect.cpp](../../src/presentation/effects/hoAssaParticleEffect.cpp) | 6246 | unknown | ParkKelvezuSkill1 @ 4835 (126) | 0 / 0 / 173 | candidato-a-extracao + análise dirigida (JSON) |
| [src/presentation/effects/hoAssaParticleEffect.h](../../src/presentation/effects/hoAssaParticleEffect.h) | 452 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoEffect.cpp](../../src/presentation/effects/HoEffect.cpp) | 13036 | unknown | HoEffectMgr::StartSkill @ 4263 (1861) | 0 / 0 / 255 | candidato-a-extracao + análise dirigida (JSON) |
| [src/presentation/effects/HoEffect.h](../../src/presentation/effects/HoEffect.h) | 943 | unknown | SetPhysics @ 234 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoLogic.cpp](../../src/presentation/effects/HoLogic.cpp) | 2856 | unknown | HoEffectShield::CreatePathFace @ 859 (332) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/effects/HoLogic.h](../../src/presentation/effects/HoLogic.h) | 328 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoMinMax.cpp](../../src/presentation/effects/HoMinMax.cpp) | 49 | unknown | RandomNumber @ 36 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoMinMax.h](../../src/presentation/effects/HoMinMax.h) | 118 | unknown | RemoveQuotes @ 20 (12) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoNewParticle.cpp](../../src/presentation/effects/HoNewParticle.cpp) | 3246 | unknown | HoNewParticleEmitter::ProcessEventSequenceBlock @ 1453 (277) | 0 / 0 / 22 | candidato-a-extracao |
| [src/presentation/effects/HoNewParticle.h](../../src/presentation/effects/HoNewParticle.h) | 1624 | unknown | Main @ 543 (119) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/presentation/effects/HoNewParticleLinkHeader.h](../../src/presentation/effects/HoNewParticleLinkHeader.h) | 9 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoNewParticleMgr.cpp](../../src/presentation/effects/HoNewParticleMgr.cpp) | 299 | unknown | HoNewParticleResMgr::LoadScript @ 54 (32) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoNewParticleMgr.h](../../src/presentation/effects/HoNewParticleMgr.h) | 114 | unknown | HoNewParticleResMgr @ 36 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoParticle.cpp](../../src/presentation/effects/HoParticle.cpp) | 2280 | unknown | HoParticleSystem::Start @ 219 (428) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/effects/HoParticle.h](../../src/presentation/effects/HoParticle.h) | 204 | unknown | SetParent @ 73 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoPhysics.cpp](../../src/presentation/effects/HoPhysics.cpp) | 226 | unknown | HoPhysicsDest::Start @ 75 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/HoPhysics.h](../../src/presentation/effects/HoPhysics.h) | 129 | unknown | GetVector @ 111 (13) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/makeshadow.cpp](../../src/presentation/effects/makeshadow.cpp) | 306 | unknown | smVectMatrix @ 120 (137) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/makeshadow.h](../../src/presentation/effects/makeshadow.h) | 1 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/bSphere3.h](../../src/presentation/effects/math/bSphere3.h) | 101 | unknown | bSphere3 @ 44 (16) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/COLOR3.CPP](../../src/presentation/effects/math/COLOR3.CPP) | 21 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/COLOR3.H](../../src/presentation/effects/math/COLOR3.H) | 225 | unknown | Sat @ 56 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/COLOR4.CPP](../../src/presentation/effects/math/COLOR4.CPP) | 21 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/color4.h](../../src/presentation/effects/math/color4.h) | 319 | unknown | Sat @ 80 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/lineSeg3.h](../../src/presentation/effects/math/lineSeg3.h) | 25 | unknown | lineSeg3 @ 19 (3) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/mathGlobal.h](../../src/presentation/effects/math/mathGlobal.h) | 47 | unknown | FastFabs @ 34 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/MATRIX4.CPP](../../src/presentation/effects/math/MATRIX4.CPP) | 405 | unknown | matrix4::Rotate @ 60 (42) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/MATRIX4.H](../../src/presentation/effects/math/MATRIX4.H) | 216 | unknown | matrix4 @ 42 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/POINT3.CPP](../../src/presentation/effects/math/POINT3.CPP) | 38 | unknown | point3::point3 @ 20 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/point3.h](../../src/presentation/effects/math/point3.h) | 303 | unknown | Spherical @ 48 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/math/POINT4.H](../../src/presentation/effects/math/POINT4.H) | 112 | unknown | point4 @ 29 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/MonsterParticles.cpp](../../src/presentation/effects/MonsterParticles.cpp) | 343 | unknown | Scripts @ 94 (127) | 0 / 0 / 4 | manter-ate-evidencia |
| [src/presentation/effects/MonsterParticles.h](../../src/presentation/effects/MonsterParticles.h) | 54 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/ParkFireCrackerTable.h](../../src/presentation/effects/ParkFireCrackerTable.h) | 31 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/Particle.cpp](../../src/presentation/effects/Particle.cpp) | 503 | unknown | smPARTICLE::SetParticle @ 69 (106) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/particle.h](../../src/presentation/effects/particle.h) | 27 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/lua/lauxlib.h](../../src/presentation/effects/script/lua/lauxlib.h) | 146 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/lua/lua.h](../../src/presentation/effects/script/lua/lua.h) | 392 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/lua/lualib.h](../../src/presentation/effects/script/lua/lualib.h) | 56 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/PiScript.cpp](../../src/presentation/effects/script/PiScript.cpp) | 135 | unknown | PiScript::RegisterCommand @ 43 (37) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/PiScript.h](../../src/presentation/effects/script/PiScript.h) | 39 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/PiScriptLuaCommand.cpp](../../src/presentation/effects/script/PiScriptLuaCommand.cpp) | 310 | unknown | luaCommand_InitMeshName @ 74 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/script/PiScriptLuaCommand.h](../../src/presentation/effects/script/PiScriptLuaCommand.h) | 47 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sin3D.cpp](../../src/presentation/effects/sin3D.cpp) | 302 | unknown | cSIN3D::KeyDown @ 166 (68) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sin3D.h](../../src/presentation/effects/sin3D.h) | 66 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinAssaParticle.cpp](../../src/presentation/effects/sinAssaParticle.cpp) | 1322 | unknown | sinAssaParticleProcess @ 83 (146) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinAssaParticle.h](../../src/presentation/effects/sinAssaParticle.h) | 130 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinAssaSkillEffect.cpp](../../src/presentation/effects/sinAssaSkillEffect.cpp) | 1181 | unknown | sinAssaSkillEffectProcess @ 107 (176) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinAssaSkillEffect.h](../../src/presentation/effects/sinAssaSkillEffect.h) | 43 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinEffect.cpp](../../src/presentation/effects/sinEffect.cpp) | 649 | unknown | sinSetEffect @ 82 (115) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinEffect.h](../../src/presentation/effects/sinEffect.h) | 174 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinEffect2.cpp](../../src/presentation/effects/sinEffect2.cpp) | 1537 | unknown | sinActiveEffect2 @ 588 (180) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinEffect2.h](../../src/presentation/effects/sinEffect2.h) | 229 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinParticle.cpp](../../src/presentation/effects/sinParticle.cpp) | 1273 | unknown | SetInterEffectAging2 @ 349 (320) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinParticle.h](../../src/presentation/effects/sinParticle.h) | 116 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinPublicEffect.cpp](../../src/presentation/effects/sinPublicEffect.cpp) | 1291 | unknown | sinPublicEffectMove @ 129 (268) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinPublicEffect.h](../../src/presentation/effects/sinPublicEffect.h) | 48 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinSkillEffect.cpp](../../src/presentation/effects/sinSkillEffect.cpp) | 2221 | unknown | sinSkillEffectMove @ 204 (418) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/effects/sinSkillEffect.h](../../src/presentation/effects/sinSkillEffect.h) | 73 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/sinWingItem.h](../../src/presentation/effects/sinWingItem.h) | 16 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/effects/TraceRing.h](../../src/presentation/effects/TraceRing.h) | 94 | unknown | push_front @ 54 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/EnvironmentLighting.h](../../src/presentation/environment/EnvironmentLighting.h) | 148 | unknown | ResolveEnvironmentLighting @ 95 (35) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/HoSky.cpp](../../src/presentation/environment/HoSky.cpp) | 1317 | unknown | HoSky::Main @ 413 (208) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/HoSky.h](../../src/presentation/environment/HoSky.h) | 232 | unknown | HoSkyDrawInfo @ 80 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/pbackground.cpp](../../src/presentation/environment/pbackground.cpp) | 327 | unknown | smBACKGROUND::Init @ 36 (226) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/environment/pbackground.h](../../src/presentation/environment/pbackground.h) | 30 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/PhotometricDaylight.h](../../src/presentation/environment/PhotometricDaylight.h) | 154 | unknown | ResolvePhotometricDaylight @ 96 (58) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/PhotometricExposure.h](../../src/presentation/environment/PhotometricExposure.h) | 51 | unknown | PhotometricExposureEv100 @ 20 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/RainPresentation.cpp](../../src/presentation/environment/RainPresentation.cpp) | 239 | unknown | RainPresentation::Update @ 131 (40) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/RainPresentation.h](../../src/presentation/environment/RainPresentation.h) | 114 | unknown | Heights @ 30 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/SkyLighting.h](../../src/presentation/environment/SkyLighting.h) | 81 | unknown | Sample @ 31 (27) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/StageLighting.h](../../src/presentation/environment/StageLighting.h) | 53 | unknown | ResolveLampGlow @ 36 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/WeatherPresentation.cpp](../../src/presentation/environment/WeatherPresentation.cpp) | 168 | unknown | WeatherPresentation::UpdateLightning @ 88 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/environment/WeatherPresentation.h](../../src/presentation/environment/WeatherPresentation.h) | 86 | unknown | Cloud @ 49 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/media/ParkDXPlayer.cpp](../../src/presentation/media/ParkDXPlayer.cpp) | 620 | unknown | CParkPlayer::LoadPlayerFile @ 470 (70) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/media/ParkDXPlayer.h](../../src/presentation/media/ParkDXPlayer.h) | 29 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/ActorHud.cpp](../../src/presentation/ui/ActorHud.cpp) | 188 | unknown | smCHAR::DrawStateBar @ 56 (66) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/drawing/Drawsub.cpp](../../src/presentation/ui/drawing/Drawsub.cpp) | 546 | unknown | dsDrawTexImageFloatTiled @ 329 (119) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/drawing/drawsub.h](../../src/presentation/ui/drawing/drawsub.h) | 54 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/drawing/TextureDrawing.cpp](../../src/presentation/ui/drawing/TextureDrawing.cpp) | 296 | unknown | psDrawTexImage2 @ 223 (72) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/events/BellatraFontEffect.cpp](../../src/presentation/ui/events/BellatraFontEffect.cpp) | 863 | unknown | DrawBellatraFontEffect @ 599 (160) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/events/BellatraFontEffect.h](../../src/presentation/ui/events/BellatraFontEffect.h) | 190 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/GameHud.cpp](../../src/presentation/ui/GameHud.cpp) | 792 | unknown | DrawGameState @ 168 (624) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/GameHud.h](../../src/presentation/ui/GameHud.h) | 7 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/GraphicsOptionsWindow.cpp](../../src/presentation/ui/GraphicsOptionsWindow.cpp) | 470 | unknown | Change @ 236 (50) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/GraphicsOptionsWindow.h](../../src/presentation/ui/GraphicsOptionsWindow.h) | 21 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinHelp.cpp](../../src/presentation/ui/help/sinHelp.cpp) | 2966 | unknown | cSINHELP::sinShowHelp @ 1970 (343) | 0 / 0 / 1 | candidato-a-extracao |
| [src/presentation/ui/help/sinHelp.h](../../src/presentation/ui/help/sinHelp.h) | 233 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinHelpPet.cpp](../../src/presentation/ui/help/sinHelpPet.cpp) | 596 | unknown | cHELPPET::PetRandomBattleMessage @ 473 (75) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/presentation/ui/help/sinHelpPet.h](../../src/presentation/ui/help/sinHelpPet.h) | 132 | unknown | cHELPPET @ 76 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinParkPcBangPet.cpp](../../src/presentation/ui/help/sinParkPcBangPet.cpp) | 605 | unknown | cPCBANGPET::PetRandomBattleMessage @ 479 (77) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinParkPcBangPet.h](../../src/presentation/ui/help/sinParkPcBangPet.h) | 132 | unknown | cPCBANGPET @ 76 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinPetMessage.cpp](../../src/presentation/ui/help/sinPetMessage.cpp) | 7 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/help/sinPetMessage.h](../../src/presentation/ui/help/sinPetMessage.h) | 6 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/LoadingIndicator.cpp](../../src/presentation/ui/LoadingIndicator.cpp) | 130 | unknown | PresentLoadingLamp @ 60 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/login/HoLogin.cpp](../../src/presentation/ui/login/HoLogin.cpp) | 3005 | unknown | HoLogin::Draw @ 2201 (596) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/login/HoLogin.h](../../src/presentation/ui/login/HoLogin.h) | 270 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/login/HoOpening.cpp](../../src/presentation/ui/login/HoOpening.cpp) | 1902 | unknown | HoOpening::Main @ 1449 (452) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/login/HoOpening.h](../../src/presentation/ui/login/HoOpening.h) | 166 | unknown | SetConnectError @ 152 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/maps/FullZoomMap.cpp](../../src/presentation/ui/maps/FullZoomMap.cpp) | 1379 | unknown | MainFullZoomMap @ 1232 (122) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/maps/FullZoomMap.h](../../src/presentation/ui/maps/FullZoomMap.h) | 29 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/maps/Minimap.cpp](../../src/presentation/ui/maps/Minimap.cpp) | 497 | unknown | DrawFieldMap @ 206 (88) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/party/HoParty.cpp](../../src/presentation/ui/party/HoParty.cpp) | 4831 | unknown | HoParty_KTJ::Draw @ 2806 (906) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/party/HoParty.h](../../src/presentation/ui/party/HoParty.h) | 193 | unknown | SetParty @ 125 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/RenderDebugOverlay.cpp](../../src/presentation/ui/RenderDebugOverlay.cpp) | 242 | unknown | DrawRenderDebugOverlay @ 109 (133) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/RenderDebugOverlay.h](../../src/presentation/ui/RenderDebugOverlay.h) | 24 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/resource.h](../../src/presentation/ui/resource.h) | 53 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/sinInterFace.cpp](../../src/presentation/ui/sinInterFace.cpp) | 3146 | unknown | cINTERFACE::Draw @ 503 (559) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/sinInterFace.h](../../src/presentation/ui/sinInterFace.h) | 198 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/sinMessageBox.cpp](../../src/presentation/ui/sinMessageBox.cpp) | 2604 | unknown | cMESSAGEBOX::CheckOkMessageBox @ 2236 (311) | 0 / 0 / 0 | candidato-a-extracao |
| [src/presentation/ui/sinMessageBox.h](../../src/presentation/ui/sinMessageBox.h) | 347 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/sinMsg.cpp](../../src/presentation/ui/sinMsg.cpp) | 10 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/sinMsg.h](../../src/presentation/ui/sinMsg.h) | 388 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/ChatTextLayout.h](../../src/presentation/ui/text/ChatTextLayout.h) | 77 | unknown | WrapChatText @ 14 (63) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/presentation/ui/text/FontImage.cpp](../../src/presentation/ui/text/FontImage.cpp) | 174 | unknown | DrawFontBackToTexture2D @ 61 (40) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/FontImage.h](../../src/presentation/ui/text/FontImage.h) | 16 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/HoTextFile.cpp](../../src/presentation/ui/text/HoTextFile.cpp) | 3 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/HoTextFile.h](../../src/presentation/ui/text/HoTextFile.h) | 20 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/TextMessage.cpp](../../src/presentation/ui/text/TextMessage.cpp) | 4 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/presentation/ui/text/TextMessage.h](../../src/presentation/ui/text/TextMessage.h) | 41 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/BackendTypes.h](../../src/render/backends/BackendTypes.h) | 56 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/RenderBackend.h](../../src/render/backends/RenderBackend.h) | 41 | unknown | ~IRenderBackend @ 22 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanActorResources.h](../../src/render/backends/vulkan/VulkanActorResources.h) | 9 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanAmbientOcclusion.cpp](../../src/render/backends/vulkan/VulkanAmbientOcclusion.cpp) | 121 | unknown | VulkanAmbientOcclusion::Resolve @ 94 (27) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanAmbientOcclusion.h](../../src/render/backends/vulkan/VulkanAmbientOcclusion.h) | 54 | unknown | Prepare @ 30 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanAtmosphere.cpp](../../src/render/backends/vulkan/VulkanAtmosphere.cpp) | 195 | unknown | VulkanAtmosphere::Update @ 117 (78) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanAtmosphere.h](../../src/render/backends/vulkan/VulkanAtmosphere.h) | 59 | unknown | Ready @ 33 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanCameraDepth.cpp](../../src/render/backends/vulkan/VulkanCameraDepth.cpp) | 89 | unknown | VulkanCameraDepth::ResizeTargets @ 26 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanCameraDepth.h](../../src/render/backends/vulkan/VulkanCameraDepth.h) | 42 | unknown | Prepare @ 22 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanCore.cpp](../../src/render/backends/vulkan/VulkanCore.cpp) | 2875 | unknown | Context::PrepareDraw @ 959 (176) | 0 / 0 / 0 | candidato-a-extracao |
| [src/render/backends/vulkan/VulkanCore.h](../../src/render/backends/vulkan/VulkanCore.h) | 701 | unknown | RestoreViewport @ 321 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanDepthOfField.cpp](../../src/render/backends/vulkan/VulkanDepthOfField.cpp) | 165 | unknown | VulkanDepthOfField::Apply @ 120 (45) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanDepthOfField.h](../../src/render/backends/vulkan/VulkanDepthOfField.h) | 43 | unknown | Ready @ 24 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanEnvironmentProbe.cpp](../../src/render/backends/vulkan/VulkanEnvironmentProbe.cpp) | 165 | unknown | VulkanEnvironmentProbe::Initialize @ 29 (50) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanEnvironmentProbe.h](../../src/render/backends/vulkan/VulkanEnvironmentProbe.h) | 56 | unknown | ~VulkanEnvironmentProbe @ 20 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanFilterEffect.cpp](../../src/render/backends/vulkan/VulkanFilterEffect.cpp) | 725 | unknown | VulkanFilterEffect::EnsureEffectTargets @ 628 (67) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanFilterEffect.h](../../src/render/backends/vulkan/VulkanFilterEffect.h) | 192 | unknown | BloomTargetTexels @ 88 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanGpuFrameProfiler.cpp](../../src/render/backends/vulkan/VulkanGpuFrameProfiler.cpp) | 113 | unknown | VulkanGpuFrameProfiler::Poll @ 83 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanGpuFrameProfiler.h](../../src/render/backends/vulkan/VulkanGpuFrameProfiler.h) | 41 | unknown | ~VulkanGpuFrameProfiler @ 17 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanMemory.cpp](../../src/render/backends/vulkan/VulkanMemory.cpp) | 6 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanMesh.cpp](../../src/render/backends/vulkan/VulkanMesh.cpp) | 235 | unknown | VulkanMesh::UpdateDynamic @ 198 (37) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanMesh.h](../../src/render/backends/vulkan/VulkanMesh.h) | 78 | unknown | Empty @ 43 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanMotionBlur.cpp](../../src/render/backends/vulkan/VulkanMotionBlur.cpp) | 109 | unknown | VulkanMotionBlur::ResizeTargets @ 48 (31) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanMotionBlur.h](../../src/render/backends/vulkan/VulkanMotionBlur.h) | 43 | unknown | TargetTexels @ 26 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanPointShadowAtlas.cpp](../../src/render/backends/vulkan/VulkanPointShadowAtlas.cpp) | 72 | unknown | VulkanPointShadowAtlas::Initialize @ 14 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanPointShadowAtlas.h](../../src/render/backends/vulkan/VulkanPointShadowAtlas.h) | 41 | unknown | TexelSize @ 28 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanProjectedPrimitiveRenderer.cpp](../../src/render/backends/vulkan/VulkanProjectedPrimitiveRenderer.cpp) | 277 | unknown | VulkanProjectedPrimitiveRenderer::Draw @ 216 (61) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanProjectedPrimitiveRenderer.h](../../src/render/backends/vulkan/VulkanProjectedPrimitiveRenderer.h) | 62 | unknown | ResetStatistics @ 25 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanRain.cpp](../../src/render/backends/vulkan/VulkanRain.cpp) | 172 | unknown | VulkanRain::Draw @ 124 (48) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanRain.h](../../src/render/backends/vulkan/VulkanRain.h) | 49 | unknown | Ready @ 25 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanRayScene.cpp](../../src/render/backends/vulkan/VulkanRayScene.cpp) | 452 | unknown | VulkanRayScene::Build @ 251 (188) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanRayScene.h](../../src/render/backends/vulkan/VulkanRayScene.h) | 105 | unknown | Ready @ 30 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanRenderBackend.cpp](../../src/render/backends/vulkan/VulkanRenderBackend.cpp) | 162 | unknown | VulkanRenderBackend::Initialize @ 15 (24) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanRenderBackend.h](../../src/render/backends/vulkan/VulkanRenderBackend.h) | 55 | unknown | SwapInterval @ 26 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanResourceBackend.cpp](../../src/render/backends/vulkan/VulkanResourceBackend.cpp) | 30 | unknown | VulkanResourceBackend::UploadSkinned @ 7 (23) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanResourceBackend.h](../../src/render/backends/vulkan/VulkanResourceBackend.h) | 27 | unknown | LoadTexture @ 19 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanShadowMap.cpp](../../src/render/backends/vulkan/VulkanShadowMap.cpp) | 95 | unknown | VulkanShadowMap::Initialize @ 15 (28) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanShadowMap.h](../../src/render/backends/vulkan/VulkanShadowMap.h) | 54 | unknown | TexelSize @ 34 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanSkinnedGeometry.h](../../src/render/backends/vulkan/VulkanSkinnedGeometry.h) | 23 | unknown | ~VulkanSkinnedGeometry @ 13 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanStageRenderer.cpp](../../src/render/backends/vulkan/VulkanStageRenderer.cpp) | 1003 | unknown | VulkanStageRenderer::DrawBatches @ 619 (111) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanStageRenderer.h](../../src/render/backends/vulkan/VulkanStageRenderer.h) | 332 | unknown | DrawSkinnedShadow @ 59 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanStageResources.h](../../src/render/backends/vulkan/VulkanStageResources.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanTemporalAntialiasing.cpp](../../src/render/backends/vulkan/VulkanTemporalAntialiasing.cpp) | 97 | unknown | VulkanTemporalAntialiasing::ResizeTargets @ 43 (27) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanTemporalAntialiasing.h](../../src/render/backends/vulkan/VulkanTemporalAntialiasing.h) | 40 | unknown | Ready @ 23 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanTextureCache.cpp](../../src/render/backends/vulkan/VulkanTextureCache.cpp) | 221 | unknown | VulkanTextureCache::Load @ 102 (47) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanTextureCache.h](../../src/render/backends/vulkan/VulkanTextureCache.h) | 77 | unknown | LoadLinear @ 52 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanUiRenderer.cpp](../../src/render/backends/vulkan/VulkanUiRenderer.cpp) | 281 | unknown | VulkanUiRenderer::Flush @ 187 (44) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanUiRenderer.h](../../src/render/backends/vulkan/VulkanUiRenderer.h) | 64 | unknown | ResetStatistics @ 24 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanUiTextureCache.cpp](../../src/render/backends/vulkan/VulkanUiTextureCache.cpp) | 97 | unknown | VulkanUiTextureCache::UpdateFromRgba @ 73 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanUiTextureCache.h](../../src/render/backends/vulkan/VulkanUiTextureCache.h) | 42 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanVolumetricLight.cpp](../../src/render/backends/vulkan/VulkanVolumetricLight.cpp) | 158 | unknown | VulkanVolumetricLight::Apply @ 101 (57) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/backends/vulkan/VulkanVolumetricLight.h](../../src/render/backends/vulkan/VulkanVolumetricLight.h) | 46 | unknown | TargetTexels @ 28 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/bridge/GameRenderDevice.cpp](../../src/render/bridge/GameRenderDevice.cpp) | 3053 | unknown | BuildSceneConstants @ 422 (138) | 0 / 0 / 5 | candidato-a-extracao + análise dirigida (JSON) |
| [src/render/bridge/GameRenderDevice.h](../../src/render/bridge/GameRenderDevice.h) | 295 | unknown | Text @ 112 (5) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/bridge/RenderTypes.h](../../src/render/bridge/RenderTypes.h) | 66 | unknown | ValidatePrimitiveCount @ 39 (27) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/materials/EffectMaterials.cpp](../../src/render/materials/EffectMaterials.cpp) | 749 | unknown | TextureRegistry::Add @ 151 (68) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/render/materials/EffectMaterials.h](../../src/render/materials/EffectMaterials.h) | 312 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/materials/MaterialDescriptor.h](../../src/render/materials/MaterialDescriptor.h) | 194 | unknown | DecodeAssetTextureOperation @ 103 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/AtmospherePass.cpp](../../src/render/passes/AtmospherePass.cpp) | 190 | unknown | ModernRenderSystem::UpdateAtmosphere @ 39 (117) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/CameraDepthPass.cpp](../../src/render/passes/CameraDepthPass.cpp) | 195 | unknown | ModernRenderSystem::PlanCameraDepth @ 60 (44) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/DirectionalShadowPass.cpp](../../src/render/passes/DirectionalShadowPass.cpp) | 368 | unknown | ModernRenderSystem::DrawActorShadowCasters @ 195 (56) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/passes/EnvironmentProbePass.cpp](../../src/render/passes/EnvironmentProbePass.cpp) | 123 | unknown | ModernRenderSystem::UpdateEnvironmentProbe @ 69 (54) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/FilterEffectSettings.h](../../src/render/passes/FilterEffectSettings.h) | 27 | unknown | ApplyFilterSettings @ 16 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/LocalProbePass.cpp](../../src/render/passes/LocalProbePass.cpp) | 110 | unknown | ModernRenderSystem::UpdateLocalProbe @ 57 (53) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/PointShadowPass.cpp](../../src/render/passes/PointShadowPass.cpp) | 303 | unknown | ModernRenderSystem::PlanPointShadows @ 202 (74) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/PresentationPass.cpp](../../src/render/passes/PresentationPass.cpp) | 256 | unknown | ModernRenderSystem::TestDepthVisibility @ 224 (31) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/passes/RainPass.cpp](../../src/render/passes/RainPass.cpp) | 46 | unknown | ModernRenderSystem::DrawRain @ 8 (38) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/SceneReplayPass.cpp](../../src/render/passes/SceneReplayPass.cpp) | 426 | unknown | ModernRenderSystem::FlushWorld @ 224 (202) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/passes/ShadowMaterialPolicy.h](../../src/render/passes/ShadowMaterialPolicy.h) | 87 | unknown | ConfigureShadowReceiver @ 58 (29) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/TemporalPass.cpp](../../src/render/passes/TemporalPass.cpp) | 247 | unknown | ModernRenderSystem::ResolveTemporalEffects @ 148 (99) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/passes/WorldPass.cpp](../../src/render/passes/WorldPass.cpp) | 225 | unknown | ModernRenderSystem::DrawMesh @ 89 (42) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/profiling/CpuDurationScope.h](../../src/render/profiling/CpuDurationScope.h) | 36 | unknown | CpuDurationScope @ 20 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/profiling/FrameMetrics.cpp](../../src/render/profiling/FrameMetrics.cpp) | 331 | unknown | FrameMetricsRecorder::WriteCpu @ 242 (42) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/profiling/FrameMetrics.h](../../src/render/profiling/FrameMetrics.h) | 119 | unknown | ProjectedCpuSample @ 26 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/profiling/GameFrameTiming.h](../../src/render/profiling/GameFrameTiming.h) | 40 | unknown | ~SimulationTimingScope @ 23 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/profiling/GpuFrameProfiler.h](../../src/render/profiling/GpuFrameProfiler.h) | 75 | unknown | GpuProfilePassBit @ 69 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/profiling/RenderDiagnostics.h](../../src/render/profiling/RenderDiagnostics.h) | 82 | unknown | Record @ 50 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/profiling/RenderFrameMetrics.h](../../src/render/profiling/RenderFrameMetrics.h) | 222 | unknown | Initialize @ 58 (39) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/resources/CaptureImage.cpp](../../src/render/resources/CaptureImage.cpp) | 203 | unknown | Save @ 97 (44) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/resources/CaptureImage.h](../../src/render/resources/CaptureImage.h) | 23 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/AssetMesh.cpp](../../src/render/scene/AssetMesh.cpp) | 825 | unknown | ActorFrameMesh::InitializeAsset @ 279 (142) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ClipVolume.cpp](../../src/render/scene/ClipVolume.cpp) | 50 | unknown | ClipVolume::ClipVolume @ 6 (17) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/ClipVolume.h](../../src/render/scene/ClipVolume.h) | 53 | unknown | IntersectsAll @ 25 (23) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/DepthVisibility.h](../../src/render/scene/DepthVisibility.h) | 56 | unknown | Vertices @ 36 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/FrameUploadBudget.h](../../src/render/scene/FrameUploadBudget.h) | 24 | unknown | SmoothFrameInterval @ 18 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/MeshLod.cpp](../../src/render/scene/MeshLod.cpp) | 455 | unknown | CaptureMeshLodInput @ 188 (77) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/MeshLod.h](../../src/render/scene/MeshLod.h) | 144 | unknown | Ready @ 85 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ParallelPasses.cpp](../../src/render/scene/ParallelPasses.cpp) | 87 | unknown | ParallelPasses::Run @ 16 (71) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ParallelPasses.h](../../src/render/scene/ParallelPasses.h) | 40 | unknown | Empty @ 26 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/PointShadow.h](../../src/render/scene/PointShadow.h) | 124 | unknown | BuildPointShadowMatrix @ 96 (28) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ProjectedGeometry.cpp](../../src/render/scene/ProjectedGeometry.cpp) | 4169 | unknown | ProjectedGeometry::AddStageVertex @ 951 (219) | 0 / 0 / 0 | candidato-a-extracao + análise dirigida (JSON) |
| [src/render/scene/ProjectedGeometry.h](../../src/render/scene/ProjectedGeometry.h) | 553 | unknown | Next @ 493 (10) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ProjectedPrimitive.h](../../src/render/scene/ProjectedPrimitive.h) | 43 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/RenderMath.cpp](../../src/render/scene/RenderMath.cpp) | 375 | unknown | BuildDirectionalLightViewProjection @ 298 (75) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/RenderMath.h](../../src/render/scene/RenderMath.h) | 93 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/RenderMesh.cpp](../../src/render/scene/RenderMesh.cpp) | 493 | unknown | SelectBatchPointLights @ 300 (101) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/RenderMesh.h](../../src/render/scene/RenderMesh.h) | 617 | unknown | SelectBatchLod @ 132 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/RenderSystem.cpp](../../src/render/scene/RenderSystem.cpp) | 633 | unknown | ModernRenderSystem::EndFrame @ 368 (253) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/RenderSystem.h](../../src/render/scene/RenderSystem.h) | 663 | unknown | ShadowTargetTexels @ 99 (12) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/SceneCommands.cpp](../../src/render/scene/SceneCommands.cpp) | 103 | unknown | SceneCommands::Projected::SameState @ 39 (18) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/SceneCommands.h](../../src/render/scene/SceneCommands.h) | 107 | unknown | Entries @ 85 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ShadowBatchState.cpp](../../src/render/scene/ShadowBatchState.cpp) | 60 | unknown | CaptureShadowBatchState @ 30 (29) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ShadowBatchState.h](../../src/render/scene/ShadowBatchState.h) | 143 | unknown | Excludes @ 101 (21) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/ShadowFrameResources.cpp](../../src/render/scene/ShadowFrameResources.cpp) | 118 | unknown | ShadowFrameResources::CaptureBatches @ 39 (41) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/ShadowFrameResources.h](../../src/render/scene/ShadowFrameResources.h) | 51 | unknown | Size @ 41 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/SkinnedBounds.cpp](../../src/render/scene/SkinnedBounds.cpp) | 158 | unknown | SkinnedBounds::Build @ 11 (83) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/SkinnedBounds.h](../../src/render/scene/SkinnedBounds.h) | 39 | unknown | Clear @ 19 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/WorldBatchState.cpp](../../src/render/scene/WorldBatchState.cpp) | 27 | unknown | CaptureWorldBatchState @ 7 (20) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/WorldBatchState.h](../../src/render/scene/WorldBatchState.h) | 45 | unknown | WorldBatchDraws @ 32 (11) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/scene/WorldFrameResources.cpp](../../src/render/scene/WorldFrameResources.cpp) | 154 | unknown | WorldFrameResources::CaptureBatches @ 63 (46) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/render/scene/WorldFrameResources.h](../../src/render/scene/WorldFrameResources.h) | 69 | unknown | Lights @ 30 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/settings/GraphicsSettings.cpp](../../src/render/settings/GraphicsSettings.cpp) | 403 | unknown | ReadGraphicsSettings @ 197 (60) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/settings/GraphicsSettings.h](../../src/render/settings/GraphicsSettings.h) | 203 | unknown | MultisampleLimit @ 118 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/actor_interface.glsl](../../src/render/shaders/actor_interface.glsl) | 95 | unknown | SkinVertexLight @ 79 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/ambient_occlusion_interface.glsl](../../src/render/shaders/ambient_occlusion_interface.glsl) | 33 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/cloud_image.glsl](../../src/render/shaders/cloud_image.glsl) | 57 | unknown | CloudImageAt @ 20 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/clouds.glsl](../../src/render/shaders/clouds.glsl) | 76 | unknown | CloudDensityAt @ 50 (27) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/common.glsl](../../src/render/shaders/common.glsl) | 50 | unknown | LinearToSrgb @ 23 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/material.glsl](../../src/render/shaders/material.glsl) | 16 | unknown | ApplyTextureOperation @ 3 (14) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/occlusion_receiver.glsl](../../src/render/shaders/occlusion_receiver.glsl) | 60 | unknown | SceneOcclusion @ 13 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/pbr.glsl](../../src/render/shaders/pbr.glsl) | 648 | unknown | ShadePbr @ 479 (170) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/point_shadow.glsl](../../src/render/shaders/point_shadow.glsl) | 247 | unknown | PointShadowVisibility @ 26 (58) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/projected_interface.glsl](../../src/render/shaders/projected_interface.glsl) | 13 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/rain_interface.glsl](../../src/render/shaders/rain_interface.glsl) | 19 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/ray_pose.glsl](../../src/render/shaders/ray_pose.glsl) | 23 | unknown | WriteRayPose @ 16 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/ray_scene.glsl](../../src/render/shaders/ray_scene.glsl) | 163 | unknown | RayHitSurface @ 112 (39) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/screen_reflection.glsl](../../src/render/shaders/screen_reflection.glsl) | 156 | unknown | ScreenReflection @ 81 (76) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/shadow_interface.glsl](../../src/render/shaders/shadow_interface.glsl) | 12 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/shadow_receiver.glsl](../../src/render/shaders/shadow_receiver.glsl) | 302 | unknown | DirectionalShadowTerm @ 208 (78) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/stage_constants.glsl](../../src/render/shaders/stage_constants.glsl) | 292 | unknown | SurfaceDisplacement @ 167 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/ui_interface.glsl](../../src/render/shaders/ui_interface.glsl) | 11 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shaders/world_interface.glsl](../../src/render/shaders/world_interface.glsl) | 91 | unknown | WriteWorldOutputs @ 53 (31) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/ActorResources.h](../../src/render/shared/ActorResources.h) | 311 | unknown | UpdateAsset @ 148 (93) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/AmbientOcclusion.cpp](../../src/render/shared/AmbientOcclusion.cpp) | 120 | unknown | BuildAmbientOcclusionConstants @ 74 (46) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/AmbientOcclusion.h](../../src/render/shared/AmbientOcclusion.h) | 41 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/AssetTexturePreparation.cpp](../../src/render/shared/AssetTexturePreparation.cpp) | 187 | unknown | PrepareAssetTexture @ 53 (66) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/AssetTexturePreparation.h](../../src/render/shared/AssetTexturePreparation.h) | 159 | unknown | Finish @ 118 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/Atmosphere.cpp](../../src/render/shared/Atmosphere.cpp) | 161 | unknown | BuildAtmosphereConstants @ 130 (31) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/Atmosphere.h](../../src/render/shared/Atmosphere.h) | 124 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/BatchTextures.h](../../src/render/shared/BatchTextures.h) | 134 | unknown | Update @ 34 (68) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/Clouds.cpp](../../src/render/shared/Clouds.cpp) | 223 | unknown | GenerateCloudNoise @ 168 (27) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/Clouds.h](../../src/render/shared/Clouds.h) | 92 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/ColorGrading.cpp](../../src/render/shared/ColorGrading.cpp) | 131 | unknown | ApplyColorGrading @ 96 (35) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/ColorGrading.h](../../src/render/shared/ColorGrading.h) | 55 | unknown | Valid @ 22 (4) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/CompiledShader.h](../../src/render/shared/CompiledShader.h) | 57 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/DepthOfField.cpp](../../src/render/shared/DepthOfField.cpp) | 92 | unknown | BuildDepthOfFieldConstants @ 59 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/DepthOfField.h](../../src/render/shared/DepthOfField.h) | 62 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/EnvironmentLighting.h](../../src/render/shared/EnvironmentLighting.h) | 28 | unknown | PopulateEnvironmentLighting @ 7 (21) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/EnvironmentProbe.cpp](../../src/render/shared/EnvironmentProbe.cpp) | 203 | unknown | BuildEnvironmentBrdf @ 139 (64) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/EnvironmentProbe.h](../../src/render/shared/EnvironmentProbe.h) | 36 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/GpuQueryFrameState.h](../../src/render/shared/GpuQueryFrameState.h) | 50 | unknown | StoreGpuTimestamp @ 42 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/HdrComposition.h](../../src/render/shared/HdrComposition.h) | 449 | unknown | HalfToFloat @ 379 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/ImageMapping.h](../../src/render/shared/ImageMapping.h) | 38 | unknown | ClipUiImageAxis @ 16 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/InstancePoseHistory.h](../../src/render/shared/InstancePoseHistory.h) | 108 | unknown | Record @ 27 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/LampFixtures.h](../../src/render/shared/LampFixtures.h) | 29 | unknown | IsLampFixture @ 16 (13) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/LightClusterGrid.h](../../src/render/shared/LightClusterGrid.h) | 12 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/LightClusters.cpp](../../src/render/shared/LightClusters.cpp) | 194 | unknown | BuildLightClusters @ 73 (71) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/LightClusters.h](../../src/render/shared/LightClusters.h) | 71 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/MeshMetadata.h](../../src/render/shared/MeshMetadata.h) | 82 | unknown | CaptureMetadataInto @ 36 (19) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/PassConstants.h](../../src/render/shared/PassConstants.h) | 241 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/Photometry.h](../../src/render/shared/Photometry.h) | 134 | unknown | SkyIlluminance @ 109 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/PointLightFalloff.h](../../src/render/shared/PointLightFalloff.h) | 40 | unknown | PointLightAttenuation @ 16 (8) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/PointShadowCache.h](../../src/render/shared/PointShadowCache.h) | 129 | unknown | Select @ 31 (56) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/PrimitiveGeometry.h](../../src/render/shared/PrimitiveGeometry.h) | 50 | unknown | ExpandPrimitive @ 25 (13) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/ProjectedMaterial.h](../../src/render/shared/ProjectedMaterial.h) | 46 | unknown | BuildProjectedMaterialConstants @ 31 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/Rain.cpp](../../src/render/shared/Rain.cpp) | 31 | unknown | BuildRainDrops @ 7 (24) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/Rain.h](../../src/render/shared/Rain.h) | 73 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/ShadowBatchTraversal.h](../../src/render/shared/ShadowBatchTraversal.h) | 168 | unknown | ReplayShadowBatches @ 19 (149) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/StageLightField.cpp](../../src/render/shared/StageLightField.cpp) | 217 | unknown | StageLightField::Build @ 37 (105) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/StageLightField.h](../../src/render/shared/StageLightField.h) | 59 | unknown | Empty @ 36 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/StageResources.h](../../src/render/shared/StageResources.h) | 113 | unknown | Upload @ 49 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/StreamDrawStatistics.h](../../src/render/shared/StreamDrawStatistics.h) | 24 | unknown | Draw @ 18 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/TemporalAntialiasing.cpp](../../src/render/shared/TemporalAntialiasing.cpp) | 117 | unknown | BuildTemporalConstants @ 91 (26) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/TemporalAntialiasing.h](../../src/render/shared/TemporalAntialiasing.h) | 70 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/TexturePixels.cpp](../../src/render/shared/TexturePixels.cpp) | 328 | unknown | DownsampleRgba @ 104 (78) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/TexturePixels.h](../../src/render/shared/TexturePixels.h) | 115 | unknown | ForEachTextureMip @ 80 (35) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/TextureResidency.h](../../src/render/shared/TextureResidency.h) | 90 | unknown | ReleaseOwner @ 16 (23) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/UiTextureStore.h](../../src/render/shared/UiTextureStore.h) | 70 | unknown | LoadOpacity @ 40 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/VideoMemoryBudget.h](../../src/render/shared/VideoMemoryBudget.h) | 84 | unknown | Update @ 33 (37) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/VisibilityQueries.h](../../src/render/shared/VisibilityQueries.h) | 65 | unknown | AdvanceVisibilityQueries @ 48 (17) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/VolumetricLighting.cpp](../../src/render/shared/VolumetricLighting.cpp) | 157 | unknown | SelectVolumetricLamps @ 77 (80) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/VolumetricLighting.h](../../src/render/shared/VolumetricLighting.h) | 63 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/WorldBatchOrder.h](../../src/render/shared/WorldBatchOrder.h) | 97 | unknown | WorldBatchOrder @ 25 (30) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/shared/WorldMaterialStages.h](../../src/render/shared/WorldMaterialStages.h) | 145 | unknown | ConfigureTextureStages @ 95 (50) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/ui/UiBitmapFont.cpp](../../src/render/ui/UiBitmapFont.cpp) | 138 | unknown | UiBitmapFont::Load @ 26 (51) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/ui/UiBitmapFont.h](../../src/render/ui/UiBitmapFont.h) | 55 | unknown | Loaded @ 29 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/ui/UiDrawList.h](../../src/render/ui/UiDrawList.h) | 142 | unknown | AddTriangles @ 109 (31) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/render/ui/UiSprite.h](../../src/render/ui/UiSprite.h) | 34 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/serialization/LegacyRecordData.cpp](../../src/serialization/LegacyRecordData.cpp) | 226 | unknown | Decode @ 144 (42) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/serialization/LegacyRecordData.h](../../src/serialization/LegacyRecordData.h) | 24 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/serialization/ZeroRunCodec.cpp](../../src/serialization/ZeroRunCodec.cpp) | 108 | unknown | EecodeCompress @ 6 (56) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/serialization/ZeroRunCodec.h](../../src/serialization/ZeroRunCodec.h) | 8 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/AuditText.h](../../src/Server/AuditText.h) | 43 | unknown | RecordHackLogFile @ 31 (13) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/AutoDropItem.h](../../src/Server/AutoDropItem.h) | 138 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/BlessCastle.h](../../src/Server/BlessCastle.h) | 125 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/ChangeJob5QuestServer.cpp](../../src/Server/ChangeJob5QuestServer.cpp) | 348 | unknown | rsChangeJob5QuestRequest @ 295 (21) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/ChangeJob5QuestServer.h](../../src/Server/ChangeJob5QuestServer.h) | 26 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/data/FixedNpcFile.cpp](../../src/Server/data/FixedNpcFile.cpp) | 219 | unknown | Load @ 155 (38) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/data/FixedNpcFile.h](../../src/Server/data/FixedNpcFile.h) | 11 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/AccountRepository.cpp](../../src/Server/database/AccountRepository.cpp) | 133 | unknown | InitializeSchema @ 39 (33) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/AccountRepository.h](../../src/Server/database/AccountRepository.h) | 38 | unknown | AccountRepository @ 27 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/Database.cpp](../../src/Server/database/Database.cpp) | 51 | unknown | Transaction::~Transaction @ 22 (15) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/Database.h](../../src/Server/database/Database.h) | 65 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/DatabaseQueue.cpp](../../src/Server/database/DatabaseQueue.cpp) | 157 | unknown | DatabaseQueue::Run @ 65 (51) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/DatabaseQueue.h](../../src/Server/database/DatabaseQueue.h) | 73 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/GameDatabase.cpp](../../src/Server/database/GameDatabase.cpp) | 198 | unknown | InitializeServerSchema @ 96 (40) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/GameDatabase.h](../../src/Server/database/GameDatabase.h) | 20 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/PostgresDatabase.cpp](../../src/Server/database/PostgresDatabase.cpp) | 116 | unknown | Execute @ 43 (59) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/ServerPersistence.cpp](../../src/Server/database/ServerPersistence.cpp) | 838 | unknown | ParseItemLog @ 236 (54) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/database/SqliteDatabase.cpp](../../src/Server/database/SqliteDatabase.cpp) | 168 | unknown | Execute @ 47 (99) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/DllServer.h](../../src/Server/DllServer.h) | 173 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/E_serverlog.h](../../src/Server/E_serverlog.h) | 178 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/EliteQuestServer.cpp](../../src/Server/EliteQuestServer.cpp) | 260 | unknown | rsEliteQuestMonsterKilled @ 206 (31) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/EliteQuestServer.h](../../src/Server/EliteQuestServer.h) | 20 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/gameSQL.cpp](../../src/Server/gameSQL.cpp) | 49 | unknown | ACCOUNTDB::LogOn @ 30 (7) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/Gamesql.h](../../src/Server/Gamesql.h) | 38 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/HackTrap.h](../../src/Server/HackTrap.h) | 62 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/NextDeadline.h](../../src/Server/NextDeadline.h) | 33 | unknown | Add @ 14 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/onserver.h](../../src/Server/onserver.h) | 563 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/OnSever.cpp](../../src/Server/OnSever.cpp) | 34282 | unknown | RecvMessage @ 20034 (4337) | 0 / 0 / 29 | candidato-a-extracao + análise dirigida (JSON) |
| [src/Server/PartySever.cpp](../../src/Server/PartySever.cpp) | 1076 | unknown | rsPLAYINFO::GetPartyExp @ 479 (101) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/PristonSQLDll.h](../../src/Server/PristonSQLDll.h) | 14 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/QuestNpc.cpp](../../src/Server/QuestNpc.cpp) | 70 | unknown | IsNearNpc @ 31 (9) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/QuestNpc.h](../../src/Server/QuestNpc.h) | 17 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/ServerRelay.cpp](../../src/Server/ServerRelay.cpp) | 186 | unknown | Open @ 152 (34) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/ServerRelay.h](../../src/Server/ServerRelay.h) | 32 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/SqlStructuresh.h](../../src/Server/SqlStructuresh.h) | 55 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/svr_Damage.h](../../src/Server/svr_Damage.h) | 74 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/Svr_Damge.cpp](../../src/Server/Svr_Damge.cpp) | 6116 | unknown | rsSetSkillAttack @ 3001 (887) | 0 / 0 / 0 | candidato-a-extracao |
| [src/Server/svrHaQuest.h](../../src/Server/svrHaQuest.h) | 124 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/TickMetrics.h](../../src/Server/TickMetrics.h) | 95 | unknown | Summarize @ 26 (22) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Server/TickSchedule.h](../../src/Server/TickSchedule.h) | 54 | unknown | RunDue @ 23 (25) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/include/smLib3d/Asset.h](../../src/smLib3d/include/smLib3d/Asset.h) | 471 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/include/smLib3d/Library.h](../../src/smLib3d/include/smLib3d/Library.h) | 273 | unknown | Clear @ 157 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/include/smLib3d/Math.h](../../src/smLib3d/include/smLib3d/Math.h) | 153 | unknown | TransformVector @ 134 (6) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/Animation.cpp](../../src/smLib3d/src/Animation.cpp) | 662 | unknown | MergeSkeletons @ 359 (303) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/Asset.cpp](../../src/smLib3d/src/Asset.cpp) | 559 | unknown | Validate @ 246 (223) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/AtomicFilePosix.cpp](../../src/smLib3d/src/AtomicFilePosix.cpp) | 78 | unknown | AtomicWrite @ 10 (68) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/AtomicFileWindows.cpp](../../src/smLib3d/src/AtomicFileWindows.cpp) | 60 | unknown | AtomicWrite @ 16 (44) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/Binary.cpp](../../src/smLib3d/src/Binary.cpp) | 1225 | unknown | detail::DecodeBinary @ 1078 (124) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/ExportGlb.cpp](../../src/smLib3d/src/ExportGlb.cpp) | 1257 | unknown | Materials @ 555 (120) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/FileIO.cpp](../../src/smLib3d/src/FileIO.cpp) | 43 | unknown | ReadFile @ 9 (34) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/FileIO.h](../../src/smLib3d/src/FileIO.h) | 9 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/GltfBackend.cpp](../../src/smLib3d/src/GltfBackend.cpp) | 3 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/ImageCodec.cpp](../../src/smLib3d/src/ImageCodec.cpp) | 312 | unknown | GenerateMipmaps @ 224 (88) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/ImageCodecBackend.cpp](../../src/smLib3d/src/ImageCodecBackend.cpp) | 50 | unknown | EncodeJpeg @ 45 (5) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/ImageCodecBackend.h](../../src/smLib3d/src/ImageCodecBackend.h) | 14 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/ImportAse.cpp](../../src/smLib3d/src/ImportAse.cpp) | 1604 | unknown | ReadMesh @ 825 (329) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/ImportGlb.cpp](../../src/smLib3d/src/ImportGlb.cpp) | 1379 | unknown | ImportMaterials @ 458 (169) | 0 / 0 / 1 | manter-ate-evidencia |
| [src/smLib3d/src/ImportSupport.h](../../src/smLib3d/src/ImportSupport.h) | 285 | unknown | SourceQuaternion @ 189 (20) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/ImportVersion1.cpp](../../src/smLib3d/src/ImportVersion1.cpp) | 852 | unknown | ReadAnimation @ 378 (189) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/Library.cpp](../../src/smLib3d/src/Library.cpp) | 709 | unknown | Load @ 399 (310) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/Math.cpp](../../src/smLib3d/src/Math.cpp) | 216 | unknown | Inverse @ 82 (61) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/MeshPreparation.cpp](../../src/smLib3d/src/MeshPreparation.cpp) | 326 | unknown | PruneMaterials @ 192 (42) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/src/Pose.cpp](../../src/smLib3d/src/Pose.cpp) | 705 | unknown | Pose::Skin @ 614 (91) | 0 / 0 / 0 | manter-ate-evidencia + análise dirigida (JSON) |
| [src/smLib3d/src/Schema.h](../../src/smLib3d/src/Schema.h) | 182 | unknown | Fields @ 169 (13) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/smLib3d/third_party/cgltf/cgltf.h](../../src/smLib3d/third_party/cgltf/cgltf.h) | 7175 | unknown | cgltf_free @ 1846 (285) | 0 / 0 / 1 | candidato-a-extracao |
| [src/smLib3d/third_party/stb/stb_image.h](../../src/smLib3d/third_party/stb/stb_image.h) | 7988 | unknown | stbi__tga_load @ 5871 (204) | 0 / 129 / 2 | candidato-a-extracao |
| [src/smLib3d/third_party/stb/stb_image_write.h](../../src/smLib3d/third_party/stb/stb_image_write.h) | 1724 | unknown | stbi_write_jpg_core @ 1398 (208) | 0 / 0 / 2 | manter-ate-evidencia |
| [src/Sound/AudioMixer.cpp](../../src/Sound/AudioMixer.cpp) | 396 | unknown | WaveStream::Open @ 254 (69) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Sound/AudioMixer.h](../../src/Sound/AudioMixer.h) | 92 | unknown | Valid @ 22 (1) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Sound/Dxwav.cpp](../../src/Sound/Dxwav.cpp) | 608 | unknown | InitDX_Wav2 @ 529 (32) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Sound/Dxwav.h](../../src/Sound/Dxwav.h) | 40 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Sound/Wave.cpp](../../src/Sound/Wave.cpp) | 723 | unknown | WaveOpenFile @ 47 (100) | 0 / 0 / 0 | manter-ate-evidencia |
| [src/Sound/Wave.h](../../src/Sound/Wave.h) | 58 | unknown | — | 0 / 0 / 0 | manter-ate-evidencia |
