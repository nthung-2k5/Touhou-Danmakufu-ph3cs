#include "danmakufu/scene/PackageLaunchScene.hpp"

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/scene/ScriptSelectScene.hpp"
#include "danmakufu/scene/StageScene.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

namespace {
void quit() {
  SDL_Event event{};
  event.type = SDL_EVENT_QUIT;
  SDL_PushEvent(&event);
}

String relativeToExe(const path_t &absolute) {
  std::error_code ec;
  const path_t rel = fs::relative(absolute, Path::getExecutableDirectory(), ec);
  return (ec ? absolute : rel).lexically_normal().generic_string();
}
} // namespace

bool danmakufu::isStandaloneGame() { return !DnhConfiguration::instance().packageScriptPath.empty(); }

void danmakufu::leaveStage() {
  if (isStandaloneGame()) {
    quit();
    return;
  }
  engine().scenes().change<ScriptSelectScene>(sceneMemory().filter, sceneMemory().directory, String{});
}

PackageLaunchScene::PackageLaunchScene() {
  const auto &config = DnhConfiguration::instance();

  const path_t dll = config.packageScriptPath;
  mPath = relativeToExe(dll);
  mEntry = config.packageTypeName;

  String folder = relativeToExe(dll.parent_path()) + "/";
  if (folder == "./") folder.clear();

  DNH_LOG_INFO("PackageLaunchScene: starting package [{}]", mPath);
  mCatalog = std::make_unique<ScriptCatalog>(ScriptFilter::Package, MOVE(folder), true); // named by th_dnh.def, hidden or not
}

void PackageLaunchScene::update() {
  if (!mCatalog->ready()) return;

  for (const ScriptEntry &entry : mCatalog->entries()) {
    if (entry.path != mPath) continue;
    if (!mEntry.empty() && entry.entry != mEntry) continue;

    engine().scenes().change<StageScene>(entry);
    return;
  }

  DNH_LOG_ERROR("PackageLaunchScene: no package script [{}] {} in the file named by th_dnh.def", mEntry, mPath);
  quit();
}

ScriptFileScene::ScriptFileScene(path_t file, String directory)
    : mCatalog{ScriptFilter::Directory, MOVE(directory), true}, mFile{MOVE(file)} { // named by the user, hidden or not
  DNH_LOG_INFO("ScriptFileScene: started with [{}]", mFile.generic_string());
}

void ScriptFileScene::update() {
  if (!mCatalog.ready()) return;

  const auto inFile = [&](const ScriptEntry &entry) {
    std::error_code ec;
    return entry.kind != ScriptKind::Directory && fs::equivalent(Path::getExecutableDirectory() / entry.path, mFile, ec);
  };
  const ScriptEntry *package = nullptr;
  String listedKey; // a script of the file that the list will show
  int packages = 0, listed = 0;
  for (const ScriptEntry &entry : mCatalog.entries()) {
    if (!inFile(entry)) continue;
    if (!entry.hidden && ++listed == 1) listedKey = entry.key();
    if (entry.kind != ScriptKind::Package) continue;
    package = &entry;
    ++packages;
  }

  if (packages == 1) {
    // Where leaveStage() goes back to
    sceneMemory().filter = mCatalog.filter();
    sceneMemory().directory = mCatalog.directory();
    sceneMemory().selectedKey = package->key();
    engine().scenes().change<StageScene>(*package);
    return;
  }

  DNH_LOG_INFO("ScriptFileScene: {} packages in the file, opening the script list", packages);
  engine().scenes().change<ScriptSelectScene>(mCatalog.filter(), mCatalog.directory(), MOVE(listedKey), listed == 1, true);
}
