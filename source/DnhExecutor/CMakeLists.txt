add_executable(DnhExecutor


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

find_package(Corrade REQUIRED Utility)
target_link_libraries(DnhExecutor PRIVATE
    DnhMain
    Corrade::Utility
)
