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
option(PRISTON_ENABLE_X86_SIMD "Build the x86 vector kernels (SSE2 to AVX-512, chosen at run time by the CPU)" ON)
option(PRISTON_ENABLE_PROJECTED_PROFILING "Compile fine per-call projected geometry CPU instrumentation" OFF)
option(PRISTON_ENABLE_LEGACY_VOICE_CHAT
    "Build the Windows-only vrun.dat voice-chat integration" OFF)

if(PRISTON_ENABLE_LEGACY_VOICE_CHAT AND NOT WIN32)
    message(FATAL_ERROR
        "The legacy voice-chat companion communicates through Win32 window "
        "messages and is available only for Windows builds")
endif()

set(PRISTON_DATABASE_BACKEND "sqlite" CACHE STRING
    "Server database backend (sqlite or postgresql)")
set_property(CACHE PRISTON_DATABASE_BACKEND PROPERTY STRINGS sqlite postgresql)

if(NOT PRISTON_DATABASE_BACKEND STREQUAL "sqlite" AND
   NOT PRISTON_DATABASE_BACKEND STREQUAL "postgresql")
    message(FATAL_ERROR "Unknown database backend '${PRISTON_DATABASE_BACKEND}'")
endif()

find_package(Threads REQUIRED)

add_library(PristonBuildOptions INTERFACE)
target_compile_features(PristonBuildOptions INTERFACE cxx_std_17)
target_compile_definitions(PristonBuildOptions INTERFACE
    $<$<PLATFORM_ID:Windows>:WIN32;_WINDOWS;NOMINMAX;WIN32_LEAN_AND_MEAN;_CRT_SECURE_NO_WARNINGS>)

if(MSVC)
    # Match the legacy string-literal compatibility used by the GCC build.
    target_compile_options(PristonBuildOptions INTERFACE /W3 /permissive- /Zc:strictStrings- /MP4)
    # The sources are ASCII or CP949 (source-encoding test); their Korean literals are compared with CP949 data, so
    # they are read and compiled as CP949 whatever the build machine's code page. /utf-8 would re-encode them.
    add_compile_options(/source-charset:.949 /execution-charset:.949)
    # The project's sources build without a warning: a new one fails the build. Format strings (C4473-C4478),
    # pointers cut to integers (C4311, C4312, C4302) and text the code page cannot hold (C4566, C4819, C4828) are
    # errors even where a target relaxes /WX.
    add_compile_options(/WX /we4473 /we4474 /we4475 /we4476 /we4477 /we4478 /we4311 /we4312 /we4302
        /we4566 /we4819 /we4828)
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
if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        set(PRISTON_TEST_PYTHON "${Python3_EXECUTABLE}")
    else()
        # Python tests stay registered and fail as not run instead of disappearing.
        set(PRISTON_TEST_PYTHON "python3-not-found")
    endif()
endif()
add_subdirectory(src)
if(BUILD_TESTING AND NOT WIN32)
    add_executable(PristonChatTextLayoutTests tests/ChatTextLayoutTests.cpp)
    target_include_directories(PristonChatTextLayoutTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
    add_test(NAME chat-text-layout COMMAND PristonChatTextLayoutTests)

    set(mechanician_index "${PRISTON_TEST_CLIENT_DIR}/char/tmABCD/M1Bip.inx")
    set(original_index "${PRISTON_TEST_CLIENT_DIR}/char/monster/Buma/Monbuma-boss.inx")
    add_executable(PristonModelIndexTests tests/ModelIndexTests.cpp)
    target_link_libraries(PristonModelIndexTests PRIVATE PristonEngine)
    add_test(NAME mechanic-claw-animation-index COMMAND PristonModelIndexTests
        "${mechanician_index}" "${original_index}")
    set_tests_properties(mechanic-claw-animation-index PROPERTIES
        REQUIRED_FILES "${mechanician_index};${original_index}")

    add_executable(PristonLegacyThreadTests tests/LegacyThreadTests.cpp)
    target_link_libraries(PristonLegacyThreadTests PRIVATE PristonPlatform Threads::Threads)
    add_test(NAME legacy-thread-wakeup COMMAND PristonLegacyThreadTests)
    set_tests_properties(legacy-thread-wakeup PROPERTIES TIMEOUT 5)

    add_executable(PristonFileApiTests tests/FileApiTests.cpp)
    target_link_libraries(PristonFileApiTests PRIVATE PristonPlatform)
    add_test(NAME legacy-file-read COMMAND PristonFileApiTests)

    set(pattern_fixture_dir "${PRISTON_TEST_SERVER_DIR}/char")
    set(pattern_fixtures
        "${pattern_fixture_dir}/npc/phl/phl.smd"
        "${pattern_fixture_dir}/monster/MPThell/MPThellbeast.smd"
        "${pattern_fixture_dir}/monster/RPThell/RPThellbeast.smd")
    add_executable(PristonLegacyPatternTests tests/LegacyPatternTests.cpp)
    target_link_libraries(PristonLegacyPatternTests PRIVATE
        PristonEngine PristonSdlHost)
    add_test(NAME legacy-pattern-materials COMMAND PristonLegacyPatternTests ${pattern_fixtures})
    set_tests_properties(legacy-pattern-materials PROPERTIES REQUIRED_FILES "${pattern_fixtures}")
endif()

include(cmake/StageAMetricsTests.cmake)
if(BUILD_TESTING)
    add_executable(PristonJobSystemTests tests/JobSystemTests.cpp)
    target_link_libraries(PristonJobSystemTests PRIVATE PristonEngineCore)
    add_test(NAME job-system COMMAND PristonJobSystemTests)
    set_tests_properties(job-system PROPERTIES TIMEOUT 60)
endif()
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
