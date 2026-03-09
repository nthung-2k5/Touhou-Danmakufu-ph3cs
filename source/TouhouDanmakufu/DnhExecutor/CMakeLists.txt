# source/TouhouDanmakufu/DnhExecutor/CMakeLists.txt

set(_SRC "${CMAKE_SOURCE_DIR}/source")

add_executable(DnhExecutor WIN32
    # GcLib — full engine (gstd + directx + system)
    ${GCLIB_GSTD_SOURCES}
    ${GCLIB_DIRECTX_SOURCES}
    ${GCLIB_SYSTEM_SOURCES}
    ${GCLIB_IMGUI_SOURCES}

    # TouhouDanmakufu common (STG subsystem)
    "${_SRC}/TouhouDanmakufu/Common/DnhCommon.cpp"
    "${_SRC}/TouhouDanmakufu/Common/DnhConfiguration.cpp"
    "${_SRC}/TouhouDanmakufu/Common/DnhGcLibImpl.cpp"
    "${_SRC}/TouhouDanmakufu/Common/DnhReplay.cpp"
    "${_SRC}/TouhouDanmakufu/Common/DnhScript.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgCommon.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgCommonData.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgControlScript.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgEnemy.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgIntersection.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgItem.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgPackageController.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgPackageScript.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgPlayer.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgShot.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgStageController.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgStageScript.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgSystem.cpp"
    "${_SRC}/TouhouDanmakufu/Common/StgUserExtendScene.cpp"

    # DnhExecutor-specific sources
    "${_SRC}/TouhouDanmakufu/DnhExecutor/Common.cpp"
    "${_SRC}/TouhouDanmakufu/DnhExecutor/GcLibImpl.cpp"
    "${_SRC}/TouhouDanmakufu/DnhExecutor/ScriptSelectScene.cpp"
    "${_SRC}/TouhouDanmakufu/DnhExecutor/StgScene.cpp"
    "${_SRC}/TouhouDanmakufu/DnhExecutor/System.cpp"
    "${_SRC}/TouhouDanmakufu/DnhExecutor/TitleScene.cpp"
    "${_SRC}/TouhouDanmakufu/DnhExecutor/WinMain.cpp"

    # Resource file (version info, icon, manifest)
    "${_SRC}/TouhouDanmakufu/DnhExecutor/DnhExecuter.rc"
)

set_target_properties(DnhExecutor PROPERTIES
    OUTPUT_NAME "th_dnh_ph3sx"
    VS_DPI_AWARE "PerMonitor"
)

target_compile_definitions(DnhExecutor PRIVATE
    DNH_PROJ_EXECUTOR
    $<$<CONFIG:Debug>:_DEBUG D3D_DEBUG_INFO>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

target_include_directories(DnhExecutor PRIVATE
    ${GCLIB_INCLUDE_DIRS}
)

target_precompile_headers(DnhExecutor PRIVATE "${GCLIB_PCH_HEADER}")

# Register the C++23 module interface (new code imports prelude; instead of pch.h)
target_sources(DnhExecutor
    PUBLIC FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_SOURCE_DIR}/source/GcLib"
        FILES "${CMAKE_SOURCE_DIR}/source/GcLib/prelude.ixx"
)

# DirectX SDK (removed in Phase 3/4)
if(TARGET DXSDK::DX9)
    target_link_libraries(DnhExecutor PRIVATE DXSDK::DX9)
endif()

target_include_directories(DnhExecutor PRIVATE ${MINIAUDIO_INCLUDE_DIRS})

# Win32 system libraries (the remainder are pulled via #pragma comment(lib,...))
target_link_libraries(DnhExecutor PRIVATE
    legacy_stdio_definitions.lib
    $<IF:$<TARGET_EXISTS:zstd::libzstd_shared>,zstd::libzstd_shared,zstd::libzstd_static>
    unofficial-sodium::sodium
    SDL3::SDL3
)

unset(_SRC)
