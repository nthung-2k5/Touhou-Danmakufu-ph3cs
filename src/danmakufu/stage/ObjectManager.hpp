#pragma once

#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/script/ObjectManager.hpp"
#include "danmakufu/stage/Movement.hpp"

namespace danmakufu::stage {
class PlayerObject;

//****************************************************************************
// ObjectManager
//	Owns every object of the running stage (shots, items, enemies, the player, and whatever render objects the stage's
//	script created through the stage interop), hands out their ids and works them once per frame. Render order is
//	collected from it by StageController::CollectRenderObjects().
//****************************************************************************
class ObjectManager : public script::ObjectManager {
  StageController *stageController_;

  Rc<PlayerObject> ptrObjPlayer_;
  int idObjPlayer_;

public:
  explicit ObjectManager(StageController *stageController);
  ~ObjectManager() override;

  // The stage draws its own objects through CollectRenderObjects(); the base class's immediate-mode pass is not wanted.
  void RenderObject() override {}

  int GetPlayerObjectID() { return idObjPlayer_; }

  Rc<PlayerObject> GetPlayerObject() { return ptrObjPlayer_; }

  int CreatePlayerObject();
};
} // namespace danmakufu::stage
