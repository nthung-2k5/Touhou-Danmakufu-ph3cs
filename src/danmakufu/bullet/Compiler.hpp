#pragma once

#include "danmakufu/bullet/Program.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace danmakufu::bullet {
// Compiles one program's source. `path` names it in diagnostics. On failure returns nothing and appends every error found to
// `errors`. Child programs (`program x = "path";`) are recorded by path, not loaded: ProgramLibrary loads and links them.
std::optional<CompiledProgram> compileProgram(std::string_view source, const std::string &path, std::vector<Diagnostic> &errors);
} // namespace danmakufu::bullet
