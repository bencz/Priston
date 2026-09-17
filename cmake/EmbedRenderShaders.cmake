# Generate compile-time shader arrays from plain-text source files.
#
# Usage:
#   include(EmbedRenderShaders)
#   priston_embed_render_shaders(PristonEngine
#     HEADER priston_render_shaders.h
#     SOURCES ${PRISTON_RENDER_SHADER_SOURCES})
#
# The generated header contains one inline constexpr char array per source.
# No shader is opened at runtime. Source paths are registered as configure
# dependencies so editing a shader regenerates the header on the next CMake
# configure.

function(priston_embed_render_shaders target)
  cmake_parse_arguments(ARG "" "HEADER;NAMESPACE" "SOURCES" ${ARGN})

  if(NOT ARG_HEADER OR NOT ARG_SOURCES)
    message(FATAL_ERROR
      "priston_embed_render_shaders requires HEADER and at least one SOURCE")
  endif()
  if(NOT ARG_NAMESPACE)
    set(ARG_NAMESPACE "Priston::Render::EmbeddedShaders")
  endif()

  set(generated "#pragma once\nnamespace ${ARG_NAMESPACE}\n{\n")
  set(identifiers)
  foreach(shader IN LISTS ARG_SOURCES)
    if(NOT IS_ABSOLUTE "${shader}")
      set(shader "${CMAKE_CURRENT_SOURCE_DIR}/${shader}")
    endif()
    if(NOT EXISTS "${shader}")
      message(FATAL_ERROR "Render shader source does not exist: ${shader}")
    endif()

    get_filename_component(stem "${shader}" NAME_WE)
    string(MAKE_C_IDENTIFIER "${stem}" identifier)
    if(identifier IN_LIST identifiers)
      message(FATAL_ERROR "Duplicate embedded shader identifier: ${identifier}")
    endif()
    list(APPEND identifiers "${identifier}")
    file(READ "${shader}" source_bytes)
    string(FIND "${source_bytes}" [=[)PT_SHADER"]=] delimiter_pos)
    if(NOT delimiter_pos EQUAL -1)
      message(FATAL_ERROR
        "Shader ${shader} contains the generated raw-string delimiter PT_SHADER")
    endif()

    string(APPEND generated
      "inline constexpr char ${identifier}[] = R\"PT_SHADER(${source_bytes})PT_SHADER\";\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader}")
  endforeach()
  string(APPEND generated "} // namespace ${ARG_NAMESPACE}\n")

  set(output "${CMAKE_CURRENT_BINARY_DIR}/${ARG_HEADER}")
  # Substitute the complete payload once, without reinterpreting @...@ or
  # $<...> inside shaders. Explicit LF output matches the source .gitattributes
  # even when CMake writes intermediate files with Windows line endings.
  file(WRITE "${output}.input" "@generated@")
  configure_file("${output}.input" "${output}" @ONLY NEWLINE_STYLE UNIX)
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endfunction()
