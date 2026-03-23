set(_SRC "${CMAKE_SOURCE_DIR}/source")

add_executable(DnhExecutor WIN32
    # GcLib — full engine (gstd + directx + system)
    ${GCLIB_GSTD_SOURCES}
    ${GCLIB_DIRECTX_SOURCES}
    ${GCLIB_SYSTEM_SOURCES}
    ${GCLIB_IMGUI_SOURCES}

    # TouhouDanmakufu common (STG subsystem)
    "Common/DnhCommon.cpp"
    "Common/DnhGcLibImpl.cpp"
    "Common/DnhReplay.cpp"
    "Common/DnhScript.cpp"
    "Common/StgCommon.cpp"
    "Common/StgCommonData.cpp"
    "Common/StgControlScript.cpp"
    "Common/StgEnemy.cpp"
    "Common/StgIntersection.cpp"
    "Common/StgItem.cpp"
    "Common/StgPackageController.cpp"
    "Common/StgPackageScript.cpp"
    "Common/StgPlayer.cpp"
    "Common/StgShot.cpp"
    "Common/StgStageController.cpp"
    "Common/StgStageScript.cpp"
    "Common/StgSystem.cpp"
    "Common/StgUserExtendScene.cpp"

    # DnhExecutor-specific sources
    Common.cpp
    GcLibImpl.cpp
    ScriptSelectScene.cpp
    StgScene.cpp
    System.cpp
    TitleScene.cpp
    WinMain.cpp

    # Resource file (version info, icon, manifest)
    DnhExecuter.rc
)

set_target_properties(DnhExecutor PROPERTIES
    OUTPUT_NAME ${DNH_EXECUTOR_NAME}
)

target_compile_definitions(DnhExecutor PRIVATE
    DNH_PROJ_EXECUTOR
    $<$<CONFIG:Debug>:_DEBUG D3D_DEBUG_INFO>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

target_include_directories(DnhExecutor PRIVATE
    ${GCLIB_INCLUDE_DIRS}
)

find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h")
target_include_directories(DnhExecutor PRIVATE ${MINIAUDIO_INCLUDE_DIRS})

#find_package(Corrade REQUIRED Utility)
target_link_libraries(DnhExecutor PRIVATE
    DnhMain
#    Corrade::Utility
)

unset(_SRC)
