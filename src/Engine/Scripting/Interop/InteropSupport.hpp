#pragma once

#include "Engine.hpp"
#include "Graphics/Texture.hpp"
#include "Objects/MeshObject.hpp"
#include "Objects/PrimitiveObjects.hpp"
#include "Objects/ScriptObject.hpp"
#include "Objects/TextObject.hpp"
#include "Scripting/ScriptWorld.hpp"

// What several of the interop files need: a script's drawn object by its handle, as one of the kinds, and the pictures kept loaded.
namespace danmakufu::interop {
inline script::DrawableObject *getObject(const int32_t handle) { return engine().scriptWorld().objects().get(handle); }

inline script::PrimitiveObject *getPrimitive(const int32_t handle) {
  return dynamic_cast<script::PrimitiveObject *>(getObject(handle));
}

// Textures kept alive by Dnh_Texture_Preload (the cache itself only holds weak references)
inline HashMap<String, Rc<Texture>> &preloadedTextures() {
  static HashMap<String, Rc<Texture>> textures;
  return textures;
}
} // namespace danmakufu::interop
