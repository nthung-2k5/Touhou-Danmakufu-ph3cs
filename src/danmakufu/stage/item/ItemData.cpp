#include "danmakufu/stage/item/ItemData.hpp"

#include "danmakufu/assets/Asset.hpp"
#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Stream.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/file/FileManager.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/stage/SheetReader.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/utility/ErrorUtility.hpp"
#include "danmakufu/utility/ScriptPath.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//*******************************************************************
// ItemDataList
//*******************************************************************
// See ShotDataList::_LoadVertexBuffers - the baked-vertex-buffer machinery is gone, this now
// just gives every frame a shared reference to the one texture this whole file loaded.
void ItemDataList::_LoadVertexBuffers(const String &name, Rc<Texture> texture,
                                         const Vec<ItemData *> &listAddData) {
  auto &containerList = mapVertexBuffer_[name];
  containerList.emplace_back(new ShotVertexBufferContainer(name));

  auto pVertexBufferContainer = containerList.back().get();
  pVertexBufferContainer->SetTexture(texture);

  for (auto &data : listAddData) {
    for (auto &frame : data->listFrame_) {
      frame.listItemData_ = this;
      frame.pVertexBuffer_ = pVertexBufferContainer;
    }
  }
}

bool ItemDataList::AddItemDataList(const String &path, bool bReload) {
  auto find = mapVertexBuffer_.find(path);
  if (find != mapVertexBuffer_.end()) {
    if (!bReload) {
      return true;
    } else {
      find->second.clear();
    }
  }

  String pathReduce = PathProperty::ReduceModuleDirectory(path);

  if (PathProperty::GetFileExtension(path) != ".toml") {
    DNH_LOG_ERROR("Failed to load item data: {} is an old sheet: convert it with tools/convert_sheet.py", pathReduce);
    return false;
  }

  Rc<Stream> stream = engine().files().getFileStream(path);
  if (!stream) throw Exception("AddItemDataList: " + ErrorUtility::GetFileNotFoundErrorMessage(pathReduce, true));

  Vec<byte> fileBuffer(stream->length());
  stream->read(fileBuffer);
  String source(reinterpret_cast<const char *>(fileBuffer.data()), fileBuffer.size());

  stage::ItemSheet sheet;
  if (String error; !stage::ItemSheet::parse(source, sheet, &error)) {
    DNH_LOG_ERROR("Failed to load item data: {}: {}", pathReduce, error);
    return false;
  }

  bool res = false;
  try {
    BTreeMap<int, Box<ItemData>> mapData;
    _AddSheet(sheet, mapData);

    const String pathImage = PathProperty::ResolveFrom(path, sheet.image);

    Rc<Texture> texture = TextureManager::instance().createFromFile(pathImage, false);
    if (texture == nullptr || texture->state() == AssetState::Error) {
      throw Exception("Failed to load the specified item texture.");
    }

    Vec<ItemData *> listAddData;

    size_t countFrame = 0;
    {
      size_t i = 0;
      for (auto &[id, data] : mapData) {
        if (data == nullptr) continue;

        for (auto &iFrame : data->listFrame_)
          iFrame.listItemData_ = this;
        countFrame += data->GetFrameCount();

        listAddData.push_back(data.get());
        auto &kept = mapData_[id];
        kept = std::move(data); // Moves Box object, do not use mapData after this point

        if (auto &dataOut = kept->dataOut_) {
          // Item data has an out frame

          dataOut->listFrame_[0].listItemData_ = this;
          ++countFrame;

          listAddData.push_back(dataOut.get());
        }

        ++i;
      }
    }

    _LoadVertexBuffers(path, texture, listAddData);

    DNH_LOG_INFO("Loaded item data: {}", pathReduce.c_str());
    res = true;
  } catch (Exception &e) {
    DNH_LOG_ERROR("Failed to load item data: {}: {}", pathReduce, e.what());
  } catch (...) {
    DNH_LOG_ERROR("Failed to load item data: {}: unknown error", pathReduce);
  }

  return res;
}

void ItemDataList::_AddSheet(const stage::ItemSheet &sheet, BTreeMap<int, Box<ItemData>> &mapData) {
  for (const auto &item : sheet.items) {
    auto data = std::make_unique<ItemData>(this);
    data->typeRender_ = item.render;
    data->alpha_ = item.alpha;
    data->kind_ = item.kind;

    const auto addFrame = [](ItemData &to, const int time, const irect &rect, const bool animated) {
      ItemDataFrame frame;
      frame.frame_ = animated ? time : 0;
      frame.rcSrc_ = rect;
      frame.rcDst_ = ItemDataFrame::LoadDestRect(&frame.rcSrc_);
      to.listFrame_.push_back(frame);
      to.totalFrame_ += time;
    };
    for (const auto &[time, rect] : item.frames) addFrame(*data, time, rect, item.animated);
    if (item.out) {
      data->dataOut_ = std::make_unique<ItemData>(this);
      addFrame(*data->dataOut_, 1, *item.out, false);
    }
    mapData[item.id] = std::move(data);
  }
}

//*******************************************************************
// ItemDataFrame
//*******************************************************************
ItemDataFrame::ItemDataFrame() : listItemData_(nullptr), pVertexBuffer_(nullptr), frame_(0) {}

rect ItemDataFrame::LoadDestRect(irect *src) {
  float width = src->width() / 2.0f;
  float height = src->height() / 2.0f;
  return rect::fromLTRB(-width, -height, width, height);
}

//*******************************************************************
// ItemData
//*******************************************************************
ItemData::ItemData(ItemDataList *listItemData)
    : listItemData_(listItemData),
      // typeItem_(-1),
      typeRender_(BlendMode::ALPHA), alpha_(255), totalFrame_(0) {}

ItemDataFrame *ItemData::GetFrame(size_t frame) {
  if (listFrame_.empty()) return nullptr;
  if (totalFrame_ <= 1U) return &listFrame_[0];

  frame = frame % totalFrame_;
  size_t total = 0;

  for (auto &iFrame : listFrame_) {
    total += iFrame.frame_;
    if (total >= frame) return &iFrame;
  }
  return &listFrame_[0];
}
