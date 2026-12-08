--!strict
-- Starting stages from a package script: a package is not a stage itself, it plays stages when it needs them, with the default player
-- and HUD around the stage script. Only one stage can run at a time. The stage is ticked by a task of the script that started it, so it
-- follows that script: pausing the package's own tasks pauses it, and unloading the package ends it.
local Replay = require("@std/replayfiles")

export type StageRun = {
  id: number,
  --- True once the stage has ended.
  isFinished: (self: StageRun) -> boolean,
  --- An Enums.StageResult: Running while it goes.
  result: (self: StageRun) -> number,
  --- Ends the stage right now.
  terminate: (self: StageRun) -> (),
  --- While paused nothing of the stage advances: the package decides when and runs its own menu meanwhile. A stage that plays a replay
  --- cannot be paused.
  setPaused: (self: StageRun, paused: boolean) -> (),
  isPaused: (self: StageRun) -> boolean,
  --- True while a recorded stage is being played back.
  isReplay: (self: StageRun) -> boolean,
  --- The player script's replay name: what a saved replay shows as the player.
  playerReplayName: (self: StageRun) -> string,
  --- A stage run is a waitable (Flow.await, Flow.race): done once the stage has ended, with its Enums.StageResult.
  poll: (self: StageRun) -> (boolean, number?),
  --- What a race that drops it calls: ends the stage.
  cancel: (self: StageRun) -> (),
}

export type StartOptions = {
  --- The player script's path (default: the default player).
  player: string?,
  --- A stage replay: an empty one is recorded into, a recorded one is played back.
  replay: Replay.StageReplay?,
}

local Stages = {}

--- Starts the stage script at `scriptPath` (relative to the game folder).
function Stages.start(scriptPath: string, options: StartOptions?): StageRun return nil :: any end

--- Plays the stage at `scriptPath` to its end (see Stages.start for `options`) and returns its Enums.StageResult.
function Stages.play(scriptPath: string, options: StartOptions?): number return nil :: any end

return Stages
