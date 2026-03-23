set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_ENV_PASSTHROUGH PATH)

set(VCPKG_CMAKE_SYSTEM_NAME MinGW)

set(VCPKG_BUILD_TYPE release)

set(VCPKG_CXX_FLAGS "${VCPKG_CXX_FLAGS} -ffunction-sections -fdata-sections -flto=auto -fno-fat-lto-objects -O3")
set(VCPKG_C_FLAGS "${VCPKG_C_FLAGS} -ffunction-sections -fdata-sections -flto=auto -fno-fat-lto-objects -O3")

set(ENV{AR} "gcc-ar")
set(ENV{NM} "gcc-nm")
set(ENV{RANLIB} "gcc-ranlib")

list(APPEND VCPKG_MAKE_CONFIGURE_OPTIONS
    "AR=gcc-ar"
    "NM=gcc-nm"
    "RANLIB=gcc-ranlib"
)

list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS
    "-DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON"
)