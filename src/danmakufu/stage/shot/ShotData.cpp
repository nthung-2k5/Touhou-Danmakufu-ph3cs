#include "danmakufu/stage/shot/ShotData.hpp"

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
#include "danmakufu/utility/ErrorUtility.hpp"
#include "danmakufu/utility/ScriptPath.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// ShotDataList
//****************************************************************************
ShotDataList::ShotDataList() {
  defaultDelayData_ = -1;
  defaultDelayColor_ = 0xffffffff; // Solid white
}

ShotDataList::~ShotDataList() {}

// Formerly baked per-frame VERTEX_TLX quads into a shared D3D9 vertex buffer, bucketed across
// multiple ShotVertexBufferContainers to stay under MAX_DATA=2048 quads each. Sprite2D now
// builds its own vertices from rcSrc_/rcDst_ at record() time, so this just needs to give every
// frame a shared reference to the one texture this whole file loaded.
void ShotDataList::_LoadVertexBuffers(const String &name, Rc<Texture> texture,
                                         const Vec<ShotData *> &listAddData) {
  auto &containerList = mapVertexBuffer_[name];
  containerList.emplace_back(new ShotVertexBufferContainer(name));

  auto pVertexBufferContainer = containerList.back().get();
  pVertexBufferContainer->SetTexture(texture);

  for (auto &data : listAddData) {
    for (auto &frame : data->listFrame_) {
      frame.listShotData_ = this;
      frame.pVertexBuffer_ = pVertexBufferContainer;
    }
  }
}

bool ShotDataList::AddShotDataList(const String &path, bool bReload) {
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
    DNH_LOG_ERROR("Failed to load shot data: {} is an old sheet: convert it with tools/convert_sheet.py", pathReduce);
    return false;
  }

  Rc<Stream> stream = engine().files().getFileStream(path);
  if (!stream) throw Exception("AddShotDataList: " + ErrorUtility::GetFileNotFoundErrorMessage(pathReduce, true));

  Vec<byte> fileBuffer(stream->length());
  stream->read(fileBuffer);
  String source(reinterpret_cast<const char *>(fileBuffer.data()), fileBuffer.size());

  stage::ShotSheet sheet;
  if (String error; !stage::ShotSheet::parse(source, sheet, &error)) {
    DNH_LOG_ERROR("Failed to load shot data: {}: {}", pathReduce, error);
    return false;
  }

  bool res = false;
  try {
    BTreeMap<int, Box<ShotData>> mapData;
    _AddSheet(sheet, mapData);

    const String pathImage = PathProperty::ResolveFrom(path, sheet.image);

    Rc<Texture> texture = TextureManager::instance().createFromFile(pathImage, false);
    if (texture == nullptr || texture->state() == AssetState::Error) {
      throw Exception("Failed to load the specified shot texture.");
    }

    Vec<ShotData *> listAddData;

    size_t countFrame = 0;
    {
      size_t i = 0;
      for (auto &[id, data] : mapData) {
        if (data == nullptr) continue;

        for (auto &iFrame : data->listFrame_)
          iFrame.listShotData_ = this;
        countFrame += data->GetFrameCount();

        listAddData.push_back(data.get());
        if (listData_.size() <= id) listData_.resize(id + 1);
        listData_[id] = std::move(data); // Moves Box object, do not use mapData after this point

        ++i;
      }
    }

    _LoadVertexBuffers(path, texture, listAddData);
    defaultDelayData_ = sheet.delayId.value_or(defaultDelayData_);
    defaultDelayColor_ = sheet.delayColor.value_or(defaultDelayColor_);

    DNH_LOG_INFO("Loaded shot data: {}", pathReduce.c_str());
    res = true;
  } catch (Exception &e) {
    DNH_LOG_ERROR("Failed to load shot data: {}: {}", pathReduce, e.what());
  } catch (...) {
    DNH_LOG_ERROR("Failed to load shot data: {}: unknown error", pathReduce);
  }

  return res;
}

void ShotDataList::_AddSheet(const stage::ShotSheet &sheet, BTreeMap<int, Box<ShotData>> &mapData) {
  for (const auto &shot : sheet.shots) {
    auto data = std::make_unique<ShotData>(this);
    data->typeRender_ = shot.render;
    data->typeDelayRender_ = shot.delayRender.value_or(data->typeDelayRender_);
    data->alpha_ = shot.alpha;
    // the shot's own, else the sheet's, else that of the sheet loaded before it
    data->idDefaultDelay_ = shot.delayId.value_or(sheet.delayId.value_or(defaultDelayData_));
    data->colorDelay_ = shot.delayColor.value_or(sheet.delayColor.value_or(defaultDelayColor_));

    for (const auto &[time, rect] : shot.frames) {
      ShotDataFrame frame;
      frame.frame_ = shot.animated ? time : 0;
      frame.rcSrc_ = rect;
      frame.rcDst_ = ShotDataFrame::LoadDestRect(&frame.rcSrc_);
      data->listFrame_.push_back(frame);
      data->totalFrame_ += time;
    }

    data->listCol_ = shot.circles;
    data->listBox_ = shot.boxes;
    data->angularVelocityMin_ = shot.angularVelocityMin;
    data->angularVelocityMax_ = shot.angularVelocityMax;
    data->bFixedAngle_ = shot.fixedAngle;
    mapData[shot.id] = std::move(data);
  }
}

//*******************************************************************
// ShotDataFrame
//*******************************************************************
ShotDataFrame::ShotDataFrame() {
  listShotData_ = nullptr;
  pVertexBuffer_ = nullptr;
  frame_ = 0;
}

rect ShotDataFrame::LoadDestRect(irect *src) {
  float width = src->width() / 2.0f;
  float height = src->height() / 2.0f;
  return rect::fromLTRB(-width, -height, width, height);
}

//*******************************************************************
// ShotData
//*******************************************************************
ShotData::ShotData(ShotDataList *listShotData) {
  listShotData_ = listShotData;

  typeRender_ = BlendMode::ALPHA;
  typeDelayRender_ = BlendMode::ADD_ARGB;

  alpha_ = 255;

  idDefaultDelay_ = -1;
  colorDelay_ = argb(255, 255, 255, 255);

  totalFrame_ = 0;

  angularVelocityMin_ = 0;
  angularVelocityMax_ = 0;
  bFixedAngle_ = false;
}

ShotData::~ShotData() {}

ShotDataFrame *ShotData::GetFrame(size_t frame) {
  if (totalFrame_ <= 1U) return &listFrame_[0];

  frame = frame % totalFrame_;
  size_t total = 0;

  for (auto &iFrame : listFrame_) {
    total += iFrame.frame_;
    if (total >= frame) return &iFrame;
  }
  return &listFrame_[0];
}
