#pragma once

#include "danmakufu/assets/PreloadList.hpp"
#include "danmakufu/graphics/Mesh.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"

namespace danmakufu {
//****************************************************************************
// ScriptAssets
//	The pictures, models and shaders the scripts keep loaded (the asset managers' caches only hold weak references). Part of
//	ScriptWorld, so they go when the script does, and while the GL context is still alive.
//****************************************************************************
struct ScriptAssets {
  HashMap<String, Rc<Texture>> textures; // preloaded, shown by an object, or made as a render target; by the name the script gave
  PreloadList<Texture> backgroundTextures;
  HashMap<String, Rc<Mesh>> meshes;
  PreloadList<Mesh> backgroundMeshes;
  HashMap<String, Rc<Program>> shaders;
  HashMap<int32_t, Rc<Program>> materials;
  int32_t nextMaterial = 1; // never reused, so a released handle cannot name a new material

  void clearShaders() {
    shaders.clear();
    materials.clear();
  }

  void clear() {
    clearShaders();
    meshes.clear();
    backgroundMeshes.clear();
    textures.clear();
    backgroundTextures.clear();
  }
};
} // namespace danmakufu
