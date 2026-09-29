include("${PROJECT_SOURCE_DIR}/cmake/MeshSources.cmake")

add_library(PristonEngine STATIC
    scene/RenderSystem.cpp
    scene/ShadowBatchState.cpp
    scene/ShadowFrameResources.cpp
    scene/WorldBatchState.cpp
    scene/WorldFrameResources.cpp
    scene/SceneCommands.cpp
    scene/ClipVolume.cpp
    scene/SkinnedBounds.cpp
    scene/MeshLod.cpp
    passes/WorldPass.cpp
    passes/SceneReplayPass.cpp
    passes/DirectionalShadowPass.cpp
    passes/PointShadowPass.cpp
    passes/PresentationPass.cpp
    passes/EnvironmentProbePass.cpp
    ${PRISTON_SMLIB_SOURCES}
    profiling/FrameMetrics.cpp
    resources/CaptureImage.cpp
    shared/TexturePixels.cpp
    shared/AssetTexturePreparation.cpp
    shared/EnvironmentProbe.cpp
    shared/LightClusters.cpp
    ../compat/render/GameFilterEffect.cpp
    bridge/GameRenderDevice.cpp
    ../assets/textures/ImageDecode.cpp
    ../assets/textures/BlockCompression.cpp
    ../assets/textures/CompressedTextureFile.cpp
    materials/EffectMaterials.cpp
    scene/ProjectedGeometry.cpp
    scene/RenderMath.cpp
    scene/RenderMesh.cpp
    scene/AssetMesh.cpp
    ../presentation/ui/RenderDebugOverlay.cpp
    ../presentation/PresentationSettings.cpp
    ../presentation/ui/UiBitmapFont.cpp)

target_compile_definitions(PristonEngine PUBLIC
    PRISTON_METRICS_COMPILER="${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
    PRISTON_METRICS_BUILD_TYPE="$<CONFIG>")
target_compile_definitions(PristonEngine PRIVATE
    $<$<BOOL:${PRISTON_ENABLE_PROJECTED_PROFILING}>:PRISTON_ENABLE_PROJECTED_PROFILING=1>)

target_include_directories(PristonEngine PUBLIC
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/include"
    "${PROJECT_SOURCE_DIR}/src/smLib3d")
target_include_directories(PristonEngine PRIVATE
    "${PROJECT_SOURCE_DIR}/src/smLib3d/third_party/stb")

# Keep vendor implementation diagnostics local to their translation units.
set_source_files_properties(
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/ImageCodecBackend.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/GltfBackend.cpp"
    PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/W0>;$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-w>")
find_package(meshoptimizer CONFIG REQUIRED)
find_package(mikktspace CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)
find_package(basisu CONFIG REQUIRED)
target_link_libraries(PristonEngine PUBLIC
    PristonBuildOptions
    PristonPlatform
    PristonEngineCore)
target_link_libraries(PristonEngine PRIVATE meshoptimizer::meshoptimizer mikktspace::mikktspace zstd::libzstd basisu::basisu_encoder)

if(PRISTON_RENDER_BACKEND STREQUAL "opengl")
    find_package(OpenGL REQUIRED)
    find_package(Freetype REQUIRED)
    target_compile_definitions(PristonEngine PUBLIC
        PRISTON_RENDER_OPENGL=1
        SDL_MAIN_HANDLED=1)
    target_sources(PristonEngine PRIVATE
        backends/opengl/OpenGLGpuFrameProfiler.cpp
        backends/opengl/OpenGLFunctions.cpp
        backends/opengl/OpenGLResourceBackend.cpp
        backends/opengl/OpenGLFilterEffect.cpp
        backends/opengl/OpenGLMesh.cpp
        backends/opengl/OpenGLProjectedPrimitiveRenderer.cpp
        backends/opengl/OpenGLRenderBackend.cpp
        backends/opengl/OpenGLPointShadowAtlas.cpp
        backends/opengl/OpenGLEnvironmentProbe.cpp
        backends/opengl/OpenGLShadowMap.cpp
        backends/opengl/OpenGLStageRenderer.cpp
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
        backends/d3d11/D3D11ResourceBackend.cpp
        backends/d3d11/D3D11FilterEffect.cpp
        backends/d3d11/D3D11Mesh.cpp
        backends/d3d11/D3D11ProjectedPrimitiveRenderer.cpp
        backends/d3d11/D3D11RenderBackend.cpp
        backends/d3d11/D3D11PointShadowAtlas.cpp
        backends/d3d11/D3D11EnvironmentProbe.cpp
        backends/d3d11/D3D11ShadowMap.cpp
        backends/d3d11/D3D11StageRenderer.cpp
        backends/d3d11/D3D11TextureCache.cpp
        backends/d3d11/D3D11UiRenderer.cpp
        backends/d3d11/D3D11UiTextureCache.cpp)
    target_link_libraries(PristonEngine PUBLIC
        d3d11 dxgi d3dcompiler windowscodecs shlwapi user32 gdi32 ole32)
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
