#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/stage/ItemKind.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"

namespace danmakufu::stage {
class ShotVertexBufferContainer;
struct ItemSheet;
class ItemDataList;
class ItemData;
struct ItemDataFrame;

//*******************************************************************
// ItemDataList
//*******************************************************************
class ItemDataList {
private:
  BTreeMap<String, std::list<Box<ShotVertexBufferContainer>>> mapVertexBuffer_;
  HashMap<int, Box<ItemData>> mapData_; // by id: 0 and up, or a built-in item's

  void _AddSheet(const danmakufu::stage::ItemSheet &sheet, BTreeMap<int, Box<ItemData>> &mapData);

  void _LoadVertexBuffers(const String &name, Rc<Texture> texture, const Vec<ItemData *> &listAddData);

public:
  ItemData *GetData(int id) const {
    auto itr = mapData_.find(id);
    return itr != mapData_.end() ? itr->second.get() : nullptr;
  }

  bool AddItemDataList(const String &path, bool bReload);
};

// One frame of an item graphic, complete before ItemData keeps a list of them
struct ItemDataFrame {
  ItemDataList *listItemData_;

  // See ShotDataFrame's equivalent comment - only holds the frame's texture now.
  ShotVertexBufferContainer *pVertexBuffer_;

  irect rcSrc_;
  rect rcDst_;

  size_t frame_;

public:
  ItemDataFrame();

  irect *GetSourceRect() { return &rcSrc_; }

  rect *GetDestRect() { return &rcDst_; }

  ShotVertexBufferContainer *GetVertexBufferContainer() { return pVertexBuffer_; }

  static rect LoadDestRect(irect *src);
};

//*******************************************************************
// ItemData
//*******************************************************************
class ItemData {
  friend ItemDataList;

private:
  ItemDataList *listItemData_;

  // int typeItem_;
  BlendMode typeRender_;

  int alpha_;

  Box<ItemData> dataOut_;

  Vec<ItemDataFrame> listFrame_;
  size_t totalFrame_;

  ItemKind kind_;

public:
  ItemData(ItemDataList *listItemData);

  const ItemKind &GetKind() const { return kind_; }

  // int GetItemType() { return typeItem_; }
  BlendMode GetRenderType() const { return typeRender_; }

  int GetAlpha() const { return alpha_; }

  ItemData *GetOutData() { return dataOut_.get(); }

  ItemDataFrame *GetFrame(size_t frame);

  size_t GetFrameCount() const { return listFrame_.size(); }
};
} // namespace danmakufu::stage
