if(NOT BUILD_TESTING)
    return()
endif()

add_executable(PristonAssetTextureTests "${PROJECT_SOURCE_DIR}/tests/AssetTextureTests.cpp")
target_link_libraries(PristonAssetTextureTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonAssetTextureTests PRIVATE PristonSdlHost)
endif()
add_test(NAME asset-textures COMMAND PristonAssetTextureTests)
set_tests_properties(asset-textures PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS gpu)
add_executable(PristonAssetRenderingTests "${PROJECT_SOURCE_DIR}/tests/AssetRenderingTests.cpp")
target_link_libraries(PristonAssetRenderingTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonAssetRenderingTests PRIVATE PristonSdlHost)
endif()
add_test(NAME asset-rendering COMMAND PristonAssetRenderingTests)
set_tests_properties(asset-rendering PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 LABELS gpu)

# Opt-in real-asset diagnostic: no automatic timing assertions or CI asset dependency.
add_executable(PristonCrowdRenderingBenchmark EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/CrowdRenderingBenchmark.cpp"
    "${PROJECT_SOURCE_DIR}/src/presentation/environment/RainPresentation.cpp")
target_link_libraries(PristonCrowdRenderingBenchmark PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonCrowdRenderingBenchmark PRIVATE PristonSdlHost)
endif()
add_executable(PristonEffectsRenderingBenchmark EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/tests/EffectsRenderingBenchmark.cpp")
target_link_libraries(PristonEffectsRenderingBenchmark PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonEffectsRenderingBenchmark PRIVATE PristonSdlHost)
endif()

if(EXISTS "${PROJECT_SOURCE_DIR}/tests/assets_test/HQ/glb/base_basic_pbr.glb" AND
   EXISTS "${PROJECT_SOURCE_DIR}/tests/assets_test/HQ/animated/Meshy_AI_Frostfang_Orc_Shaman_Stand_Talking_Angry.glb")
    add_test(NAME hq-texture-upload COMMAND PristonAssetTextureTests "${PROJECT_SOURCE_DIR}/tests/assets_test/HQ")
    set_tests_properties(hq-texture-upload PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120 LABELS gpu)
    add_test(NAME hq-rendering COMMAND PristonAssetRenderingTests "${PROJECT_SOURCE_DIR}/tests/assets_test/HQ"
        "${PROJECT_BINARY_DIR}/hq-captures")
    set_tests_properties(hq-rendering PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120 LABELS gpu)
endif()

add_executable(PristonFixedMatrixTests "${PROJECT_SOURCE_DIR}/tests/FixedMatrixTests.cpp")
target_link_libraries(PristonFixedMatrixTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonFixedMatrixTests PRIVATE PristonSdlHost)
endif()
add_test(NAME fixed-matrix COMMAND PristonFixedMatrixTests)

# These math-only hosts need neither game assets nor a render backend. Compile
# the same production source with and without the optional SIMD path.
foreach(variant IN ITEMS Native Scalar CpuFallback)
    add_executable(PristonEffectMatrix${variant}Tests
        "${PROJECT_SOURCE_DIR}/tests/EffectMatrixTests.cpp"
        "${PROJECT_SOURCE_DIR}/tests/EffectMatrixReference.cpp"
        "${PROJECT_SOURCE_DIR}/src/presentation/effects/math/MATRIX4.CPP")
    target_include_directories(PristonEffectMatrix${variant}Tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_compile_features(PristonEffectMatrix${variant}Tests PRIVATE cxx_std_17)
endforeach()
target_link_libraries(PristonEffectMatrixNativeTests PRIVATE PristonEngineCore)
# Compile SIMD normally, but replace only CPU detection in this isolated host.
# This verifies the runtime fallback independently of the build-time OFF path.
target_sources(PristonEffectMatrixCpuFallbackTests PRIVATE
    "${PROJECT_SOURCE_DIR}/tests/EffectMatrixCpuFeaturesStub.cpp")
target_compile_definitions(PristonEffectMatrixCpuFallbackTests PRIVATE
    PRISTON_TEST_CPU_FALLBACK=1
    $<$<BOOL:${PRISTON_ENABLE_X86_SIMD}>:PRISTON_ENABLE_X86_SIMD=1>)
add_test(NAME effect-matrix COMMAND PristonEffectMatrixNativeTests)
add_test(NAME effect-matrix-scalar COMMAND PristonEffectMatrixScalarTests)
add_test(NAME effect-matrix-cpu-fallback COMMAND PristonEffectMatrixCpuFallbackTests)

add_executable(PristonSharedRenderResourcesTests "${PROJECT_SOURCE_DIR}/tests/SharedRenderResourcesTests.cpp")
target_link_libraries(PristonSharedRenderResourcesTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonSharedRenderResourcesTests PRIVATE PristonSdlHost)
endif()
add_test(NAME shared-render-resources COMMAND PristonSharedRenderResourcesTests)

add_executable(PristonHdrCompositionTests "${PROJECT_SOURCE_DIR}/tests/HdrCompositionTests.cpp")
target_link_libraries(PristonHdrCompositionTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonHdrCompositionTests PRIVATE PristonSdlHost)
endif()
add_test(NAME hdr-composition COMMAND PristonHdrCompositionTests)

add_executable(PristonAmbientOcclusionTests "${PROJECT_SOURCE_DIR}/tests/AmbientOcclusionTests.cpp")
target_link_libraries(PristonAmbientOcclusionTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonAmbientOcclusionTests PRIVATE PristonSdlHost)
endif()
add_test(NAME ambient-occlusion COMMAND PristonAmbientOcclusionTests)

add_executable(PristonTemporalAntialiasingTests "${PROJECT_SOURCE_DIR}/tests/TemporalAntialiasingTests.cpp")
target_link_libraries(PristonTemporalAntialiasingTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonTemporalAntialiasingTests PRIVATE PristonSdlHost)
endif()
add_test(NAME temporal-antialiasing COMMAND PristonTemporalAntialiasingTests)

add_executable(PristonVolumetricLightingTests "${PROJECT_SOURCE_DIR}/tests/VolumetricLightingTests.cpp")
target_link_libraries(PristonVolumetricLightingTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonVolumetricLightingTests PRIVATE PristonSdlHost)
endif()
add_test(NAME volumetric-lighting COMMAND PristonVolumetricLightingTests)

add_executable(PristonDepthOfFieldTests "${PROJECT_SOURCE_DIR}/tests/DepthOfFieldTests.cpp")
target_link_libraries(PristonDepthOfFieldTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonDepthOfFieldTests PRIVATE PristonSdlHost)
endif()
add_test(NAME depth-of-field COMMAND PristonDepthOfFieldTests)

add_executable(PristonPhotometricLightingTests "${PROJECT_SOURCE_DIR}/tests/PhotometricLightingTests.cpp")
target_link_libraries(PristonPhotometricLightingTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonPhotometricLightingTests PRIVATE PristonSdlHost)
endif()
add_test(NAME photometric-lighting COMMAND PristonPhotometricLightingTests)

add_executable(PristonVideoMemoryBudgetTests "${PROJECT_SOURCE_DIR}/tests/VideoMemoryBudgetTests.cpp")
target_include_directories(PristonVideoMemoryBudgetTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_features(PristonVideoMemoryBudgetTests PRIVATE cxx_std_17)
add_test(NAME video-memory-budget COMMAND PristonVideoMemoryBudgetTests)

add_executable(PristonStageLightFieldTests "${PROJECT_SOURCE_DIR}/tests/StageLightFieldTests.cpp")
target_link_libraries(PristonStageLightFieldTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonStageLightFieldTests PRIVATE PristonSdlHost)
endif()
add_test(NAME stage-light-field COMMAND PristonStageLightFieldTests)

add_executable(PristonEnvironmentProbeTests "${PROJECT_SOURCE_DIR}/tests/EnvironmentProbeTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/shared/EnvironmentProbe.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/settings/GraphicsSettings.cpp")
target_include_directories(PristonEnvironmentProbeTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_features(PristonEnvironmentProbeTests PRIVATE cxx_std_17)
add_test(NAME environment-probe COMMAND PristonEnvironmentProbeTests)

add_executable(PristonEnvironmentProbeRenderTests "${PROJECT_SOURCE_DIR}/tests/EnvironmentProbeRenderTests.cpp")
target_link_libraries(PristonEnvironmentProbeRenderTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonEnvironmentProbeRenderTests PRIVATE PristonSdlHost)
endif()
add_test(NAME environment-probe-render COMMAND PristonEnvironmentProbeRenderTests)
set_tests_properties(environment-probe-render PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120 LABELS gpu)

add_executable(PristonTemporalAntialiasingRenderTests "${PROJECT_SOURCE_DIR}/tests/TemporalAntialiasingRenderTests.cpp")
target_link_libraries(PristonTemporalAntialiasingRenderTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonTemporalAntialiasingRenderTests PRIVATE PristonSdlHost)
endif()
add_test(NAME temporal-antialiasing-render COMMAND PristonTemporalAntialiasingRenderTests)
set_tests_properties(temporal-antialiasing-render PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 LABELS gpu)

add_executable(PristonVolumetricLightRenderTests "${PROJECT_SOURCE_DIR}/tests/VolumetricLightRenderTests.cpp")
target_link_libraries(PristonVolumetricLightRenderTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonVolumetricLightRenderTests PRIVATE PristonSdlHost)
endif()
add_test(NAME volumetric-light-render COMMAND PristonVolumetricLightRenderTests)
set_tests_properties(volumetric-light-render PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 LABELS gpu)

add_executable(PristonDepthOfFieldRenderTests "${PROJECT_SOURCE_DIR}/tests/DepthOfFieldRenderTests.cpp")
target_link_libraries(PristonDepthOfFieldRenderTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonDepthOfFieldRenderTests PRIVATE PristonSdlHost)
endif()
add_test(NAME depth-of-field-render COMMAND PristonDepthOfFieldRenderTests)
set_tests_properties(depth-of-field-render PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 LABELS gpu)

add_executable(PristonNativeRenderContractsTests "${PROJECT_SOURCE_DIR}/tests/NativeRenderContractsTests.cpp")
target_link_libraries(PristonNativeRenderContractsTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonNativeRenderContractsTests PRIVATE PristonSdlHost)
endif()
add_test(NAME native-render-contracts COMMAND PristonNativeRenderContractsTests)
if(EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense/itda304.bmp" AND
   EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense/itda301.bmp")
    add_test(NAME item-image-alpha COMMAND PristonNativeRenderContractsTests
        "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense")
endif()
add_test(NAME render-api-boundary COMMAND "${CMAKE_COMMAND}"
    "-DSOURCE_ROOT=${PROJECT_SOURCE_DIR}" -P "${PROJECT_SOURCE_DIR}/tests/RenderApiBoundaryTests.cmake")

add_executable(PristonActorAttachmentTests "${PROJECT_SOURCE_DIR}/tests/ActorAttachmentTests.cpp")
target_link_libraries(PristonActorAttachmentTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonActorAttachmentTests PRIVATE PristonSdlHost)
endif()
add_test(NAME actor-attachments COMMAND PristonActorAttachmentTests)
set_tests_properties(actor-attachments PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS gpu)

add_executable(PristonVulkanShadowReceiverTests "${PROJECT_SOURCE_DIR}/tests/VulkanShadowReceiverTests.cpp")
target_link_libraries(PristonVulkanShadowReceiverTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonVulkanShadowReceiverTests PRIVATE PristonSdlHost)
endif()
if(EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/glow01.bmp" AND EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/glow02.bmp")
    add_test(NAME vulkan-shadow-receivers COMMAND PristonVulkanShadowReceiverTests --lamp-assets "${PRISTON_TEST_CLIENT_DIR}")
else()
    add_test(NAME vulkan-shadow-receivers COMMAND PristonVulkanShadowReceiverTests)
endif()
set_tests_properties(vulkan-shadow-receivers PROPERTIES SKIP_RETURN_CODE 77 LABELS gpu)

add_executable(PristonRenderPresentationTests "${PROJECT_SOURCE_DIR}/tests/RenderPresentationTests.cpp")
target_link_libraries(PristonRenderPresentationTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonRenderPresentationTests PRIVATE PristonSdlHost)
endif()
add_test(NAME render-presentation COMMAND PristonRenderPresentationTests)
set_tests_properties(render-presentation PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS gpu)
if(WIN32)
    add_executable(PristonWindowsGdiTextTests "${PROJECT_SOURCE_DIR}/tests/WindowsGdiTextTests.cpp")
    target_link_libraries(PristonWindowsGdiTextTests PRIVATE PristonEngine)
    add_test(NAME windows-gdi-text COMMAND PristonWindowsGdiTextTests)
endif()

add_executable(PristonClipVolumeTests "${PROJECT_SOURCE_DIR}/tests/ClipVolumeTests.cpp")
target_link_libraries(PristonClipVolumeTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonClipVolumeTests PRIVATE PristonSdlHost)
endif()
add_test(NAME clip-volume COMMAND PristonClipVolumeTests)

add_executable(PristonShadowProjectionTests "${PROJECT_SOURCE_DIR}/tests/ShadowProjectionTests.cpp")
target_link_libraries(PristonShadowProjectionTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonShadowProjectionTests PRIVATE PristonSdlHost)
endif()
add_test(NAME shadow-projection COMMAND PristonShadowProjectionTests)

add_executable(PristonPointShadowTests "${PROJECT_SOURCE_DIR}/tests/PointShadowTests.cpp")
target_link_libraries(PristonPointShadowTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonPointShadowTests PRIVATE PristonSdlHost)
endif()
add_test(NAME point-shadow-contracts COMMAND PristonPointShadowTests)

add_executable(PristonEnvironmentLightingTests "${PROJECT_SOURCE_DIR}/tests/EnvironmentLightingTests.cpp")
target_link_libraries(PristonEnvironmentLightingTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonEnvironmentLightingTests PRIVATE PristonSdlHost)
endif()
add_test(NAME environment-lighting COMMAND PristonEnvironmentLightingTests)

add_executable(PristonStageRenderingContractsTests "${PROJECT_SOURCE_DIR}/tests/StageRenderingContractsTests.cpp")
target_link_libraries(PristonStageRenderingContractsTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonStageRenderingContractsTests PRIVATE PristonSdlHost)
endif()
add_test(NAME stage-rendering-contracts COMMAND PristonStageRenderingContractsTests)
if(EXISTS "${PRISTON_TEST_CLIENT_DIR}/field/dungeon/dun-1-wheel.smd")
    add_test(NAME stage-field-assets COMMAND PristonStageRenderingContractsTests "${PRISTON_TEST_CLIENT_DIR}")
endif()

add_executable(PristonSkinnedBoundsTests "${PROJECT_SOURCE_DIR}/tests/SkinnedBoundsTests.cpp")
target_link_libraries(PristonSkinnedBoundsTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonSkinnedBoundsTests PRIVATE PristonSdlHost)
endif()
add_test(NAME skinned-bounds COMMAND PristonSkinnedBoundsTests)

add_executable(PristonRenderDiagnosticsTests "${PROJECT_SOURCE_DIR}/tests/RenderDiagnosticsTests.cpp")
target_include_directories(PristonRenderDiagnosticsTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
add_test(NAME render-diagnostics COMMAND PristonRenderDiagnosticsTests)

add_executable(PristonPresentationSettingsTests
    "${PROJECT_SOURCE_DIR}/tests/PresentationSettingsTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/settings/GraphicsSettings.cpp"
    "${PROJECT_SOURCE_DIR}/src/app/PresentationPacing.cpp")
target_include_directories(PristonPresentationSettingsTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonPresentationSettingsTests PRIVATE PristonPlatform)
add_test(NAME presentation-settings COMMAND PristonPresentationSettingsTests)

add_executable(PristonPlatformSleepTests "${PROJECT_SOURCE_DIR}/tests/PlatformSleepTests.cpp")
target_include_directories(PristonPlatformSleepTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonPlatformSleepTests PRIVATE PristonPlatform)
add_test(NAME platform-sleep COMMAND PristonPlatformSleepTests)

add_executable(PristonGameLogTimelineTests "${PROJECT_SOURCE_DIR}/tests/GameLogTimelineTests.cpp")
target_link_libraries(PristonGameLogTimelineTests PRIVATE PristonEngineCore)
add_test(NAME game-log-timeline COMMAND PristonGameLogTimelineTests)

add_executable(PristonProfileCacheTests "${PROJECT_SOURCE_DIR}/tests/ProfileCacheTests.cpp")
target_include_directories(PristonProfileCacheTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonProfileCacheTests PRIVATE PristonPlatform)
add_test(NAME profile-cache COMMAND PristonProfileCacheTests)

add_executable(PristonRenderDebugOverlayTests "${PROJECT_SOURCE_DIR}/tests/RenderDebugOverlayTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/presentation/ui/RenderDebugOverlay.cpp")
target_link_libraries(PristonRenderDebugOverlayTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonRenderDebugOverlayTests PRIVATE PristonSdlHost)
endif()
add_test(NAME render-debug-overlay COMMAND PristonRenderDebugOverlayTests)

add_executable(PristonShadowBatchStateTests
    "${PROJECT_SOURCE_DIR}/tests/ShadowBatchStateTests.cpp")
target_link_libraries(PristonShadowBatchStateTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonShadowBatchStateTests PRIVATE PristonSdlHost)
endif()
add_test(NAME shadow-batch-state COMMAND PristonShadowBatchStateTests)

add_executable(PristonMeshLodTests "${PROJECT_SOURCE_DIR}/tests/MeshLodTests.cpp")
find_package(meshoptimizer CONFIG REQUIRED)
target_link_libraries(PristonMeshLodTests PRIVATE PristonEngine meshoptimizer::meshoptimizer)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonMeshLodTests PRIVATE PristonSdlHost)
endif()
add_test(NAME mesh-lod COMMAND PristonMeshLodTests)

add_executable(PristonWorldBatchStateTests
    "${PROJECT_SOURCE_DIR}/tests/WorldBatchStateTests.cpp")
target_link_libraries(PristonWorldBatchStateTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonWorldBatchStateTests PRIVATE PristonSdlHost)
endif()
add_test(NAME world-batch-state COMMAND PristonWorldBatchStateTests)

add_executable(PristonScreenTextSubmissionTests "${PROJECT_SOURCE_DIR}/tests/ScreenTextSubmissionTests.cpp")
target_link_libraries(PristonScreenTextSubmissionTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonScreenTextSubmissionTests PRIVATE PristonSdlHost)
endif()
add_test(NAME screen-text-submission COMMAND PristonScreenTextSubmissionTests)
set_tests_properties(screen-text-submission PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonDepthVisibilityTests
    "${PROJECT_SOURCE_DIR}/tests/DepthVisibilityTests.cpp")
target_link_libraries(PristonDepthVisibilityTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonDepthVisibilityTests PRIVATE PristonSdlHost)
endif()
add_test(NAME depth-visibility COMMAND PristonDepthVisibilityTests)
set_tests_properties(depth-visibility PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonSkinnedSnapshotTests
    "${PROJECT_SOURCE_DIR}/tests/SkinnedSnapshotTests.cpp")
target_link_libraries(PristonSkinnedSnapshotTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonSkinnedSnapshotTests PRIVATE PristonSdlHost)
endif()
add_test(NAME skinned-snapshots COMMAND PristonSkinnedSnapshotTests)
set_tests_properties(skinned-snapshots PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonMeshSnapshotMutationTests
    "${PROJECT_SOURCE_DIR}/tests/MeshSnapshotMutationTests.cpp")
target_link_libraries(PristonMeshSnapshotMutationTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonMeshSnapshotMutationTests PRIVATE PristonSdlHost)
endif()
add_test(NAME mesh-snapshot-mutation COMMAND PristonMeshSnapshotMutationTests)
set_tests_properties(mesh-snapshot-mutation PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonFrameResourceSnapshotTests
    "${PROJECT_SOURCE_DIR}/tests/FrameResourceSnapshotTests.cpp")
target_link_libraries(PristonFrameResourceSnapshotTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonFrameResourceSnapshotTests PRIVATE PristonSdlHost)
endif()
add_test(NAME frame-resource-snapshots COMMAND PristonFrameResourceSnapshotTests)
set_tests_properties(frame-resource-snapshots PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")

add_executable(PristonUiSubmissionTests "${PROJECT_SOURCE_DIR}/tests/UiSubmissionTests.cpp")
target_link_libraries(PristonUiSubmissionTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonUiSubmissionTests PRIVATE PristonSdlHost)
endif()
add_test(NAME ui-submission COMMAND PristonUiSubmissionTests)
set_tests_properties(ui-submission PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
if(EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense/itda301.bmp" AND
   EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense/itda302.bmp" AND
   EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense/itda303.bmp" AND
   EXISTS "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense/itda304.bmp")
    add_test(NAME gpu-item-image-alpha COMMAND PristonUiSubmissionTests --item-alpha
        "${PRISTON_TEST_CLIENT_DIR}/image/Sinimage/Items/Defense")
    set_tests_properties(gpu-item-image-alpha PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS gpu)
endif()
add_executable(PristonAmbientOcclusionRenderTests
    "${PROJECT_SOURCE_DIR}/tests/AmbientOcclusionRenderTests.cpp")
target_link_libraries(PristonAmbientOcclusionRenderTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonAmbientOcclusionRenderTests PRIVATE PristonSdlHost)
endif()
add_test(NAME ambient-occlusion-render COMMAND PristonAmbientOcclusionRenderTests)
set_tests_properties(ambient-occlusion-render PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonCurrentFrameShadowTests
    "${PROJECT_SOURCE_DIR}/tests/CurrentFrameShadowTests.cpp")
target_link_libraries(PristonCurrentFrameShadowTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonCurrentFrameShadowTests PRIVATE PristonSdlHost)
endif()
add_test(NAME current-frame-shadows COMMAND PristonCurrentFrameShadowTests)
set_tests_properties(current-frame-shadows PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonSolarShadowReplayTests
    "${PROJECT_SOURCE_DIR}/tests/SolarShadowReplayTests.cpp")
target_link_libraries(PristonSolarShadowReplayTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonSolarShadowReplayTests PRIVATE PristonSdlHost)
endif()
add_test(NAME solar-shadow-replay COMMAND PristonSolarShadowReplayTests)
set_tests_properties(solar-shadow-replay PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonWorldReplayBarrierTests
    "${PROJECT_SOURCE_DIR}/tests/WorldReplayBarrierTests.cpp")
target_link_libraries(PristonWorldReplayBarrierTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonWorldReplayBarrierTests PRIVATE PristonSdlHost)
endif()
add_test(NAME world-replay-barriers COMMAND PristonWorldReplayBarrierTests)
set_tests_properties(world-replay-barriers PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonShadowCompositionTests "${PROJECT_SOURCE_DIR}/tests/ShadowCompositionTests.cpp")
target_link_libraries(PristonShadowCompositionTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonShadowCompositionTests PRIVATE PristonSdlHost)
endif()
add_test(NAME shadow-composition COMMAND PristonShadowCompositionTests)
set_tests_properties(shadow-composition PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonShadowArtifactTests "${PROJECT_SOURCE_DIR}/tests/ShadowArtifactTests.cpp")
target_link_libraries(PristonShadowArtifactTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonShadowArtifactTests PRIVATE PristonSdlHost)
endif()
add_test(NAME shadow-artifacts COMMAND PristonShadowArtifactTests)
set_tests_properties(shadow-artifacts PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 60 LABELS "gpu")
add_executable(PristonRayTracedShadowTests "${PROJECT_SOURCE_DIR}/tests/RayTracedShadowTests.cpp")
target_link_libraries(PristonRayTracedShadowTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonRayTracedShadowTests PRIVATE PristonSdlHost)
endif()
add_test(NAME ray-traced-shadows COMMAND PristonRayTracedShadowTests)
set_tests_properties(ray-traced-shadows PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 120 LABELS "gpu")
add_executable(PristonClipVolumeRenderTests "${PROJECT_SOURCE_DIR}/tests/ClipVolumeRenderTests.cpp")
target_link_libraries(PristonClipVolumeRenderTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonClipVolumeRenderTests PRIVATE PristonSdlHost)
endif()
add_test(NAME clip-volume-render COMMAND PristonClipVolumeRenderTests)
set_tests_properties(clip-volume-render PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonSkinnedVisibilityTests "${PROJECT_SOURCE_DIR}/tests/SkinnedVisibilityTests.cpp")
target_link_libraries(PristonSkinnedVisibilityTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonSkinnedVisibilityTests PRIVATE PristonSdlHost)
endif()
add_test(NAME skinned-visibility COMMAND PristonSkinnedVisibilityTests)
set_tests_properties(skinned-visibility PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonGpuDiagnosticsTests "${PROJECT_SOURCE_DIR}/tests/GpuDiagnosticsTests.cpp")
target_link_libraries(PristonGpuDiagnosticsTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonGpuDiagnosticsTests PRIVATE PristonSdlHost)
endif()
add_test(NAME gpu-diagnostics COMMAND PristonGpuDiagnosticsTests)
set_tests_properties(gpu-diagnostics PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
add_executable(PristonWorldFrameResourcesTests
    "${PROJECT_SOURCE_DIR}/tests/WorldFrameResourcesTests.cpp")
target_link_libraries(PristonWorldFrameResourcesTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonWorldFrameResourcesTests PRIVATE PristonSdlHost)
endif()
add_test(NAME world-frame-resources COMMAND PristonWorldFrameResourcesTests)
set_tests_properties(world-frame-resources PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")

if(Python3_Interpreter_FOUND)
    add_test(NAME source-migration-checker COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/test_check_source_migration.py")
    set_tests_properties(source-migration-checker PROPERTIES
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

add_executable(PristonStageUniformUploadTests
    "${PROJECT_SOURCE_DIR}/tests/StageUniformUploadTests.cpp")
target_link_libraries(PristonStageUniformUploadTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonStageUniformUploadTests PRIVATE PristonSdlHost)
endif()
add_test(NAME stage-uniform-uploads COMMAND PristonStageUniformUploadTests)
set_tests_properties(stage-uniform-uploads PROPERTIES
    SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")

add_executable(PristonVulkanCoreTests "${PROJECT_SOURCE_DIR}/tests/VulkanCoreTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/backends/vulkan/VulkanGpuFrameProfiler.cpp")
target_link_libraries(PristonVulkanCoreTests PRIVATE PristonVulkanCore)
target_include_directories(PristonVulkanCoreTests PRIVATE "${CMAKE_BINARY_DIR}/src/render/generated")
add_dependencies(PristonVulkanCoreTests PristonRenderShaders)
add_test(NAME vulkan-core COMMAND PristonVulkanCoreTests)
set_tests_properties(vulkan-core PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 LABELS gpu)

add_executable(PristonAtmosphereTests "${PROJECT_SOURCE_DIR}/tests/AtmosphereTests.cpp")
target_link_libraries(PristonAtmosphereTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonAtmosphereTests PRIVATE PristonSdlHost)
endif()
add_test(NAME atmosphere COMMAND PristonAtmosphereTests)

add_executable(PristonAtmosphereRenderTests "${PROJECT_SOURCE_DIR}/tests/AtmosphereRenderTests.cpp")
target_link_libraries(PristonAtmosphereRenderTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonAtmosphereRenderTests PRIVATE PristonSdlHost)
endif()
add_test(NAME atmosphere-render COMMAND PristonAtmosphereRenderTests)
set_tests_properties(atmosphere-render PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 LABELS gpu)
