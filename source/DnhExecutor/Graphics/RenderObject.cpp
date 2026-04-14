
#include "RenderObject.hpp"

#include "Graphics.hpp"
#include "Shader.hpp"

#include "MetasequoiaMesh.hpp"
// #include "ElfreinaMesh.hpp"

#include "DxScript.hpp"
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>

#include "GLSL.hpp"

using namespace gstd;
using namespace danmakufu;
using namespace Magnum::Math::Literals;

//
// //****************************************************************************
// // DirectionalLightingState
// //****************************************************************************
// void DirectionalLightingState::apply() {
//   IDirect3DDevice9 *device = Graphics::GetBase()->GetDevice();
//   device->SetRenderState(D3DRS_LIGHTING, mEnable);
//   device->SetRenderState(D3DRS_SPECULARENABLE, mEnable ? bSpecularEnable_ : false);
//   device->LightEnable(0, mEnable);
//   if (mEnable) device->SetLight(0, &mLight);
// }
//
// //****************************************************************************
// // RenderObject
// //****************************************************************************
// RenderObject::RenderObject() {
//   bCoordinate2D_ = false;
//   disableMatrixTransform_ = false;
//   bVertexShaderMode_ = false;
//   flgUseVertexBufferMode_ = true;
// }
//
// void RenderObject::Copy(RenderObject *src) {
//   mLight = src->mLight;
//
//   mTexture = src->mTexture;
//   renderTarget_ = src->renderTarget_;
//
//   mPosition = src->mPosition;
//   mAngle = src->mAngle;
//   mScale = src->mScale;
//
//   mRelativeMatrix = nullptr;
//   if (src->mRelativeMatrix) {
//     mRelativeMatrix = shared_ptr<D3DXMATRIX>(new D3DXMATRIX(*src->mRelativeMatrix));
//   }
//
//   mShader = nullptr;
//   if (src->mShader) {
//     ShaderManager *manager = ShaderManager::GetBase();
//     mShader = manager->CreateFromData(src->mShader->GetData());
//   }
//
//   bCoordinate2D_ = src->bCoordinate2D_;
//   disableMatrixTransform_ = src->disableMatrixTransform_;
//   bVertexShaderMode_ = src->bVertexShaderMode_;
//   flgUseVertexBufferMode_ = src->flgUseVertexBufferMode_;
// }
//
// void RenderObject::SetPosition(float x, float y, float z) {
//   mPosition = D3DXVECTOR3(x, y, z);
//   D3DXVec3Scale(&mPosition, &mPosition, Graphics::g_dxCoordsMul_);
// }
//
// void RenderObject::SetX(const float x) { mPosition.x = x * Graphics::g_dxCoordsMul_; }
//
// void RenderObject::SetY(const float y) { mPosition.y = y * Graphics::g_dxCoordsMul_; }
//
// void RenderObject::SetZ(const float z) { mPosition.z = z * Graphics::g_dxCoordsMul_; }
//
// void RenderObject::SetScaleXYZ(float sx, float sy, float sz) {
//   mScale = D3DXVECTOR3(sx, sy, sz);
//   D3DXVec3Scale(&mScale, &mScale, Graphics::g_dxCoordsMul_);
// }
//
// //---------------------------------------------------------------------
//
// D3DXMATRIX RenderObject::CreateWorldMatrix(const D3DXVECTOR3 &position, const D3DXVECTOR3 &scale,
//                                            const D3DXVECTOR2 &angleX, const D3DXVECTOR2 &angleY,
//                                            const D3DXVECTOR2 &angleZ, const D3DXMATRIX *matRelative,
//                                            const bool bCoordinate2D) {
//   D3DXMATRIX mat;
//   D3DXMatrixIdentity(&mat);
//
//   DxMath::ConstructRotationMatrix(&mat, angleX, angleY, angleZ);
//
//   bool bScale = scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f;
//   bool bPos = position.x != 0.0f || position.y != 0.0f || position.z != 0.0f;
//
//   if (bScale || bPos) {
//     if (bScale) {
//       DxMath::MatrixApplyScaling(&mat, scale);
//     }
//     if (bPos) {
//       mat._41 = position.x;
//       mat._42 = position.y;
//       mat._43 = position.z;
//     }
//   }
//   if (matRelative) D3DXMatrixMultiply(&mat, &mat, matRelative);
//
//   if (bCoordinate2D) {
//     Graphics *graphics = Graphics::GetBase();
//     IDirect3DDevice9 *device = graphics->GetDevice();
//
//     D3DVIEWPORT9 viewPort;
//     device->GetViewport(&viewPort);
//     float width = viewPort.Width * 0.5f;
//     float height = viewPort.Height * 0.5f;
//
//     auto &camera = graphics->camera();
//     auto &camera2D = graphics->camera2D();
//     if (camera2D->isEnabled()) {
//       D3DXMATRIX matCamera = camera2D->matrix();
//       mat = mat * matCamera;
//     }
//
//     D3DXMATRIX matTrans;
//     D3DXMatrixTranslation(&matTrans, -width, -height, 0);
//
//     D3DXMATRIX matScale;
//     D3DXMatrixScaling(&matScale, 200.0f, 200.0f, -0.002f);
//
//     const D3DXMATRIX &matInvView = camera->GetViewInverseMatrix();
//     const D3DXMATRIX &matInvProj = camera->GetProjectionInverseMatrix();
//     D3DXMATRIX matInvViewPort;
//     D3DXMatrixIdentity(&matInvViewPort);
//     matInvViewPort._11 = 1.0f / width;
//     matInvViewPort._22 = -1.0f / height;
//     matInvViewPort._41 = -1.0f;
//     matInvViewPort._42 = 1.0f;
//
//     mat = mat * matTrans * matScale * matInvViewPort * matInvProj * matInvView;
//     mat._43 *= -1;
//   }
//
//   return mat;
// }
//
// D3DXMATRIX RenderObject::CreateWorldMatrix(const D3DXVECTOR3 &position, const D3DXVECTOR3 &scale,
//                                            const D3DXVECTOR3 &angle, const D3DXMATRIX *matRelative,
//                                            const bool bCoordinate2D) {
//   D3DXMATRIX mat;
//   D3DXMatrixIdentity(&mat);
//
//   {
//     D3DXMATRIX matSRT;
//     D3DXMatrixIdentity(&matSRT);
//
//     D3DXMatrixRotationYawPitchRoll(&matSRT, angle.y, angle.x, angle.z);
//
//     const bool bScale = scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f;
//     const bool bPos = position.x != 0.0f || position.y != 0.0f || position.z != 0.0f;
//
//     if (bScale) {
//       DxMath::MatrixApplyScaling(&matSRT, scale);
//     }
//     if (bPos) {
//       matSRT._41 = position.x;
//       matSRT._42 = position.y;
//       matSRT._43 = position.z;
//     }
//
//     D3DXMatrixMultiply(&mat, &mat, &matSRT);
//   }
//   if (matRelative) D3DXMatrixMultiply(&mat, &mat, matRelative);
//
//   if (bCoordinate2D) {
//     Graphics *graphics = Graphics::GetBase();
//     IDirect3DDevice9 *device = graphics->GetDevice();
//
//     D3DVIEWPORT9 viewPort;
//     device->GetViewport(&viewPort);
//     float width = viewPort.Width * 0.5f;
//     float height = viewPort.Height * 0.5f;
//
//     auto &camera = graphics->camera();
//     auto &camera2D = graphics->camera2D();
//     if (camera2D->isEnabled()) {
//       D3DXMatrixMultiply(&mat, &mat, &camera2D->matrix());
//     }
//
//     D3DXMATRIX matTrans;
//     D3DXMatrixTranslation(&matTrans, -width, -height, 0);
//
//     D3DXMATRIX matScale;
//     D3DXMatrixScaling(&matScale, 200.0f, 200.0f, -0.002f);
//
//     const D3DXMATRIX &matInvView = camera->GetViewInverseMatrix();
//     const D3DXMATRIX &matInvProj = camera->GetProjectionInverseMatrix();
//     D3DXMATRIX matInvViewPort;
//     D3DXMatrixIdentity(&matInvViewPort);
//     matInvViewPort._11 = 1.0f / width;
//     matInvViewPort._22 = -1.0f / height;
//     matInvViewPort._41 = -1.0f;
//     matInvViewPort._42 = 1.0f;
//
//     mat = mat * matTrans * matScale * matInvViewPort * matInvProj * matInvView;
//     mat._43 *= -1;
//   }
//
//   return mat;
// }
//
// mat4 RenderObject::CreateWorldMatrixSprite3D(const vec3 position, const vec3 scale,
//                                                    const Magnum::Rad angleX, const Magnum::Rad angleY,
//                                                    const Magnum::Rad angleZ, const mat4 *relativeMatrix,
//                                                    const bool billboard) {
//   mat4 mat = glm::yawPitchRoll(*angleY, *angleX, *angleZ);
//
//   if (scale != vec3{1.f}) {
//     mat = glm::scale(mat, scale);
//   }
//
//   if (billboard) {
//     Graphics& graphics = Graphics::instance();
//     mat = graphics.camera()->viewTransposedMatrix() * mat;
//   }
//
//   if (position != vec3{0.f}) {
//     mat = glm::translate(mat4{1.f}, position) * mat;
//   }
//
//   if (relativeMatrix) {
//     if (billboard) {
//       const auto relativePosition = vec3{(*relativeMatrix)[3]}; // Extract translation column
//       mat = glm::translate(mat4{1.f}, relativePosition) * mat;
//     } else {
//       mat = *relativeMatrix * mat;
//     }
//   }
//
//   return mat;
// }
//
// D3DXMATRIX RenderObject::CreateWorldMatrix2D(const D3DXVECTOR3 &position, const D3DXVECTOR3 &scale,
//                                              const D3DXVECTOR2 &angleX, const D3DXVECTOR2 &angleY,
//                                              const D3DXVECTOR2 &angleZ, const D3DXMATRIX *matCamera) {
//   D3DXMATRIX mat;
//   D3DXMatrixIdentity(&mat);
//
//   DxMath::ConstructRotationMatrix(&mat, angleX, angleY, angleZ);
//
//   bool bScale = scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f;
//   bool bPos = position.x != 0.0f || position.y != 0.0f || position.z != 0.0f;
//
//   if (bScale || bPos) {
//     if (bScale) {
//       DxMath::MatrixApplyScaling(&mat, scale);
//     }
//     if (bPos) {
//       mat._41 = position.x;
//       mat._42 = position.y;
//       mat._43 = position.z;
//     }
//   }
//   if (matCamera) D3DXMatrixMultiply(&mat, &mat, matCamera);
//
//   return mat;
// }
//
// D3DXMATRIX RenderObject::CreateWorldMatrixText2D(const D3DXVECTOR2 &centerPosition, const D3DXVECTOR3 &scale,
//                                                  const D3DXVECTOR2 &angleX, const D3DXVECTOR2 &angleY,
//                                                  const D3DXVECTOR2 &angleZ, const D3DXVECTOR2 &objectPosition,
//                                                  const D3DXVECTOR2 &biasPosition, const D3DXMATRIX *matCamera) {
//   D3DXMATRIX mat;
//   D3DXMatrixTranslation(&mat, -centerPosition.x, -centerPosition.y, 0.0f);
//
//   {
//     D3DXMATRIX matSRT;
//     D3DXMatrixIdentity(&matSRT);
//
//     DxMath::ConstructRotationMatrix(&matSRT, angleX, angleY, angleZ);
//
//     if (scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f) {
//       DxMath::MatrixApplyScaling(&matSRT, scale);
//     }
//     if (objectPosition.x != 0.0f || objectPosition.y != 0.0f) {
//       matSRT._41 = objectPosition.x;
//       matSRT._42 = objectPosition.y;
//       matSRT._43 = 0.0f;
//     }
//
//     D3DXMatrixMultiply(&matSRT, &mat, &matSRT);
//     D3DXMatrixTranslation(&mat, centerPosition.x + biasPosition.x, centerPosition.y + biasPosition.y, 0.0f);
//     D3DXMatrixMultiply(&mat, &matSRT, &mat);
//   }
//   if (matCamera) D3DXMatrixMultiply(&mat, &mat, matCamera);
//
//   return mat;
// }
//
// //---------------------------------------------------------------------
//
// void RenderObject::SetCoordinate2dDeviceMatrix() {
//   Graphics *graphics = Graphics::GetBase();
//   IDirect3DDevice9 *device = graphics->GetDevice();
//   float width = graphics->renderWidth();
//   float height = graphics->renderHeight();
//
//   D3DVIEWPORT9 viewPort;
//   device->GetViewport(&viewPort);
//
//   D3DXMATRIX viewMat;
//   D3DXMATRIX persMat;
//   D3DVECTOR viewFrom = D3DXVECTOR3(0, 0, -100);
//   D3DXMatrixLookAtLH(&viewMat, (D3DXVECTOR3 *)&viewFrom, &D3DXVECTOR3(0, 0, 0), &D3DXVECTOR3(0, 1, 0));
//   D3DXMatrixPerspectiveFovLH(&persMat, D3DXToRadian(180), (float)viewPort.Width / (float)viewPort.Height, 1, 2000);
//
//   viewMat = viewMat * persMat;
//
//   device->SetTransform(D3DTS_VIEW, &viewMat);
// }
//
// //****************************************************************************
// // RenderObjectPrimitive
// //****************************************************************************
// RenderObjectPrimitive::RenderObjectPrimitive() {
//   typePrimitive_ = D3DPT_TRIANGLELIST;
//
//   strideVertexStreamZero_ = 0;
// }
//
// RenderObjectPrimitive::~RenderObjectPrimitive() {}
//
// void RenderObjectPrimitive::Copy(RenderObject *_src) {
//   RenderObject::Copy(_src);
//
//   auto src = (RenderObjectPrimitive *)_src;
//
//   typePrimitive_ = src->typePrimitive_;
//
//   strideVertexStreamZero_ = src->strideVertexStreamZero_;
//   vertex_ = src->vertex_;
//   vertexIndices_ = src->vertexIndices_;
// }
//
// size_t RenderObjectPrimitive::GetPrimitiveCount() { return GetPrimitiveCount(typePrimitive_, GetVertexCount()); }
//
// size_t RenderObjectPrimitive::GetPrimitiveCount(D3DPRIMITIVETYPE typePrim, const size_t count) {
//   switch (typePrim) {
//   case D3DPT_POINTLIST:
//     return count;
//   case D3DPT_LINELIST:
//     return count / 2U;
//   case D3DPT_LINESTRIP:
//     return (count > 0U ? count - 1U : 0U);
//   case D3DPT_TRIANGLELIST:
//     return count / 3U;
//   case D3DPT_TRIANGLESTRIP:
//   case D3DPT_TRIANGLEFAN:
//     return (count > 1U ? count - 2U : 0U);
//   }
//   return 0U;
// }

//****************************************************************************
// RenderObject2D
//****************************************************************************
// RenderObject2D::RenderObject2D() {
//   strideVertexStreamZero_ = sizeof(VERTEX_TLX);
//   mCameraSensitive = true;
// }
//
// RenderObject2D::~RenderObject2D() {}
//
// void RenderObject2D::Render() { RenderObject2D::Render(D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0)); }
//
// void RenderObject2D::Render(const D3DXVECTOR2 &angX, const D3DXVECTOR2 &angY, const D3DXVECTOR2 &angZ) {
//   Graphics *graphics = Graphics::GetBase();
//   auto &camera = graphics->camera2D();
//   bool bCamera = camera->isEnabled() && mCameraSensitive;
//
//   D3DXMATRIX matWorld;
//   if (!disableMatrixTransform_) {
//     matWorld = RenderObject::CreateWorldMatrix2D(
//       mPosition, mScale, angX, angY, angZ, bCamera ? &camera->matrix() : nullptr
//     );
//   } else {
//     matWorld = camera->matrix();
//   }
//
//   RenderObject2D::Render(matWorld);
// }
//
// void RenderObject2D::Render(const D3DXMATRIX &matTransform) {
//   Graphics *graphics = Graphics::GetBase();
//   IDirect3DDevice9 *device = graphics->GetDevice();
//   auto &camera = graphics->camera2D();
//   auto &camera3D = graphics->camera();
//
//   if (graphics->IsAllowRenderTargetChange()) {
//     if (auto pRT = renderTarget_.lock())
//       graphics->renderTarget(pRT);
//     else
//       graphics->renderTarget(nullptr);
//   }
//
//   device->SetTexture(0, mTexture ? mTexture->GetD3DTexture() : nullptr);
//   device->SetFVF(VERTEX_TLX::fvf);
//
//   {
//     bool bUseIndex = vertexIndices_.size() > 0;
//     size_t countVertex = std::min(GetVertexCount(), 65536U);
//     size_t countIndex = std::min(vertexIndices_.size(), 65536U);
//     size_t countPrim = std::min(GetPrimitiveCount(bUseIndex ? countIndex : countVertex), 65536U);
//
//     if (!bVertexShaderMode_) {
//       mVertexCopy = vertex_;
//       for (size_t iVert = 0; iVert < countVertex; ++iVert) {
//         size_t pos = iVert * strideVertexStreamZero_;
//         VERTEX_TLX *vertex = (VERTEX_TLX *)&mVertexCopy[pos];
//         D3DXVECTOR4 *vPos = &vertex->position;
//         D3DXVec3TransformCoord((D3DXVECTOR3 *)vPos, (D3DXVECTOR3 *)vPos, &matTransform);
//       }
//     }
//
//     ShaderLibrary *shaderLib = ShaderManager::GetBase()->GetRenderLib();
//
//     VertexBufferManager *vbManager = VertexBufferManager::GetBase();
//     auto vertexBuffer = vbManager->GetVertexBufferTLX();
//     auto indexBuffer = vbManager->GetIndexBuffer();
//
//     if (flgUseVertexBufferMode_ || bVertexShaderMode_) {
//       BufferLockParameter lockParam(D3DLOCK_DISCARD);
//
//       lockParam.SetSource(bVertexShaderMode_ ? vertex_ : mVertexCopy, countVertex, sizeof(VERTEX_TLX));
//       vertexBuffer->UpdateBuffer(&lockParam);
//
//       if (bUseIndex) {
//         lockParam.SetSource(vertexIndices_, countIndex, sizeof(uint16_t));
//         indexBuffer->UpdateBuffer(&lockParam);
//       }
//     }
//
//     device->SetStreamSource(0, vertexBuffer->GetBuffer(), 0, sizeof(VERTEX_TLX));
//     device->SetIndices(indexBuffer->GetBuffer());
//
//     {
//       UINT countPass = 1;
//       ID3DXEffect *effect = nullptr;
//       if (mShader) {
//         effect = mShader->GetEffect();
//
//         if (mShader->LoadTechnique()) {
//           mShader->LoadParameter();
//
//           if (bVertexShaderMode_) {
//             device->SetVertexDeclaration(shaderLib->GetVertexDeclarationTLX());
//
//             D3DXHANDLE handle = nullptr;
//             if (handle = effect->GetParameterBySemantic(nullptr, "WORLD")) effect->SetMatrix(handle, &matTransform);
//             if (handle = effect->GetParameterBySemantic(nullptr, "VIEWPROJECTION")) {
//               effect->SetMatrix(handle, &graphics->viewportMatrix());
//             }
//           }
//         }
//
//         effect->Begin(&countPass, 0);
//       }
//       for (UINT iPass = 0; iPass < countPass; ++iPass) {
//         if (effect) effect->BeginPass(iPass);
//
//         if (flgUseVertexBufferMode_ || bVertexShaderMode_) {
//           if (bUseIndex)
//             device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
//           else
//             device->DrawPrimitive(typePrimitive_, 0, countPrim);
//         } else {
//           if (bUseIndex)
//             device->DrawIndexedPrimitiveUP(typePrimitive_,
//                                            0,
//                                            countVertex,
//                                            countPrim,
//                                            vertexIndices_.data(),
//                                            D3DFMT_INDEX16,
//                                            mVertexCopy.data(),
//                                            strideVertexStreamZero_);
//           else
//             device->DrawPrimitiveUP(typePrimitive_, countPrim, mVertexCopy.data(), strideVertexStreamZero_);
//         }
//
//         if (effect) effect->EndPass();
//       }
//       if (effect) effect->End();
//     }
//
//     device->SetIndices(nullptr);
//     device->SetVertexDeclaration(nullptr);
//   }
// }
//
// void RenderObject2D::Copy(RenderObject *_src) {
//   RenderObjectPrimitive::Copy(_src);
//
//   const auto src = (RenderObject2D *)_src;
//
//   mCameraSensitive = src->mCameraSensitive;
// }
//
// void RenderObject2D::SetVertexCount(size_t count) {
//   RenderObjectPrimitive::SetVertexCount(count);
//   SetColorRGB(D3DCOLOR_ARGB(255, 255, 255, 255));
//   alpha(255);
// }
//
// VERTEX_TLX *RenderObject2D::vertex(size_t index) {
//   size_t pos = index * strideVertexStreamZero_;
//   if (pos >= vertex_.size()) return nullptr;
//   return (VERTEX_TLX *)&vertex_[pos];
// }
//
// void RenderObject2D::SetVertex(size_t index, const VERTEX_TLX &vertex) {
//   size_t pos = index * strideVertexStreamZero_;
//   if (pos >= vertex_.size()) return;
//   memcpy(&vertex_[pos], &vertex, strideVertexStreamZero_);
// }
//
// void RenderObject2D::vertexPosition(size_t index, float x, float y, float z, float w) {
//   VERTEX_TLX *vertex = vertex(index);
//   if (vertex == nullptr) return;
//
//   x *= Graphics::g_dxCoordsMul_;
//   y *= Graphics::g_dxCoordsMul_;
//
//   constexpr float bias = -0.5f;
//   vertex->position.x = x + bias;
//   vertex->position.y = y + bias;
//   vertex->position.z = z;
//   vertex->position.w = w;
// }
//
// void RenderObject2D::vertexUV(size_t index, float u, float v) {
//   VERTEX_TLX *vertex = vertex(index);
//   if (vertex == nullptr) return;
//   vertex->texcoord.x = u;
//   vertex->texcoord.y = v;
// }
//
// void RenderObject2D::SetVertexColor(size_t index, D3DCOLOR color) {
//   VERTEX_TLX *vertex = vertex(index);
//   if (vertex == nullptr) return;
//   vertex->diffuse_color = color;
// }
//
// void RenderObject2D::vertexColorARGB(size_t index, int a, int r, int g, int b) {
//   VERTEX_TLX *vertex = vertex(index);
//   if (vertex == nullptr) return;
//   vertex->diffuse_color = D3DCOLOR_ARGB(a, r, g, b);
// }
//
// void RenderObject2D::vertexAlpha(size_t index, const int alpha) {
//   VERTEX_TLX *vertex = vertex(index);
//   if (vertex == nullptr) return;
//   vertex->diffuse_color = (vertex->diffuse_color & 0x00ffffff) | ((byte)alpha << 24);
// }
//
// void RenderObject2D::SetVertexColorRGB(const size_t index, int r, int g, int b) {
//   this->SetVertexColorRGB(index, D3DCOLOR_ARGB(0, r, g, b));
// }
//
// void RenderObject2D::SetVertexColorRGB(size_t index, D3DCOLOR rgb) {
//   VERTEX_TLX *vertex = vertex(index);
//   if (vertex == nullptr) return;
//   vertex->diffuse_color = (vertex->diffuse_color & 0xff000000) | (rgb & 0x00ffffff);
// }
//
// D3DCOLOR RenderObject2D::vertexColor(size_t index) {
//   VERTEX_TLX *vertex = vertex(index);
//   if (vertex == nullptr) return 0xffffffff;
//   return vertex->diffuse_color;
// }
//
// void RenderObject2D::SetColorRGB(D3DCOLOR color) {
//   D3DCOLOR dc = color & 0x00ffffff;
//   for (size_t iVert = 0; iVert < vertex_.size(); ++iVert) {
//     VERTEX_TLX *vertex = vertex(iVert);
//     if (vertex == nullptr) return;
//     vertex->diffuse_color = (vertex->diffuse_color & 0xff000000) | dc;
//   }
// }
//
// void RenderObject2D::alpha(const int alpha) {
//   D3DCOLOR dc = (byte)alpha << 24;
//   for (size_t iVert = 0; iVert < vertex_.size(); ++iVert) {
//     VERTEX_TLX *vertex = vertex(iVert);
//     if (vertex == nullptr) return;
//     vertex->diffuse_color = (vertex->diffuse_color & 0x00ffffff) | dc;
//   }
// }

//****************************************************************************
// RenderObject3D
//****************************************************************************
RenderObject3D::RenderObject3D() { strideVertexStreamZero_ = sizeof(VERTEX_LX); }

RenderObject3D::~RenderObject3D() {}

void RenderObject3D::Render() { RenderObject3D::Render(D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0)); }

void RenderObject3D::Render(const D3DXVECTOR2 &angX, const D3DXVECTOR2 &angY, const D3DXVECTOR2 &angZ) {
  D3DXMATRIX matWorld;
  if (!disableMatrixTransform_) {
    matWorld = RenderObject::CreateWorldMatrix(mPosition, mScale, angX, angY, angZ, mRelativeMatrix.get(), false);
  } else {
    if (mRelativeMatrix == nullptr)
      D3DXMatrixIdentity(&matWorld);
    else
      matWorld = *mRelativeMatrix;
  }

  RenderObject3D::Render(matWorld);
}

void RenderObject3D::Render(const D3DXMATRIX &matTransform) {
  Graphics *graphics = Graphics::GetBase();
  IDirect3DDevice9 *device = graphics->GetDevice();

  if (graphics->IsAllowRenderTargetChange()) {
    if (auto pRT = renderTarget_.lock())
      graphics->framebuffer(pRT);
    else
      graphics->framebuffer(nullptr);
  }

  device->SetTexture(0, mTexture ? mTexture->GetD3DTexture() : nullptr);
  device->SetFVF(VERTEX_LX::fvf);

  device->SetTransform(D3DTS_WORLD, &matTransform);

  {
    bool bUseIndex = vertexIndices_.size() > 0;
    size_t countVertex = std::min(GetVertexCount(), 65536U);
    size_t countIndex = std::min(vertexIndices_.size(), 65536U);
    size_t countPrim = std::min(GetPrimitiveCount(bUseIndex ? countIndex : countVertex), 65536U);

    ShaderLibrary *shaderLib = ShaderManager::GetBase()->GetRenderLib();

    VertexBufferManager *vbManager = VertexBufferManager::GetBase();
    auto vertexBuffer = vbManager->GetVertexBufferLX();
    auto indexBuffer = vbManager->GetIndexBuffer();

    if (flgUseVertexBufferMode_ || bVertexShaderMode_) {
      BufferLockParameter lockParam = BufferLockParameter(D3DLOCK_DISCARD);

      lockParam.SetSource(vertex_, countVertex, sizeof(VERTEX_LX));
      vertexBuffer->UpdateBuffer(&lockParam);

      if (bUseIndex) {
        lockParam.SetSource(vertexIndices_, countIndex, sizeof(uint16_t));
        indexBuffer->UpdateBuffer(&lockParam);
      }
    }

    device->SetStreamSource(0, vertexBuffer->GetBuffer(), 0, sizeof(VERTEX_LX));
    device->SetIndices(indexBuffer->GetBuffer());

    UINT countPass = 1;
    ID3DXEffect *effect = nullptr;
    if (mShader != nullptr) {
      effect = mShader->GetEffect();

      if (mShader->LoadTechnique()) {
        mShader->LoadParameter();

        if (bVertexShaderMode_) {
          VertexFogState *fogParam = graphics->fogState();

          auto &camera = Graphics::GetBase()->GetCamera();

          bool bFog = graphics->isFogEnabled();
          graphics->fogMode(false);
          device->SetVertexDeclaration(shaderLib->GetVertexDeclarationLX());

          D3DXHANDLE handle = nullptr;
          if (handle = effect->GetParameterBySemantic(nullptr, "WORLD")) effect->SetMatrix(handle, &matTransform);
          if (handle = effect->GetParameterBySemantic(nullptr, "VIEW"))
            effect->SetMatrix(handle, &camera->GetViewMatrix());
          if (handle = effect->GetParameterBySemantic(nullptr, "PROJECTION"))
            effect->SetMatrix(handle, &camera->GetProjectionMatrix());
          if (handle = effect->GetParameterBySemantic(nullptr, "VIEWPROJECTION"))
            effect->SetMatrix(handle, &camera->GetViewProjectionMatrix());
          if (handle = effect->GetParameterBySemantic(nullptr, "FOGENABLE")) effect->SetBool(handle, bFog);
          if (bFog) {
            if (handle = effect->GetParameterBySemantic(nullptr, "FOGCOLOR"))
              effect->SetFloatArray(handle, (FLOAT *)(&(fogParam->color)), 3);
            if (handle = effect->GetParameterBySemantic(nullptr, "FOGDIST"))
              effect->SetFloatArray(handle, (FLOAT *)(&(fogParam->clipRange)), 2);
          }
        }
      }

      effect->Begin(&countPass, 0);
    }
    for (UINT iPass = 0; iPass < countPass; ++iPass) {
      if (effect) effect->BeginPass(iPass);

      if (flgUseVertexBufferMode_ || bVertexShaderMode_) {
        if (bUseIndex)
          device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
        else
          device->DrawPrimitive(typePrimitive_, 0, countPrim);
      } else {
        if (bUseIndex)
          device->DrawIndexedPrimitiveUP(typePrimitive_,
                                         0,
                                         countVertex,
                                         countPrim,
                                         vertexIndices_.data(),
                                         D3DFMT_INDEX16,
                                         vertex_.data(),
                                         strideVertexStreamZero_);
        else
          device->DrawPrimitiveUP(typePrimitive_, countPrim, vertex_.data(), strideVertexStreamZero_);
      }

      if (effect) effect->EndPass();
    }
    if (effect) effect->End();

    device->SetIndices(nullptr);
    device->SetVertexDeclaration(nullptr);
  }
}

void RenderObject3D::SetVertexCount(size_t count) {
  RenderObjectPrimitive::SetVertexCount(count);
  SetColorRGB(D3DCOLOR_ARGB(255, 255, 255, 255));
  SetAlpha(255);
}

VERTEX_LX *RenderObject3D::GetVertex(size_t index) {
  size_t pos = index * strideVertexStreamZero_;
  if (pos >= vertex_.size()) return nullptr;
  return (VERTEX_LX *)&vertex_[pos];
}

void RenderObject3D::SetVertex(size_t index, const VERTEX_LX &vertex) {
  size_t pos = index * strideVertexStreamZero_;
  if (pos >= vertex_.size()) return;
  memcpy(&vertex_[pos], &vertex, strideVertexStreamZero_);
}

void RenderObject3D::SetVertexPosition(const size_t index, float x, float y, float z) {
  VERTEX_LX *vertex = GetVertex(index);
  if (vertex == nullptr) return;

  x *= Graphics::g_dxCoordsMul_;
  y *= Graphics::g_dxCoordsMul_;

  constexpr float bias = -0.5f;
  vertex->position.x = x + bias;
  vertex->position.y = y + bias;
  vertex->position.z = z;
}

void RenderObject3D::SetVertexUV(const size_t index, float u, float v) {
  VERTEX_LX *vertex = GetVertex(index);
  if (vertex == nullptr) return;
  vertex->texcoord.x = u;
  vertex->texcoord.y = v;
}

void RenderObject3D::SetVertexColor(const size_t index, D3DCOLOR color) {
  VERTEX_LX *vertex = GetVertex(index);
  if (vertex == nullptr) return;
  vertex->diffuse_color = color;
}

void RenderObject3D::SetVertexColorARGB(const size_t index, int a, int r, int g, int b) {
  VERTEX_LX *vertex = GetVertex(index);
  if (vertex == nullptr) return;
  vertex->diffuse_color = D3DCOLOR_ARGB(a, r, g, b);
}

void RenderObject3D::SetVertexAlpha(const size_t index, const int alpha) {
  VERTEX_LX *vertex = GetVertex(index);
  if (vertex == nullptr) return;
  vertex->diffuse_color = (vertex->diffuse_color & 0x00ffffff) | ((byte)alpha << 24);
}

void RenderObject3D::SetVertexColorRGB(const size_t index, int r, int g, int b) {
  this->SetVertexColorRGB(index, D3DCOLOR_ARGB(0, r, g, b));
}

void RenderObject3D::SetVertexColorRGB(const size_t index, D3DCOLOR rgb) {
  VERTEX_LX *vertex = GetVertex(index);
  if (vertex == nullptr) return;
  vertex->diffuse_color = (vertex->diffuse_color & 0xff000000) | (rgb & 0x00ffffff);
}

D3DCOLOR RenderObject3D::GetVertexColor(const size_t index) {
  VERTEX_LX *vertex = GetVertex(index);
  if (vertex == nullptr) return 0xffffffff;
  return vertex->diffuse_color;
}

void RenderObject3D::SetColorRGB(D3DCOLOR color) {
  D3DCOLOR dc = color & 0x00ffffff;
  for (size_t iVert = 0; iVert < vertex_.size(); ++iVert) {
    VERTEX_LX *vertex = GetVertex(iVert);
    if (vertex == nullptr) return;
    vertex->diffuse_color = (vertex->diffuse_color & 0xff000000) | dc;
  }
}

void RenderObject3D::SetAlpha(const int alpha) {
  D3DCOLOR dc = (byte)alpha << 24;
  for (size_t iVert = 0; iVert < vertex_.size(); ++iVert) {
    VERTEX_LX *vertex = GetVertex(iVert);
    if (vertex == nullptr) return;
    vertex->diffuse_color = (vertex->diffuse_color & 0x00ffffff) | dc;
  }
}

//****************************************************************************
// RenderObjectNX
//****************************************************************************
RenderObjectNX::RenderObjectNX() {
  strideVertexStreamZero_ = sizeof(VERTEX_NX);

  color_ = 0xffffffff;

  pVertexBuffer_ = nullptr;
  // pIndexBuffer_ = nullptr;
  vertexBufferSize_ = 0;
}

RenderObjectNX::~RenderObjectNX() {
  ptr_release(pVertexBuffer_);
  // ptr_release(pIndexBuffer_);
}

void RenderObjectNX::Render() { RenderObjectNX::Render(nullptr); }

void RenderObjectNX::Render(D3DXMATRIX *matTransform) {
  Graphics *graphics = Graphics::GetBase();
  IDirect3DDevice9 *device = graphics->GetDevice();

  if (graphics->IsAllowRenderTargetChange()) {
    if (auto pRT = renderTarget_.lock())
      graphics->framebuffer(pRT);
    else
      graphics->framebuffer(nullptr);
  }

  device->SetTexture(0, mTexture ? mTexture->GetD3DTexture() : nullptr);
  device->SetFVF(VERTEX_NX::fvf);

  {
    bool bUseIndex = vertexIndices_.size() > 0;
    size_t countVertex = GetVertexCount();
    size_t countIndex = vertexIndices_.size();
    size_t countPrim = GetPrimitiveCount(bUseIndex ? countIndex : countVertex);

    ShaderLibrary *shaderLib = ShaderManager::GetBase()->GetRenderLib();

    VertexBufferManager *vbManager = VertexBufferManager::GetBase();
    auto indexBuffer = vbManager->GetIndexBuffer();

    {
      if (bUseIndex) {
        BufferLockParameter lockParam = BufferLockParameter(D3DLOCK_DISCARD);

        lockParam.SetSource(vertexIndices_, countIndex, sizeof(uint16_t));
        indexBuffer->UpdateBuffer(&lockParam);
      }
    }

    device->SetStreamSource(0, pVertexBuffer_, 0, sizeof(VERTEX_NX));
    device->SetIndices(indexBuffer->GetBuffer());

    UINT countPass = 1;
    ID3DXEffect *effect = nullptr;
    if (mShader != nullptr) {
      effect = mShader->GetEffect();

      if (mShader->LoadTechnique()) {
        mShader->LoadParameter();

        if (bVertexShaderMode_) {
          VertexFogState *fogParam = graphics->fogState();

          auto &camera = graphics->camera();

          bool bFog = graphics->isFogEnabled();
          graphics->fogMode(false);
          device->SetVertexDeclaration(shaderLib->GetVertexDeclarationNX());

          D3DXHANDLE handle = nullptr;
          if (handle = effect->GetParameterBySemantic(nullptr, "WORLD"))
            effect->SetMatrix(handle, matTransform ? matTransform : &graphics->camera()->GetIdentity());
          if (handle = effect->GetParameterBySemantic(nullptr, "VIEW"))
            effect->SetMatrix(handle, &camera->GetViewMatrix());
          if (handle = effect->GetParameterBySemantic(nullptr, "PROJECTION"))
            effect->SetMatrix(handle, &camera->GetProjectionMatrix());
          if (handle = effect->GetParameterBySemantic(nullptr, "VIEWPROJECTION"))
            effect->SetMatrix(handle, &camera->GetViewProjectionMatrix());
          if (handle = effect->GetParameterBySemantic(nullptr, "FOGENABLE")) effect->SetBool(handle, bFog);
          if (bFog) {
            if (handle = effect->GetParameterBySemantic(nullptr, "FOGCOLOR"))
              effect->SetFloatArray(handle, (FLOAT *)(&(fogParam->color)), 3);
            if (handle = effect->GetParameterBySemantic(nullptr, "FOGDIST"))
              effect->SetFloatArray(handle, (FLOAT *)(&(fogParam->clipRange)), 2);
          }
        }
      }

      effect->Begin(&countPass, 0);
    }
    for (UINT iPass = 0; iPass < countPass; ++iPass) {
      if (effect) effect->BeginPass(iPass);
      if (bUseIndex) {
        device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
      } else {
        device->DrawPrimitive(typePrimitive_, 0, countPrim);
      }
      if (effect) effect->EndPass();
    }
    if (effect) effect->End();

    device->SetIndices(nullptr);
    device->SetVertexDeclaration(nullptr);
  }
}

void RenderObjectNX::Copy(RenderObject *_src) {
  RenderObjectPrimitive::Copy(_src);

  const auto src = (RenderObjectNX *)_src;

  color_ = src->color_;

  IDirect3DDevice9 *device = Graphics::GetBase()->GetDevice();

  ptr_release(pVertexBuffer_);
  {
    device->CreateVertexBuffer(src->vertexBufferSize_, 0, VERTEX_NX::fvf, D3DPOOL_MANAGED, &pVertexBuffer_, nullptr);

    void *pSrcData, *pDstData;
    if (SUCCEEDED(src->pVertexBuffer_->Lock(0, src->vertexBufferSize_, &pSrcData, D3DLOCK_READONLY))) {
      pVertexBuffer_->Lock(0, src->vertexBufferSize_, &pDstData, D3DLOCK_DISCARD);
      memcpy(pDstData, pSrcData, src->vertexBufferSize_);
      pVertexBuffer_->Unlock();

      src->pVertexBuffer_->Unlock();
    }

    vertexBufferSize_ = src->vertexBufferSize_;
  }
}

VERTEX_NX *RenderObjectNX::GetVertex(size_t index) {
  size_t pos = index * strideVertexStreamZero_;
  if (pos >= vertex_.size()) return nullptr;
  return (VERTEX_NX *)&vertex_[pos];
}

void RenderObjectNX::SetVertex(size_t index, const VERTEX_NX &vertex) {
  size_t pos = index * strideVertexStreamZero_;
  if (pos >= vertex_.size()) return;
  memcpy(&vertex_[pos], &vertex, strideVertexStreamZero_);
}

void RenderObjectNX::SetVertexPosition(const size_t index, float x, float y, float z) {
  VERTEX_NX *vertex = GetVertex(index);
  if (vertex == nullptr) return;

  x *= Graphics::g_dxCoordsMul_;
  y *= Graphics::g_dxCoordsMul_;

  constexpr float bias = -0.5f;
  vertex->position.x = x + bias;
  vertex->position.y = y + bias;
  vertex->position.z = z;
}

void RenderObjectNX::SetVertexUV(const size_t index, float u, float v) {
  VERTEX_NX *vertex = GetVertex(index);
  if (vertex == nullptr) return;
  vertex->texcoord.x = u;
  vertex->texcoord.y = v;
}

void RenderObjectNX::SetVertexNormal(const size_t index, float x, float y, float z) {
  VERTEX_NX *vertex = GetVertex(index);
  if (vertex == nullptr) return;
  vertex->normal.x = x;
  vertex->normal.y = y;
  vertex->normal.z = z;
}

//****************************************************************************
// Sprite2D
//****************************************************************************
Sprite2D::Sprite2D() {
  // Allocate memory for 4 vertices, use GL_DYNAMIC_DRAW since sprite data might change
  mVBO->setData(sizeof(Vertex2D) * mVertices.size(), nullptr, GL_DYNAMIC_DRAW);
  setupVAO<Vertex2D>(*mVAO, *mVBO);
}

void Sprite2D::render() {
  if (!material.shader) return;
  material.shader->use();

  // 2. Compute the Model Matrix (Transformations)
  mat4 model{1.f}; // Identity matrix

  // Translate to position
  model = glm::translate(model, transform.position);

  // Handle rotation
  if (transform.angle.z != 0.0f) {
    model = glm::rotate(model, glm::radians(transform.angle.z), vec3(0.0f, 0.0f, 1.0f));
  }

  // Scale the sprite
  model = glm::scale(model, transform.scale);

  // Apply parent relative matrix if one exists
  if (transform.relativeMatrix) {
    model = *transform.relativeMatrix * model;
  }

  // Send the model matrix to the vertex shader
  material.shader->setUniform("g_mMode", model);

  // Note: We assume the Orthographic Projection matrix (u_Projection)
  // is already set globally in the shader by your Camera/Renderer system.

  // 3. Bind the Texture
  if (material.texture) {
    material.texture->texture()->bindActive(0);
    material.shader->setUniform("samp0_", 0);
  }

  // Upload the CPU array to the GPU buffer
  mVBO->setSubData(0, sizeof(Vertex2D) * mVertices.size(), mVertices.data());

  // Draw the 4 vertices as a quad using a Triangle Strip.
  // This avoids needing an Element Buffer Object (EBO) for indices.
  mVAO->drawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void Sprite2D::sourceRect(const irect sourceRect) {
  if (!material.texture) return;

  mSourceRect = sourceRect;

  const auto size = static_cast<vec2>(material.texture->size());

  mVertices[0].texCoord = static_cast<vec2>(sourceRect.top_left()) / size;
  mVertices[1].texCoord = static_cast<vec2>(sourceRect.top_right()) / size;
  mVertices[2].texCoord = static_cast<vec2>(sourceRect.bottom_left()) / size;
  mVertices[3].texCoord = static_cast<vec2>(sourceRect.bottom_right()) / size;
}

void Sprite2D::destinationRect(const rect destRect) {
  mDestinationRect = destRect;

  mVertices[0].position = vec3{destRect.top_left(), 0};
  mVertices[1].position = vec3{destRect.top_right(), 0};
  mVertices[2].position = vec3{destRect.bottom_left(), 0};
  mVertices[3].position = vec3{destRect.bottom_right(), 0};
}

void Sprite2D::vertex(const irect source, const rect destRect, const u8color4 color) {
  sourceRect(source);
  destinationRect(destRect);

  mVertices[0].color = mVertices[1].color = mVertices[2].color = mVertices[3].color = color;
}

void Sprite2D::destinationCenter() {
  if (!material.texture) return;

  const vec2 halfSize = static_cast<vec2>(mSourceRect.size) / 2.f;

  destinationRect(rect{-halfSize, mSourceRect.size});
}

//****************************************************************************
// SpriteList2D
//****************************************************************************
SpriteList2D::SpriteList2D(): mVAO {new globjects::VertexArray}, mVBO{new globjects::Buffer}, mEBO{new globjects::Buffer} {
  // Allocate memory for Max Sprites * 4 vertices per sprite
  mVBO->setData(maxSprites * 4 * sizeof(Vertex2D), nullptr, GL_DYNAMIC_DRAW);
  setupVAO<Vertex2D>(*mVAO, *mVBO);

  // Setup EBO (Index Buffer)
  // We can pre-calculate and upload the indices right now, because the pattern never changes!
  // Pattern for quads: 0, 1, 2,  1, 3, 2  (or similar depending on your vertex layout)
  Vec<u16> precomputedIndices;
  precomputedIndices.reserve(maxSprites * 6);

  for (u16 i = 0; i < maxSprites; ++i) {
    const u16 offset = i * 4;
    precomputedIndices.push_back(offset + 0); // Top-Left
    precomputedIndices.push_back(offset + 1); // Bottom-Left
    precomputedIndices.push_back(offset + 2); // Top-Right

    precomputedIndices.push_back(offset + 1); // Bottom-Left
    precomputedIndices.push_back(offset + 3); // Bottom-Right
    precomputedIndices.push_back(offset + 2); // Top-Right
  }

  // Upload indices once statically
  mEBO->setData(precomputedIndices.size() * sizeof(u16), precomputedIndices.data(), GL_STATIC_DRAW);

  countRenderIndex_ = 0;
  countRenderIndexPrev_ = 0;
  countRenderVertex_ = 0;
  countRenderVertexPrev_ = 0;
  color_ = D3DCOLOR_ARGB(255, 255, 255, 255);
  bCloseVertexList_ = false;
  autoClearVertexList_ = false;

  vertexIndices_.resize(64U);
  vertex_.resize(64U * strideVertexStreamZero_);
}

void SpriteList2D::Render() { Render(D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0)); }

void SpriteList2D::Render(const D3DXVECTOR2 &angX, const D3DXVECTOR2 &angY, const D3DXVECTOR2 &angZ) {
  Graphics *graphics = Graphics::GetBase();

  size_t countRenderIndex = countRenderIndex_;
  size_t countRenderVertex = countRenderVertex_;

  if (!graphics->isMainRenderLoop()) {
    countRenderIndex = countRenderIndexPrev_;
    countRenderVertex = countRenderVertexPrev_;
  }
  if (countRenderIndex == 0U || countRenderVertex == 0U) return;

  IDirect3DDevice9 *device = graphics->GetDevice();
  auto &camera = graphics->camera2D();
  auto &camera3D = graphics->camera();

  if (graphics->IsAllowRenderTargetChange()) {
    if (auto pRT = renderTarget_.lock())
      graphics->framebuffer(pRT);
    else
      graphics->framebuffer(nullptr);
  }

  device->SetTexture(0, mTexture ? mTexture->GetD3DTexture() : nullptr);
  device->SetFVF(VERTEX_TLX::fvf);

  bool bCamera = camera->isEnabled() && mCameraSensitive;
  {
    bool bUseIndex = vertexIndices_.size() > 0;
    size_t countVertex = std::min(countRenderVertex, 43688U); // 10922 * 4
    size_t countIndex = std::min(countRenderIndex, 65532U);   // 10922 * 6
    size_t countPrim = GetPrimitiveCount(countIndex);         // Max = 10922 quads

    D3DXMATRIX matWorld;
    if (bCloseVertexList_)
      matWorld = RenderObject::CreateWorldMatrix2D(
        mPosition, mScale, angX, angY, angZ, bCamera ? &camera->matrix() : nullptr
      );

    mVertexCopy = vertex_;
    {
      byte mulAlpha = color_ >> 24;
      float rMulAlpha = 1.0f;
      bool bMulAlpha = mulAlpha != 0xff;
      if (bMulAlpha) rMulAlpha = mulAlpha / 255.0f;

      for (size_t iVert = 0; iVert < countVertex; ++iVert) {
        size_t pos = iVert * strideVertexStreamZero_;
        VERTEX_TLX *vertex = (VERTEX_TLX *)&mVertexCopy[pos];
        D3DXVECTOR3 *vPos = (D3DXVECTOR3 *)(&vertex->position);

        if (!bVertexShaderMode_) {
          if (bCloseVertexList_)
            D3DXVec3TransformCoord(vPos, vPos, &matWorld);
          else if (bCamera)
            D3DXVec3TransformCoord(vPos, vPos, &camera->matrix());
        }
        if (bCloseVertexList_ && bMulAlpha) {
          // Multiply alpha
          ColorAccess::SetColorA(vertex->diffuse_color, (vertex->diffuse_color >> 24) * rMulAlpha);
        }
      }
    }

    {
      ShaderLibrary *shaderLib = ShaderManager::GetBase()->GetRenderLib();

      VertexBufferManager *vbManager = VertexBufferManager::GetBase();
      auto vertexBuffer = vbManager->GetVertexBufferTLX();
      auto indexBuffer = vbManager->GetIndexBuffer();

      {
        BufferLockParameter lockParam = BufferLockParameter(D3DLOCK_DISCARD);

        lockParam.SetSource(mVertexCopy, countVertex, sizeof(VERTEX_TLX));
        vertexBuffer->UpdateBuffer(&lockParam);

        lockParam.SetSource(vertexIndices_, countIndex, sizeof(uint16_t));
        indexBuffer->UpdateBuffer(&lockParam);
      }

      device->SetStreamSource(0, vertexBuffer->GetBuffer(), 0, sizeof(VERTEX_TLX));
      device->SetIndices(indexBuffer->GetBuffer());

      UINT countPass = 1;
      ID3DXEffect *effect = nullptr;
      if (mShader != nullptr) {
        effect = mShader->GetEffect();

        if (mShader->LoadTechnique()) {
          mShader->LoadParameter();

          if (bVertexShaderMode_) {
            device->SetVertexDeclaration(shaderLib->GetVertexDeclarationTLX());

            D3DXHANDLE handle = nullptr;
            if (handle = effect->GetParameterBySemantic(nullptr, "WORLD")) {
              if (bCloseVertexList_)
                effect->SetMatrix(handle, &matWorld);
              else if (bCamera)
                effect->SetMatrix(handle, &camera->matrix());
              else
                effect->SetMatrix(handle, &camera3D->GetIdentity());
            }
            if (handle = effect->GetParameterBySemantic(nullptr, "VIEWPROJECTION")) {
              effect->SetMatrix(handle, &graphics->viewportMatrix());
            }
          }
        }

        effect->Begin(&countPass, 0);
      }
      for (UINT iPass = 0; iPass < countPass; ++iPass) {
        if (effect) effect->BeginPass(iPass);
        device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
        if (effect) effect->EndPass();
      }
      if (effect) effect->End();

      device->SetIndices(nullptr);
      device->SetVertexDeclaration(nullptr);
    }
  }
}

void SpriteList2D::CleanUp() {
  countRenderIndexPrev_ = countRenderIndex_;
  countRenderVertexPrev_ = countRenderVertex_;
  if (autoClearVertexList_ && (countRenderIndex_ >= 6)) ClearVertexCount();
}

void SpriteList2D::_AddVertex(VERTEX_TLX (&verts)[4]) {
  if (countRenderIndex_ >= 65532U) return;

  size_t indexCount = vertexIndices_.size();
  size_t vertexCount = vertex_.size() / strideVertexStreamZero_;

  // 10922 quads
  if (countRenderIndex_ + 6 >= indexCount) vertexIndices_.resize(std::min(65532U, indexCount * 2U));
  if (countRenderVertex_ + 4 >= vertexCount)
    vertex_.resize(std::min(43688U * strideVertexStreamZero_, vertex_.size() * 2U));

  uint16_t baseIndex = (uint16_t)countRenderVertex_;
  uint16_t indices[] = {baseIndex + 0u, baseIndex + 1u, baseIndex + 2u, baseIndex + 1u, baseIndex + 2u, baseIndex +
  3u}; memcpy(&vertexIndices_[countRenderIndex_], indices, 6U * sizeof(uint16_t)); memcpy(&vertex_[countRenderVertex_
  * strideVertexStreamZero_], verts, 4U * strideVertexStreamZero_); countRenderIndex_ += 6U; countRenderVertex_ +=
  4U;
}

void SpriteList2D::AddVertex() { AddVertex(D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0)); }

void SpriteList2D::AddVertex(const D3DXVECTOR2 &angX, const D3DXVECTOR2 &angY, const D3DXVECTOR2 &angZ) {
  if (bCloseVertexList_ || countRenderVertex_ > 65536 / 6) return;

  if (mTexture == nullptr) return;
  float width = mTexture->GetWidth();
  float height = mTexture->GetHeight();

  D3DXMATRIX matWorld = RenderObject::CreateWorldMatrix2D(mPosition, mScale, angX, angY, angZ, nullptr);

  int *ptrSrc = reinterpret_cast<int *>(&rcSrc_);
  double *ptrDst = reinterpret_cast<double *>(&rcDest_);

  VERTEX_TLX verts[4];
  for (size_t iVert = 0; iVert < 4; ++iVert) {
    VERTEX_TLX vt;
    vt.texcoord.x = (float)ptrSrc[(iVert & 0b1) << 1] / width;
    vt.texcoord.y = (float)ptrSrc[iVert | 0b1] / height;

    D3DXVECTOR4 vPos;

    constexpr float bias = -0.5f;
    vPos.x = (float)ptrDst[(iVert & 0b1) << 1];
    vPos.y = (float)ptrDst[iVert | 0b1];
    vPos.z = 1.0f;
    vPos.w = 1.0f;

    vPos.x = vPos.x * Graphics::g_dxCoordsMul_ + bias;
    vPos.y = vPos.y * Graphics::g_dxCoordsMul_ + bias;

    D3DXVec3TransformCoord((D3DXVECTOR3 *)&vPos, (D3DXVECTOR3 *)&vPos, &matWorld);
    vt.position = vPos;

    vt.diffuse_color = color_;
    verts[iVert] = vt;
  }

  _AddVertex(verts);
}

void SpriteList2D::Copy(RenderObject *_src) {
  RenderObject2D::Copy(_src);

  auto src = (SpriteList2D *)_src;

  countRenderIndex_ = src->countRenderIndex_;
  countRenderIndexPrev_ = src->countRenderIndexPrev_;
  countRenderVertex_ = src->countRenderVertex_;
  countRenderVertexPrev_ = src->countRenderVertexPrev_;

  rcSrc_ = src->rcSrc_;
  rcDest_ = src->rcDest_;

  color_ = src->color_;

  bCloseVertexList_ = src->bCloseVertexList_;
  autoClearVertexList_ = src->autoClearVertexList_;
}

void SpriteList2D::SetDestinationCenter() {
  if (mTexture == nullptr) return;

  double vWidth = (rcSrc_.right - rcSrc_.left) / 2.0;
  double vHeight = (rcSrc_.bottom - rcSrc_.top) / 2.0;

  SetDestinationRect(DxRect<double>(-vWidth, -vHeight, vWidth, vHeight));
}

void SpriteList2D::CloseVertex() {
  bCloseVertexList_ = true;
  SetColor(0xffffffff);
}

void SpriteList2D::SetColor(D3DCOLOR color) { color_ = color; }

//****************************************************************************
// Sprite3D
//****************************************************************************
Sprite3D::Sprite3D() {
  // Allocate memory for 4 vertices, use GL_DYNAMIC_DRAW since sprite data might change
  mVBO->setData(sizeof(Vertex3D) * mVertices.size(), nullptr, GL_DYNAMIC_DRAW);
  setupVAO<Vertex3D>(*mVAO, *mVBO);
}

void Sprite3D::render() { render(0.0_radf, 0.0_radf, 0.0_radf); }

void Sprite3D::render(const Magnum::Rad angleX, const Magnum::Rad angleY, const Magnum::Rad angleZ) {
  if (!material.shader) return;

  mat4 model;
  if (!transform.disableMatrixTransform) {
    model = glm::yawPitchRoll(*angleY, *angleX, *angleZ);

    if (transform.scale != vec3{1.f}) {
      model = glm::scale(model, transform.scale);
    }

    if (mBillboardMode) {
      Graphics &graphics = Graphics::instance();
      model = graphics.camera()->viewTransposedMatrix() * model;
    }

    if (transform.position != vec3{0.f}) {
      model = glm::translate(mat4{1.f}, transform.position) * model;
    }

    if (mRelativeMatrix) {
      if (mBillboardMode) {
        const auto relativePosition = vec3{(*mRelativeMatrix)[3]}; // Extract translation column
        model = glm::translate(mat4{1.f}, relativePosition) * model;
      } else {
        model = *mRelativeMatrix * model;
      }
    }
  }

  material.shader->use();

  // Send the model matrix to the vertex shader
  material.shader->setUniform("g_mMode", model);

  // 3. Bind the Texture
  if (material.texture) {
    material.texture->texture()->bindActive(0);
    material.shader->setUniform("samp0_", 0);
  }

  // Upload the CPU array to the GPU buffer
  mVBO->setSubData(0, sizeof(Vertex2D) * mVertices.size(), mVertices.data());

  // Draw the 4 vertices as a quad using a Triangle Strip.
  // This avoids needing an Element Buffer Object (EBO) for indices.
  mVAO->drawArrays(GL_TRIANGLE_STRIP, 0, 4);

  if (material.texture) {
    material.texture->texture()->unbindActive(0);
  }
}

void Sprite3D::setSourceDestRect(const rect srcDestRect) {
  const vec2 halfSize = srcDestRect.size / 2.f;
  setSourceRect(static_cast<irect>(srcDestRect));
  setDestinationRect(rect{-halfSize, srcDestRect.size});
}

void Sprite3D::setSourceRect(const irect sourceRect) {
  if (!material.texture) return;

  mSourceRect = sourceRect;

  const auto size = static_cast<vec2>(material.texture->size());

  mVertices[0].texCoord = static_cast<vec2>(sourceRect.top_left()) / size;
  mVertices[1].texCoord = static_cast<vec2>(sourceRect.top_right()) / size;
  mVertices[2].texCoord = static_cast<vec2>(sourceRect.bottom_left()) / size;
  mVertices[3].texCoord = static_cast<vec2>(sourceRect.bottom_right()) / size;
}

void Sprite3D::setDestinationRect(const rect destRect) {
  // D3DXVec4Scale(&pos, &pos, Graphics::g_dxCoordsMul_);
  mDestinationRect = destRect;

  mVertices[0].position = vec3{destRect.top_left(), 0};
  mVertices[1].position = vec3{destRect.top_right(), 0};
  mVertices[2].position = vec3{destRect.bottom_left(), 0};
  mVertices[3].position = vec3{destRect.bottom_right(), 0};
}

void Sprite3D::vertex(const irect sourceRect, const rect destRect, const u8color4 color) {
  setSourceRect(sourceRect);
  setDestinationRect(destRect);

  mVertices[0].color = mVertices[1].color = mVertices[2].color = mVertices[3].color = color;
}

void Sprite3D::vertex(const rect srcDestRect, const u8color4 color) {
  setSourceDestRect(srcDestRect);

  mVertices[0].color = mVertices[1].color = mVertices[2].color = mVertices[3].color = color;
}

//****************************************************************************
// TrajectoryObject3D
//****************************************************************************
TrajectoryObject3D::TrajectoryObject3D() {
  SetPrimitiveType(D3DPT_TRIANGLESTRIP);
  diffAlpha_ = 20;
  countComplement_ = 8;
  color_ = D3DCOLOR_ARGB(255, 255, 255, 255);
}

TrajectoryObject3D::~TrajectoryObject3D() {}

D3DXMATRIX TrajectoryObject3D::_CreateWorldTransformMatrix() {
  D3DXMATRIX mat;
  D3DXMatrixIdentity(&mat);
  return mat;
}

void TrajectoryObject3D::Work() {
  for (auto itr = listData_.begin(); itr != listData_.end();) {
    Data &data = (*itr);
    data.alpha -= diffAlpha_;
    if (data.alpha < 0)
      itr = listData_.erase(itr);
    else
      ++itr;
  }
}

void TrajectoryObject3D::Render() {
  TrajectoryObject3D::Render(D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0), D3DXVECTOR2(1, 0));
}

void TrajectoryObject3D::Render(const D3DXVECTOR2 &angX, const D3DXVECTOR2 &angY, const D3DXVECTOR2 &angZ) {
  const size_t size = listData_.size() * 2;
  SetVertexCount(size);

  int width = 1;
  if (mTexture) width = mTexture->GetWidth();

  const float dWidth = 1.0 / width / listData_.size();

  size_t iData = 0;
  for (auto &data : listData_) {
    int alpha = data.alpha;
    for (size_t iPos = 0; iPos < 2; ++iPos) {
      size_t index = iData * 2 + iPos;
      D3DXVECTOR3 &pos = iPos == 0 ? data.pos1 : data.pos2;
      const float u = dWidth * iData;
      const float v = iPos == 0 ? 0 : 1;

      SetVertexPosition(index, pos.x, pos.y, pos.z);
      SetVertexUV(index, u, v);

      D3DCOLOR newColor = color_;
      ColorAccess::ApplyAlpha(newColor, alpha / 255.0f);
      ColorAccess::SetColorA(newColor, alpha);
      SetVertexColor(index, newColor);
    }

    ++iData;
  }

  RenderObject3D::Render(angX, angY, angZ);
}

void TrajectoryObject3D::AddPoint(const D3DXMATRIX &mat) {
  Data data;
  data.alpha = 255;
  data.pos1 = dataInit_.pos1;
  data.pos2 = dataInit_.pos2;
  D3DXVec3TransformCoord((D3DXVECTOR3 *)&data.pos1, (D3DXVECTOR3 *)&data.pos1, &mat);
  D3DXVec3TransformCoord((D3DXVECTOR3 *)&data.pos2, (D3DXVECTOR3 *)&data.pos2, &mat);

  if (listData_.size() <= 1) {
    listData_.push_back(data);
    dataLast2_ = dataLast1_;
    dataLast1_ = data;
  } else {
    const float cDiff = 1.0 / (countComplement_);
    const float diffAlpha = diffAlpha_ / countComplement_;
    for (size_t iCount = 0; iCount < countComplement_ - 1; ++iCount) {
      Data cData;
      float flame = cDiff * (iCount + 1);
      for (size_t iPos = 0; iPos < 2; ++iPos) {
        D3DXVECTOR3 &outPos = iPos == 0 ? cData.pos1 : cData.pos2;
        D3DXVECTOR3 &cPos = iPos == 0 ? data.pos1 : data.pos2;
        D3DXVECTOR3 &lPos1 = iPos == 0 ? dataLast1_.pos1 : dataLast1_.pos2;
        D3DXVECTOR3 &lPos2 = iPos == 0 ? dataLast2_.pos1 : dataLast2_.pos2;

        D3DXVECTOR3 vPos1 = lPos1 - lPos2;
        D3DXVECTOR3 vPos2 = lPos2 - cPos + vPos1;

        //				D3DXVECTOR3 vPos1 = lPos2 - lPos1;
        //				D3DXVECTOR3 vPos2 = lPos2 - cPos + vPos1;

        // D3DXVECTOR3 vPos1 = lPos1 - lPos2;
        // D3DXVECTOR3 vPos2 = cPos - lPos1;

        D3DXVec3Hermite(&outPos, &lPos1, &vPos1, &cPos, &vPos2, flame);
      }

      cData.alpha = 255 - diffAlpha * (countComplement_ - iCount - 1);
      listData_.push_back(cData);
    }
    dataLast2_ = dataLast1_;
    dataLast1_ = data;
  }
}

void TrajectoryObject3D::Copy(RenderObject *_src) {
  RenderObject3D::Copy(_src);

  const auto src = (TrajectoryObject3D *)_src;

  color_ = src->color_;
  diffAlpha_ = src->diffAlpha_;
  countComplement_ = src->countComplement_;

  dataInit_ = src->dataInit_;
  dataLast1_ = src->dataLast1_;
  dataLast2_ = src->dataLast2_;
  listData_ = src->listData_;
}

//****************************************************************************
// ParticleRendererBase
//****************************************************************************
ParticleRendererBase::ParticleRendererBase() {
  countInstance_ = 0U;
  countInstancePrev_ = 0U;
  instColor_ = 0xffffffff;
  instPosition_ = D3DXVECTOR3(0, 0, 0);
  instScale_ = D3DXVECTOR3(1, 1, 1);
  instAngle_ = D3DXVECTOR3(0, 0, 0);
  instUserData_ = D3DXVECTOR3(0, 0, 0);
  instanceData_.resize(8U);
}

ParticleRendererBase::~ParticleRendererBase() {}

void ParticleRendererBase::CopyParticle(ParticleRendererBase *src) {
  countInstance_ = src->countInstance_;
  countInstancePrev_ = src->countInstancePrev_;
  instanceData_ = src->instanceData_;

  instColor_ = src->instColor_;
  instPosition_ = src->instPosition_;
  instScale_ = src->instScale_;
  instAngle_ = src->instAngle_;
  instUserData_ = src->instUserData_;
}

void ParticleRendererBase::AddInstance() {
  if (countInstance_ == 32768U) return;
  if (instanceData_.size() == countInstance_) {
    size_t newSize = std::min(countInstance_ * 2U, 32768U);
    instanceData_.resize(newSize);
  }
  VERTEX_INSTANCE instance;
  instance.diffuse_color = instColor_;
  instance.xyz_pos_x_scale = D3DXVECTOR4(instPosition_.x, instPosition_.y, instPosition_.z, instScale_.x);
  instance.yz_scale_xy_ang = D3DXVECTOR4(instScale_.y, instScale_.z, -instAngle_.x, -instAngle_.y);
  instance.z_ang_extra = D3DXVECTOR4(-instAngle_.z, instUserData_.x, instUserData_.y, instUserData_.z);
  instanceData_[countInstance_++] = instance;
}

void ParticleRendererBase::ClearInstance() {
  countInstancePrev_ = countInstance_;
  countInstance_ = 0U;
  // countInstancePrev_ = 0U;
}

void ParticleRendererBase::SetInstanceColorRGB(int r, int g, int b) {
  __m128i c = Vectorize::Set(instColor_ >> 24, r, g, b);
  D3DCOLOR color = ColorAccess::ToD3DCOLOR(ColorAccess::ClampColorPacked(c));
  SetInstanceColor(color);
}

void ParticleRendererBase::SetInstanceColorRGB(D3DCOLOR color) {
  SetInstanceColor((color & 0x00ffffff) | (instColor_ & 0xff000000));
}

void ParticleRendererBase::SetInstanceAlpha(int alpha) {
  ColorAccess::ClampColor(alpha);
  SetInstanceColor((instColor_ & 0x00ffffff) | ((byte)alpha << 24));
}

void ParticleRendererBase::SetInstancePosition(const D3DXVECTOR3 &pos) {
  instPosition_ = pos;
  D3DXVec3Scale(&instPosition_, &instPosition_, Graphics::g_dxCoordsMul_);
}

void ParticleRendererBase::SetInstanceScale(const D3DXVECTOR3 &scale) {
  instScale_ = scale;
  D3DXVec3Scale(&instScale_, &instScale_, Graphics::g_dxCoordsMul_);
}

void ParticleRendererBase::SetInstanceScaleSingle(size_t index, const float sc) {
  float *pVec = (float *)&instScale_;
  pVec[index] = sc * Graphics::g_dxCoordsMul_;
}

void ParticleRendererBase::SetInstanceAngleSingle(size_t index, float ang) {
  float *pVec = (float *)&instAngle_;
  pVec[index] = D3DXToRadian(ang);
}

ParticleRenderer2D::ParticleRenderer2D() {}

void ParticleRenderer2D::Render() {
  Graphics *graphics = Graphics::GetBase();

  size_t countRenderInstance = countInstance_;

  if (!graphics->isMainRenderLoop()) countRenderInstance = countInstancePrev_;
  if (countRenderInstance == 0U) return;

  size_t countIndex = std::min(vertexIndices_.size(), 65536U);
  if (countIndex == 0U) return;

  IDirect3DDevice9 *device = graphics->GetDevice();
  auto &camera = graphics->camera2D();
  auto &camera3D = graphics->camera();

  if (graphics->IsAllowRenderTargetChange()) {
    if (auto pRT = renderTarget_.lock())
      graphics->framebuffer(pRT);
    else
      graphics->framebuffer(nullptr);
  }

  bool bCamera = camera->isEnabled() && mCameraSensitive;

  device->SetTexture(0, mTexture ? mTexture->GetD3DTexture() : nullptr);

  {
    size_t countVertex = std::min(GetVertexCount(), 65536U);
    size_t countPrim = GetPrimitiveCount(countIndex);

    VertexBufferManager *bufferManager = VertexBufferManager::GetBase();
    ShaderLibrary *shaderManager = ShaderManager::GetBase()->GetRenderLib();

    VertexBuffer *vertexBuffer = bufferManager->GetVertexBufferTLX();
    auto instanceBuffer = bufferManager->GetInstancingVertexBuffer();
    auto indexBuffer = bufferManager->GetIndexBuffer();

    instanceBuffer->Expand(countRenderInstance);

    {
      BufferLockParameter lockParam = BufferLockParameter(D3DLOCK_DISCARD);

      lockParam.SetSource(vertex_, countVertex, sizeof(VERTEX_TLX));
      vertexBuffer->UpdateBuffer(&lockParam);

      lockParam.SetSource(instanceData_, countRenderInstance, sizeof(VERTEX_INSTANCE));
      instanceBuffer->UpdateBuffer(&lockParam);

      lockParam.SetSource(vertexIndices_, countIndex, sizeof(uint16_t));
      indexBuffer->UpdateBuffer(&lockParam);
    }

    device->SetVertexDeclaration(shaderManager->GetVertexDeclarationInstancedTLX());

    device->SetStreamSource(0, vertexBuffer->GetBuffer(), 0, sizeof(VERTEX_TLX));
#ifdef __L_USE_HWINSTANCING
    device->SetStreamSourceFreq(0, D3DSTREAMSOURCE_INDEXEDDATA | countRenderInstance);
    device->SetStreamSource(1, instanceBuffer->GetBuffer(), 0, sizeof(VERTEX_INSTANCE));
    device->SetStreamSourceFreq(1, D3DSTREAMSOURCE_INSTANCEDATA | 1U);
#endif

    device->SetIndices(indexBuffer->GetBuffer());

    {
      UINT countPass = 1;
      ID3DXEffect *effect = nullptr;

      if (mShader) {
        effect = mShader->GetEffect();
      } else {
        effect = shaderManager->GetInstancing2DShader();
        effect->SetTechnique(mTexture ? (dxObjParent_->GetBlendType() == MODE_BLEND_ALPHA_INV ? "RenderInv" : "Render")
                                      : "RenderNoTexture");
      }

      if (effect == nullptr) return;

      auto _SetParam = [&]() {
        D3DXHANDLE handle = nullptr;
        if (handle = effect->GetParameterBySemantic(nullptr, "WORLDVIEWPROJ")) {
          D3DXMATRIX mat;
          D3DXMatrixMultiply(&mat, &camera->matrix(), &graphics->viewportMatrix());
          effect->SetMatrix(handle, &mat);
        }
      };

      if (mShader) {
        if (mShader->LoadTechnique()) {
          mShader->LoadParameter();
          _SetParam();
        }
      } else {
        _SetParam();
      }

      effect->Begin(&countPass, 0);
      for (UINT iPass = 0; iPass < countPass; ++iPass) {
        effect->BeginPass(iPass);

#ifdef __L_USE_HWINSTANCING
        device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
#else
        for (UINT nInst = 0; nInst < countRenderInstance; ++nInst) {
          device->SetStreamSource(1, instanceBuffer->GetBuffer(), nInst * sizeof(VERTEX_INSTANCE), 0);
          device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
        }
#endif

        effect->EndPass();
      }
      effect->End();
    }

#ifdef __L_USE_HWINSTANCING
    device->SetStreamSourceFreq(0, 1);
    device->SetStreamSourceFreq(1, 1);
#endif
  }
}

void ParticleRenderer2D::Copy(RenderObject *_src) {
  Sprite2D::Copy(_src);
  CopyParticle((ParticleRendererBase *)_src);
}

ParticleRenderer3D::ParticleRenderer3D() {}

void ParticleRenderer3D::Render() {
  Graphics *graphics = Graphics::GetBase();

  size_t countRenderInstance = countInstance_;

  if (!graphics->isMainRenderLoop()) countRenderInstance = countInstancePrev_;
  if (countRenderInstance == 0U) return;

  size_t countIndex = std::min(vertexIndices_.size(), 65536U);
  if (countIndex == 0U) return;

  IDirect3DDevice9 *device = graphics->GetDevice();
  auto &camera = graphics->camera();
  auto &camera2D = graphics->camera2D();

  if (graphics->IsAllowRenderTargetChange()) {
    if (auto pRT = renderTarget_.lock())
      graphics->framebuffer(pRT);
    else
      graphics->framebuffer(nullptr);
  }

  device->SetTexture(0, mTexture ? mTexture->GetD3DTexture() : nullptr);

  {
    size_t countVertex = std::min(GetVertexCount(), 65536U);
    size_t countPrim = GetPrimitiveCount(countIndex);

    VertexBufferManager *bufferManager = VertexBufferManager::GetBase();
    ShaderLibrary *shaderManager = ShaderManager::GetBase()->GetRenderLib();

    auto vertexBuffer = bufferManager->GetVertexBufferLX();
    auto instanceBuffer = bufferManager->GetInstancingVertexBuffer();
    auto indexBuffer = bufferManager->GetIndexBuffer();

    instanceBuffer->Expand(countRenderInstance);

    {
      BufferLockParameter lockParam = BufferLockParameter(D3DLOCK_DISCARD);

      lockParam.SetSource(vertex_, countVertex, sizeof(VERTEX_LX));
      vertexBuffer->UpdateBuffer(&lockParam);

      lockParam.SetSource(instanceData_, countRenderInstance, sizeof(VERTEX_INSTANCE));
      instanceBuffer->UpdateBuffer(&lockParam);

      lockParam.SetSource(vertexIndices_, countIndex, sizeof(uint16_t));
      indexBuffer->UpdateBuffer(&lockParam);
    }

    device->SetVertexDeclaration(shaderManager->GetVertexDeclarationInstancedLX());

    device->SetStreamSource(0, vertexBuffer->GetBuffer(), 0, sizeof(VERTEX_LX));
#ifdef __L_USE_HWINSTANCING
    device->SetStreamSourceFreq(0, D3DSTREAMSOURCE_INDEXEDDATA | countRenderInstance);
    device->SetStreamSource(1, instanceBuffer->GetBuffer(), 0, sizeof(VERTEX_INSTANCE));
    device->SetStreamSourceFreq(1, D3DSTREAMSOURCE_INSTANCEDATA | 1U);
#endif

    device->SetIndices(indexBuffer->GetBuffer());

    {
      UINT countPass = 1;
      ID3DXEffect *effect = nullptr;

      if (mShader) {
        effect = mShader->GetEffect();
      } else {
        effect = shaderManager->GetInstancing3DShader();
        effect->SetTechnique(mTexture ? (dxObjParent_->GetBlendType() == MODE_BLEND_ALPHA_INV ? "RenderInv" : "Render")
                                      : "RenderNoTexture");
      }

      if (effect == nullptr) return;

      auto _SetParam = [&]() {
        VertexFogState *fogParam = graphics->fogState();

        bool bFog = graphics->isFogEnabled();
        graphics->fogMode(false);

        D3DXHANDLE handle = nullptr;
        if (handle = effect->GetParameterBySemantic(nullptr, "WORLD")) {
          if (bBillboard_)
            effect->SetMatrix(handle, &camera->GetViewTransposedMatrix());
          else
            effect->SetMatrix(handle, &camera->GetIdentity());
        }
        if (handle = effect->GetParameterBySemantic(nullptr, "VIEW"))
          effect->SetMatrix(handle, &camera->GetViewMatrix());
        if (handle = effect->GetParameterBySemantic(nullptr, "PROJECTION"))
          effect->SetMatrix(handle, &camera->GetProjectionMatrix());
        if (handle = effect->GetParameterBySemantic(nullptr, "VIEWPROJECTION"))
          effect->SetMatrix(handle, &camera->GetViewProjectionMatrix());
        if (handle = effect->GetParameterBySemantic(nullptr, "FOGENABLE")) effect->SetBool(handle, bFog);
        if (bFog) {
          if (handle = effect->GetParameterBySemantic(nullptr, "FOGCOLOR"))
            effect->SetFloatArray(handle, (FLOAT *)(&(fogParam->color)), 3);
          if (handle = effect->GetParameterBySemantic(nullptr, "FOGDIST"))
            effect->SetFloatArray(handle, (FLOAT *)(&(fogParam->clipRange)), 2);
        }
      };

      if (mShader) {
        if (mShader->LoadTechnique()) {
          mShader->LoadParameter();
          _SetParam();
        }
      } else {
        _SetParam();
      }

      effect->Begin(&countPass, 0);
      for (UINT iPass = 0; iPass < countPass; ++iPass) {
        effect->BeginPass(iPass);

#ifdef __L_USE_HWINSTANCING
        device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
#else
        for (UINT nInst = 0; nInst < countRenderInstance; ++nInst) {
          device->SetStreamSource(1, instanceBuffer->GetBuffer(), nInst * sizeof(VERTEX_INSTANCE), 0);
          device->DrawIndexedPrimitive(typePrimitive_, 0, 0, countVertex, 0, countPrim);
        }
#endif

        effect->EndPass();
      }
      effect->End();
    }

#ifdef __L_USE_HWINSTANCING
    device->SetStreamSourceFreq(0, 1);
    device->SetStreamSourceFreq(1, 1);
#endif
  }
}

void ParticleRenderer3D::Copy(RenderObject *_src) {
  Sprite3D::Copy(_src);
  CopyParticle((ParticleRendererBase *)_src);
}

//****************************************************************************
// DxMesh
//****************************************************************************
DxMeshData::DxMeshData() {
  manager_ = MeshManager::GetBase();
  bLoad_ = true;
}

DxMeshData::~DxMeshData() {}

DxMesh::DxMesh() {
  color_ = D3DCOLOR_ARGB(255, 255, 255, 255);
  bCoordinate2D_ = false;

  mLight.enable(true);
}

DxMesh::~DxMesh() { Release(); }

void DxMesh::Copy(RenderObject *_src) {
  RenderObject::Copy(_src);

  const auto src = (DxMesh *)_src;

  data_ = src->data_;
  color_ = src->color_;
}

shared_ptr<DxMeshData> DxMesh::_GetFromManager(const String &name) {
  return MeshManager::GetBase()->_GetMeshData(name);
}

void DxMesh::_AddManager(const String &name, shared_ptr<DxMeshData> data) {
  MeshManager::GetBase()->_AddMeshData(name, data);
}

void DxMesh::Release() {
  {
    MeshManager *manager = MeshManager::GetBase();
    Lock lock(manager->GetLock());
    if (data_) {
      if (manager->IsDataExists(data_->GetName())) {
        const long usageCount = data_.use_count();
        if (usageCount == 2) {
          manager->_ReleaseMeshData(data_->GetName());
        }
      }
      data_ = nullptr;
    }
  }
}

bool DxMesh::CreateFromFile(const String &path) {
  try {
    shared_ptr<FileReader> reader = FileManager::GetBase()->GetFileReader(path);
    if (reader == nullptr || !reader->Open())
      throw wexception(ErrorUtility::GetFileNotFoundErrorMessage(PathProperty::ReduceModuleDirectory(path), true));

    return CreateFromFileReader(reader);
  } catch (gstd::wexception &e) {
    String str = StringUtils::Format("DxMesh: Mesh load failed. [%s]\r\n\t%s",
                                             PathProperty::ReduceModuleDirectory(path).c_str(),
                                             e.what());
    Logger::WriteError(str);
  }
  return false;
}

bool DxMesh::CreateFromFileInLoadThread(const String &path, const int type) {
  bool res = false;
  {
    Lock lock(MeshManager::GetBase()->GetLock());
    if (data_) Release();
    MeshManager *manager = MeshManager::GetBase();
    shared_ptr<DxMesh> mesh = manager->CreateFromFileInLoadThread(path, type);
    if (mesh) data_ = mesh->data_;
    res = data_ != nullptr;
  }

  return res;
}

//****************************************************************************
// MeshManager
//****************************************************************************
MeshManager *MeshManager::thisBase_ = nullptr;

MeshManager::MeshManager() {}

MeshManager::~MeshManager() {
  this->Clear();
  FileManager::GetBase()->RemoveLoadThreadListener(this);
  panelInfo_ = nullptr;
  thisBase_ = nullptr;
}

bool MeshManager::Initialize() {
  thisBase_ = this;
  FileManager::GetBase()->AddLoadThreadListener(this);
  return true;
}

void MeshManager::Clear() {
  {
    Lock lock(lock_);
    mapMesh_.clear();
    mapMeshData_.clear();
  }
}

void MeshManager::_AddMeshData(const String &name, shared_ptr<DxMeshData> data) {
  {
    Lock lock(lock_);
    if (!IsDataExists(name)) {
      mapMeshData_[name] = data;
    }
  }
}

shared_ptr<DxMeshData> MeshManager::_GetMeshData(const String &name) {
  shared_ptr<DxMeshData> res = nullptr;
  {
    Lock lock(lock_);

    const auto itr = mapMeshData_.find(name);
    if (itr != mapMeshData_.end()) {
      res = itr->second;
    }
  }
  return res;
}

void MeshManager::_ReleaseMeshData(const String &name) {
  {
    Lock lock(lock_);

    const auto itr = mapMeshData_.find(name);
    if (itr != mapMeshData_.end()) {
      mapMeshData_.erase(itr);
      Logger::WriteTop(StringUtils::Format("MeshManager: Mesh released. [%s]",
                                             PathProperty::ReduceModuleDirectory(name).c_str()));
    }
  }
}

void MeshManager::Add(const String &name, shared_ptr<DxMesh> mesh) {
  {
    Lock lock(lock_);
    const bool bExist = mapMesh_.find(name) != mapMesh_.end();
    if (!bExist) {
      mapMesh_[name] = mesh;
    }
  }
}

void MeshManager::Release(const String &name) {
  {
    Lock lock(lock_);
    mapMesh_.erase(name);
  }
}

bool MeshManager::IsDataExists(const String &name) {
  bool res = false;
  {
    Lock lock(lock_);
    res = mapMeshData_.find(name) != mapMeshData_.end();
  }
  return res;
}

shared_ptr<DxMesh> MeshManager::CreateFromFileInLoadThread(const String &path, int type) {
  shared_ptr<DxMesh> res;
  {
    Lock lock(lock_);

    const auto itrMesh = mapMesh_.find(path);
    if (itrMesh != mapMesh_.end()) {
      res = itrMesh->second;
    } else {
      // if (type == MESH_ELFREINA) res = std::make_shared<ElfreinaMesh>();
      // else if (type == MESH_METASEQUOIA) res = std::make_shared<MetasequoiaMesh>();
      res = make_shared<MetasequoiaMesh>();

      auto itrData = mapMeshData_.find(path);
      if (itrData == mapMeshData_.end()) {
        shared_ptr<DxMeshData> data = nullptr;
        // if (type == MESH_ELFREINA) data = std::make_shared<ElfreinaMeshData>();
        // else if (type == MESH_METASEQUOIA) data = std::make_shared<MetasequoiaMeshData>();
        data = make_shared<MetasequoiaMeshData>();

        itrData = mapMeshData_.insert(std::pair<String, shared_ptr<DxMeshData>>(path, data)).first;

        data->manager_ = this;
        data->name_ = path;
        data->bLoad_ = false;

        shared_ptr<FileManager::LoadObject> source = res;
        shared_ptr<FileManager::LoadThreadEvent> event(new FileManager::LoadThreadEvent(this, path, res));
        FileManager::GetBase()->AddLoadThreadEvent(event);
      }

      res->data_ = itrData->second;
    }
  }
  return res;
}

void MeshManager::CallFromLoadThread(shared_ptr<FileManager::LoadThreadEvent> event) {
  const String &path = event->GetPath();
  {
    Lock lock(lock_);
    shared_ptr<DxMesh> mesh = std::dynamic_pointer_cast<DxMesh>(event->GetSource());
    if (mesh == nullptr) return;

    shared_ptr<DxMeshData> data = mesh->data_;
    if (data->bLoad_) return;

    const String pathReduce = PathProperty::ReduceModuleDirectory(path);

    bool res = false;
    shared_ptr<FileReader> reader = FileManager::GetBase()->GetFileReader(path);
    if (reader != nullptr && reader->Open()) res = data->CreateFromFileReader(reader);

    if (res) {
      Logger::WriteTop(StringUtils::Format("MeshManager(LT): Mesh loaded. [%s]", pathReduce.c_str()));
    } else {
      Logger::WriteError(StringUtils::Format("MeshManager(LT): Failed to load mesh \"%s\"", pathReduce.c_str()));
    }
    data->bLoad_ = true;
  }
}

//****************************************************************************
// DxMeshInfoPanel
//****************************************************************************
DxMeshInfoPanel::DxMeshInfoPanel() {}

void DxMeshInfoPanel::Initialize(const String &name) { ILoggerPanel::Initialize(name); }

void DxMeshInfoPanel::Update() {
  MeshManager *manager = MeshManager::GetBase();
  if (manager == nullptr) return;

  {
    Lock lock(Logger::GetTop()->GetLock());

    auto &mapData = manager->mapMeshData_;
    listDisplay_.resize(mapData.size());

    int iMesh = 0;
    for (auto &[path, data] : mapData) {
      const int usageCount = data.use_count();

      String fileName = PathProperty::GetFileName(path);
      String pathReduce = PathProperty::ReduceModuleDirectory(path);

      const MeshDisplay displayData = {(uintptr_t)data.get(),
                                       StringUtils::FromAddress((uintptr_t)data.get()),
                                       STR_MULTI(fileName),
                                       STR_MULTI(pathReduce),
                                       usageCount};

      listDisplay_[iMesh++] = displayData;
    }

    // Sort new data as well
    if (MeshDisplay::imguiSortSpecs) {
      if (listDisplay_.size() > 1) {
        std::sort(listDisplay_.begin(), listDisplay_.end(), MeshDisplay::Compare);
      }
    }
  }
}

void DxMeshInfoPanel::ProcessGui() {
  Logger *parent = Logger::GetTop();

  const float ht = ImGui::GetContentRegionAvail().y;

  if (ImGui::BeginChild("pmesh_child_table", ImVec2(0, ht), false, ImGuiWindowFlags_HorizontalScrollbar)) {
    const ImGuiTableFlags flags = ImGuiTableFlags_Reorderable | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollX |
                                  ImGuiTableFlags_ScrollY | ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_Sortable /*| ImGuiTableFlags_SortMulti*/;

    if (ImGui::BeginTable("pmesh_table", 4, flags)) {
      ImGui::TableSetupScrollFreeze(0, 1);

      constexpr auto sortDef = ImGuiTableColumnFlags_DefaultSort, sortNone = ImGuiTableColumnFlags_NoSort;
      constexpr auto colFlags = ImGuiTableColumnFlags_WidthStretch;
      ImGui::TableSetupColumn("Address", sortDef, 0, MeshDisplay::Address);
      ImGui::TableSetupColumn("Name", colFlags | sortDef, 160, MeshDisplay::Name);
      ImGui::TableSetupColumn("Path", colFlags | sortDef, 200, MeshDisplay::FullPath);
      ImGui::TableSetupColumn("Uses", sortDef, 0, MeshDisplay::Uses);

      ImGui::TableHeadersRow();

      if (ImGuiTableSortSpecs *specs = ImGui::TableGetSortSpecs()) {
        if (specs->SpecsDirty) {
          MeshDisplay::imguiSortSpecs = specs;
          if (listDisplay_.size() > 1) {
            std::sort(listDisplay_.begin(), listDisplay_.end(), MeshDisplay::Compare);
          }
          // MeshDisplay::imguiSortSpecs = nullptr;

          specs->SpecsDirty = false;
        }
      }

      {
        ImGui::PushFont(parent->GetFont("Arial15"));

#define _SETCOL(_i, _s)                                                                                                \
  ImGui::TableSetColumnIndex(_i);                                                                                      \
  ImGui::Text((_s).c_str());

        ImGuiListClipper clipper;
        clipper.Begin(listDisplay_.size());
        while (clipper.Step()) {
          for (size_t i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const MeshDisplay &item = listDisplay_[i];

            ImGui::TableNextRow();

            _SETCOL(0, item.strAddress);

            _SETCOL(1, item.fileName);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(item.fileName.c_str());

            _SETCOL(2, item.fullPath);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(item.fullPath.c_str());

            _SETCOL(3, std::to_string(item.usageCount));
          }
        }

        ImGui::PopFont();

#undef _SETCOL
      }

      ImGui::EndTable();
    }
  }
  ImGui::EndChild();
}

const ImGuiTableSortSpecs *DxMeshInfoPanel::MeshDisplay::imguiSortSpecs = nullptr;

bool DxMeshInfoPanel::MeshDisplay::Compare(const MeshDisplay &a, const MeshDisplay &b) {
  for (int i = 0; i < imguiSortSpecs->SpecsCount; ++i) {
    const ImGuiTableColumnSortSpecs *spec = &imguiSortSpecs->Specs[i];

    int rcmp = 0;

#define CASE_SORT(_id, _l, _r)                                                                                         \
  case _id: {                                                                                                          \
    if (_l != _r) rcmp = (_l < _r) ? 1 : -1;                                                                           \
    break;                                                                                                             \
  }

    switch ((Column)spec->ColumnUserID) {
      CASE_SORT(Column::Address, a.address, b.address);
    case Name:
      rcmp = a.fileName.compare(b.fileName);
      break;
    case FullPath:
      rcmp = a.fullPath.compare(b.fullPath);
      break;
      CASE_SORT(Column::Uses, a.usageCount, b.usageCount);
    }

#undef CASE_SORT

    if (rcmp != 0) {
      return spec->SortDirection == ImGuiSortDirection_Ascending ? rcmp < 0 : rcmp > 0;
    }
  }

  return a.address < b.address;
}
