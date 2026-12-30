#include "danmakufu/interop/MeshInterop.hpp"

#include "danmakufu/assets/Asset.hpp"
#include "danmakufu/assets/PreloadList.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/Mesh.hpp"
#include "danmakufu/script/MeshObject.hpp"
#include "danmakufu/interop/InteropSupport.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"

using namespace danmakufu;
using namespace danmakufu::interop;

namespace {
script::MeshObject *getMesh(const int32_t handle) { return dynamic_cast<script::MeshObject *>(getObject(handle)); }
HashMap<String, Rc<Mesh>> &pinnedMeshes() {
  static HashMap<String, Rc<Mesh>> meshes;
  return meshes;
}
} // namespace

//****************************************************************************
// Tier 3: Mesh
//****************************************************************************
int32_t Dnh_Mesh_Create() {
  auto obj = std::make_shared<script::MeshObject>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Mesh_SetCoordinate2D(const int32_t handle, const int32_t enable) {
  if (script::MeshObject *obj = getMesh(handle)) obj->SetCoordinate2D(enable != 0);
}

int32_t Dnh_Mesh_Load(const int32_t handle, const char *pathUtf8) {
  script::MeshObject *obj = getMesh(handle);
  if (!obj || !pathUtf8) return 0;

  const Rc<Mesh> mesh = MeshManager::instance().createFromFile(pathUtf8);
  const bool ok = mesh && mesh->state() != AssetState::Error;
  if (ok) {
    obj->SetMesh(mesh);
    pinnedMeshes().try_emplace(String{pathUtf8}, mesh);
  }
  return ok ? 1 : 0;
}

int32_t Dnh_Mesh_Preload(const char *pathUtf8) {
  if (!pathUtf8) return 0;
  if (pinnedMeshes().contains(pathUtf8)) return 1;
  const Rc<Mesh> mesh = MeshManager::instance().createFromFile(pathUtf8);
  if (!mesh || mesh->state() == AssetState::Error) return 0;
  pinnedMeshes().try_emplace(String{pathUtf8}, mesh);
  return 1;
}

namespace {
// The models asked for with Dnh_Mesh_PreloadAsync, kept until they are unloaded
PreloadList<Mesh> &backgroundMeshes() {
  static PreloadList<Mesh> meshes;
  return meshes;
}
} // namespace

int32_t Dnh_Mesh_PreloadAsync(const char *pathUtf8) {
  if (!pathUtf8) return 0;
  const String path{pathUtf8};
  if (backgroundMeshes().has(path)) return 1; // listed twice
  return backgroundMeshes().add(path, MeshManager::instance().createFromFileAsync(path)) ? 1 : 0;
}

int32_t Dnh_Mesh_PreloadState(const char *pathUtf8) {
  return static_cast<int32_t>(pathUtf8 ? backgroundMeshes().state(pathUtf8) : PreloadState::Failed);
}

void Dnh_Mesh_Unload(const char *pathUtf8) {
  if (!pathUtf8) return;
  pinnedMeshes().erase(String{pathUtf8});
  backgroundMeshes().remove(pathUtf8);
}
