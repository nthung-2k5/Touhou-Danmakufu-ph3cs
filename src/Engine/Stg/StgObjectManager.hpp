#pragma once

#include "Stg/StgCommon.hpp"

class StgPlayerObject;

//****************************************************************************
// StgObjectManager
//	Owns every object of the running stage (shots, items, enemies, the player, and whatever render objects the stage's
//	script created through the stage interop), hands out their ids and works them once per frame. Render order is
//	collected from it by StgStageController::CollectRenderObjects().
//****************************************************************************
class StgObjectManager : public script::ObjectManager {
  StgStageController *stageController_;

  Rc<StgPlayerObject> ptrObjPlayer_;
  int idObjPlayer_;

public:
  explicit StgObjectManager(StgStageController *stageController);
  ~StgObjectManager() override;

  // The stage draws its own objects through CollectRenderObjects(); the base class's immediate-mode pass is not wanted.
  void RenderObject() override {}

  int GetPlayerObjectID() { return idObjPlayer_; }

  Rc<StgPlayerObject> GetPlayerObject() { return ptrObjPlayer_; }

  int CreatePlayerObject();
};
