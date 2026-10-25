#include "DnhReplay.hpp"
#include <Archive/CompressorStream.hpp>
#include "DnhGcLibImpl.hpp"
#include "StgCommonData.hpp"

#include "../File/FileManager.hpp"
#include "Core/Log.hpp"
#include "Core/Path.hpp"

//*******************************************************************
// ReplayInformation
//*******************************************************************
Vec<int> ReplayInformation::GetStageIndexList() {
  Vec<int> res = mStageData | views::keys | ranges::to<Vec<int>>();
  ranges::sort(res);
  return res;
}

String ReplayInformation::GetDateAsString() {
  return std::format(
    "{:04}/{:02}/{:02} {:02}:{:02}", date_.wYear, date_.wMonth, date_.wDay, date_.wHour, date_.wMinute
  );
}

void ReplayInformation::SetUserData(const String &key, gstd::value val) { mUserData->SetValue(key, val); }

gstd::value ReplayInformation::GetUserData(const String &key) {
  if (auto v = mUserData->GetValueRef(key)) return *v;
  return {};
}

bool ReplayInformation::IsUserDataExists(const String &key) { return mUserData->GetValue(key).has_value(); }

struct HeaderReplay {
  char magic[8];
  uint32_t version;
};

bool ReplayInformation::SaveToFile(const String &scriptPath, int index) {
  String dir = EPathProperty::GetReplaySaveDirectory(scriptPath);
  String scriptName = PathProperty::GetFileNameWithoutExtension(scriptPath);
  String path = dir + scriptName + std::format("_replay{:02}.dat", index);

  std::error_code ec;
  fs::create_directories(dir, ec);

  RecordBuffer rec;

  rec.setRecordAsString("playerScriptID", playerScriptID_);
  rec.setRecordAsString("playerScriptFileName", playerScriptFileName_);
  rec.setRecordAsString("playerScriptReplayName", playerScriptReplayName_);

  rec.setRecordAsString("comment", comment_);
  rec.setRecordAsString("userName", userName_);
  rec.setRecord("totalScore", totalScore_);
  rec.setRecord("fpsAverage", fpsAverage_);
  rec.setRecord("date", date_);

  RecordBuffer recUserData;
  mUserData->WriteRecord(recUserData);
  rec.setRecordAsRecordBuffer("userData", recUserData);

  Vec<int> listStage = GetStageIndexList();
  rec.setRecord<uint32_t>("stageCount", listStage.size());
  rec.setRecord("stageIndexList", memory::asBytes(listStage));
  for (int stage : listStage) {
    String key = std::format("stage{}", stage);

    auto &data = mStageData[stage];

    RecordBuffer recStage;
    data->WriteRecord(recStage);

    rec.setRecordAsRecordBuffer(key, recStage);
  }

  {
    MemoryStream replayBase;
    {
      BinaryWriter writer(replayBase);
      rec.write(writer);
    }
    replayBase.seek(0);

    auto replayFile = File::create(path);
    if (replayFile) {
      HeaderReplay header = {
        "DNHRPY\0",
        DATA_VERSION_REPLAY,
      };
      replayFile->write(memory::asBytes(header));

      if (!danmakufu::CompressorStream::deflate(replayBase, *replayFile, replayBase.length())) {
        DNH_LOG_ERROR("ReplayInformation::SaveToFile: Failed to compress replay file");
      }
    } else {
      DNH_LOG_ERROR("ReplayInformation::SaveToFile: Failed to create replay file.");
    }
  }

  return true;
}

Rc<ReplayInformation> ReplayInformation::CreateFromFile(const String &scriptPath, const String &fileName) {
  String dir = EPathProperty::GetReplaySaveDirectory(scriptPath);
  //	String scriptName = PathProperty::GetFileNameWithoutExtension(scriptPath);
  //	String path = dir + scriptName + StringUtility::Format("_replay%02d.dat", index);
  String path = dir + fileName;

  return CreateFromFile(path);
}

Rc<ReplayInformation> ReplayInformation::CreateFromFile(const String &path) {
  RecordBuffer rec;
  try {
    // FileManager::GetBase()->GetFileReader(path)->ReadToString() was the old blocking file-read
    // API - the new danmakufu::FileManager returns a Stream instead (same fix already applied to
    // DnhCommon.cpp/StgShot.cpp/StgItem.cpp this session).
    Rc<Stream> stream = danmakufu::FileManager::instance().getFileStream(path);
    if (!stream) throw Exception(ErrorUtility::GetFileNotFoundErrorMessage(path, false));

    const size_t totalSize = stream->length();

    // Let's be honest, there's no bloody way a replay can be that small.
    if (totalSize < sizeof(HeaderReplay) + 0x40) return nullptr;

    stream->seek(0);

    {
      HeaderReplay header{};
      stream->read(memory::asWritableBytes(header));

      if (memcmp(header.magic, "DNHRPY\0\0", sizeof(header.magic)) != 0) {
        throw Exception("File is not a ph3sx replay file");
      }
      if (header.version != DATA_VERSION_REPLAY) {
        throw Exception("Replay version not compatible with engine version");
      }
    }

    MemoryStream bufDest;
    const size_t dataCount = totalSize - sizeof(HeaderReplay);

    if (auto oSize = danmakufu::CompressorStream::inflate(*stream, bufDest, dataCount)) {
      bufDest.seek(0);
      BinaryReader reader(bufDest);
      rec.read(reader);
    } else {
      return nullptr;
    }
  } catch (Exception &e) {
    DNH_LOG_ERROR("ReplayInformation::CreateFromFile: Failed to load replay file \"{}\"\n    {}", path, e.what());

    return nullptr;
  }

  Rc<ReplayInformation> res(new ReplayInformation());

  res->path_ = path;
  res->playerScriptID_ = *rec.getRecordAsString("playerScriptID");
  res->playerScriptFileName_ = *rec.getRecordAsString("playerScriptFileName");
  res->playerScriptReplayName_ = *rec.getRecordAsString("playerScriptReplayName");

  res->comment_ = *rec.getRecordAsString("comment");
  res->userName_ = *rec.getRecordAsString("userName");
  rec.getRecord("totalScore", res->totalScore_);
  res->fpsAverage_ = *rec.getRecordAsDouble("fpsAverage");
  rec.getRecord("date", res->date_);

  res->mUserData->Clear();
  if (auto data = rec.getRecordAsRecordBuffer("userData")) {
    res->mUserData->ReadRecord(*data);
  }

  uint32_t stageCount = *rec.getRecordAs<uint32_t>(nameof(stageCount));

  Vec<int> listStage;
  listStage.resize(stageCount);
  rec.getRecord("stageIndexList", memory::asWritableBytes(listStage));
  for (const int stage : listStage) {
    String key = std::format("stage{}", stage);

    Rc<StageData> data(new StageData());

    RecordBuffer recStage = *rec.getRecordAsRecordBuffer(key);
    data->ReadRecord(recStage);

    res->mStageData[stage] = MOVE(data);
  }

  return res;
}

// ReplayInformation::StageData

double ReplayInformation::StageData::GetFramePerSecondAverage() {
  double totalFps = 0;
  for (const float iFps : listFramePerSecond_)
    totalFps += iFps;

  if (listFramePerSecond_.size() > 0) totalFps /= listFramePerSecond_.size();
  return totalFps;
}

BTreeSet<String> ReplayInformation::StageData::GetCommonDataAreaList() {
  return mCommonData | views::keys | ranges::to<BTreeSet<String>>();
}

Box<ScriptCommonDataArea> ReplayInformation::StageData::commonData(const String &area) {
  auto commonData = std::make_unique<ScriptCommonDataArea>();

  auto itr = mCommonData.find(area);
  if (itr != mCommonData.end()) {
    commonData->ReadRecord(itr->second);
  }

  return MOVE(commonData);
}

void ReplayInformation::StageData::commonData(const String &area, ScriptCommonDataArea *commonData) {
  RecordBuffer record;
  if (commonData) commonData->WriteRecord(record);
  mCommonData[area] = MOVE(record);
}

void ReplayInformation::StageData::ReadRecord(RecordBuffer &record) {
  mainScriptID_ = *record.getRecordAsString("mainScriptID");
  mainScriptName_ = *record.getRecordAsString("mainScriptName");
  mainScriptRelativePath_ = *record.getRecordAsString("mainScriptRelativePath");

  record.getRecord<int64_t>("scoreStart", scoreStart_);
  record.getRecord<int64_t>("scoreLast", scoreLast_);
  record.getRecord<int64_t>("graze", graze_);
  record.getRecord<int64_t>("point", point_);
  frameEnd_ = *record.getRecordAs<uint32_t>("frameEnd");
  record.getRecord<uint32_t>("randSeed", randSeed_);
  recordKey_ = *record.getRecordAsRecordBuffer("recordKey");

  // FPS list
  const size_t countFramePerSecond = *record.getRecordAs<uint32_t>("countFramePerSecond");
  listFramePerSecond_.resize(countFramePerSecond);
  record.getRecord("listFramePerSecond", memory::asWritableBytes(listFramePerSecond_));

  // Common data
  {
    RecordBuffer recComMap = *record.getRecordAsRecordBuffer("mapCommonData");
    for (auto &iCommonData : recComMap.getKeyList()) {
      auto record = *recComMap.getRecordAsRecordBuffer(iCommonData);
      mCommonData[iCommonData] = MOVE(record);
    }
  }

  // Player information
  playerScriptID_ = *record.getRecordAsString("playerScriptID");
  playerScriptFileName_ = *record.getRecordAsString("playerScriptFileName");
  playerScriptReplayName_ = *record.getRecordAsString("playerScriptReplayName");
  playerLife_ = *record.getRecordAsDouble("playerLife");
  playerBombCount_ = *record.getRecordAsDouble("playerBombCount");
  playerPower_ = *record.getRecordAsDouble("playerPower");
  playerRebirthFrame_ = *record.getRecordAsInteger("playerRebirthFrame");
}

void ReplayInformation::StageData::WriteRecord(RecordBuffer &record) {
  record.setRecordAsString("mainScriptID", mainScriptID_);
  record.setRecordAsString("mainScriptName", mainScriptName_);
  record.setRecordAsString("mainScriptRelativePath", mainScriptRelativePath_);

  record.setRecord<int64_t>("scoreStart", scoreStart_);
  record.setRecord<int64_t>("scoreLast", scoreLast_);
  record.setRecord<int64_t>("graze", graze_);
  record.setRecord<int64_t>("point", point_);
  record.setRecord<uint32_t>("frameEnd", frameEnd_);
  record.setRecord<uint32_t>("randSeed", randSeed_);
  record.setRecordAsRecordBuffer("recordKey", recordKey_);

  // FPS list
  size_t countFramePerSecond = listFramePerSecond_.size();
  record.setRecord<uint32_t>("countFramePerSecond", countFramePerSecond);
  record.setRecord("listFramePerSecond", memory::asBytes(listFramePerSecond_));

  // Common data
  {
    RecordBuffer recComMap;

    for (auto &[name, areaRec] : mCommonData) {
      recComMap.setRecordAsRecordBuffer(name, areaRec);
    }

    record.setRecordAsRecordBuffer("mapCommonData", recComMap);
  }

  // Player information
  record.setRecordAsString("playerScriptID", playerScriptID_);
  record.setRecordAsString("playerScriptFileName", playerScriptFileName_);
  record.setRecordAsString("playerScriptReplayName", playerScriptReplayName_);
  record.setRecord("playerLife", playerLife_);
  record.setRecord("playerBombCount", playerBombCount_);
  record.setRecord("playerPower", playerPower_);
  record.setRecord("playerRebirthFrame", playerRebirthFrame_);
}

//*******************************************************************
// ReplayInformationManager
//*******************************************************************
void ReplayInformationManager::updateInfoList(const String &scriptPath) {
  mInfoMap.clear();

  String scriptName = PathProperty::GetFileNameWithoutExtension(scriptPath);
  String fileNameHead = scriptName + "_replay";
  String dir = EPathProperty::GetReplaySaveDirectory(scriptPath);

  int indexFree = ReplayInformation::INDEX_USER;

  Vec<String> listPath = File::GetFilePathList(dir);
  for (auto &path : listPath) {
    String fileName = PathProperty::GetFileName(path);

    if (fileName.find(fileNameHead) == String::npos) continue;

    Rc<ReplayInformation> info = ReplayInformation::CreateFromFile(scriptPath, fileName);
    if (info == nullptr) continue;

    String strKey = fileName.substr(fileNameHead.size());
    strKey = PathProperty::GetFileNameWithoutExtension(strKey);

    int index = atoi(strKey.c_str());
    if (index > 0) {
      strKey = std::to_string(index);
    } else {
      index = indexFree;
      indexFree++;
      strKey = std::to_string(index);
    }

    int key = atoi(strKey.c_str());
    mInfoMap[key] = MOVE(info);
  }
}

Vec<int> ReplayInformationManager::indexList() const { return mInfoMap | views::keys | ranges::to<Vec<int>>(); }

Rc<ReplayInformation> ReplayInformationManager::info(const int index) const { return findOptional(mInfoMap, index); }
