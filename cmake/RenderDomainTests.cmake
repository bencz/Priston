if(NOT BUILD_TESTING)
    return()
endif()

add_executable(PristonShadowBatchStateTests
    "${PROJECT_SOURCE_DIR}/tests/ShadowBatchStateTests.cpp")
target_link_libraries(PristonShadowBatchStateTests PRIVATE PristonEngine)
if(TARGET PristonSdlHost)
    target_link_libraries(PristonShadowBatchStateTests PRIVATE PristonSdlHost)
endif()
add_test(NAME shadow-batch-state COMMAND PristonShadowBatchStateTests)

if(PRISTON_RENDER_BACKEND STREQUAL "opengl")
    add_executable(PristonSolarShadowReplayTests
        "${PROJECT_SOURCE_DIR}/tests/SolarShadowReplayTests.cpp")
    target_link_libraries(PristonSolarShadowReplayTests PRIVATE PristonEngine)
    if(TARGET PristonSdlHost)
        target_link_libraries(PristonSolarShadowReplayTests PRIVATE PristonSdlHost)
    endif()
    add_test(NAME solar-shadow-replay COMMAND PristonSolarShadowReplayTests)
    set_tests_properties(solar-shadow-replay PROPERTIES
        SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
    add_executable(PristonSkinnedSnapshotTests
        "${PROJECT_SOURCE_DIR}/tests/SkinnedSnapshotTests.cpp")
    target_link_libraries(PristonSkinnedSnapshotTests PRIVATE PristonEngine)
    if(TARGET PristonSdlHost)
        target_link_libraries(PristonSkinnedSnapshotTests PRIVATE PristonSdlHost)
    endif()
    add_test(NAME skinned-snapshots COMMAND PristonSkinnedSnapshotTests)
    set_tests_properties(skinned-snapshots PROPERTIES
        SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
    add_executable(PristonMeshSnapshotMutationTests
        "${PROJECT_SOURCE_DIR}/tests/MeshSnapshotMutationTests.cpp")
    target_link_libraries(PristonMeshSnapshotMutationTests PRIVATE PristonEngine)
    if(TARGET PristonSdlHost)
        target_link_libraries(PristonMeshSnapshotMutationTests PRIVATE PristonSdlHost)
    endif()
    add_test(NAME mesh-snapshot-mutation COMMAND PristonMeshSnapshotMutationTests)
    set_tests_properties(mesh-snapshot-mutation PROPERTIES
        SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
    add_executable(PristonFrameResourceSnapshotTests
        "${PROJECT_SOURCE_DIR}/tests/FrameResourceSnapshotTests.cpp")
    target_link_libraries(PristonFrameResourceSnapshotTests PRIVATE PristonEngine)
    if(TARGET PristonSdlHost)
        target_link_libraries(PristonFrameResourceSnapshotTests PRIVATE PristonSdlHost)
    endif()
    add_test(NAME frame-resource-snapshots COMMAND PristonFrameResourceSnapshotTests)
    set_tests_properties(frame-resource-snapshots PROPERTIES
        SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
    add_executable(PristonRenderPipelineSmokeTests
        "${PROJECT_SOURCE_DIR}/tests/RenderPipelineSmokeTests.cpp")
    target_link_libraries(PristonRenderPipelineSmokeTests PRIVATE PristonEngine)
    if(TARGET PristonSdlHost)
        target_link_libraries(PristonRenderPipelineSmokeTests PRIVATE PristonSdlHost)
    endif()
    add_test(NAME render-pipeline-smoke COMMAND PristonRenderPipelineSmokeTests)
    set_tests_properties(render-pipeline-smoke PROPERTIES
        SKIP_RETURN_CODE 77 TIMEOUT 30 LABELS "gpu")
endif()

if(Python3_Interpreter_FOUND)
    add_test(NAME shader-embedding COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/test_shader_embedding.py"
        "${PROJECT_SOURCE_DIR}/src/render/shaders"
        "${PROJECT_BINARY_DIR}/src/render/priston_render_shaders.h")
    add_test(NAME source-migration-checker COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/test_check_source_migration.py")
    set_tests_properties(source-migration-checker PROPERTIES
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()
