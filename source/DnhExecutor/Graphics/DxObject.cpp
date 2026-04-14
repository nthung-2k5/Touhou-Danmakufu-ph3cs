
#include "../Input/ReplayInputManager.hpp"
#include "DxScript.hpp"
#include "DxUtility.hpp"
#include "Graphics.hpp"
#include "MetasequoiaMesh.hpp"

using namespace gstd;
using namespace danmakufu;

//****************************************************************************
// DxScriptObjectBase
//****************************************************************************
DxScriptObjectBase::DxScriptObjectBase() {
  manager_ = nullptr;

  idObject_ = DxScript::ID_INVALID;
  idScript_ = ScriptClientBase::ID_SCRIPT_FREE;
  typeObject_ = TypeObject::Base;

  bDelete_ = false;
  bActive_ = false;
  bVisible_ = true;
  priRender_ = 50;

  frameExist_ = 0;
}

DxScriptObjectBase::~DxScriptObjectBase() {
  // if (manager_ != nullptr && idObject_ != DxScript::ID_INVALID)
  //	manager_->listUnusedIndex_.push_back(idObject_);
}

void DxScriptObjectBase::Clone(DxScriptObjectBase *src) {
  idScript_ = src->idScript_;

  bActive_ = src->bActive_;
  bVisible_ = src->bVisible_;
  priRender_ = src->priRender_;
  frameExist_ = src->frameExist_;

  mapObjectValue_ = src->mapObjectValue_;
  mapObjectValueI_ = src->mapObjectValueI_;
}

void DxScriptObjectBase::SetRenderPriority(double pri) {
  priRender_ = pri * (manager_->GetRenderBucketCapacity() - 1U);
}

double DxScriptObjectBase::GetRenderPriority() {
  return (double)priRender_ / (manager_->GetRenderBucketCapacity() - 1U);
}

//****************************************************************************
// DxScriptRenderObject
//****************************************************************************
DxScriptRenderObject::DxScriptRenderObject() {
  bZWrite_ = false;
  bZTest_ = false;
  bFogEnable_ = false;
  typeBlend_ = MODE_BLEND_ALPHA;
  modeCulling_ = D3DCULL_NONE;
  position_ = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
  angle_ = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
  scale_ = D3DXVECTOR3(1.0f, 1.0f, 1.0f);

  color_ = 0xffffffff;

  filterMin_ = D3DTEXF_LINEAR;
  filterMag_ = D3DTEXF_LINEAR;
  filterMip_ = D3DTEXF_NONE;
  bVertexShaderMode_ = false;
  bEnableMatrix_ = true;
}

void DxScriptRenderObject::Clone(DxScriptObjectBase *_src) {
  DxScriptObjectBase::Clone(_src);

  auto src = (DxScriptRenderObject *)_src;

  bZWrite_ = src->bZWrite_;
  bZTest_ = src->bZTest_;
  bFogEnable_ = src->bFogEnable_;
  modeCulling_ = src->modeCulling_;

  position_ = src->position_;
  angle_ = src->angle_;
  scale_ = src->scale_;
  typeBlend_ = src->typeBlend_;
  color_ = src->color_;

  filterMin_ = src->filterMin_;
  filterMag_ = src->filterMag_;
  filterMip_ = src->filterMip_;
  bVertexShaderMode_ = src->bVertexShaderMode_;
  bEnableMatrix_ = src->bEnableMatrix_;

  objRelative_ = src->objRelative_;
}

//****************************************************************************
// DxScriptShaderObject
//****************************************************************************
DxScriptShaderObject::DxScriptShaderObject() { typeObject_ = TypeObject::Shader; }

void DxScriptShaderObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptShaderObject *)_src;

  shader_ = nullptr;
  if (src->shader_) {
    ShaderManager *manager = ShaderManager::GetBase();
    shader_ = manager->CreateFromData(src->shader_->GetData());
  }
}

//****************************************************************************
// DxScriptPrimitiveObject
//****************************************************************************
DxScriptPrimitiveObject::DxScriptPrimitiveObject() {
  angX_ = D3DXVECTOR2(1, 0);
  angY_ = D3DXVECTOR2(1, 0);
  angZ_ = D3DXVECTOR2(1, 0);
}

void DxScriptPrimitiveObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptPrimitiveObject *)_src;

  objRender_->Copy(src->objRender_.get());
  angX_ = src->angX_;
  angY_ = src->angY_;
  angZ_ = src->angZ_;
}

void DxScriptPrimitiveObject::SetAngleX(float x) {
  x = gstd::Math::DegreeToRadian(x);
  if (angle_.x != x) {
    angle_.x = x;
    angX_ = D3DXVECTOR2(cosf(-x), sinf(-x));
  }
}

void DxScriptPrimitiveObject::SetAngleY(float y) {
  y = gstd::Math::DegreeToRadian(y);
  if (angle_.y != y) {
    angle_.y = y;
    angY_ = D3DXVECTOR2(cosf(-y), sinf(-y));
  }
}

void DxScriptPrimitiveObject::SetAngleZ(float z) {
  z = gstd::Math::DegreeToRadian(z);
  if (angle_.z != z) {
    angle_.z = z;
    angZ_ = D3DXVECTOR2(cosf(-z), sinf(-z));
  }
}

//****************************************************************************
// DxScriptPrimitiveObject2D
//****************************************************************************
DxScriptPrimitiveObject2D::DxScriptPrimitiveObject2D() {
  typeObject_ = TypeObject::Primitive2D;
  objRender_ = make_shared<RenderObject2D>();
  objRender_->SetDxObjectReference(this);

  bZWrite_ = false;
  bZTest_ = false;
}

void DxScriptPrimitiveObject2D::Render() {
  if (RenderObject2D *obj = GetRenderObject()) {
    Graphics *graphics = Graphics::GetBase();
    DWORD bEnableFog = FALSE;
    graphics->GetDevice()->GetRenderState(D3DRS_FOGENABLE, &bEnableFog);
    if (bEnableFog) graphics->fogMode(false);

    SetRenderState();
    obj->Render(angX_, angY_, angZ_);

    if (bEnableFog) graphics->fogMode(true);
  }
}

void DxScriptPrimitiveObject2D::SetRenderState() {
  Graphics *graphics = Graphics::GetBase();
  RenderObject2D *obj = GetRenderObject();
  obj->SetPosition(position_);
  obj->SetAngle(angle_);
  obj->SetScale(scale_);
  graphics->isLightingEnabled(false);
  graphics->depthWriting(false);
  graphics->depthTesting(false);
  graphics->blendMode(typeBlend_);
  graphics->cullingMode(modeCulling_);
  graphics->SetTextureFilter(filterMin_, filterMag_, filterMip_);
  obj->SetVertexShaderRendering(bVertexShaderMode_);
  obj->SetDisableMatrixTransformation(!bEnableMatrix_);
}

void DxScriptPrimitiveObject2D::SetColor(int r, int g, int b) {
  RenderObject2D *obj = GetRenderObject();
  __m128i c = Vectorize::Set(color_ >> 24, r, g, b);
  color_ = ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPacked(c));
  obj->SetColorRGB(color_);
}

void DxScriptPrimitiveObject2D::SetAlpha(int alpha) {
  RenderObject2D *obj = GetRenderObject();
  ColorAccess::ClampColor(alpha);
  obj->alpha(alpha);
  color_ = (color_ & 0x00ffffff) | ((byte)alpha << 24);
}

bool DxScriptPrimitiveObject2D::IsValidVertexIndex(size_t index) {
  return index >= 0 && index < GetRenderObject()->GetVertexCount();
}

void DxScriptPrimitiveObject2D::SetVertexPosition(size_t index, float x, float y, float z) {
  RenderObject2D *obj = GetRenderObject();
  obj->vertexPosition(index, x, y, z);
}

void DxScriptPrimitiveObject2D::SetVertexUV(size_t index, float u, float v) {
  RenderObject2D *obj = GetRenderObject();
  obj->vertexUV(index, u, v);
}

void DxScriptPrimitiveObject2D::SetVertexAlpha(size_t index, int alpha) {
  RenderObject2D *obj = GetRenderObject();
  ColorAccess::ClampColor(alpha);
  obj->vertexAlpha(index, alpha);
}

void DxScriptPrimitiveObject2D::SetVertexColor(size_t index, int r, int g, int b) {
  RenderObject2D *obj = GetRenderObject();
  __m128i c = Vectorize::Set(0, r, g, b);
  obj->SetVertexColorRGB(index, ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPackedM(c)));
}

D3DCOLOR DxScriptPrimitiveObject2D::GetVertexColor(size_t index) {
  RenderObject2D *obj = GetRenderObject();
  return obj->vertexColor(index);
}

D3DXVECTOR3 DxScriptPrimitiveObject2D::GetVertexPosition(size_t index) {
  D3DXVECTOR3 res(0, 0, 0);
  if (!IsValidVertexIndex(index)) return res;
  RenderObject2D *obj = GetRenderObject();
  VERTEX_TLX *vert = obj->vertex(index);

  constexpr float bias = 0.5f;
  res.x = vert->position.x + bias;
  res.y = vert->position.y + bias;
  res.z = 0;

  return res;
}

void DxScriptPrimitiveObject2D::SetPermitCamera(bool bPermit) {
  RenderObject2D *obj = GetRenderObject();
  obj->isAffectedByCamera(bPermit);
}

//****************************************************************************
// DxScriptSpriteObject2D
//****************************************************************************
DxScriptSpriteObject2D::DxScriptSpriteObject2D() {
  typeObject_ = TypeObject::Sprite2D;
  objRender_ = make_shared<Sprite2D>();
  objRender_->SetDxObjectReference(this);
}

//****************************************************************************
// DxScriptSpriteListObject2D
//****************************************************************************
DxScriptSpriteListObject2D::DxScriptSpriteListObject2D() {
  typeObject_ = TypeObject::SpriteList2D;
  objRender_ = make_shared<SpriteList2D>();
  objRender_->SetDxObjectReference(this);
}

void DxScriptSpriteListObject2D::CleanUp() { GetSpritePointer()->CleanUp(); }

void DxScriptSpriteListObject2D::SetColor(int r, int g, int b) {
  D3DCOLOR color = GetSpritePointer()->GetColor();

  __m128i c = Vectorize::Set(color_ >> 24, r, g, b);
  color_ = ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPacked(c));

  GetSpritePointer()->SetColor(color_);
}

void DxScriptSpriteListObject2D::SetAlpha(int alpha) {
  D3DCOLOR color = GetSpritePointer()->GetColor();
  ColorAccess::ClampColor(alpha);
  color_ = (color & 0x00ffffff) | ((byte)alpha << 24);

  GetSpritePointer()->SetColor(color_);
}

void DxScriptSpriteListObject2D::AddVertex() {
  SpriteList2D *obj = GetSpritePointer();
  obj->SetPosition(position_);
  obj->SetAngle(angle_);
  obj->SetScale(scale_);
  obj->AddVertex(angX_, angY_, angZ_);
}

void DxScriptSpriteListObject2D::CloseVertex() {
  SpriteList2D *obj = GetSpritePointer();
  obj->CloseVertex();

  position_ = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
  angle_ = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
  scale_ = D3DXVECTOR3(1.0f, 1.0f, 1.0f);

  angX_ = D3DXVECTOR2(1, 0);
  angY_ = D3DXVECTOR2(1, 0);
  angZ_ = D3DXVECTOR2(1, 0);
}

//****************************************************************************
// DxScriptPrimitiveObject3D
//****************************************************************************
DxScriptPrimitiveObject3D::DxScriptPrimitiveObject3D() {
  typeObject_ = TypeObject::Primitive3D;
  objRender_ = make_shared<RenderObject3D>();
  objRender_->SetDxObjectReference(this);
  bZWrite_ = false;
  bZTest_ = true;
  bFogEnable_ = true;
}

void DxScriptPrimitiveObject3D::Render() {
  if (RenderObject3D *obj = GetRenderObject()) {
    Graphics *graphics = Graphics::GetBase();
    bool bEnvFogEnable = graphics->isFogEnabled();
    SetRenderState();
    // obj->Render();
    obj->Render(angX_, angY_, angZ_);

    if (bEnvFogEnable) graphics->fogMode(true);
  }
}

void DxScriptPrimitiveObject3D::SetRenderState() {
  if (DxScriptMeshObject *objMesh = dynamic_cast<DxScriptMeshObject *>(objRelative_.get())) {
    objRelative_->SetRenderState();

    int frameAnime = objMesh->GetAnimeFrame();
    const String &nameAnime = objMesh->GetAnimeName();
    shared_ptr<DxMesh> mesh = objMesh->GetMesh();
    shared_ptr<D3DXMATRIX> mat = make_shared<D3DXMATRIX>();
    *mat = mesh->GetAnimationMatrix(nameAnime, frameAnime);
    objRender_->SetRelativeMatrix(mat);
  }

  Graphics *graphics = Graphics::GetBase();
  RenderObject3D *obj = GetRenderObject();

  bool bEnvFogEnable = graphics->isFogEnabled();
  if (bEnvFogEnable) graphics->fogMode(bFogEnable_);

  obj->SetPosition(position_);
  obj->SetAngle(angle_);
  obj->SetScale(scale_);
  obj->GetLighting()->apply();
  graphics->depthWriting(bZWrite_);
  graphics->depthTesting(bZTest_);
  graphics->blendMode(typeBlend_);
  graphics->cullingMode(modeCulling_);
  graphics->SetTextureFilter(filterMin_, filterMag_, filterMip_);
  obj->SetVertexShaderRendering(bVertexShaderMode_);
  obj->SetDisableMatrixTransformation(!bEnableMatrix_);
}

void DxScriptPrimitiveObject3D::SetColor(int r, int g, int b) {
  RenderObject3D *obj = GetRenderObject();
  __m128i c = Vectorize::Set(color_ >> 24, r, g, b);
  color_ = ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPacked(c));
  obj->SetColorRGB(color_);
}

void DxScriptPrimitiveObject3D::SetAlpha(int alpha) {
  RenderObject3D *obj = GetRenderObject();
  ColorAccess::ClampColor(alpha);
  obj->SetAlpha(alpha);
  color_ = (color_ & 0x00ffffff) | ((byte)alpha << 24);
}

bool DxScriptPrimitiveObject3D::IsValidVertexIndex(size_t index) {
  return index >= 0 && index < GetRenderObject()->GetVertexCount();
}

void DxScriptPrimitiveObject3D::SetVertexPosition(size_t index, float x, float y, float z) {
  RenderObject3D *obj = GetRenderObject();
  obj->SetVertexPosition(index, x, y, z);
}

void DxScriptPrimitiveObject3D::SetVertexUV(size_t index, float u, float v) {
  RenderObject3D *obj = GetRenderObject();
  obj->SetVertexUV(index, u, v);
}

void DxScriptPrimitiveObject3D::SetVertexAlpha(size_t index, int alpha) {
  RenderObject3D *obj = GetRenderObject();
  ColorAccess::ClampColor(alpha);
  obj->SetVertexAlpha(index, alpha);
}

void DxScriptPrimitiveObject3D::SetVertexColor(size_t index, int r, int g, int b) {
  if (!IsValidVertexIndex(index)) return;
  RenderObject3D *obj = GetRenderObject();
  __m128i c = Vectorize::Set(0, r, g, b);
  obj->SetVertexColorRGB(index, ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPackedM(c)));
}

D3DCOLOR DxScriptPrimitiveObject3D::GetVertexColor(size_t index) {
  RenderObject3D *obj = GetRenderObject();
  return obj->GetVertexColor(index);
}

D3DXVECTOR3 DxScriptPrimitiveObject3D::GetVertexPosition(size_t index) {
  D3DXVECTOR3 res(0, 0, 0);
  if (!IsValidVertexIndex(index)) return res;
  RenderObject3D *obj = GetRenderObject();
  VERTEX_LX *vert = obj->GetVertex(index);

  res.x = vert->position.x;
  res.y = vert->position.y;
  res.z = vert->position.z;

  return res;
}

//****************************************************************************
// DxScriptSpriteObject3D
//****************************************************************************
DxScriptSpriteObject3D::DxScriptSpriteObject3D() {
  typeObject_ = TypeObject::Sprite3D;
  objRender_ = make_shared<Sprite3D>();
  objRender_->SetDxObjectReference(this);
}

//****************************************************************************
// DxScriptTrajectoryObject3D
//****************************************************************************
DxScriptTrajectoryObject3D::DxScriptTrajectoryObject3D() {
  typeObject_ = TypeObject::Trajectory3D;
  objRender_ = make_shared<TrajectoryObject3D>();
  color_ = 0xffffffff;
}

void DxScriptTrajectoryObject3D::Work() {
  if (TrajectoryObject3D *obj = GetRenderObject()) {
    if (DxScriptMeshObject *objMesh = dynamic_cast<DxScriptMeshObject *>(objRelative_.get())) {
      objRelative_->SetRenderState();
      int frameAnime = objMesh->GetAnimeFrame();
      const String &nameAnime = objMesh->GetAnimeName();
      shared_ptr<DxMesh> mesh = objMesh->GetMesh();
      D3DXMATRIX matAnime = mesh->GetAnimationMatrix(nameAnime, frameAnime);

      TrajectoryObject3D *objRender = GetRenderObject();
      objRender->AddPoint(matAnime);
    }

    obj->Work();
  }
}

void DxScriptTrajectoryObject3D::Render() {
  if (TrajectoryObject3D *obj = GetRenderObject()) {
    SetRenderState();
    // obj->Render();
    obj->Render(angX_, angY_, angZ_);
  }
}

void DxScriptTrajectoryObject3D::SetRenderState() {
  Graphics *graphics = Graphics::GetBase();
  TrajectoryObject3D *obj = GetRenderObject();
  graphics->isLightingEnabled(false);
  graphics->depthWriting(bZWrite_);
  graphics->depthTesting(bZTest_);
  graphics->blendMode(typeBlend_);
  graphics->cullingMode(modeCulling_);
  graphics->SetTextureFilter(filterMin_, filterMag_, filterMip_);
  obj->SetVertexShaderRendering(bVertexShaderMode_);
  obj->SetDisableMatrixTransformation(!bEnableMatrix_);
}

void DxScriptTrajectoryObject3D::SetColor(int r, int g, int b) {
  Graphics *graphics = Graphics::GetBase();
  TrajectoryObject3D *obj = GetRenderObject();

  __m128i c = Vectorize::Set(color_ >> 24, r, g, b);
  color_ = ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPacked(c));

  obj->SetColor(color_);
}

//****************************************************************************
// DxScriptParticleListObject2D
//****************************************************************************
DxScriptParticleListObject2D::DxScriptParticleListObject2D() {
  typeObject_ = TypeObject::ParticleList2D;
  objRender_ = make_shared<ParticleRenderer2D>();
  objRender_->SetDxObjectReference(this);
}

void DxScriptParticleListObject2D::Render() {
  ParticleRenderer2D *obj = GetParticlePointer();

  // Save fog state
  Graphics *graphics = Graphics::GetBase();
  DWORD bEnableFog = FALSE;
  graphics->GetDevice()->GetRenderState(D3DRS_FOGENABLE, &bEnableFog);
  if (bEnableFog) graphics->fogMode(false);

  SetRenderState();
  obj->Render();

  if (bEnableFog) graphics->fogMode(true);
}

void DxScriptParticleListObject2D::SetRenderState() {
  Graphics *graphics = Graphics::GetBase();
  ParticleRenderer2D *obj = GetParticlePointer();
  obj->SetPosition(position_);
  obj->SetAngle(angle_);
  obj->SetScale(scale_);
  graphics->isLightingEnabled(false);
  graphics->depthWriting(false);
  graphics->depthTesting(false);
  graphics->blendMode(typeBlend_);
  graphics->cullingMode(modeCulling_);
  graphics->SetTextureFilter(filterMin_, filterMag_, filterMip_);
}

void DxScriptParticleListObject2D::CleanUp() { GetParticlePointer()->ClearInstance(); }

//****************************************************************************
// DxScriptParticleListObject3D
//****************************************************************************
DxScriptParticleListObject3D::DxScriptParticleListObject3D() {
  typeObject_ = TypeObject::ParticleList3D;
  objRender_ = make_shared<ParticleRenderer3D>();
  objRender_->SetDxObjectReference(this);
}

void DxScriptParticleListObject3D::Render() {
  ParticleRenderer3D *obj = GetParticlePointer();
  Graphics *graphics = Graphics::GetBase();

  bool bEnvFogEnable = graphics->isFogEnabled();

  SetRenderState();
  obj->Render();

  graphics->fogMode(bEnvFogEnable);
}

void DxScriptParticleListObject3D::SetRenderState() {
  Graphics *graphics = Graphics::GetBase();

  bool bEnvFogEnable = graphics->isFogEnabled();
  if (bEnvFogEnable) graphics->fogMode(bFogEnable_);

  ParticleRenderer3D *obj = GetParticlePointer();
  obj->SetPosition(position_);
  obj->SetAngle(angle_);
  obj->SetScale(scale_);
  // obj->GetLighting()->apply();
  graphics->isLightingEnabled(false);
  graphics->depthWriting(bZWrite_);
  graphics->depthTesting(bZTest_);
  graphics->blendMode(typeBlend_);
  graphics->cullingMode(modeCulling_);
  graphics->SetTextureFilter(filterMin_, filterMag_, filterMip_);
}

void DxScriptParticleListObject3D::CleanUp() { GetParticlePointer()->ClearInstance(); }

//****************************************************************************
// DxScriptMeshObject
//****************************************************************************
DxScriptMeshObject::DxScriptMeshObject() {
  typeObject_ = TypeObject::Mesh;
  bZWrite_ = true;
  bZTest_ = true;
  bFogEnable_ = true;
  time_ = 0;
  anime_ = "";
  color_ = 0xffffffff;
  bCoordinate2D_ = false;

  angX_ = D3DXVECTOR2(1, 0);
  angY_ = D3DXVECTOR2(1, 0);
  angZ_ = D3DXVECTOR2(1, 0);
}

void DxScriptMeshObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptMeshObject *)_src;

  mesh_->Copy(src->mesh_.get());

  time_ = src->time_;
  anime_ = src->anime_;
  bCoordinate2D_ = src->bCoordinate2D_;

  angX_ = src->angX_;
  angY_ = src->angY_;
  angZ_ = src->angZ_;
}

void DxScriptMeshObject::Render() {
  if (mesh_ == nullptr) return;
  Graphics *graphics = Graphics::GetBase();
  bool bEnvFogEnable = graphics->isFogEnabled();

  SetRenderState();
  mesh_->Render(anime_, time_, angX_, angY_, angZ_);

  graphics->fogMode(bEnvFogEnable);
}

void DxScriptMeshObject::SetRenderState() {
  Graphics *graphics = Graphics::GetBase();

  if (graphics->isFogEnabled()) graphics->fogMode(bFogEnable_);

  mesh_->SetPosition(position_);
  mesh_->SetAngle(angle_);
  mesh_->SetScale(scale_);
  mesh_->SetColor(color_);
  mesh_->SetCoordinate2D(bCoordinate2D_);

  mesh_->GetLighting()->Apply();
  graphics->depthWriting(bZWrite_);
  graphics->depthTesting(bZTest_);

  graphics->blendMode(typeBlend_);
  graphics->cullingMode(modeCulling_);

  graphics->SetTextureFilter(filterMin_, filterMag_, filterMip_);
  mesh_->SetVertexShaderRendering(bVertexShaderMode_);
  // mesh_->SetDisableMatrixTransformation(!bEnableMatrix_);
}

void DxScriptMeshObject::SetColor(int r, int g, int b) {
  __m128i c = Vectorize::Set(color_ >> 24, r, g, b);
  color_ = ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPacked(c));
}

void DxScriptMeshObject::SetAlpha(int alpha) {
  ColorAccess::ClampColor(alpha);
  color_ = (color_ & 0x00ffffff) | ((byte)alpha << 24);
}

shared_ptr<Shader> DxScriptMeshObject::GetShader() {
  if (mesh_ == nullptr) return nullptr;
  return mesh_->GetShader();
}

void DxScriptMeshObject::SetShader(shared_ptr<Shader> shader) {
  if (mesh_ == nullptr) return;
  mesh_->SetShader(shader);
}

void DxScriptMeshObject::SetAngleX(float x) {
  x = gstd::Math::DegreeToRadian(x);
  if (angle_.x != x) {
    angle_.x = x;
    angX_ = D3DXVECTOR2(cosf(-x), sinf(-x));
  }
}

void DxScriptMeshObject::SetAngleY(float y) {
  y = gstd::Math::DegreeToRadian(y);
  if (angle_.y != y) {
    angle_.y = y;
    angY_ = D3DXVECTOR2(cosf(-y), sinf(-y));
  }
}

void DxScriptMeshObject::SetAngleZ(float z) {
  z = gstd::Math::DegreeToRadian(z);
  if (angle_.z != z) {
    angle_.z = z;
    angZ_ = D3DXVECTOR2(cosf(-z), sinf(-z));
  }
}

//****************************************************************************
// DxScriptTextObject
//****************************************************************************
DxScriptTextObject::DxScriptTextObject() {
  typeObject_ = TypeObject::Text;
  change_ = CHANGE_ALL;
  bAutoCenter_ = true;
  center_ = D3DXVECTOR2(0, 0);

  angX_ = D3DXVECTOR2(1, 0);
  angY_ = D3DXVECTOR2(1, 0);
  angZ_ = D3DXVECTOR2(1, 0);
}

void DxScriptTextObject::Clone(DxScriptObjectBase *_src) {
  DxScriptRenderObject::Clone(_src);

  auto src = (DxScriptTextObject *)_src;

  change_ = CHANGE_ALL;

  text_.Copy(src->text_);

  textInfo_ = {};
  objRender_ = nullptr;
  _UpdateRenderer();

  center_ = src->center_;
  bAutoCenter_ = src->bAutoCenter_;
  charSet_ = src->charSet_;
  angX_ = src->angX_;
  angY_ = src->angY_;
  angZ_ = src->angZ_;
}

void DxScriptTextObject::Render() {
  // Save fog state, text objects don't fucking get fogged
  Graphics *graphics = Graphics::GetBase();
  DWORD bEnableFog = FALSE;
  graphics->GetDevice()->GetRenderState(D3DRS_FOGENABLE, &bEnableFog);
  if (bEnableFog) graphics->fogMode(false);

  SetRenderState();
  text_.SetPosition(position_.x, position_.y);
  _UpdateRenderer();

  objRender_->SetPosition(position_.x, position_.y);
  objRender_->SetAngle(angle_);
  objRender_->SetScale(scale_);
  objRender_->SetVertexColor(text_.GetVertexColor());
  objRender_->SetTransCenter(center_);
  objRender_->SetAutoCenter(bAutoCenter_);
  objRender_->Render(angX_, angY_, angZ_);

  if (bEnableFog) graphics->fogMode(true);
}

void DxScriptTextObject::SetRenderState() {
  Graphics *graphics = Graphics::GetBase();
  graphics->isLightingEnabled(false);
  graphics->depthWriting(false);
  graphics->depthTesting(false);
  graphics->blendMode(typeBlend_);
  graphics->cullingMode(D3DCULL_NONE);
  graphics->SetTextureFilter(filterMin_, filterMag_, D3DTEXF_NONE);
}

void DxScriptTextObject::_UpdateRenderer() {
  if (change_ & CHANGE_INFO) textInfo_ = text_.CreateTextInfo();
  if (change_ & CHANGE_RENDERER) objRender_ = text_.CreateRenderObject(textInfo_);
  change_ = 0;
}

void DxScriptTextObject::SetCharset(BYTE set) {
  /*
  switch (set) {
  case ANSI_CHARSET:
  case HANGUL_CHARSET:
  case ARABIC_CHARSET:
  case HEBREW_CHARSET:
  case THAI_CHARSET:
  case SHIFTJIS_CHARSET:
          break;
  default:
          set = ANSI_CHARSET;
          break;
  }
  */
  text_.SetFontCharset(set);
  change_ = CHANGE_ALL;
}

void DxScriptTextObject::SetText(const String &text) {
  size_t newHash = std::hash<String>{}(text);
  if (newHash == text_.GetTextHash()) return;

  text_.SetTextHash(newHash);
  text_.SetText(text);

  change_ = CHANGE_ALL;
}

Vec<size_t> DxScriptTextObject::GetTextCountCU() {
  _UpdateRenderer();

  size_t lineCount = textInfo_.GetLineCount();
  Vec<size_t> listCount;

  for (size_t iLine = 0; iLine < lineCount; ++iLine) {
    const DxTextLine &textLine = textInfo_.GetTextLine(iLine);

    size_t count = textLine.GetTextCodeCount();
    listCount.push_back(count);
  }

  return listCount;
}

void DxScriptTextObject::SetAlpha(int alpha) {
  D3DCOLOR color = text_.GetVertexColor();
  ColorAccess::ClampColor(alpha);
  color_ = (color & 0x00ffffff) | ((byte)alpha << 24);
  SetVertexColor(color_);
}

void DxScriptTextObject::SetColor(int r, int g, int b) {
  D3DCOLOR color = text_.GetVertexColor();
  __m128i c = Vectorize::Set(color >> 24, r, g, b);
  color_ = ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPacked(c));
  SetVertexColor(color_);
}

LONG DxScriptTextObject::GetTotalWidth() {
  if (change_ & CHANGE_INFO) {
    textInfo_ = text_.CreateTextInfo();
    change_ &= (~CHANGE_INFO);
  }
  return textInfo_.GetTotalWidth();
}

LONG DxScriptTextObject::GetTotalHeight() {
  if (change_ & CHANGE_INFO) {
    textInfo_ = text_.CreateTextInfo();
    change_ &= (~CHANGE_INFO);
  }
  return textInfo_.GetTotalHeight();
}

void DxScriptTextObject::SetShader(shared_ptr<Shader> shader) {
  text_.SetShader(shader);
  change_ = CHANGE_ALL;
}

void DxScriptTextObject::SetAngleX(float x) {
  x = gstd::Math::DegreeToRadian(x);
  if (angle_.x != x) {
    angle_.x = x;
    angX_ = D3DXVECTOR2(cosf(-x), sinf(-x));
  }
}

void DxScriptTextObject::SetAngleY(float y) {
  y = gstd::Math::DegreeToRadian(y);
  if (angle_.y != y) {
    angle_.y = y;
    angY_ = D3DXVECTOR2(cosf(-y), sinf(-y));
  }
}

void DxScriptTextObject::SetAngleZ(float z) {
  z = gstd::Math::DegreeToRadian(z);
  if (angle_.z != z) {
    angle_.z = z;
    angZ_ = D3DXVECTOR2(cosf(-z), sinf(-z));
  }
}

//****************************************************************************
// DxSoundObject
//****************************************************************************
DxSoundObject::DxSoundObject() { typeObject_ = TypeObject::Sound; }

DxSoundObject::~DxSoundObject() {
  if (player_) player_->Delete();
}

void DxSoundObject::Clone(DxScriptObjectBase *_src) {
  DxScriptObjectBase::Clone(_src);

  auto src = (DxSoundObject *)_src;

  mapCachedPlayers_.clear();
  Load(src->player_->GetSoundSource());

  style_ = src->style_;
}

bool DxSoundObject::Load(const String &path) {
  DirectSoundManager *manager = DirectSoundManager::GetBase();

  shared_ptr<SoundSourceData> newSource = manager->GetSoundSource(path, true);

  return Load(newSource);
}

bool DxSoundObject::Load(shared_ptr<SoundSourceData> source) {
  DirectSoundManager *manager = DirectSoundManager::GetBase();

  bool bFoundCached = false;

  // A very ugly hack
  player_ = nullptr;
  if (source) {
    for (auto itr = mapCachedPlayers_.begin(); itr != mapCachedPlayers_.end();) {
      SoundSourceData *pSource = itr->first;
      weak_ptr<SoundPlayer> pWeakPlayer = itr->second;
      if (pWeakPlayer.expired()) {
        itr = mapCachedPlayers_.erase(itr);
      } else {
        if (pSource == source.get()) {
          player_ = pWeakPlayer.lock();
          bFoundCached = true;
          break;
        }
        ++itr;
      }
    }
  }

  if (player_ == nullptr) player_ = manager->CreatePlayer(source);
  if (player_ && !bFoundCached) mapCachedPlayers_[source.get()] = player_;

  return player_ != nullptr;
}

void DxSoundObject::Play() {
  if (player_) player_->Play();
}

//****************************************************************************
// DxScriptObjectManager
//****************************************************************************
DxScriptObjectManager::FogData DxScriptObjectManager::fogData_ = {false, 0xffffffff, 0, 0};

DxScriptObjectManager::DxScriptObjectManager() {
  SetMaxObject(DEFAULT_CONTAINER_CAPACITY);
  SetRenderBucketCapacity(101);

  totalObjectCreateCount_ = 0U;

  listDeleteObject_.reserve(512U);
}

DxScriptObjectManager::~DxScriptObjectManager() {}

bool DxScriptObjectManager::SetMaxObject(size_t size) {
  /*
  listUnusedIndex_.clear();
  for (size_t iObj = 0U; iObj < obj_.size(); ++iObj) {
          shared_ptr<DxScriptObjectBase> obj = obj_[iObj];
          if (obj == nullptr) listUnusedIndex_.push_back(iObj);
  }
  */
  if (obj_.size() == 131072U) return false;
  size = std::min(size, 131072U);

  for (size_t iObj = obj_.size(); iObj < size; ++iObj)
    listUnusedIndex_.push_back(iObj);
  obj_.resize(size, nullptr);
  return true;
}

void DxScriptObjectManager::SetRenderBucketCapacity(size_t capacity) {
  listObjRender_.resize(capacity);
  listShader_.resize(capacity);
}

int DxScriptObjectManager::AddObject(Rc<DxScriptObjectBase> obj, bool bActivate) {
  int res = DxScript::ID_INVALID;

  auto ExpandContainerCapacity = [&]() -> bool {
    size_t oldSize = obj_.size();
    bool res = SetMaxObject(oldSize * 2U);
    if (res)
      Logger::WriteTop(
        StringUtils::Format("DxScriptObjectManager: Object pool expansion. [%d->%d]", oldSize, obj_.size())
      );
    return res;
  };

  {
    do {
      if (listUnusedIndex_.size() == 0U) {
        if (!ExpandContainerCapacity()) break;
      }
      res = listUnusedIndex_.front();
      listUnusedIndex_.pop_front();
    } while (obj_[res]);

    if (res != DxScript::ID_INVALID) {
      obj_[res] = obj;

      if (bActivate) {
        obj->bActive_ = true;
        listActiveObject_.push_back(obj);
      }
      obj->idObject_ = res;
      obj->manager_ = this;

      ++totalObjectCreateCount_;
    }
  }

  return res;
}

void DxScriptObjectManager::ActivateObject(int id, bool bActivate) {
  DxScriptObjectManager::ActivateObject(GetObject(id), bActivate);
}

void DxScriptObjectManager::ActivateObject(Rc<DxScriptObjectBase> obj, bool bActivate) {
  if (obj == nullptr || obj->IsDeleted()) return;

  if (bActivate && !obj->IsActive()) {
    obj->bActive_ = true;
    listActiveObject_.push_back(obj);
  } else if (!bActivate) {
    obj->bActive_ = false;
  }
}

Vec<int> DxScriptObjectManager::GetValidObjectIdentifier() {
  Vec<int> res;

  for (auto &obj : obj_) {
    if (obj == nullptr) continue;
    res.push_back(obj->idObject_);
  }

  return res;
}

DxScriptObjectBase *DxScriptObjectManager::GetObjectPointer(int id) {
  if (id < 0 || id >= obj_.size()) return nullptr;
  return obj_[id].get();
}

void DxScriptObjectManager::_DeleteObject(int id) {
  if (id < 0 || id >= obj_.size()) return;

  Rc<DxScriptObjectBase> pObj = obj_[id];
  if (pObj == nullptr) return;

  pObj->bDelete_ = true;
  if (pObj->manager_) pObj->manager_->listUnusedIndex_.push_back(id);

  obj_[id] = nullptr;
  pObj->idObject_ = DxScript::ID_INVALID;
}

// DeleteObject marks object for actual deletion at the start of the next frame
void DxScriptObjectManager::DeleteObject(int id) {
  if (id < 0 || id >= obj_.size()) return;
  DeleteObject(obj_[id].get());
}

void DxScriptObjectManager::DeleteObject(Rc<DxScriptObjectBase> obj) { DeleteObject(obj.get()); }

void DxScriptObjectManager::DeleteObject(DxScriptObjectBase *obj) {
  if (obj == nullptr) return;
  obj->bDelete_ = true;
  obj->bActive_ = false;
  listDeleteObject_.push_back(obj->idObject_);
}

void DxScriptObjectManager::ClearObject() {
  std::fill(obj_.begin(), obj_.end(), nullptr);
  listActiveObject_.clear();

  listUnusedIndex_.clear();
  for (size_t iObj = 0; iObj < obj_.size(); ++iObj) {
    listUnusedIndex_.push_back(iObj);
  }
}

void DxScriptObjectManager::DeleteObjectByScriptID(int64_t idScript) {
  if (idScript == ScriptClientBase::ID_SCRIPT_FREE) return;

  for (auto &obj : obj_) {
    if (obj == nullptr || obj->GetScriptID() != idScript) continue;

    DeleteObject(obj);
  }
}

void DxScriptObjectManager::OrphanObjectByScriptID(int64_t idScript) {
  if (idScript == ScriptClientBase::ID_SCRIPT_FREE) return;

  for (auto &obj : obj_) {
    if (obj == nullptr || obj->GetScriptID() != idScript) continue;

    obj->idScript_ = ScriptClientBase::ID_SCRIPT_FREE;
  }
}

Vec<int> DxScriptObjectManager::GetObjectByScriptID(int64_t idScript) {
  Vec<int> res;

  if (idScript == ScriptClientBase::ID_SCRIPT_FREE) return res;

  for (auto &obj : obj_) {
    if (obj == nullptr || obj->GetScriptID() != idScript) continue;

    res.push_back(obj->idObject_);
  }

  return res;
}

shared_ptr<Shader> DxScriptObjectManager::GetShader(int index) {
  if (index < 0 || index >= listShader_.size()) return nullptr;
  shared_ptr<Shader> shader = listShader_[index];
  return shader;
}

void DxScriptObjectManager::WorkObject() {
  // Play cached sounds
  DirectSoundManager *soundManager = DirectSoundManager::GetBase();

  for (auto &[_, player] : mapReservedSound_) {
    player->Play();
  }
  mapReservedSound_.clear();

  for (auto itr = listActiveObject_.begin(); itr != listActiveObject_.end();) {
    DxScriptObjectBase *obj = itr->get();
    if (obj == nullptr || obj->IsDeleted()) {
      itr = listActiveObject_.erase(itr);
      continue;
    }
    obj->Work();
    ++(obj->frameExist_);
    ++itr;
  }
}

void DxScriptObjectManager::RenderObject() {
  PrepareRenderObject();

  Graphics *graphics = Graphics::GetBase();
  graphics->fog(fogData_.enable, fogData_.color, fogData_.start, fogData_.end);

  for (size_t iPri = 0; iPri < listObjRender_.size(); ++iPri) {
    ID3DXEffect *effect = nullptr;

    UINT cPass = 1;
    if (shared_ptr<Shader> shader = listShader_[iPri]) {
      effect = shader->GetEffect();

      if (shader->LoadTechnique()) shader->LoadParameter();
      effect->Begin(&cPass, 0);
    }

    RenderList &renderList = listObjRender_[iPri];

    for (UINT iPass = 0; iPass < cPass; ++iPass) {
      if (effect) effect->BeginPass(iPass);

      for (auto &obj : renderList) {
        obj->Render();
      }

      if (effect) effect->EndPass();
    }
    renderList.Clear();

    if (effect) effect->End();
  }
}

void DxScriptObjectManager::CleanupObject() {
  for (auto &obj : listActiveObject_) {
    if (obj) obj->CleanUp();
  }

  for (int id : listDeleteObject_) {
    _DeleteObject(id);
  }
  listDeleteObject_.clear();
}

void DxScriptObjectManager::RenderList::Add(Rc<DxScriptObjectBase> &ptr) {
  if (size >= list.size())
    list.push_back(ptr);
  else
    list[size++] = ptr;
}

void DxScriptObjectManager::RenderList::Clear() {
  size = 0U;
  std::fill(list.begin(), list.end(), nullptr);
}

void DxScriptObjectManager::PrepareRenderObject() {
  for (auto &obj : listActiveObject_) {
    if (obj == nullptr || obj->IsDeleted()) continue;
    // Some render objects don't use normal rendering, thus sorting isn't required for them
    if (!obj->HasNormalRendering()) continue;
    if (!obj->IsVisible()) continue;

    AddRenderObject(obj);
  }
}

void DxScriptObjectManager::AddRenderObject(Rc<DxScriptObjectBase> obj) {
  size_t renderSize = listObjRender_.size();

  int tPri = obj->priRender_;
  if (tPri < 0)
    tPri = 0;
  else if (tPri > renderSize - 1)
    tPri = renderSize - 1;
  listObjRender_[tPri].Add(obj);
}

void DxScriptObjectManager::ClearRenderObject() {
  for (size_t iPri = 0; iPri < listObjRender_.size(); ++iPri) {
    listObjRender_[iPri].Clear();
  }
}

void DxScriptObjectManager::SetShader(shared_ptr<Shader> shader, int min, int max) {
  for (int iPri = min; iPri <= max; ++iPri) {
    if (iPri < 0 || iPri >= listShader_.size()) continue;
    listShader_[iPri] = shader;
  }
}

void DxScriptObjectManager::ResetShader() { ResetShader(0, listShader_.size()); }

void DxScriptObjectManager::ResetShader(int min, int max) { SetShader(nullptr, min, max); }

void DxScriptObjectManager::ReserveSound(shared_ptr<SoundPlayer> player) {
  const String &path = player->GetPath();
  mapReservedSound_[path] = player;
}

void DxScriptObjectManager::DeleteReservedSound(shared_ptr<SoundPlayer> player) {
  const String &path = player->GetPath();
  mapReservedSound_.erase(path);
}

shared_ptr<SoundPlayer> DxScriptObjectManager::GetReservedSound(shared_ptr<SoundPlayer> player) {
  const String &path = player->GetPath();
  auto itr = mapReservedSound_.find(path);
  if (itr != mapReservedSound_.end()) return itr->second;
  return nullptr;
}

void DxScriptObjectManager::SetFogParam(bool bEnable, D3DCOLOR fogColor, float start, float end) {
  fogData_.enable = bEnable;
  fogData_.color = fogColor;
  fogData_.start = start;
  fogData_.end = end;
}
