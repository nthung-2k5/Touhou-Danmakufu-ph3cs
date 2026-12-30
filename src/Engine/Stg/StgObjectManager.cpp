#include "Stg/StgObjectManager.hpp"

#include "Stg/StgPlayer.hpp"

StgObjectManager::StgObjectManager(StgStageController *stageController) : stageController_(stageController) {
  SetMaxObject(DEFAULT_CONTAINER_CAPACITY);

  idObjPlayer_ = script::ID_INVALID;
  ptrObjPlayer_ = nullptr;
}

StgObjectManager::~StgObjectManager() {
  if (ptrObjPlayer_) ptrObjPlayer_->Clear();
}

int StgObjectManager::CreatePlayerObject() {
  ptrObjPlayer_.reset(new StgPlayerObject(stageController_));
  idObjPlayer_ = AddObject(ptrObjPlayer_);
  return idObjPlayer_;
}
