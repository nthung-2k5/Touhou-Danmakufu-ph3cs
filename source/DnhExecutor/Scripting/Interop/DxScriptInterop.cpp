#include "DxScriptInterop.hpp"

#include "../../Graphics/Camera.hpp"
#include "../../Graphics/FrameRenderer.hpp"
#include "../../Graphics/Mesh.hpp"
#include "../../Graphics/Shader.hpp"
#include "../../Graphics/Texture.hpp"

using namespace danmakufu;

//****************************************************************************
// ScriptObjectRegistry
//****************************************************************************
int32_t ScriptObjectRegistry::add(Rc<DxScriptRenderObject> obj) {
  const int32_t handle = mNextHandle++;
  mObjects.emplace(handle, MOVE(obj));
  return handle;
}

void ScriptObjectRegistry::remove(const int32_t handle) { mObjects.erase(handle); }

DxScriptRenderObject *ScriptObjectRegistry::get(const int32_t handle) {
  const auto itr = mObjects.find(handle);
  return itr != mObjects.end() ? itr->second.get() : nullptr;
}

Weak<DxScriptRenderObject> ScriptObjectRegistry::getWeak(const int32_t handle) {
  const auto itr = mObjects.find(handle);
  return itr != mObjects.end() ? Weak<DxScriptRenderObject>(itr->second) : Weak<DxScriptRenderObject>();
}

void ScriptObjectRegistry::renderAll() {
  for (auto &[handle, obj] : mObjects) {
    if (obj) obj->Render();
  }
}

//****************************************************************************
// C-ABI shim - lookup helpers
//****************************************************************************
namespace {
DxScriptRenderObject *getObject(const int32_t handle) { return ScriptObjectRegistry::instance().get(handle); }

DxScriptPrimitiveObject *getPrimitive(const int32_t handle) {
  return dynamic_cast<DxScriptPrimitiveObject *>(getObject(handle));
}

DxScriptSpriteObject2D *getSprite2D(const int32_t handle) {
  return dynamic_cast<DxScriptSpriteObject2D *>(getObject(handle));
}

DxScriptSpriteObject3D *getSprite3D(const int32_t handle) {
  return dynamic_cast<DxScriptSpriteObject3D *>(getObject(handle));
}

DxScriptSpriteListObject2D *getSpriteList2D(const int32_t handle) {
  return dynamic_cast<DxScriptSpriteListObject2D *>(getObject(handle));
}

DxScriptParticleListObject2D *getParticleList2D(const int32_t handle) {
  return dynamic_cast<DxScriptParticleListObject2D *>(getObject(handle));
}

DxScriptParticleListObject3D *getParticleList3D(const int32_t handle) {
  return dynamic_cast<DxScriptParticleListObject3D *>(getObject(handle));
}

DxScriptMeshObject *getMesh(const int32_t handle) { return dynamic_cast<DxScriptMeshObject *>(getObject(handle)); }

DxScriptTrajectoryObject3D *getTrajectory3D(const int32_t handle) {
  return dynamic_cast<DxScriptTrajectoryObject3D *>(getObject(handle));
}

DxScriptTextObject *getText(const int32_t handle) { return dynamic_cast<DxScriptTextObject *>(getObject(handle)); }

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
void Dnh_Object_Delete(const int32_t handle) { ScriptObjectRegistry::instance().remove(handle); }

void Dnh_Object_SetPosition(const int32_t handle, const float x, const float y, const float z) {
  if (DxScriptRenderObject *obj = getObject(handle)) {
    obj->SetX(x);
    obj->SetY(y);
    obj->SetZ(z);
  }
}

void Dnh_Object_SetAngle(const int32_t handle, const float x, const float y, const float z) {
  if (DxScriptRenderObject *obj = getObject(handle)) {
    obj->SetAngleX(x);
    obj->SetAngleY(y);
    obj->SetAngleZ(z);
  }
}

void Dnh_Object_SetAngleX(const int32_t handle, const float x) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetAngleX(x);
}

void Dnh_Object_SetAngleY(const int32_t handle, const float y) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetAngleY(y);
}

void Dnh_Object_SetAngleZ(const int32_t handle, const float z) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetAngleZ(z);
}

void Dnh_Object_SetScale(const int32_t handle, const float x, const float y, const float z) {
  if (DxScriptRenderObject *obj = getObject(handle)) {
    obj->SetScaleX(x);
    obj->SetScaleY(y);
    obj->SetScaleZ(z);
  }
}

void Dnh_Object_SetColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetColor(r, g, b);
}

void Dnh_Object_SetAlpha(const int32_t handle, const int32_t alpha) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetAlpha(alpha);
}

void Dnh_Object_SetBlendMode(const int32_t handle, const int32_t mode) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetBlendType(static_cast<BlendMode>(mode));
}

void Dnh_Object_SetZWrite(const int32_t handle, const int32_t enable) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetZWrite(enable != 0);
}

void Dnh_Object_SetZTest(const int32_t handle, const int32_t enable) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetZTest(enable != 0);
}

void Dnh_Object_SetCullingMode(const int32_t handle, const int32_t cullMode) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetCullingMode(toD3DCull(cullMode));
}

void Dnh_Object_SetRenderLayer(const int32_t handle, const int32_t layer, const int32_t subLayer) {
  if (DxScriptRenderObject *obj = getObject(handle)) {
    obj->SetRenderLayer(static_cast<RenderLayer>(layer));
    obj->SetRenderSubLayer(static_cast<u16>(subLayer));
  }
}

void Dnh_Object_SetVisible(const int32_t handle, const int32_t visible) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetVisible(visible != 0);
}

void Dnh_Object_SetRelativeObject(const int32_t handle, const int32_t relativeHandle) {
  DxScriptRenderObject *obj = getObject(handle);
  if (!obj) return;
  obj->SetRelativeObject(ScriptObjectRegistry::instance().getWeak(relativeHandle));
}

void Dnh_Object_ResetRelativeObject(const int32_t handle) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetRelativeObject(Weak<DxScriptRenderObject>());
}

void Dnh_Object_SetShader(const int32_t handle, const char *pathUtf8) {
  DxScriptRenderObject *obj = getObject(handle);
  if (!obj || !pathUtf8) return;

  // "builtin:<name>" picks one of the engine's own shaders (e.g. "builtin:unlit3d") instead of a file
  constexpr std::string_view builtinPrefix = "builtin:";
  const std::string_view path{pathUtf8};
  const Rc<Program> shader = path.starts_with(builtinPrefix)
                               ? ShaderManager::instance().builtin(String{path.substr(builtinPrefix.size())})
                               : ShaderManager::instance().createFromFile(pathUtf8);
  if (shader && shader->state() != AssetState::Error) obj->SetShader(shader);
}

void Dnh_Object_ResetShader(const int32_t handle) {
  if (DxScriptRenderObject *obj = getObject(handle)) obj->SetShader(nullptr);
}

//****************************************************************************
// Tier 2: DxScriptPrimitiveObject-generic
//****************************************************************************
void Dnh_Object_SetTexture(const int32_t handle, const char *pathUtf8) {
  DxScriptPrimitiveObject *obj = getPrimitive(handle);
  if (!obj || !pathUtf8) return;

  // Names starting with "__" are render-target textures (the reserved targets), not files.
  const bool isRenderTarget = std::string_view{pathUtf8}.starts_with("__");
  const Rc<Texture> texture = isRenderTarget ? TextureManager::instance().createRenderTarget(pathUtf8)
                                             : TextureManager::instance().createFromFile(pathUtf8, true);
  if (texture && texture->state() != AssetState::Error) obj->SetTexture(texture);
}

//****************************************************************************
// Tier 3: Sprite2D
//****************************************************************************
int32_t Dnh_Sprite2D_Create() {
  auto obj = std::make_shared<DxScriptSpriteObject2D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

void Dnh_Sprite2D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(irect{static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)});
    }
  }
}

void Dnh_Sprite2D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite2D_SetDestCenter(const int32_t handle) {
  if (DxScriptSpriteObject2D *sprite = getSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationCenter();
  }
}

//****************************************************************************
// Tier 3: Sprite3D
//****************************************************************************
int32_t Dnh_Sprite3D_Create() {
  auto obj = std::make_shared<DxScriptSpriteObject3D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

void Dnh_Sprite3D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(irect{static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)});
    }
  }
}

void Dnh_Sprite3D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite3D_SetSourceDestRect(
  const int32_t handle, const float x, const float y, const float w, const float h
) {
  if (DxScriptSpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->sourceDestRect(rect{x, y, w, h});
  }
}

void Dnh_Sprite3D_SetBillboard(const int32_t handle, const int32_t enable) {
  if (DxScriptSpriteObject3D *sprite = getSprite3D(handle)) {
    if (Sprite3D *ptr = sprite->GetSpritePointer()) ptr->billboardMode(enable != 0);
  }
}

//****************************************************************************
// Tier 3: Primitive2D/3D
//****************************************************************************
int32_t Dnh_Primitive2D_Create() {
  auto obj = std::make_shared<DxScriptPrimitiveObject2D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

int32_t Dnh_Primitive3D_Create() {
  auto obj = std::make_shared<DxScriptPrimitiveObject3D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

void Dnh_Primitive_SetPrimitiveType(const int32_t handle, const int32_t primitiveType) {
  if (DxScriptPrimitiveObject *obj = getPrimitive(handle)) obj->SetPrimitiveType(toD3DPrimitiveType(primitiveType));
}

void Dnh_Primitive_SetVertexCount(const int32_t handle, const int32_t count) {
  if (DxScriptPrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexCount(static_cast<size_t>(count));
}

void Dnh_Primitive_SetVertexPosition(
  const int32_t handle, const int32_t index, const float x, const float y, const float z
) {
  if (DxScriptPrimitiveObject *obj = getPrimitive(handle)) {
    obj->SetVertexPosition(static_cast<size_t>(index), x, y, z);
  }
}

void Dnh_Primitive_SetVertexUV(const int32_t handle, const int32_t index, const float u, const float v) {
  if (DxScriptPrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexUV(static_cast<size_t>(index), u, v);
}

void Dnh_Primitive_SetVertexColor(
  const int32_t handle, const int32_t index, const int32_t r, const int32_t g, const int32_t b
) {
  if (DxScriptPrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexColor(static_cast<size_t>(index), r, g, b);
}

void Dnh_Primitive_SetVertexAlpha(const int32_t handle, const int32_t index, const int32_t alpha) {
  if (DxScriptPrimitiveObject *obj = getPrimitive(handle)) obj->SetVertexAlpha(static_cast<size_t>(index), alpha);
}

//****************************************************************************
// Tier 3: SpriteList2D
//****************************************************************************
int32_t Dnh_SpriteList2D_Create() {
  auto obj = std::make_shared<DxScriptSpriteListObject2D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

void Dnh_SpriteList2D_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) {
      ptr->sourceRect(irect{static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)});
    }
  }
}

void Dnh_SpriteList2D_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

void Dnh_SpriteList2D_SetDestCenter(const int32_t handle) {
  if (DxScriptSpriteListObject2D *obj = getSpriteList2D(handle)) {
    if (SpriteList2D *ptr = obj->GetSpritePointer()) ptr->destinationCenter();
  }
}

void Dnh_SpriteList2D_AddVertex(const int32_t handle) {
  if (DxScriptSpriteListObject2D *obj = getSpriteList2D(handle)) obj->AddVertex();
}

void Dnh_SpriteList2D_CloseVertex(const int32_t handle) {
  if (DxScriptSpriteListObject2D *obj = getSpriteList2D(handle)) obj->CloseVertex();
}

void Dnh_SpriteList2D_ClearVertexCount(const int32_t handle) {
  if (DxScriptSpriteListObject2D *obj = getSpriteList2D(handle)) obj->ClearVertexCount();
}

//****************************************************************************
// Tier 3: ParticleList2D/3D
//****************************************************************************
int32_t Dnh_ParticleList2D_Create() {
  auto obj = std::make_shared<DxScriptParticleListObject2D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

int32_t Dnh_ParticleList3D_Create() {
  auto obj = std::make_shared<DxScriptParticleListObject3D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

void Dnh_ParticleList_SetSourceRect(
  const int32_t handle, const int32_t is3D, const float x, const float y, const float w, const float h
) {
  const irect r{static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)};
  if (is3D) {
    if (DxScriptParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->sourceRect(r);
    }
  } else {
    if (DxScriptParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->sourceRect(r);
    }
  }
}

void Dnh_ParticleList_SetDestRect(
  const int32_t handle, const int32_t is3D, const float x, const float y, const float w, const float h
) {
  const rect r{x, y, w, h};
  if (is3D) {
    if (DxScriptParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->destinationRect(r);
    }
  } else {
    if (DxScriptParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->destinationRect(r);
    }
  }
}

void Dnh_ParticleList_ClearInstance(const int32_t handle, const int32_t is3D) {
  if (is3D) {
    if (DxScriptParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->clearInstances();
    }
  } else {
    if (DxScriptParticleListObject2D *obj = getParticleList2D(handle)) {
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
    if (DxScriptParticleListObject3D *obj = getParticleList3D(handle)) {
      if (ParticleList3D *ptr = obj->GetParticlePointer()) ptr->addInstance(instance);
    }
  } else {
    if (DxScriptParticleListObject2D *obj = getParticleList2D(handle)) {
      if (ParticleList2D *ptr = obj->GetParticlePointer()) ptr->addInstance(instance);
    }
  }
}

//****************************************************************************
// Tier 3: Mesh
//****************************************************************************
int32_t Dnh_Mesh_Create() {
  auto obj = std::make_shared<DxScriptMeshObject>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

int32_t Dnh_Mesh_Load(const int32_t handle, const char *pathUtf8) {
  DxScriptMeshObject *obj = getMesh(handle);
  if (!obj || !pathUtf8) return 0;

  const Rc<Mesh> mesh = MeshManager::instance().createFromFile(pathUtf8);
  const bool ok = mesh && mesh->state() != AssetState::Error;
  if (ok) obj->SetMesh(mesh);
  return ok ? 1 : 0;
}

//****************************************************************************
// Tier 3: Trajectory3D
//****************************************************************************
int32_t Dnh_Trajectory3D_Create() {
  auto obj = std::make_shared<DxScriptTrajectoryObject3D>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

void Dnh_Trajectory3D_SetInitialLine(
  const int32_t handle, const float x1, const float y1, const float z1, const float x2, const float y2,
  const float z2
) {
  if (DxScriptTrajectoryObject3D *obj = getTrajectory3D(handle)) {
    obj->SetInitialLine(vec3(x1, y1, z1), vec3(x2, y2, z2));
  }
}

void Dnh_Trajectory3D_SetAlphaVariation(const int32_t handle, const float variation) {
  if (DxScriptTrajectoryObject3D *obj = getTrajectory3D(handle)) obj->SetAlphaVariation(variation);
}

void Dnh_Trajectory3D_SetComplementCount(const int32_t handle, const int32_t count) {
  if (DxScriptTrajectoryObject3D *obj = getTrajectory3D(handle)) obj->SetComplementCount(count);
}

//****************************************************************************
// Tier 3: Text
//****************************************************************************
int32_t Dnh_Text_Create() {
  auto obj = std::make_shared<DxScriptTextObject>();
  return ScriptObjectRegistry::instance().add(MOVE(obj));
}

void Dnh_Text_SetText(const int32_t handle, const char *textUtf8) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetText(textUtf8 ? String{textUtf8} : String{});
}

void Dnh_Text_SetFontSize(const int32_t handle, const int32_t size) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFontSize(size);
}

void Dnh_Text_SetFontBold(const int32_t handle, const int32_t bold) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFontWeight(bold ? 700 : 400);
}

void Dnh_Text_SetFontItalic(const int32_t handle, const int32_t italic) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFontItalic(italic != 0);
}

void Dnh_Text_SetFontUnderline(const int32_t handle, const int32_t underline) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFontUnderLine(underline != 0);
}

void Dnh_Text_SetFontColorTop(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFontColorTop(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
}

void Dnh_Text_SetFontColorBottom(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (DxScriptTextObject *obj = getText(handle)) {
    obj->SetFontColorBottom(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
  }
}

void Dnh_Text_SetFontBorderWidth(const int32_t handle, const int32_t width) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFontBorderWidth(width);
}

void Dnh_Text_SetFontBorderType(const int32_t handle, const int32_t type) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFontBorderType(static_cast<TextBorderType>(type));
}

void Dnh_Text_SetFontBorderColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (DxScriptTextObject *obj = getText(handle)) {
    obj->SetFontBorderColor(static_cast<byte>(r), static_cast<byte>(g), static_cast<byte>(b));
  }
}

void Dnh_Text_SetMaxWidth(const int32_t handle, const int32_t width) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetMaxWidth(width);
}

void Dnh_Text_SetMaxHeight(const int32_t handle, const int32_t height) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetMaxHeight(height);
}

void Dnh_Text_SetLinePitch(const int32_t handle, const float pitch) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetLinePitch(pitch);
}

void Dnh_Text_SetSidePitch(const int32_t handle, const float pitch) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetSidePitch(pitch);
}

void Dnh_Text_SetFixedWidth(const int32_t handle, const float width) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetFixedWidth(width);
}

void Dnh_Text_SetHorizontalAlignment(const int32_t handle, const int32_t alignment) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetHorizontalAlignment(static_cast<TextAlignment>(alignment));
}

void Dnh_Text_SetVerticalAlignment(const int32_t handle, const int32_t alignment) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetVerticalAlignment(static_cast<TextAlignment>(alignment));
}

void Dnh_Text_SetPermitCamera(const int32_t handle, const int32_t permit) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetPermitCamera(permit != 0);
}

void Dnh_Text_SetSyntacticAnalysis(const int32_t handle, const int32_t enable) {
  if (DxScriptTextObject *obj = getText(handle)) obj->SetSyntacticAnalysis(enable != 0);
}

void Dnh_Text_SetVertexColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b, const int32_t a) {
  if (DxScriptTextObject *obj = getText(handle)) {
    const D3DCOLOR color = (static_cast<D3DCOLOR>(a) << 24) | (static_cast<D3DCOLOR>(r) << 16) |
                           (static_cast<D3DCOLOR>(g) << 8) | static_cast<D3DCOLOR>(b);
    obj->SetVertexColor(color);
  }
}

int32_t Dnh_Text_GetTotalWidth(const int32_t handle) {
  DxScriptTextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTotalWidth()) : 0;
}

int32_t Dnh_Text_GetTotalHeight(const int32_t handle) {
  DxScriptTextObject *obj = getText(handle);
  return obj ? static_cast<int32_t>(obj->GetTotalHeight()) : 0;
}

//****************************************************************************
// Render-to-texture and hidden sub-layers
//****************************************************************************
void Dnh_RenderToTexture(
  const char *target, const int32_t layer, const int32_t subMin, const int32_t subMax, const int32_t clear
) {
  if (!target) return;

  const Rc<Texture> texture = TextureManager::instance().createRenderTarget(target);
  if (!texture || texture->state() != AssetState::Ready) return;

  FrameRenderer::instance().requestTexturePass(
    texture, static_cast<RenderLayer>(std::clamp(layer, 0, 2)), static_cast<size_t>(std::max(0, subMin)),
    static_cast<size_t>(std::max(0, subMax)), clear != 0
  );
}

void Dnh_RenderObjectToTexture(const char *target, const int32_t objectHandle, const int32_t clear) {
  DxScriptRenderObject *obj = getObject(objectHandle);
  if (!target || !obj) return;

  const Rc<Texture> texture = TextureManager::instance().createRenderTarget(target);
  if (!texture || texture->state() != AssetState::Ready) return;

  FrameRenderer::instance().requestObjectPass(texture, obj->GetOwnedRenderObject(), clear != 0);
}

void Dnh_SetSubLayerVisible(const int32_t layer, const int32_t subMin, const int32_t subMax, const int32_t visible) {
  RenderLayerStack &layers = FrameRenderer::instance().layers();
  const auto renderLayer = static_cast<RenderLayer>(std::clamp(layer, 0, 2));

  for (int32_t i = std::max(0, subMin); i <= subMax && i < 4096; ++i) {
    layers.subLayer(renderLayer, static_cast<size_t>(i)).visible = visible != 0;
  }
}

void Dnh_ClearSubLayerVisibility() {
  RenderLayerStack &layers = FrameRenderer::instance().layers();
  for (const RenderLayer layer : {RenderLayer::Background, RenderLayer::World, RenderLayer::Stage}) {
    for (SubLayer &sub : layers.sublayers(layer)) sub.visible = true;
  }
}

void Dnh_Primitive_SetVertexUVT(const int32_t handle, const int32_t index, const float u, const float v) {
  DxScriptPrimitiveObject *obj = getPrimitive(handle);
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
  WorldCamera *camera = Graphics::instance().camera().get();
  camera->focusPosition(vec3{focusX, focusY, focusZ});
  camera->radius(radius);
  camera->elevation(Math::Rad{Math::Deg{elevationDegrees}});
  camera->azimuth(Math::Rad{Math::Deg{azimuthDegrees}});
}

void Dnh_Fog_Set(
  const int32_t enable, const float start, const float end, const int32_t red, const int32_t green, const int32_t blue
) {
  FogData &fog = Graphics::instance().fogState();
  fog.mode = enable ? FogMode::Linear : FogMode::None;
  fog.start = start;
  fog.end = end;
  fog.color = vec4{static_cast<float>(red) / 255.f, static_cast<float>(green) / 255.f, static_cast<float>(blue) / 255.f, 1.f};
}

void Dnh_ResetCameraAndFog() {
  WorldCamera *camera = Graphics::instance().camera().get();
  camera->reset();
  camera->focusPosition(vec3{0.f});
  camera->radius(500.f);

  FogData &fog = Graphics::instance().fogState();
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
