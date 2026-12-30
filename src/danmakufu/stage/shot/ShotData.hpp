#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Texture.hpp"

namespace danmakufu::stage {
struct ShotSheet;
class ShotDataList;
class ShotData;
struct ShotDataFrame;
class ShotVertexBufferContainer;

//*******************************************************************
// ShotDataList
//*******************************************************************
class ShotDataList {
protected:
  BTreeMap<String, std::list<Box<ShotVertexBufferContainer>>> mapVertexBuffer_;
  Vec<Box<ShotData>> listData_;

  int defaultDelayData_;
  ArgbColor defaultDelayColor_;

  void _AddSheet(const danmakufu::stage::ShotSheet &sheet, BTreeMap<int, Box<ShotData>> &mapData);

  void _LoadVertexBuffers(const String &name, Rc<Texture> texture, const Vec<ShotData *> &listAddData);

public:
  ShotDataList();
  virtual ~ShotDataList();

  ShotData *GetData(int id) { return (id >= 0 && id < listData_.size()) ? listData_[id].get() : nullptr; }

  bool AddShotDataList(const String &path, bool bReload);
};

// One frame of a shot graphic, complete before ShotData keeps a list of them
struct ShotDataFrame {
  ShotDataList *listShotData_;

  // Only holds the frame's texture now - the old baked-per-frame D3D9 vertex buffer
  // (VERTEX_TLX quads in a shared VertexBuffer, indexed by vertexOffset_) is gone; Sprite2D/
  // MeshPrimitive2D build their own vertices from rcSrc_/rcDst_ at record() time instead.
  ShotVertexBufferContainer *pVertexBuffer_;

  irect rcSrc_;
  rect rcDst_;

  size_t frame_;

public:
  ShotDataFrame();

  irect *GetSourceRect() { return &rcSrc_; }

  rect *GetDestRect() { return &rcDst_; }

  ShotVertexBufferContainer *GetVertexBufferContainer() { return pVertexBuffer_; }

  static rect LoadDestRect(irect *src);
};

//*******************************************************************
// ShotData
//*******************************************************************
class ShotData {
  friend ShotDataList;

private:
  ShotDataList *listShotData_;

  BlendMode typeRender_;
  BlendMode typeDelayRender_;

  int alpha_;

  int idDefaultDelay_;
  ArgbColor colorDelay_;

  Vec<ShotDataFrame> listFrame_;
  size_t totalFrame_;

  Vec<geometry::Circle> listCol_;
  Vec<geometry::RoundedBox> listBox_; // collision_rect / collision_capsule, in the same coordinates as listCol_

  double angularVelocityMin_;
  double angularVelocityMax_;
  bool bFixedAngle_;

public:
  ShotData(ShotDataList *listShotData);
  virtual ~ShotData();

  ShotDataList *GetShotDataList() { return listShotData_; }

  BlendMode GetRenderType() { return typeRender_; }

  BlendMode GetDelayRenderType() { return typeDelayRender_; }

  int GetAlpha() { return alpha_; }

  int GetDefaultDelayID() { return idDefaultDelay_; }

  ArgbColor GetDelayColor() { return colorDelay_; }

  ShotDataFrame *GetFrame(size_t frame);

  size_t GetFrameCount() { return listFrame_.size(); }

  const Vec<geometry::Circle> &GetIntersectionCircleList() { return listCol_; }

  const Vec<geometry::RoundedBox> &GetIntersectionBoxList() { return listBox_; }

  double GetAngularVelocityMin() { return angularVelocityMin_; }

  double GetAngularVelocityMax() { return angularVelocityMax_; }

  bool IsFixedAngle() { return bFixedAngle_; }
};

//*******************************************************************
// ShotVertexBufferContainer
//	Formerly a baked D3D9 vertex-buffer pool (up to MAX_DATA=2048 quads per buffer); now just
//	a named texture holder shared by every ShotData/ItemData frame loaded from the same
//	image file (see ShotDataList::_LoadVertexBuffers / ItemDataList's equivalent).
//*******************************************************************
class ShotVertexBufferContainer {
  friend ShotDataList;

private:
  String name_;
  Rc<Texture> texture_;

public:
  ShotVertexBufferContainer(const String &name) : name_(name) {}

  void SetTexture(Rc<Texture> texture) { texture_ = texture; }

  const Rc<Texture> &GetTexture() const { return texture_; }
};
} // namespace danmakufu::stage
