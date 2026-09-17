file(GLOB PRISTON_SMLIB_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/smLib3d/*.cpp")

add_library(PristonEngine STATIC
    scene/RenderSystem.cpp
    scene/ShadowBatchState.cpp
    scene/ShadowFrameResources.cpp
    scene/WorldBatchState.cpp
    scene/WorldFrameResources.cpp
    scene/SceneCommands.cpp
    scene/ClipVolume.cpp
    scene/SkinnedBounds.cpp
    passes/WorldPass.cpp
    passes/SceneReplayPass.cpp
    passes/DirectionalShadowPass.cpp
    passes/PresentationPass.cpp
    ${PRISTON_SMLIB_SOURCES}
    profiling/FrameMetrics.cpp
    resources/CaptureImage.cpp
    ../compat/render/GameFilterEffect.cpp
    ../compat/render/GameRenderDevice.cpp
    ../assets/textures/ImageDecode.cpp
    scene/RenderMath.cpp
    scene/RenderMesh.cpp
    ../presentation/ui/RenderDebugOverlay.cpp
    ../presentation/PresentationSettings.cpp
    ../presentation/ui/UiBitmapFont.cpp)

target_compile_definitions(PristonEngine PUBLIC
    PRISTON_METRICS_COMPILER="${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
    PRISTON_METRICS_BUILD_TYPE="$<CONFIG>")

target_include_directories(PristonEngine PUBLIC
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
        backends/opengl/OpenGLGpuFrameProfiler.cpp
        backends/opengl/OpenGLFunctions.cpp
        backends/opengl/OpenGLActorResources.cpp
        backends/opengl/OpenGLFilterEffect.cpp
        backends/opengl/OpenGLMesh.cpp
        backends/opengl/OpenGLProjectedPrimitiveRenderer.cpp
        backends/opengl/OpenGLRenderBackend.cpp
        backends/opengl/OpenGLShadowMap.cpp
        backends/opengl/OpenGLStageRenderer.cpp
        backends/opengl/OpenGLStageResources.cpp
        backends/opengl/OpenGLTextureCache.cpp
        backends/opengl/OpenGLUiRenderer.cpp
        backends/opengl/OpenGLUiTextureCache.cpp
        backends/opengl/OpenGLVertexArray.cpp)
    target_link_libraries(PristonEngine PUBLIC
        SDL2::SDL2
        OpenGL::GL
        Freetype::Freetype)
elseif(PRISTON_RENDER_BACKEND STREQUAL "d3d11")
    target_compile_definitions(PristonEngine PUBLIC PRISTON_RENDER_D3D11=1)
    target_sources(PristonEngine PRIVATE
        backends/d3d11/D3D11GpuFrameProfiler.cpp
        backends/d3d11/D3D11ActorResources.cpp
        backends/d3d11/D3D11FilterEffect.cpp
        backends/d3d11/D3D11Mesh.cpp
        backends/d3d11/D3D11ProjectedPrimitiveRenderer.cpp
        backends/d3d11/D3D11RenderBackend.cpp
        backends/d3d11/D3D11ShadowMap.cpp
        backends/d3d11/D3D11StageRenderer.cpp
        backends/d3d11/D3D11StageResources.cpp
        backends/d3d11/D3D11TextureCache.cpp
        backends/d3d11/D3D11UiRenderer.cpp
        backends/d3d11/D3D11UiTextureCache.cpp)
    target_link_libraries(PristonEngine PUBLIC
        d3d11 dxgi d3dcompiler windowscodecs winmm shlwapi user32 gdi32 ole32)
endif()

# Source files are embedded during configuration: installed clients need no
# shader lookup path, and running from another working directory is equivalent.
include("${PROJECT_SOURCE_DIR}/cmake/EmbedRenderShaders.cmake")
file(GLOB PRISTON_RENDER_SHADER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/glsl/*.glsl"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/hlsl/*.hlsl")
priston_embed_render_shaders(PristonEngine
    HEADER priston_render_shaders.h
    SOURCES ${PRISTON_RENDER_SHADER_SOURCES})
