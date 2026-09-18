if(NOT BUILD_TESTING)
    return()
endif()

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
target_link_libraries(PristonModelGroupBoundaryTests PRIVATE PristonEngine PristonSharedSupport)
if(WIN32)
    target_sources(PristonModelGroupBoundaryTests PRIVATE "${PROJECT_SOURCE_DIR}/tests/WindowsEngineTestHost.cpp")
elseif(TARGET PristonSdlHost)
    target_link_libraries(PristonModelGroupBoundaryTests PRIVATE PristonSdlHost)
endif()
add_test(NAME model-group-boundary COMMAND PristonModelGroupBoundaryTests)
add_executable(PristonLegacyAssetCompatibilityTests "${PROJECT_SOURCE_DIR}/tests/LegacyAssetCompatibilityTests.cpp")
target_link_libraries(PristonLegacyAssetCompatibilityTests PRIVATE PristonEngine PristonSharedSupport)
if(WIN32)
    target_sources(PristonLegacyAssetCompatibilityTests PRIVATE "${PROJECT_SOURCE_DIR}/tests/WindowsEngineTestHost.cpp")
elseif(TARGET PristonSdlHost)
    target_link_libraries(PristonLegacyAssetCompatibilityTests PRIVATE PristonSdlHost)
endif()
add_test(NAME legacy-asset-compatibility COMMAND PristonLegacyAssetCompatibilityTests)
add_executable(PristonImageDecodeTests "${PROJECT_SOURCE_DIR}/tests/ImageDecodeTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/assets/textures/ImageDecode.cpp")
target_include_directories(PristonImageDecodeTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_features(PristonImageDecodeTests PRIVATE cxx_std_17)
add_test(NAME image-decode COMMAND PristonImageDecodeTests)
set(thorn_crawler_dir "${PROJECT_SOURCE_DIR}/bin/Server/char/monster/Monthorncrowler")
if(EXISTS "${thorn_crawler_dir}/Monthorncrowler.inx" AND
   EXISTS "${thorn_crawler_dir}/monthorncrowler.smd" AND
   EXISTS "${thorn_crawler_dir}/monthorncrowler.smb")
    add_test(NAME thorn-crawler-assets COMMAND PristonModelGroupBoundaryTests "${thorn_crawler_dir}")
endif()

add_executable(PristonLegacyAseMemoryTests "${PROJECT_SOURCE_DIR}/tests/LegacyAseMemoryTests.cpp")
target_link_libraries(PristonLegacyAseMemoryTests PRIVATE
    PristonEngine PristonSharedSupport)
add_test(NAME legacy-ase-memory COMMAND PristonLegacyAseMemoryTests)
set_tests_properties(legacy-ase-memory PROPERTIES TIMEOUT 30)

add_executable(PristonRenderBufferBoundsTests "${PROJECT_SOURCE_DIR}/tests/RenderBufferBoundsTests.cpp")
target_include_directories(PristonRenderBufferBoundsTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
add_test(NAME render-buffer-bounds COMMAND PristonRenderBufferBoundsTests)

add_executable(PristonLegacyRecordBoundaryTests
    "${PROJECT_SOURCE_DIR}/tests/LegacyRecordBoundaryTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/serialization/LegacyRecordData.cpp")
target_link_libraries(PristonLegacyRecordBoundaryTests PRIVATE
    PristonEngine PristonSharedSupport)
add_test(NAME legacy-record-boundary COMMAND PristonLegacyRecordBoundaryTests)
if(NOT WIN32)
    # Match the compatibility include contract of the existing game targets.
    target_compile_options(PristonLegacyRecordBoundaryTests PRIVATE -include windows.h)
endif()

add_executable(PristonMaterialOwnershipTests "${PROJECT_SOURCE_DIR}/tests/MaterialOwnershipTests.cpp")
target_link_libraries(PristonMaterialOwnershipTests PRIVATE
    PristonEngine PristonSharedSupport)
add_test(NAME material-ownership COMMAND PristonMaterialOwnershipTests)

add_executable(PristonAnimationImageBoundsTests
    "${PROJECT_SOURCE_DIR}/tests/AnimationImageBoundsTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/assets/animation/HoAnimData.cpp")
target_link_libraries(PristonAnimationImageBoundsTests PRIVATE
    PristonEngine PristonSharedSupport)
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
