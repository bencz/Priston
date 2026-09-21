# Source boundary guard: the active engine must not reacquire obsolete graphics
# SDK includes, FVF masks or untyped fixed-function state entry points.
file(GLOB_RECURSE sources "${SOURCE_ROOT}/src/*.h" "${SOURCE_ROOT}/src/*.cpp")
foreach(source IN LISTS sources)
    file(READ "${source}" contents)
    # Compile-time backend selection belongs to one header, never a pass body.
    if(NOT source MATCHES "/render/backends/BackendTypes\\.h$"
       AND contents MATCHES "#[ \t]*(if|ifdef|ifndef|elif)[^\r\n]*PRISTON_RENDER_(OPENGL|D3D11)")
        message(FATAL_ERROR "Scattered graphics backend selection in ${source}; use the backend contract")
    endif()
    if(contents MATCHES "#[ \t]*include[ \t]*[<\"](ddraw|d3d[789]?|d3dx[789]?|ddstream|amstream)\\.h[>\"]"
       OR contents MATCHES "D3DFVF_|D3DRENDERSTATE_|D3DTSS_|DDSURFACEDESC|DIRECTDRAWSURFACE"
       OR contents MATCHES "(SetRenderState|SetTextureStageState)[ \t]*\\(")
        message(FATAL_ERROR "Obsolete graphics API contract in ${source}")
    endif()
endforeach()
message(STATUS "Native graphics API boundary verified")
