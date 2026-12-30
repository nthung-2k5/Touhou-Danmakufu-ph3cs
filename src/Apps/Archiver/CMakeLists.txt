add_executable(FileArchiver WIN32
    Application.cpp
    MainWindow.cpp
)

target_link_libraries(FileArchiver PRIVATE
    DnhMain
    DnhWindowing
    DnhArchive::Writer
)

target_optimize_binary(FileArchiver)
dnh_precompiled_headers(FileArchiver)
dnh_utf8_code_page(FileArchiver)
