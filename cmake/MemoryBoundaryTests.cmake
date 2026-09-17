if(NOT BUILD_TESTING)
    return()
endif()

add_executable(PristonSdlSubsystemLifetimeTests "${PROJECT_SOURCE_DIR}/tests/SdlSubsystemLifetimeTests.cpp")
target_compile_definitions(PristonSdlSubsystemLifetimeTests PRIVATE SDL_MAIN_HANDLED=1)
target_link_libraries(PristonSdlSubsystemLifetimeTests PRIVATE PristonSdlRuntime)
add_test(NAME sdl-subsystem-lifetime COMMAND PristonSdlSubsystemLifetimeTests)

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
