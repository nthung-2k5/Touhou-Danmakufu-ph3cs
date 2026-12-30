-- Replays as objects: what one stage recorded (a stage replay), and a saved or to-be-saved replay of a whole run (a replay file: who
-- played, when, and the stages). The engine holds the data; these are handles to it.
--
--   local recording = Replay.newStage()
--   local run = Stages.start("script/x/Stage.lua", { replay = recording })   -- records into it
--   ...
--   local file = Replay.newFile("Rumia")
--   file:addStage(recording)
--   file:save("MyPackage", 1, "name")
--
--   local saved = Replay.load("MyPackage", 1)
--   local again = Stages.start("script/x/Stage.lua", { replay = saved:stage(1) })  -- plays it back
--
-- Release what you no longer need (Replay.release / file:release()); a stage replay must outlive the stage that records into it.
local Replay = {}

local StageReplay = {}
StageReplay.__index = StageReplay

-- One stage's seed, keys and score. Empty (from newStage) it records when a stage is started with it.
function Replay.newStage() return setmetatable({ id = replay.newStage() }, StageReplay) end

function StageReplay:score() return replay.stageScore(self.id) end
function StageReplay:release() replay.release(self.id) end

local File = {}
File.__index = File

local function wrapFile(id) return id and setmetatable({ id = id }, File) or nil end

-- An empty replay file played by `playerName`, dated now.
function Replay.newFile(playerName) return wrapFile(replay.newFile(playerName)) end

-- The replay file in a slot of a store, or nil.
function Replay.load(store, slot) return wrapFile(replay.load(store, slot)) end

-- Every replay file of a store, by slot.
function Replay.list(store)
  local files = {}
  for i, id in ipairs(replay.list(store)) do files[i] = wrapFile(id) end
  return files
end

-- The stage that ran last as a replay file (what the engine's end screen offers to save), or nil if it recorded nothing.
function Replay.fromLastRun() return wrapFile(replay.fromLastRun()) end

-- The 99 slots of a store: false for an empty one, else { index, userName, playerName, date, totalScore, stageCount }.
function Replay.slots(store) return replay.slots(store) end

-- { index, userName, playerName, date, totalScore, stageCount }
function File:info() return replay.info(self.id) end

-- nil if the replay can be played back, else why not: a bullet program file it was recorded with has changed since, so it would
-- drift (with --replay-ignore-program-hash it plays anyway, with a warning). A stage started with it checks this too.
function File:checkPrograms() return replay.checkPrograms(self.id) end

-- A copy of the file's n-th stage (from 1) to play back, or nil if it has no such stage.
function File:stage(n)
  local id = replay.stage(self.id, n)
  return id and setmetatable({ id = id }, StageReplay) or nil
end

-- A copy of a stage replay joins the file's stages, and the score made in it (without what was carried in) the file's total.
function File:addStage(stage) replay.addStage(self.id, stage.id) end

-- Files the replay in a slot as played by `userName`. true, or nil and why.
function File:save(store, slot, userName) return replay.saveFile(store, slot, self.id, userName) end

-- False when a stage of it was continued (StageRun:continue): its keys stop at the game over, so it would not play back, and save
-- refuses it.
function File:canSave() return replay.canSave(self.id) end

-- SetReplayUserData / GetReplayUserData / IsReplayUserDataExists: values kept with the replay file (saved with it; the file's own
-- area of common data: numbers, booleans, strings and lists of those). Set them before save.
local function userArea(file)
  local area = rawget(file, "_userData")
  if not area then
    area = require("@std/engine/commondata").detached(replay.userData(file.id))
    rawset(file, "_userData", area)
  end
  return area
end

function File:setUserData(key, value)
  local area = userArea(self)
  area:set(key, value)
  replay.setUserData(self.id, area:encode())
end

function File:getUserData(key, default) return userArea(self):get(key, default) end
function File:hasUserData(key) return userArea(self):has(key) end

function File:release() replay.release(self.id) end

return Replay
