# Third-party libraries. The vcpkg packages (vcpkg.json) are found here, once, for every target; the rest are fetched
# with CPM.

# --- vcpkg ---------------------------------------------------------------------------------

find_package(SDL3 CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)
find_package(SDL3_mixer CONFIG REQUIRED)
find_package(SDL3_ttf CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(unofficial-luau CONFIG REQUIRED)
find_package(unofficial-sodium CONFIG REQUIRED)
find_package(cpuid CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)

# Static triplets (all the presets': x64-mingw-static, x64-windows-static-md, x64-linux, arm64-osx) name these targets with a
# -static suffix, shared ones (x64-windows) without.
if (TARGET SDL3_image::SDL3_image-static)
    set(DNH_SDL3_IMAGE_TARGET SDL3_image::SDL3_image-static)
else ()
    set(DNH_SDL3_IMAGE_TARGET SDL3_image::SDL3_image)
endif ()
if (TARGET SDL3_mixer::SDL3_mixer-static)
    set(DNH_SDL3_MIXER_TARGET SDL3_mixer::SDL3_mixer-static)
else ()
    set(DNH_SDL3_MIXER_TARGET SDL3_mixer::SDL3_mixer)
endif ()

# SDL3pp (external/SDL3pp), the header-only C++ wrapper of SDL3.
add_library(SDL3pp INTERFACE)
target_include_directories(SDL3pp SYSTEM INTERFACE "${PROJECT_SOURCE_DIR}/external")
target_link_libraries(SDL3pp INTERFACE SDL3::SDL3)

# --- CPM -----------------------------------------------------------------------------------
#
# Versions match what vcpkg.json used to pin. Every package is EXCLUDE_FROM_ALL so only the
# targets we actually link get built (no tests/examples/tools), and static so nothing extra
# has to be shipped beside the executable.

set(BUILD_SHARED_LIBS OFF)

# --- header-only ---------------------------------------------------------------------------

CPMAddPackage(
    NAME glm
    GITHUB_REPOSITORY g-truc/glm
    GIT_TAG 1.0.3
    OPTIONS "GLM_BUILD_TESTS OFF" "GLM_BUILD_INSTALL OFF" "GLM_BUILD_LIBRARY OFF"
    EXCLUDE_FROM_ALL YES
)
CPMAddPackage(
    NAME ctre
    GITHUB_REPOSITORY hanickadot/compile-time-regular-expressions
    GIT_TAG v3.11.0
    OPTIONS "CTRE_BUILD_TESTS OFF" "CTRE_BUILD_PACKAGE OFF"
    EXCLUDE_FROM_ALL YES
)

CPMAddPackage(
    NAME tomlplusplus
    GITHUB_REPOSITORY marzer/tomlplusplus
    GIT_TAG v3.1.0
    OPTIONS "TOMLPLUSPLUS_BUILD_TESTS OFF" "TOMLPLUSPLUS_BUILD_EXAMPLES OFF" "BUILD_TESTING OFF"
    EXCLUDE_FROM_ALL YES
)

CPMAddPackage(
    NAME Taskflow
    GITHUB_REPOSITORY taskflow/taskflow
    GIT_TAG v4.1.0
    OPTIONS "TF_BUILD_BENCHMARKS OFF" "TF_BUILD_CUDA OFF" "TF_BUILD_TESTS OFF" "TF_BUILD_EXAMPLES OFF"
    EXCLUDE_FROM_ALL YES
)

# --- compiled ------------------------------------------------------------------------------

CPMAddPackage(
    NAME quill
    GITHUB_REPOSITORY odygrd/quill
    GIT_TAG v12.1.0
    OPTIONS "QUILL_BUILD_TESTS OFF" "QUILL_BUILD_EXAMPLES OFF" "QUILL_BUILD_BENCHMARKS OFF"
    EXCLUDE_FROM_ALL YES
)

set(_dnh_hwinfo_patch "")
if (NOT WIN32)
    # missing <sstream> in src/linux/disk.cpp (same patch the vcpkg port carried)
    set(_dnh_hwinfo_patch PATCH_COMMAND git apply --ignore-whitespace
        "${CMAKE_CURRENT_LIST_DIR}/patches/lfreist-hwinfo-fix-gcc-build.patch")
endif ()
CPMAddPackage(
    NAME hwinfo
    GITHUB_REPOSITORY lfreist/hwinfo
    GIT_TAG fff0ffb494aa8f8cb8537a35d0032235d6d5b5cc
    ${_dnh_hwinfo_patch}
    OPTIONS "BUILD_EXAMPLES OFF" "BUILD_TESTING OFF" "HWINFO_GPU_OPENCL OFF"
            "HWINFO_STATIC ON" "HWINFO_SHARED OFF"
    EXCLUDE_FROM_ALL YES
)
if (WIN32 AND TARGET hwinfo)
    # The static WMI wrapper inside hwinfo_cpu & co. needs these. GNU ld resolves archives left to right, so they must
    # come after those archives: as INTERFACE links of hwinfo itself they are placed right behind them on any link line.
    target_link_libraries(hwinfo INTERFACE wbemuuid oleaut32 ole32)
endif ()
