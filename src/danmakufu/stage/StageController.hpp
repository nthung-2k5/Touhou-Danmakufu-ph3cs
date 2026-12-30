#pragma once

#include <chrono>
#include "danmakufu/stage/CollisionDebug.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/Enemy.hpp"
#include "danmakufu/stage/Events.hpp"
#include "danmakufu/stage/Animation.hpp"
#include "danmakufu/stage/Fire.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/item/ItemManager.hpp"
#include "danmakufu/stage/ObjectManager.hpp"
#include "danmakufu/stage/Player.hpp"
#include "danmakufu/stage/ProgramRunner.hpp"
#include "danmakufu/stage/shot/ShotManager.hpp"
#include "danmakufu/utility/RandProvider.hpp"

namespace danmakufu::stage {
class StageInfo;

//*******************************************************************
// StageController
//	One running stage: the object manager and the enemy/shot/item/intersection managers around it, plus the numbers a
//	stage keeps (score, graze, point, the random generator, the stage frame). Scripts drive it through the stage
//	interop (interop/) and hear back through the event queue (Events.hpp); nothing in here knows about scripts.
//*******************************************************************
class StageController {
private:
  Rc<StageInfo> infoStage_;

  Rc<ObjectManager> objectManagerMain_;

  Box<EnemyManager> enemyManager_;
  Box<ShotManager> shotManager_;
  Box<ItemManager> itemManager_;
  Box<IntersectionManager> intersectionManager_;

  EventQueue events_;
  PlayerDecider decidePlayer_;
  danmakufu::stage::EmitterList emitters_;
  danmakufu::stage::AnimatorList animators_;
  danmakufu::stage::ProgramRunner programs_;

  Box<CollisionDebug::Recorder> collisionStats_; // only with --collision-stats
  std::chrono::steady_clock::time_point lastWorkStart_{};

public:
  explicit StageController(PlayerDecider decidePlayer = {});
  virtual ~StageController();

  // One frame of the stage: object work, movement, collisions and graze.
  void Work();

  // Walks the Background, World and Stage layers and enqueues everything the stage wants drawn into FrameRenderer
  // (shots and items per sub-layer, then the render objects); the caller's later FrameRenderer::render() draws it.
  void CollectRenderObjects();

  Rc<StageInfo> GetStageInformation() { return infoStage_; }

  Rc<ObjectManager> GetMainObjectManager() { return objectManagerMain_; }

  EnemyManager *GetEnemyManager() { return enemyManager_.get(); }

  ShotManager *GetShotManager() { return shotManager_.get(); }

  ItemManager *GetItemManager() { return itemManager_.get(); }

  IntersectionManager *GetIntersectionManager() { return intersectionManager_.get(); }
  // Bullet emitters carried by objects (stage/Fire.hpp): they fire at the start of Work, right after the scripts.
  danmakufu::stage::EmitterList &GetEmitters() { return emitters_; }
  danmakufu::stage::AnimatorList &GetAnimators() { return animators_; }
  danmakufu::stage::ProgramRunner &GetPrograms() { return programs_; }

  EventQueue &GetEvents() { return events_; }

  // Asks whoever runs the scripts what is to happen to the player: the cost, or PlayerDecision::CANCELLED. Nobody to ask: as it is.
  double DecidePlayer(const PlayerDecision &decision) { return decidePlayer_ ? decidePlayer_(decision) : decision.cost; }

  // The TypeObject of an object an event is about, for Event::hitType; 0 if there is no such object.
  uint16_t GetEventObjectType(int idObject);

  Rc<script::ObjectBase> GetMainRenderObject(int idObject) { return objectManagerMain_->GetObject(idObject); }

  Rc<PlayerObject> GetPlayerObject() { return objectManagerMain_->GetPlayerObject(); }
};

//*******************************************************************
// StageInfo
//*******************************************************************
class StageInfo {
private:
  uint32_t frame_;

  Rc<PlayerInfo> infoPlayerObject_;
  irect rcStgFrame_;
  // RenderLayer::World IS the STG-frame band, and RenderLayer::Stage ignores the 2D camera by construction, so there
  // are no priority ranges to track beyond where shots and items sit inside the World layer.
  u16 subLayerShotObject_;
  u16 subLayerItemObject_;

  Rc<RandProvider> rand_;
  int64_t score_;
  int64_t graze_;
  int64_t point_;
  int playerShotHits_ = 0; // player shots that touched an enemy since the script last asked (ObjCol_IsIntersected, counted)

  uint64_t timeStart_;

public:
  StageInfo();
  virtual ~StageInfo();

  uint32_t GetCurrentFrame() { return frame_; }

  void AdvanceFrame() { frame_++; }

  Rc<PlayerInfo> GetPlayerObjectInformation() { return infoPlayerObject_; }

  void SetPlayerObjectInformation(Rc<PlayerInfo> info) { infoPlayerObject_ = info; }

  irect *GetStgFrameRect() { return &rcStgFrame_; }

  void SetStgFrameRect(const irect &rect, bool bUpdateFocusResetValue = true);

  u16 GetShotObjectSubLayer() { return subLayerShotObject_; }

  void SetShotObjectSubLayer(u16 subLayer) { subLayerShotObject_ = subLayer; }

  u16 GetItemObjectSubLayer() { return subLayerItemObject_; }

  void SetItemObjectSubLayer(u16 subLayer) { subLayerItemObject_ = subLayer; }

  Rc<RandProvider> GetRandProvider() { return rand_; }

  int64_t GetScore() { return score_; }

  void SetScore(int64_t score) { score_ = score; }

  void AddScore(int64_t inc) { score_ += inc; }

  void AddPlayerShotHit() { ++playerShotHits_; }

  // The number of player shots that touched an enemy since the last call, which starts the count again.
  int TakePlayerShotHits() {
    const int hits = playerShotHits_;
    playerShotHits_ = 0;
    return hits;
  }

  int64_t GetGraze() { return graze_; }

  void SetGraze(int64_t graze) { graze_ = graze; }

  void AddGraze(int64_t inc) { graze_ += inc; }

  int64_t GetPoint() { return point_; }

  void SetPoint(int64_t point) { point_ = point; }

  void AddPoint(int64_t inc) { point_ += inc; }

  uint64_t GetStageStartTime() { return timeStart_; }

  void SetStageStartTime(uint64_t time) { timeStart_ = time; }
};
} // namespace danmakufu::stage
