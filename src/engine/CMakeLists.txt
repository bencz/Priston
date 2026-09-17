add_library(PristonEngineCore STATIC
    Core/CpuFeatures.cpp
    Log/Log.cpp)

target_include_directories(PristonEngineCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonEngineCore PUBLIC
    PristonBuildOptions
    PristonPlatform)

file(GLOB PRISTON_SMLIB_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/smLib3d/*.cpp")

add_library(PristonEngine STATIC
    ${PRISTON_SMLIB_SOURCES}
    Render/profiling/FrameMetrics.cpp
    Render/CaptureImage.cpp
    Render/GameFilterEffect.cpp
    Render/GameRenderDevice.cpp
    Render/ImageDecode.cpp
    Render/RenderMath.cpp
    Render/RenderMesh.cpp
    Render/UiBitmapFont.cpp)

target_compile_definitions(PristonEngine PUBLIC
    PRISTON_METRICS_COMPILER="${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
    PRISTON_METRICS_BUILD_TYPE="$<CONFIG>")

target_include_directories(PristonEngine PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/src/smLib3d")
target_link_libraries(PristonEngine PUBLIC
    PristonBuildOptions
    PristonPlatform
    PristonEngineCore)

if(PRISTON_RENDER_BACKEND STREQUAL "opengl")
    find_package(OpenGL REQUIRED)
    find_package(Freetype REQUIRED)
    find_package(SDL2 CONFIG QUIET)
    if(NOT TARGET SDL2::SDL2)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
        add_library(SDL2::SDL2 ALIAS PkgConfig::SDL2)
    endif()

    target_compile_definitions(PristonEngine PUBLIC
        PRISTON_RENDER_OPENGL=1
        SDL_MAIN_HANDLED=1)
    target_sources(PristonEngine PRIVATE
        Render/opengl/OpenGLGpuFrameProfiler.cpp
        Render/opengl/OpenGLFunctions.cpp
        Render/opengl/OpenGLActorResources.cpp
        Render/opengl/OpenGLFilterEffect.cpp
        Render/opengl/OpenGLMesh.cpp
		Render/opengl/OpenGLProjectedPrimitiveRenderer.cpp
        Render/opengl/OpenGLRenderBackend.cpp
		Render/opengl/OpenGLShadowMap.cpp
        Render/opengl/OpenGLStageRenderer.cpp
        Render/opengl/OpenGLStageResources.cpp
        Render/opengl/OpenGLTextureCache.cpp
        Render/opengl/OpenGLUiRenderer.cpp
        Render/opengl/OpenGLUiTextureCache.cpp
        Render/opengl/OpenGLVertexArray.cpp)
    target_link_libraries(PristonEngine PUBLIC
        SDL2::SDL2
        OpenGL::GL
        Freetype::Freetype)
elseif(PRISTON_RENDER_BACKEND STREQUAL "d3d11")
    target_compile_definitions(PristonEngine PUBLIC PRISTON_RENDER_D3D11=1)
    target_sources(PristonEngine PRIVATE
        Render/d3d/D3D11GpuFrameProfiler.cpp
        Render/d3d/D3D11ActorResources.cpp
        Render/d3d/D3D11FilterEffect.cpp
        Render/d3d/D3D11Mesh.cpp
		Render/d3d/D3D11ProjectedPrimitiveRenderer.cpp
        Render/d3d/D3D11RenderBackend.cpp
		Render/d3d/D3D11ShadowMap.cpp
        Render/d3d/D3D11StageRenderer.cpp
        Render/d3d/D3D11StageResources.cpp
        Render/d3d/D3D11TextureCache.cpp
        Render/d3d/D3D11UiRenderer.cpp
        Render/d3d/D3D11UiTextureCache.cpp)
    target_link_libraries(PristonEngine PUBLIC
        d3d11 dxgi d3dcompiler windowscodecs winmm shlwapi user32 gdi32 ole32)
endif()
