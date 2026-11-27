# The Luau scripting runtime: the virtual machine, the sandbox, tasks (coroutines driven by the ScriptCore scheduler), require
# and file access, with nothing of the engine's window, renderer or audio in it - the native unit tests link it directly.
find_package(unofficial-luau CONFIG REQUIRED)

add_library(DnhLuau STATIC
    LuauCatalog.cpp
    LuauFiles.cpp
    LuauRequire.cpp
    LuauRuntime.cpp
    LuauTasks.cpp
)

target_include_directories(DnhLuau PUBLIC include PRIVATE include/ScriptLuau)
target_link_libraries(DnhLuau PUBLIC DnhScriptCore DnhCore PRIVATE unofficial::luau::Luau.VM unofficial::luau::Luau.Compiler)
target_optimize_binary(DnhLuau)
