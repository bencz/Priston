add_library(PristonPlatform STATIC
    common/AssetPath.cpp
    common/Directory.cpp
    common/Http.cpp
    common/ServerConsole.cpp)

add_library(PristonSdlRuntime INTERFACE)
target_include_directories(PristonSdlRuntime INTERFACE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonSdlRuntime INTERFACE SDL2::SDL2)

if(WIN32)
    target_sources(PristonPlatform PRIVATE
        windows/AtomicFile.cpp
        windows/CrashHandler.cpp
        windows/Display.cpp
        windows/Network.cpp
        windows/FileSystem.cpp
        windows/System.cpp)
else()
    target_sources(PristonPlatform PRIVATE
        win32_compat/FileApi.cpp
        win32_compat/Imm.cpp
		win32_compat/Profile.cpp
        win32_compat/ThreadApi.cpp
        win32_compat/Winsock.cpp
        posix/AtomicFile.cpp
        posix/CrashHandler.cpp
        posix/FileSystem.cpp
        posix/Network.cpp
        posix/System.cpp)
endif()

target_include_directories(PristonPlatform PUBLIC
    "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(PristonPlatform PUBLIC
    PristonBuildOptions
    ${PRISTON_CURL_TARGET})

if(WIN32)
    # Native gameplay/effect clocks use timeGetTime with either renderer.
    target_link_libraries(PristonPlatform PUBLIC dbghelp ws2_32 winmm)
endif()

if(NOT WIN32 AND PRISTON_RENDER_BACKEND STREQUAL "opengl")
    add_library(PristonSdlHost STATIC
        sdl/Dialogs.cpp
        sdl/Input.cpp
        sdl/Window.cpp)
    target_include_directories(PristonSdlHost PUBLIC
        "${PROJECT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/win32_compat")
    target_link_libraries(PristonSdlHost PUBLIC
        PristonPlatform
        SDL2::SDL2)
endif()
