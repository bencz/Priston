include("${PROJECT_SOURCE_DIR}/cmake/MeshSources.cmake")

add_library(PristonEngine STATIC
    scene/RenderSystem.cpp
    scene/ShadowBatchState.cpp
    scene/ShadowFrameResources.cpp
    scene/WorldBatchState.cpp
    scene/WorldFrameResources.cpp
    scene/SceneCommands.cpp
    scene/ParallelPasses.cpp
    scene/ClipVolume.cpp
    scene/SkinnedBounds.cpp
    scene/MeshLod.cpp
    passes/WorldPass.cpp
    passes/SceneReplayPass.cpp
    passes/DirectionalShadowPass.cpp
    passes/PointShadowPass.cpp
    passes/PresentationPass.cpp
    passes/EnvironmentProbePass.cpp
    passes/AtmospherePass.cpp
    passes/RainPass.cpp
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
    shared/Atmosphere.cpp
    shared/Clouds.cpp
    shared/Rain.cpp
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
    settings/GraphicsSettings.cpp
    ui/UiBitmapFont.cpp)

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
if(NOT WIN32)
    target_link_libraries(PristonVulkanCore PUBLIC SDL2::SDL2)
    target_link_libraries(PristonEngine PUBLIC Freetype::Freetype)
endif()
target_sources(PristonEngine PRIVATE
    backends/vulkan/VulkanAmbientOcclusion.cpp
    backends/vulkan/VulkanAtmosphere.cpp
    backends/vulkan/VulkanCameraDepth.cpp
    backends/vulkan/VulkanDepthOfField.cpp
    backends/vulkan/VulkanEnvironmentProbe.cpp
    backends/vulkan/VulkanFilterEffect.cpp
    backends/vulkan/VulkanGpuFrameProfiler.cpp
    backends/vulkan/VulkanMesh.cpp
    backends/vulkan/VulkanMotionBlur.cpp
    backends/vulkan/VulkanPointShadowAtlas.cpp
    backends/vulkan/VulkanProjectedPrimitiveRenderer.cpp
    backends/vulkan/VulkanRain.cpp
    backends/vulkan/VulkanRayScene.cpp
    backends/vulkan/VulkanRenderBackend.cpp
    backends/vulkan/VulkanResourceBackend.cpp
    backends/vulkan/VulkanShadowMap.cpp
    backends/vulkan/VulkanStageRenderer.cpp
    backends/vulkan/VulkanTemporalAntialiasing.cpp
    backends/vulkan/VulkanTextureCache.cpp
    backends/vulkan/VulkanUiRenderer.cpp
    backends/vulkan/VulkanUiTextureCache.cpp
    backends/vulkan/VulkanVolumetricLight.cpp)
target_link_libraries(PristonEngine PUBLIC PristonVulkanCore)

# Every program is written once in GLSL 4.50 under shaders/ and compiled at
# build time to optimized SPIR-V in one generated header; nothing is compiled
# or looked up at run time.
find_package(glslang CONFIG REQUIRED)
find_package(SPIRV-Tools-opt CONFIG REQUIRED)
find_package(spirv_cross_core CONFIG REQUIRED)
add_executable(PristonShaderCompiler "${PROJECT_SOURCE_DIR}/tools/ShaderCompiler.cpp")
target_compile_features(PristonShaderCompiler PRIVATE cxx_std_17)
target_link_libraries(PristonShaderCompiler PRIVATE
    glslang::glslang glslang::glslang-default-resource-limits glslang::SPIRV SPIRV-Tools-opt spirv-cross-core)
file(GLOB PRISTON_SHADER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.glsl"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/smaa/*.r8"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/smaa/*.r8g8"
    "${CMAKE_CURRENT_SOURCE_DIR}/shared/LightClusterGrid.h")
set(PRISTON_SHADER_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shaders.txt")
set(PRISTON_COMPILED_SHADERS "${CMAKE_CURRENT_BINARY_DIR}/generated/render/CompiledShaders.h")
add_custom_command(OUTPUT "${PRISTON_COMPILED_SHADERS}"
    COMMAND PristonShaderCompiler --manifest "${PRISTON_SHADER_MANIFEST}" --output "${PRISTON_COMPILED_SHADERS}"
    DEPENDS PristonShaderCompiler "${PRISTON_SHADER_MANIFEST}" ${PRISTON_SHADER_SOURCES}
    COMMENT "Compiling render shaders"
    VERBATIM)
# One target owns the generated header: a custom command listed by several
# targets runs once per target, and parallel runs race on its output.
add_custom_target(PristonRenderShaders DEPENDS "${PRISTON_COMPILED_SHADERS}")
add_dependencies(PristonEngine PristonRenderShaders)
target_include_directories(PristonEngine PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")
