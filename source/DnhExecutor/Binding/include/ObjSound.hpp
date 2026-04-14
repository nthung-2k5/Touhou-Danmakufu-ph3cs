#pragma once

namespace danmakufu {

// Sound object functions
using ObjSoundHandle = uint64_t;

ObjSoundHandle ObjSound_Create();
bool ObjSound_Load(ObjSoundHandle handle, const char *path);

void ObjSound_Play(ObjSoundHandle handle);
void ObjSound_Pause(ObjSoundHandle handle);
void ObjSound_Stop(ObjSoundHandle handle);

bool ObjSound_IsPlaying(ObjSoundHandle handle);

float ObjSound_GetVolume(ObjSoundHandle handle);
void ObjSound_SetVolume(ObjSoundHandle handle, float volume);

float ObjSound_GetPanRate(ObjSoundHandle handle);
void ObjSound_SetPanRate(ObjSoundHandle handle, float rate);

void ObjSound_SetFrequency(ObjSoundHandle handle, float frequency);

void ObjSound_SetFade(ObjSoundHandle handle, float volumeFadePerSec);

void ObjSound_SetLoop(ObjSoundHandle handle, bool loopEnable);
void ObjSound_SetLoopTime(ObjSoundHandle handle, float startTime, float endTime);
void ObjSound_SetLoopSampleCount(ObjSoundHandle handle, size_t startSample, size_t endSample);

void ObjSound_Seek(ObjSoundHandle handle, float startTime);
void ObjSound_SeekSampleCount(ObjSoundHandle handle, size_t sampleCount);

void ObjSound_SetAudioGroup(ObjSoundHandle handle, int groupIndex);

enum ObjSoundInfoType {
  INFO_FORMAT = 0,
  INFO_CHANNEL,
  INFO_SAMPLE_RATE,
  INFO_AVG_BYTE_PER_SEC,
  INFO_BLOCK_ALIGN,
  INFO_BIT_PER_SAMPLE,

  INFO_POSITION,
  INFO_POSITION_SAMPLE,
  INFO_LENGTH,
  INFO_LENGTH_SAMPLE,
};

ObjSoundInfo ObjSound_GetInfo(ObjSoundHandle handle, ObjSoundInfoType type);

// {"ObjSound_Create", DxScript::Func_ObjSound_Create, 0},
//     {"ObjSound_Load", DxScript::Func_ObjSound_Load, 2},
//     {"ObjSound_Play", DxScript::Func_ObjSound_Play, 1},
//     {"ObjSound_Stop", DxScript::Func_ObjSound_Stop, 1},
//     {"ObjSound_SetVolumeRate", DxScript::Func_ObjSound_SetVolumeRate, 2},
//     {"ObjSound_SetPanRate", DxScript::Func_ObjSound_SetPanRate, 2},
//     {"ObjSound_SetFade", DxScript::Func_ObjSound_SetFade, 2},
//     {"ObjSound_SetLoopEnable", DxScript::Func_ObjSound_SetLoopEnable, 2},
//     {"ObjSound_SetLoopTime", DxScript::Func_ObjSound_SetLoopTime, 3},
//     {"ObjSound_SetLoopSampleCount", DxScript::Func_ObjSound_SetLoopSampleCount, 3},
//     {"ObjSound_Seek", DxScript::Func_ObjSound_Seek, 2},
//     {"ObjSound_SeekSampleCount", DxScript::Func_ObjSound_SeekSampleCount, 2},
//     {"ObjSound_SetSoundDivision", DxScript::Func_ObjSound_SetSoundDivision, 2},
//     {"ObjSound_IsPlaying", DxScript::Func_ObjSound_IsPlaying, 1},
//     {"ObjSound_GetVolumeRate", DxScript::Func_ObjSound_GetVolumeRate, 1},
//     //{ "ObjSound_DebugGetCopyPos", DxScript::Func_ObjSound_DebugGetCopyPos, 1 },
//     {"ObjSound_SetFrequency", DxScript::Func_ObjSound_SetFrequency, 2},
//     {"ObjSound_GetInfo", DxScript::Func_ObjSound_GetInfo, 2},
} // namespace danmakufu