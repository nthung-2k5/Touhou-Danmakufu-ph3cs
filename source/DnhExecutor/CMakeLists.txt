add_executable(DnhExecutor
    Application.cpp

    Audio/Audio.cpp

    Binding/src/ObjSound.cpp

    Graphics/DxScriptObjClone.cpp
    Graphics/DxText.cpp
    Graphics/DxObject.cpp
    Graphics/Graphics.cpp
    Graphics/DxWindow.cpp
    Graphics/DxScript.cpp
    Graphics/Camera.cpp
    Graphics/DxUtility.cpp
    Graphics/DxUtilityIntersection.cpp
    Graphics/GLSL.cpp
    Graphics/MetasequoiaMesh.cpp
    Graphics/RenderObject.cpp
    Graphics/ScriptManager.cpp
    Graphics/Shader.cpp
    Graphics/SystemPanel.cpp
    Graphics/Texture.cpp
    Graphics/TransitionEffect.cpp
    Graphics/VertexBuffer.cpp

    Input/ReplayInputManager.cpp

    Utility/Utility.cpp
    # Resource file (version info, icon, manifest)
    DnhExecuter.rc

    Utility/System.cpp
    Utility/FpsController.cpp

    File/FileManager.cpp
    Utility/RandProvider.cpp
    Utility/CpuInformation.cpp
    Utility/ImGuiLogWindow.cpp
    MainWindow.cpp
    Assets/AssetManager.hpp
    Utility/ShaderParser.cpp
    Utility/ShaderParser.hpp
    Audio/AudioGroup.cpp
    Audio/AudioGroup.hpp
    Audio/AudioPlayer.cpp
    Audio/AudioPlayer.hpp
    Audio/AudioSource.cpp
    Audio/AudioSource.hpp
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
find_package(glm CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)
find_package(SDL3_ttf CONFIG REQUIRED)
find_package(Taskflow CONFIG REQUIRED)
find_package(ctre CONFIG REQUIRED)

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
    glm::glm-header-only
    SDL3_image::SDL3_image-static
    SDL3_ttf::SDL3_ttf
    Taskflow::Taskflow
    ctre::ctre
)
