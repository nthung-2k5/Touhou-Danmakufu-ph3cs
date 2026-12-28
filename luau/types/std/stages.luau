--!strict
-- Starting stages from a package script: a package is not a stage itself, it plays stages when it needs them, with the default player
-- and HUD around the stage script. Only one stage can run at a time. The stage is ticked by a task of the script that started it, so it
-- follows that script: pausing the package's own tasks pauses it, and unloading the package ends it. With holdWhenOver an ended stage
-- stays on screen, frozen, until run:close(); run:continue(lives) brings back a player who went out.
local Replay = require("@std/replayfiles")

export type StageRun = {
  id: number,
  --- True once the stage has ended.
  isFinished: (self: StageRun) -> boolean,
  --- An Enums.StageResult: Running while it goes.
  result: (self: StageRun) -> number,
  --- Ends the stage right now, held or not.
  terminate: (self: StageRun) -> (),
  --- True while the stage has ended but is held, frozen on screen (started with holdWhenOver), until close() or a continue.
  isHeld: (self: StageRun) -> boolean,
  --- Tears a held stage down: its scripts stop, and its objects, shots and player go. Nothing for a stage that is not held.
  close: (self: StageRun) -> (),
  --- A continue: a held stage whose player went out goes on from where it stopped, the player back with `lives`. False when it
  --- cannot be continued (not held, not a player-out end, or a replay played back). A stage being recorded is marked continued, and a
  --- replay file holding it cannot be saved.
  continue: (self: StageRun, lives: number) -> boolean,
  --- How many times the stage was continued.
  continues: (self: StageRun) -> number,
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
  --- Hold the stage when it ends: it stays on screen, frozen, until run:close(), for a game over, continue or stage clear screen
  --- over it. (A stage whose player goes out is held at once; a cleared one after its 300 frames.)
  holdWhenOver: boolean?,
  --- Engine-owned freeze-until-ready transition from the previous screen into this stage: true (default 16-frame fade), a number of
  --- fade frames, or `{ fade = frames }`. Holds the previous frame across stage teardown and startup so there are no black frames.
  transition: (boolean | number | { fade: number? })?,
}

local Stages = {}

--- Starts the stage script at `scriptPath` (relative to the game folder).
function Stages.start(scriptPath: string, options: StartOptions?): StageRun return nil :: any end

--- Plays the stage at `scriptPath` to its end (see Stages.start for `options`) and returns its Enums.StageResult. A held stage is
--- closed before this returns: hold one with Stages.start.
function Stages.play(scriptPath: string, options: StartOptions?): number return nil :: any end

return Stages
