# Locates the installed .NET SDK's native-hosting headers/library (nethost.h, hostfxr.h,
# coreclr_delegates.h, nethost.lib / libnethost.a) and provides dnh_add_managed_project() to build a
# managed (C#) project with `dotnet build` as part of the native CMake build.
#
# There is no vcpkg port for .NET native hosting (it isn't a C/C++ library in the usual sense) -
# the SDK ships everything needed locally, under
# <dotnet root>/packs/Microsoft.NETCore.App.Host.<rid>/<version>/runtimes/<rid>/native/, once the
# matching SDK/workload is installed (on Linux distributions that split the SDK, that is the
# dotnet-apphost-pack package). This targets framework-dependent hosting: at run time, nethost's
# get_hostfxr_path() resolves hostfxr from the system's installed .NET runtime, so the machine
# running the game needs a system-wide .NET runtime install matching DOTNET_TARGET_TFM below -
# unless a runtime was copied to <exe dir>/dotnet (the bundle_dotnet_runtime target, see
# BundleDotNetRuntime.cmake), which DotNetHost::initialize then prefers.

find_program(DOTNET_EXECUTABLE dotnet REQUIRED)

# /usr/bin/dotnet (and the Windows/macOS shims) are usually links into the real install root
if(NOT DOTNET_ROOT AND DEFINED ENV{DOTNET_ROOT})
    set(DOTNET_ROOT "$ENV{DOTNET_ROOT}")
endif()
if(NOT DOTNET_ROOT)
    file(REAL_PATH "${DOTNET_EXECUTABLE}" DOTNET_EXECUTABLE_REAL)
    get_filename_component(DOTNET_ROOT "${DOTNET_EXECUTABLE_REAL}" DIRECTORY)
endif()

# The runtime identifier of the machine we build for: the executable and nethost must match
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" DNH_PROCESSOR)
if(DNH_PROCESSOR MATCHES "^(amd64|x86_64|x64)$")
    set(DNH_RID_ARCH "x64")
elseif(DNH_PROCESSOR MATCHES "^(arm64|aarch64)$")
    set(DNH_RID_ARCH "arm64")
else()
    message(FATAL_ERROR "DotNetHost: unsupported processor '${CMAKE_SYSTEM_PROCESSOR}'")
endif()

if(WIN32)
    set(DOTNET_HOST_RID "win-${DNH_RID_ARCH}")
    set(DOTNET_HOST_LIBRARY_NAME "nethost.lib")
elseif(APPLE)
    set(DOTNET_HOST_RID "osx-${DNH_RID_ARCH}")
    set(DOTNET_HOST_LIBRARY_NAME "libnethost.a")
else()
    set(DOTNET_HOST_RID "linux-${DNH_RID_ARCH}")
    set(DOTNET_HOST_LIBRARY_NAME "libnethost.a")
endif()

set(DOTNET_TARGET_TFM "net10.0" CACHE STRING "Target Framework Moniker for the managed host and script projects")

file(GLOB DOTNET_HOST_PACK_DIRS "${DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.${DOTNET_HOST_RID}/*")
if(NOT DOTNET_HOST_PACK_DIRS AND NOT WIN32 AND NOT APPLE)
    # Distribution-built SDKs (Fedora, RHEL, Ubuntu ...) name their packs after the distribution, e.g.
    # Microsoft.NETCore.App.Host.fedora.43-x64, instead of linux-x64.
    file(GLOB DNH_DISTRO_PACKS "${DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.*-${DNH_RID_ARCH}")
    list(SORT DNH_DISTRO_PACKS COMPARE NATURAL)
    if(DNH_DISTRO_PACKS)
        list(GET DNH_DISTRO_PACKS -1 DNH_DISTRO_PACK)
        get_filename_component(DNH_DISTRO_PACK_NAME "${DNH_DISTRO_PACK}" NAME)
        string(REPLACE "Microsoft.NETCore.App.Host." "" DOTNET_HOST_RID "${DNH_DISTRO_PACK_NAME}")
        file(GLOB DOTNET_HOST_PACK_DIRS "${DNH_DISTRO_PACK}/*")
    endif()
endif()
if(NOT DOTNET_HOST_PACK_DIRS)
    message(FATAL_ERROR
        "DotNetHost: no Microsoft.NETCore.App.Host.${DOTNET_HOST_RID} pack found under "
        "${DOTNET_ROOT}/packs - install a .NET SDK that includes the ${DOTNET_HOST_RID} apphost pack "
        "(or set DOTNET_ROOT to the install that has it).")
endif()
list(SORT DOTNET_HOST_PACK_DIRS COMPARE NATURAL)
list(GET DOTNET_HOST_PACK_DIRS -1 DOTNET_HOST_PACK_DIR) # highest installed version wins

set(DOTNET_HOST_NATIVE_DIR "${DOTNET_HOST_PACK_DIR}/runtimes/${DOTNET_HOST_RID}/native")
set(DOTNET_HOST_INCLUDE_DIR "${DOTNET_HOST_NATIVE_DIR}")
set(DOTNET_HOST_LIBRARY "${DOTNET_HOST_NATIVE_DIR}/${DOTNET_HOST_LIBRARY_NAME}")

if(NOT EXISTS "${DOTNET_HOST_LIBRARY}")
    message(FATAL_ERROR "DotNetHost: ${DOTNET_HOST_LIBRARY_NAME} not found at ${DOTNET_HOST_LIBRARY}")
endif()

message(STATUS "DotNetHost: ${DOTNET_HOST_RID}, nethost from ${DOTNET_HOST_NATIVE_DIR}")

# Builds a managed C# project with `dotnet build` and copies its output (assembly +
# .runtimeconfig.json + .deps.json) next to <TARGET>'s binary, so the native executable can load
# it at runtime via hostfxr. Re-runs whenever any .cs file under the project's directory changes
# (mirrors the CONFIGURE_DEPENDS glob pattern EmbedBuiltinShaders.cmake already uses for .glsl
# files in this repo).
# An optional third argument puts the output in that sub-folder of the executable's directory
# (script DLLs go to script/<name>/ where the script-select screen scans for them).
function(dnh_add_managed_project TARGET PROJECT_PATH)
    set(OUT_SUBDIR "${ARGV2}")
    get_filename_component(PROJECT_NAME "${PROJECT_PATH}" NAME_WE)
    get_filename_component(PROJECT_DIR "${PROJECT_PATH}" DIRECTORY)

    file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS "${PROJECT_DIR}/*.cs")

    string(REPLACE "/" "_" STAMP_SUFFIX "${OUT_SUBDIR}")
    set(STAMP_FILE "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}${STAMP_SUFFIX}.managed.stamp")

    add_custom_command(
        OUTPUT "${STAMP_FILE}"
        COMMAND "${DOTNET_EXECUTABLE}" build "${PROJECT_PATH}"
                -c $<IF:$<CONFIG:Debug>,Debug,Release>
                -o "$<TARGET_FILE_DIR:${TARGET}>/${OUT_SUBDIR}"
        COMMAND "${CMAKE_COMMAND}" -E touch "${STAMP_FILE}"
        DEPENDS "${PROJECT_PATH}" ${PROJECT_SOURCES}
        COMMENT "Building managed project ${PROJECT_NAME}"
        VERBATIM
    )
    set(MANAGED_TARGET "${PROJECT_NAME}_managed")
    if(OUT_SUBDIR)
        string(REPLACE "/" "_" MANAGED_TARGET "${PROJECT_NAME}_${OUT_SUBDIR}_managed")
    endif()
    add_custom_target(${MANAGED_TARGET} DEPENDS "${STAMP_FILE}")
    add_dependencies(${TARGET} ${MANAGED_TARGET})

    # Every project (transitively) builds Danmakufu.Host into its own obj/ folder, so two `dotnet build`s running
    # at once collide on those files: chain all managed projects so they build one after another.
    get_property(DNH_PREVIOUS_MANAGED GLOBAL PROPERTY DNH_LAST_MANAGED_TARGET)
    if(DNH_PREVIOUS_MANAGED)
        add_dependencies(${MANAGED_TARGET} ${DNH_PREVIOUS_MANAGED})
    endif()
    set_property(GLOBAL PROPERTY DNH_LAST_MANAGED_TARGET ${MANAGED_TARGET})
endfunction()
