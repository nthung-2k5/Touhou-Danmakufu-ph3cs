#include "danmakufu/bullet/Library.hpp"

#include "danmakufu/bullet/Compiler.hpp"

#include <algorithm>

namespace danmakufu::bullet {
struct ProgramLibrary::Entry {
  CompiledProgram program;
  std::vector<int> children;
  std::optional<std::vector<int32_t>> styles;
};

namespace {
std::string folderOf(const std::string &path) {
  const size_t slash = path.find_last_of("/\\");
  return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

std::string joinPath(const std::string &folder, const std::string &path) {
  if (folder.empty()) return path;
  if (folder.back() == '/' || folder.back() == '\\') return folder + path;
  return folder + "/" + path;
}

bool isAbsolute(const std::string &path) {
  return path.starts_with("/") || path.starts_with("\\") || (path.size() > 1 && path[1] == ':');
}
} // namespace

ProgramLibrary::ProgramLibrary(FileReader reader, std::string gameFolder)
  : m_reader(std::move(reader)), m_gameFolder(std::move(gameFolder)) {}

ProgramLibrary::~ProgramLibrary() = default;

size_t ProgramLibrary::size() const { return m_entries.size(); }

const CompiledProgram &ProgramLibrary::program(const int id) const { return m_entries[static_cast<size_t>(id)]->program; }

const std::vector<int> &ProgramLibrary::childIds(const int id) const { return m_entries[static_cast<size_t>(id)]->children; }

void ProgramLibrary::invalidate(const std::string &path) {
  m_byPath.erase(path);
  for (auto it = m_byPath.begin(); it != m_byPath.end();) {
    if (m_entries[static_cast<size_t>(it->second)]->program.path == path) {
      it = m_byPath.erase(it);
    } else {
      ++it;
    }
  }
}

std::optional<std::string> ProgramLibrary::resolvePath(const std::string &path, const std::string &fromFolder) const {
  if (isAbsolute(path)) return path;
  if (!fromFolder.empty()) {
    const std::string beside = joinPath(fromFolder, path);
    if (m_byPath.contains(beside) || m_reader(beside)) return beside;
  }
  const std::string inGame = joinPath(m_gameFolder, path);
  if (m_byPath.contains(inGame) || m_reader(inGame)) return inGame;
  return std::nullopt;
}

std::optional<int> ProgramLibrary::load(const std::string &path, std::vector<Diagnostic> &errors) {
  const std::optional<std::string> resolved = resolvePath(path, {});
  if (!resolved) {
    errors.push_back({path, 0, 0, "the program file does not exist"});
    return std::nullopt;
  }
  std::vector<int> pending;
  const std::optional<int> id = loadResolved(*resolved, errors, pending);
  if (!id || !linkPending(pending, errors)) return std::nullopt;
  return id;
}

bool ProgramLibrary::linkPending(const std::vector<int> &pending, std::vector<Diagnostic> &errors) {
  bool ok = true;
  for (const int loaded : pending) ok = checkEmits(loaded, errors) && ok;
  if (ok) return true;
  // Forget everything this load compiled, so the next load reports the same errors instead of handing out broken programs
  const auto forget = [&](std::unordered_map<std::string, int> &cache) {
    for (auto it = cache.begin(); it != cache.end();) {
      if (std::ranges::find(pending, it->second) != pending.end()) {
        it = cache.erase(it);
      } else {
        ++it;
      }
    }
  };
  forget(m_byPath);
  forget(m_bySource);
  return false;
}

std::optional<int> ProgramLibrary::loadSource(const std::string &source, std::vector<Diagnostic> &errors) {
  if (const auto found = m_bySource.find(source); found != m_bySource.end()) return found->second;
  std::optional<CompiledProgram> compiled = compileProgram(source, "<inline>", errors);
  if (!compiled) return std::nullopt;
  std::vector<int> pending;
  const std::optional<int> id = finish(std::move(*compiled), m_gameFolder, errors, pending, source, false);
  if (!id || !linkPending(pending, errors)) return std::nullopt;
  return id;
}

std::optional<int> ProgramLibrary::loadResolved(const std::string &resolvedPath, std::vector<Diagnostic> &errors,
                                                std::vector<int> &pending) {
  if (const auto found = m_byPath.find(resolvedPath); found != m_byPath.end()) return found->second;
  const std::optional<std::string> source = m_reader(resolvedPath);
  if (!source) {
    errors.push_back({resolvedPath, 0, 0, "the program file does not exist"});
    return std::nullopt;
  }
  std::optional<CompiledProgram> compiled = compileProgram(*source, resolvedPath, errors);
  if (!compiled) return std::nullopt;
  return finish(std::move(*compiled), folderOf(resolvedPath), errors, pending, resolvedPath, true);
}

std::optional<int> ProgramLibrary::finish(CompiledProgram compiled, const std::string &baseFolder,
                                          std::vector<Diagnostic> &errors, std::vector<int> &pending,
                                          const std::string &cacheKey, const bool isFile) {
  if (m_entries.size() >= maxPrograms) {
    errors.push_back({compiled.path, 0, 0, "more than " + std::to_string(maxPrograms) + " programs are loaded"});
    return std::nullopt;
  }
  const int id = static_cast<int>(m_entries.size());
  auto entry = std::make_unique<Entry>();
  entry->program = std::move(compiled);
  const std::vector<ChildProgram> children = entry->program.children;
  const std::string ownPath = entry->program.path;
  m_entries.push_back(std::move(entry));
  // Registered before its children load, so a cycle finds it
  if (isFile) {
    m_byPath[cacheKey] = id;
  } else {
    m_bySource[cacheKey] = id;
  }
  pending.push_back(id);

  std::vector<int> childIds;
  bool ok = true;
  for (const ChildProgram &child : children) {
    const std::optional<std::string> resolved = resolvePath(child.path, baseFolder);
    if (!resolved) {
      errors.push_back({ownPath, 0, 0, "the program '" + child.name + "' (" + child.path + ") does not exist"});
      ok = false;
      childIds.push_back(-1);
      continue;
    }
    const std::optional<int> childId = loadResolved(*resolved, errors, pending);
    if (!childId) {
      errors.push_back({ownPath, 0, 0, "the program '" + child.name + "' (" + child.path + ") does not compile"});
      ok = false;
      childIds.push_back(-1);
      continue;
    }
    childIds.push_back(*childId);
  }
  m_entries[static_cast<size_t>(id)]->children = std::move(childIds);
  if (!ok) {
    // Forget it, so a fixed child lets the next load succeed
    if (isFile) {
      m_byPath.erase(cacheKey);
    } else {
      m_bySource.erase(cacheKey);
    }
    return std::nullopt;
  }
  return id;
}

bool ProgramLibrary::checkEmits(const int id, std::vector<Diagnostic> &errors) {
  Entry &entry = *m_entries[static_cast<size_t>(id)];
  bool ok = true;
  for (EmitDesc &desc : entry.program.emits) {
    if (desc.program < 0 || desc.uniformCount == 0) continue;
    const int childId = entry.children[static_cast<size_t>(desc.program)];
    if (childId < 0) continue;
    const CompiledProgram &child = m_entries[static_cast<size_t>(childId)]->program;
    std::vector<const UniformInfo *> batch;
    for (const UniformInfo &u : child.uniforms)
      if (!u.group) batch.push_back(&u);
    const std::string &childName = entry.program.children[static_cast<size_t>(desc.program)].name;
    if (desc.uniformCount > batch.size()) {
      errors.push_back({entry.program.path, desc.line, 0,
                        "the emit sets " + std::to_string(desc.uniformCount) + " uniforms; " + childName + " has " +
                          std::to_string(batch.size()) + " batch uniforms"});
      ok = false;
      continue;
    }
    uint16_t intToFloat = 0;
    int lane = 0;
    for (int i = 0; i < desc.uniformCount; ++i) {
      const ValueType given = desc.uniformTypes[static_cast<size_t>(i)];
      const ValueType wanted = batch[static_cast<size_t>(i)]->type;
      if (given == ValueType::Int && wanted == ValueType::Float) {
        intToFloat = static_cast<uint16_t>(intToFloat | (1u << lane));
      } else if (given != wanted) {
        errors.push_back({entry.program.path, desc.line, 0,
                          "the uniform " + batch[static_cast<size_t>(i)]->name + " of " + childName + " is " +
                            typeName(wanted) + ", not " + typeName(given)});
        ok = false;
      }
      lane += laneCount(given);
    }
    desc.intToFloatLanes = intToFloat;
  }
  return ok;
}

std::optional<std::vector<int32_t>> ProgramLibrary::resolveStyles(const int id, const StyleResolver &resolver,
                                                                  std::vector<Diagnostic> &errors) {
  Entry &entry = *m_entries[static_cast<size_t>(id)];
  if (entry.styles) return entry.styles;
  std::vector<int32_t> ids;
  bool ok = true;
  for (const std::string &name : entry.program.styleNames) {
    const std::optional<int32_t> styleId = resolver(name);
    if (!styleId) {
      errors.push_back({entry.program.path, 0, 0, "the style '" + name + "' is not loaded"});
      ok = false;
      ids.push_back(-1);
      continue;
    }
    ids.push_back(*styleId);
  }
  if (!ok) return std::nullopt;
  entry.styles = std::move(ids);
  return entry.styles;
}
} // namespace danmakufu::bullet
