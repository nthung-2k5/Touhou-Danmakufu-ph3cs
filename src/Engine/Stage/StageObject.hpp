#pragma once

namespace danmakufu::stage {
//*******************************************************************
// StageObject
//*******************************************************************
class StageController;

class StageObject {
protected:
  StageController *stageController_;

  StageObject(StageController *stageController) { stageController_ = stageController; }

public:
  StageController *GetStageController() { return stageController_; }
};
} // namespace danmakufu::stage
