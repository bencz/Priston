add_library(PristonEngineCore STATIC
    AngleTables.cpp
    GameMath.cpp
    Random.cpp
    CpuFeatures.cpp
    simd/SimdKernels.cpp
    diagnostics/Log.cpp
    diagnostics/GameLog.cpp
    jobs/JobSystem.cpp
    text/ScriptTokens.cpp)

target_include_directories(PristonEngineCore PUBLIC
    "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(PristonEngineCore PUBLIC
    PristonBuildOptions
    PristonPlatform
    Threads::Threads)

# The build picks the files of its target architecture and toolchain; which kernels run is decided at run time by the
# CPU (CpuFeatures, Simd::Active). Every vector file is built for its instruction set without contracting
# multiply-adds, so its results stay the scalar ones bit for bit.
target_sources(PristonEngineCore PRIVATE simd/SimdScalar.cpp)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|i[3-6]86|x86)$")
    if(MSVC)
        target_sources(PristonEngineCore PRIVATE CpuDetectX86.cpp CpuIdMsvc.cpp)
    else()
        target_sources(PristonEngineCore PRIVATE CpuDetectX86.cpp CpuIdGnu.cpp)
    endif()
    if(PRISTON_ENABLE_X86_SIMD)
        target_sources(PristonEngineCore PRIVATE
            simd/SimdBackendsX86.cpp
            simd/SimdKernelsSse2.cpp
            simd/SimdKernelsSse41.cpp
            simd/SimdKernelsAvx2.cpp
            simd/SimdKernelsAvx512.cpp)
        if(MSVC)
            set_source_files_properties(simd/SimdKernelsSse2.cpp simd/SimdKernelsSse41.cpp PROPERTIES
                COMPILE_OPTIONS "/fp:precise")
            set_source_files_properties(simd/SimdKernelsAvx2.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2;/fp:precise")
            set_source_files_properties(simd/SimdKernelsAvx512.cpp PROPERTIES
                COMPILE_OPTIONS "/arch:AVX512;/fp:precise")
        else()
            set_source_files_properties(simd/SimdKernelsSse2.cpp PROPERTIES COMPILE_OPTIONS "-msse2;-ffp-contract=off")
            set_source_files_properties(simd/SimdKernelsSse41.cpp PROPERTIES COMPILE_OPTIONS "-msse4.1;-ffp-contract=off")
            set_source_files_properties(simd/SimdKernelsAvx2.cpp PROPERTIES COMPILE_OPTIONS "-mavx2;-ffp-contract=off")
            set_source_files_properties(simd/SimdKernelsAvx512.cpp PROPERTIES
                COMPILE_OPTIONS "-mavx512f;-mavx512dq;-mavx512bw;-mavx512vl;-ffp-contract=off")
        endif()
    else()
        target_sources(PristonEngineCore PRIVATE simd/SimdBackendsNone.cpp)
    endif()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    target_sources(PristonEngineCore PRIVATE
        CpuDetectArm64.cpp
        simd/SimdBackendsArm64.cpp
        simd/SimdKernelsNeon.cpp)
    if(NOT MSVC)
        set_source_files_properties(simd/SimdKernelsNeon.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
    endif()
else()
    target_sources(PristonEngineCore PRIVATE CpuDetectNone.cpp simd/SimdBackendsNone.cpp)
endif()
