
#include "../File/FileManager.hpp"
#include "../Objects/DxUtility.hpp"
#include "../Graphics/FrameRenderer.hpp"
#include "Core/Log.hpp"
#include "StgItem.hpp"
#include "StgPlayer.hpp"
#include "StgSheet.hpp"
#include "StgStageController.hpp"
#include "Engine.hpp"

//*******************************************************************
// StgItemManager
//*******************************************************************
StgItemManager::StgItemManager(StgStageController *stageController) {
  stageController_ = stageController;

  listItemData_ = std::make_unique<StgItemDataList>();

  const String dir = PathProperty::GetModuleDirectory() + "resource/img/";

  {
    listSpriteDigit_.reset(new SpriteList2D());

    String pathDigit = PathProperty::GetUnique(dir + "System_Stg_Digit.png");
    listSpriteDigit_->material.texture = TextureManager::instance().createFromFile(pathDigit, false);
  }

  rcDeleteClip_ = irect::fromLTRB(-64, 0, 64, 64);

  filterMin_ = D3DTEXF_LINEAR;
  filterMag_ = D3DTEXF_LINEAR;

  // The built-in items are a sheet like any other. The stage goes on without it: its built-in items are not seen then.
  const String pathDefault = PathProperty::GetUnique(PathProperty::GetModuleDirectory() + "resource/stg/DefaultItems.toml");
  bool loaded = false;
  try {
    loaded = LoadItemData(pathDefault);
  } catch (Exception &e) {
    DNH_LOG_ERROR("{}", e.what());
  }
  if (!loaded) DNH_LOG_ERROR("The built-in items have no pictures or rules: [{}] could not be loaded", pathDefault);

  bCancelToPlayer_ = false;
  bAllItemToPlayer_ = false;

  useDefaultBonusItem = true;
  defaultItemSpeedMultiplier = 1;

  {
    // One for each sub-layer (items are always RenderLayer::World); LoadRenderQueue() adds more for the layers scripts define
    listRenderQueue_.resize(LayerOrder::ENGINE_COUNT);
  }
}

void StgItemManager::Work() {
  auto objPlayer = stageController_->GetPlayerObject();
  if (objPlayer == nullptr) return;

  float px = static_cast<float>(objPlayer->GetX());
  float py = static_cast<float>(objPlayer->GetY());
  int playerRadiusSq = static_cast<int>(objPlayer->GetItemIntersectionRadius() * objPlayer->GetItemIntersectionRadius());
  int playerPOC = objPlayer->GetAutoItemCollectY();

  for (auto itr = listObj_.begin(); itr != listObj_.end();) {
    auto &obj = *itr;

    if (obj->IsDeleted()) {
      // obj->Clear();
      itr = listObj_.erase(itr);
    } else {
      if (objPlayer->GetState() != StgPlayerObject::STATE_NORMAL) {
        // If player is dead, cancel existing move-to-player movement
        if (obj->isMovingToPlayer) {
          obj->isMovingToPlayer = false;
          obj->NotifyItemCancelEvent(StgItemObject::CancelType::PlayerDead);
        }
      } else {
        float dx = static_cast<float>(px - obj->position[0]);
        float dy = static_cast<float>(py - obj->position[1]);
        int radius = static_cast<int>(dx * dx + dy * dy);

        // The player picks an item up within its own item radius (24 pixels by default, ph3's GetItemIntersectionRadius), or within the
        // item's, whichever is larger
        if (obj->isIntersectEnable && (static_cast<uint32_t>(radius) <= obj->itemIntersectRadius || radius <= playerRadiusSq)) {
          obj->Intersect(nullptr, nullptr);
        } else {
          int flags = obj->moveToPlayerFlags;

          if (bCancelToPlayer_ && obj->isMovingToPlayer) {
            // If receiving cancel event, set value to false and emit event

            obj->isMovingToPlayer = false;
            obj->NotifyItemCancelEvent(StgItemObject::CancelType::CancelAll);
          } else if (flags != 0 && !obj->isMovingToPlayer) {
            struct Param {
              StgItemObject::CollectType typeCollect;
              uint64_t eventParam;
            };

            Option<Param> moveToPlayer;

            if ((flags & StgItemObject::MoveToPlayerFlag_PlayerScope) && radius <= playerRadiusSq) {
              // Player item scope collection

              moveToPlayer = {
                  StgItemObject::CollectType::PlayerScope,
                  (uint64_t)objPlayer->GetItemIntersectionRadius(),
              };
            } else if ((flags & StgItemObject::MoveToPlayerFlag_CollectAllItems) && bAllItemToPlayer_) {
              // CollectAllItems collection

              moveToPlayer = {
                  StgItemObject::CollectType::CollectAll,
                  0,
              };
            } else if ((flags & StgItemObject::MoveToPlayerFlag_PlayerPoc) && py <= playerPOC) {
              // POC collection

              moveToPlayer = {
                  StgItemObject::CollectType::PlayerPoc,
                  (uint64_t)playerPOC,
              };
            } else if (flags & StgItemObject::MoveToPlayerFlag_Circle) {
              // CollectItemsInCircle collection

              for (DxCircle &circle : listCircleToPlayer_) {
                float rr = circle.GetR() * circle.GetR();

                double distSq = Math::HypotSq(obj->position[0] - circle.GetX(), obj->position[1] - circle.GetY());

                if (distSq <= rr) {
                  moveToPlayer = {
                      StgItemObject::CollectType::InCircle,
                      (uint64_t)circle.GetR(),
                  };
                }
              }
            }

            if (moveToPlayer) {
              obj->isMovingToPlayer = true;
              obj->NotifyItemCollectEvent(moveToPlayer->typeCollect, moveToPlayer->eventParam);
            }
          }
        }
      }

      ++itr;
    }
  }

  listCircleToPlayer_.clear();

  bAllItemToPlayer_ = false;
  bCancelToPlayer_ = false;
}

Array<BlendMode, StgItemManager::BLEND_COUNT> StgItemManager::blendTypeRenderOrder = {
    BlendMode::ADD_ARGB, BlendMode::ADD_RGB,     BlendMode::SHADOW, BlendMode::MULTIPLY,
    BlendMode::SUBTRACT, BlendMode::INV_DESTRGB, BlendMode::ALPHA,  BlendMode::ALPHA_INV,
};

// The score numbers all go into the one listSpriteDigit_, enqueued exactly once per frame: unlike the QuadBatchPool the items draw
// through, a SpriteList2D can't be rebuilt and enqueued again for the next sub-layer within a frame (the collect pass enqueues a
// pointer, not a snapshot). So they are drawn here, before the per-sub-layer Render() walk, at the stage's item sub-layer.
void StgItemManager::LoadRenderQueue() {
  quadBatches_.reset();

  for (size_t i = 0; i < listRenderQueue_.size(); ++i) {
    listRenderQueue_[i].count = 0;
    listRenderQueue_[i].blends = 0;
  }

  listSpriteDigit_->clear();

  for (auto &obj : listObj_) {
    if (obj->IsDeleted() || !obj->IsActive() || !obj->IsVisible()) continue;

    obj->RenderDigits();

    StgItemData *data = obj->_GetItemData();
    if (data == nullptr) continue;
    obj->renderData_ = data;
    obj->renderBlend_ = obj->GetBlendType() == BlendMode::NONE ? data->GetRenderType() : obj->GetBlendType();

    const size_t subLayer = obj->GetRenderSubLayer();
    if (subLayer >= listRenderQueue_.size()) listRenderQueue_.resize(subLayer + 1);
    auto &[count, blends, listItem] = listRenderQueue_[subLayer];

    if (count >= listItem.size()) listItem.resize(std::max<size_t>(32, listItem.size() * 2));
    listItem[count++] = obj.get();
    blends |= 1U << (static_cast<uint32_t>(obj->renderBlend_) & 31U);
  }

  u16 itemSubLayer = stageController_->GetStageInformation()->GetItemObjectSubLayer();

  listSpriteDigit_->blendMode = BlendMode::ADD_ARGB;
  listSpriteDigit_->layer = RenderLayer::World;
  listSpriteDigit_->subLayer = itemSubLayer;
  engine().frameRenderer().layers().enqueue(*listSpriteDigit_);
}

void StgItemManager::Render(const u16 subLayer) {
  if (subLayer >= listRenderQueue_.size()) return;

  const auto &[count, blends, renderItems] = listRenderQueue_[subLayer];
  if (count == 0) return;

  for (auto blend : blendTypeRenderOrder) {
    if (!(blends & (1U << static_cast<uint32_t>(blend)))) continue;
    for (size_t i = 0; i < count; ++i) {
      StgItemObject *pItem = renderItems[i];
      pItem->Render(blend);
    }
  }
}

bool StgItemManager::LoadItemData(const String &path, bool bReload) {
  return listItemData_->AddItemDataList(path, bReload);
}

Rc<StgItemObject> StgItemManager::CreateItem(ItemType type) {
  auto res = std::make_shared<StgItemObject>(stageController_);
  if (isBuiltInItem(static_cast<int>(type))) {
    res->SetImageID(static_cast<int>(type));
    res->SetMoveType(res->GetKind().startMove);
  }
  res->itemType = type;

  return res;
}

Rc<StgItemObject> StgItemManager::CreateSheetItem(const int id) {
  if (isBuiltInItem(id)) return CreateItem(static_cast<ItemType>(id));

  Rc<StgItemObject> res = CreateItem(ItemType::User);
  res->SetImageID(id);
  res->SetMoveType(res->GetKind().startMove);
  return res;
}

bool StgItemManager::SetBonusItem(const int id) {
  if (listItemData_->GetData(id) == nullptr) return false;
  bonusItem_ = id;
  return true;
}

void StgItemManager::DropBonusItem(const double x, const double y) {
  if (!useDefaultBonusItem || GetItemCount() >= ITEM_MAX) return;

  Rc<StgItemObject> obj = CreateSheetItem(bonusItem_);
  if (stageController_->GetMainObjectManager()->AddObject(obj) == ID_INVALID) return;
  AddItem(obj);

  // (both positions: it is drawn this frame, before it first moves)
  obj->SetX(static_cast<float>(x));
  obj->SetY(static_cast<float>(y));
  obj->position = {x, y};
  obj->SetToPosition(Math::DVec2{x, y - 128});

  const StgItemKind &kind = obj->GetKind();
  obj->score = static_cast<int64_t>(kind.bonusBase + static_cast<double>(stageController_->GetStageInformation()->GetGraze()) * kind.bonusPerGraze);
}

void StgItemManager::CollectItemsAll() { bAllItemToPlayer_ = true; }

void StgItemManager::CollectItemsInCircle(const DxCircle &circle) { listCircleToPlayer_.push_back(circle); }

void StgItemManager::CancelCollectItems() { bCancelToPlayer_ = true; }

Vec<int> StgItemManager::GetItemIdInCircle(int cx, int cy, Option<int> radius, Option<ItemType> itemType) {
  int r = radius.has_value() ? *radius : 0;
  int rr = r * r;

  Vec<int> res;
  for (Rc<StgItemObject> &obj : listObj_) {
    if (obj->IsDeleted()) continue;
    if (itemType.has_value() && (*itemType != obj->itemType)) continue;

    bool inRadius = Math::HypotSq<int>(static_cast<int>(cx - obj->position[0]), static_cast<int>(cy - obj->position[1])) <= rr;
    if (!radius.has_value() || inRadius) res.push_back(obj->GetObjectID());
  }

  return res;
}

//*******************************************************************
// StgItemDataList
//*******************************************************************
// See StgShotDataList::_LoadVertexBuffers - the baked-vertex-buffer machinery is gone, this now
// just gives every frame a shared reference to the one texture this whole file loaded.
void StgItemDataList::_LoadVertexBuffers(const String &name, Rc<Texture> texture,
                                         const Vec<StgItemData *> &listAddData) {
  auto &containerList = mapVertexBuffer_[name];
  containerList.emplace_back(new StgShotVertexBufferContainer(name));

  auto pVertexBufferContainer = containerList.back().get();
  pVertexBufferContainer->SetTexture(texture);

  for (auto &data : listAddData) {
    for (auto &frame : data->listFrame_) {
      frame.listItemData_ = this;
      frame.pVertexBuffer_ = pVertexBufferContainer;
    }
  }
}

bool StgItemDataList::AddItemDataList(const String &path, bool bReload) {
  auto find = mapVertexBuffer_.find(path);
  if (find != mapVertexBuffer_.end()) {
    if (!bReload) {
      return true;
    } else {
      find->second.clear();
    }
  }

  String pathReduce = PathProperty::ReduceModuleDirectory(path);

  Rc<Stream> stream = engine().files().getFileStream(path);
  if (!stream) throw Exception("AddItemDataList: " + ErrorUtility::GetFileNotFoundErrorMessage(pathReduce, true));

  Vec<byte> fileBuffer(stream->length());
  stream->read(fileBuffer);
  String source(reinterpret_cast<const char *>(fileBuffer.data()), fileBuffer.size());

  bool res = false;
  Scanner scanner(source);
  try {
    BTreeMap<int, Box<StgItemData>> mapData;
    String pathImage = "";

    const bool isToml = PathProperty::GetFileExtension(path) == ".toml";
    if (isToml) {
      stg::ItemSheet sheet;
      String error;
      if (!stg::ItemSheet::parse(source, sheet, &error)) {
        DNH_LOG_ERROR("Failed to load item data: {}: {}", pathReduce, error);
        return false;
      }
      _AddSheet(sheet, mapData);
      pathImage = sheet.image;
    }

    while (!isToml && scanner.HasNext()) {
      Token &tok = scanner.Next();
      if (tok.type() == Token::Type::TK_EOF)
        break;
      else if (tok.type() == Token::Type::TK_ID) {
        String element = tok.element();
        if (element == "ItemData") {
          _ScanItem(mapData, scanner);
        } else if (element == "item_image") {
          scanner.CheckType(scanner.Next(), Token::Type::TK_EQUAL);
          pathImage = scanner.Next().asString();
        }

        if (scanner.HasNext()) tok = scanner.Next();
      }
    }

    if (pathImage.size() == 0) throw Exception("Item texture must be set.");
    pathImage = PathProperty::ResolveFrom(path, pathImage);

    Rc<Texture> texture = TextureManager::instance().createFromFile(pathImage, false);
    if (texture == nullptr || texture->state() == AssetState::Error) {
      throw Exception("Failed to load the specified item texture.");
    }

    Vec<StgItemData *> listAddData;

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
    String log = std::format("Failed to load item data: {}\r\n\t[Line={}] ({})", pathReduce,
                              scanner.GetCurrentLine(), e.what());
    DNH_LOG_ERROR("{}", log);
    res = false;
  } catch (...) {
    String log = std::format("Failed to load item data: {}\r\n\t[Line={}] (Unknown error.)",
                              pathReduce, scanner.GetCurrentLine());
    DNH_LOG_ERROR("{}", log);
    res = false;
  }

  return res;
}

void StgItemDataList::_AddSheet(const stg::ItemSheet &sheet, BTreeMap<int, Box<StgItemData>> &mapData) {
  for (const auto &item : sheet.items) {
    auto data = std::make_unique<StgItemData>(this);
    data->typeRender_ = item.render;
    data->alpha_ = item.alpha;
    data->kind_ = item.kind;

    const auto addFrame = [](StgItemData &to, const int time, const irect &rect, const bool animated) {
      StgItemDataFrame frame;
      frame.frame_ = animated ? time : 0;
      frame.rcSrc_ = rect;
      frame.rcDst_ = StgItemDataFrame::LoadDestRect(&frame.rcSrc_);
      to.listFrame_.push_back(frame);
      to.totalFrame_ += time;
    };
    for (const auto &[time, rect] : item.frames) addFrame(*data, time, rect, item.animated);
    if (item.out) {
      data->dataOut_ = std::make_unique<StgItemData>(this);
      addFrame(*data->dataOut_, 1, *item.out, false);
    }
    mapData[item.id] = std::move(data);
  }
}

void StgItemDataList::_ScanItem(BTreeMap<int, Box<StgItemData>> &mapData, Scanner &scanner) {
  Token &tok = scanner.Next();
  if (tok.type() == Token::Type::TK_NEWLINE) tok = scanner.Next();
  scanner.CheckType(tok, Token::Type::TK_OPENC);

  StgItemDataList *ptrThis = this;

  struct Data {
    Box<StgItemData> itemData;
    Option<int> id;
    // int typeItem = -1;
  } data;

  data.itemData = std::make_unique<StgItemData>(this);

  //--------------------------------------------------------------

#define LAMBDA_SETI(m)                                                                                                 \
  [](Data *i, Scanner &s) {                                                                                            \
    s.CheckType(s.Next(), Token::Type::TK_EQUAL);                                                                      \
    i->m = s.Next().asInteger();                                                                                      \
  }
  auto funcSetRect = [](Data *i, Scanner &s) {
    Vec<String> list = s.GetArgumentList();

    if (list.size() < 4) throw Exception("Invalid argument list size (expected 4)");

    irect rect = irect::fromLTRB(atoi(list[0].c_str()), atoi(list[1].c_str()), atoi(list[2].c_str()),
                                 atoi(list[3].c_str()));

    StgItemDataFrame dFrame;
    dFrame.rcSrc_ = rect;
    dFrame.rcDst_ = StgItemDataFrame::LoadDestRect(&rect);

    i->itemData->listFrame_ = {dFrame};
    i->itemData->totalFrame_ = 1;
  };
  auto funcSetOut = [&ptrThis](Data *i, Scanner &s) {
    Vec<String> list = s.GetArgumentList();

    if (list.size() < 4) throw Exception("Invalid argument list size (expected 4)");

    irect rect = irect::fromLTRB(atoi(list[0].c_str()), atoi(list[1].c_str()), atoi(list[2].c_str()),
                                 atoi(list[3].c_str()));

    StgItemDataFrame dFrame;
    dFrame.rcSrc_ = rect;
    dFrame.rcDst_ = StgItemDataFrame::LoadDestRect(&rect);

    StgItemData *out = new StgItemData(ptrThis);
    out->listFrame_ = {dFrame};
    out->totalFrame_ = 1;
    i->itemData->dataOut_.reset(out);
  };
  auto funcSetBlendType = [](Data *i, Scanner &s) {
    s.CheckType(s.Next(), Token::Type::TK_EQUAL);

    static const HashMap<String, BlendMode> mapBlendType = {
        {"ADD", BlendMode::ADD_RGB},         {"ADD_RGB", BlendMode::ADD_RGB},   {"ADD_ARGB", BlendMode::ADD_ARGB},
        {"MULTIPLY", BlendMode::MULTIPLY},   {"SUBTRACT", BlendMode::SUBTRACT}, {"SHADOW", BlendMode::SHADOW},
        {"ALPHA_INV", BlendMode::ALPHA_INV},
    };

    BlendMode typeRender = BlendMode::ALPHA;
    auto itr = mapBlendType.find(s.Next().element());
    if (itr != mapBlendType.end()) typeRender = itr->second;

    i->itemData->typeRender_ = typeRender;
  };
  auto readBoolean = [](Scanner &s) {
    s.CheckType(s.Next(), Token::Type::TK_EQUAL);
    const String word = s.Next().element();
    if (word != "true" && word != "false") throw Exception("Expected true or false, not " + word);
    return word == "true";
  };
  auto readNumber = [](Scanner &s) {
    s.CheckType(s.Next(), Token::Type::TK_EQUAL);
    return s.Next().asReal();
  };
  auto funcSetOutColor = [](Data *i, Scanner &s) {
    Vec<String> list = s.GetArgumentList();
    if (list.size() < 3) throw Exception("Invalid argument list size (expected 3)");
    const auto channel = [&](const size_t at) { return DxMath::ClampColorByte(static_cast<float>(atoi(list[at].c_str()))); };
    i->itemData->kind_.outColor = D3DCOLOR_ARGB(255, channel(0), channel(1), channel(2));
  };
  auto funcSetStartMove = [](Data *i, Scanner &s) {
    using MoveType = StgItemKind::MoveType;
    static const HashMap<String, MoveType> mapMoveType = {
        {"NONE", MoveType::None}, {"TO_POSITION", MoveType::ToPosition}, {"DOWN", MoveType::Down}, {"TO_PLAYER", MoveType::ToPlayer},
    };
    s.CheckType(s.Next(), Token::Type::TK_EQUAL);
    const String word = s.Next().element();
    auto itr = mapMoveType.find(word);
    if (itr == mapMoveType.end()) throw Exception("start_move is NONE, TO_POSITION, DOWN or TO_PLAYER, not " + word);
    i->itemData->kind_.startMove = itr->second;
  };
  auto funcSetPlayerDown = [](Data *i, Scanner &s) {
    s.CheckType(s.Next(), Token::Type::TK_EQUAL);
    const String word = s.Next().element();
    if (word != "keep" && word != "award") throw Exception("on_player_down is keep or award, not " + word);
    i->itemData->kind_.awardOnPlayerDown = word == "award";
  };
  auto funcSetBonusScore = [](Data *i, Scanner &s) {
    Vec<String> list = s.GetArgumentList();
    if (list.empty()) throw Exception("Invalid argument list size (expected 1 or 2)");
    i->itemData->kind_.bonusBase = atof(list[0].c_str());
    i->itemData->kind_.bonusPerGraze = list.size() > 1 ? atof(list[1].c_str()) : 0;
  };
  auto funcLoadAnimation = [](Data *i, Scanner &s) {
    i->itemData->listFrame_.clear();
    i->itemData->totalFrame_ = 0;
    _ScanAnimation(i->itemData.get(), s);
  };

  // Do NOT use [&] lambdas
  static const HashMap<String, std::function<void(Data *, Scanner &)>> mapFunc = {
      {"id", LAMBDA_SETI(id)},
      //{ "type", LAMBDA_SETI(typeItem) },
      {"alpha", LAMBDA_SETI(itemData->alpha_)},
      {"rect", funcSetRect},
      {"out", funcSetOut},
      {"render", funcSetBlendType},
      {"AnimationData", funcLoadAnimation},
      {"scale", [readNumber](Data *i, Scanner &s) { i->itemData->kind_.scale = readNumber(s); }},
      {"out_color", funcSetOutColor},
      {"out_y", [readNumber](Data *i, Scanner &s) { i->itemData->kind_.outY = readNumber(s); }},
      {"out_from", [readNumber](Data *i, Scanner &s) { i->itemData->kind_.outFrom = readNumber(s); }},
      {"start_move", funcSetStartMove},
      {"add_score", [readBoolean](Data *i, Scanner &s) { i->itemData->kind_.addScore = readBoolean(s); }},
      {"score_text", [readBoolean](Data *i, Scanner &s) { i->itemData->kind_.scoreText = readBoolean(s); }},
      {"get_event", [readBoolean](Data *i, Scanner &s) { i->itemData->kind_.getEvent = readBoolean(s); }},
      {"on_player_down", funcSetPlayerDown},
      {"bonus_score", funcSetBonusScore},
  };

#undef LAMBDA_SETI
#undef LAMBDA_CREATELIST

  //--------------------------------------------------------------

  while (true) {
    tok = scanner.Next();
    if (tok.type() == Token::Type::TK_CLOSEC) {
      break;
    } else if (tok.type() == Token::Type::TK_ID) {
      String element = tok.element();

      auto itrFind = mapFunc.find(element);
      if (itrFind != mapFunc.end()) itrFind->second(&data, scanner);
    }
  }

  if (data.id && (*data.id >= 0 || isBuiltInItem(*data.id))) {
    // TODO: WTF did this do??
    /*if (data.typeItem < 0)
            data.typeItem = data.id;
    data.itemData->typeItem_ = data.typeItem;*/

    mapData[*data.id] = std::move(data.itemData);
  }
}

void StgItemDataList::_ScanAnimation(StgItemData *itemData, Scanner &scanner) {
  Token &tok = scanner.Next();
  if (tok.type() == Token::Type::TK_NEWLINE) tok = scanner.Next();
  scanner.CheckType(tok, Token::Type::TK_OPENC);

  while (true) {
    tok = scanner.Next();
    if (tok.type() == Token::Type::TK_CLOSEC) {
      break;
    } else if (tok.type() == Token::Type::TK_ID) {
      String element = tok.element();

      if (element == "animation_data") {
        Vec<String> list = scanner.GetArgumentList();

        if (list.size() < 5) throw Exception("Invalid argument list size (expected 5)");

        int frame = atoi(list[0].c_str());
        irect rect = irect::fromLTRB(atoi(list[1].c_str()), atoi(list[2].c_str()), atoi(list[3].c_str()),
                                     atoi(list[4].c_str()));

        StgItemDataFrame dFrame;
        dFrame.frame_ = frame;
        dFrame.rcSrc_ = rect;
        dFrame.rcDst_ = StgItemDataFrame::LoadDestRect(&rect);

        itemData->listFrame_.push_back(dFrame);
        itemData->totalFrame_ += frame;
      }
    }
  }
}

//*******************************************************************
// StgItemDataFrame
//*******************************************************************
StgItemDataFrame::StgItemDataFrame() : listItemData_(nullptr), pVertexBuffer_(nullptr), frame_(0) {}

rect StgItemDataFrame::LoadDestRect(irect *src) {
  float width = src->width() / 2.0f;
  float height = src->height() / 2.0f;
  return rect::fromLTRB(-width, -height, width, height);
}

//*******************************************************************
// StgItemData
//*******************************************************************
StgItemData::StgItemData(StgItemDataList *listItemData)
    : listItemData_(listItemData),
      // typeItem_(-1),
      typeRender_(BlendMode::ALPHA), alpha_(255), totalFrame_(0) {}

StgItemDataFrame *StgItemData::GetFrame(size_t frame) {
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

//*******************************************************************
// StgItemObject
//*******************************************************************
StgItemObject::StgItemObject(StgStageController *stageController)
    : StgMoveObject(stageController), frameWork_(0), idImage_(-1), itemType(ItemType::User), score(0), useDefaultScoreText(true),
      isMovingToPlayer(false), moveToPlayerFlags(MoveToPlayerFlag_All), canAutoDelete(true), isIntersectEnable(true),
      itemIntersectRadius(16 * 16), isDefaultCollectionMove(true), isRoundingPosition(false) {
  typeObject_ = TypeObject::Item;

  pattern_.reset(new StgMovePattern_Item(this));
  SetMoveType(StgMovePattern_Item::ItemMoveType::Down);
  color_ = D3DCOLOR_ARGB(255, 255, 255, 255);

  // Like a shot: no blend type of its own, so an item draws with the `render=` of its ItemData until a script sets one.
  SetBlendType(BlendMode::NONE);

  SetRenderLayer(RenderLayer::World);
  SetRenderSubLayer(stageController_->GetStageInformation()->GetItemObjectSubLayer());
}

void StgItemObject::Clone(DxScriptObjectBase *_src) {
  DxScriptShaderObject::Clone(_src);

  auto src = (StgItemObject *)_src;
  StgMoveObject::Copy((StgMoveObject *)src);
  StgIntersectionObject::Copy((StgIntersectionObject *)src);

  itemType = src->itemType;
  frameWork_ = src->frameWork_;
  score = src->score;

  isMovingToPlayer = src->isMovingToPlayer;
  moveToPlayerFlags = src->moveToPlayerFlags;

  useDefaultScoreText = src->useDefaultScoreText;
  canAutoDelete = src->canAutoDelete;
  isIntersectEnable = src->isIntersectEnable;
  itemIntersectRadius = src->itemIntersectRadius;
  isDefaultCollectionMove = src->isDefaultCollectionMove;
  isRoundingPosition = src->isRoundingPosition;

  idImage_ = src->idImage_;
  renderTarget_ = src->renderTarget_;
}

void StgItemObject::Work() {
  if (enableMovement) {
    // If the item is supposed to be moving towards the player but there's no attached item move pattern,
    //    initialize a new one

    bool noMovePattern = GetPattern() == nullptr || GetPattern()->GetType() != MovePatternType::Item;

    if (noMovePattern && isDefaultCollectionMove && isMovingToPlayer) {
      auto pattern = new StgMovePattern_Item(this);
      pattern->itemMoveType = StgMovePattern_Item::ItemMoveType::ToPlayer;

      pattern_.reset(pattern);
    }
  }

  StgMoveObject::_Move();
  SetX(static_cast<float>(position[0]));
  SetY(static_cast<float>(position[1]));

  _DeleteInAutoClip();

  // Twice, as custom items always did: the frames of their AnimationData go by at double speed
  frameWork_ += 2;

  if (!IsDeleted() && GetKind().awardOnPlayerDown) {
    const Rc<StgPlayerObject> objPlayer = stageController_->GetPlayerObject();
    if (objPlayer && objPlayer->GetState() != StgPlayerObject::STATE_NORMAL) Intersect(nullptr, nullptr);
  }
}

void StgItemObject::SetImageID(int id) {
  if (!isBuiltInItem(static_cast<int>(itemType))) idImage_ = id;
}

StgItemData *StgItemObject::_GetItemData() {
  StgItemManager *itemManager = stageController_->GetItemManager();

  if (auto dataList = itemManager->GetItemDataList()) {
    return dataList->GetData(idImage_);
  }
  return nullptr;
}

const StgItemKind &StgItemObject::GetKind() {
  static const StgItemKind plain;
  const StgItemData *data = _GetItemData();
  return data ? data->GetKind() : plain;
}

namespace {
u8color4 multiply(const u8color4 a, const u8color4 b) {
  const auto channel = [](const int x, const int y) { return static_cast<u8>((x * y + 127) / 255); };
  return {channel(a.r(), b.r()), channel(a.g(), b.g()), channel(a.b(), b.b()), channel(a.a(), b.a())};
}
} // namespace

void StgItemObject::Render(BlendMode targetBlend) {
  StgItemManager *itemManager = stageController_->GetItemManager();

  if (renderBlend_ != targetBlend) return;
  StgItemData *itemData = renderData_;

  vec2 rPos(position_), rScale, rAngle;
  D3DCOLOR rColor;

  StgItemDataFrame *itemFrame = itemData->GetFrame(frameWork_);
  if (itemFrame == nullptr) return;
  StgItemData *outData = itemData->GetOutData();
  const StgItemKind &kind = itemData->GetKind();

  irect *rcSrc = itemFrame->GetSourceRect();

  const bool bOutY = kind.outFrom ? position_.y <= *kind.outFrom : position_.y + rcSrc->height() / 2 <= 0;

  if (!bOutY) {
    rScale = vec2(scale_) * kind.scale;
    rAngle = vec2(cosf(angle_.z), sinf(angle_.z));
  } else {
    rPos.y = kind.outY ? *kind.outY : static_cast<float>((rcSrc->bottom() - rcSrc->top()) / 2);
    rScale = vec2(kind.scale);
    rAngle = vec2(1, 0);
  }

  if (isRoundingPosition) {
    rPos.x = roundf(rPos.x);
    rPos.y = roundf(rPos.y);
  }

  rColor = color_;
  {
    float alphaRate = itemData->GetAlpha() / 255.0f;
    byte alpha = DxMath::ClampColorByte(((rColor >> 24) & 0xff) * alphaRate);
    rColor = (rColor & 0x00ffffff) | (alpha << 24);
  }

  StgItemDataFrame *targetFrame = bOutY ? (outData ? outData->GetFrame(0) : nullptr) : itemFrame;
  if (targetFrame == nullptr) return;

  StgShotVertexBufferContainer *pVB = targetFrame->GetVertexBufferContainer();
  if (pVB == nullptr) return;

  // Drawn like the shots, many to a draw call
  Transform transform;
  transform.position = vec3(rPos.x, rPos.y, position_.z);
  transform.angle = vec3(0.f, 0.f, atan2f(rAngle.y, rAngle.x));
  transform.scale = vec3(rScale.x, rScale.y, 1.f);

  itemManager->GetQuadBatches().draw(engine().frameRenderer().layers(), {
    .texture = pVB->GetTexture(),
    .shader = shader_,
    .blend = targetBlend,
    .minFilter = DxMath::ToTextureFilter(itemManager->GetTextureFilterMin()),
    .magFilter = DxMath::ToTextureFilter(itemManager->GetTextureFilterMag()),
    .layer = layer_,
    .subLayer = subLayer_,
    .sourceRect = targetFrame->rcSrc_,
    .destinationRect = targetFrame->rcDst_,
    .model = transform.toMatrix(),
    .color = bOutY ? multiply(DxMath::ARGBToColor(rColor), DxMath::ARGBToColor(kind.outColor)) : DxMath::ARGBToColor(rColor),
  });
}

void StgItemObject::Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) {
  const StgItemKind &kind = GetKind();
  if (kind.scoreText && useDefaultScoreText) _CreateScoreItem();
  if (kind.addScore) stageController_->GetStageInformation()->AddScore(score);

  if (kind.getEvent) _NotifyItemGet();

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

void StgItemObject::_DeleteInAutoClip() {
  if (!canAutoDelete) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetItemManager()->GetItemDeleteClip();

  // No lower bound (items are allowed to travel above the top of the screen and come back) -
  // built directly rather than via irect::fromLTRB, since a LONG_MIN top would overflow when
  // fromLTRB computes size = bottom - top.
  int left = rcClipBase->left();
  int right = rcStgFrame->width() + rcClipBase->right();
  int bottom = rcStgFrame->height() + rcClipBase->bottom();

  bool bInside = position[0] >= left && position[0] <= right && position[1] <= bottom;
  if (!bInside) {
    stageController_->GetMainObjectManager()->DeleteObject(this);
  }
}

void StgItemObject::_CreateScoreItem() {
  auto objectManager = stageController_->GetMainObjectManager();
  StgItemManager *itemManager = stageController_->GetItemManager();

  if (itemManager->GetItemCount() < StgItemManager::ITEM_MAX) {
    Rc<StgItemObject_ScoreText> obj(new StgItemObject_ScoreText(stageController_));

    obj->SetX(static_cast<float>(position[0]));
    obj->SetY(static_cast<float>(position[1]));
    obj->score = score;

    objectManager->AddObject(obj);
    itemManager->AddItem(obj);
  }
}

void StgItemObject::_NotifyItemGet() {
  stageController_->GetEvents().push(StgEvent{
    .type = StgEventType::ItemGet,
    .objectId = idObject_,
    .a = static_cast<int>(itemType),
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

void StgItemObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(alpha))) << 24);
}

void StgItemObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(r))) << 16) |
           (static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(g))) << 8) | static_cast<D3DCOLOR>(DxMath::ClampColorByte(static_cast<float>(b)));
}

void StgItemObject::SetToPosition(const Math::DVec2 &pos) {
  if (auto pattern = dynamic_cast<StgMovePattern_Item *>(pattern_.get())) pattern->SetToPosition(pos);
}

StgMovePattern_Item::ItemMoveType StgItemObject::GetMoveType() {
  if (auto pattern = dynamic_cast<StgMovePattern_Item *>(pattern_.get())) return pattern->itemMoveType;
  return StgMovePattern_Item::ItemMoveType::None;
}

void StgItemObject::SetMoveType(StgMovePattern_Item::ItemMoveType type) {
  if (auto pattern = dynamic_cast<StgMovePattern_Item *>(pattern_.get())) {
    pattern->itemMoveType = type;
    return;
  }

  // The item moves by some other pattern now (a script gave it one): the defined pattern replaces it, as ObjItem_SetDefinedMovePatternA1
  // does in ph3 - otherwise an item whose script set its own fall could never be sent to the player
  auto pattern = new StgMovePattern_Item(this);
  pattern->itemMoveType = type;
  pattern_.reset(pattern);
}

void StgItemObject::NotifyItemCollectEvent(CollectType type, uint64_t eventParam) {
  stageController_->GetEvents().push(StgEvent{
    .type = StgEventType::ItemCollect,
    .objectId = idObject_,
    .a = static_cast<int>(itemType),
    .b = static_cast<int>(type),
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
    .value = static_cast<float>(eventParam),
  });
}

void StgItemObject::NotifyItemCancelEvent(CancelType type) {
  stageController_->GetEvents().push(StgEvent{
    .type = StgEventType::ItemCancel,
    .objectId = idObject_,
    .a = static_cast<int>(itemType),
    .b = static_cast<int>(type),
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

// StgItemObject_ScoreText
StgItemObject_ScoreText::StgItemObject_ScoreText(StgStageController *stageController) : StgItemObject(stageController) {
  itemType = ItemType::ScoreText;
  idImage_ = static_cast<int>(ItemType::ScoreText);

  SetMoveType(StgMovePattern_Item::ItemMoveType::ScoreText);

  // Disable the score text from being autocollected, since it's technically an item object
  moveToPlayerFlags = MoveToPlayerFlag_None;

  frameDelete_ = 0;
}

void StgItemObject_ScoreText::Clone(DxScriptObjectBase *src) { throw Exception("Object cannot be cloned: a score number"); }

void StgItemObject_ScoreText::Work() {
  StgItemObject::Work();
  int alpha = 255 - frameDelete_ * 8;
  color_ = D3DCOLOR_ARGB(alpha, alpha, alpha, alpha);

  if (frameDelete_ > 30) {
    stageController_->GetMainObjectManager()->DeleteObject(this);
    return;
  }
  ++frameDelete_;
}

void StgItemObject_ScoreText::RenderDigits() {
  SpriteList2D *renderer = stageController_->GetItemManager()->GetDigitRenderer();

  auto spos = position;
  if (isRoundingPosition) {
    spos = {
        round(spos[0]),
        round(spos[1]),
    };
  }

  renderer->spriteColor(DxMath::ARGBToColor(color_));

  auto score2 = score;

  Vec<int> listNum;
  while (true) {
    listNum.push_back(score2 % 10);

    score2 /= 10;
    if (score2 == 0) break;
  }

  for (int iNum = static_cast<int>(listNum.size()) - 1; iNum >= 0; iNum--) {
    constexpr int fontSize = 14;

    irect rcSrc = irect::fromLTRB(listNum[iNum] * 36, 0, (listNum[iNum] + 1) * 36 - 1, 31);
    rect rcDest = rect::fromLTRB(static_cast<float>(spos[0] + (listNum.size() - 1 - iNum) * fontSize / 2),
                                 static_cast<float>(spos[1]),
                                 static_cast<float>(spos[0] + (listNum.size() - iNum) * fontSize / 2),
                                 static_cast<float>(spos[1] + fontSize));

    renderer->sourceRect(rect{rcSrc});
    renderer->destinationRect(rcDest);
    renderer->addSprite(vec3(0.f), 0.f, vec3(1.f));
  }
}

void StgItemObject_ScoreText::Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) {}

//*******************************************************************
// StgMovePattern_Item
//*******************************************************************
StgMovePattern_Item::StgMovePattern_Item(StgMoveObject *target)
    : StgMovePattern(target), itemMoveType(ItemMoveType::None), frame_(0), speed_(0),
      angDirection_(Math::DegreeToRadian(270)), posTo_({}) {}

void StgMovePattern_Item::Move() {
  StgItemObject *itemObject = (StgItemObject *)target_;
  StgStageController *stageController = itemObject->GetStageController();

  double speedMultiplier = stageController->GetItemManager()->defaultItemSpeedMultiplier;

  double px = target_->position[0];
  double py = target_->position[1];

  if (itemMoveType == ItemMoveType::ToPlayer || (itemObject->isDefaultCollectionMove && itemObject->isMovingToPlayer)) {
    // An item that was already falling (or flying to a position) must not carry that speed into the flight to the player
    speed_ = (frame_ == 0 || !toPlayerStarted_) ? 6 : speed_ + 0.075;
    toPlayerStarted_ = true;

    if (auto objPlayer = stageController->GetPlayerObject()) {
      double angle = atan2(objPlayer->GetY() - py, objPlayer->GetX() - px);

      angDirection_ = angle;
      c_ = cos(angDirection_);
      s_ = sin(angDirection_);
    }
  } else if (itemMoveType == ItemMoveType::ToPosition) {
    double dx = posTo_[0] - px;
    double dy = posTo_[1] - py;
    speed_ = hypot(dx, dy) / 16.0;

    double angle = atan2(dy, dx);
    angDirection_ = angle;

    if (frame_ == 0) {
      c_ = cos(angDirection_);
      s_ = sin(angDirection_);
    } else if (frame_ == 60) {
      // Then transition to float down
      itemMoveType = ItemMoveType::Down;

      speed_ = 0;

      angDirection_ = Math::DegreeToRadian(90);
      c_ = 0;
      s_ = 1;
    }
  } else if (itemMoveType == ItemMoveType::Down) {
    speed_ = std::min(speed_ + 3 / 60.0, 2.5);

    angDirection_ = Math::DegreeToRadian(90);
    c_ = 0;
    s_ = 1;
  } else if (itemMoveType == ItemMoveType::ScoreText) {
    speed_ = 1;

    angDirection_ = Math::DegreeToRadian(270);
    c_ = 0;
    s_ = -1;
  }

  if (itemMoveType != ItemMoveType::None) {
    target_->position = {
        px + speed_ * speedMultiplier * c_,
        py + speed_ * speedMultiplier * s_,
    };
  }

  ++frame_;
}
