# Source boundary guard: project-owned code must not reacquire obsolete graphics
# SDK includes, FVF masks or untyped fixed-function state entry points.
set(sources)
foreach(root src tests tools Shared Resources)
    file(GLOB_RECURSE candidates "${SOURCE_ROOT}/${root}/*")
    foreach(candidate IN LISTS candidates)
        string(TOLOWER "${candidate}" lower_path)
        if(lower_path MATCHES "\\.(c|cc|cpp|cxx|h|hh|hpp|hxx|hlsl|glsl|vert|frag)$")
            list(APPEND sources "${candidate}")
        endif()
    endforeach()
endforeach()
foreach(source IN LISTS sources)
    file(READ "${source}" contents)
    string(TOLOWER "${contents}" lower_contents)
    # Vulkan is the only renderer: no backend selection, no removed backend sources.
    if(contents MATCHES "PRISTON_RENDER_(OPENGL|D3D11|VULKAN)"
       OR contents MATCHES "#[ \t]*include[ \t]*[<\"]render/backends/(opengl|d3d11)/")
        message(FATAL_ERROR "Removed graphics backend selection or source in ${source}")
    endif()
    if(lower_contents MATCHES "#[ \t]*include[ \t]*[<\"](ddraw|d3d[789]?|d3dx[789]?|ddstream|amstream)\\.h[>\"]"
       OR contents MATCHES "D3DFVF_|D3DRENDERSTATE_|D3DTSS_|D3DTOP_|D3DTA_|D3DRS_|D3DPT_|D3DTLVERTEX|DDSURFACEDESC|DIRECTDRAWSURFACE|DDBLT[A-Z_]*|DDSCAPS[A-Z_]*"
       OR contents MATCHES "(IDirectDraw|LPDIRECTDRAW|LPDIRECT3D|DirectDrawCreate|Direct3DCreate[789]|IDirect3D[789]|IDirect3DDevice[1-9]|IDirect3DTexture[1-9])"
       OR contents MATCHES "(GameSurface|GameSurfacePixels|ProjectedVertexLayout|ProjectedTextureArgumentSource|ProjectedTextureOperation)"
       OR contents MATCHES "(SetRenderState|SetTextureStageState)[ \t]*\\(")
        message(FATAL_ERROR "Obsolete graphics API contract in ${source}")
    endif()
endforeach()
# Link commands/build metadata are a separate boundary. Audit tools and this
# guard intentionally contain forbidden spellings as detection patterns.
file(GLOB_RECURSE build_files "${SOURCE_ROOT}/cmake/*.cmake" "${SOURCE_ROOT}/src/CMakeLists.txt"
    "${SOURCE_ROOT}/src/*/CMakeLists.txt")
list(APPEND build_files "${SOURCE_ROOT}/CMakeLists.txt" "${SOURCE_ROOT}/CMakePresets.json"
    "${SOURCE_ROOT}/vcpkg.json")
foreach(source IN LISTS build_files)
    file(READ "${source}" contents)
    string(TOLOWER "${contents}" contents)
    if(contents MATCHES "[ \t\r\n;\"](ddraw|d3d[789]|d3dx[789]|dxguid)(\\.lib)?[ \t\r\n;\")]")
        message(FATAL_ERROR "Obsolete graphics link dependency in ${source}")
    endif()
    if(contents MATCHES "priston_render_(backend|opengl|d3d11|vulkan)")
        message(FATAL_ERROR "Removed graphics backend selection in ${source}")
    endif()
endforeach()
message(STATUS "Native graphics API boundary verified")
