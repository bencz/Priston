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
    passes/CameraDepthPass.cpp
    passes/TemporalPass.cpp
    passes/LocalProbePass.cpp
    ${PRISTON_SMLIB_SOURCES}
    profiling/FrameMetrics.cpp
    resources/CaptureImage.cpp
    shared/TexturePixels.cpp
    shared/AssetTexturePreparation.cpp
    shared/EnvironmentProbe.cpp
    shared/AmbientOcclusion.cpp
    shared/TemporalAntialiasing.cpp
    shared/VolumetricLighting.cpp
    shared/DepthOfField.cpp
    shared/ColorGrading.cpp
    shared/LightClusters.cpp
    shared/StageLightField.cpp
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
        backends/opengl/OpenGLAmbientOcclusion.cpp
        backends/opengl/OpenGLCameraDepth.cpp
        backends/opengl/OpenGLMotionBlur.cpp
        backends/opengl/OpenGLVolumetricLight.cpp
        backends/opengl/OpenGLDepthOfField.cpp
        backends/opengl/OpenGLTemporalAntialiasing.cpp
        backends/opengl/OpenGLGpuFrameProfiler.cpp
        backends/opengl/OpenGLFunctions.cpp
        backends/opengl/OpenGLResourceBackend.cpp
        backends/opengl/OpenGLFilterEffect.cpp
        backends/opengl/OpenGLMesh.cpp
        backends/opengl/OpenGLProjectedPrimitiveRenderer.cpp
        backends/opengl/OpenGLRenderBackend.cpp
        backends/opengl/OpenGLPointShadowAtlas.cpp
        backends/opengl/OpenGLEnvironmentProbe.cpp
        backends/opengl/OpenGLShaders.cpp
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
        backends/d3d11/D3D11AmbientOcclusion.cpp
        backends/d3d11/D3D11CameraDepth.cpp
        backends/d3d11/D3D11MotionBlur.cpp
        backends/d3d11/D3D11VolumetricLight.cpp
        backends/d3d11/D3D11DepthOfField.cpp
        backends/d3d11/D3D11TemporalAntialiasing.cpp
        backends/d3d11/D3D11GpuFrameProfiler.cpp
        backends/d3d11/D3D11ResourceBackend.cpp
        backends/d3d11/D3D11FilterEffect.cpp
        backends/d3d11/D3D11Mesh.cpp
        backends/d3d11/D3D11ProjectedPrimitiveRenderer.cpp
        backends/d3d11/D3D11RenderBackend.cpp
        backends/d3d11/D3D11PointShadowAtlas.cpp
        backends/d3d11/D3D11EnvironmentProbe.cpp
        backends/d3d11/D3D11Shaders.cpp
        backends/d3d11/D3D11ShadowMap.cpp
        backends/d3d11/D3D11StageRenderer.cpp
        backends/d3d11/D3D11TextureCache.cpp
        backends/d3d11/D3D11UiRenderer.cpp
        backends/d3d11/D3D11UiTextureCache.cpp)
    target_link_libraries(PristonEngine PUBLIC
        d3d11 dxgi d3dcompiler windowscodecs shlwapi user32 gdi32 ole32)
elseif(PRISTON_RENDER_BACKEND STREQUAL "vulkan")
    find_package(VulkanHeaders CONFIG REQUIRED)
    find_package(volk CONFIG REQUIRED)
    find_package(VulkanMemoryAllocator CONFIG REQUIRED)
    # The device, memory, synchronization and pipeline layer every Vulkan
    # backend class builds on; tested on its own by vulkan-core.
    add_library(PristonVulkanCore STATIC
        backends/vulkan/VulkanCore.cpp
        backends/vulkan/VulkanMemory.cpp)
    target_include_directories(PristonVulkanCore PUBLIC "${PROJECT_SOURCE_DIR}/src")
    target_compile_definitions(PristonVulkanCore PUBLIC
        VMA_STATIC_VULKAN_FUNCTIONS=0 VMA_DYNAMIC_VULKAN_FUNCTIONS=1
        $<$<PLATFORM_ID:Windows>:VK_USE_PLATFORM_WIN32_KHR>)
    target_link_libraries(PristonVulkanCore PUBLIC
        PristonBuildOptions PristonPlatform PristonEngineCore
        Vulkan::Headers volk::volk_headers GPUOpen::VulkanMemoryAllocator)
    target_sources(PristonEngine PRIVATE
        backends/vulkan/VulkanAmbientOcclusion.cpp
        backends/vulkan/VulkanCameraDepth.cpp
        backends/vulkan/VulkanDepthOfField.cpp
        backends/vulkan/VulkanEnvironmentProbe.cpp
        backends/vulkan/VulkanFilterEffect.cpp
        backends/vulkan/VulkanGpuFrameProfiler.cpp
        backends/vulkan/VulkanMesh.cpp
        backends/vulkan/VulkanMotionBlur.cpp
        backends/vulkan/VulkanPointShadowAtlas.cpp
        backends/vulkan/VulkanProjectedPrimitiveRenderer.cpp
        backends/vulkan/VulkanRenderBackend.cpp
        backends/vulkan/VulkanResourceBackend.cpp
        backends/vulkan/VulkanShadowMap.cpp
        backends/vulkan/VulkanStageRenderer.cpp
        backends/vulkan/VulkanTemporalAntialiasing.cpp
        backends/vulkan/VulkanTextureCache.cpp
        backends/vulkan/VulkanUiRenderer.cpp
        backends/vulkan/VulkanUiTextureCache.cpp
        backends/vulkan/VulkanVolumetricLight.cpp)
    target_compile_definitions(PristonEngine PUBLIC PRISTON_RENDER_VULKAN=1)
    target_link_libraries(PristonEngine PUBLIC PristonVulkanCore)
endif()

# Every program is written once in GLSL 4.50 under shaders/ and compiled at
# build time for the configured renderer (DXBC for D3D11, GLSL 4.60 for
# OpenGL) into one generated header; nothing is compiled or looked up at run time.
find_package(glslang CONFIG REQUIRED)
find_package(spirv_cross_core CONFIG REQUIRED)
find_package(spirv_cross_glsl CONFIG REQUIRED)
find_package(spirv_cross_hlsl CONFIG REQUIRED)
add_executable(PristonShaderCompiler "${PROJECT_SOURCE_DIR}/tools/ShaderCompiler.cpp")
target_compile_features(PristonShaderCompiler PRIVATE cxx_std_17)
target_link_libraries(PristonShaderCompiler PRIVATE
    glslang::glslang glslang::glslang-default-resource-limits glslang::SPIRV
    spirv-cross-glsl spirv-cross-hlsl $<$<PLATFORM_ID:Windows>:d3dcompiler>)
# Vulkan consumes the SPIR-V directly; its tree optimizes it with SPIRV-Tools.
if(PRISTON_RENDER_BACKEND STREQUAL "vulkan")
    find_package(SPIRV-Tools-opt CONFIG REQUIRED)
    target_link_libraries(PristonShaderCompiler PRIVATE SPIRV-Tools-opt)
    target_compile_definitions(PristonShaderCompiler PRIVATE PRISTON_SPIRV_OPTIMIZER=1)
endif()
file(GLOB PRISTON_SHADER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.glsl"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag")
set(PRISTON_SHADER_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shaders.txt")
set(PRISTON_COMPILED_SHADERS "${CMAKE_CURRENT_BINARY_DIR}/generated/render/CompiledShaders.h")
add_custom_command(OUTPUT "${PRISTON_COMPILED_SHADERS}"
    COMMAND PristonShaderCompiler --backend "${PRISTON_RENDER_BACKEND}"
        --manifest "${PRISTON_SHADER_MANIFEST}" --output "${PRISTON_COMPILED_SHADERS}"
    DEPENDS PristonShaderCompiler "${PRISTON_SHADER_MANIFEST}" ${PRISTON_SHADER_SOURCES}
    COMMENT "Compiling render shaders for ${PRISTON_RENDER_BACKEND}"
    VERBATIM)
target_sources(PristonEngine PRIVATE "${PRISTON_COMPILED_SHADERS}")
add_custom_target(PristonRenderShaders DEPENDS "${PRISTON_COMPILED_SHADERS}")
target_include_directories(PristonEngine PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")
