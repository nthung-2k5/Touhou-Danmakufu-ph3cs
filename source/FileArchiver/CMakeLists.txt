add_executable(FileArchiver WIN32
    Application.cpp
    MainWindow.cpp
)

target_link_libraries(FileArchiver PRIVATE
    DnhMain
    DnhWindow
    DnhArchive::Writer
)

target_optimize_binary(FileArchiver)
