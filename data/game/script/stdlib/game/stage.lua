-- Stage-wide queries: the playfield rectangle, the score counters and the replay-safe random generator.
local Types = require("@std/core/types")

local Stage = {}

-- The playfield (the STG frame) in screen pixels, as a rectangle {x, y, width, height}.
function Stage.frame()
  local left, top, right, bottom = native.Stg_GetStgFrame()
  return Types.rectFromLTRB(left, top, right, bottom)
end

function Stage.frameWidth()
  local left, _, right = native.Stg_GetStgFrame()
  return right - left
end

function Stage.frameHeight()
  local _, top, _, bottom = native.Stg_GetStgFrame()
  return bottom - top
end

function Stage.setFrame(rect)
  native.Stg_SetStgFrame(rect.x, rect.y, rect.x + rect.width, rect.y + rect.height)
end

-- The score, the graze count and the point counter (GetScore / AddScore ...)
function Stage.getScore() return native.Stg_Info_GetScore() end
function Stage.setScore(value) native.Stg_Info_SetScore(value) end
function Stage.addScore(delta) native.Stg_Info_AddScore(delta) end

function Stage.getGraze() return native.Stg_Info_GetGraze() end
function Stage.setGraze(value) native.Stg_Info_SetGraze(value) end
function Stage.addGraze(delta) native.Stg_Info_AddGraze(delta) end

function Stage.getPoint() return native.Stg_Info_GetPoint() end
function Stage.setPoint(value) native.Stg_Info_SetPoint(value) end
function Stage.addPoint(delta) native.Stg_Info_AddPoint(delta) end

local randCalls = 0

-- A real number in [min, max] from the stage's random generator. Use this (there is no math.random) so replays stay the same.
function Stage.rand(min, max)
  randCalls = randCalls + 1
  return native.Stg_Rand(min, max)
end

-- An integer in [min, max] (inclusive) from the stage's random generator.
function Stage.randInt(min, max)
  randCalls = randCalls + 1
  return native.Stg_RandInt(min, max)
end

-- count_rand / reset_count_rand: how many numbers rand and randInt gave since the count was last reset (a way to check that two runs
-- of a script draw the same numbers).
function Stage.randCount() return randCalls end
function Stage.resetRandCount() randCalls = 0 end

-- The seed of the random generator; setting it restarts the sequence (what a replay restores).
function Stage.getRandSeed() return native.Stg_Rand_GetSeed() end
function Stage.setRandSeed(seed) native.Stg_Rand_SetSeed(seed) end

-- GetEnemyIntersectionPosition(x, y, count): the positions of up to `count` enemy hit areas, nearest first, as a list of {x, y}.
function Stage.nearestEnemyPositions(x, y, count)
  local flat = native.Stg_GetEnemyIntersectionPositions(x, y, count)
  local positions = {}
  for i = 1, #flat, 2 do positions[#positions + 1] = { x = flat[i], y = flat[i + 1] } end
  return positions
end

-- The position of the enemy hit area closest to (x, y): returns x, y, or nothing if there is none.
function Stage.nearestEnemyPosition(x, y)
  local found, ex, ey = native.Stg_GetEnemyIntersectionPosition(x, y)
  if found == 0 then return nil end
  return ex, ey
end

-- Shifts everything inside the playfield by (x, y) pixels (the bomb's screen shake). (0, 0) puts it back.
function Stage.shake(x, y) native.Stg_SetWorldShake(x, y) end

-- The hitbox display, for debugging: every hit area the collision checks test (enemy shots red, enemies yellow, player shots
-- blue, bombs cyan, the player's hit and graze circles green). Items are picked up by distance and are not shown. Running the
-- game with --show-hitboxes turns it on in every stage.
function Stage.setHitboxDisplay(enabled) native.Stg_SetHitboxDisplay(enabled and 1 or 0) end
function Stage.isHitboxDisplayEnabled() return native.Stg_GetHitboxDisplay() ~= 0 end

-- The draw layers (frame ones, see @std/draw/layers) of shots and of items made from now on: "bullets" and "items" at first
-- (SetShotRenderPriority / SetItemRenderPriority).
function Stage.setShotDrawLayers(shots, items)
  local Layers = require("@std/draw/layers")
  local shotSpace, itemSpace = Layers.describe(shots), Layers.describe(items)
  if shotSpace ~= "frame" or itemSpace ~= "frame" then error("shots and items are drawn on frame layers", 2) end
  local _, shotOrder = Layers._place(shots)
  local _, itemOrder = Layers._place(items)
  native.Stg_SetShotRenderPriorities(shotOrder, itemOrder)
end

-- SetShotAutoDeleteClip: how many pixels outside each side of the playfield a shot may fly before it is deleted (64 each by default).
function Stage.setShotAutoDeleteClip(left, top, right, bottom) native.Stg_SetShotAutoDeleteClip(left, top, right, bottom) end

-- SetDefaultBonusItemEnable: whether a shot cleared into an item leaves a bonus item (setBonusItem says which).
function Stage.setDefaultBonusItems(enabled) native.Stg_SetDefaultBonusItemEnable(enabled and 1 or 0) end

-- Which item shots cleared from now on leave, in this stage: the id of an item in a sheet that is loaded (Item.loadData), or an
-- Enums.ItemType (Bonus at first). What it is worth is the sheet's bonus_score. An error if there is no such item.
function Stage.setBonusItem(id)
  if native.Stg_SetBonusItem(id) == 0 then error("no item sheet that is loaded in this stage has an item " .. tostring(id), 2) end
end

-- The number of player shots that touched an enemy since the last call (it starts the count again).
function Stage.takePlayerShotHits() return native.Stg_TakePlayerShotHits() end

-- Ends the whole stage right now, with no end delay (the old CloseStgScene()), and the script that asked.
function Stage.closeStage()
  stage.close()
  script.close()
end

-- How many frames the stage keeps running after the player has lost the last life (default 0: it ends at once and the stage script's
-- tasks are cut). With a delay the script goes on, and can call closeStage itself when it has shown what it wants to.
function Stage.setGameOverDelay(frames) stage.setGameOverDelay(frames) end

-- GetCurrentFps: the frames the engine is managing per second right now (60 when it keeps up).
function Stage.currentFps() return native.Stg_GetCurrentFps() end

-- GetStageTimeF: the frames the stage has run (one per update, whatever the speed of the game).
function Stage.currentFrame() return native.Stg_GetStageFrame() end

-- True while a recorded stage is being played back.
function Stage.isReplay() return stage.isReplay() end

-- StartSlow / StopSlow: the stage (every enemy, shot, item and script of it) advances only `fps` frames in every 60 until stopSlow
function Stage.startSlow(fps) stage.setSlow(fps) end
function Stage.stopSlow() stage.setSlow(60) end

return Stage
