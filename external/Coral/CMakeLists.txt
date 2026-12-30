# Coral: a C++ wrapper around hostfxr, to host the .NET runtime and call into managed code (see FORK_PATCHES.md).
#
# Coral.Native is a static library built here. Coral.Managed (the managed half it loads at run time) is a C# project that the
# parent builds with `dotnet build` next to the executable: this file only says where it is (CORAL_MANAGED_PROJECT).

include("${CMAKE_SOURCE_DIR}/tools/cmake/DotNetHost.cmake")

file(GLOB CORAL_NATIVE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Coral.Native/Source/Coral/*.cpp")

add_library(Coral.Native STATIC ${CORAL_NATIVE_SOURCES})
target_include_directories(Coral.Native
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Coral.Native/Include" "${DOTNET_HOST_NATIVE_DIR}"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Coral.Native/Source")
target_precompile_headers(Coral.Native PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Coral.Native/Source/CoralPCH.hpp")
target_link_libraries(Coral.Native PUBLIC "${DOTNET_HOST_LIBRARY}" ${CMAKE_DL_LIBS})

# Its use of its own deprecated global type cache is not ours to fix
if(MSVC)
    target_compile_options(Coral.Native PRIVATE /wd4996)
else()
    target_compile_options(Coral.Native PRIVATE -Wno-deprecated-declarations)
endif()

set(DOTNET_HOST_NATIVE_DIR "${DOTNET_HOST_NATIVE_DIR}" PARENT_SCOPE) # the executor copies nethost.dll from there
set(CORAL_MANAGED_PROJECT "${CMAKE_CURRENT_SOURCE_DIR}/Coral.Managed/Coral.Managed-Static.csproj" PARENT_SCOPE)
