if(NOT BUILD_TESTING)
    return()
endif()

if(PRISTON_RENDER_BACKEND STREQUAL "opengl")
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
