# The toolchain the x64-mingw-clang-static triplet builds packages with: vcpkg's scripts/toolchains/mingw.cmake, with
# LLVM-MinGW's clang named instead of the x86_64-w64-mingw32-gcc/g++ that one looks up. The compilers are looked for in
# C:\LLVM-MinGW\bin (where the mingw presets and CI expect it) before PATH: CMake re-runs itself from whatever shell runs
# the build, and that PATH may not have LLVM-MinGW on it.
if(NOT _DNH_MINGW_CLANG_TOOLCHAIN)
    set(_DNH_MINGW_CLANG_TOOLCHAIN 1)

    list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
        VCPKG_CRT_LINKAGE VCPKG_TARGET_ARCHITECTURE
        VCPKG_C_FLAGS VCPKG_CXX_FLAGS
        VCPKG_C_FLAGS_DEBUG VCPKG_CXX_FLAGS_DEBUG
        VCPKG_C_FLAGS_RELEASE VCPKG_CXX_FLAGS_RELEASE
        VCPKG_LINKER_FLAGS VCPKG_LINKER_FLAGS_RELEASE VCPKG_LINKER_FLAGS_DEBUG
    )

    if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
        set(CMAKE_CROSSCOMPILING OFF CACHE BOOL "")
    endif()
    set(CMAKE_SYSTEM_NAME Windows CACHE STRING "" FORCE)
    set(CMAKE_SYSTEM_PROCESSOR x86_64 CACHE STRING "")

    foreach(lang C CXX)
        set(CMAKE_${lang}_COMPILER_TARGET "x86_64-w64-windows-gnu" CACHE STRING "")
    endforeach()

    set(_dnh_llvm_mingw_bin "C:/LLVM-MinGW/bin")
    find_program(CMAKE_C_COMPILER clang HINTS "${_dnh_llvm_mingw_bin}" REQUIRED)
    find_program(CMAKE_CXX_COMPILER clang++ HINTS "${_dnh_llvm_mingw_bin}" REQUIRED)
    find_program(CMAKE_RC_COMPILER NAMES llvm-windres windres HINTS "${_dnh_llvm_mingw_bin}")

    string(APPEND CMAKE_C_FLAGS_INIT " ${VCPKG_C_FLAGS} ")
    string(APPEND CMAKE_CXX_FLAGS_INIT " ${VCPKG_CXX_FLAGS} ")
    string(APPEND CMAKE_C_FLAGS_DEBUG_INIT " ${VCPKG_C_FLAGS_DEBUG} ")
    string(APPEND CMAKE_CXX_FLAGS_DEBUG_INIT " ${VCPKG_CXX_FLAGS_DEBUG} ")
    string(APPEND CMAKE_C_FLAGS_RELEASE_INIT " ${VCPKG_C_FLAGS_RELEASE} ")
    string(APPEND CMAKE_CXX_FLAGS_RELEASE_INIT " ${VCPKG_CXX_FLAGS_RELEASE} ")

    foreach(kind MODULE SHARED EXE)
        string(APPEND CMAKE_${kind}_LINKER_FLAGS_INIT " ${VCPKG_LINKER_FLAGS} ")
        string(APPEND CMAKE_${kind}_LINKER_FLAGS_DEBUG_INIT " ${VCPKG_LINKER_FLAGS_DEBUG} ")
        string(APPEND CMAKE_${kind}_LINKER_FLAGS_RELEASE_INIT " ${VCPKG_LINKER_FLAGS_RELEASE} ")
    endforeach()
endif()
