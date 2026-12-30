#include "Scripting/Interop/DxScriptInterop.hpp"

#include "Assets/PreloadList.hpp"

#include <atomic>
#include <cmath>

#include "Scripting/ScriptHost.hpp"
#include "Scripting/ScriptWorld.hpp"

#include "Graphics/Camera.hpp"
#include "Graphics/Graphics.hpp"
#include <cstring>
#include <glm/gtc/type_ptr.hpp>
#include <chrono>
#include "Graphics/FrameRenderer.hpp"
#include "Graphics/ImageEncode.hpp"
#include "Graphics/Mesh.hpp"
#include "Graphics/Shader.hpp"
#include "Graphics/Texture.hpp"
#include "Utility/FpsController.hpp"
#include "Configuration/DnhConfiguration.hpp"
#include "Input/Input.hpp"
#include "Main/Application.hpp"
#include "DebugUi/ScriptErrorOverlay.hpp"
#include "Core/Log.hpp"
#include "Engine.hpp"

using namespace danmakufu;

void Dnh_Script_Log(const int32_t level, const char *messageUtf8) {
  if (!messageUtf8) return;
  const String message{messageUtf8};
  if (level >= 2) {
    DNH_LOG_ERROR("[script] {}", message);
  } else if (level == 1) {
    DNH_LOG_WARNING("[script] {}", message);
  } else {
    DNH_LOG_INFO("[script] {}", message);
  }
}

void Dnh_Script_ShowError(const char *textUtf8) {
  if (textUtf8) engine().errorOverlay().report(textUtf8);
}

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

//****************************************************************************
// C-ABI shim - lookup helpers
//****************************************************************************
namespace {
script::DrawableObject *getObject(const int32_t handle) { return engine().scriptWorld().objects().get(handle); }

script::PrimitiveObject *getPrimitive(const int32_t handle) {
  return dynamic_cast<script::PrimitiveObject *>(getObject(handle));
}

script::SpriteObject2D *getSprite2D(const int32_t handle) {
  return dynamic_cast<script::SpriteObject2D *>(getObject(handle));
}

script::SpriteObject3D *getSprite3D(const int32_t handle) {
  return dynamic_cast<script::SpriteObject3D *>(getObject(handle));
}

script::SpriteListObject2D *getSpriteList2D(const int32_t handle) {
  return dynamic_cast<script::SpriteListObject2D *>(getObject(handle));
}

script::ParticleListObject2D *getParticleList2D(const int32_t handle) {
  return dynamic_cast<script::ParticleListObject2D *>(getObject(handle));
}

script::ParticleListObject3D *getParticleList3D(const int32_t handle) {
  return dynamic_cast<script::ParticleListObject3D *>(getObject(handle));
}

script::MeshObject *getMesh(const int32_t handle) { return dynamic_cast<script::MeshObject *>(getObject(handle)); }

script::TrajectoryObject3D *getTrajectory3D(const int32_t handle) {
  return dynamic_cast<script::TrajectoryObject3D *>(getObject(handle));
}

script::TextObject *getText(const int32_t handle) { return dynamic_cast<script::TextObject *>(getObject(handle)); }

D3DPRIMITIVETYPE toD3DPrimitiveType(const int32_t code) {
  switch (code) {
  case 0: return D3DPT_LINELIST;
  case 1: return D3DPT_LINESTRIP;
  case 3: return D3DPT_TRIANGLESTRIP;
  default: return D3DPT_TRIANGLELIST;
  }
}

// Matches danmakufu::CullMode's ordering (Graphics/RenderState.hpp: NONE=0, CLOCKWISE=1,
// COUNTER_CLOCKWISE=2), not D3DCULL's own numbering - callers send the engine's own enum values,
// same convention as Dnh_Object_SetBlendMode (danmakufu::BlendMode, not a D3D9 enum).
D3DCULL toD3DCull(const int32_t code) {
  switch (code) {
  case 1: return D3DCULL_CW;
  case 2: return D3DCULL_CCW;
  default: return D3DCULL_NONE;
  }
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

int32_t Dnh_Primitive_GetVertex(const int32_t handle, const int32_t index, double *out) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  if (!obj || !out || index < 0 || !obj->IsValidVertexIndex(static_cast<size_t>(index))) return 0;
  const vec3 position = obj->GetVertexPosition(static_cast<size_t>(index));
  const D3DCOLOR color = obj->GetVertexColor(static_cast<size_t>(index));
  out[0] = position.x;
  out[1] = position.y;
  out[2] = position.z;
  out[3] = (color >> 24) & 0xFF;
  out[4] = (color >> 16) & 0xFF;
  out[5] = (color >> 8) & 0xFF;
  out[6] = color & 0xFF;
  return 1;
}

void Dnh_Object_SetCullingMode(const int32_t handle, const int32_t cullMode) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetCullingMode(toD3DCull(cullMode));
}

void Dnh_Object_SetRenderLayer(const int32_t handle, const int32_t layer, const int32_t renderPriority) {
  if (script::DrawableObject *obj = getObject(handle)) {
    obj->SetRenderLayer(static_cast<RenderLayer>(layer));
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

Rc<Program> danmakufu::objectShader(const char *pathUtf8) {
  if (!pathUtf8) return nullptr;

  // "builtin:<name>" picks one of the engine's own shaders (e.g. "builtin:unlit3d") instead of a file
  constexpr std::string_view builtinPrefix = "builtin:";
  const std::string_view path{pathUtf8};
  const Rc<Program> shader = path.starts_with(builtinPrefix)
                               ? ShaderManager::instance().builtin(String{path.substr(builtinPrefix.size())})
                               : ShaderManager::instance().createFromFile(pathUtf8);
  return shader && shader->state() != AssetState::Error ? shader : nullptr;
}

void Dnh_Object_SetShader(const int32_t handle, const char *pathUtf8) {
  script::DrawableObject *obj = getObject(handle);
  if (!obj) return;
  if (const Rc<Program> shader = objectShader(pathUtf8)) obj->SetShader(shader);
}

void Dnh_Object_ResetShader(const int32_t handle) {
  if (script::DrawableObject *obj = getObject(handle)) obj->SetShader(nullptr);
}

namespace {
// Programs kept alive for the script by Dnh_Shader_Load (the cache itself holds only weak references)
HashMap<String, Rc<Program>> &loadedShaders() {
  static HashMap<String, Rc<Program>> shaders;
  return shaders;
}

Rc<Program> findShader(const char *pathUtf8) {
  if (!pathUtf8) return nullptr;
  const auto it = loadedShaders().find(pathUtf8);
  return it == loadedShaders().end() ? nullptr : it->second;
}
} // namespace

int32_t Dnh_Shader_Load(const char *pathUtf8) {
  const Rc<Program> shader = objectShader(pathUtf8);
  if (!shader) return 0;

  loadedShaders()[pathUtf8] = shader;
  return 1;
}

namespace {
// The texture a shader value names: a render target or a picture already made under that name, else an image file
Rc<Texture> shaderTexture(const char *pathUtf8) {
  if (Rc<Texture> existing = TextureManager::instance().texture(pathUtf8)) {
    return existing->state() != AssetState::Error ? existing : nullptr;
  }
  // Names starting with "__" are render-target textures (the reserved targets), not files.
  const bool isRenderTarget = std::string_view{pathUtf8}.starts_with("__");
  Rc<Texture> texture = isRenderTarget ? TextureManager::instance().createRenderTarget(pathUtf8)
                                       : TextureManager::instance().createFromFile(pathUtf8, true);
  return texture && texture->state() != AssetState::Error ? texture : nullptr;
}

int32_t copyFloats(const Vec<float> &values, float *out, const int32_t capacity) {
  if (!out || capacity <= 0) return 0;
  const auto count = std::min(values.size(), static_cast<size_t>(capacity));
  std::copy_n(values.begin(), count, out);
  return static_cast<int32_t>(count);
}

struct Materials {
  HashMap<int32_t, Rc<Program>> byHandle;
  int32_t nextHandle = 1; // never reused, so a released handle cannot name a new material
};

Materials &materials() {
  static Materials registry;
  return registry;
}

int32_t addMaterial(Rc<Program> material) {
  Materials &registry = materials();
  const int32_t handle = registry.nextHandle++;
  registry.byHandle.emplace(handle, MOVE(material));
  return handle;
}
} // namespace

Rc<Program> danmakufu::scriptMaterial(const int32_t material) {
  const auto found = materials().byHandle.find(material);
  return found == materials().byHandle.end() ? nullptr : found->second;
}

void Dnh_Shader_SetFloats(const char *pathUtf8, const char *name, const float *values, const int32_t count) {
  const Rc<Program> shader = findShader(pathUtf8);
  if (!shader || !name || !values || count <= 0) return;
  shader->setFloats(name, Span<const float>{values, static_cast<size_t>(count)});
}

void Dnh_Shader_SetTexture(const char *pathUtf8, const char *name, const char *texturePathUtf8) {
  const Rc<Program> shader = findShader(pathUtf8);
  if (!shader || !name || !texturePathUtf8) return;
  if (Rc<Texture> texture = shaderTexture(texturePathUtf8)) shader->setTexture(name, MOVE(texture));
}

int32_t Dnh_Shader_GetFloats(const char *pathUtf8, const char *name, float *out, const int32_t capacity) {
  const Rc<Program> shader = findShader(pathUtf8);
  return shader && name ? copyFloats(shader->currentFloats(name), out, capacity) : 0;
}

void Dnh_Shader_Reset(const char *pathUtf8, const char *name) {
  if (const Rc<Program> shader = findShader(pathUtf8); shader && name) shader->resetValue(name);
}

void Dnh_ClearShaders() {
  loadedShaders().clear();
  materials().byHandle.clear();
}

int32_t Dnh_Material_Create(const char *shaderPathUtf8) {
  const Rc<Program> shader = objectShader(shaderPathUtf8);
  if (!shader || shader->state() != AssetState::Ready) return 0;
  return addMaterial(Program::material(shader));
}

int32_t Dnh_Material_Duplicate(const int32_t material) {
  const Rc<Program> source = scriptMaterial(material);
  return source ? addMaterial(Program::material(source)) : 0;
}

void Dnh_Material_SetFloats(const int32_t material, const char *name, const float *values, const int32_t count) {
  const Rc<Program> program = scriptMaterial(material);
  if (!program || !name || !values || count <= 0) return;
  program->setFloats(name, Span<const float>{values, static_cast<size_t>(count)});
}

void Dnh_Material_SetTexture(const int32_t material, const char *name, const char *texturePathUtf8) {
  const Rc<Program> program = scriptMaterial(material);
  if (!program || !name || !texturePathUtf8) return;
  if (Rc<Texture> texture = shaderTexture(texturePathUtf8)) program->setTexture(name, MOVE(texture));
}

void Dnh_Material_Reset(const int32_t material, const char *name) {
  if (const Rc<Program> program = scriptMaterial(material); program && name) program->resetValue(name);
}

int32_t Dnh_Material_GetFloats(const int32_t material, const char *name, float *out, const int32_t capacity) {
  const Rc<Program> program = scriptMaterial(material);
  return program && name ? copyFloats(program->currentFloats(name), out, capacity) : 0;
}

void Dnh_Material_Release(const int32_t material) { materials().byHandle.erase(material); }

int32_t Dnh_Object_SetMaterial(const int32_t handle, const int32_t material) {
  script::DrawableObject *obj = getObject(handle);
  Rc<Program> program = scriptMaterial(material);
  if (!obj || !program) return 0;
  obj->SetShader(MOVE(program));
  return 1;
}

//****************************************************************************
// Tier 2: script::PrimitiveObject-generic
//****************************************************************************
namespace {
// Textures kept alive by Dnh_Texture_Preload and by every picture a sprite has asked for (the cache itself only holds weak references,
// so a picture whose sprites are all gone would be read from the disk and decoded again the next time one is made)
HashMap<String, Rc<Texture>> &preloadedTextures();
HashMap<String, Rc<Mesh>> &pinnedMeshes() {
  static HashMap<String, Rc<Mesh>> meshes;
  return meshes;
}
} // namespace

void Dnh_Object_SetTexture(const int32_t handle, const char *pathUtf8) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  if (!obj || !pathUtf8) return;

  // Names starting with "__" are render-target textures (the reserved targets), not files.
  const bool isRenderTarget = std::string_view{pathUtf8}.starts_with("__");
  const Rc<Texture> texture = isRenderTarget ? TextureManager::instance().createRenderTarget(pathUtf8)
                                             : TextureManager::instance().createFromFile(pathUtf8, true);
  if (texture && texture->state() != AssetState::Error) {
    obj->SetTexture(texture);
    if (!isRenderTarget) preloadedTextures().try_emplace(String{pathUtf8}, texture);
  }
}

void Dnh_Graphics_CaptureTransition() { engine().frameRenderer().captureTransition(); }

void Dnh_Graphics_HoldTransition(const int32_t area) { engine().frameRenderer().holdTransition(area == 1); }

void Dnh_Graphics_ReleaseTransition(const int32_t fadeFrames) { engine().frameRenderer().releaseTransition(fadeFrames); }

void Dnh_Graphics_ClearTransition() { engine().frameRenderer().clearTransition(); }

int32_t Dnh_World_SetScope(const int32_t scope) {
  ScriptWorld &world = engine().scriptWorld();
  const int32_t previous = static_cast<int32_t>(world.activeScope());
  world.setActiveScope(scope == 2 ? ResourceScope::Hud : scope != 0 ? ResourceScope::Stage : ResourceScope::Package);
  return previous;
}

void Dnh_World_SetHudVisible(const int32_t visible) { engine().scriptWorld().objects().setHudVisible(visible != 0); }

void Dnh_World_ClearHud() {
  engine().scriptWorld().objects().clearScope(ResourceScope::Hud);
  engine().scriptWorld().sounds().clearScope(ResourceScope::Hud);
}

int32_t Dnh_Graphics_GetRenderWidth() { return static_cast<int32_t>(engine().graphics().renderWidth()); }

int32_t Dnh_Graphics_GetRenderHeight() { return static_cast<int32_t>(engine().graphics().renderHeight()); }

int32_t Dnh_Graphics_GetWindowWidth() { return static_cast<int32_t>(engine().graphics().windowWidth()); }

int32_t Dnh_Graphics_GetWindowHeight() { return static_cast<int32_t>(engine().graphics().windowHeight()); }

int32_t Dnh_Graphics_IsFullscreen() { return engine().graphics().screenMode() != ScreenMode::WINDOWED; }

int32_t Dnh_Graphics_IsWindowFocused() { return engine().graphics().windowHasFocus(); }

int32_t Dnh_Graphics_GetMonitorSize(int32_t *out) {
  if (!out) return 0;
  const glm::ivec2 size = engine().graphics().monitorSize();
  out[0] = size.x;
  out[1] = size.y;
  return 1;
}

void Dnh_Window_SetTitle(const char *titleUtf8) {
  if (titleUtf8) engine().graphics().windowTitle(titleUtf8);
}

void Dnh_System_SetUnfocusedProcessing(const int32_t enable) { Application::runUnfocused(enable != 0); }

namespace {
// A scancode the keyboard has, or 0 (SDL_SCANCODE_UNKNOWN, which nothing presses)
SDL::ScancodeRaw validScancode(const int32_t scancode) {
  return static_cast<SDL::ScancodeRaw>(scancode > 0 && scancode < SDL::SCANCODE_COUNT ? scancode : 0);
}

bool isKeyState(const int32_t state) { return state >= 0 && state <= 3; }
} // namespace

int32_t Dnh_Input_GetKeyState(const int32_t scancode) {
  return static_cast<int32_t>(Input::instance().getKeyState(validScancode(scancode)));
}

int32_t Dnh_Input_GetMouseState(const int32_t button) {
  if (button < 0 || button >= MOUSE_BUTTON_COUNT) return 0;
  return static_cast<int32_t>(Input::instance().getMouseState(static_cast<MouseButton>(button)));
}

float Dnh_Input_GetMouseX() { return engine().graphics().frameFromMouse(Input::instance().getMousePosition()).x; }

float Dnh_Input_GetMouseY() { return engine().graphics().frameFromMouse(Input::instance().getMousePosition()).y; }

float Dnh_Input_GetMouseMoveZ() { return Input::instance().getMouseMoveZ(); }

void Dnh_Input_SetVirtualKeyState(const int32_t key, const int32_t state) {
  if (!isKeyState(state)) return;
  if (const Rc<InputMapping> mapping = Input::instance().getVirtualKey(static_cast<VirtualKey>(key))) {
    mapping->state = static_cast<KeyState>(state);
  }
}

int32_t Dnh_Input_GetVirtualKeyMapping(const int32_t key, int32_t *out) {
  if (!out) return 0;
  out[0] = -1;
  out[1] = -1;
  if (const Rc<InputMapping> mapping = Input::instance().getVirtualKey(static_cast<VirtualKey>(key))) {
    out[0] = mapping->scancode > 0 ? static_cast<int32_t>(mapping->scancode) : -1;
    out[1] = mapping->gamepadButton >= 0 ? static_cast<int32_t>(mapping->gamepadButton) : -1;
  }
  return 1;
}

void Dnh_Input_AddVirtualKey(const int32_t key, const int32_t scancode, const int32_t padButton) {
  if (key < 0 || key > std::numeric_limits<int16_t>::max()) return;
  const bool validPad = padButton >= 0 && padButton < SDL::GAMEPAD_BUTTON_COUNT;
  Input::instance().addKeyMap(
    static_cast<VirtualKey>(key),
    std::make_shared<InputMapping>(
      validScancode(scancode), DnhConfiguration::instance().gamepadIndex,
      static_cast<SDL_GamepadButton>(validPad ? padButton : -1)
    )
  );
}

int32_t Dnh_Input_AddReplayTargetVirtualKey(const int32_t key) {
  if (key < 0 || key > std::numeric_limits<int16_t>::max()) return 0;
  return Input::instance().addReplayTargetKey(static_cast<VirtualKey>(key)) ? 1 : 0;
}

void Dnh_Input_SetSkipModeKey(const int32_t scancode) { engine().fps().fastModeKey(validScancode(scancode)); }

int64_t Dnh_System_GetTimeMilliseconds() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

int64_t Dnh_System_GetTimeNanoseconds() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

namespace {
// Textures kept alive by Dnh_Texture_Preload (the cache itself only holds weak references)
HashMap<String, Rc<Texture>> &preloadedTextures() {
  static HashMap<String, Rc<Texture>> textures;
  return textures;
}
} // namespace

int32_t Dnh_Texture_Preload(const char *pathUtf8) {
  if (!pathUtf8) return 0;
  const Rc<Texture> texture = TextureManager::instance().createFromFile(pathUtf8, true);
  if (!texture || texture->state() == AssetState::Error) return 0;
  preloadedTextures().insert_or_assign(String{pathUtf8}, texture);
  return 1;
}

namespace {
// The pictures asked for with Dnh_Texture_PreloadAsync, kept until they are unloaded
PreloadList<Texture> &backgroundTextures() {
  static PreloadList<Texture> textures;
  return textures;
}
} // namespace

int32_t Dnh_Texture_PreloadAsync(const char *pathUtf8) {
  if (!pathUtf8) return 0;
  const String path{pathUtf8};
  if (backgroundTextures().has(path)) return 1; // listed twice
  return backgroundTextures().add(path, TextureManager::instance().createFromFileAsync(path, true)) ? 1 : 0;
}

int32_t Dnh_Texture_PreloadState(const char *pathUtf8) {
  return static_cast<int32_t>(pathUtf8 ? backgroundTextures().state(pathUtf8) : PreloadState::Failed);
}

int32_t Dnh_Texture_PreloadPending() { return backgroundTextures().pending(); }

void Dnh_Texture_Unload(const char *pathUtf8) {
  if (!pathUtf8) return;
  preloadedTextures().erase(String{pathUtf8});
  backgroundTextures().remove(pathUtf8);
}

int32_t Dnh_Texture_GetSize(const char *pathUtf8, int32_t *out) {
  if (!pathUtf8 || !out) return 0;
  const auto kept = preloadedTextures().find(String{pathUtf8});
  const Rc<Texture> texture = kept != preloadedTextures().end() ? kept->second : TextureManager::instance().createFromFile(pathUtf8, true);
  if (!texture || texture->state() != AssetState::Ready) return 0;
  out[0] = static_cast<int32_t>(texture->width());
  out[1] = static_cast<int32_t>(texture->height());
  return 1;
}

//****************************************************************************
// Tier 3: Sprite2D
//****************************************************************************
int32_t Dnh_Sprite2D_Create() {
  auto obj = std::make_shared<script::SpriteObject2D>();
  obj->GetSpritePointer()->fitTexture(true);
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Sprite2D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(rect{x, y, w, h});
    }
  }
}

void Dnh_Sprite2D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite2D_SetDestCenter(const int32_t handle) {
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationCenter();
  }
}

int32_t Dnh_Sprite_GetRects(const int32_t handle, double *out) {
  if (!out) return 0;
  const auto write = [&](const auto *sprite) -> int32_t {
    if (!sprite) return 0;
    const Texture *texture = sprite->material.texture.get();
    const rect source = sprite->rects().sourceOn(texture);
    const rect destination = sprite->rects().destinationOn(texture);
    const Array<double, 8> values{
      static_cast<double>(source.x()), static_cast<double>(source.y()), static_cast<double>(source.width()),
      static_cast<double>(source.height()), destination.x(), destination.y(), destination.width(), destination.height()};
    ranges::copy(values, out);
    return 1;
  };
  if (script::SpriteObject2D *sprite = getSprite2D(handle)) return write(sprite->GetSpritePointer());
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) return write(sprite->GetSpritePointer());
  if (script::SpriteListObject2D *list = getSpriteList2D(handle)) return write(list->GetSpritePointer());
  return 0;
}

//****************************************************************************
// Tier 3: Sprite3D
//****************************************************************************
int32_t Dnh_Sprite3D_Create() {
  auto obj = std::make_shared<script::SpriteObject3D>();
  obj->GetSpritePointer()->fitTexture(true);
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Sprite3D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(rect{x, y, w, h});
    }
  }
}

void Dnh_Sprite3D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite3D_SetSourceDestRect(
  const int32_t handle, const float x, const float y, const float w, const float h
) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->sourceDestRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite3D_SetBillboard(const int32_t handle, const int32_t enable) {
  if (script::SpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->billboardMode(enable != 0);
  }
}

//****************************************************************************
// Tier 3: Primitive2D/3D
//****************************************************************************
int32_t Dnh_Primitive2D_Create() {
  auto obj = std::make_shared<script::PrimitiveObject2D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

int32_t Dnh_Primitive3D_Create() {
  auto obj = std::make_shared<script::PrimitiveObject3D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Primitive_SetPrimitiveType(const int32_t handle, const int32_t primitiveType) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetPrimitiveType(toD3DPrimitiveType(primitiveType));
}

void Dnh_Primitive_SetVertexCount(const int32_t handle, const int32_t count) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexCount(static_cast<size_t>(count));
}

void Dnh_Primitive_SetVertexPosition(
  const int32_t handle, const int32_t index, const float x, const float y, const float z
) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) {
    obj->SetVertexPosition(static_cast<size_t>(index), x, y, z);
  }
}

void Dnh_Primitive_SetVertexUV(const int32_t handle, const int32_t index, const float u, const float v) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexUV(static_cast<size_t>(index), u, v);
}

void Dnh_Primitive_SetVertexColor(
  const int32_t handle, const int32_t index, const int32_t r, const int32_t g, const int32_t b
) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexColor(static_cast<size_t>(index), r, g, b);
}

void Dnh_Primitive_SetVertexAlpha(const int32_t handle, const int32_t index, const int32_t alpha) {
  if (script::PrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexAlpha(static_cast<size_t>(index), alpha);
}

namespace {
// The vertex list of a primitive the script made (ObjPrim2D / ObjPrim3D), as one of the two mesh kinds; f is called with it.
template <class F> auto withMesh(const int32_t handle, F &&f) -> decltype(f(std::declval<MeshPrimitive2D &>())) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  RenderObject *render = obj ? obj->GetOwnedRenderObject() : nullptr;
  if (auto *mesh = dynamic_cast<MeshPrimitive2D *>(render)) return f(*mesh);
  if (auto *mesh = dynamic_cast<MeshPrimitive3D *>(render)) return f(*mesh);
  return {};
}

constexpr int32_t vertexAttributeWidth(const int32_t attribute) {
  switch (attribute) {
  case 0: return 3; // position
  case 1: return 2; // texture coordinates
  case 2: return 4; // colour and alpha
  case 3: return 3; // normal
  default: return 0;
  }
}

u8 colorPart(const float value) { return static_cast<u8>(std::clamp(std::lround(value), 0L, 255L)); }
} // namespace

int32_t Dnh_Primitive_SetVertexData(
  const int32_t handle, const int32_t attribute, const int32_t start, const float *values, const int32_t count
) {
  const int32_t width = vertexAttributeWidth(attribute);
  if (width == 0 || start < 0 || !values || count < width) return 0;
  return withMesh(handle, [&]<class Mesh>(Mesh &mesh) -> int32_t {
    constexpr bool is3D = std::same_as<Mesh, MeshPrimitive3D>;
    if (attribute == 3 && !is3D) return 0;
    const size_t first = static_cast<size_t>(start);
    const size_t wanted = static_cast<size_t>(count / width);
    const size_t n = first < mesh.vertexCount() ? std::min(wanted, mesh.vertexCount() - first) : 0;
    for (size_t i = 0; i < n; ++i) {
      auto &vertex = *mesh.vertex(first + i);
      const float *v = values + i * width;
      switch (attribute) {
      case 0: vertex.position = vec3(v[0], v[1], v[2]); break;
      case 1: vertex.texCoord = vec2(v[0], v[1]); break;
      case 2: vertex.color = u8color4(colorPart(v[0]), colorPart(v[1]), colorPart(v[2]), colorPart(v[3])); break;
      default:
        if constexpr (is3D) vertex.normal = vec3(v[0], v[1], v[2]);
        break;
      }
    }
    if (n > 0) mesh.markDirty();
    return static_cast<int32_t>(n);
  });
}

int32_t Dnh_Primitive_GetVertexData(
  const int32_t handle, const int32_t attribute, const int32_t start, float *out, const int32_t capacity
) {
  const int32_t width = vertexAttributeWidth(attribute);
  if (width == 0 || start < 0 || !out || capacity < width) return 0;
  return withMesh(handle, [&]<class Mesh>(Mesh &mesh) -> int32_t {
    constexpr bool is3D = std::same_as<Mesh, MeshPrimitive3D>;
    if (attribute == 3 && !is3D) return 0;
    const size_t first = static_cast<size_t>(start);
    const size_t wanted = static_cast<size_t>(capacity / width);
    const size_t n = first < mesh.vertexCount() ? std::min(wanted, mesh.vertexCount() - first) : 0;
    for (size_t i = 0; i < n; ++i) {
      const auto &vertex = *mesh.vertex(first + i);
      float *o = out + i * width;
      switch (attribute) {
      case 0: o[0] = vertex.position.x, o[1] = vertex.position.y, o[2] = vertex.position.z; break;
      case 1: o[0] = vertex.texCoord.x, o[1] = vertex.texCoord.y; break;
      case 2:
        o[0] = vertex.color.r(), o[1] = vertex.color.g(), o[2] = vertex.color.b(), o[3] = vertex.color.a();
        break;
      default:
        if constexpr (is3D) o[0] = vertex.normal.x, o[1] = vertex.normal.y, o[2] = vertex.normal.z;
        break;
      }
    }
    return static_cast<int32_t>(n) * width;
  });
}

int32_t Dnh_Primitive_SetIndices(const int32_t handle, const int32_t *indices, const int32_t count) {
  return withMesh(handle, [&](auto &mesh) -> int32_t {
    if (!indices || count <= 0) {
      mesh.sequentialIndices();
      return 1;
    }
    Vec<u16> list(static_cast<size_t>(count));
    for (size_t i = 0; i < list.size(); ++i) {
      if (indices[i] < 0 || static_cast<size_t>(indices[i]) >= mesh.vertexCount()) return 0;
      list[i] = static_cast<u16>(indices[i]);
    }
    mesh.indices(list);
    return 1;
  });
}

int32_t Dnh_Primitive_GetIndexCount(const int32_t handle) {
  return withMesh(handle, [](auto &mesh) -> int32_t { return static_cast<int32_t>(mesh.indices().size()); });
}

int32_t Dnh_Primitive_GetIndices(const int32_t handle, int32_t *out, const int32_t capacity) {
  if (!out || capacity <= 0) return 0;
  return withMesh(handle, [&](auto &mesh) -> int32_t {
    const Vec<u16> &list = mesh.indices();
    const size_t n = std::min(list.size(), static_cast<size_t>(capacity));
    for (size_t i = 0; i < n; ++i) out[i] = list[i];
    return static_cast<int32_t>(n);
  });
}

//****************************************************************************
// Tier 3: SpriteList2D
//****************************************************************************
int32_t Dnh_SpriteList2D_Create() {
  auto obj = std::make_shared<script::SpriteListObject2D>();
  obj->GetSpritePointer()->fitTexture(true);
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_SpriteList2D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) {
      ptr->sourceRect(rect{x, y, w, h});
    }
  }
}

void Dnh_SpriteList2D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_SpriteList2D_SetDestCenter(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) ptr->destinationCenter();
  }
}

void Dnh_SpriteList2D_AddVertex(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) obj->AddVertex();
}

void Dnh_SpriteList2D_CloseVertex(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) obj->CloseVertex();
}

void Dnh_SpriteList2D_SetAutoClearVertexCount(const int32_t handle, const int32_t enable) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *list = obj->GetSpritePointer()) list->autoClearVertex(enable != 0);
  }
}

void Dnh_SpriteList2D_ClearVertexCount(const int32_t handle) {
  if (script::SpriteListObject2D *obj = getSpriteList2D(handle)) obj->ClearVertexCount();
}

//****************************************************************************
// Tier 3: ParticleList2D/3D
//****************************************************************************
int32_t Dnh_ParticleList2D_Create() {
  auto obj = std::make_shared<script::ParticleListObject2D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

int32_t Dnh_ParticleList3D_Create() {
  auto obj = std::make_shared<script::ParticleListObject3D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_ParticleList_SetSourceRect(
  const int32_t handle, const int32_t is3D, const float x, const float y, const float w, const float h
) {
  const rect r{x, y, w, h};
  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->sourceRect(r);
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->sourceRect(r);
    }
  }
}

void Dnh_ParticleList_SetDestRect(
  const int32_t handle, const int32_t is3D, const float x, const float y, const float w, const float h
) {
  const rect r{x, y, w, h};
  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->destinationRect(r);
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->destinationRect(r);
    }
  }
}

void Dnh_ParticleList_ClearInstance(const int32_t handle, const int32_t is3D) {
  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->clearInstances();
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->clearInstances();
    }
  }
}

void Dnh_ParticleList_AddInstance(
  const int32_t handle, const int32_t is3D, const int32_t r, const int32_t g, const int32_t b, const int32_t a,
  const float x, const float y, const float z, const float extraX, const float sx, const float sy, const float sz,
  const float extraY, const float ax, const float ay, const float az, const float extraZ
) {
  const InstanceData instance{
    .color = u8color4(static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b), static_cast<u8>(a)),
    .posEx = vec4(x, y, z, extraX),
    .scaleEx = vec4(sx, sy, sz, extraY),
    .angleEx = vec4(ax, ay, az, extraZ),
  };

  if (is3D) {
    if (script::ParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->addInstance(instance);
    }
  } else {
    if (script::ParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->addInstance(instance);
    }
  }
}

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

//****************************************************************************
// Tier 3: Trajectory3D
//****************************************************************************
int32_t Dnh_Trajectory3D_Create() {
  auto obj = std::make_shared<script::TrajectoryObject3D>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Trajectory3D_SetInitialLine(
  const int32_t handle, const float x1, const float y1, const float z1, const float x2, const float y2,
  const float z2
) {
  if (script::TrajectoryObject3D *obj = getTrajectory3D(handle)) {
    obj->SetInitialLine(vec3(x1, y1, z1), vec3(x2, y2, z2));
  }
}

int32_t Dnh_Trajectory3D_GetPointCount(const int32_t handle) {
  script::TrajectoryObject3D *obj = getTrajectory3D(handle);
  return obj ? static_cast<int32_t>(obj->GetPointCount()) : 0;
}

void Dnh_Trajectory3D_SetAlphaVariation(const int32_t handle, const float variation) {
  if (script::TrajectoryObject3D *obj = getTrajectory3D(handle)) obj->SetAlphaVariation(variation);
}

void Dnh_Trajectory3D_SetComplementCount(const int32_t handle, const int32_t count) {
  if (script::TrajectoryObject3D *obj = getTrajectory3D(handle)) obj->SetComplementCount(count);
}

//****************************************************************************
// Tier 3: Text
//****************************************************************************
int32_t Dnh_Font_Load(const char *pathUtf8, const char *aliasUtf8) {
  if (!pathUtf8 || !*pathUtf8) return 0;
  return engine().graphics().textRenderer().addFontFromFile(pathUtf8, aliasUtf8 ? aliasUtf8 : "") ? 1 : 0;
}

int32_t Dnh_Text_Create() {
  auto obj = std::make_shared<script::TextObject>();
  return engine().scriptWorld().objects().add(MOVE(obj));
}

void Dnh_Text_SetText(const int32_t handle, const char *textUtf8) {
  if (script::TextObject *obj = getText(handle)) obj->SetText(textUtf8 ? String{textUtf8} : String{});
}

void Dnh_Text_SetFontSize(const int32_t handle, const int32_t size) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontSize(size);
}

int32_t Dnh_Text_SetFontFamily(const int32_t handle, const char *familyUtf8) {
  script::TextObject *obj = getText(handle);
  if (!obj || !familyUtf8) return 0;
  return obj->SetFontType(String{familyUtf8}) ? 1 : 0;
}

void Dnh_Text_SetFontBold(const int32_t handle, const int32_t bold) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontWeight(bold ? 700 : 400);
}

void Dnh_Text_SetFontItalic(const int32_t handle, const int32_t italic) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontItalic(italic != 0);
}

void Dnh_Text_SetFontUnderline(const int32_t handle, const int32_t underline) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontUnderLine(underline != 0);
}

void Dnh_Text_SetFontColorTop(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontColorTop(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
}

void Dnh_Text_SetFontColorBottom(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::TextObject *obj = getText(handle)) {
    obj->SetFontColorBottom(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
  }
}

void Dnh_Text_SetFontBorderWidth(const int32_t handle, const int32_t width) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontBorderWidth(width);
}

void Dnh_Text_SetFontBorderType(const int32_t handle, const int32_t type) {
  if (script::TextObject *obj = getText(handle)) obj->SetFontBorderType(static_cast<TextBorderType>(type));
}

void Dnh_Text_SetFontBorderColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::TextObject *obj = getText(handle)) {
    obj->SetFontBorderColor(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
  }
}

void Dnh_Text_SetMaxWidth(const int32_t handle, const int32_t width) {
  if (script::TextObject *obj = getText(handle)) obj->SetMaxWidth(width);
}

void Dnh_Text_SetMaxHeight(const int32_t handle, const int32_t height) {
  if (script::TextObject *obj = getText(handle)) obj->SetMaxHeight(height);
}

void Dnh_Text_SetLinePitch(const int32_t handle, const float pitch) {
  if (script::TextObject *obj = getText(handle)) obj->SetLinePitch(pitch);
}

void Dnh_Text_SetSidePitch(const int32_t handle, const float pitch) {
  if (script::TextObject *obj = getText(handle)) obj->SetSidePitch(pitch);
}

void Dnh_Text_SetFixedWidth(const int32_t handle, const float width) {
  if (script::TextObject *obj = getText(handle)) obj->SetFixedWidth(width);
}

void Dnh_Text_SetHorizontalAlignment(const int32_t handle, const int32_t alignment) {
  if (script::TextObject *obj = getText(handle)) obj->SetHorizontalAlignment(static_cast<TextAlignment>(alignment));
}

void Dnh_Text_SetVerticalAlignment(const int32_t handle, const int32_t alignment) {
  if (script::TextObject *obj = getText(handle)) obj->SetVerticalAlignment(static_cast<TextAlignment>(alignment));
}

void Dnh_Text_SetTransCenter(const int32_t handle, const float x, const float y) {
  if (script::TextObject *obj = getText(handle)) obj->SetTransCenter(vec2{x, y});
}

void Dnh_Text_SetAutoTransCenter(const int32_t handle, const int32_t enable) {
  if (script::TextObject *obj = getText(handle)) obj->SetAutoTransCenter(enable != 0);
}

int32_t Dnh_Text_GetLineCount(const int32_t handle) {
  script::TextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTextCountCU().size()) : 0;
}

int32_t Dnh_Text_GetLineLength(const int32_t handle, const int32_t line) {
  script::TextObject *obj = getText(handle);
  if (!obj || line < 0) return 0;
  const Vec<size_t> counts = obj->GetTextCountCU();
  return static_cast<size_t>(line) < counts.size() ? static_cast<int32_t>(counts[static_cast<size_t>(line)]) : 0;
}

void Dnh_Text_SetSyntacticAnalysis(const int32_t handle, const int32_t enable) {
  if (script::TextObject *obj = getText(handle)) obj->SetSyntacticAnalysis(enable != 0);
}

void Dnh_Text_SetVertexColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b, const int32_t a) {
  if (script::TextObject *obj = getText(handle)) {
    const D3DCOLOR color = (static_cast<D3DCOLOR>(a) << 24) | (static_cast<D3DCOLOR>(r) << 16) |
                           (static_cast<D3DCOLOR>(g) << 8) | static_cast<D3DCOLOR>(b);
    obj->SetVertexColor(color);
  }
}

int32_t Dnh_Text_GetTotalWidth(const int32_t handle) {
  script::TextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTotalWidth()) : 0;
}

int32_t Dnh_Text_GetTotalHeight(const int32_t handle) {
  script::TextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTotalHeight()) : 0;
}

//****************************************************************************
// Render-to-texture and hidden render priorities
//****************************************************************************
void Dnh_RenderToTexture(
  const char *target, const int32_t layer, const int32_t priorityMin, const int32_t priorityMax, const int32_t clear
) {
  if (!target) return;

  const Rc<Texture> texture = TextureManager::instance().createRenderTarget(target);
  if (!texture || texture->state() != AssetState::Ready) return;

  engine().frameRenderer().requestTexturePass(
    texture, static_cast<RenderLayer>(std::clamp(layer, 0, 2)), std::max(0, priorityMin), priorityMax, clear != 0
  );
}

void Dnh_RenderObjectToTexture(const char *target, const int32_t objectHandle, const int32_t clear) {
  script::DrawableObject *obj = getObject(objectHandle);
  if (!target || !obj) return;

  const Rc<Texture> texture = TextureManager::instance().createRenderTarget(target);
  if (!texture || texture->state() != AssetState::Ready) return;

  engine().frameRenderer().requestObjectPass(texture, obj->GetOwnedRenderObject(), clear != 0);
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

int32_t Dnh_RenderTarget_Create(const char *name, const int32_t width, const int32_t height) {
  if (!name || !*name) return 0;
  const Rc<Texture> target = TextureManager::instance().createRenderTarget(
    name, static_cast<u32>(std::max(width, 0)), static_cast<u32>(std::max(height, 0))
  );
  if (!target || target->type() != TextureType::RENDER_TARGET) return 0;
  preloadedTextures().insert_or_assign(String{name}, target);
  return 1;
}

void Dnh_RenderTarget_Clear(
  const char *name, const int32_t red, const int32_t green, const int32_t blue, const int32_t alpha, const int32_t left,
  const int32_t top, const int32_t right, const int32_t bottom, const int32_t useRect
) {
  if (!name) return;
  const Rc<Texture> target = TextureManager::instance().texture(name);
  if (!target || target->type() != TextureType::RENDER_TARGET) return;
  const auto unit = [](const int32_t value) { return static_cast<GLfloat>(std::clamp(value, 0, 255)) / 255.f; };
  const Array<GLfloat, 4> color{unit(red), unit(green), unit(blue), unit(alpha)};
  engine().frameRenderer().requestFillPass(
    target, color, useRect != 0 ? Option<irect>{irect::fromLTRB(left, top, right, bottom)} : std::nullopt
  );
}

namespace {
// The bytes of the last Dnh_Image_Encode, until Dnh_Image_CopyEncoded takes them
Vec<u8> &encodedImage() {
  static Vec<u8> bytes;
  return bytes;
}
} // namespace

int32_t Dnh_Image_Encode(
  const char *name, const int32_t left, const int32_t top, const int32_t right, const int32_t bottom, const int32_t useRect,
  const int32_t format
) {
  encodedImage().clear();
  if (!name) return 0;
  const Rc<Texture> texture = textureToSave(name);
  if (!texture) return 0;
  const Option<irect> rect = useRect != 0 ? Option<irect>{irect::fromLTRB(left, top, right, bottom)} : std::nullopt;
  Option<Vec<u8>> bytes =
    encodeTextureImage(*texture, rect, static_cast<ImageFormat>(std::clamp(format, 0, 2)), name[0] == 0);
  if (!bytes) return 0;
  encodedImage() = MOVE(*bytes);
  return static_cast<int32_t>(encodedImage().size());
}

int32_t Dnh_System_CopyGameName(uint8_t *out, const int32_t capacity) {
  const String &name = engine().scriptHost().gameName();
  if (!out || capacity <= 0) return 0;
  const auto count = std::min<usize>(name.size(), static_cast<usize>(capacity));
  std::memcpy(out, name.data(), count);
  return static_cast<int32_t>(count);
}

int32_t Dnh_System_GetArgumentLength(const int32_t index) {
  if (engine().scriptWorld().activeScope() == ResourceScope::Stage) return -2;
  const Vec<String> &arguments = Application::scriptArguments();
  if (index < 0 || static_cast<usize>(index) >= arguments.size()) return -1;
  return static_cast<int32_t>(arguments[static_cast<usize>(index)].size());
}

int32_t Dnh_System_CopyArgument(const int32_t index, uint8_t *out, const int32_t capacity) {
  const int32_t count = std::min(Dnh_System_GetArgumentLength(index), capacity);
  if (!out || count <= 0) return 0;
  std::memcpy(out, Application::scriptArguments()[static_cast<usize>(index)].data(), static_cast<usize>(count));
  return count;
}

int32_t Dnh_Image_CopyEncoded(uint8_t *out, const int32_t capacity) {
  Vec<u8> &bytes = encodedImage();
  if (!out || capacity <= 0) return 0;
  const auto count = static_cast<int32_t>(std::min<usize>(bytes.size(), static_cast<usize>(capacity)));
  std::memcpy(out, bytes.data(), static_cast<usize>(count));
  bytes.clear();
  bytes.shrink_to_fit();
  return count;
}

void Dnh_ClearRenderPriorityVisibility() {
  RenderLayerStack &layers = engine().frameRenderer().layers();
  const bool byStage = engine().scriptWorld().activeScope() == ResourceScope::Stage;
  for (const RenderLayer layer : {RenderLayer::Background, RenderLayer::World, RenderLayer::Stage}) {
    for (SubLayer &sub : layers.sublayers(layer)) sub.setVisible(true, byStage);
  }
}

void Dnh_Primitive_SetVertexUVT(const int32_t handle, const int32_t index, const float u, const float v) {
  script::PrimitiveObject *obj = getPrimitive(handle);
  if (!obj) return;

  const Rc<Texture> texture = obj->GetTexture();
  const float w = texture ? static_cast<float>(texture->width()) : 1.f;
  const float h = texture ? static_cast<float>(texture->height()) : 1.f;
  obj->SetVertexUV(static_cast<size_t>(index), u / std::max(w, 1.f), v / std::max(h, 1.f));
}

//****************************************************************************
// 3D camera and fog
//****************************************************************************
void Dnh_Camera_Set(
  const float focusX, const float focusY, const float focusZ, const float radius, const float elevationDegrees,
  const float azimuthDegrees
) {
  WorldCamera *camera = engine().graphics().camera().get();
  camera->focusPosition(vec3{focusX, focusY, focusZ});
  camera->radius(radius);
  camera->elevation(Math::Rad{Math::Deg{elevationDegrees}});
  camera->azimuth(Math::Rad{Math::Deg{azimuthDegrees}});
}

void Dnh_Camera_SetYaw(const float degrees) { engine().graphics().camera()->yaw(Math::Rad{Math::Deg{degrees}}); }

void Dnh_Camera_SetPitch(const float degrees) { engine().graphics().camera()->pitch(Math::Rad{Math::Deg{degrees}}); }

void Dnh_Camera_SetRoll(const float degrees) { engine().graphics().camera()->roll(Math::Rad{Math::Deg{degrees}}); }

void Dnh_Camera_SetMode(const int32_t mode) {
  engine().graphics().camera()->cameraMode(mode == 1 ? WorldCamera::Mode::LOOKAT : WorldCamera::Mode::NORMAL);
}

void Dnh_Camera_SetLookAt(const float x, const float y, const float z) {
  engine().graphics().camera()->lookAtVector(vec3{x, y, z});
}

void Dnh_Camera_SetPerspectiveClip(const float nearPlane, const float farPlane) {
  engine().graphics().camera()->perspectiveClip(nearPlane, farPlane);
}

int32_t Dnh_Camera_GetPosition(float *out) {
  if (!out) return 0;
  const vec3 eye = engine().graphics().camera()->eyePosition();
  out[0] = eye.x;
  out[1] = eye.y;
  out[2] = eye.z;
  return 1;
}

int32_t Dnh_Camera_GetAngles(float *out) {
  if (!out) return 0;
  WorldCamera *camera = engine().graphics().camera().get();
  out[0] = *Math::Deg{camera->yaw()};
  out[1] = *Math::Deg{camera->pitch()};
  out[2] = *Math::Deg{camera->roll()};
  return 1;
}

int32_t Dnh_Camera_GetMatrix(const int32_t which, float *out) {
  if (!out) return 0;
  WorldCamera *camera = engine().graphics().camera().get();
  // The camera updates its matrices when a frame is drawn; the script wants what its last setter means now
  const mat4 view = camera->lookAtMatrix();
  camera->updateProjectionMatrix();
  const mat4 projection = camera->projectionMatrix();
  const mat4 result = which == 0 ? view : which == 1 ? projection : projection * view;
  std::memcpy(out, glm::value_ptr(result), 16 * sizeof(float));
  return 1;
}

void Dnh_Camera2D_Set(const float focusX, const float focusY, const float angleDegrees, const float ratioX, const float ratioY) {
  ScreenCamera *camera = engine().graphics().camera2D().get();
  camera->focusPosition(focusX, focusY);
  camera->rotation(Math::Rad{Math::Deg{angleDegrees}});
  camera->ratioX(ratioX);
  camera->ratioY(ratioY);
}

int32_t Dnh_Camera2D_Get(float *out) {
  if (!out) return 0;
  ScreenCamera *camera = engine().graphics().camera2D().get();
  const vec2 focus = camera->focusPosition();
  out[0] = focus.x;
  out[1] = focus.y;
  out[2] = *Math::Deg{camera->rotation()};
  out[3] = camera->ratioX();
  out[4] = camera->ratioY();
  return 1;
}

void Dnh_Camera2D_Reset() { engine().graphics().camera2D()->reset(); }

int32_t Dnh_Camera2D_GetMatrix(float *out) {
  if (!out) return 0;
  ScreenCamera *camera = engine().graphics().camera2D().get();
  // (the clip is the stage frame, as the renderer sets it every frame)
  const irect frame = engine().graphics().worldViewportRect();
  camera->clip(irect{0, 0, frame.width(), frame.height()});
  camera->updateMatrix();
  std::memcpy(out, glm::value_ptr(camera->cameraMatrix()), 16 * sizeof(float));
  return 1;
}

void Dnh_Fog_Set(
  const int32_t enable, const float start, const float end, const int32_t red, const int32_t green, const int32_t blue
) {
  FogData &fog = engine().graphics().fogState();
  fog.mode = enable ? FogMode::Linear : FogMode::None;
  fog.start = start;
  fog.end = end;
  fog.color = vec4{static_cast<float>(red) / 255.f, static_cast<float>(green) / 255.f, static_cast<float>(blue) / 255.f, 1.f};
}

void Dnh_ResetCameraAndFog() {
  engine().graphics().camera2D()->resetAll();
  WorldCamera *camera = engine().graphics().camera().get();
  camera->reset();
  camera->focusPosition(vec3{0.f});
  camera->radius(500.f);

  FogData &fog = engine().graphics().fogState();
  fog.mode = FogMode::None;
}

//****************************************************************************
// Scene result
//****************************************************************************
namespace {
std::atomic<int32_t> gSceneResult{0};
}

void Dnh_SetSceneResult(const int32_t result) { gSceneResult = result; }

int32_t danmakufu::sceneResult() { return gSceneResult; }
