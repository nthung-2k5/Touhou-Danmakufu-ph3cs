cmake_minimum_required(VERSION 3.28)

# vcpkg toolchain must be injected before project() — set CMAKE_TOOLCHAIN_FILE on the
# cmake command line or via the VCPKG_ROOT environment variable:
#   cmake -B build -G "Visual Studio 18 2026" -A Win32
#         -DCMAKE_TOOLCHAIN_FILE=<vcpkg-root>/scripts/buildsystems/vcpkg.cmake
#if(DEFINED ENV{VCPKG_ROOT} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
#    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
#        CACHE STRING "vcpkg toolchain file")
#endif()

# Corrade and Magnum are weird
set(VCPKG_OVERLAY_PORTS "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-ports")
set(VCPKG_OVERLAY_TRIPLETS "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-triplets")

project(GcProject VERSION 1.4.0.1 LANGUAGES CXX)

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

# ---------------------------------------------------------------------------
# Output directories
# ---------------------------------------------------------------------------
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY         "${CMAKE_SOURCE_DIR}/bin_th_dnh")

# ---------------------------------------------------------------------------
# MSVC compiler / linker flags
# ---------------------------------------------------------------------------
if(MSVC)
    # /utf-8            — source & execution charset both UTF-8
    # /MP               — parallel compilation
    # /W3               — warning level 3
    # /GR               — RTTI (required by existing code)
    # /Zc:__cplusplus   — accurate __cplusplus macro value
    add_compile_options(
        /utf-8
        /MP
        /W3
        /GR
        /Zc:__cplusplus
    )

    add_compile_definitions(
        _UNICODE
        UNICODE
    )


    # Per-Monitor-DPI aware manifest option (was set in .vcxproj manifests)
    add_link_options($<$<NOT:$<CONFIG:Debug>>:/MANIFESTUAC:NO>)
else ()
    # Magnum Math is weird
    add_compile_options(
        -Wno-deprecated-literal-operator
    )
endif()

# ---------------------------------------------------------------------------
# Platform helpers
# ---------------------------------------------------------------------------
include(cmake/GcLibSources.cmake)
include(cmake/CPM.cmake)
include(cmake/Optimization.cmake)
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/")


add_subdirectory(source)
