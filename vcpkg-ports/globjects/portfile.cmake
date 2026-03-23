vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO cginternals/globjects
    REF ed3f8eeb44b509c3b914ac80d27e325441937575
    SHA512 337a3671bc0a19cac6009a734d7ef35c677aa7db4d1180216d946e599dbb3f9a72f087ba798c8128400e27f631c0874dc3e28ff7ba5843fa06b8e3be00fbde8b
    HEAD_REF master
    PATCHES
        system-install.patch
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DGIT_REV=0
)

vcpkg_cmake_install()

vcpkg_cmake_config_fixup(CONFIG_PATH share/globjects/cmake/globjects)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")

file(WRITE "${CURRENT_PACKAGES_DIR}/share/globjects/globjects-config.cmake" "include(CMakeFindDependencyMacro)
find_dependency(glm)
find_dependency(glbinding)

include(\${CMAKE_CURRENT_LIST_DIR}/globjects-export.cmake)
")

# Handle copyright
file(RENAME "${CURRENT_PACKAGES_DIR}/share/${PORT}/LICENSE" "${CURRENT_PACKAGES_DIR}/share/${PORT}/copyright")

vcpkg_copy_pdbs()
