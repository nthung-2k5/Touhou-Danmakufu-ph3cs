// Type-checks Luau scripts against the engine's definition files and the typed stubs of the standard library - what the editor
// (luau-lsp) does as you type, run as a test so the declarations in data/game/types cannot rot.
//
//   LuauTypesCheck --defs data/game/types/native.d.luau --defs data/game/types/engine.d.luau --std data/game/types/std --game data/game/script
//                  script.lua ...
//
//   --defs  a definition file (.d.luau) for the globals; any number
//   --std   the folder `@std/<name>` resolves to (<name>.luau there)
//   --solver new|old  which type solver (default new, as luau-lsp)
//   --game  the folder plain `require("name")` and the scripts' own relative paths start from
// Scripts are checked in nonstrict mode unless they say --!strict. Prints "file:line:column: message" for every problem and exits 1 if there was one.
#include <Luau/BuiltinDefinitions.h>
#include <Luau/Config.h>
#include <Luau/ConfigResolver.h>
#include <Luau/FileResolver.h>
#include <Luau/Frontend.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace {
std::optional<std::string> readFile(const fs::path &path) {
  std::ifstream in{path, std::ios::binary};
  if (!in) return std::nullopt;
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

struct Resolver final : Luau::FileResolver {
  fs::path stdRoot;
  fs::path gameRoot;

  std::optional<Luau::SourceCode> readSource(const Luau::ModuleName &name) override {
    if (auto text = readFile(fs::path(name))) return Luau::SourceCode{*text, Luau::SourceCode::Module};
    return std::nullopt;
  }

  std::optional<Luau::ModuleInfo> resolveModule(
    const Luau::ModuleInfo *context, Luau::AstExpr *node, const Luau::TypeCheckLimits &
  ) override {
    const auto *spec = node->as<Luau::AstExprConstantString>();
    if (!spec) return std::nullopt;

    const std::string text{spec->value.data, spec->value.size};
    fs::path base;
    std::string rest;
    if (text.starts_with("@std/")) {
      base = stdRoot;
      rest = text.substr(5);
    } else if (text.starts_with("./")) {
      base = context ? fs::path(context->name).parent_path() : gameRoot;
      rest = text.substr(2);
    } else {
      base = gameRoot;
      rest = text;
    }

    for (const char *extension : {".luau", ".lua"}) {
      const fs::path candidate = base / (rest + extension);
      if (fs::exists(candidate)) return Luau::ModuleInfo{candidate.generic_string()};
    }
    return Luau::ModuleInfo{(base / (rest + ".luau")).generic_string()}; // (reports "cannot find module")
  }

  std::string getHumanReadableModuleName(const Luau::ModuleName &name) const override { return name; }
};

struct Config final : Luau::ConfigResolver {
  Luau::Config config;
  Config() { config.mode = Luau::Mode::Nonstrict; } // a script asks for more with --!strict
  const Luau::Config &getConfig(const Luau::ModuleName &, const Luau::TypeCheckLimits &) const override { return config; }
};
} // namespace

int main(int argc, char **argv) {
  Resolver resolver;
  Config configResolver;
  std::vector<fs::path> definitions;
  std::vector<std::string> scripts;
  Luau::SolverMode solver = Luau::SolverMode::New; // what luau-lsp uses

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    const auto value = [&]() -> std::string {
      if (i + 1 >= argc) {
        std::cerr << arg << " needs a value\n";
        std::exit(2);
      }
      return argv[++i];
    };
    if (arg == "--defs") {
      definitions.emplace_back(value());
    } else if (arg == "--std") {
      resolver.stdRoot = fs::absolute(value());
    } else if (arg == "--solver") {
      solver = value() == "old" ? Luau::SolverMode::Old : Luau::SolverMode::New;
    } else if (arg == "--game") {
      resolver.gameRoot = fs::absolute(value());
    } else {
      scripts.push_back(fs::absolute(arg).generic_string());
    }
  }

  Luau::Frontend frontend(solver, &resolver, &configResolver);
  Luau::registerBuiltinGlobals(frontend, frontend.globals, false);

  int problems = 0;
  for (const fs::path &file : definitions) {
    const auto source = readFile(file);
    if (!source) {
      std::cerr << file.string() << ": cannot read\n";
      return 2;
    }
    const Luau::LoadDefinitionFileResult result =
      frontend.loadDefinitionFile(frontend.globals, frontend.globals.globalScope, *source, "@engine", false);
    for (const Luau::ParseError &error : result.parseResult.errors) {
      std::cerr << file.string() << ":" << error.getLocation().begin.line + 1 << ":" << error.getLocation().begin.column + 1
                << ": " << error.getMessage() << "\n";
      ++problems;
    }
    if (!result.success && result.parseResult.errors.empty()) {
      std::cerr << file.string() << ": the definitions do not type-check\n";
      for (const Luau::TypeError &error : result.module ? result.module->errors : std::vector<Luau::TypeError>{}) {
        std::cerr << "  " << error.location.begin.line + 1 << ": " << Luau::toString(error) << "\n";
      }
      ++problems;
    }
  }
  if (problems) return 1;

  Luau::freeze(frontend.globals.globalTypes);

  for (const std::string &script : scripts) {
    const Luau::CheckResult result = frontend.check(script);
    for (const Luau::TypeError &error : result.errors) {
      std::cerr << error.moduleName << ":" << error.location.begin.line + 1 << ":" << error.location.begin.column + 1
                << ": " << Luau::toString(error) << "\n";
      ++problems;
    }
  }

  if (problems) {
    std::cerr << problems << " problem(s)\n";
    return 1;
  }
  return 0;
}
