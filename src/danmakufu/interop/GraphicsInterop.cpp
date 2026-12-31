#include "danmakufu/interop/GraphicsInterop.hpp"

#include "danmakufu/assets/Asset.hpp"
#include "danmakufu/assets/PreloadList.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/Camera.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/graphics/ImageEncode.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/graphics/UBO.hpp"
#include "danmakufu/script/MeshObject.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/script/TextObject.hpp"
#include "danmakufu/interop/Interop.hpp"
#include "danmakufu/interop/InteropSupport.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"

#include <cstring>
#include <glm/gtc/type_ptr.hpp>

using namespace danmakufu;
using namespace danmakufu::interop;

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

  // The pass runs at the end of the frame. The script may have deleted the object by then: so the pass shares the ownership of it, and
  // the object's looks are taken over now, as a deleted one is not updated any more.
  obj->SetRenderState();
  const Rc<script::DrawableObject> owner = engine().scriptWorld().objects().getWeak(objectHandle).lock();
  engine().frameRenderer().requestObjectPass(texture, Rc<RenderObject>{owner, obj->GetOwnedRenderObject()}, clear != 0);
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

int32_t Dnh_Image_CopyEncoded(uint8_t *out, const int32_t capacity) {
  Vec<u8> &bytes = encodedImage();
  if (!out || capacity <= 0) return 0;
  const auto count = static_cast<int32_t>(std::min<usize>(bytes.size(), static_cast<usize>(capacity)));
  std::memcpy(out, bytes.data(), static_cast<usize>(count));
  bytes.clear();
  bytes.shrink_to_fit();
  return count;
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
