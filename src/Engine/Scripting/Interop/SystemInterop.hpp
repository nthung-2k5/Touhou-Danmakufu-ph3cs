#pragma once

#include "Scripting/Interop/Interop.hpp"

// GetSystemTimeMilliS / GetSystemTimeNanoS: the wall clock, since 1970. Not the same on every run: never feed it into what a replay
// has to repeat.
DNH_INTEROP_API int64_t Dnh_System_GetTimeMilliseconds();
DNH_INTEROP_API int64_t Dnh_System_GetTimeNanoseconds();
DNH_INTEROP_API void Dnh_System_SetUnfocusedProcessing(int32_t enable);
// The name the game's saves go under (data/<name>/), from the folder of the script that was started: copies up to `capacity` bytes of
// it (UTF-8, no zero at the end) into out; returns how many.
DNH_INTEROP_API int32_t Dnh_System_CopyGameName(uint8_t *out, int32_t capacity);
// How many bytes argument `index` (from 0) of those after "--" on the engine's command line has; -1 if there is no such argument, -2 from
// a stage, whose replay would not know it.
DNH_INTEROP_API int32_t Dnh_System_GetArgumentLength(int32_t index);
// Copies up to `capacity` bytes of it (UTF-8, no zero at the end) into out; returns how many, 0 where there is no length.
DNH_INTEROP_API int32_t Dnh_System_CopyArgument(int32_t index, uint8_t *out, int32_t capacity);

// ---- input ----
// GetKeyState: the state (0 free, 1 push, 2 pull, 3 hold) of a keyboard key, by scancode (the USB HID usage: A is 4, Space 44, Left Ctrl
// 224 ...). What the keyboard says, not what a replay has recorded. GetMouseState: the same for a mouse button (0 left, 1 right, 2
// middle, 3 and 4 the side buttons).
DNH_INTEROP_API int32_t Dnh_Input_GetKeyState(int32_t scancode);
DNH_INTEROP_API int32_t Dnh_Input_GetMouseState(int32_t button);
// GetMouseX / GetMouseY: where the mouse is in the picture the game draws (the render area, y down; outside 0..width/height when it is
// over the letterbox or off the window). GetMouseMoveZ: the wheel's movement this frame.
DNH_INTEROP_API float Dnh_Input_GetMouseX();
DNH_INTEROP_API float Dnh_Input_GetMouseY();
DNH_INTEROP_API float Dnh_Input_GetMouseMoveZ();
// SetVirtualKeyState: makes a virtual key read as in that state (0 to 3) for the rest of this frame (what the keyboard says replaces it
// at the next frame). GetVirtualKeyMapping: fills `out` with 2 numbers, the scancode and the gamepad button the key is bound to (-1 for
// none, or for a key that does not exist). AddVirtualKey: binds a virtual key (a new one, or one of the engine's to rebind it) to a
// scancode and a gamepad button (-1 for none). AddReplayTargetVirtualKey: the key is recorded in replays and played back from them (1,
// or 0 if it already is, or all 7 places are taken). SetSkipModeKey: the key that runs the game fast while held (0: none).
DNH_INTEROP_API void Dnh_Input_SetVirtualKeyState(int32_t key, int32_t state);
DNH_INTEROP_API int32_t Dnh_Input_GetVirtualKeyMapping(int32_t key, int32_t *out);
DNH_INTEROP_API void Dnh_Input_AddVirtualKey(int32_t key, int32_t scancode, int32_t padButton);
DNH_INTEROP_API int32_t Dnh_Input_AddReplayTargetVirtualKey(int32_t key);
DNH_INTEROP_API void Dnh_Input_SetSkipModeKey(int32_t scancode);

// What a system scene (the end scene) decided: 0 = nothing yet, 1 = leave, 2 = play the script again.
DNH_INTEROP_API void Dnh_SetSceneResult(int32_t result);
namespace danmakufu {
int32_t sceneResult();
}

// A script host's messages, into the engine log. level: 0 information, 1 warning, 2 error. Safe from any thread.
DNH_INTEROP_API void Dnh_Script_Log(int32_t level, const char *messageUtf8);
// Puts a script error on the screen for a while (ScriptErrorOverlay): what failed, why and where, in a few lines. The same
// text again counts up. Safe from any thread.
DNH_INTEROP_API void Dnh_Script_ShowError(const char *textUtf8);

// Raw virtual-key state (Core/Types.hpp's KeyState: 0=Free,1=Push,2=Pull,3=Hold), so a player
// script can implement its own shot-firing/spell-timing logic. key matches VirtualKey's own
// ordering (Core/Types.hpp): 0=Left,1=Right,2=Up,3=Down,4=Ok,5=Cancel,6=Shot,7=Bomb,8=SlowMove,
// 9=User1,10=User2,11=Pause.
DNH_INTEROP_API int32_t Stg_Input_GetVirtualKeyState(int32_t key);

// Replay input: mode 1 records the stage's keys, 2 plays `frames` (count words) back instead of the keyboard, 0 stops.
// Stg_Replay_GetFrameCount / Stg_Replay_CopyFrames read a recording back (CopyFrames copies up to `capacity` words).
DNH_INTEROP_API void Stg_Replay_Start(int32_t mode, const uint32_t *frames, int32_t count);
DNH_INTEROP_API int32_t Stg_Replay_GetFrameCount();
DNH_INTEROP_API int32_t Stg_Replay_CopyFrames(uint32_t *out, int32_t capacity);
DNH_INTEROP_API int32_t Stg_Replay_IsExhausted();
// The bullet programs a recording ran (one "<hash> <path>" a line), kept with each stage of a replay; and the check before one plays
// back: 1 if it may, 0 if a program file changed since (logged and shown; --replay-ignore-program-hash plays it anyway). `hasRecord`
// 0 is a replay older than programs (nothing to check). `stage` names the stage in the message.
DNH_INTEROP_API int32_t Stg_Replay_ProgramRecordLength();
DNH_INTEROP_API int32_t Stg_Replay_CopyProgramRecord(uint8_t *out, int32_t capacity);
DNH_INTEROP_API int32_t Stg_Replay_CheckPrograms(const uint8_t *record, int32_t count, int32_t hasRecord, const char *stage);

// ObjCol_IsIntersected for a player shot: how many frames it has touched an enemy so far (compare with the last answer).
// A frame a slowed stage skips (StartSlow): the stage does not advance, but the player's input is still read, unlike a pause.
DNH_INTEROP_API void Stg_SetSlowSkip(int32_t skip);

// GetCurrentFps: the frames per second the game is really running at (rounded).
DNH_INTEROP_API int32_t Stg_GetCurrentFps();
// GetCurrentRenderFps: the frames per second drawn (rounded); IsEngineFastMode: the fast-forward key is held.
DNH_INTEROP_API int32_t Stg_GetCurrentRenderFps();
DNH_INTEROP_API int32_t Stg_IsFastMode();

// GetLastFrameUpdateSpeed / GetLastFrameRenderSpeed: how long the last frame's logic (scripts and stage) and its drawing took, in
// milliseconds. Wall-clock times: never let them steer anything a replay has to repeat.
DNH_INTEROP_API double Stg_GetLastFrameUpdateMs();
DNH_INTEROP_API double Stg_GetLastFrameRenderMs();
