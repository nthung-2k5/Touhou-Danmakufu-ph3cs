-- Starting stages from a package script (the old InitializeStageScene / StartStageScene / GetStageSceneState): a package is not a stage
-- itself, it plays stages when it needs them, with the default player and HUD around the stage script.
--
--   local run = Stages.start("script/mypackage/Stage1.lua", { replay = recording })
--   while not run:isFinished() do yield() end
--   if run:result() == Enums.StageResult.Cleared then ... end
--
-- Only one stage can run at a time. The stage is ticked by a task of the script that started it, so it follows that script: pausing
-- the package's own tasks pauses it, and unloading the package ends it. When it ends, its objects, shots and player are gone.
local Enums = require("@std/enums")

local Stages = {}

local StageRun = {}
StageRun.__index = StageRun

-- Runs the stage a frame at a time as a task of the starting script, like the original's stage scene driven from a package.
local function pump(run)
  yield() -- a started stage runs from the next frame, as a started script (a spawned task runs at once)
  while not run._released do
    stage.tickStage(run.id)

    if stage.stageFinished(run.id) then
      run:_finish()
      break
    end
    yield()
  end
end

-- The stage's numbers are read while it exists; once it has ended they are kept here and the engine's stage is released.
function StageRun:_finish()
  if self._released then return end
  self._result = stage.stageResult(self.id)
  self._released = true
  stage.releaseStage(self.id)
end

-- Starts the stage script at `scriptPath` (relative to the game folder). `options`: player = the player script's path (default: the
-- default player); replay = a stage replay (see replayfiles.lua): an empty one is recorded into, a recorded one is played back.
function Stages.start(scriptPath, options)
  options = options or {}

  local id, err = stage.startStage(scriptPath, options.player or "", options.replay and options.replay.id or 0)
  if not id then error("cannot start the stage: " .. tostring(err), 2) end

  local run = setmetatable({ id = id, _released = false, _result = nil }, StageRun)
  run._playerName = stage.stagePlayerName(id)
  task.spawn(pump, run)
  return run
end

-- Plays the stage at `scriptPath` to its end (see Stages.start for `options`) and returns its Enums.StageResult.
function Stages.play(scriptPath, options)
  local run = Stages.start(scriptPath, options)
  while not run:isFinished() do yield() end
  return run:result()
end

-- True once the stage has ended.
function StageRun:isFinished()
  return self._released or stage.stageFinished(self.id)
end

-- An Enums.StageResult: Running while it goes.
function StageRun:result()
  if self._released then return self._result end
  return stage.stageResult(self.id)
end

-- Ends the stage right now (the old TerminateStageScene).
function StageRun:terminate()
  if self._released then return end
  stage.terminateStage(self.id)
  self:_finish() -- so that the next stage can start in the same frame
end

-- While paused nothing of the stage advances, native objects included: the package decides when (it polls the pause key itself) and
-- runs its own menu meanwhile. A recorded stage cannot be paused: its frames would no longer line up with its keys.
function StageRun:setPaused(paused)
  if not self._released then stage.pauseStage(self.id, paused) end
end

function StageRun:isPaused() return not self._released and stage.stagePaused(self.id) end

-- A stage run is a waitable (Flow.await, Flow.race): done once the stage has ended, with its Enums.StageResult; a race that drops it
-- ends the stage.
function StageRun:poll()
  if not self:isFinished() then return false end
  return true, self:result()
end

function StageRun:cancel() self:terminate() end

-- True while a recorded stage is being played back.
function StageRun:isReplay() return not self._released and stage.stageIsReplay(self.id) end

-- The player script's #ReplayName: what a saved replay shows as the player.
function StageRun:playerReplayName() return self._playerName end

return Stages
