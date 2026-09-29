# Game files are resolved relative to these existing deployment directories.
# Keep the same location for single- and multi-configuration generators.
set(PRISTON_CLIENT_RUNTIME_DIR "${PROJECT_SOURCE_DIR}/bin/Client")
set(PRISTON_SERVER_RUNTIME_DIR "${PROJECT_SOURCE_DIR}/bin/Server")
# Tests read copies of the original files they need, never bin/;
# tools/sync_test_assets.py builds and restores them.
set(PRISTON_TEST_CLIENT_DIR "${PROJECT_SOURCE_DIR}/tests/assets_test/Client")
set(PRISTON_TEST_SERVER_DIR "${PROJECT_SOURCE_DIR}/tests/assets_test/Server")

function(priston_set_runtime_directory target role)
    if(role STREQUAL "Client")
        set(runtime_dir "${PRISTON_CLIENT_RUNTIME_DIR}")
    elseif(role STREQUAL "Server")
        set(runtime_dir "${PRISTON_SERVER_RUNTIME_DIR}")
    else()
        message(FATAL_ERROR "Unknown runtime role '${role}' for ${target}")
    endif()
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${runtime_dir}/$<0:>"
        VS_DEBUGGER_WORKING_DIRECTORY "${runtime_dir}"
        XCODE_GENERATE_SCHEME TRUE
        XCODE_SCHEME_WORKING_DIRECTORY "${runtime_dir}")
    if(MINGW)
        # Deploy only compiler runtimes belonging to this x64 toolchain, never
        # arbitrary DLLs from the original 32-bit game's dependency directory.
        set(runtime_target "Priston${role}CompilerRuntime")
        if(NOT TARGET ${runtime_target})
            set(runtime_files)
            execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -print-file-name=libstdc++.dll.a
                OUTPUT_VARIABLE cxx_import_library OUTPUT_STRIP_TRAILING_WHITESPACE
                COMMAND_ERROR_IS_FATAL ANY)
            get_filename_component(import_dir "${cxx_import_library}" DIRECTORY)
            get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
            foreach(dll libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
                execute_process(COMMAND "${CMAKE_CXX_COMPILER}" "-print-file-name=${dll}"
                    OUTPUT_VARIABLE runtime_file OUTPUT_STRIP_TRAILING_WHITESPACE
                    COMMAND_ERROR_IS_FATAL ANY)
                if(NOT EXISTS "${runtime_file}")
                    # Some cross distributions place DLLs in the toolchain's
                    # bin sibling, outside GCC's library search directories.
                    unset(runtime_file)
                    find_file(runtime_file NAMES "${dll}"
                        PATHS "${import_dir}/../bin" "${import_dir}" "${compiler_dir}"
                        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH NO_CACHE)
                endif()
                if(EXISTS "${runtime_file}")
                    list(APPEND runtime_files "${runtime_file}")
                endif()
            endforeach()
            add_custom_target(${runtime_target}
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${runtime_dir}")
            if(runtime_files)
                add_custom_command(TARGET ${runtime_target} POST_BUILD
                    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${runtime_files} "${runtime_dir}"
                    COMMAND_EXPAND_LISTS VERBATIM)
            endif()
        endif()
        add_dependencies(${target} ${runtime_target})
    endif()
endfunction()
