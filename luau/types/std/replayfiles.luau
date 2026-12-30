--!strict
-- Replays as objects: what one stage recorded (a stage replay), and a saved or to-be-saved replay of a whole run (a replay file: who
-- played, when, and the stages). The engine holds the data; these are handles to it. Release what you no longer need; a stage replay
-- must outlive the stage that records into it.
--
--     local recording = Replay.newStage()
--     Flow.await(Stages.start("script/MyGame/stage1.lua", { replay = recording }))
--     local file = Replay.newFile("Me")
--     file:addStage(recording)
--     if file:canSave() then file:save("MyGame", 1, "ANON") end
--
-- Errors: save returns nil and a message when it cannot write; Replay.load returns nil for a slot that is empty or cannot be read.

--- One stage's seed, keys and score. Empty (from newStage) it records when a stage is started with it.
export type StageReplay = {
  id: number,
  score: (self: StageReplay) -> number,
  release: (self: StageReplay) -> (),
}

export type ReplayInfo = {
  index: number,
  userName: string,
  playerName: string,
  date: string,
  totalScore: number,
  stageCount: number,
}

export type ReplayFile = {
  id: number,
  info: (self: ReplayFile) -> ReplayInfo,
  --- nil if the replay can be played back, else why not: a bullet program file it was recorded with has changed since (it would
  --- drift). A stage started with it checks this too.
  checkPrograms: (self: ReplayFile) -> string?,
  --- A copy of the file's n-th stage (from 1) to play back, or nil if it has no such stage.
  stage: (self: ReplayFile, n: number) -> StageReplay?,
  --- A copy of a stage replay joins the file's stages, and the score made in it (without what was carried in) the file's total.
  addStage: (self: ReplayFile, stage: StageReplay) -> (),
  --- Files the replay in a slot as played by `userName`. true, or nil and why (a file holding a continued stage is refused).
  save: (self: ReplayFile, store: string, slot: number, userName: string) -> (boolean?, string?),
  --- False when a stage of it was continued (StageRun:continue): its keys stop at the game over, so it would not play back, and
  --- save refuses it.
  canSave: (self: ReplayFile) -> boolean,
  --- SetReplayUserData: keeps a value with the file (saved with it; numbers, booleans, strings and lists of those). Set them before save.
  setUserData: (self: ReplayFile, key: string, value: number | boolean | string | { any }) -> (),
  --- GetReplayUserData: the value, or `default` (nil if none).
  getUserData: (self: ReplayFile, key: string, default: any?) -> any?,
  --- IsReplayUserDataExists
  hasUserData: (self: ReplayFile, key: string) -> boolean,
  release: (self: ReplayFile) -> (),
}

local Replay = {}

--- An empty stage replay, to start a stage with so that it records.
function Replay.newStage(): StageReplay return nil :: any end
--- An empty replay file played by `playerName`, dated now.
function Replay.newFile(playerName: string): ReplayFile return nil :: any end
--- The replay file in a slot of a store, or nil.
function Replay.load(store: string, slot: number): ReplayFile? return nil end
--- Every replay file of a store, by slot.
function Replay.list(store: string): { ReplayFile } return {} end
--- The stage that ran last as a replay file (what the engine's end screen offers to save), or nil if it recorded nothing.
function Replay.fromLastRun(): ReplayFile? return nil end
--- The 99 slots of a store: false for an empty one, else its info.
function Replay.slots(store: string): { ReplayInfo | boolean } return {} end

return Replay
