#pragma once

#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/MeshObject.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/script/TextObject.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"

// What several of the interop files need: a script's drawn object by its handle, as one of the kinds, and the pictures kept loaded.
namespace danmakufu::interop {
inline script::DrawableObject *getObject(const int32_t handle) { return engine().scriptWorld().objects().get(handle); }

inline script::PrimitiveObject *getPrimitive(const int32_t handle) {
  return dynamic_cast<script::PrimitiveObject *>(getObject(handle));
}

// What the scripts keep loaded
inline ScriptAssets &scriptAssets() { return engine().scriptWorld().assets(); }
} // namespace danmakufu::interop
