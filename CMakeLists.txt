cmake_minimum_required(VERSION 3.28)

project(Touhou-Danmakufu-ph3cs VERSION 1.4.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Nothing here uses C++20 modules. Without this, ninja scans the whole target for modules before
# compiling any single file, so one broken translation unit stalls every other one.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(GAME_VERSION_STRING "${PROJECT_VERSION}" CACHE STRING "Game version string")
set(PROJECT_VERSION_VARIANT "100" CACHE STRING "Magic :)))")
set(DNH_EXECUTOR_NAME "th_dnh_ph3cs" CACHE STRING "Name of the DnhExecutor executable")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Version.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/danmakufu/Version.hpp"
    @ONLY
)

include_directories(
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

# Each build tree has its own game folder: the executables, and what tools/cmake/GameFolder.cmake copies beside them
# (data/game/, the Luau scripts, local assets), so two builds never overwrite each other's files
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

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
        # The engine reads environment variables with std::getenv, which the CRT's "use _dupenv_s" deprecation flags
        _CRT_SECURE_NO_WARNINGS
    )

    add_link_options($<$<NOT:$<CONFIG:Debug>>:/MANIFESTUAC:NO>)
else ()
    add_compile_options(
        -Wno-deprecated-literal-operator
    )
endif()

if(MINGW)
    # Link everything statically: with the static vcpkg triplet, this also takes in LLVM-MinGW's libc++, libunwind and
    # compiler-rt, and libwinpthread, so the executables need nothing beside them but Windows' own DLLs, the UCRT included
    # (and nethost.dll with the .NET backend).
    add_link_options(-static)
endif()

if(WIN32)
    # windows.h's min/max macros break std::numeric_limits<T>::max() and friends
    add_compile_definitions(NOMINMAX)
endif()

include(tools/cmake/CPM.cmake)
include(tools/cmake/Dependencies.cmake)
include(tools/cmake/Optimization.cmake)
include(tools/cmake/PrecompiledHeaders.cmake)
include(tools/cmake/Utf8CodePage.cmake)
include(tools/cmake/Glad.cmake)
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/tools/cmake/")

# The .NET (C#) scripting backend, next to the Luau one: needs the .NET 11 SDK to build and the .NET 11 runtime to run.
# Coral (external/Coral) hosts the runtime; the managed half is extras/dotnet/src/Danmakufu.Host.
option(DNH_ENABLE_DOTNET "Build the .NET (C#) scripting backend" OFF)

add_subdirectory(src)

option(DNH_BUILD_TESTS "Build the native unit tests (DnhTests)" ON)
if(DNH_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
