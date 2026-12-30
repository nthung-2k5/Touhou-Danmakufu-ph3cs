--!strict
-- The replay screens: picking a saved replay to watch and saving the run that just ended (choosing a slot, then entering a name).
-- Each is one function that waits as it goes: call it from a task and it returns when the screen is done.
--
--     local file = ReplayScenes.select("MyGame", script.directory() .. "menu.png")
--     if file then Flow.await(Stages.start("script/MyGame/stage1.lua", { replay = file:stage(1) })) end
local Replay = require("@std/engine/replayfiles")

local ReplayScenes = {}

--- Lists the replays saved under `storeName` and returns the one the player picks, or nil when they cancel. The others are released.
function ReplayScenes.select(storeName: string, background: string?): Replay.ReplayFile? return nil end

--- Asks for a slot and a name and files `file` (by default the run that just ended) there under `storeName`. Cancel on the slot list
--- saves nothing. Returns true if a replay was saved.
function ReplayScenes.save(storeName: string, background: string?, file: Replay.ReplayFile?): boolean return false end

return ReplayScenes
