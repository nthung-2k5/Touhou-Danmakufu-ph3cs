add_executable(DnhExecutor
    Application.cpp

    Audio/Audio.cpp

    Binding/src/ObjSound.cpp

    Utility/Utility.cpp
    # Resource file (version info, icon, manifest)
    DnhExecuter.rc
    Utility/System.cpp
    Utility/System.hpp
    File/FileManager.cpp
    File/FileManager.hpp
    Utility/RandProvider.cpp
    Utility/CpuInformation.cpp
    Utility/ImGuiLogWindow.cpp
    MainWindow.cpp
    MainWindow.hpp
)

set_target_properties(DnhExecutor PROPERTIES
    OUTPUT_NAME ${DNH_EXECUTOR_NAME}
)

target_include_directories(DnhExecutor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} Binding/include)

find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h")
target_include_directories(DnhExecutor PRIVATE ${MINIAUDIO_INCLUDE_DIRS})

find_package(cpuid CONFIG REQUIRED)
find_package(globjects CONFIG REQUIRED)
find_package(PhysFS REQUIRED)
find_package(lfreist-hwinfo CONFIG REQUIRED)

target_include_directories(DnhExecutor PRIVATE ${PHYSFS_INCLUDE_DIR})

target_link_libraries(DnhExecutor PRIVATE
    DnhMain
    DnhInput
    DnhConfiguration
    DnhArchive::Reader
    DnhWindow

    globjects::globjects
    cpuid::cpuid
    lfreist-hwinfo::hwinfo
    ${PHYSFS_LIBRARY}
)
