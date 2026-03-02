# source/FileArchiver/CMakeLists.txt

set(_SRC "${CMAKE_SOURCE_DIR}/source")

add_executable(FileArchiver WIN32
    # GcLib — archiver subset (needs archive + compressor, no scripting/DX rendering)
    ${GCLIB_GSTD_ARCHIVER_SOURCES}
    ${GCLIB_DIRECTX_ARCHIVER_SOURCES}
    ${GCLIB_IMGUI_SOURCES}

    # FileArchiver sources
    "${_SRC}/FileArchiver/LibImpl.cpp"
    "${_SRC}/FileArchiver/MainWindow.cpp"
    "${_SRC}/FileArchiver/WinMain.cpp"

    # Resource file
    "${_SRC}/FileArchiver/FileArchiver.rc"
)

set_target_properties(FileArchiver PROPERTIES
    OUTPUT_NAME "FileArchiver"
    VS_DPI_AWARE "PerMonitor"
)

target_compile_definitions(FileArchiver PRIVATE
    DNH_PROJ_FILEARCHIVER
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

target_include_directories(FileArchiver PRIVATE
    ${GCLIB_INCLUDE_DIRS}
)

target_precompile_headers(FileArchiver PRIVATE "${GCLIB_PCH_HEADER}")

target_sources(FileArchiver
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_SOURCE_DIR}/source/GcLib"
        FILES "${CMAKE_SOURCE_DIR}/source/GcLib/prelude.ixx"
)

if(TARGET DXSDK::DX9)
    target_link_libraries(FileArchiver PRIVATE DXSDK::DX9)
endif()

# zstd + libsodium (Phase 1, via vcpkg — replaces zlibstatic.lib)
target_link_libraries(FileArchiver PRIVATE
    legacy_stdio_definitions.lib
    $<IF:$<TARGET_EXISTS:zstd::libzstd_shared>,zstd::libzstd_shared,zstd::libzstd_static>
    unofficial-sodium::sodium
)

unset(_SRC)
