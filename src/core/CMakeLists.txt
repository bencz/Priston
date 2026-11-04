add_library(PristonEngineCore STATIC
    AngleTables.cpp
    GameMath.cpp
    Random.cpp
    CpuFeatures.cpp
    diagnostics/Log.cpp
    diagnostics/GameLog.cpp
    jobs/JobSystem.cpp
    text/ScriptTokens.cpp)

target_include_directories(PristonEngineCore PUBLIC
    "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonEngineCore PUBLIC
    PristonBuildOptions
    PristonPlatform
    Threads::Threads)
