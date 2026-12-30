# Locates the installed .NET SDK's native-hosting files (nethost.h, hostfxr.h, coreclr_delegates.h and nethost.lib /
# libnethost.a), for Coral (external/Coral), which hosts the .NET runtime for the .NET scripting backend.
#
# There is no vcpkg port for .NET native hosting: the SDK ships everything under
# <dotnet root>/packs/Microsoft.NETCore.App.Host.<rid>/<version>/runtimes/<rid>/native/ (on Linux distributions that split
# the SDK, that is the dotnet-apphost-pack package). nethost only finds hostfxr; which runtime then runs is decided by
# the runtime config of what is hosted, so any pack of a recent major will do.
#
# Sets: DOTNET_EXECUTABLE, DOTNET_ROOT, DOTNET_HOST_NATIVE_DIR (headers and library), DOTNET_HOST_LIBRARY.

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
        "DotNetHost: no Microsoft.NETCore.App.Host.${DOTNET_HOST_RID} pack found under ${DOTNET_ROOT}/packs - install a "
        ".NET SDK that includes the ${DOTNET_HOST_RID} apphost pack (or set DOTNET_ROOT to the install that has it).")
endif()
list(SORT DOTNET_HOST_PACK_DIRS COMPARE NATURAL)
list(GET DOTNET_HOST_PACK_DIRS -1 DOTNET_HOST_PACK_DIR) # highest installed version wins

set(DOTNET_HOST_NATIVE_DIR "${DOTNET_HOST_PACK_DIR}/runtimes/${DOTNET_HOST_RID}/native")
set(DOTNET_HOST_LIBRARY "${DOTNET_HOST_NATIVE_DIR}/${DOTNET_HOST_LIBRARY_NAME}")

if(NOT EXISTS "${DOTNET_HOST_LIBRARY}")
    message(FATAL_ERROR "DotNetHost: ${DOTNET_HOST_LIBRARY_NAME} not found at ${DOTNET_HOST_LIBRARY}")
endif()

message(STATUS "DotNetHost: ${DOTNET_HOST_RID}, nethost from ${DOTNET_HOST_NATIVE_DIR}")
