find_package(ZLIB REQUIRED)

if(MSVC)
    find_package(CURL REQUIRED)
    find_package(Lua 5.2 REQUIRED)
    find_package(FFMPEG REQUIRED)

    add_library(PristonLua INTERFACE)
    target_include_directories(PristonLua INTERFACE "${LUA_INCLUDE_DIR}")
    target_link_libraries(PristonLua INTERFACE ${LUA_LIBRARIES})
    add_library(PristonFFmpeg INTERFACE)
    target_include_directories(PristonFFmpeg INTERFACE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(PristonFFmpeg INTERFACE ${FFMPEG_LIBRARIES})
    set(PRISTON_CURL_TARGET CURL::libcurl)
    set(PRISTON_LUA_TARGET PristonLua)
    set(PRISTON_FFMPEG_TARGET PristonFFmpeg)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PRISTON_CURL REQUIRED IMPORTED_TARGET libcurl)
    pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
        libavformat libavcodec libavutil libswscale libswresample)
    pkg_check_modules(PRISTON_LUA REQUIRED IMPORTED_TARGET lua)
    set(PRISTON_CURL_TARGET PkgConfig::PRISTON_CURL)
    set(PRISTON_LUA_TARGET PkgConfig::PRISTON_LUA)
    set(PRISTON_FFMPEG_TARGET PkgConfig::FFMPEG)
endif()

# SDL provides audio (Dxwav, ParkDXPlayer) everywhere and the window, input
# and Vulkan surface outside Windows.
find_package(SDL2 CONFIG QUIET)
if(NOT TARGET SDL2::SDL2)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    add_library(SDL2::SDL2 ALIAS PkgConfig::SDL2)
endif()

# Outside Windows the GDI text emulation rasterizes fonts with FreeType.
if(NOT WIN32)
    find_package(Freetype REQUIRED)
endif()
