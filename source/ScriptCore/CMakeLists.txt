# The script-runtime pieces that decide whether a stage plays back the same way twice, kept free of any scripting
# language, window or GPU so the native unit tests (and every script backend) can link them: the cooperative task
# scheduler, the trace that checks a replay, and the replay / common-data file formats.
add_library(DnhScriptCore STATIC
    CommonData.cpp
    Deflate.cpp
    FilePolicy.cpp
    ReplayFile.cpp
    ScriptFiles.cpp
    ScriptHeader.cpp
    StageRunner.cpp
    StageTrace.cpp
    TaskScheduler.cpp
)

target_include_directories(DnhScriptCore PUBLIC include PRIVATE include/ScriptCore)
target_link_libraries(DnhScriptCore PUBLIC DnhCore PRIVATE ZLIB::ZLIB)
target_optimize_binary(DnhScriptCore)
dnh_precompiled_headers(DnhScriptCore)
