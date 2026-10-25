#pragma once

#include "gstd/ScriptClient.hpp"

#include "DxObject.hpp"

namespace danmakufu {
//****************************************************************************
// DxScriptResourceCache
//****************************************************************************
class DxScriptResourceCache {
  static DxScriptResourceCache *base_;

public:
  BTreeMap<String, Rc<Texture>> mapTexture;
  BTreeMap<String, Rc<Mesh>> mapMesh;
  BTreeMap<String, Rc<Program>> mapShader;

public:
  DxScriptResourceCache();

  static DxScriptResourceCache *GetBase() { return base_; }

  void ClearResource();

  Rc<Texture> GetTexture(const String &name);
  Rc<Mesh> GetMesh(const String &name);
  Rc<Program> GetShader(const String &name);
};

//*******************************************************************
// DxScript
//*******************************************************************
class DxScript : public gstd::ScriptClientBase {
public:
  enum {
    ID_INVALID = -1,

    // Numerically the Win32 code page ids (CP_ACP, CP_UTF8, ...) that scripts have always seen.
    CODE_ACP = 0,
    CODE_UTF8 = 65001,
    CODE_UTF16LE = 65002,
    CODE_UTF16BE = 65003,
  };

  static double g_posInvalidX_;
  static double g_posInvalidY_;
  static double g_posInvalidZ_;

protected:
  Rc<DxScriptObjectManager> objManager_;

  DxScriptResourceCache *pResouceCache_;

public:
  DxScript();
  virtual ~DxScript();

  void SetObjectManager(Rc<DxScriptObjectManager> manager) { objManager_ = manager; }

  Rc<DxScriptObjectManager> GetObjectManager() { return objManager_; }

  void SetMaxObject(size_t size) { objManager_->SetMaxObject(size); }

  // SetRenderBucketCapacity is gone: sub-layers grow on demand now (RenderLayerStack), there's no
  // fixed capacity to configure.

  virtual int AddObject(Rc<DxScriptObjectBase> obj, bool bActivate = true);

  virtual void ActivateObject(int id, bool bActivate) { objManager_->ActivateObject(id, bActivate); }

  Rc<DxScriptObjectBase> GetObject(int id) { return objManager_->GetObject(id); }

  DxScriptObjectBase *GetObjectPointer(int id) { return objManager_->GetObjectPointer(id); }

  template <class T> T *GetObjectPointerAs(int id) { return dynamic_cast<T *>(GetObjectPointer(id)); }

  virtual void DeleteObject(int id) { objManager_->DeleteObject(id); }

  void ClearObject() { objManager_->ClearObject(); }

  virtual void WorkObject() { objManager_->WorkObject(); }

  virtual void RenderObject() { objManager_->RenderObject(); }

  //------------------------------------------------------------------------------------------

  // Use C# Matrix classes instead (NOTE: C# matrices are row-major)
  // DNH_FUNCAPI_DECL_(Func_MatrixIdentity);
  // DNH_FUNCAPI_DECL_(Func_MatrixInverse);
  // DNH_FUNCAPI_DECL_(Func_MatrixAdd);
  // DNH_FUNCAPI_DECL_(Func_MatrixSubtract);
  // DNH_FUNCAPI_DECL_(Func_MatrixMultiply);
  // DNH_FUNCAPI_DECL_(Func_MatrixDivide);
  // DNH_FUNCAPI_DECL_(Func_MatrixTranspose);
  // DNH_FUNCAPI_DECL_(Func_MatrixDeterminant);
  // DNH_FUNCAPI_DECL_(Func_MatrixLookatLH);
  // DNH_FUNCAPI_DECL_(Func_MatrixLookatRH);
  // DNH_FUNCAPI_DECL_(Func_MatrixTransformVector);
  // DNH_FUNCAPI_DECL_(Func_MatrixRotate);

  // Dx関数：システム系
  static gstd::value Func_InstallFont(gstd::script_machine *machine, int argc, const gstd::value *argv);

  // Dx関数：音声系

  // Dx関数：キー系

  // Dx関数：描画系
  DNH_FUNCAPI_DECL_(Func_GetCoordinateScalingFactor);

  DNH_FUNCAPI_DECL_(Func_SetWindowedDisplayShader);
  DNH_FUNCAPI_DECL_(Func_SetFullscreenDisplayShader);

  static gstd::value Func_RemoveTexture(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_SetFogEnable(gstd::script_machine *machine, int argc, const gstd::value *argv);

  DNH_FUNCAPI_DECL_(Func_LoadShader);
  DNH_FUNCAPI_DECL_(Func_RemoveShader);
  static gstd::value Func_SetShader(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_SetShaderI(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ResetShader(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ResetShaderI(gstd::script_machine *machine, int argc, const gstd::value *argv);

  DNH_FUNCAPI_DECL_(Func_LoadMesh);
  DNH_FUNCAPI_DECL_(Func_RemoveMesh);

  // Dx関数：カメラ3D
  // DNH_FUNCAPI_DECL_(Func_SetCameraPosEye);




  // Dx関数：カメラ2D

  // Dx関数：その他

  // Intersection
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Point_Polygon);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Point_Circle);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Point_Ellipse);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Point_Line);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Point_RegularPolygon);

  DNH_FUNCAPI_DECL_(Func_IsIntersected_Circle_Polygon);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Circle_Circle);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Circle_Ellipse);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Circle_RegularPolygon);

  DNH_FUNCAPI_DECL_(Func_IsIntersected_Line_Polygon);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Line_Circle);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Line_Ellipse);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Line_Line);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Line_RegularPolygon);

  DNH_FUNCAPI_DECL_(Func_IsIntersected_Polygon_Polygon);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Polygon_Ellipse);
  DNH_FUNCAPI_DECL_(Func_IsIntersected_Polygon_RegularPolygon);

  // Color
  DNH_FUNCAPI_DECL_(Func_ColorARGBToHex);

  // Other stuff
  DNH_FUNCAPI_DECL_(Func_SetInvalidPositionReturn);

  // Dx関数：オブジェクト操作(共通)
  DNH_FUNCAPI_DECL_(Func_Obj_Create);
  static gstd::value Func_Obj_Delete(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_IsDeleted(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_IsExists(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_SetVisible(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_IsVisible(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_SetRenderLayer(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_GetRenderLayer(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_GetRenderSubLayer(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_Obj_GetType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_Obj_GetExistFrame);
  DNH_FUNCAPI_DECL_(Func_Obj_GetParentScriptID);
  DNH_FUNCAPI_DECL_(Func_Obj_SetParentScriptID);
  DNH_FUNCAPI_DECL_(Func_Obj_Clone);

#define DEFINE_OBJVALUE_FUNC(name) template <bool INTEGER> DNH_FUNCAPI_DECL_(name);
  DEFINE_OBJVALUE_FUNC(Func_Obj_GetValue);
  DEFINE_OBJVALUE_FUNC(Func_Obj_SetValue);
  DEFINE_OBJVALUE_FUNC(Func_Obj_DeleteValue);
  DEFINE_OBJVALUE_FUNC(Func_Obj_IsValueExists);
  DEFINE_OBJVALUE_FUNC(Func_Obj_GetValueCount);
  DEFINE_OBJVALUE_FUNC(Func_Obj_CopyValueTable);
#undef DEFINE_OBJVALUE_FUNC

  // Dx関数：オブジェクト操作(RenderObject)
  static gstd::value Func_ObjRender_SetX(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetY(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetPosition(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetAngleX(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetAngleY(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetAngleZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetAngleXYZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetScaleX(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetScaleY(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetScaleZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetScaleXYZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_ObjRender_GetColor);
  DNH_FUNCAPI_DECL_(Func_ObjRender_GetColorHex);
  static gstd::value Func_ObjRender_SetAlpha(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetBlendType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetX(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetY(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetAngleX(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetAngleY(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetAngleZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetScaleX(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetScaleY(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetScaleZ(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetZWrite(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetZTest(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetFogEnable(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetCullingMode(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetRelativeObject(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_SetPermitCamera(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjRender_GetBlendType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_ObjRender_SetTextureFilterMin);
  DNH_FUNCAPI_DECL_(Func_ObjRender_SetTextureFilterMag);
  DNH_FUNCAPI_DECL_(Func_ObjRender_SetTextureFilterMip);
  DNH_FUNCAPI_DECL_(Func_ObjRender_SetTextureFilter);
  DNH_FUNCAPI_DECL_(Func_ObjRender_SetVertexShaderRenderingMode);
  DNH_FUNCAPI_DECL_(Func_ObjRender_SetEnableDefaultTransformMatrix);

  // Dx関数：オブジェクト操作(ShaderObject)
  static gstd::value Func_ObjShader_Create(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetShaderF(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetShaderO(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_ResetShader(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetTechnique(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_ObjShader_ValidateTechnique);
  DNH_FUNCAPI_DECL_(Func_ObjShader_SetInt);
  DNH_FUNCAPI_DECL_(Func_ObjShader_SetIntArray);
  static gstd::value Func_ObjShader_SetFloat(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetFloatArray(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetVector(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetMatrix(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetMatrixArray(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjShader_SetTexture(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetInt);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetIntArray);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetFloat);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetFloatArray);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetVector);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetMatrix);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetMatrixArray);
  DNH_FUNCAPI_DECL_(Func_ObjShader_GetTexture);

  // Dx関数：オブジェクト操作(PrimitiveObject)
  static gstd::value Func_ObjPrimitive_Create(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjPrimitive_SetPrimitiveType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjPrimitive_GetPrimitiveType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjPrimitive_SetVertexCount(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjPrimitive_GetVertexCount(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjPrimitive_SetVertexPosition(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjPrimitive_SetVertexUV(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjPrimitive_SetVertexAlpha(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_ObjPrimitive_GetVertexColor);
  DNH_FUNCAPI_DECL_(Func_ObjPrimitive_GetVertexColorHex);
  static gstd::value
  Func_ObjPrimitive_GetVertexPosition(gstd::script_machine *machine, int argc, const gstd::value *argv);

  // Dx関数：オブジェクト操作(Sprite2D)

  // Dx関数：オブジェクト操作(SpriteList2D)
  static gstd::value Func_ObjSpriteList2D_AddVertex(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjSpriteList2D_CloseVertex(gstd::script_machine *machine, int argc, const gstd::value *argv);

  // Dx関数：オブジェクト操作(Sprite3D)

  // Dx関数：オブジェクト操作(TrajectoryObject3D)
  static gstd::value
  Func_ObjTrajectory3D_SetInitialPoint(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjTrajectory3D_SetAlphaVariation(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjTrajectory3D_SetComplementCount(gstd::script_machine *machine, int argc, const gstd::value *argv);

  // DxScriptParticleListObject
  DNH_FUNCAPI_DECL_(Func_ObjParticleList_Create);

  // Dx関数：オブジェクト操作(DxMesh)
  static gstd::value Func_ObjMesh_Create(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjMesh_Load(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjMesh_SetColor(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjMesh_SetAlpha(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjMesh_SetAnimation(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjMesh_SetCoordinate2D(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjMesh_GetPath(gstd::script_machine *machine, int argc, const gstd::value *argv);

  // Dx関数：テキスト操作(Text)
  static gstd::value Func_ObjText_Create(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetText(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetFontType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetFontSize(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetFontBold(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_ObjText_SetFontWeight);
  static gstd::value Func_ObjText_SetFontBorderWidth(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetFontBorderType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetMaxWidth(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetMaxHeight(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetLinePitch(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_SetSidePitch(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_ObjText_SetFixedWidth);
  static gstd::value Func_ObjText_SetAutoTransCenter(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjText_SetHorizontalAlignment(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjText_SetVerticalAlignment(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value
  Func_ObjText_SetSyntacticAnalysis(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_GetText(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_GetTextLengthCU(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_GetTextLengthCUL(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_GetTotalWidth(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_ObjText_GetTotalHeight(gstd::script_machine *machine, int argc, const gstd::value *argv);

  // Dx関数：音声操作(DxSoundObject)
};
} // namespace danmakufu