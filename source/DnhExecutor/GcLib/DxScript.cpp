
#include "DxScript.hpp"

#include "../Graphics/Camera.hpp"
#include "../Graphics/Graphics.hpp"
#include "../Graphics/Mesh.hpp"
#include "../Input/ReplayInputManager.hpp"
#include "DxObject.hpp"
#include "DxUtility.hpp"

using namespace gstd;
using namespace danmakufu;

//****************************************************************************
// DxScriptResourceCache
//****************************************************************************
DxScriptResourceCache *DxScriptResourceCache::base_ = nullptr;

DxScriptResourceCache::DxScriptResourceCache() {
  if (base_) throw Exception("DxScriptResourceCache already instantiated");
  base_ = this;
}

void DxScriptResourceCache::ClearResource() {
  mapTexture.clear();
  mapMesh.clear();
  mapShader.clear();
}

Rc<Texture> DxScriptResourceCache::GetTexture(const String &name) {
  auto itr = mapTexture.find(name);
  if (itr != mapTexture.end()) return itr->second;
  return nullptr;
}

Rc<Mesh> DxScriptResourceCache::GetMesh(const String &name) {
  auto itr = mapMesh.find(name);
  if (itr != mapMesh.end()) return itr->second;
  return nullptr;
}

Rc<Program> DxScriptResourceCache::GetShader(const String &name) {
  auto itr = mapShader.find(name);
  if (itr != mapShader.end()) return itr->second;
  return nullptr;
}

//****************************************************************************
// DxScript
//****************************************************************************
static const Vec<function> dxFunction = {
  // Matrix operations

  // Sound functions

  // Input functions

  // Graphics functions

  {"SetWindowedDisplayShader", DxScript::Func_SetWindowedDisplayShader, 1},
  {"SetFullscreenDisplayShader", DxScript::Func_SetFullscreenDisplayShader, 1},

  {"RemoveTexture", DxScript::Func_RemoveTexture, 1},



  // Fog
  {"SetFogEnable", DxScript::Func_SetFogEnable, 1},

  // Font functions
  {"InstallFont", DxScript::Func_InstallFont, 1},

  // Shader functions
  {"LoadShader", DxScript::Func_LoadShader, 1},
  {"RemoveShader", DxScript::Func_RemoveShader, 1},
  {"SetShader", DxScript::Func_SetShader, 3},
  {"SetShaderI", DxScript::Func_SetShaderI, 3},
  {"ResetShader", DxScript::Func_ResetShader, 2},
  {"ResetShaderI", DxScript::Func_ResetShaderI, 2},

  // Mesh functions
  {"LoadMesh", DxScript::Func_LoadMesh, 1},
  {"RemoveMesh", DxScript::Func_RemoveMesh, 1},

  // 3D camera functions

  // 2D camera functions

  // Position functions

  // Intersection checking functions
  {"IsIntersected_Point_Polygon", DxScript::Func_IsIntersected_Point_Polygon, 3},
  {"IsIntersected_Point_Circle", DxScript::Func_IsIntersected_Point_Circle, 5},
  {"IsIntersected_Point_Ellipse", DxScript::Func_IsIntersected_Point_Ellipse, 6},
  {"IsIntersected_Point_Line", DxScript::Func_IsIntersected_Point_Line, 7},
  {"IsIntersected_Point_RegularPolygon", DxScript::Func_IsIntersected_Point_RegularPolygon, 7},

  {"IsIntersected_Circle_Polygon", DxScript::Func_IsIntersected_Circle_Polygon, 4},
  {"IsIntersected_Circle_Circle", DxScript::Func_IsIntersected_Circle_Circle, 6},
  {"IsIntersected_Circle_Ellipse", DxScript::Func_IsIntersected_Circle_Ellipse, 7},
  {"IsIntersected_Circle_RegularPolygon", DxScript::Func_IsIntersected_Circle_RegularPolygon, 8},

  {"IsIntersected_Line_Polygon", DxScript::Func_IsIntersected_Line_Polygon, 6},
  {"IsIntersected_Line_Circle", DxScript::Func_IsIntersected_Line_Circle, 8},
  {"IsIntersected_Line_Ellipse", DxScript::Func_IsIntersected_Line_Ellipse, 9},
  {"IsIntersected_Line_Line", DxScript::Func_IsIntersected_Line_Line, 10},
  {"IsIntersected_Line_RegularPolygon", DxScript::Func_IsIntersected_Line_RegularPolygon, 10},

  {"IsIntersected_Polygon_Polygon", DxScript::Func_IsIntersected_Polygon_Polygon, 2},
  {"IsIntersected_Polygon_Ellipse", DxScript::Func_IsIntersected_Polygon_Ellipse, 5},
  {"IsIntersected_Polygon_RegularPolygon", DxScript::Func_IsIntersected_Polygon_RegularPolygon, 6},

  // Color conversion functions
  {"ColorARGBToHex", DxScript::Func_ColorARGBToHex, 4},
  {"ColorARGBToHex", DxScript::Func_ColorARGBToHex, 1}, // Overloaded

  // Other stuff
  {"SetInvalidPositionReturn", DxScript::Func_SetInvalidPositionReturn, 2},

  // Base object functions
  {"Obj_Create", DxScript::Func_Obj_Create, 0},
  {"Obj_Delete", DxScript::Func_Obj_Delete, 1},
  {"Obj_IsDeleted", DxScript::Func_Obj_IsDeleted, 1},
  {"Obj_IsExists", DxScript::Func_Obj_IsExists, 1},
  {"Obj_SetVisible", DxScript::Func_Obj_SetVisible, 2},
  {"Obj_IsVisible", DxScript::Func_Obj_IsVisible, 1},
  {"Obj_SetRenderLayer", DxScript::Func_Obj_SetRenderLayer, 3},
  {"Obj_GetRenderLayer", DxScript::Func_Obj_GetRenderLayer, 1},
  {"Obj_GetRenderSubLayer", DxScript::Func_Obj_GetRenderSubLayer, 1},

  {"Obj_GetType", DxScript::Func_Obj_GetType, 1},
  {"Obj_GetExistFrame", DxScript::Func_Obj_GetExistFrame, 1},
  {"Obj_GetParentScriptID", DxScript::Func_Obj_GetParentScriptID, 1},
  {"Obj_SetParentScriptID", DxScript::Func_Obj_SetParentScriptID, 1},
  {"Obj_SetParentScriptID", DxScript::Func_Obj_SetParentScriptID, 2}, // Overloaded
  {"Obj_Clone", DxScript::Func_Obj_Clone, 1},

  {"Obj_GetValue", DxScript::Func_Obj_GetValue<false>, 2},
  {"Obj_GetValue", DxScript::Func_Obj_GetValue<false>, 3},
  {"Obj_GetValueD", DxScript::Func_Obj_GetValue<false>, 3},
  {"Obj_SetValue", DxScript::Func_Obj_SetValue<false>, 3},
  {"Obj_DeleteValue", DxScript::Func_Obj_DeleteValue<false>, 2},
  {"Obj_IsValueExists", DxScript::Func_Obj_IsValueExists<false>, 2},
  {"Obj_CopyValueTable", DxScript::Func_Obj_CopyValueTable<false>, 3},

  {"Obj_GetValueI", DxScript::Func_Obj_GetValue<true>, 2},
  {"Obj_GetValueI", DxScript::Func_Obj_GetValue<true>, 3},
  {"Obj_GetValueDI", DxScript::Func_Obj_GetValue<true>, 3},
  {"Obj_SetValueI", DxScript::Func_Obj_SetValue<true>, 3},
  {"Obj_DeleteValueI", DxScript::Func_Obj_DeleteValue<true>, 2},
  {"Obj_IsValueExistsI", DxScript::Func_Obj_IsValueExists<true>, 2},
  {"Obj_CopyValueTableI", DxScript::Func_Obj_CopyValueTable<true>, 3},

  // Render object functions
  {"ObjRender_SetX", DxScript::Func_ObjRender_SetX, 2},
  {"ObjRender_SetY", DxScript::Func_ObjRender_SetY, 2},
  {"ObjRender_SetZ", DxScript::Func_ObjRender_SetZ, 2},
  {"ObjRender_SetPosition", DxScript::Func_ObjRender_SetPosition, 4},
  {"ObjRender_SetAngleX", DxScript::Func_ObjRender_SetAngleX, 2},
  {"ObjRender_SetAngleY", DxScript::Func_ObjRender_SetAngleY, 2},
  {"ObjRender_SetAngleZ", DxScript::Func_ObjRender_SetAngleZ, 2},
  {"ObjRender_SetAngleXYZ", DxScript::Func_ObjRender_SetAngleXYZ, 4},
  {"ObjRender_SetScaleX", DxScript::Func_ObjRender_SetScaleX, 2},
  {"ObjRender_SetScaleY", DxScript::Func_ObjRender_SetScaleY, 2},
  {"ObjRender_SetScaleZ", DxScript::Func_ObjRender_SetScaleZ, 2},
  {"ObjRender_SetScaleXYZ", DxScript::Func_ObjRender_SetScaleXYZ, 4},
  {"ObjRender_SetScaleXYZ", DxScript::Func_ObjRender_SetScaleXYZ, 2}, // Overloaded
  {"ObjRender_GetColor", DxScript::Func_ObjRender_GetColor, 1},
  {"ObjRender_GetColorHex", DxScript::Func_ObjRender_GetColorHex, 1},
  {"ObjRender_SetAlpha", DxScript::Func_ObjRender_SetAlpha, 2},
  {"ObjRender_SetBlendType", DxScript::Func_ObjRender_SetBlendType, 2},
  {"ObjRender_GetBlendType", DxScript::Func_ObjRender_GetBlendType, 1},
  {"ObjRender_GetX", DxScript::Func_ObjRender_GetX, 1},
  {"ObjRender_GetY", DxScript::Func_ObjRender_GetY, 1},
  {"ObjRender_GetZ", DxScript::Func_ObjRender_GetZ, 1},
  {"ObjRender_GetAngleX", DxScript::Func_ObjRender_GetAngleX, 1},
  {"ObjRender_GetAngleY", DxScript::Func_ObjRender_GetAngleY, 1},
  {"ObjRender_GetAngleZ", DxScript::Func_ObjRender_GetAngleZ, 1},
  {"ObjRender_GetScaleX", DxScript::Func_ObjRender_GetScaleX, 1},
  {"ObjRender_GetScaleY", DxScript::Func_ObjRender_GetScaleY, 1},
  {"ObjRender_GetScaleZ", DxScript::Func_ObjRender_GetScaleZ, 1},
  {"ObjRender_SetZWrite", DxScript::Func_ObjRender_SetZWrite, 2},
  {"ObjRender_SetZTest", DxScript::Func_ObjRender_SetZTest, 2},
  {"ObjRender_SetFogEnable", DxScript::Func_ObjRender_SetFogEnable, 2},
  {"ObjRender_SetCullingMode", DxScript::Func_ObjRender_SetCullingMode, 2},
  {"ObjRender_SetRelativeObject", DxScript::Func_ObjRender_SetRelativeObject, 2},
  {"ObjRender_SetPermitCamera", DxScript::Func_ObjRender_SetPermitCamera, 2},
  {"ObjRender_SetTextureFilterMin", DxScript::Func_ObjRender_SetTextureFilterMin, 2},
  {"ObjRender_SetTextureFilterMag", DxScript::Func_ObjRender_SetTextureFilterMag, 2},
  {"ObjRender_SetTextureFilterMip", DxScript::Func_ObjRender_SetTextureFilterMip, 2},
  {"ObjRender_SetTextureFilter", DxScript::Func_ObjRender_SetTextureFilter, 4},
  {"ObjRender_SetVertexShaderRenderingMode", DxScript::Func_ObjRender_SetVertexShaderRenderingMode, 2},
  {"ObjRender_SetEnableDefaultTransformMatrix", DxScript::Func_ObjRender_SetEnableDefaultTransformMatrix, 2},

  // Shader object functions
  {"ObjShader_Create", DxScript::Func_ObjShader_Create, 0},
  {"ObjShader_SetShaderF", DxScript::Func_ObjShader_SetShaderF, 2},
  {"ObjShader_SetShaderO", DxScript::Func_ObjShader_SetShaderO, 2},
  {"ObjShader_ResetShader", DxScript::Func_ObjShader_ResetShader, 1},
  {"ObjShader_SetTechnique", DxScript::Func_ObjShader_SetTechnique, 2},
  {"ObjShader_ValidateTechnique", DxScript::Func_ObjShader_ValidateTechnique, 2},
  {"ObjShader_SetInt", DxScript::Func_ObjShader_SetInt, 3},
  {"ObjShader_SetIntArray", DxScript::Func_ObjShader_SetIntArray, 3},
  {"ObjShader_SetFloat", DxScript::Func_ObjShader_SetFloat, 3},
  {"ObjShader_SetFloatArray", DxScript::Func_ObjShader_SetFloatArray, 3},
  {"ObjShader_SetVector", DxScript::Func_ObjShader_SetVector, 6},
  {"ObjShader_SetMatrix", DxScript::Func_ObjShader_SetMatrix, 3},
  {"ObjShader_SetMatrixArray", DxScript::Func_ObjShader_SetMatrixArray, 3},
  {"ObjShader_SetTexture", DxScript::Func_ObjShader_SetTexture, 3},
  {"ObjShader_GetInt", DxScript::Func_ObjShader_GetInt, 2},
  {"ObjShader_GetIntArray", DxScript::Func_ObjShader_GetIntArray, 2},
  {"ObjShader_GetFloat", DxScript::Func_ObjShader_GetFloat, 2},
  {"ObjShader_GetFloatArray", DxScript::Func_ObjShader_GetFloatArray, 2},
  {"ObjShader_GetVector", DxScript::Func_ObjShader_GetVector, 2},
  {"ObjShader_GetMatrix", DxScript::Func_ObjShader_GetMatrix, 2},
  {"ObjShader_GetMatrixArray", DxScript::Func_ObjShader_GetMatrixArray, 2},
  {"ObjShader_GetTexture", DxScript::Func_ObjShader_GetTexture, 2},

  // Primitive object functions
  {"ObjPrim_Create", DxScript::Func_ObjPrimitive_Create, 1},
  {"ObjPrim_SetPrimitiveType", DxScript::Func_ObjPrimitive_SetPrimitiveType, 2},
  {"ObjPrim_GetPrimitiveType", DxScript::Func_ObjPrimitive_GetPrimitiveType, 1},
  {"ObjPrim_SetVertexCount", DxScript::Func_ObjPrimitive_SetVertexCount, 2},
  {"ObjPrim_GetVertexCount", DxScript::Func_ObjPrimitive_GetVertexCount, 1},
  {"ObjPrim_SetVertexPosition", DxScript::Func_ObjPrimitive_SetVertexPosition, 5},
  {"ObjPrim_SetVertexUV", DxScript::Func_ObjPrimitive_SetVertexUV, 4},
  {"ObjPrim_SetVertexAlpha", DxScript::Func_ObjPrimitive_SetVertexAlpha, 3},
  {"ObjPrim_GetVertexColor", DxScript::Func_ObjPrimitive_GetVertexColor, 2},
  {"ObjPrim_GetVertexColorHex", DxScript::Func_ObjPrimitive_GetVertexColorHex, 2},
  {"ObjPrim_GetVertexPosition", DxScript::Func_ObjPrimitive_GetVertexPosition, 2},

  // 2D sprite object functions

  // 2D sprite list object functions
  {"ObjSpriteList2D_AddVertex", DxScript::Func_ObjSpriteList2D_AddVertex, 1},
  {"ObjSpriteList2D_CloseVertex", DxScript::Func_ObjSpriteList2D_CloseVertex, 1},

  // 3D sprite object functions

  // 2D trajectory object functions (what)
  {"ObjTrajectory3D_SetInitialPoint", DxScript::Func_ObjTrajectory3D_SetInitialPoint, 7},
  {"ObjTrajectory3D_SetAlphaVariation", DxScript::Func_ObjTrajectory3D_SetAlphaVariation, 2},
  {"ObjTrajectory3D_SetComplementCount", DxScript::Func_ObjTrajectory3D_SetComplementCount, 2},

  // Particle list object functions
  {"ObjParticleList_Create", DxScript::Func_ObjParticleList_Create, 1},

  // Mesh object functions
  {"ObjMesh_Create", DxScript::Func_ObjMesh_Create, 0},
  {"ObjMesh_Load", DxScript::Func_ObjMesh_Load, 2},
  {"ObjMesh_SetColor", DxScript::Func_ObjMesh_SetColor, 4},
  {"ObjMesh_SetColor", DxScript::Func_ObjMesh_SetColor, 2}, // Overloaded
  {"ObjMesh_SetAlpha", DxScript::Func_ObjMesh_SetAlpha, 2},
  {"ObjMesh_SetAnimation", DxScript::Func_ObjMesh_SetAnimation, 3},
  {"ObjMesh_SetCoordinate2D", DxScript::Func_ObjMesh_SetCoordinate2D, 2},
  {"ObjMesh_GetPath", DxScript::Func_ObjMesh_GetPath, 1},

  // Text object functions
  {"ObjText_Create", DxScript::Func_ObjText_Create, 0},
  {"ObjText_SetText", DxScript::Func_ObjText_SetText, 2},
  {"ObjText_SetFontType", DxScript::Func_ObjText_SetFontType, 2},
  {"ObjText_SetFontSize", DxScript::Func_ObjText_SetFontSize, 2},
  {"ObjText_SetFontBold", DxScript::Func_ObjText_SetFontBold, 2},
  {"ObjText_SetFontWeight", DxScript::Func_ObjText_SetFontWeight, 2},
  {"ObjText_SetFontBorderWidth", DxScript::Func_ObjText_SetFontBorderWidth, 2},
  {"ObjText_SetFontBorderType", DxScript::Func_ObjText_SetFontBorderType, 2},
  {"ObjText_SetMaxWidth", DxScript::Func_ObjText_SetMaxWidth, 2},
  {"ObjText_SetMaxHeight", DxScript::Func_ObjText_SetMaxHeight, 2},
  {"ObjText_SetLinePitch", DxScript::Func_ObjText_SetLinePitch, 2},
  {"ObjText_SetSidePitch", DxScript::Func_ObjText_SetSidePitch, 2},
  {"ObjText_SetFixedWidth", DxScript::Func_ObjText_SetFixedWidth, 2},
  {"ObjText_SetAutoTransCenter", DxScript::Func_ObjText_SetAutoTransCenter, 2},
  {"ObjText_SetHorizontalAlignment", DxScript::Func_ObjText_SetHorizontalAlignment, 2},
  {"ObjText_SetVerticalAlignment", DxScript::Func_ObjText_SetVerticalAlignment, 2},
  {"ObjText_SetSyntacticAnalysis", DxScript::Func_ObjText_SetSyntacticAnalysis, 2},
  {"ObjText_GetText", DxScript::Func_ObjText_GetText, 1},
  {"ObjText_GetTextLengthCU", DxScript::Func_ObjText_GetTextLengthCU, 1},
  {"ObjText_GetTextLengthCU", DxScript::Func_ObjText_GetTextLengthCUL, 1},
  {"ObjText_GetTotalWidth", DxScript::Func_ObjText_GetTotalWidth, 1},
  {"ObjText_GetTotalHeight", DxScript::Func_ObjText_GetTotalHeight, 1},

  // Sound object functions
};
static const Vec<constant> dxConstant = {
  // Object types
  constant("ID_INVALID", DxScript::ID_INVALID),
  constant("OBJ_BASE", (int)TypeObject::Base),
  constant("OBJ_PRIMITIVE_2D", (int)TypeObject::Primitive2D),
  constant("OBJ_SPRITE_2D", (int)TypeObject::Sprite2D),
  constant("OBJ_SPRITE_LIST_2D", (int)TypeObject::SpriteList2D),
  constant("OBJ_PRIMITIVE_3D", (int)TypeObject::Primitive3D),
  constant("OBJ_SPRITE_3D", (int)TypeObject::Sprite3D),
  constant("OBJ_TRAJECTORY_3D", (int)TypeObject::Trajectory3D),
  constant("OBJ_PARTICLE_LIST_2D", (int)TypeObject::ParticleList2D),
  constant("OBJ_PARTICLE_LIST_3D", (int)TypeObject::ParticleList3D),
  constant("OBJ_SHADER", (int)TypeObject::Shader),
  constant("OBJ_MESH", (int)TypeObject::Mesh),
  constant("OBJ_TEXT", (int)TypeObject::Text),

  // Render layers (Obj_SetRenderLayer) - replaces the old flat priority scheme
  constant("LAYER_BACKGROUND", (int)RenderLayer::Background),
  constant("LAYER_WORLD", (int)RenderLayer::World),
  constant("LAYER_STAGE", (int)RenderLayer::Stage),

  // ColorHexToARGB permutations
  constant("COLOR_PERMUTE_ARGB", 0x31b),
  constant("COLOR_PERMUTE_RGBA", 0x36c),
  constant("COLOR_PERMUTE_BGRA", 0x3e4),
  constant("COLOR_PERMUTE_RGB", 0x26c),
  constant("COLOR_PERMUTE_BGR", 0x2e4),
  constant("COLOR_PERMUTE_A", 0x000),
  constant("COLOR_PERMUTE_R", 0x040),
  constant("COLOR_PERMUTE_G", 0x080),
  constant("COLOR_PERMUTE_B", 0x0c0),

  // Blend types
  constant("BLEND_NONE", (int)BlendMode::NONE),
  constant("BLEND_ALPHA", (int)BlendMode::ALPHA),
  constant("BLEND_ADD_RGB", (int)BlendMode::ADD_RGB),
  constant("BLEND_ADD_ARGB", (int)BlendMode::ADD_ARGB),
  constant("BLEND_MULTIPLY", (int)BlendMode::MULTIPLY),
  constant("BLEND_SUBTRACT", (int)BlendMode::SUBTRACT),
  constant("BLEND_SHADOW", (int)BlendMode::SHADOW),
  constant("BLEND_INV_DESTRGB", (int)BlendMode::INV_DESTRGB),
  constant("BLEND_ALPHA_INV", (int)BlendMode::ALPHA_INV),

  // Cull modes
  constant("CULL_NONE", D3DCULL_NONE),
  constant("CULL_CW", D3DCULL_CW),
  constant("CULL_CCW", D3DCULL_CCW),

  // Image file formats
  constant("IFF_BMP", 0),
  constant("IFF_JPG", 1),
  constant("IFF_TGA", 2),
  constant("IFF_PNG", 3),
  constant("IFF_DDS", 4),
  constant("IFF_PPM", 5),
  // constant("IFF_DIB", D3DXIFF_DIB),
  // constant("IFF_HDR", D3DXIFF_HDR),
  // constant("IFF_PFM", D3DXIFF_PFM),

  // Texture filtering
  constant("FILTER_NONE", D3DTEXF_NONE),
  constant("FILTER_POINT", D3DTEXF_POINT),
  constant("FILTER_LINEAR", D3DTEXF_LINEAR),
  constant("FILTER_ANISOTROPIC", D3DTEXF_ANISOTROPIC),

  // Camera modes

  // Primitive types - PRIMITIVE_POINT_LIST/PRIMITIVE_TRIANGLEFAN removed: neither PointList
  // nor TriangleFan exist in danmakufu::PrimitiveType anymore (RenderState.hpp) - point lists
  // had no callers, and triangle fans have no SDL GPU primitive topology equivalent. A script
  // that still passes the old D3DPT_POINTLIST/D3DPT_TRIANGLEFAN numeric value falls through to
  // DxScriptPrimitiveObject{2,3}D::SetPrimitiveType's TriangleList default.
  constant("PRIMITIVE_LINELIST", D3DPT_LINELIST),
  constant("PRIMITIVE_LINESTRIP", D3DPT_LINESTRIP),
  constant("PRIMITIVE_TRIANGLELIST", D3DPT_TRIANGLELIST),
  constant("PRIMITIVE_TRIANGLESTRIP", D3DPT_TRIANGLESTRIP),

  // Text object border types
  constant("BORDER_NONE", (int)TextBorderType::None),
  constant("BORDER_FUL", (int)TextBorderType::Full),
  constant("BORDER_SHADOW", (int)TextBorderType::Shadow),

  // Text object alignments
  constant("ALIGNMENT_LEFT", (int)TextAlignment::Left),
  constant("ALIGNMENT_RIGHT", (int)TextAlignment::Right),
  constant("ALIGNMENT_CENTER", (int)TextAlignment::Center),
  constant("ALIGNMENT_TOP", (int)TextAlignment::Top),
  constant("ALIGNMENT_BOTTOM", (int)TextAlignment::Bottom),

  // Font character sets
  // Win32 font charset ids (ANSI_CHARSET ...), as scripts have always seen them.
  constant("CHARSET_ANSI", 0),
  constant("CHARSET_DEFAULT", 1),
  constant("CHARSET_SHIFTJIS", 128),
  constant("CHARSET_HANGU", 129),
  constant("CHARSET_JOHAB", 130),
  constant("CHARSET_CHINESEBIG5", 136),
  constant("CHARSET_TURKISH", 162),
  constant("CHARSET_VIETNAMESE", 163),
  constant("CHARSET_HEBREW", 177),
  constant("CHARSET_ARABIC", 178),
  constant("CHARSET_THAI", 222),

  // Sound divisions

  // Audio file formats

  // ObjSound_GetInfo info types

  // Binary file code pages
  constant("CODE_ACP", DxScript::CODE_ACP),
  constant("CODE_UTF8", DxScript::CODE_UTF8),
  constant("CODE_UTF16LE", DxScript::CODE_UTF16LE),
  constant("CODE_UTF16BE", DxScript::CODE_UTF16BE),

  // Binary file endianness

  // Key states

  // Mouse key IDs

  // Keyboard key IDs
};

double DxScript::g_posInvalidX_ = 0;
double DxScript::g_posInvalidY_ = 0;
double DxScript::g_posInvalidZ_ = 0;

DxScript::DxScript() {
  _AddFunction(&dxFunction);
  _AddConstant(&dxConstant);
  {
    Graphics *graphics = &Graphics::instance();
    const Vec<constant> dxConstant2 = {
      constant("SCREEN_WIDTH", (int64_t)graphics->renderWidth()),
      constant("SCREEN_HEIGHT", (int64_t)graphics->renderHeight()),
    };
    _AddConstant(&dxConstant2);
  }

  objManager_ = Rc<DxScriptObjectManager>(new DxScriptObjectManager());

  {
    pResouceCache_ = DxScriptResourceCache::GetBase();
    if (pResouceCache_ == nullptr) pResouceCache_ = new DxScriptResourceCache();
  }
}

DxScript::~DxScript() {}

int DxScript::AddObject(Rc<DxScriptObjectBase> obj, bool bActivate) {
  obj->idScript_ = idScript_;
  return objManager_->AddObject(obj, bActivate);
}

vec3 _script_unpack_vector3(script_machine *machine, const value &v) {
  vec3 res{};

  if (!v.has_data()) goto lab_type_invalid;
  if (v.get_type()->get_kind() != type_data::tk_array) goto lab_type_invalid;
  if (v.length_as_array() != 3) goto lab_size_invalid;

  res = vec3((float)v[0].as_float(), (float)v[1].as_float(), (float)v[2].as_float());

  goto lab_return;
lab_size_invalid:
  {
    String err = "Incorrect vector size. (Expected 3)";
    machine->raise_error(err);
    goto lab_return;
  }
lab_type_invalid:
  {
    String err = "Invalid value type for vector.";
    machine->raise_error(err);
  }
lab_return:
  return res;
}

// Dx関数：システム系系
gstd::value DxScript::Func_InstallFont(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;

  String path = argv[0].as_string();
  path = PathProperty::GetUnique(path);
  bool res = false;
  try {
    res = TextRenderer::instance().addFontFromFile(path);
  } catch (Exception &e) {
    DNH_LOG_ERROR("{}", e.what());
  }

  return script->CreateBooleanValue(res);
}

// Dx関数：音声系
// Dx関数：キー系
// Dx関数：描画系
value DxScript::Func_GetCoordinateScalingFactor(gstd::script_machine *machine, int argc, const value *argv) {
  return DxScript::CreateFloatValue(Graphics::gCoordinatesMultiplier);
}

value DxScript::Func_SetWindowedDisplayShader(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  DisplaySettings *pDispSettings = Graphics::instance().windowedDisplaySettings();

  Rc<Program> res;

  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->GetShader();

  pDispSettings->shader = res;
  return script->CreateBooleanValue(res != nullptr);
}

value DxScript::Func_SetFullscreenDisplayShader(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  DisplaySettings *pDispSettings = Graphics::instance().fullscreenDisplaySettings();

  Rc<Program> res;

  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->GetShader();

  pDispSettings->shader = res;
  return script->CreateBooleanValue(res != nullptr);
}

value DxScript::Func_RemoveTexture(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  String path = argv[0].as_string();
  path = PathProperty::GetUnique(path);
  {
    Lock lock(script->criticalSection_);
    script->pResouceCache_->mapTexture.erase(path);
  }
  return value();
}

gstd::value DxScript::Func_SetFogEnable(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  bool bEnable = argv[0].as_boolean();
  DxScriptObjectManager::SetFogParam(bEnable, 0, 0, 0);
  return value();
}

value DxScript::Func_LoadMesh(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;

  String path = argv[0].as_string();
  path = PathProperty::GetUnique(path);

  bool res = true;

  auto &mapMesh = script->pResouceCache_->mapMesh;
  if (mapMesh.find(path) == mapMesh.end()) {
    auto mesh = MeshManager::instance().createFromFile(path);
    res = mesh && mesh->state() != AssetState::Error;
    if (res) {
      Lock lock(script->criticalSection_);
      mapMesh[path] = mesh;
    }
  }
  return script->CreateBooleanValue(res);
}

value DxScript::Func_RemoveMesh(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  String path = argv[0].as_string();
  path = PathProperty::GetUnique(path);
  {
    Lock lock(script->criticalSection_);
    script->pResouceCache_->mapMesh.erase(path);
  }
  return value();
}

value DxScript::Func_LoadShader(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;

  String path = argv[0].as_string();
  path = PathProperty::GetUnique(path);

  bool res = true;

  auto &mapShader = script->pResouceCache_->mapShader;
  if (mapShader.find(path) == mapShader.end()) {
    Rc<Program> shader = ShaderManager::instance().createFromFile(path);
    res = shader && shader->state() != AssetState::Error;
    if (res) {
      Lock lock(script->criticalSection_);
      mapShader[path] = shader;
    }
  }
  return script->CreateBooleanValue(res);
}

value DxScript::Func_RemoveShader(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  String path = argv[0].as_string();
  path = PathProperty::GetUnique(path);
  {
    Lock lock(script->criticalSection_);
    script->pResouceCache_->mapShader.erase(path);
  }
  return value();
}

gstd::value DxScript::Func_SetShader(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    Rc<Program> shader = obj->GetShader();

    // These "flat priority range" shader functions predate the (RenderLayer, subLayer) scheme;
    // there's no per-script layer concept to derive from here, so they target RenderLayer::World
    // (where all StgFrame content used to live) with a fixed 128 sub-layer cap standing in for
    // the old GetRenderBucketCapacity().
    constexpr int MAX_SUBLAYER = 128;
    double min = argv[1].as_float();
    double max = argv[2].as_float();
    auto objectManager = script->GetObjectManager();

    objectManager->SetShader(
      shader, RenderLayer::World, static_cast<size_t>(min * MAX_SUBLAYER), static_cast<size_t>(max * MAX_SUBLAYER)
    );
  }
  return value();
}

gstd::value DxScript::Func_SetShaderI(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    Rc<Program> shader = obj->GetShader();

    int min = argv[1].as_int();
    int max = argv[2].as_int();

    auto objectManager = script->GetObjectManager();
    objectManager->SetShader(shader, RenderLayer::World, static_cast<size_t>(min), static_cast<size_t>(max));
  }
  return value();
}

gstd::value DxScript::Func_ResetShader(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;

  constexpr int MAX_SUBLAYER = 128;
  double min = argv[0].as_float();
  double max = argv[1].as_float();
  auto objectManager = script->GetObjectManager();

  objectManager->SetShader(
    nullptr, RenderLayer::World, static_cast<size_t>(min * MAX_SUBLAYER), static_cast<size_t>(max * MAX_SUBLAYER)
  );

  return value();
}

gstd::value DxScript::Func_ResetShaderI(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;

  int min = argv[0].as_int();
  int max = argv[1].as_int();

  auto objectManager = script->GetObjectManager();
  objectManager->SetShader(nullptr, RenderLayer::World, static_cast<size_t>(min), static_cast<size_t>(max));

  return value();
}

// Dx関数：カメラ3D
// Dx関数：カメラ2D
// Dx関数：その他
static inline bool IsDxObjValid3D(DxScriptObjectBase *obj) {
  switch (obj->GetObjectType()) {
  case TypeObject::Primitive3D:
  case TypeObject::Sprite3D:
  case TypeObject::Trajectory3D:
  case TypeObject::ParticleList3D:
  case TypeObject::Mesh:
    return true;
  }
  return false;
}

// Intersection
static Vec<DxPoint> _script_value_to_dxpolygon(script_machine *machine, const gstd::value *v) {
  Vec<DxPoint> res;
  type_data *typeElem = nullptr;

  if (!v->has_data()) goto lab_value_invalid;

  typeElem = v->get_type()->get_element();
  if (typeElem == nullptr) goto lab_value_invalid;

  res.resize(v->length_as_array());
  for (size_t i = 0; i < res.size(); ++i) {
    const value &subArray = (*v)[i];

    type_data *typeElemElem = typeElem->get_element();
    if (typeElemElem == nullptr || subArray.length_as_array() != 2U) goto lab_value_invalid;

    res[i] = DxPoint(subArray[0].as_float(), subArray[1].as_float());
  }

  goto lab_return;
lab_value_invalid:
  {
    String err = "Invalid value for polygon.";
    machine->raise_error(err);
  }
lab_return:
  return res;
}

gstd::value
DxScript::Func_IsIntersected_Point_Polygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxPoint point(argv[0].as_float(), argv[1].as_float());
  Vec<DxPoint> polygon = _script_value_to_dxpolygon(machine, &argv[2]);

  bool res = DxIntersect::Point_Polygon(&point, &polygon);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Point_Circle(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxPoint point(argv[0].as_float(), argv[1].as_float());
  DxCircle circle(argv[2].as_float(), argv[3].as_float(), argv[4].as_float());

  bool res = DxIntersect::Point_Circle(&point, &circle);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Point_Ellipse(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxPoint point(argv[0].as_float(), argv[1].as_float());
  DxEllipse ellipse(argv[2].as_float(), argv[3].as_float(), argv[4].as_float(), argv[5].as_float());

  bool res = DxIntersect::Point_Ellipse(&point, &ellipse);
  return DxScript::CreateBooleanValue(res);
}

gstd::value DxScript::Func_IsIntersected_Point_Line(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxPoint point(argv[0].as_float(), argv[1].as_float());
  DxWidthLine line(argv[2].as_float(), argv[3].as_float(), argv[4].as_float(), argv[5].as_float(), argv[6].as_float());

  bool res = DxIntersect::Point_LineW(&point, &line);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Point_RegularPolygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxPoint point(argv[0].as_float(), argv[1].as_float());
  DxRegularPolygon rPolygon(
    argv[2].as_float(),
    argv[3].as_float(),
    argv[4].as_float(),
    argv[5].as_int(),
    Math::DegreeToRadian(argv[6].as_float())
  );

  bool res = DxIntersect::Point_RegularPolygon(&point, &rPolygon);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Circle_Polygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxCircle circle(argv[0].as_float(), argv[1].as_float(), argv[2].as_float());
  Vec<DxPoint> polygon = _script_value_to_dxpolygon(machine, &argv[3]);

  bool res = DxIntersect::Circle_Polygon(&circle, &polygon);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Circle_Circle(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxCircle circle1(argv[0].as_float(), argv[1].as_float(), argv[2].as_float());
  DxCircle circle2(argv[3].as_float(), argv[4].as_float(), argv[5].as_float());

  bool res = DxIntersect::Circle_Circle(&circle1, &circle2);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Circle_Ellipse(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxCircle circle(argv[0].as_float(), argv[1].as_float(), argv[2].as_float());
  DxEllipse ellipse(argv[3].as_float(), argv[4].as_float(), argv[5].as_float(), argv[6].as_float());

  bool res = DxIntersect::Circle_Ellipse(&circle, &ellipse);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Circle_RegularPolygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxCircle circle(argv[0].as_float(), argv[1].as_float(), argv[2].as_float());
  DxRegularPolygon rPolygon(
    argv[3].as_float(),
    argv[4].as_float(),
    argv[5].as_float(),
    argv[6].as_int(),
    Math::DegreeToRadian(argv[7].as_float())
  );

  bool res = DxIntersect::Circle_RegularPolygon(&circle, &rPolygon);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Line_Polygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxWidthLine line(argv[0].as_float(), argv[1].as_float(), argv[2].as_float(), argv[3].as_float(), argv[4].as_float());
  Vec<DxPoint> polygon = _script_value_to_dxpolygon(machine, &argv[5]);

  bool res = DxIntersect::LineW_Polygon(&line, &polygon);
  return DxScript::CreateBooleanValue(res);
}

gstd::value DxScript::Func_IsIntersected_Line_Circle(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxWidthLine line(argv[0].as_float(), argv[1].as_float(), argv[2].as_float(), argv[3].as_float(), argv[4].as_float());
  DxCircle circle(argv[5].as_float(), argv[6].as_float(), argv[7].as_float());

  bool res = DxIntersect::Line_Circle(&line, &circle);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Line_Ellipse(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxWidthLine line(argv[0].as_float(), argv[1].as_float(), argv[2].as_float(), argv[3].as_float(), argv[4].as_float());
  DxEllipse ellipse(argv[5].as_float(), argv[6].as_float(), argv[7].as_float(), argv[8].as_float());

  bool res = DxIntersect::Line_Ellipse(&line, &ellipse);
  return DxScript::CreateBooleanValue(res);
}

gstd::value DxScript::Func_IsIntersected_Line_Line(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxWidthLine line1(argv[0].as_float(), argv[1].as_float(), argv[2].as_float(), argv[3].as_float(), argv[4].as_float());
  DxWidthLine line2(argv[5].as_float(), argv[6].as_float(), argv[7].as_float(), argv[8].as_float(), argv[9].as_float());

  bool res = DxIntersect::LineW_LineW(&line1, &line2);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Line_RegularPolygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxWidthLine line(argv[0].as_float(), argv[1].as_float(), argv[2].as_float(), argv[3].as_float(), argv[4].as_float());
  DxRegularPolygon rPolygon(
    argv[5].as_float(),
    argv[6].as_float(),
    argv[7].as_float(),
    argv[8].as_int(),
    Math::DegreeToRadian(argv[9].as_float())
  );

  bool res = DxIntersect::LineW_RegularPolygon(&line, &rPolygon);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Polygon_Polygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  Vec<DxPoint> polygon1 = _script_value_to_dxpolygon(machine, &argv[0]);
  Vec<DxPoint> polygon2 = _script_value_to_dxpolygon(machine, &argv[1]);

  bool res = DxIntersect::Polygon_Polygon(&polygon1, &polygon2);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Polygon_Ellipse(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  Vec<DxPoint> polygon = _script_value_to_dxpolygon(machine, &argv[0]);
  DxEllipse ellipse(argv[1].as_float(), argv[2].as_float(), argv[3].as_float(), argv[4].as_float());

  bool res = DxIntersect::Polygon_Ellipse(&polygon, &ellipse);
  return DxScript::CreateBooleanValue(res);
}

gstd::value
DxScript::Func_IsIntersected_Polygon_RegularPolygon(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  Vec<DxPoint> polygon = _script_value_to_dxpolygon(machine, &argv[0]);
  DxRegularPolygon rPolygon(
    argv[1].as_float(),
    argv[2].as_float(),
    argv[3].as_float(),
    argv[4].as_int(),
    Math::DegreeToRadian(argv[5].as_float())
  );

  bool res = DxIntersect::Polygon_RegularPolygon(&polygon, &rPolygon);
  return DxScript::CreateBooleanValue(res);
}

// Color
gstd::value DxScript::Func_ColorARGBToHex(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  byte ca = 0xff;
  byte cr = 0xff;
  byte cg = 0xff;
  byte cb = 0xff;
  if (argc == 4) {
    ca = argv[0].as_int();
    cr = argv[1].as_int();
    cg = argv[2].as_int();
    cb = argv[3].as_int();
  } else {
    const value &val = argv[0];
    if (DxScript::IsArrayValue(const_cast<value &>(val))) {
      if (val.length_as_array() >= 4) {
        ca = val[0].as_int();
        cr = val[1].as_int();
        cg = val[2].as_int();
        cb = val[3].as_int();
      }
    }
  }
  return DxScript::CreateIntValue(D3DCOLOR_ARGB(ca, cr, cg, cb));
}

// Other stuff
value DxScript::Func_SetInvalidPositionReturn(script_machine *machine, int argc, const value *argv) {
  DxScript::g_posInvalidX_ = argv[0].as_float();
  DxScript::g_posInvalidY_ = argv[1].as_float();
  // DxScript::g_posInvalidZ_ = argv[2].as_float();
  return value();
}

// Dx関数：オブジェクト操作(共通)
value DxScript::Func_Obj_Create(gstd::script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  script->CheckRunInMainThread();

  Rc<DxScriptObjectBase> obj(new DxScriptObjectBase());

  int id = ID_INVALID;
  if (obj) {
    obj->Initialize();
    obj->manager_ = script->objManager_.get();
    id = script->AddObject(obj);
  }
  return script->CreateIntValue(id);
}

value DxScript::Func_Obj_Delete(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  script->CheckRunInMainThread();
  int id = argv[0].as_int();
  script->DeleteObject(id);
  return value();
}

value DxScript::Func_Obj_IsDeleted(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  return script->CreateBooleanValue(obj == nullptr);
}

value DxScript::Func_Obj_IsExists(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  return script->CreateBooleanValue(obj != nullptr);
}

value DxScript::Func_Obj_SetVisible(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) obj->bVisible_ = argv[1].as_boolean();
  return value();
}

value DxScript::Func_Obj_IsVisible(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  bool res = false;
  if (obj) res = obj->bVisible_;
  return script->CreateBooleanValue(res);
}

// Replaces Obj_SetRenderPriority/I and Obj_GetRenderPriority/I - render order is now
// (RenderLayer, subLayer) instead of a flat 0..100 priority (see Graphics/RenderLayer.hpp).
// LAYER_BACKGROUND/WORLD/STAGE are registered as script constants alongside these.
value DxScript::Func_Obj_SetRenderLayer(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) {
    int layer = argv[1].as_int();
    if (layer < 0)
      layer = 0;
    else if (layer > static_cast<int>(RenderLayer::Stage))
      layer = static_cast<int>(RenderLayer::Stage);

    int subLayer = argv[2].as_int();
    if (subLayer < 0) subLayer = 0;

    obj->SetRenderLayer(static_cast<RenderLayer>(layer));
    obj->SetRenderSubLayer(static_cast<u16>(subLayer));
  }
  return value();
}

gstd::value DxScript::Func_Obj_GetRenderLayer(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  int res = 0;

  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) res = static_cast<int>(obj->GetRenderLayer());

  return script->CreateIntValue(res);
}

gstd::value DxScript::Func_Obj_GetRenderSubLayer(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  int res = 0;

  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) res = obj->GetRenderSubLayer();

  return script->CreateIntValue(res);
}

template <bool INTEGER>
gstd::value DxScript::Func_Obj_GetValue(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  gstd::value defaultValue = argc >= 3 ? argv[2] : value();

  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) {
    if constexpr (!INTEGER) {
      String key = argv[1].as_string();

      auto &pValueMap = obj->GetValueMap();
      auto itr = pValueMap.find(key);
      if (itr != pValueMap.end()) return itr->second;
    } else {
      int64_t key = argv[1].as_int();

      auto &pValueMap = obj->GetValueMapI();
      auto itr = pValueMap.find(key);
      if (itr != pValueMap.end()) return itr->second;
    }
  }

  return defaultValue;
}

template <bool INTEGER>
gstd::value DxScript::Func_Obj_SetValue(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  gstd::value val = argv[2];

  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) {
    if constexpr (!INTEGER) {
      String key = argv[1].as_string();

      auto &pValueMap = obj->GetValueMap();
      pValueMap[key] = val;
    } else {
      int64_t key = argv[1].as_int();

      auto &pValueMap = obj->GetValueMapI();
      pValueMap[key] = val;
    }
  }

  return value();
}

template <bool INTEGER>
gstd::value DxScript::Func_Obj_DeleteValue(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) {
    if constexpr (!INTEGER) {
      String key = argv[1].as_string();

      auto &pValueMap = obj->GetValueMap();
      pValueMap.erase(key);
    } else {
      int64_t key = argv[1].as_int();

      auto &pValueMap = obj->GetValueMapI();
      pValueMap.erase(key);
    }
  }

  return value();
}

template <bool INTEGER>
gstd::value DxScript::Func_Obj_IsValueExists(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  bool res = false;

  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) {
    if constexpr (!INTEGER) {
      String key = argv[1].as_string();

      auto &pValueMap = obj->GetValueMap();
      res = pValueMap.find(key) != pValueMap.end();
    } else {
      int64_t key = argv[1].as_int();

      auto &pValueMap = obj->GetValueMapI();
      res = pValueMap.find(key) != pValueMap.end();
    }
  }

  return script->CreateBooleanValue(res);
}

template <bool INTEGER>
gstd::value DxScript::Func_Obj_GetValueCount(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int64_t res = 0;
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  if (obj) {
    if constexpr (!INTEGER) {
      res = obj->GetValueMap().size();
    } else {
      res = obj->GetValueMapI().size();
    }
  }
  return script->CreateIntValue(res);
}

template <typename T>
static void _CopyValueTable(HashMap<T, gstd::value> &srcMap, HashMap<T, gstd::value> &dstMap, int mode) {
  // Mode 0 - Clear dest and copy
  if (mode == 0) {
    dstMap.clear();
    for (auto itr = srcMap.begin(); itr != srcMap.end(); ++itr)
      dstMap.insert(*itr);
  }
  // Mode 1 - Source takes priority (Always overwrite)
  else if (mode == 1) {
    for (auto itr = srcMap.begin(); itr != srcMap.end(); ++itr) {
      auto itrDst = srcMap.find(itr->first);
      if (itrDst != srcMap.end())
        itrDst->second = itr->second;
      else
        dstMap.insert(*itr);
    }
  }
  // Mode 2 - Dest takes priority (No overwrite)
  else if (mode == 2) {
    for (auto itr = srcMap.begin(); itr != srcMap.end(); ++itr) {
      auto itrDst = srcMap.find(itr->first);
      if (itrDst == srcMap.end()) dstMap.insert(*itr);
    }
  }
}

template <bool INTEGER>
gstd::value DxScript::Func_Obj_CopyValueTable(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;

  size_t countValue = 0;

  int idDst = argv[0].as_int();
  DxScriptObjectBase *objDst = script->GetObjectPointer(idDst);
  if (objDst) {
    int idSrc = argv[1].as_int();
    DxScriptObjectBase *objSrc = script->GetObjectPointer(idSrc);
    if (objSrc) {
      int copyMode = argv[2].as_int();

      if constexpr (!INTEGER) {
        auto &srcMap = objSrc->GetValueMap();
        auto &dstMap = objDst->GetValueMap();
        countValue = srcMap.size();
        _CopyValueTable(srcMap, dstMap, copyMode);
      } else {
        auto &srcMap = objSrc->GetValueMapI();
        auto &dstMap = objDst->GetValueMapI();
        countValue = srcMap.size();
        _CopyValueTable(srcMap, dstMap, copyMode);
      }
    }
  }

  return script->CreateIntValue(countValue);
}

gstd::value DxScript::Func_Obj_GetExistFrame(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptObjectBase *obj = script->GetObjectPointer(id);
  int res = obj ? obj->GetExistFrame() : 0;
  return script->CreateIntValue(res);
}

value DxScript::Func_Obj_GetType(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  TypeObject res = TypeObject::Invalid;

  DxScriptObjectBase *obj = script->GetObjectPointerAs<DxScriptObjectBase>(id);
  if (obj) res = obj->GetObjectType();

  return script->CreateIntValue((uint8_t)res);
}

value DxScript::Func_Obj_GetParentScriptID(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  int64_t res = (int64_t)ScriptClientBase::ID_SCRIPT_FREE;

  DxScriptObjectBase *obj = script->GetObjectPointerAs<DxScriptObjectBase>(id);
  if (obj) res = obj->GetScriptID();

  return script->CreateIntValue(res);
}

value DxScript::Func_Obj_SetParentScriptID(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;

  int id = argv[0].as_int();
  int64_t idScript = argc == 2 ? argv[1].as_int() : script->GetScriptID();

  DxScriptObjectBase *obj = script->GetObjectPointerAs<DxScriptObjectBase>(id);
  if (obj) obj->idScript_ = idScript;

  return value();
}

// Dx関数：オブジェクト操作(RenderObject)
value DxScript::Func_ObjRender_SetX(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetX(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetY(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetY(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetZ(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetZ(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetPosition(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    obj->SetX(argv[1].as_float());
    obj->SetY(argv[2].as_float());
    obj->SetZ(argv[3].as_float());
  }
  return value();
}

value DxScript::Func_ObjRender_SetAngleX(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetAngleX(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetAngleY(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetAngleY(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetAngleZ(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetAngleZ(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetAngleXYZ(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    obj->SetAngleX(argv[1].as_float());
    obj->SetAngleY(argv[2].as_float());
    obj->SetAngleZ(argv[3].as_float());
  }
  return value();
}

value DxScript::Func_ObjRender_SetScaleX(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetScaleX(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetScaleY(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetScaleY(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetScaleZ(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetScaleZ(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_SetScaleXYZ(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    if (argc > 2) {
      obj->SetScaleX(argv[1].as_float());
      obj->SetScaleY(argv[2].as_float());
      obj->SetScaleZ(argv[3].as_float());
    } else {
      float scale = argv[1].as_float();
      obj->SetScaleX(scale);
      obj->SetScaleY(scale);
      obj->SetScaleZ(scale);
    }
  }
  return value();
}

value DxScript::Func_ObjRender_GetColor(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  D3DCOLOR color = 0xffffffff;
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) color = obj->color_;

  byte listColor[4];
  DxMath::ToByteArray(color, listColor);
  return script->CreateIntArrayValue(listColor + 1, 3U);
}

value DxScript::Func_ObjRender_GetColorHex(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  D3DCOLOR color = 0xffffffff;
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) color = obj->color_;

  return script->CreateIntValue(color & 0xffffff);
}

value DxScript::Func_ObjRender_SetAlpha(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetAlpha(argv[1].as_int());
  return value();
}

value DxScript::Func_ObjRender_SetBlendType(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetBlendType((BlendMode)argv[1].as_float());
  return value();
}

value DxScript::Func_ObjRender_GetX(script_machine *machine, int argc, const value *argv) {
  float res = DxScript::g_posInvalidX_;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->position_.x;
  return script->CreateFloatValue(res);
}

value DxScript::Func_ObjRender_GetY(script_machine *machine, int argc, const value *argv) {
  float res = DxScript::g_posInvalidY_;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->position_.y;
  return script->CreateFloatValue(res);
}

value DxScript::Func_ObjRender_GetZ(script_machine *machine, int argc, const value *argv) {
  float res = DxScript::g_posInvalidZ_;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->position_.z;
  return script->CreateFloatValue(res);
}

gstd::value DxScript::Func_ObjRender_GetAngleX(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  float res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->angle_.x;
  return script->CreateFloatValue(Math::RadianToDegree(res));
}

gstd::value DxScript::Func_ObjRender_GetAngleY(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  float res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->angle_.y;
  return script->CreateFloatValue(Math::RadianToDegree(res));
}

gstd::value DxScript::Func_ObjRender_GetAngleZ(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  float res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->angle_.z;
  return script->CreateFloatValue(Math::RadianToDegree(res));
}

gstd::value DxScript::Func_ObjRender_GetScaleX(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  float res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->scale_.x;
  return script->CreateFloatValue(res);
}

gstd::value DxScript::Func_ObjRender_GetScaleY(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  float res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->scale_.y;
  return script->CreateFloatValue(res);
}

gstd::value DxScript::Func_ObjRender_GetScaleZ(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  float res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->scale_.z;
  return script->CreateFloatValue(res);
}

value DxScript::Func_ObjRender_SetZWrite(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->bZWrite_ = argv[1].as_boolean();
  return value();
}

value DxScript::Func_ObjRender_SetZTest(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->bZTest_ = argv[1].as_boolean();
  return value();
}

value DxScript::Func_ObjRender_SetFogEnable(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->bFogEnable_ = argv[1].as_boolean();
  return value();
}

value DxScript::Func_ObjRender_SetCullingMode(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->modeCulling_ = (D3DCULL)argv[1].as_int();
  return value();
}

value DxScript::Func_ObjRender_SetRelativeObject(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    int idRelative = argv[1].as_int();
    auto objRelative = std::dynamic_pointer_cast<DxScriptRenderObject>(script->GetObject(idRelative));
    if (objRelative) obj->SetRelativeObject(objRelative);
  }
  return value();
}

value DxScript::Func_ObjRender_SetPermitCamera(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  bool bEnable = argv[1].as_boolean();

  DxScriptObjectBase *pObj = script->GetObjectPointer(id);
  DxScriptPrimitiveObject2D *obj2D = dynamic_cast<DxScriptPrimitiveObject2D *>(pObj);
  DxScriptTextObject *objText = dynamic_cast<DxScriptTextObject *>(pObj);
  if (obj2D)
    obj2D->SetPermitCamera(bEnable);
  else if (objText)
    objText->SetPermitCamera(bEnable);

  return value();
}

gstd::value DxScript::Func_ObjRender_GetBlendType(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  BlendMode res = BlendMode::NONE;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) res = obj->GetBlendType();
  return script->CreateIntValue((int)res);
}

value DxScript::Func_ObjRender_SetTextureFilterMin(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int type = argv[1].as_int();

  type = std::clamp(type, (int)D3DTEXF_NONE, (int)D3DTEXF_ANISOTROPIC);

  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->filterMin_ = (D3DTEXTUREFILTERTYPE)type;

  return value();
}

value DxScript::Func_ObjRender_SetTextureFilterMag(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int type = argv[1].as_int();

  type = std::clamp(type, (int)D3DTEXF_NONE, (int)D3DTEXF_ANISOTROPIC);

  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->filterMag_ = (D3DTEXTUREFILTERTYPE)type;

  return value();
}

value DxScript::Func_ObjRender_SetTextureFilterMip(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int type = argv[1].as_int();

  type = std::clamp(type, (int)D3DTEXF_NONE, (int)D3DTEXF_ANISOTROPIC);

  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->filterMip_ = (D3DTEXTUREFILTERTYPE)type;

  return value();
}

value DxScript::Func_ObjRender_SetTextureFilter(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int typeMin = std::clamp((int)argv[1].as_int(), (int)D3DTEXF_NONE, (int)D3DTEXF_ANISOTROPIC);
  int typeMag = std::clamp((int)argv[2].as_int(), (int)D3DTEXF_NONE, (int)D3DTEXF_ANISOTROPIC);
  int typeMip = std::clamp((int)argv[3].as_int(), (int)D3DTEXF_NONE, (int)D3DTEXF_ANISOTROPIC);

  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    obj->filterMin_ = (D3DTEXTUREFILTERTYPE)typeMin;
    obj->filterMag_ = (D3DTEXTUREFILTERTYPE)typeMag;
    obj->filterMip_ = (D3DTEXTUREFILTERTYPE)typeMip;
  }

  return value();
}

value DxScript::Func_ObjRender_SetVertexShaderRenderingMode(
  gstd::script_machine *machine, int argc, const gstd::value *argv
) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->bVertexShaderMode_ = argv[1].as_boolean();

  return value();
}

value DxScript::Func_ObjRender_SetEnableDefaultTransformMatrix(
  gstd::script_machine *machine, int argc, const gstd::value *argv
) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();

  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->bEnableMatrix_ = argv[1].as_boolean();

  return value();
}

// Dx関数：オブジェクト操作(ShaderObject)
gstd::value DxScript::Func_ObjShader_Create(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  script->CheckRunInMainThread();

  Rc<DxScriptShaderObject> obj(new DxScriptShaderObject());

  int id = ID_INVALID;
  if (obj) {
    obj->Initialize();
    obj->manager_ = script->objManager_.get();
    id = script->AddObject(obj);
  }
  return script->CreateIntValue(id);
}

gstd::value DxScript::Func_ObjShader_SetShaderF(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;

  int id = argv[0].as_int();
  bool res = false;

  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) {
    String path = argv[1].as_string();
    path = PathProperty::GetUnique(path);

    auto &mapShader = script->pResouceCache_->mapShader;

    Rc<Program> shader;
    if (const auto itr = mapShader.find(path); itr != mapShader.end()) {
      shader = itr->second;
    } else {
      shader = ShaderManager::instance().createFromFile(path);
      if (!shader || shader->state() == AssetState::Error) {
        script->RaiseError("Failed to load shader: " + path);
      }
    }

    obj->SetShader(shader);
    res = shader && shader->state() != AssetState::Error;
  }
  return script->CreateBooleanValue(res);
}

gstd::value DxScript::Func_ObjShader_SetShaderO(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;

  bool res = false;
  int id1 = argv[0].as_int();

  DxScriptRenderObject *obj1 = script->GetObjectPointerAs<DxScriptRenderObject>(id1);
  if (obj1) {
    int id2 = argv[1].as_int();
    DxScriptRenderObject *obj2 = script->GetObjectPointerAs<DxScriptRenderObject>(id2);
    if (obj2) {
      Rc<Program> shader = obj2->GetShader();
      if (shader) {
        obj1->SetShader(shader);
        res = true;
      }
    }
  }
  return script->CreateBooleanValue(res);
}

gstd::value DxScript::Func_ObjShader_ResetShader(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptRenderObject *obj = script->GetObjectPointerAs<DxScriptRenderObject>(id);
  if (obj) obj->SetShader(nullptr);
  return value();
}

// SetTechnique..GetTexture (below) are all D3DX Effect named-parameter/technique bindings
// (effect->SetTechnique/SetInt/SetFloat/SetVector/SetMatrix/SetTexture/Get*, by string name).
// Program (Graphics/Shader.hpp) has no equivalent: it's a single compiled VS+PS pair against a
// FIXED uniform-slot contract (CameraData/ObjectData/Fog/Light, see Graphics/shaders/*.glsl),
// not a multi-technique effect with named runtime-settable parameters. Re-adding this would mean
// designing a new named-uniform-buffer feature on Program/RenderObject::material from scratch -
// out of scope for translating existing bindings onto the current API, so every function in this
// block is a documented no-op (Set*) or a neutral default value (Get*), matching the precedent
// already set for other dropped D3DX-Effect-only capabilities (multi-pass techniques, see
// DxScriptObjectManager::RenderObject()'s comment, GcLib/DxObject.cpp).
gstd::value DxScript::Func_ObjShader_SetTechnique(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value
DxScript::Func_ObjShader_ValidateTechnique(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  return script->CreateBooleanValue(false);
}

gstd::value DxScript::Func_ObjShader_SetInt(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_SetIntArray(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_SetFloat(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_SetFloatArray(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_SetVector(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_SetMatrix(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_SetMatrixArray(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_SetTexture(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return value();
}

gstd::value DxScript::Func_ObjShader_GetInt(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  return script->CreateIntValue(0);
}

gstd::value DxScript::Func_ObjShader_GetIntArray(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  return script->CreateIntArrayValue(Vec<int32_t>{});
}

gstd::value DxScript::Func_ObjShader_GetFloat(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  return script->CreateFloatValue(0.0);
}

gstd::value DxScript::Func_ObjShader_GetFloatArray(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  return script->CreateFloatArrayValue(Vec<float>{});
}

gstd::value DxScript::Func_ObjShader_GetVector(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  const Array<float, 4> zero{0.f, 0.f, 0.f, 0.f};
  return script->CreateFloatArrayValue(zero.data(), zero.size());
}

gstd::value DxScript::Func_ObjShader_GetMatrix(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  static constexpr Array<float, 16> identity{
    1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f,
  };
  return script->CreateFloatArrayValue(identity.data(), identity.size());
}

gstd::value DxScript::Func_ObjShader_GetMatrixArray(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  return script->CreateValueArrayValue(Vec<value>{});
}

gstd::value DxScript::Func_ObjShader_GetTexture(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  return script->CreateStringValue(String{});
}

// Dx関数：オブジェクト操作(PrimitiveObject)
value DxScript::Func_ObjPrimitive_Create(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  script->CheckRunInMainThread();
  TypeObject type = (TypeObject)argv[0].as_int();

  Rc<DxScriptRenderObject> obj;

#define DEF_CASE(_type, _class)                                                                                        \
  case _type:                                                                                                          \
    obj.reset(new _class());                                                                                           \
    break;
  switch (type) {
    DEF_CASE(TypeObject::Primitive2D, DxScriptPrimitiveObject2D);
    DEF_CASE(TypeObject::Sprite2D, DxScriptSpriteObject2D);
    DEF_CASE(TypeObject::SpriteList2D, DxScriptSpriteListObject2D);
    DEF_CASE(TypeObject::Primitive3D, DxScriptPrimitiveObject3D);
    DEF_CASE(TypeObject::Sprite3D, DxScriptSpriteObject3D);
    DEF_CASE(TypeObject::Trajectory3D, DxScriptTrajectoryObject3D);
  }
#undef DEF_CASE

  int id = ID_INVALID;
  if (obj) {
    obj->Initialize();
    obj->manager_ = script->objManager_.get();
    id = script->AddObject(obj);
  }
  return script->CreateIntValue(id);
}

value DxScript::Func_ObjPrimitive_SetPrimitiveType(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) obj->SetPrimitiveType((D3DPRIMITIVETYPE)argv[1].as_int());
  return value();
}

value DxScript::Func_ObjPrimitive_GetPrimitiveType(script_machine *machine, int argc, const value *argv) {
  int res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) res = obj->GetPrimitiveType();
  return script->CreateIntValue(res);
}

value DxScript::Func_ObjPrimitive_SetVertexCount(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) obj->SetVertexCount(argv[1].as_int());
  return value();
}

value DxScript::Func_ObjPrimitive_GetVertexCount(script_machine *machine, int argc, const value *argv) {
  size_t res = 0;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) res = obj->GetVertexCount();
  return script->CreateIntValue(res);
}

value DxScript::Func_ObjPrimitive_SetVertexPosition(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) obj->SetVertexPosition(argv[1].as_int(), argv[2].as_float(), argv[3].as_float(), argv[4].as_float());
  return value();
}

value DxScript::Func_ObjPrimitive_SetVertexUV(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) obj->SetVertexUV(argv[1].as_int(), argv[2].as_float(), argv[3].as_float());
  return value();
}

value DxScript::Func_ObjPrimitive_SetVertexAlpha(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) obj->SetVertexAlpha(argv[1].as_int(), argv[2].as_int());
  return value();
}

value DxScript::Func_ObjPrimitive_GetVertexColor(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int index = argv[1].as_int();

  D3DCOLOR color = 0xffffffff;
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) color = obj->GetVertexColor(index);

  byte listColor[4];
  DxMath::ToByteArray(color, listColor);
  return script->CreateIntArrayValue(listColor + 1, 3U);
}

value DxScript::Func_ObjPrimitive_GetVertexColorHex(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int index = argv[1].as_int();

  D3DCOLOR color = 0xffffffff;
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) color = obj->GetVertexColor(index);

  return script->CreateIntValue(color & 0xffffff);
}

value DxScript::Func_ObjPrimitive_GetVertexPosition(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int index = argv[1].as_int();

  // vec3 pos = vec3(DxScript::g_posInvalidX_, DxScript::g_posInvalidY_, DxScript::g_posInvalidZ_);
  vec3 pos = vec3(0, 0, 0);
  DxScriptPrimitiveObject *obj = script->GetObjectPointerAs<DxScriptPrimitiveObject>(id);
  if (obj) pos = obj->GetVertexPosition(index);

  return script->CreateFloatArrayValue(reinterpret_cast<float *>(&pos), 3U);
}

static inline bool _script_check_array(script_machine *machine, const value &v, size_t size) {
  if (!v.has_data() || v.get_type()->get_kind() != type_data::tk_array || v.length_as_array() != size) {
    String err = std::format("Incorrect value type. (Expected array of size {})", size);
    machine->raise_error(err);
    return false;
  }
  return true;
}

// Dx関数：オブジェクト操作(Sprite2D)
// Dx関数：オブジェクト操作(SpriteList2D)
gstd::value DxScript::Func_ObjSpriteList2D_AddVertex(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptSpriteListObject2D *obj = script->GetObjectPointerAs<DxScriptSpriteListObject2D>(id);
  if (obj) obj->AddVertex();
  return value();
}

gstd::value
DxScript::Func_ObjSpriteList2D_CloseVertex(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptSpriteListObject2D *obj = script->GetObjectPointerAs<DxScriptSpriteListObject2D>(id);
  if (obj) obj->CloseVertex();
  return value();
}

// Dx関数：オブジェクト操作(Sprite3D)
// Dx関数：オブジェクト操作(TrajectoryObject3D)
value DxScript::Func_ObjTrajectory3D_SetInitialPoint(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTrajectoryObject3D *obj = script->GetObjectPointerAs<DxScriptTrajectoryObject3D>(id);
  if (obj) {
    vec3 pos1(argv[1].as_float(), argv[2].as_float(), argv[3].as_float());
    vec3 pos2(argv[4].as_float(), argv[5].as_float(), argv[6].as_float());
    obj->SetInitialLine(pos1, pos2);
  }
  return value();
}

value DxScript::Func_ObjTrajectory3D_SetAlphaVariation(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTrajectoryObject3D *obj = script->GetObjectPointerAs<DxScriptTrajectoryObject3D>(id);
  if (obj) obj->SetAlphaVariation(argv[1].as_float());
  return value();
}

value DxScript::Func_ObjTrajectory3D_SetComplementCount(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTrajectoryObject3D *obj = script->GetObjectPointerAs<DxScriptTrajectoryObject3D>(id);
  if (obj) obj->SetComplementCount(argv[1].as_int());
  return value();
}

// DxScriptParticleListObject
value DxScript::Func_ObjParticleList_Create(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  script->CheckRunInMainThread();
  TypeObject type = (TypeObject)argv[0].as_int();

  Rc<DxScriptRenderObject> obj;
  if (type == TypeObject::ParticleList2D) {
    obj.reset(new DxScriptParticleListObject2D());
  } else if (type == TypeObject::ParticleList3D) {
    obj.reset(new DxScriptParticleListObject3D());
  }

  int id = ID_INVALID;
  if (obj) {
    obj->Initialize();
    obj->manager_ = script->objManager_.get();
    id = script->AddObject(obj);
  }
  return script->CreateIntValue(id);
}

// Dx関数：オブジェクト操作(DxMesh)
value DxScript::Func_ObjMesh_Create(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;

  Rc<DxScriptMeshObject> obj(new DxScriptMeshObject());

  int id = ID_INVALID;
  if (obj) {
    obj->manager_ = script->objManager_.get();
    id = script->AddObject(obj);
  }
  return script->CreateIntValue(id);
}

value DxScript::Func_ObjMesh_Load(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  bool res = false;

  DxScriptMeshObject *obj = script->GetObjectPointerAs<DxScriptMeshObject>(id);
  if (obj) {
    Rc<Mesh> mesh;
    String path = argv[1].as_string();
    path = PathProperty::GetUnique(path);

    auto &mapMesh = script->pResouceCache_->mapMesh;

    auto itr = mapMesh.find(path);
    if (itr != mapMesh.end()) {
      mesh = itr->second;
      res = true;
    } else {
      // Any format Assimp's importer registry supports (glTF/.glb, .fbx, .obj, .dae, ...) -
      // Metasequoia (.mqo) support was dropped in the M2.6 rewrite; see Graphics/Mesh.hpp.
      mesh = MeshManager::instance().createFromFile(path);
      res = mesh && mesh->state() != AssetState::Error;
    }

    if (res) obj->SetMesh(mesh);
  }
  return script->CreateBooleanValue(res);
}

value DxScript::Func_ObjMesh_SetColor(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptMeshObject *obj = script->GetObjectPointerAs<DxScriptMeshObject>(id);
  if (obj) {
    if (argc == 4) {
      obj->SetColor(argv[1].as_int(), argv[2].as_int(), argv[3].as_int());
    } else {
      D3DCOLOR color = argv[1].as_int();
      obj->SetColor(
        static_cast<int>((color >> 16) & 0xff), static_cast<int>((color >> 8) & 0xff), static_cast<int>(color & 0xff)
      );
    }
  }
  return value();
}

value DxScript::Func_ObjMesh_SetAlpha(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptMeshObject *obj = script->GetObjectPointerAs<DxScriptMeshObject>(id);
  if (obj) obj->SetAlpha(argv[1].as_int());
  return value();
}

value DxScript::Func_ObjMesh_SetAnimation(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptMeshObject *obj = script->GetObjectPointerAs<DxScriptMeshObject>(id);
  if (obj) {
    String anime = argv[1].as_string();
    obj->anime_ = anime;
    obj->time_ = argv[2].as_int();

    //	D3DXMATRIX mat = obj->mesh_->GetAnimationMatrix(anime, obj->time_, "悠久前部");
    //	vec3 pos;
    //	D3DXVec3TransformCoord(&pos, &vec3(0,0,0), &mat);
  }
  return value();
}

gstd::value DxScript::Func_ObjMesh_SetCoordinate2D(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptMeshObject *obj = script->GetObjectPointerAs<DxScriptMeshObject>(id);
  if (obj) {
    bool bEnable = argv[1].as_boolean();
    obj->bCoordinate2D_ = bEnable;
  }
  return value();
}

value DxScript::Func_ObjMesh_GetPath(script_machine *machine, int argc, const value *argv) {
  String res;
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptMeshObject *obj = script->GetObjectPointerAs<DxScriptMeshObject>(id);
  if (obj) {
    if (Mesh *mesh = obj->GetMesh().get()) res = mesh->name();
  }
  return script->CreateStringValue(res);
}

// Dx関数：オブジェクト操作(DxText)
value DxScript::Func_ObjText_Create(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;

  Rc<DxScriptTextObject> obj(new DxScriptTextObject());

  int id = ID_INVALID;
  if (obj) {
    obj->manager_ = script->objManager_.get();
    id = script->AddObject(obj);
  }
  return script->CreateIntValue(id);
}

value DxScript::Func_ObjText_SetText(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    String wstr = argv[1].as_string();
    obj->SetText(wstr);
  }
  return value();
}

value DxScript::Func_ObjText_SetFontType(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    String wstr = argv[1].as_string();
    obj->SetFontType(wstr);
  }
  return value();
}

value DxScript::Func_ObjText_SetFontSize(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    int32_t size = argv[1].as_int();
    obj->SetFontSize(size);
  }
  return value();
}

value DxScript::Func_ObjText_SetFontBold(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    bool bBold = argv[1].as_boolean();
    obj->SetFontWeight(bBold ? 700 : 400 /* FW_BOLD : FW_NORMAL */);
  }
  return value();
}

value DxScript::Func_ObjText_SetFontWeight(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    int32_t weight = argv[1].as_int();
    if (weight < 0)
      weight = 0;
    else if (weight > 1000)
      weight = 1000;
    obj->SetFontWeight(weight);
  }
  return value();
}

value DxScript::Func_ObjText_SetFontBorderWidth(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    int32_t width = argv[1].as_int();
    obj->SetFontBorderWidth(width);
  }
  return value();
}

value DxScript::Func_ObjText_SetFontBorderType(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    TextBorderType type = (TextBorderType)argv[1].as_int();
    obj->SetFontBorderType(type);
  }
  return value();
}

value DxScript::Func_ObjText_SetMaxWidth(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    int32_t width = argv[1].as_int();
    obj->SetMaxWidth(width);
  }
  return value();
}

value DxScript::Func_ObjText_SetMaxHeight(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    int32_t height = argv[1].as_int();
    obj->SetMaxHeight(height);
  }
  return value();
}

value DxScript::Func_ObjText_SetLinePitch(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    float pitch = argv[1].as_float();
    obj->SetLinePitch(pitch);
  }
  return value();
}

value DxScript::Func_ObjText_SetSidePitch(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    float pitch = argv[1].as_float();
    obj->SetSidePitch(pitch);
  }
  return value();
}

value DxScript::Func_ObjText_SetFixedWidth(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    float width = argv[1].as_float();
    obj->SetFixedWidth(width);
  }
  return value();
}

gstd::value
DxScript::Func_ObjText_SetAutoTransCenter(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) obj->bAutoCenter_ = argv[1].as_boolean();
  return value();
}

gstd::value
DxScript::Func_ObjText_SetHorizontalAlignment(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    TextAlignment align = (TextAlignment)argv[1].as_int();
    obj->SetHorizontalAlignment(align);
  }
  return value();
}

gstd::value
DxScript::Func_ObjText_SetVerticalAlignment(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    TextAlignment align = (TextAlignment)argv[1].as_int();
    obj->SetVerticalAlignment(align);
  }
  return value();
}

gstd::value
DxScript::Func_ObjText_SetSyntacticAnalysis(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) obj->SetSyntacticAnalysis(argv[1].as_boolean());
  return value();
}

value DxScript::Func_ObjText_GetText(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  String res = "";
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    res = obj->GetText();
  }
  return script->CreateStringValue(res);
}

value DxScript::Func_ObjText_GetTextLengthCU(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  size_t res = 0;
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    Vec<size_t> listCount = obj->GetTextCountCU();
    for (size_t iLine = 0; iLine < listCount.size(); ++iLine) {
      res += listCount[iLine];
    }
  }
  return script->CreateIntValue(res);
}

value DxScript::Func_ObjText_GetTextLengthCUL(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  Vec<size_t> listCount;
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) {
    listCount = obj->GetTextCountCU();
  }
  return script->CreateIntArrayValue(listCount);
}

value DxScript::Func_ObjText_GetTotalWidth(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int32_t res = 0;
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) res = obj->GetTotalWidth();
  return script->CreateFloatValue(res);
}

value DxScript::Func_ObjText_GetTotalHeight(script_machine *machine, int argc, const value *argv) {
  DxScript *script = (DxScript *)machine->data;
  int id = argv[0].as_int();
  int32_t res = 0;
  DxScriptTextObject *obj = script->GetObjectPointerAs<DxScriptTextObject>(id);
  if (obj) res = obj->GetTotalHeight();
  return script->CreateFloatValue(res);
}

// Dx関数：音声操作(DxSoundObject)
/*
*/
