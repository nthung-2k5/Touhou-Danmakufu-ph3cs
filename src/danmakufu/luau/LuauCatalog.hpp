#pragma once

#include "danmakufu/script_core/ScriptHeader.hpp"

namespace danmakufu {
// The header of one script file, read WITHOUT running anything; nothing if the file cannot be read or has no "--@kind".
[[nodiscard]] Option<ScriptHeader> readLuauScriptHeader(const path_t &file);

// The catalog table of the Luau scripts under `directory` (see scene/ScriptCatalog.cpp for the format): the header of every
// .lua / .luau file. A file without a "--@kind" header is a library, not a script, and is left out. Empty if there is nothing
// to list. Safe to call from a worker thread.
[[nodiscard]] String enumerateLuauScripts(const path_t &directory, bool recursive);
} // namespace danmakufu
