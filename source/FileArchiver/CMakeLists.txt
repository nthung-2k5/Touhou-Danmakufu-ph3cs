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
    PUBLIC FILE_SET CXX_MODULES FILES
        "${CMAKE_SOURCE_DIR}/source/GcLib/prelude.ixx"
)

if(TARGET DXSDK::DX9)
    target_link_libraries(FileArchiver PRIVATE DXSDK::DX9)
endif()

# zlib static is still used by the archive system (replaced in Phase 1)
target_link_libraries(FileArchiver PRIVATE
    legacy_stdio_definitions.lib
    zlibstatic.lib
)

unset(_SRC)
