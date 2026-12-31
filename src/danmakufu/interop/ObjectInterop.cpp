#include "danmakufu/interop/ObjectInterop.hpp"

#include "danmakufu/assets/Asset.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/MeshObject.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/script/TextObject.hpp"
#include "danmakufu/interop/GraphicsInterop.hpp"
#include "danmakufu/interop/Interop.hpp"
#include "danmakufu/interop/InteropSupport.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"

#include <cmath>
#include <cstring>

using namespace danmakufu;
using namespace danmakufu::interop;

//****************************************************************************
// ScriptObjectRegistry
//****************************************************************************
int32_t ScriptObjectRegistry::add(Rc<script::DrawableObject> obj) {
  const int32_t handle = mNextHandle++;
  mDrawSequence.add(*obj);
  const ResourceScope scope = engine().scriptWorld().activeScope();
  mObjects.emplace(handle, Entry{.object = MOVE(obj), .scope = scope});
  mOrder.push_back(handle);
  return handle;
}

void ScriptObjectRegistry::remove(const int32_t handle) { mObjects.erase(handle); }

void ScriptObjectRegistry::clearScope(const ResourceScope scope) {
  for (auto it = mObjects.begin(); it != mObjects.end();) {
    if (it->second.scope == scope) {
      it = mObjects.erase(it);
    } else {
      ++it;
    }
  }
  size_t kept = 0;
  for (size_t i = 0; i < mOrder.size(); ++i) {
    if (mObjects.contains(mOrder[i])) mOrder[kept++] = mOrder[i];
  }
  mOrder.resize(kept);
}

script::DrawableObject *ScriptObjectRegistry::get(const int32_t handle) {
  const auto itr = mObjects.find(handle);
  return itr != mObjects.end() ? itr->second.object.get() : nullptr;
}

Weak<script::DrawableObject> ScriptObjectRegistry::getWeak(const int32_t handle) {
  const auto itr = mObjects.find(handle);
  return itr != mObjects.end() ? Weak<script::DrawableObject>(itr->second.object) : Weak<script::DrawableObject>();
}

Vec<script::ObjectBase *> ScriptObjectRegistry::living() const {
  Vec<script::ObjectBase *> objects;
  objects.reserve(mObjects.size());
  for (const int32_t handle : mOrder)
    if (const auto itr = mObjects.find(handle); itr != mObjects.end()) objects.push_back(itr->second.object.get());
  return objects;
}

bool ScriptObjectRegistry::bringToFront(const int32_t handle) {
  script::DrawableObject *obj = get(handle);
  if (obj) mDrawSequence.bringToFront(*obj, living());
  return obj != nullptr;
}

bool ScriptObjectRegistry::sendToBack(const int32_t handle) {
  script::DrawableObject *obj = get(handle);
  if (obj) mDrawSequence.sendToBack(*obj, living());
  return obj != nullptr;
}

bool ScriptObjectRegistry::bringInFrontOf(const int32_t handle, const int32_t target) {
  script::DrawableObject *obj = get(handle);
  const script::DrawableObject *beside = get(target);
  if (!obj || !beside || obj == beside) return false;
  mDrawSequence.bringInFrontOf(*obj, *beside, living());
  return true;
}

bool ScriptObjectRegistry::sendBehind(const int32_t handle, const int32_t target) {
  script::DrawableObject *obj = get(handle);
  const script::DrawableObject *beside = get(target);
  if (!obj || !beside || obj == beside) return false;
  mDrawSequence.sendBehind(*obj, *beside, living());
  return true;
}

void ScriptObjectRegistry::renderAll() {
  // Creation order, dropping the handles of objects that are gone (an index loop: Render() must not invalidate it). Once per update,
  // so the object also does its own work for the frame (a trajectory records where it is) and counts the frame it lived.
  size_t kept = 0;
  for (size_t i = 0; i < mOrder.size(); ++i) {
    const int32_t handle = mOrder[i];
    const auto itr = mObjects.find(handle);
    if (itr == mObjects.end()) continue;
    mOrder[kept++] = handle;
    if (itr->second.object) {
      itr->second.object->Work();
      itr->second.object->AdvanceExistFrame();
      if (mHudVisible || itr->second.scope != ResourceScope::Hud) itr->second.object->Render();
    }
  }
  mOrder.resize(kept);
}

namespace {
CullMode toCullMode(const int32_t code) {
  return code >= 0 && code <= static_cast<int32_t>(CullMode::COUNTER_CLOCKWISE) ? static_cast<CullMode>(code) : CullMode::NONE;
}
} // namespace

//****************************************************************************
// Tier 1: generic (any handle)
//****************************************************************************
void Dnh_Object_Delete(const int32_t handle) { engine().scriptWorld().objects().remove(handle); }

int32_t Dnh_Object_IsDeleted(const int32_t handle) { return engine().scriptWorld().objects().get(handle) ? 0 : 1; }

void Dnh_Object_SetPosition(const int32_t handle, const float x, const float y, const float z) {
  if (script::DrawableObject *obj = getObject(handle)) {
    obj->SetX(x);
    obj->SetY(y);
    obj->SetZ(z);
  }
}

void Dnh_Object_SetAngle(const int32_t handle, const float x, const float y, const float z) {
  if (script::DrawableObject *obj = getObject(handle)) {
    obj->SetAngleX(x);
    obj->SetAngleY(y);
    obj->SetAngleZ(z);
  }
}

void Dnh_Object_SetAngleX(const int32_t handle, const float x) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetAngleX(x);
}

void Dnh_Object_SetAngleY(const int32_t handle, const float y) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetAngleY(y);
}

void Dnh_Object_SetAngleZ(const int32_t handle, const float z) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetAngleZ(z);
}

void Dnh_Object_SetScale(const int32_t handle, const float x, const float y, const float z) {
  if (script::DrawableObject *obj = getObject(handle)) {
    obj->SetScaleX(x);
    obj->SetScaleY(y);
    obj->SetScaleZ(z);
  }
}

void Dnh_Object_SetColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetColor(r, g, b);
}

void Dnh_Object_SetAlpha(const int32_t handle, const int32_t alpha) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetAlpha(alpha);
}

void Dnh_Object_SetBlendMode(const int32_t handle, const int32_t mode) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetBlendType(static_cast<BlendMode>(mode));
}

void Dnh_Object_SetZWrite(const int32_t handle, const int32_t enable) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetZWrite(enable != 0);
}

void Dnh_Object_SetZTest(const int32_t handle, const int32_t enable) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetZTest(enable != 0);
}

void Dnh_Object_SetTextureFilter(const int32_t handle, const int32_t minFilter, const int32_t magFilter, const int32_t mipFilter) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  if (!obj) return;
  RenderObject *render = obj->GetOwnedRenderObject();
  if (!render) return;
  const auto filter = [](const int32_t value) { return static_cast<TextureFilter>(std::clamp(value, 0, 3)); };
  render->minFilter = filter(minFilter);
  render->magFilter = filter(magFilter);
  render->mipFilter = filter(mipFilter);
}

int32_t Dnh_Object_GetType(const int32_t handle) {
  const script::DrawableObject *obj = getObject(handle);
  return obj ? static_cast<int32_t>(const_cast<script::DrawableObject *>(obj)->GetObjectType()) : static_cast<int32_t>(TypeObject::Invalid);
}

int32_t Dnh_Object_GetExistFrame(const int32_t handle) {
  script::DrawableObject *obj = getObject(handle);
  return obj ? static_cast<int32_t>(obj->GetExistFrame()) : 0;
}

void Dnh_Object_SetCullingMode(const int32_t handle, const int32_t cullMode) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetCullingMode(toCullMode(cullMode));
}

void Dnh_Object_SetRenderLayer(const int32_t handle, const int32_t layer, const int32_t renderPriority) {
  if (script::DrawableObject *obj = getObject(handle)) {
    obj->SetRenderLayer(static_cast<RenderLayer>(std::clamp(layer, 0, 2)));
    obj->SetRenderSubLayer(static_cast<u16>(renderPriority));
  }
}

void Dnh_Object_SetDrawOrder(const int32_t handle, const double order) {
  if (script::DrawableObject *obj = getObject(handle)) {
    DrawKey key = obj->GetDrawKey();
    key.order = std::isnan(order) ? 0.0 : order; // (a NaN has no place in an order)
    obj->SetDrawKey(key);
  }
}

double Dnh_Object_GetDrawOrder(const int32_t handle) {
  const script::DrawableObject *obj = getObject(handle);
  return obj ? obj->GetDrawKey().order : 0.0;
}

void Dnh_Object_BringToFront(const int32_t handle) { engine().scriptWorld().objects().bringToFront(handle); }

void Dnh_Object_SendToBack(const int32_t handle) { engine().scriptWorld().objects().sendToBack(handle); }

int32_t Dnh_Object_BringInFrontOf(const int32_t handle, const int32_t target) {
  return engine().scriptWorld().objects().bringInFrontOf(handle, target) ? 1 : 0;
}

int32_t Dnh_Object_SendBehind(const int32_t handle, const int32_t target) {
  return engine().scriptWorld().objects().sendBehind(handle, target) ? 1 : 0;
}

void Dnh_Object_SetVisible(const int32_t handle, const int32_t visible) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetVisible(visible != 0);
}

void Dnh_Object_SetRelativeObject(const int32_t handle, const int32_t relativeHandle) {
  script::DrawableObject *obj = getObject(handle);
  if (!obj) return;
  obj->SetRelativeObject(engine().scriptWorld().objects().getWeak(relativeHandle));
}

void Dnh_Object_ResetRelativeObject(const int32_t handle) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetRelativeObject(Weak<script::DrawableObject>());
}

void Dnh_Object_SetShader(const int32_t handle, const char *pathUtf8) {
  script::DrawableObject *obj = getObject(handle);
  if (!obj) return;
  if (const Rc<Program> shader = objectShader(pathUtf8)) obj->SetShader(shader);
}

void Dnh_Object_ResetShader(const int32_t handle) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetShader(nullptr);
}

int32_t Dnh_Object_SetMaterial(const int32_t handle, const int32_t material) {
  script::DrawableObject *obj = getObject(handle);
  Rc<Program> program = scriptMaterial(material);
  if (!obj || !program) return 0;
  obj->SetShader(MOVE(program));
  return 1;
}

void Dnh_Object_SetTexture(const int32_t handle, const char *pathUtf8) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  if (!obj || !pathUtf8) return;

  // Names starting with "__" are render-target textures (the reserved targets), not files.
  const bool isRenderTarget = std::string_view{pathUtf8}.starts_with("__");
  const Rc<Texture> texture = isRenderTarget ? TextureManager::instance().createRenderTarget(pathUtf8)
                                             : TextureManager::instance().createFromFile(pathUtf8, true);
  if (texture && texture->state() != AssetState::Error) {
    obj->SetTexture(texture);
    if (!isRenderTarget) scriptAssets().textures.try_emplace(String{pathUtf8}, texture);
  }
}

void Dnh_SetRenderPriorityVisible(const int32_t layer, const int32_t priorityMin, const int32_t priorityMax, const int32_t visible) {
  engine().frameRenderer().layers().setVisible(
    static_cast<RenderLayer>(std::clamp(layer, 0, 2)), std::max(0, priorityMin), priorityMax, visible != 0,
    engine().scriptWorld().activeScope() == ResourceScope::Stage
  );
}

void Dnh_Layer_Define(
  const int32_t layer, const int32_t id, const int32_t reference, const int32_t above, const int32_t followsCamera
) {
  constexpr int32_t LAST = std::numeric_limits<u16>::max();
  if (layer < 0 || layer > 2 || id < 0 || id > LAST || reference < 0 || reference > LAST) return;
  engine().frameRenderer().layers().define(
    static_cast<RenderLayer>(layer), static_cast<u16>(id), static_cast<u16>(reference), above != 0, followsCamera != 0
  );
}

void Dnh_ClearRenderPriorityVisibility() {
  RenderLayerStack &layers = engine().frameRenderer().layers();
  const bool byStage = engine().scriptWorld().activeScope() == ResourceScope::Stage;
  for (const RenderLayer layer : {RenderLayer::Background, RenderLayer::World, RenderLayer::Stage}) {
    for (SubLayer &sub : layers.sublayers(layer)) sub.setVisible(true, byStage);
  }
}
