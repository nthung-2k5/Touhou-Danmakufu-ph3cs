#pragma once

#include "Engine.hpp"
#include "Geometry/Shapes.hpp"
#include "Graphics/RenderState.hpp"
#include "Objects/MeshObject.hpp"
#include "Objects/ScriptObject.hpp"
#include "Objects/TextObject.hpp"
#include "Scripting/ScriptWorld.hpp"
#include "Stage/StageController.hpp"

// What several of the stage's interop files need: the running stage, and an object of it by its handle, as one of the kinds.
namespace danmakufu::interop {
using namespace danmakufu::stage;

// The stage the scripts play on (null before the first initialize).
inline StageController *currentStage() { return engine().scriptWorld().stage(); }

inline script::DrawableObject *getStgObject(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;

  return dynamic_cast<script::DrawableObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

inline geometry::RoundedBox rectShape(const float x, const float y, const float width, const float height, const float angle,
                       const float cornerRadius) {
  return geometry::RoundedBox::Rect(x, y, width, height, static_cast<float>(Math::DegreeToRadian(angle)), cornerRadius);
}

inline int32_t copyIds(const Vec<int> &ids, int32_t *out, const int32_t max) {
  const int32_t n = std::min<int32_t>(max, static_cast<int32_t>(ids.size()));
  for (int32_t i = 0; i < n; ++i) out[i] = ids[i];
  return n;
}

inline TextureFilter toFilter(const int32_t value) { return static_cast<TextureFilter>(std::clamp(value, 0, 3)); }
} // namespace danmakufu::interop
