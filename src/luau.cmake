# The Luau scripting runtime: the virtual machine, the sandbox, tasks (coroutines driven by the ScriptCore scheduler), require
# and file access, with nothing of the engine's window, renderer or audio in it - the native unit tests link it directly.
add_library(DnhScriptLuau STATIC
    danmakufu/luau/LuauCatalog.cpp
    danmakufu/luau/LuauFiles.cpp
    danmakufu/luau/LuauRequire.cpp
    danmakufu/luau/LuauRuntime.cpp
    danmakufu/luau/LuauTasks.cpp
)

target_link_libraries(DnhScriptLuau PUBLIC DnhScriptCore DnhCore PRIVATE unofficial::luau::Luau.VM unofficial::luau::Luau.Compiler)
target_optimize_binary(DnhScriptLuau)
dnh_precompiled_headers(DnhScriptLuau)
