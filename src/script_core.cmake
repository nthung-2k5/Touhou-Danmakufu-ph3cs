# The script-runtime pieces that decide whether a stage plays back the same way twice, kept free of any scripting
# language, window or GPU so the native unit tests (and every script backend) can link them: the cooperative task
# scheduler, the trace that checks a replay, and the replay file format.
add_library(DnhScriptCore STATIC
    danmakufu/script_core/Deflate.cpp
    danmakufu/script_core/FilePolicy.cpp
    danmakufu/script_core/ReplayFile.cpp
    danmakufu/script_core/ScriptFiles.cpp
    danmakufu/script_core/ScriptHeader.cpp
    danmakufu/script_core/StageRules.cpp
    danmakufu/script_core/StageRunner.cpp
    danmakufu/script_core/StageTrace.cpp
    danmakufu/script_core/TaskScheduler.cpp
)

target_link_libraries(DnhScriptCore PUBLIC DnhCore PRIVATE ZLIB::ZLIB)
target_optimize_binary(DnhScriptCore)
dnh_precompiled_headers(DnhScriptCore)
