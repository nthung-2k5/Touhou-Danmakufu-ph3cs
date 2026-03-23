# source/FileArchiver/CMakeLists.txt

add_executable(FileArchiver
    # FileArchiver sources
    Application.cpp
    MainWindow.cpp
)

target_compile_definitions(FileArchiver PRIVATE
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

target_link_libraries(FileArchiver PRIVATE
    DnhMain
    DnhUtil
    DnhWindow
    DnhArchive::Writer
)

target_optimize_binary(FileArchiver)
