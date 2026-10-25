#pragma once

#include "Configuration/RecordBuffer.hpp"
#include "DnhCommon.hpp"
#include "StgCommonData.hpp"

//*******************************************************************
// ReplayInformation
//*******************************************************************
class ScriptCommonDataArea;

class ReplayInformation {
public:
  enum {
    INDEX_ACTIVE = 0,
    INDEX_DIGIT_MIN = 1,
    INDEX_DIGIT_MAX = 99,
    INDEX_USER = 100,
  };

  class StageData;

private:
  String path_;
  String playerScriptID_;
  String playerScriptFileName_;
  String playerScriptReplayName_;

  String comment_;
  String userName_;
  int64_t totalScore_;
  double fpsAverage_;
  LocalDateTime date_;

  Box<ScriptCommonDataArea> mUserData{new ScriptCommonDataArea};
  BTreeMap<int, Rc<StageData>> mStageData;

public:
  String &GetPath() { return path_; }

  String &GetPlayerScriptID() { return playerScriptID_; }

  void SetPlayerScriptID(const String &id) { playerScriptID_ = id; }

  String &GetPlayerScriptFileName() { return playerScriptFileName_; }

  void SetPlayerScriptFileName(const String &name) { playerScriptFileName_ = name; }

  String &GetPlayerScriptReplayName() { return playerScriptReplayName_; }

  void SetPlayerScriptReplayName(const String &name) { playerScriptReplayName_ = name; }

  String &GetComment() { return comment_; }

  void SetComment(const String &comment) { comment_ = comment; }

  String &GetUserName() { return userName_; }

  void SetUserName(const String &name) { userName_ = name; }

  int64_t GetTotalScore() { return totalScore_; }

  void SetTotalScore(int64_t score) { totalScore_ = score; }

  double GetAverageFps() { return fpsAverage_; }

  void SetAverageFps(double fps) { fpsAverage_ = fps; }

  LocalDateTime &GetDate() { return date_; }

  void SetDate(LocalDateTime &date) { date_ = date; }

  String GetDateAsString();

  void SetUserData(const String &key, gstd::value val);
  gstd::value GetUserData(const String &key);
  bool IsUserDataExists(const String &key);

  Rc<StageData> GetStageData(int stage) { return mStageData[stage]; }

  void SetStageData(int stage, Rc<StageData> data) { mStageData[stage] = data; }

  Vec<int> GetStageIndexList();

  bool SaveToFile(const String &scriptPath, int index);
  static Rc<ReplayInformation> CreateFromFile(const String &scriptPath, const String &fileName);
  static Rc<ReplayInformation> CreateFromFile(const String &path);
};

class ReplayInformation::StageData {
  String mainScriptID_;
  String mainScriptName_;
  String mainScriptRelativePath_;

  int64_t scoreStart_;
  int64_t scoreLast_;
  int64_t graze_;
  int64_t point_;
  int frameEnd_;

  uint32_t randSeed_;
  Vec<float> listFramePerSecond_;

  RecordBuffer recordKey_;
  BTreeMap<String, RecordBuffer> mCommonData;

  String playerScriptID_;
  String playerScriptFileName_;
  String playerScriptReplayName_;

  double playerLife_;
  double playerBombCount_;
  double playerPower_;
  int playerRebirthFrame_; // Current deathbomb frame

public:
  StageData() = default;
  virtual ~StageData() = default;

  String &GetMainScriptID() { return mainScriptID_; }

  void SetMainScriptID(const String &id) { mainScriptID_ = id; }

  String &GetMainScriptName() { return mainScriptName_; }

  void SetMainScriptName(const String &name) { mainScriptName_ = name; }

  String &GetMainScriptRelativePath() { return mainScriptRelativePath_; }

  void SetMainScriptRelativePath(const String &path) { mainScriptRelativePath_ = path; }

  int64_t GetStartScore() { return scoreStart_; }

  void SetStartScore(int64_t score) { scoreStart_ = score; }

  int64_t GetLastScore() { return scoreLast_; }

  void SetLastScore(int64_t score) { scoreLast_ = score; }

  int64_t GetGraze() { return graze_; }

  void SetGraze(int64_t graze) { graze_ = graze; }

  int64_t GetPoint() { return point_; }

  void SetPoint(int64_t point) { point_ = point; }

  uint32_t GetEndFrame() { return frameEnd_; }

  void SetEndFrame(uint32_t frame) { frameEnd_ = frame; }

  uint32_t GetRandSeed() { return randSeed_; }

  void SetRandSeed(uint32_t seed) { randSeed_ = seed; }

  float GetFramePerSecond(int frame) {
    int index = frame / 60;
    int res = index < listFramePerSecond_.size() ? listFramePerSecond_[index] : 0;
    return res;
  }

  void AddFramePerSecond(float frame) { listFramePerSecond_.push_back(frame); }

  double GetFramePerSecondAverage();

  RecordBuffer &GetReplayKeyRecord() { return recordKey_; }

  void SetReplayKeyRecord(RecordBuffer &&rec) { recordKey_ = MOVE(rec); }

  BTreeSet<String> GetCommonDataAreaList();
  Box<ScriptCommonDataArea> commonData(const String &area);
  void commonData(const String &area, ScriptCommonDataArea *commonData);

  void commonData(const String &area, Box<ScriptCommonDataArea> &&data) { commonData(area, data.get()); }

  String &GetPlayerScriptID() { return playerScriptID_; }

  void SetPlayerScriptID(const String &id) { playerScriptID_ = id; }

  String &GetPlayerScriptFileName() { return playerScriptFileName_; }

  void SetPlayerScriptFileName(const String &name) { playerScriptFileName_ = name; }

  String &GetPlayerScriptReplayName() { return playerScriptReplayName_; }

  void SetPlayerScriptReplayName(const String &name) { playerScriptReplayName_ = name; }

  double GetPlayerLife() { return playerLife_; }

  void SetPlayerLife(double life) { playerLife_ = life; }

  double GetPlayerBombCount() { return playerBombCount_; }

  void SetPlayerBombCount(double bomb) { playerBombCount_ = bomb; }

  double GetPlayerPower() { return playerPower_; }

  void SetPlayerPower(double power) { playerPower_ = power; }

  int GetPlayerRebirthFrame() { return playerRebirthFrame_; }

  void SetPlayerRebirthFrame(int frame) { playerRebirthFrame_ = frame; }

  void ReadRecord(RecordBuffer &record);
  void WriteRecord(RecordBuffer &record);
};

//*******************************************************************
// ReplayInformationManager
//*******************************************************************
class ReplayInformationManager final {
  BTreeMap<int, Rc<ReplayInformation>> mInfoMap;

public:
  void updateInfoList(const String &scriptPath);
  Vec<int> indexList() const;
  Rc<ReplayInformation> info(int index) const;
};