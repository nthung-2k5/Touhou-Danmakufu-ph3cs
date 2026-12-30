#include "danmakufu/stage/ObjectManager.hpp"

#include "danmakufu/stage/Player.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

ObjectManager::ObjectManager(StageController *stageController) : stageController_(stageController) {
  SetMaxObject(DEFAULT_CONTAINER_CAPACITY);

  idObjPlayer_ = script::ID_INVALID;
  ptrObjPlayer_ = nullptr;
}

ObjectManager::~ObjectManager() {
  if (ptrObjPlayer_) ptrObjPlayer_->Clear();
}

int ObjectManager::CreatePlayerObject() {
  ptrObjPlayer_.reset(new PlayerObject(stageController_));
  idObjPlayer_ = AddObject(ptrObjPlayer_);
  return idObjPlayer_;
}
