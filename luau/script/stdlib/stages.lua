-- Starting stages from a package script (the old InitializeStageScene / StartStageScene / GetStageSceneState): a package is not a stage
-- itself, it plays stages when it needs them, with the default player and HUD around the stage script.
--
--   local run = Stages.start("script/mypackage/Stage1.lua", { replay = recording })
--   while not run:isFinished() do yield() end
--   if run:result() == Enums.StageResult.Cleared then ... end
--
-- Only one stage can run at a time. The stage is ticked by a task of the script that started it, so it follows that script: pausing
-- the package's own tasks pauses it, and unloading the package ends it. When it ends, its objects, shots and player are gone - unless
-- it was started with holdWhenOver: then it stays on screen, frozen, until run:close(), so the package can show its game over (with a
-- continue: run:continue(lives)), retry or stage clear screen over it:
--
--   local run = Stages.start(path, { holdWhenOver = true })
--   Flow.await(run)
--   if run:result() == Enums.StageResult.PlayerDown and GameOver.run() == "continue" and run:continue(3) then ... (it goes on)
--   run:close()
local Enums = require("@std/enums")

local Stages = {}

-- The runs that have not gone away yet, so that a new stage closes a held one first (only one stage at a time)
local open = setmetatable({}, { __mode = "k" })

local StageRun = {}
StageRun.__index = StageRun

local function resolveTransitionFade(opt)
  if opt == nil or opt == false then return nil end
  if opt == true then return 16 end
  if type(opt) == "number" then return opt end
  if type(opt) == "table" then return opt.fade or 16 end
  return nil
end

-- Runs the stage a frame at a time as a task of the starting script, like the original's stage scene driven from a package.
-- A held stage (holdWhenOver) waits here, frozen, until it is closed or continued.
local function pump(run)
  yield() -- a started stage runs from the next frame, as a started script (a spawned task runs at once)
  local ticks = 0
  while not run._released do
    stage.tickStage(run.id)
    ticks = ticks + 1

    -- Release a held transition only after the new stage has ticked twice (frame 1 runs framework spawnNextFrame yields;
    -- frame 2 creates the HUD, background, and initial stage objects), guaranteeing zero black frames.
    if run._transitionFade ~= nil and ticks == 2 then
      native.Dnh_Graphics_ReleaseTransition(run._transitionFade)
      run._transitionFade = nil
    end

    if stage.stageFinished(run.id) and not stage.stageHeld(run.id) then
      run:_finish()
      break
    end
    yield()
  end
  if run._transitionFade ~= nil then
    native.Dnh_Graphics_ReleaseTransition(run._transitionFade)
    run._transitionFade = nil
  end
end

-- The stage's numbers are read while it exists; once it has ended they are kept here and the engine's stage is released.
function StageRun:_finish()
  if self._released then return end
  self._result = stage.stageResult(self.id)
  self._continues = stage.stageContinues(self.id)
  self._released = true
  open[self] = nil
  stage.releaseStage(self.id)
end

-- Starts the stage script at `scriptPath` (relative to the game folder). `options`: player = the player script's path (default: the
-- default player); replay = a stage replay (see replayfiles.lua): an empty one is recorded into, a recorded one is played back.
-- holdWhenOver = true: an ended stage is held on screen, frozen, until run:close() (see the top of this file).
function Stages.start(scriptPath, options)
  options = options or {}
  local fadeFrames = resolveTransitionFade(options.transition)
  if fadeFrames ~= nil then
    -- Capture and hold the current screen BEFORE closing any previously held stage, so teardown never flashes black.
    native.Dnh_Graphics_HoldTransition()
  end

  for other in pairs(open) do
    if other:isHeld() then other:close() end -- (a held stage is still there until it is closed)
  end

  local id, err = stage.startStage(scriptPath, options.player or "", options.replay and options.replay.id or 0,
    options.holdWhenOver == true)
  if not id then
    if fadeFrames ~= nil then native.Dnh_Graphics_ClearTransition() end
    error("cannot start the stage: " .. tostring(err), 2)
  end

  local run = setmetatable({ id = id, _released = false, _result = nil, _transitionFade = fadeFrames }, StageRun)
  run._playerName = stage.stagePlayerName(id)
  open[run] = true
  task.spawn(pump, run)
  return run
end

-- Plays the stage at `scriptPath` to its end (see Stages.start for `options`) and returns its Enums.StageResult. (A held stage is closed
-- before this returns: hold one with Stages.start.)
function Stages.play(scriptPath, options)
  local run = Stages.start(scriptPath, options)
  while not run:isFinished() do yield() end
  local result = run:result()
  run:close()
  return result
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

-- True while the stage has ended but is held, frozen on screen (started with holdWhenOver), until close() or a continue.
function StageRun:isHeld() return not self._released and stage.stageHeld(self.id) end

-- Tears a held stage down: its scripts stop, and its objects, shots and player go. Nothing for a stage that is not held.
function StageRun:close()
  if self._released or not stage.stageHeld(self.id) then return end
  stage.closeStage(self.id)
  self:_finish() -- so that the next stage can start in the same frame
end

-- A continue: a held stage whose player went out goes on from where it stopped, the player back with `lives` (result() is Running
-- again). False when it cannot be continued: not held, not a player-out end, or a stage playing back a replay. A stage being recorded
-- is marked continued: what follows is not in its keys, so a replay file holding it cannot be saved.
function StageRun:continue(lives)
  if self._released then return false end
  return stage.continueStage(self.id, lives)
end

-- How many times the stage was continued.
function StageRun:continues()
  if self._released then return self._continues or 0 end
  return stage.stageContinues(self.id)
end

-- Ends the stage right now (the old TerminateStageScene), held or not.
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
