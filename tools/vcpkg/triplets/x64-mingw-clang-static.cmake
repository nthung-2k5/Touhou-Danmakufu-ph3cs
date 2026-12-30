# vcpkg's x64-mingw-static, built with LLVM-MinGW (clang, libc++, lld) instead of GCC. vcpkg's own MinGW toolchain looks the
# compilers up as x86_64-w64-mingw32-gcc/g++, which is whichever MinGW comes first on PATH: a GCC one there would build
# the packages against libstdc++, and they would not link with the engine. The toolchain beside this file names clang.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_ENV_PASSTHROUGH_UNTRACKED PATH)

set(VCPKG_CMAKE_SYSTEM_NAME MinGW)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/toolchains/mingw-clang.cmake")

# Ports whose sources lean on libstdc++ including more headers than the standard asks: libc++ does not, so they get the
# missing header forced in. (The trailing space: some ports append their own flags with no space in front.)
if(PORT STREQUAL "jhasse-poly2tri")
    set(VCPKG_C_FLAGS "")
    set(VCPKG_CXX_FLAGS "-include ostream ")
endif()
