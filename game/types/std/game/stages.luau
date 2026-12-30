--!strict
-- Starting stages from a package script: a package is not a stage itself, it plays stages when it needs them, with the default player
-- and HUD around the stage script. Only one stage can run at a time. The stage is ticked by a task of the script that started it, so it
-- follows that script: pausing the package's own tasks pauses it, and unloading the package ends it. With holdWhenOver an ended stage
-- stays on screen, frozen, until run:close(); run:continue(lives) brings back a player who went out.
--
--     local run = Stages.start("script/MyGame/stage1.lua", { holdWhenOver = true })
--     while not run:isFinished() do
--       if run:isHeld() and not run:continue(2) then run:close() end   -- out of lives: go on, or leave
--       yield()
--     end
--     Stages.play("script/MyGame/stage2.lua", { carry = run:endState() })
--
-- Errors: start raises an error if the script or its player cannot be loaded, or an option is not right; endState does while the
-- stage still runs.
local Replay = require("@std/engine/replayfiles")

--- What a stage hands on to the next one: the stage's numbers and its player's.
export type StageState = {
  score: number,
  graze: number,
  point: number,
  --- Lives left.
  life: number,
  --- Bombs left.
  spell: number,
  power: number,
  --- The length of the deathbomb window after a hit, in frames.
  deathbombFrames: number,
  --- Where the player was, in playfield coordinates (nil when the stage had no player). Set both to nil for the player script's own start.
  x: number?,
  y: number?,
}

--- A state to start a stage with: a run's endState(), or only some fields (the others are 0, 2 lives, 3 bombs, power 1, 15 frames, and
--- the place where the player script puts its player).
export type Carry = {
  score: number?,
  graze: number?,
  point: number?,
  life: number?,
  spell: number?,
  power: number?,
  deathbombFrames: number?,
  x: number?,
  y: number?,
}

export type StageRun = {
  id: number,
  --- True once the stage has ended.
  isFinished: (self: StageRun) -> boolean,
  --- An Enums.StageResult: Running while it goes.
  result: (self: StageRun) -> number,
  --- What the stage ended with, to carry into the next one (`carry`). It is a copy, and stays available after the stage is closed. An
  --- error while the stage still goes on.
  endState: (self: StageRun) -> StageState,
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
  --- What the stage goes on from: the score, graze, points, lives, bombs, power and place of the player, usually the endState() of the stage before. It goes
  --- over what the player script gives its player. Without it the stage starts afresh. A recording keeps it, and a stage that plays a
  --- replay back starts with what the recorded one did instead.
  carry: (Carry | StageState)?,
  --- The names of the common data areas that go from stage to stage (a gauge, collected items ...). They are there for every stage
  --- anyway; naming them makes a recording keep them as they are when the stage starts, and playing it back put them back.
  carryAreas: { string }?,
  --- Engine-owned freeze-until-ready transition from the previous screen into this stage: true (default 16-frame fade), a number of
  --- fade frames, or `{ fade = frames, area = "screen" | "frame" }`. Holds the previous frame across stage teardown and startup so there
  --- are no black frames. `area` is what the picture covers: the whole screen, or only the stage frame. Left out it is the whole screen,
  --- unless the package has a HUD of its own (@std/ui/hud) that is on screen and stays: then only the stage frame, so the HUD goes on live.
  transition: (boolean | number | { fade: number?, area: string? })?,
}

local Stages = {}

--- Starts the stage script at `scriptPath` (relative to the game folder).
function Stages.start(scriptPath: string, options: StartOptions?): StageRun return nil :: any end

--- Plays the stage at `scriptPath` to its end (see Stages.start for `options`) and returns its Enums.StageResult. A held stage is
--- closed before this returns: hold one with Stages.start.
function Stages.play(scriptPath: string, options: StartOptions?): number return nil :: any end

return Stages
