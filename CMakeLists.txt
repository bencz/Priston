cmake_minimum_required(VERSION 3.21)

project(PristonTale VERSION 0.1.0 LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "PristonClient and PristonServer require a 64-bit toolchain. "
        "The size of data stored in legacy files and network packets is handled "
        "explicitly and must not follow the host pointer size.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PRISTON_BUILD_CLIENT "Build the game client" ON)
option(PRISTON_BUILD_SERVER "Build the game server" ON)
option(PRISTON_BUILD_TOOLS "Build the optional asset conversion tool" OFF)
option(PRISTON_ENABLE_X86_SIMD "Enable runtime-dispatched x86 SIMD paths" ON)
option(PRISTON_ENABLE_PROJECTED_PROFILING "Compile fine per-call projected geometry CPU instrumentation" OFF)
option(PRISTON_ENABLE_LEGACY_VOICE_CHAT
    "Build the Windows-only vrun.dat voice-chat integration" OFF)

if(PRISTON_ENABLE_LEGACY_VOICE_CHAT AND NOT WIN32)
    message(FATAL_ERROR
        "The legacy voice-chat companion communicates through Win32 window "
        "messages and is available only for Windows builds")
endif()

set(PRISTON_RENDER_BACKEND "opengl" CACHE STRING
    "Client rendering backend (opengl or d3d11)")
set_property(CACHE PRISTON_RENDER_BACKEND PROPERTY STRINGS opengl d3d11)

set(PRISTON_DATABASE_BACKEND "sqlite" CACHE STRING
    "Server database backend (sqlite or postgresql)")
set_property(CACHE PRISTON_DATABASE_BACKEND PROPERTY STRINGS sqlite postgresql)

if(PRISTON_RENDER_BACKEND STREQUAL "d3d11" AND NOT WIN32)
    message(FATAL_ERROR "The d3d11 renderer is available only on Windows")
elseif(NOT PRISTON_RENDER_BACKEND STREQUAL "opengl" AND
       NOT PRISTON_RENDER_BACKEND STREQUAL "d3d11")
    message(FATAL_ERROR "Unknown renderer '${PRISTON_RENDER_BACKEND}'")
endif()

if(NOT PRISTON_DATABASE_BACKEND STREQUAL "sqlite" AND
   NOT PRISTON_DATABASE_BACKEND STREQUAL "postgresql")
    message(FATAL_ERROR "Unknown database backend '${PRISTON_DATABASE_BACKEND}'")
endif()

find_package(Threads REQUIRED)

add_library(PristonBuildOptions INTERFACE)
target_compile_features(PristonBuildOptions INTERFACE cxx_std_17)
target_compile_definitions(PristonBuildOptions INTERFACE
    _LANGUAGE_ENGLISH
    _LANGUAGE_ENGLISH_FIELDLEVEL
    $<$<BOOL:${PRISTON_ENABLE_X86_SIMD}>:PRISTON_ENABLE_X86_SIMD=1>
    $<$<PLATFORM_ID:Windows>:WIN32;_WINDOWS;NOMINMAX;WIN32_LEAN_AND_MEAN;_CRT_SECURE_NO_WARNINGS>)

if(MSVC)
    # Match the legacy string-literal compatibility used by the GCC build.
    target_compile_options(PristonBuildOptions INTERFACE /W3 /permissive- /Zc:strictStrings- /MP4)
else()
    # The original code predates current warning sets. Warnings remain visible
    # while the port replaces each platform-dependent boundary.
    target_compile_options(PristonBuildOptions INTERFACE
        -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare
        -Wno-write-strings)
endif()

include(cmake/RuntimeDirectories.cmake)
include(CTest)
option(PRISTON_BUILD_GAMEPLAY_TESTS "Build client/server gameplay regression hosts" OFF)
add_subdirectory(src)
if(BUILD_TESTING AND NOT WIN32)
    add_executable(PristonChatTextLayoutTests tests/ChatTextLayoutTests.cpp)
    target_include_directories(PristonChatTextLayoutTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    add_test(NAME chat-text-layout COMMAND PristonChatTextLayoutTests)

    set(mechanician_index "${PROJECT_SOURCE_DIR}/bin/Client/char/tmABCD/M1Bip.inx")
    set(original_index "${PROJECT_SOURCE_DIR}/bin/Client/char/monster/Buma/Monbuma-boss.inx")
    if(EXISTS "${mechanician_index}" AND EXISTS "${original_index}")
        add_executable(PristonModelIndexTests tests/ModelIndexTests.cpp)
        target_link_libraries(PristonModelIndexTests PRIVATE PristonEngine)
        add_test(NAME mechanic-claw-animation-index COMMAND PristonModelIndexTests
            "${mechanician_index}" "${original_index}")
    endif()

    add_executable(PristonLegacyThreadTests tests/LegacyThreadTests.cpp)
    target_link_libraries(PristonLegacyThreadTests PRIVATE PristonPlatform Threads::Threads)
    add_test(NAME legacy-thread-wakeup COMMAND PristonLegacyThreadTests)
    set_tests_properties(legacy-thread-wakeup PROPERTIES TIMEOUT 5)

    add_executable(PristonFileApiTests tests/FileApiTests.cpp)
    target_link_libraries(PristonFileApiTests PRIVATE PristonPlatform)
    add_test(NAME legacy-file-read COMMAND PristonFileApiTests)

    set(pattern_fixture_dir "${PROJECT_SOURCE_DIR}/bin/Server/char")
    if(EXISTS "${pattern_fixture_dir}/npc/phl/phl.smd" AND
       EXISTS "${pattern_fixture_dir}/monster/MPThell/MPThellbeast.smd" AND
       EXISTS "${pattern_fixture_dir}/monster/RPThell/RPThellbeast.smd")
        add_executable(PristonLegacyPatternTests tests/LegacyPatternTests.cpp)
        target_link_libraries(PristonLegacyPatternTests PRIVATE
            PristonEngine PristonSharedSupport PristonSdlHost)
        add_test(NAME legacy-pattern-materials COMMAND PristonLegacyPatternTests
            "${pattern_fixture_dir}/npc/phl/phl.smd"
            "${pattern_fixture_dir}/monster/MPThell/MPThellbeast.smd"
            "${pattern_fixture_dir}/monster/RPThell/RPThellbeast.smd")
    endif()
endif()

include(cmake/StageAMetricsTests.cmake)
include(cmake/MemoryBoundaryTests.cmake)
include(cmake/RenderDomainTests.cmake)

if(BUILD_TESTING AND WIN32)
    foreach(engine_test PristonLegacyAseMemoryTests PristonMaterialOwnershipTests
                        PristonAnimationImageBoundsTests
                        PristonRenderDebugOverlayTests PristonShadowBatchStateTests
                        PristonWorldBatchStateTests)
        target_sources(${engine_test} PRIVATE tests/WindowsEngineTestHost.cpp)
    endforeach()
endif()
