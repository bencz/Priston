# Keep the original translation-unit inventory intact during the first porting
# stage. Both historical executables were built from this inventory; _W_SERVER
# selects the server behavior inside the original source.
file(GLOB_RECURSE PRISTON_ORIGINAL_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.CPP")

# Server translation units also contain definitions used by the original
# client build, including clan state, event state and shared validation rules.
# Keep the original define-selected inventory intact during domain migration;
# folder organization does not partition the client/server implementations.
set(PRISTON_SERVER_SOURCES ${PRISTON_ORIGINAL_SOURCES})
list(FILTER PRISTON_SERVER_SOURCES INCLUDE REGEX "/Server/")
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/Server/")

# smtoase was an unrelated experiment. The remaining exclusions are obsolete
# client-integrity/anticheat implementations whose removal is part of the port.
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/smtoase/")
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/checkdll\\.cpp$")
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/cracker\\.cpp$")
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/Sound/Wave\\.cpp$")
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/avictrl\\.cpp$")
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/mini_dump\\.cpp$")
if(NOT PRISTON_ENABLE_LEGACY_VOICE_CHAT)
    list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/TJBOY/Ygy/")
    list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/TJBOY/park/MicVolume\\.cpp$")
endif()
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/Server/ClientFuncPos\\.cpp$")
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/platform/")
# Engine-owned domains retain their original library target membership.
foreach(domain core render assets presentation compat)
    list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/${domain}/")
endforeach()
list(FILTER PRISTON_ORIGINAL_SOURCES EXCLUDE REGEX "/smLib3d/")
find_package(PkgConfig REQUIRED)
find_package(ZLIB REQUIRED)
pkg_check_modules(PRISTON_CURL REQUIRED IMPORTED_TARGET libcurl)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavformat libavcodec libavutil libswscale libswresample)
pkg_check_modules(PRISTON_LUA REQUIRED IMPORTED_TARGET lua)

list(FILTER PRISTON_SERVER_SOURCES EXCLUDE REGEX "/Server/ClientFuncPos\.cpp$")
list(FILTER PRISTON_SERVER_SOURCES EXCLUDE REGEX "/Server/DllServer\.cpp$")
list(FILTER PRISTON_SERVER_SOURCES EXCLUDE REGEX "/Server/gameSQL\.cpp$")
list(FILTER PRISTON_SERVER_SOURCES EXCLUDE REGEX "/Server/database/")

add_subdirectory(platform)
add_subdirectory(core)
add_subdirectory(render)

add_library(PristonServerDatabase STATIC
    Server/database/Database.cpp
    Server/database/AccountRepository.cpp
    Server/database/GameDatabase.cpp
    Server/database/DatabaseQueue.cpp)
target_include_directories(PristonServerDatabase PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PristonServerDatabase PUBLIC PristonBuildOptions Threads::Threads)

if(PRISTON_DATABASE_BACKEND STREQUAL "sqlite")
    find_package(SQLite3 3.38 REQUIRED)
    target_sources(PristonServerDatabase PRIVATE Server/database/SqliteDatabase.cpp)
    if(TARGET SQLite3::SQLite3)
        target_link_libraries(PristonServerDatabase PRIVATE SQLite3::SQLite3)
    else()
        target_link_libraries(PristonServerDatabase PRIVATE SQLite::SQLite3)
    endif()
else()
    find_package(PostgreSQL REQUIRED)
    target_sources(PristonServerDatabase PRIVATE Server/database/PostgresDatabase.cpp)
    target_link_libraries(PristonServerDatabase PRIVATE PostgreSQL::PostgreSQL)
endif()

if(WIN32)
    target_sources(PristonServerDatabase PRIVATE platform/windows/Crypto.cpp)
    target_link_libraries(PristonServerDatabase PRIVATE bcrypt)
elseif(APPLE)
    target_sources(PristonServerDatabase PRIVATE platform/macos/Crypto.cpp)
    target_link_libraries(PristonServerDatabase PRIVATE "-framework Security" "-framework CoreFoundation")
else()
    find_package(OpenSSL REQUIRED COMPONENTS Crypto)
    target_sources(PristonServerDatabase PRIVATE platform/linux/Crypto.cpp)
    target_link_libraries(PristonServerDatabase PRIVATE OpenSSL::Crypto)
endif()

add_executable(PristonDatabaseTool "${PROJECT_SOURCE_DIR}/tools/DatabaseTool.cpp")
target_link_libraries(PristonDatabaseTool PRIVATE PristonServerDatabase)
priston_set_runtime_directory(PristonDatabaseTool Server)

add_library(PristonSharedSupport STATIC
    "${PROJECT_SOURCE_DIR}/Shared/src/Utils/utils_exception.cpp"
    "${PROJECT_SOURCE_DIR}/Shared/src/Utils/utils_logging.cpp"
    "${PROJECT_SOURCE_DIR}/Shared/src/Utils/utils_string.cpp"
    "${PROJECT_SOURCE_DIR}/Shared/src/Utils/utils_testing.cpp")
target_include_directories(PristonSharedSupport PUBLIC
    "${PROJECT_SOURCE_DIR}/Shared/src"
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PristonSharedSupport PUBLIC
    PristonBuildOptions
    PristonPlatform
    PristonEngineCore)

function(priston_add_game_executable target role)
    set(role_sources ${PRISTON_ORIGINAL_SOURCES})
	list(APPEND role_sources ${PRISTON_SERVER_SOURCES})
    add_executable(${target} ${role_sources})
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
		"${CMAKE_CURRENT_SOURCE_DIR}/sinbaram"
        "${CMAKE_CURRENT_SOURCE_DIR}/smLib3d"
        "${PROJECT_SOURCE_DIR}/Shared/src")
    target_link_libraries(${target} PRIVATE
        PristonBuildOptions
        PristonPlatform
        PristonEngine
        PristonSharedSupport
        Threads::Threads)
    if(PRISTON_ENABLE_LEGACY_VOICE_CHAT)
        target_compile_definitions(${target} PRIVATE
            PRISTON_ENABLE_LEGACY_VOICE_CHAT=1)
    endif()
    if(NOT WIN32)
        target_include_directories(${target} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32_compat")
        target_compile_options(${target} PRIVATE -include windows.h)
        target_link_libraries(${target} PRIVATE PristonSdlHost)
    endif()
    priston_set_runtime_directory(${target} ${role})
endfunction()

if(PRISTON_BUILD_CLIENT)
    priston_add_game_executable(PristonClient Client)
    target_link_libraries(PristonClient PRIVATE
        PkgConfig::FFMPEG
		PkgConfig::PRISTON_LUA
        PkgConfig::PRISTON_CURL
        ZLIB::ZLIB
		PristonServerDatabase)
	target_sources(PristonClient PRIVATE
		Server/database/ServerPersistence.cpp)
    if(NOT WIN32)
        target_sources(PristonClient PRIVATE
            platform/sdl/Capture.cpp
            platform/sdl/ClientMain.cpp)
    else()
        target_sources(PristonClient PRIVATE platform/windows/Capture.cpp)
    endif()
    if(PRISTON_RENDER_BACKEND STREQUAL "opengl")
        target_compile_definitions(PristonClient PRIVATE PRISTON_RENDER_OPENGL=1)
    else()
        target_compile_definitions(PristonClient PRIVATE PRISTON_RENDER_D3D11=1)
    endif()
endif()

if(PRISTON_BUILD_SERVER)
    priston_add_game_executable(PristonServer Server)
    target_sources(PristonServer PRIVATE
        Server/gameSQL.cpp
        Server/database/ServerPersistence.cpp)
    # Both roles retain the original define-selected movie and Lua units.
    # Domain migration preserves that inventory and its real dependencies.
    target_link_libraries(PristonServer PRIVATE
        PkgConfig::FFMPEG
        PkgConfig::PRISTON_LUA
        ZLIB::ZLIB
        PristonServerDatabase)
    if(NOT WIN32)
        target_sources(PristonServer PRIVATE
            platform/posix/ServerMain.cpp
            platform/sdl/Capture.cpp)
    endif()
    target_compile_definitions(PristonServer PRIVATE _W_SERVER=1)
    if(PRISTON_DATABASE_BACKEND STREQUAL "sqlite")
        target_compile_definitions(PristonServer PRIVATE PRISTON_DATABASE_SQLITE=1)
    else()
        target_compile_definitions(PristonServer PRIVATE PRISTON_DATABASE_POSTGRESQL=1)
    endif()
endif()
