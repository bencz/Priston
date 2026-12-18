if(NOT BUILD_TESTING)
    return()
endif()

add_executable(PristonAssetMigrationTests "${PROJECT_SOURCE_DIR}/tests/AssetMigrationTests.cpp")
target_link_libraries(PristonAssetMigrationTests PRIVATE PristonEngine)
add_test(NAME asset-migration COMMAND PristonAssetMigrationTests)

add_executable(PristonGlbExportTests "${PROJECT_SOURCE_DIR}/tests/GlbExportTests.cpp")
target_link_libraries(PristonGlbExportTests PRIVATE PristonEngine)
add_test(NAME glb-export COMMAND PristonGlbExportTests)

# Original content converted by the authoring tool must re-import without loss
# of gameplay data; the limits are the source animation's own shear.
set(original_client_dir "${PRISTON_TEST_CLIENT_DIR}")
add_test(NAME glb-export-original-armor-rig COMMAND PristonGlbExportTests "${original_client_dir}")
set_tests_properties(glb-export-original-armor-rig PROPERTIES TIMEOUT 600 REQUIRED_FILES
    "${original_client_dir}/char/monster/Acero/Acero.inx;${original_client_dir}/Field/Ricarten/village-2.smd;${original_client_dir}/char/npc/Ahin/Ahin.inx")
set(glb_export_output "${CMAKE_CURRENT_BINARY_DIR}/glb-export")
file(MAKE_DIRECTORY "${glb_export_output}")
foreach(conversion
        "monster|char/monster/Acero/Acero.inx|2.0|"
        "npc|char/npc/Ahin/Ahin.inx|0.5|"
        "stage|Field/Ricarten/village-2.smd|0.001|--stage"
        "stage-object|Field/Ricarten/v-ani01.smd|0.25|--stage-object"
        "armor|char/tmABCD/A001.inx|0.05|--no-animation")
    string(REPLACE "|" ";" fields "${conversion}")
    list(GET fields 0 name)
    list(GET fields 1 input)
    list(GET fields 2 limit)
    list(GET fields 3 mode)
    add_test(NAME glb-export-original-${name}
        COMMAND PristonGlbExport "${original_client_dir}/${input}" --content-root "${original_client_dir}" ${mode}
            --output "${glb_export_output}/${name}.glb" --check ${limit})
    set_tests_properties(glb-export-original-${name} PROPERTIES TIMEOUT 300
        REQUIRED_FILES "${original_client_dir}/${input}")
endforeach()

add_executable(PristonBoundedTextTests "${PROJECT_SOURCE_DIR}/tests/BoundedTextTests.cpp")
target_include_directories(PristonBoundedTextTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonBoundedTextTests PRIVATE PristonBuildOptions)
add_test(NAME bounded-text COMMAND PristonBoundedTextTests)

add_executable(PristonFixedPointTests "${PROJECT_SOURCE_DIR}/tests/FixedPointTests.cpp")
target_link_libraries(PristonFixedPointTests PRIVATE PristonEngineCore)
add_test(NAME fixed-point-contracts COMMAND PristonFixedPointTests)

add_executable(PristonSimdKernelTests "${PROJECT_SOURCE_DIR}/tests/SimdKernelTests.cpp")
target_link_libraries(PristonSimdKernelTests PRIVATE PristonEngine)
add_test(NAME simd-kernels COMMAND PristonSimdKernelTests)

add_executable(PristonPoseRotationKeyTests "${PROJECT_SOURCE_DIR}/tests/PoseRotationKeyTests.cpp")
target_link_libraries(PristonPoseRotationKeyTests PRIVATE PristonEngine)
add_test(NAME pose-rotation-keys COMMAND PristonPoseRotationKeyTests)

add_executable(PristonFrameUploadBudgetTests "${PROJECT_SOURCE_DIR}/tests/FrameUploadBudgetTests.cpp")
target_include_directories(PristonFrameUploadBudgetTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonFrameUploadBudgetTests PRIVATE PristonBuildOptions)
add_test(NAME frame-upload-budget COMMAND PristonFrameUploadBudgetTests)

add_executable(PristonFileWriteQueueTests "${PROJECT_SOURCE_DIR}/tests/FileWriteQueueTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/persistence/FileWriteQueue.cpp")
target_include_directories(PristonFileWriteQueueTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonFileWriteQueueTests PRIVATE PristonBuildOptions PristonPlatform)
add_test(NAME file-write-queue COMMAND PristonFileWriteQueueTests)
set_tests_properties(file-write-queue PROPERTIES WORKING_DIRECTORY "${PROJECT_BINARY_DIR}/tests/empty-assets")

set(hq_fixture_dir "${PROJECT_SOURCE_DIR}/tests/assets_test/HQ")
add_executable(PristonHqAssetTests "${PROJECT_SOURCE_DIR}/tests/HqAssetTests.cpp")
target_link_libraries(PristonHqAssetTests PRIVATE PristonEngine)
add_test(NAME hq-assets COMMAND PristonHqAssetTests "${hq_fixture_dir}")
set_tests_properties(hq-assets PROPERTIES TIMEOUT 120 REQUIRED_FILES
    "${hq_fixture_dir}/glb/base_basic_pbr.glb;${hq_fixture_dir}/glb/base_basic_shaded.glb;${hq_fixture_dir}/animated/Meshy_AI_Frostfang_Orc_Shaman_Stand_Talking_Angry.glb")

add_executable(PristonSdlSubsystemLifetimeTests "${PROJECT_SOURCE_DIR}/tests/SdlSubsystemLifetimeTests.cpp")
target_compile_definitions(PristonSdlSubsystemLifetimeTests PRIVATE SDL_MAIN_HANDLED=1)
target_link_libraries(PristonSdlSubsystemLifetimeTests PRIVATE PristonSdlRuntime)
add_test(NAME sdl-subsystem-lifetime COMMAND PristonSdlSubsystemLifetimeTests)

add_executable(PristonEffectResourceFilesTests
    "${PROJECT_SOURCE_DIR}/tests/EffectResourceFilesTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/presentation/effects/EffectResourceFiles.cpp")
target_include_directories(PristonEffectResourceFilesTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_features(PristonEffectResourceFilesTests PRIVATE cxx_std_17)
target_link_libraries(PristonEffectResourceFilesTests PRIVATE PristonPlatform)
add_test(NAME effect-resource-files COMMAND PristonEffectResourceFilesTests)

add_executable(PristonModelGroupBoundaryTests "${PROJECT_SOURCE_DIR}/tests/ModelGroupBoundaryTests.cpp")
target_link_libraries(PristonModelGroupBoundaryTests PRIVATE PristonEngine)
if(WIN32)
    target_sources(PristonModelGroupBoundaryTests PRIVATE "${PROJECT_SOURCE_DIR}/tests/WindowsEngineTestHost.cpp")
elseif(TARGET PristonSdlHost)
    target_link_libraries(PristonModelGroupBoundaryTests PRIVATE PristonSdlHost)
endif()
add_test(NAME model-group-boundary COMMAND PristonModelGroupBoundaryTests)
add_executable(PristonLegacyAssetCompatibilityTests "${PROJECT_SOURCE_DIR}/tests/LegacyAssetCompatibilityTests.cpp")
target_link_libraries(PristonLegacyAssetCompatibilityTests PRIVATE PristonEngine)
if(WIN32)
    target_sources(PristonLegacyAssetCompatibilityTests PRIVATE "${PROJECT_SOURCE_DIR}/tests/WindowsEngineTestHost.cpp")
elseif(TARGET PristonSdlHost)
    target_link_libraries(PristonLegacyAssetCompatibilityTests PRIVATE PristonSdlHost)
endif()
add_test(NAME legacy-asset-compatibility COMMAND PristonLegacyAssetCompatibilityTests)
add_executable(PristonImageDecodeTests "${PROJECT_SOURCE_DIR}/tests/ImageDecodeTests.cpp")
target_link_libraries(PristonImageDecodeTests PRIVATE PristonEngine)
target_include_directories(PristonImageDecodeTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_features(PristonImageDecodeTests PRIVATE cxx_std_17)
add_test(NAME image-decode COMMAND PristonImageDecodeTests)
set(thorn_crawler_dir "${PRISTON_TEST_SERVER_DIR}/char/monster/Monthorncrowler")
add_test(NAME thorn-crawler-assets COMMAND PristonModelGroupBoundaryTests "${thorn_crawler_dir}")
set_tests_properties(thorn-crawler-assets PROPERTIES REQUIRED_FILES
    "${thorn_crawler_dir}/Monthorncrowler.inx;${thorn_crawler_dir}/monthorncrowler.smd;${thorn_crawler_dir}/monthorncrowler.smb")
set(dailyquest_dir "${PRISTON_TEST_SERVER_DIR}/char/npc/dailyquest")
add_test(NAME dailyquest-model COMMAND PristonModelGroupBoundaryTests --dailyquest "${dailyquest_dir}")
set_tests_properties(dailyquest-model PROPERTIES REQUIRED_FILES
    "${dailyquest_dir}/dailymodel.smd;${dailyquest_dir}/dailymodel.smb")
set(talk_index_dir "${PRISTON_TEST_SERVER_DIR}/char/npc/TN-003")
add_test(NAME npc-talk-index COMMAND PristonModelGroupBoundaryTests --talk-index "${talk_index_dir}")
set_tests_properties(npc-talk-index PROPERTIES REQUIRED_FILES
    "${talk_index_dir}/TN-003.inx;${talk_index_dir}/TN-003f.inx")
set(wolverine_dir "${PRISTON_TEST_SERVER_DIR}/char/monster/MonWolverin")
add_test(NAME wolverine-assets COMMAND PristonModelGroupBoundaryTests --wolverine "${wolverine_dir}")
set_tests_properties(wolverine-assets PROPERTIES REQUIRED_FILES
    "${wolverine_dir}/wolverin.smd;${wolverine_dir}/wolverin.smb")

add_executable(PristonLegacyAseMemoryTests "${PROJECT_SOURCE_DIR}/tests/LegacyAseMemoryTests.cpp")
target_link_libraries(PristonLegacyAseMemoryTests PRIVATE
    PristonEngine)
add_test(NAME legacy-ase-memory COMMAND PristonLegacyAseMemoryTests)
set_tests_properties(legacy-ase-memory PROPERTIES TIMEOUT 30)

add_executable(PristonLegacyRecordBoundaryTests
    "${PROJECT_SOURCE_DIR}/tests/LegacyRecordBoundaryTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/serialization/LegacyRecordData.cpp")
target_link_libraries(PristonLegacyRecordBoundaryTests PRIVATE
    PristonEngine)
add_test(NAME legacy-record-boundary COMMAND PristonLegacyRecordBoundaryTests)
if(NOT WIN32)
    # Match the compatibility include contract of the existing game targets.
    target_compile_options(PristonLegacyRecordBoundaryTests PRIVATE -include windows.h)
endif()

add_executable(PristonMaterialOwnershipTests "${PROJECT_SOURCE_DIR}/tests/MaterialOwnershipTests.cpp")
target_link_libraries(PristonMaterialOwnershipTests PRIVATE
    PristonEngine)
add_test(NAME material-ownership COMMAND PristonMaterialOwnershipTests)

add_executable(PristonAnimationImageBoundsTests
    "${PROJECT_SOURCE_DIR}/tests/AnimationImageBoundsTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/assets/animation/HoAnimData.cpp")
target_link_libraries(PristonAnimationImageBoundsTests PRIVATE
    PristonEngine)
if(NOT WIN32)
    target_compile_options(PristonAnimationImageBoundsTests PRIVATE -include windows.h)
endif()
add_test(NAME animation-image-bounds COMMAND PristonAnimationImageBoundsTests)

if(TARGET PristonSdlHost)
    foreach(memory_test PristonLegacyAseMemoryTests PristonLegacyRecordBoundaryTests
                        PristonMaterialOwnershipTests PristonAnimationImageBoundsTests)
        target_link_libraries(${memory_test} PRIVATE PristonSdlHost)
    endforeach()
endif()
