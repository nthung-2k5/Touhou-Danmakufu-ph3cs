# source/TouhouDanmakufu/DnhConfig/CMakeLists.txt

set(_SRC "${CMAKE_SOURCE_DIR}/source")

add_executable(DnhConfig WIN32
    # GcLib — core subset used by the config tool
    ${GCLIB_GSTD_CORE_SOURCES}
    ${GCLIB_DIRECTX_CORE_SOURCES}
    ${GCLIB_SYSTEM_SOURCES}
    ${GCLIB_IMGUI_SOURCES}

    # TouhouDanmakufu common (config tool only uses DnhCommon + DnhConfiguration)
    "${_SRC}/TouhouDanmakufu/Common/DnhCommon.cpp"
    "${_SRC}/TouhouDanmakufu/Common/DnhConfiguration.cpp"
    "${_SRC}/TouhouDanmakufu/Common/DnhGcLibImpl.cpp"

    # DnhConfig-specific sources
    "${_SRC}/TouhouDanmakufu/DnhConfig/Common.cpp"
    "${_SRC}/TouhouDanmakufu/DnhConfig/ControllerMap.cpp"
    "${_SRC}/TouhouDanmakufu/DnhConfig/GcLibImpl.cpp"
    "${_SRC}/TouhouDanmakufu/DnhConfig/MainWindow.cpp"
    "${_SRC}/TouhouDanmakufu/DnhConfig/WinMain.cpp"

    # Resource file
    "${_SRC}/TouhouDanmakufu/DnhConfig/DnhConfig.rc"
)

set_target_properties(DnhConfig PROPERTIES
    OUTPUT_NAME "config_ph3sx"
    VS_DPI_AWARE "PerMonitor"
)

target_compile_definitions(DnhConfig PRIVATE
    DNH_PROJ_CONFIG
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

target_include_directories(DnhConfig PRIVATE
    ${GCLIB_INCLUDE_DIRS}
)

target_precompile_headers(DnhConfig PRIVATE "${GCLIB_PCH_HEADER}")

target_sources(DnhConfig
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_SOURCE_DIR}/source/GcLib"
        FILES "${CMAKE_SOURCE_DIR}/source/GcLib/prelude.ixx"
)

if(TARGET DXSDK::DX9)
    target_link_libraries(DnhConfig PRIVATE DXSDK::DX9)
endif()

target_link_libraries(DnhConfig PRIVATE
    legacy_stdio_definitions.lib
    $<IF:$<TARGET_EXISTS:zstd::libzstd_shared>,zstd::libzstd_shared,zstd::libzstd_static>
    unofficial-sodium::sodium
    SDL3::SDL3
)

unset(_SRC)
