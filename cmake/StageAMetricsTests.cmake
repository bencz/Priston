if(NOT BUILD_TESTING)
    return()
endif()

add_executable(PristonFrameMetricsTests
    "${PROJECT_SOURCE_DIR}/tests/FrameMetricsTests.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/profiling/FrameMetrics.cpp"
    "${PROJECT_SOURCE_DIR}/src/render/settings/GraphicsSettings.cpp")
target_include_directories(PristonFrameMetricsTests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonFrameMetricsTests PRIVATE PristonBuildOptions Threads::Threads)
add_test(NAME frame-metrics COMMAND PristonFrameMetricsTests)
set_tests_properties(frame-metrics PROPERTIES TIMEOUT 30)
if(WIN32)
    # The sustained-write fixture sleeps 1 ms 3,000 times. Windows can round
    # each sleep up to a scheduler tick (~15.6 ms) without timer-resolution opt-in.
    set_tests_properties(frame-metrics PROPERTIES TIMEOUT 90)
endif()

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME source-inventory COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tools/tests/test_audit_source_inventory.py")
    add_test(NAME frame-metrics-analysis COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tests/test_analyze_frame_metrics.py")
    add_test(NAME render-evidence-manifest COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tools/tests/test_capture_render_baseline.py")
    add_test(NAME character-record-conversion COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tools/tests/test_convert_skill_record.py")
    add_test(NAME game-balance COMMAND "${Python3_EXECUTABLE}"
        "${PROJECT_SOURCE_DIR}/tools/tests/test_balance.py")
    set_tests_properties(source-inventory frame-metrics-analysis render-evidence-manifest character-record-conversion
        game-balance PROPERTIES
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()
