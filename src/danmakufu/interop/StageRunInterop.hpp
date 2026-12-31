#pragma once

#include "danmakufu/interop/Interop.hpp"

// The rules of a stage run (script_core/StageRules) for the managed StageRun, which keeps the tasks and the framework of its stage itself.
// For the managed host only: Luau's stages use the rules from C++, so these are not in the table `native` (MANAGED_ONLY in
// tools/gen_bindings.py).
//
// The functions that answer with an action say what the caller has to do now (StageAction): 0 nothing, 1 run the frame's tasks and call
// Stg_Run_EndFrame, 2 stop the script's tasks, 3 tear the stage down. Unknown runs (0, or destroyed) do nothing and answer 0.

// Creates a run and starts its replay from this very frame. replayMode: 0 none, 1 record, 2 play back `keys` (count words) from `seed`.
// resetStage: the caller wipes the stage when the run is torn down; holdWhenOver: it is held when it ends. Takes the trace that
// Stg_Run_ArmTrace left, if any. Returns the run's number, for Stg_Run_Destroy in the end.
DNH_INTEROP_API int32_t Stg_Run_Create(int32_t replayMode, uint32_t seed, const uint32_t *keys, int32_t count, int32_t resetStage, int32_t holdWhenOver);
DNH_INTEROP_API void Stg_Run_Destroy(int32_t run);

// A frame begins (stageClosed: the script asked for the stage to end), and its tasks have run (scriptDone: the script is over).
DNH_INTEROP_API int32_t Stg_Run_BeginFrame(int32_t run, int32_t stageClosed);
DNH_INTEROP_API int32_t Stg_Run_EndFrame(int32_t run, int32_t scriptDone);
DNH_INTEROP_API int32_t Stg_Run_Terminate(int32_t run);
DNH_INTEROP_API int32_t Stg_Run_Close(int32_t run);
DNH_INTEROP_API int32_t Stg_Run_Continue(int32_t run, double lives);

// Dropping a stage without a result: before its tasks are stopped (1 if the stage has to be wiped whatever the caller wants), and after.
DNH_INTEROP_API int32_t Stg_Run_BeginRelease(int32_t run);
DNH_INTEROP_API void Stg_Run_EndRelease(int32_t run);

// The result (StageResult: 0 running, 1 cleared, 2 player down, 3 broken off), and whether the run is held after its end, or paused.
DNH_INTEROP_API int32_t Stg_Run_GetResult(int32_t run);
DNH_INTEROP_API int32_t Stg_Run_IsHeld(int32_t run);
DNH_INTEROP_API int32_t Stg_Run_IsPaused(int32_t run);
DNH_INTEROP_API void Stg_Run_SetPaused(int32_t run, int32_t paused);
DNH_INTEROP_API void Stg_Run_SetSlow(int32_t run, int32_t fps);
DNH_INTEROP_API void Stg_Run_SetGameOverDelay(int32_t run, int32_t frames);

// What the run ended with: score, graze and point into counts; life, spell, power, deathbomb frames, x and y into values. Returns 0 if it
// has not ended, 1 if there was no player to ask for a position, else 2.
DNH_INTEROP_API int32_t Stg_Run_GetEndState(int32_t run, int64_t *counts, double *values);
// Gives the stage and its player a state carried over; the position only where hasX and hasY say so.
DNH_INTEROP_API void Stg_Run_ApplyState(int64_t score, int64_t graze, int64_t point, double life, double spell, double power, int32_t deathbombFrames, int32_t hasX, double x, int32_t hasY, double y);

// The replay test: the next run created samples every frame, writes its report to reportPath when it ends, and is ended after maxFrames
// (0: no limit). AbortTrace writes the report of a trace no run has taken.
DNH_INTEROP_API void Stg_Run_ArmTrace(const char *reportPath, int32_t maxFrames);
DNH_INTEROP_API void Stg_Run_AbortTrace();
