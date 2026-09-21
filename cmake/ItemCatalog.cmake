
if(BUILD_TESTING)
    foreach(role Client Server)
        set(test_target Priston${role}ItemCatalogTests)
        add_executable(${test_target}
            "${PROJECT_SOURCE_DIR}/tests/ItemCatalogTests.cpp"
            ${PRISTON_ITEM_CATALOG_SOURCES})
        target_link_libraries(${test_target} PRIVATE PristonEngine)
        if(role STREQUAL "Server")
            target_compile_definitions(${test_target} PRIVATE _W_SERVER=1)
        endif()
        add_test(NAME item-catalog-${role} COMMAND ${test_target})
    endforeach()
endif()
