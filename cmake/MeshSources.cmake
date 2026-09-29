# Existing PristonEngine translation units; this is not a new client/server split.
set(PRISTON_SMLIB_SOURCES
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/Math.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/Asset.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/MeshPreparation.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/Binary.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/Pose.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/Animation.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/ImageCodec.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/ImageCodecBackend.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/ImportVersion1.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/ImportAse.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/ImportGlb.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/ExportGlb.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/GltfBackend.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/FileIO.cpp"
    "${PROJECT_SOURCE_DIR}/src/smLib3d/src/Library.cpp"
    "${PROJECT_SOURCE_DIR}/src/assets/models/ModelIndex.cpp"
    "${PROJECT_SOURCE_DIR}/src/game/world/StageObjects.cpp"
    "${PROJECT_SOURCE_DIR}/src/game/world/Stage.cpp"
)

if(WIN32)
    list(APPEND PRISTON_SMLIB_SOURCES
        "${PROJECT_SOURCE_DIR}/src/smLib3d/src/AtomicFileWindows.cpp")
else()
    list(APPEND PRISTON_SMLIB_SOURCES
        "${PROJECT_SOURCE_DIR}/src/smLib3d/src/AtomicFilePosix.cpp")
endif()
