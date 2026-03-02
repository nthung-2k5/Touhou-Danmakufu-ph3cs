cmake_minimum_required(VERSION 3.28)

# vcpkg toolchain must be injected before project() — set CMAKE_TOOLCHAIN_FILE on the
# cmake command line or via the VCPKG_ROOT environment variable:
#   cmake -B build -G "Visual Studio 18 2026" -A Win32
#         -DCMAKE_TOOLCHAIN_FILE=<vcpkg-root>/scripts/buildsystems/vcpkg.cmake
if(DEFINED ENV{VCPKG_ROOT} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
        CACHE STRING "vcpkg toolchain file")
endif()

set(CMAKE_CXX_MODULE_STD ON)

project(GcProject VERSION 1.0.0 LANGUAGES CXX RC)

# ---------------------------------------------------------------------------
# C++23 — required throughout the migration
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# Output directories (match legacy .vcxproj output)
# ---------------------------------------------------------------------------
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY         "${CMAKE_SOURCE_DIR}/bin_th_dnh")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${CMAKE_SOURCE_DIR}/bin_th_dnh")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_SOURCE_DIR}/bin_th_dnh")

# ---------------------------------------------------------------------------
# MSVC compiler / linker flags
# ---------------------------------------------------------------------------
if(MSVC)
    # /utf-8            — source & execution charset both UTF-8
    # /MP               — parallel compilation
    # /W3               — warning level 3
    # /GR               — RTTI (required by existing code)
    # /Zc:__cplusplus   — accurate __cplusplus macro value
    # /permissive-      — standard-conformance mode
    add_compile_options(
        /utf-8
        /MP
        /W3
        /GR
        /Zc:__cplusplus
        /permissive-
        # C++23: use latest standard flag so MSVC enables all C++23 features including
        # std library modules. CMake sets /std:c++23 via CMAKE_CXX_STANDARD; we
        # additionally enable the experimental module support switch.
        $<$<CXX_COMPILER_ID:MSVC>:/experimental:module>
    )

    # Enable C++ standard library module support (CMake 3.28+, MSVC)
    # This causes CMake to pre-build the `std` and `std.compat` modules.
    if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.28")
        set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD
            "0e5b6991-d74f-4b3d-a41c-cf096e0b2508" CACHE STRING "" FORCE)
        set(CMAKE_CXX_MODULE_STD ON)
    endif()

    add_compile_definitions(
        WIN32
        _WINDOWS
        UNICODE
        _UNICODE
    )

    # Suppress LIBCMT / MSVCRT conflict that the legacy project suppressed
    add_link_options($<$<NOT:$<CONFIG:Debug>>:/NODEFAULTLIB:libcmt.lib>)

    # Link-time code generation for release builds
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

    # Per-Monitor-DPI aware manifest option (was set in .vcxproj manifests)
    add_link_options($<$<NOT:$<CONFIG:Debug>>:/MANIFESTUAC:NO>)
endif()

# ---------------------------------------------------------------------------
# Platform helpers
# ---------------------------------------------------------------------------
include(cmake/FindDirectXSDK.cmake)
include(cmake/GcLibSources.cmake)

# Phase 1 dependencies (via vcpkg)
find_package(zstd CONFIG REQUIRED)
find_package(unofficial-sodium CONFIG REQUIRED)

# Legacy static libraries (ogg, vorbis) still live in library/
# These will be removed phase by phase as the migration proceeds.
link_directories("${CMAKE_SOURCE_DIR}/library")

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------
add_subdirectory(source/TouhouDanmakufu/DnhExecutor)
add_subdirectory(source/TouhouDanmakufu/DnhConfig)
add_subdirectory(source/FileArchiver)
