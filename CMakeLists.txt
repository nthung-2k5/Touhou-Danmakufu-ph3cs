cmake_minimum_required(VERSION 3.28)

set(VCPKG_OVERLAY_PORTS "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-ports")
set(VCPKG_OVERLAY_TRIPLETS "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-triplets")

project(Touhou-Danmakufu-ph3cs VERSION 1.4.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(GAME_VERSION_STRING "${PROJECT_VERSION}" CACHE STRING "Game version string")
set(PROJECT_VERSION_VARIANT "100" CACHE STRING "Magic :)))")
set(DNH_EXECUTOR_NAME "th_dnh_ph3sx" CACHE STRING "Name of the DnhExecutor executable")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Version.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.hpp"
    @ONLY
)

include_directories(
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY         "${CMAKE_SOURCE_DIR}/bin_th_dnh")

if(MSVC)
    add_compile_options(
        /utf-8          # source & execution charset both UTF-8
        /MP             # parallel compilation
        /W3             # warning level 3
        /GR             # RTTI (required by existing code)
        /Zc:__cplusplus # accurate __cplusplus macro value
    )

    add_compile_definitions(
        _UNICODE
        UNICODE
    )

    add_link_options($<$<NOT:$<CONFIG:Debug>>:/MANIFESTUAC:NO>)
else ()
    add_compile_options(
        -Wno-deprecated-literal-operator
    )
endif()

include(cmake/CPM.cmake)
include(cmake/Optimization.cmake)
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/")

include_directories("${CMAKE_CURRENT_SOURCE_DIR}/external")
add_subdirectory(source)
