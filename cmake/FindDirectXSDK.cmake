# cmake/FindDirectXSDK.cmake
# Locates the legacy DirectX SDK (June 2010).
# Sets:
#   DXSDK_FOUND           — TRUE if found
#   DXSDK_INCLUDE_DIR     — path to d3d9.h etc.
#   DXSDK_LIBRARY_DIR     — path to x86 .lib files
#   DXSDK::DX9            — imported interface target
#
# NOTE: This find-module is only needed until Phase 3/4 replaces
#       Direct3D 9 with SDL3 + OpenGL 4.6 (glbinding).

if(TARGET DXSDK::DX9)
    return()
endif()

# Prefer DXSDK_DIR environment variable (set by the DX SDK installer)
set(_dxsdk_hints "")
if(DEFINED ENV{DXSDK_DIR})
    list(APPEND _dxsdk_hints "$ENV{DXSDK_DIR}")
endif()

find_path(DXSDK_INCLUDE_DIR
    NAMES d3d9.h
    HINTS ${_dxsdk_hints}
    PATH_SUFFIXES Include
    DOC "DirectX SDK include directory")

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(_dxsdk_arch x86)
else()
    set(_dxsdk_arch x64)
endif()

find_path(DXSDK_LIBRARY_DIR
    NAMES d3d9.lib
    HINTS ${_dxsdk_hints}
    PATH_SUFFIXES "Lib/${_dxsdk_arch}"
    DOC "DirectX SDK library directory")

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(DirectXSDK
    REQUIRED_VARS DXSDK_INCLUDE_DIR DXSDK_LIBRARY_DIR)

if(DirectXSDK_FOUND)
    add_library(DXSDK::DX9 INTERFACE IMPORTED)
    target_include_directories(DXSDK::DX9 INTERFACE "${DXSDK_INCLUDE_DIR}")
    target_link_directories(DXSDK::DX9 INTERFACE "${DXSDK_LIBRARY_DIR}")
    message(STATUS "Found DirectX SDK: ${DXSDK_INCLUDE_DIR}")
else()
    message(WARNING
        "DirectX SDK not found. Set DXSDK_DIR environment variable "
        "to the root of the June 2010 DirectX SDK installation. "
        "This is only required until Phase 3/4 replaces D3D9 with OpenGL.")
endif()

unset(_dxsdk_hints)
unset(_dxsdk_arch)
