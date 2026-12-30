# Fetches glad2 (the vcpkg "glad" port is outdated) with CPM and generates an OpenGL 4.6 core
# loader as the static library target `glad_gl_core_46`.
#
# glad2's generator is a Python module that needs `jinja2` at configure/build time. If the
# Python found on this machine doesn't have it, a private venv is created in the build tree and
# jinja2 is pip-installed there; glad's CMake then uses that interpreter (it honors a preset
# Python_EXECUTABLE).

enable_language(C)

find_package(Python COMPONENTS Interpreter REQUIRED)

execute_process(
    COMMAND "${Python_EXECUTABLE}" -c "import jinja2"
    RESULT_VARIABLE DNH_JINJA2_MISSING
    OUTPUT_QUIET ERROR_QUIET
)

if (DNH_JINJA2_MISSING)
    set(DNH_GLAD_VENV "${CMAKE_BINARY_DIR}/glad-venv")
    if (WIN32)
        set(DNH_GLAD_VENV_PYTHON "${DNH_GLAD_VENV}/Scripts/python.exe")
    else ()
        set(DNH_GLAD_VENV_PYTHON "${DNH_GLAD_VENV}/bin/python")
    endif ()

    if (NOT EXISTS "${DNH_GLAD_VENV_PYTHON}")
        message(STATUS "Glad: jinja2 not found for ${Python_EXECUTABLE}, creating venv ${DNH_GLAD_VENV}")
        execute_process(COMMAND "${Python_EXECUTABLE}" -m venv "${DNH_GLAD_VENV}" RESULT_VARIABLE rc)
        if (rc)
            message(FATAL_ERROR "Glad: failed to create a Python venv (needed for jinja2)")
        endif ()
        execute_process(
            COMMAND "${DNH_GLAD_VENV_PYTHON}" -m pip install --disable-pip-version-check jinja2
            RESULT_VARIABLE rc
        )
        if (rc)
            message(FATAL_ERROR "Glad: 'pip install jinja2' failed")
        endif ()
    endif ()

    # find_package(Python) above already set a *normal* Python_EXECUTABLE in this scope, which
    # shadows the cache entry - and glad_add_library() reads the normal variable. Set both.
    set(Python_EXECUTABLE "${DNH_GLAD_VENV_PYTHON}" CACHE FILEPATH "Python used by the glad generator" FORCE)
    set(Python_EXECUTABLE "${DNH_GLAD_VENV_PYTHON}")
endif ()

CPMAddPackage(
    NAME glad
    GITHUB_REPOSITORY Dav1dde/glad
    GIT_TAG v2.0.8
    SOURCE_SUBDIR cmake
)

glad_add_library(glad_gl_core_46 STATIC REPRODUCIBLE LOADER API gl:core=4.6)
