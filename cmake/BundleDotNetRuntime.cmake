# Copies the .NET runtime the game needs next to the executable, so the game folder runs on a machine without .NET:
#
#   cmake -DDOTNET_ROOT=<install root> -DDEST=<exe dir>/dotnet [-DVERSION=10.0.13] -P BundleDotNetRuntime.cmake
#
# Only what hostfxr needs is copied: host/fxr/<version> and shared/Microsoft.NETCore.App/<version> (the highest 10.x
# unless VERSION says otherwise). DotNetHost::initialize prefers <exe>/dotnet over the system install when it exists.

if(NOT DOTNET_ROOT OR NOT DEST)
    message(FATAL_ERROR "BundleDotNetRuntime: pass -DDOTNET_ROOT=<dotnet install root> and -DDEST=<folder>")
endif()
if(NOT MAJOR)
    set(MAJOR 10)
endif()

file(GLOB runtimes LIST_DIRECTORIES true "${DOTNET_ROOT}/shared/Microsoft.NETCore.App/${MAJOR}.*")
list(SORT runtimes COMPARE NATURAL)
if(NOT runtimes)
    message(FATAL_ERROR "BundleDotNetRuntime: no Microsoft.NETCore.App ${MAJOR}.x under ${DOTNET_ROOT}/shared")
endif()

if(VERSION)
    set(runtime "${DOTNET_ROOT}/shared/Microsoft.NETCore.App/${VERSION}")
    if(NOT IS_DIRECTORY "${runtime}")
        message(FATAL_ERROR "BundleDotNetRuntime: ${runtime} does not exist")
    endif()
else()
    list(GET runtimes -1 runtime)
endif()
get_filename_component(version "${runtime}" NAME)

# hostfxr is versioned on its own; the one that ships with the runtime has the same number
set(fxr "${DOTNET_ROOT}/host/fxr/${version}")
if(NOT IS_DIRECTORY "${fxr}")
    file(GLOB fxrs LIST_DIRECTORIES true "${DOTNET_ROOT}/host/fxr/${MAJOR}.*")
    list(SORT fxrs COMPARE NATURAL)
    if(NOT fxrs)
        message(FATAL_ERROR "BundleDotNetRuntime: no hostfxr ${MAJOR}.x under ${DOTNET_ROOT}/host/fxr")
    endif()
    list(GET fxrs -1 fxr)
endif()
get_filename_component(fxrVersion "${fxr}" NAME)

file(REMOVE_RECURSE "${DEST}")
file(COPY "${fxr}" DESTINATION "${DEST}/host/fxr")
file(COPY "${runtime}" DESTINATION "${DEST}/shared/Microsoft.NETCore.App")
message(STATUS "Bundled .NET runtime ${version} (hostfxr ${fxrVersion}) into ${DEST}")
