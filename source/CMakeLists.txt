#[[CPMAddPackage(
    URI "gh:cginternals/glbinding@3.5"
    OPTIONS
    "OPTION_BUILD_TOOLS OFF"
    "OPTION_BUILD_EXAMPLES OFF"
    "BUILD_SHARED_LIBS OFF"
    "OPTION_BUILD_WITH_LTO ON"
)]]

# ---------------------------------------------------------------------------
# Libraries
# ---------------------------------------------------------------------------
add_subdirectory(Util)
add_subdirectory(Windowing)
add_subdirectory(Archive)
add_subdirectory(Main)
add_subdirectory(Input)
add_subdirectory(Configuration)

# ---------------------------------------------------------------------------
# Executables
# ---------------------------------------------------------------------------
add_subdirectory(DnhExecutor)
add_subdirectory(DnhConfig)
add_subdirectory(FileArchiver)