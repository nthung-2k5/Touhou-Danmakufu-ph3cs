#pragma once

#include "danmakufu/bullet/Program.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace danmakufu::bullet {
// The programs of a game, compiled once and cached. Loading a program loads the programs it names (`program x = "...";`),
// checks every emit against the child's uniforms, and gives each program an id. Programs refer to each other by id, so a
// program may name itself or form a cycle.
class ProgramLibrary {
public:
  // Reads a file: its text, or nothing if it does not exist
  using FileReader = std::function<std::optional<std::string>(const std::string &path)>;
  // Resolves a style name to the engine's id, or nothing if it is not loaded
  using StyleResolver = std::function<std::optional<int32_t>(const std::string &name)>;

  // `gameFolder` is where paths that are not found beside the naming file are looked up
  ProgramLibrary(FileReader reader, std::string gameFolder);
  ~ProgramLibrary();

  // Loads a program file (and the programs it names). Returns its id, or nothing with the errors in `errors`.
  std::optional<int> load(const std::string &path, std::vector<Diagnostic> &errors);

  // Compiles a program from source text, cached by the text. Its `program` paths resolve against the game folder.
  std::optional<int> loadSource(const std::string &source, std::vector<Diagnostic> &errors);

  const CompiledProgram &program(int id) const;

  // The id each child of program `id` resolved to (index = CompiledProgram::children index)
  const std::vector<int> &childIds(int id) const;

  // The engine ids of a program's style names, resolved on first use and kept. Errors name each style not loaded.
  std::optional<std::vector<int32_t>> resolveStyles(int id, const StyleResolver &resolver, std::vector<Diagnostic> &errors);

  // Forgets a file's program so the next load compiles it again (hot reload). Ids already handed out stay valid and keep the
  // old code, as the specification asks: live bullets keep the version they started with.
  void invalidate(const std::string &path);

  size_t size() const;

  static constexpr size_t maxPrograms = 256;

private:
  struct Entry;

  std::optional<int> loadResolved(const std::string &resolvedPath, std::vector<Diagnostic> &errors, std::vector<int> &pending);
  std::optional<int> finish(CompiledProgram compiled, const std::string &baseFolder, std::vector<Diagnostic> &errors,
                            std::vector<int> &pending, const std::string &cacheKey, bool isFile);
  std::optional<std::string> resolvePath(const std::string &path, const std::string &fromFolder) const;
  bool checkEmits(int id, std::vector<Diagnostic> &errors);
  bool linkPending(const std::vector<int> &pending, std::vector<Diagnostic> &errors);

  FileReader m_reader;
  std::string m_gameFolder;
  std::vector<std::unique_ptr<Entry>> m_entries;
  std::unordered_map<std::string, int> m_byPath;
  std::unordered_map<std::string, int> m_bySource;
};
} // namespace danmakufu::bullet
