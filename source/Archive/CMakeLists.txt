find_package(zstd CONFIG REQUIRED)
find_package(unofficial-sodium CONFIG REQUIRED)

add_library(DnhArchive_Common OBJECT CompressorStream.cpp
    ArchiveEncryption.cpp)
target_include_directories(DnhArchive_Common PRIVATE include/Archive)
target_link_libraries(DnhArchive_Common PUBLIC DnhUtil PRIVATE zstd::libzstd unofficial-sodium::sodium)

add_library(DnhArchive_Reader STATIC $<TARGET_OBJECTS:DnhArchive_Common> ArchiveFile.cpp)
target_link_libraries(DnhArchive_Reader PUBLIC DnhArchive_Common)
target_include_directories(DnhArchive_Reader PUBLIC include PRIVATE include/Archive)
add_library(DnhArchive::Reader ALIAS DnhArchive_Reader)
target_optimize_binary(DnhArchive_Reader)

add_library(DnhArchive_Writer STATIC $<TARGET_OBJECTS:DnhArchive_Common> FileArchiver.cpp)
target_link_libraries(DnhArchive_Writer PUBLIC DnhArchive_Common)
target_include_directories(DnhArchive_Writer PUBLIC include PRIVATE include/Archive)
add_library(DnhArchive::Writer ALIAS DnhArchive_Writer)
target_optimize_binary(DnhArchive_Writer)
