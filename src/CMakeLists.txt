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

function(priston_add_game_executable target role)
    set(role_sources ${PRISTON_ORIGINAL_SOURCES})
	list(APPEND role_sources ${PRISTON_SERVER_SOURCES})
    add_executable(${target} ${role_sources})
    if(WIN32)
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE TRUE)
        target_sources(${target} PRIVATE app/resources/Script1.rc)
        target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/app/resources")
    endif()
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/smLib3d")
    target_link_libraries(${target} PRIVATE
        PristonBuildOptions
        PristonPlatform
        PristonEngine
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

# A console program of the server role: the server's libraries, definitions and database sources.
function(priston_add_server_console_executable target)
    priston_add_game_executable(${target} Server)
    get_target_property(server_libraries PristonServer LINK_LIBRARIES)
    get_target_property(server_definitions PristonServer COMPILE_DEFINITIONS)
    target_link_libraries(${target} PRIVATE ${server_libraries})
    target_compile_definitions(${target} PRIVATE ${server_definitions})
    target_sources(${target} PRIVATE
        "${PROJECT_SOURCE_DIR}/src/Server/gameSQL.cpp"
        "${PROJECT_SOURCE_DIR}/src/Server/database/ServerPersistence.cpp")
    set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE FALSE)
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
        target_sources(PristonClient PRIVATE platform/sdl/ClientMain.cpp)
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
        target_sources(PristonServer PRIVATE platform/posix/ServerMain.cpp)
    endif()
    target_compile_definitions(PristonServer PRIVATE _W_SERVER=1)
    if(PRISTON_DATABASE_BACKEND STREQUAL "sqlite")
        target_compile_definitions(PristonServer PRIVATE PRISTON_DATABASE_SQLITE=1)
    else()
        target_compile_definitions(PristonServer PRIVATE PRISTON_DATABASE_POSTGRESQL=1)
    endif()

    # tools/balance runs the server's own item and stat rules through this console tool.
    priston_add_server_console_executable(PristonBalanceModel)
    target_sources(PristonBalanceModel PRIVATE "${PROJECT_SOURCE_DIR}/tools/BalanceModel.cpp")
    # Spawn points of a field's stage, walked with the actors' own collision.
    priston_add_server_console_executable(PristonFieldSpawns)
    target_sources(PristonFieldSpawns PRIVATE "${PROJECT_SOURCE_DIR}/tools/FieldSpawns.cpp")
endif()

include("${PROJECT_SOURCE_DIR}/cmake/GameplayTests.cmake")
