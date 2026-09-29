include("${PROJECT_SOURCE_DIR}/cmake/GameSources.cmake")

include("${PROJECT_SOURCE_DIR}/cmake/Dependencies.cmake")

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

add_executable(PristonGlbExport "${PROJECT_SOURCE_DIR}/tools/GlbExport.cpp")
target_link_libraries(PristonGlbExport PRIVATE PristonEngine)

add_executable(PristonAssetInspect "${PROJECT_SOURCE_DIR}/tools/AssetInspect.cpp")
target_link_libraries(PristonAssetInspect PRIVATE PristonEngine)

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
    if(WIN32)
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE TRUE)
        target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/Resources/Script1.rc")
        target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/Resources")
    endif()
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/smLib3d"
        "${PROJECT_SOURCE_DIR}/Shared/src")
    target_link_libraries(${target} PRIVATE
        PristonBuildOptions
        PristonPlatform
        PristonEngine
        PristonSharedSupport
        Threads::Threads
        PristonSdlRuntime)
    target_compile_definitions(${target} PRIVATE SDL_MAIN_HANDLED=1)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /FIplatform/windows/LegacyHeaders.h)
    endif()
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
        ${PRISTON_FFMPEG_TARGET}
		${PRISTON_LUA_TARGET}
        ${PRISTON_CURL_TARGET}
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
        ${PRISTON_FFMPEG_TARGET}
        ${PRISTON_LUA_TARGET}
        ZLIB::ZLIB
        PristonServerDatabase)
    if(NOT WIN32)
        target_sources(PristonServer PRIVATE
            platform/posix/ServerMain.cpp
            platform/sdl/Capture.cpp)
    else()
        target_sources(PristonServer PRIVATE platform/windows/Capture.cpp)
    endif()
    target_compile_definitions(PristonServer PRIVATE _W_SERVER=1)
    if(PRISTON_DATABASE_BACKEND STREQUAL "sqlite")
        target_compile_definitions(PristonServer PRIVATE PRISTON_DATABASE_SQLITE=1)
    else()
        target_compile_definitions(PristonServer PRIVATE PRISTON_DATABASE_POSTGRESQL=1)
    endif()
endif()

include("${PROJECT_SOURCE_DIR}/cmake/GameplayTests.cmake")
