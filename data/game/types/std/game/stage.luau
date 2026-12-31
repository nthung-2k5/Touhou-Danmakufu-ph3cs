--!strict
-- Stage-wide queries: the playfield rectangle, the score counters and the replay-safe random generator.
--
--     local angle = Stage.rand(0, 360)   -- the only random numbers a replay repeats
--     Stage.shake(4, 4)
--     Stage.addScore(1000)
--     Stage.startSlow(30)   -- half speed
--     task.wait(60)
--     Stage.stopSlow()
local Types = require("@std/core/types")

local Stage = {}

--- The playfield (the STG frame) in screen pixels, as a rectangle {x, y, width, height}.
function Stage.frame(): Types.Rect return nil :: any end
--- GetStgFrameWidth: the playfield's width in pixels.
function Stage.frameWidth(): number return 0 end
--- GetStgFrameHeight: the playfield's height in pixels.
function Stage.frameHeight(): number return 0 end
--- SetStgFrame: moves and sizes the playfield on the screen.
function Stage.setFrame(rect: Types.Rect): () end

--- GetScore
function Stage.getScore(): number return 0 end
--- Sets the score.
function Stage.setScore(value: number): () end
--- AddScore
function Stage.addScore(delta: number): () end
--- GetGraze: how many shots the player grazed this stage.
function Stage.getGraze(): number return 0 end
--- SetGraze
function Stage.setGraze(value: number): () end
--- AddGraze
function Stage.addGraze(delta: number): () end
--- GetPoint: the point items collected this stage.
function Stage.getPoint(): number return 0 end
--- SetPoint
function Stage.setPoint(value: number): () end
--- AddPoint
function Stage.addPoint(delta: number): () end

--- A real number in [min, max] from the stage's random generator. Use this (there is no math.random) so replays stay the same.
function Stage.rand(min: number, max: number): number return 0 end
--- An integer in [min, max] (inclusive) from the stage's random generator.
function Stage.randInt(min: number, max: number): number return 0 end
--- count_rand / reset_count_rand: how many numbers rand and randInt gave since the count was last reset.
function Stage.randCount(): number return 0 end
--- reset_count_rand: starts randCount again from 0.
function Stage.resetRandCount(): () end
--- The seed of the random generator; setting it restarts the sequence (what a replay restores).
function Stage.getRandSeed(): number return 0 end
--- Restarts the random generator from `seed`.
function Stage.setRandSeed(seed: number): () end

--- The positions of up to `count` enemy hit areas, nearest first.
function Stage.nearestEnemyPositions(x: number, y: number, count: number): { { x: number, y: number } } return {} end
--- The position of the enemy hit area closest to (x, y): x, y, or nothing if there is none.
function Stage.nearestEnemyPosition(x: number, y: number): (number?, number?) return nil, nil end
--- Shifts everything inside the playfield by (x, y) pixels (the bomb's screen shake). (0, 0) puts it back.
function Stage.shake(x: number, y: number): () end
--- Debugging: draws every hit area the collision checks test over the stage (--show-hitboxes turns it on in every stage).
function Stage.setHitboxDisplay(enabled: boolean): () end
--- Whether the hit areas are drawn (setHitboxDisplay, the --show-hitboxes flag).
function Stage.isHitboxDisplayEnabled(): boolean return false end
--- The draw layers (frame ones, @std/draw/layers) of shots and of items made from now on: "bullets" and "items" at first.
function Stage.setShotDrawLayers(shots: string, items: string): () end

--- SetShotAutoDeleteClip: how many pixels outside each side of the playfield a shot may fly before it is deleted (64 each by default).
function Stage.setShotAutoDeleteClip(left: number, top: number, right: number, bottom: number): () end
--- Whether a shot cleared into an item leaves a bonus item (setBonusItem says which).
function Stage.setDefaultBonusItems(enabled: boolean): () end
--- Which item shots cleared from now on leave, in this stage: the id of an item in a sheet that is loaded (Item.loadData), or an Enums.ItemType (Bonus at first). What it is worth is the sheet's `bonus_score`. An error if there is no such item.
function Stage.setBonusItem(id: number): () end
--- The number of player shots that touched an enemy since the last call (it starts the count again).
function Stage.takePlayerShotHits(): number return 0 end
--- Ends the whole stage right now, with no end delay (the old CloseStgScene()), and the script that asked.
function Stage.closeStage(): () end
--- GetCurrentFps: the frames the engine is managing per second right now (60 when it keeps up).
function Stage.currentFps(): number return 0 end
--- GetStageTimeF: the frames the stage has run (one per update, whatever the speed of the game).
function Stage.currentFrame(): number return 0 end
--- True while a recorded stage is being played back.
function Stage.isReplay(): boolean return false end
--- StartSlow: the whole stage (enemies, shots, items, scripts) advances only `fps` frames in every 60 until stopSlow is called.
--- It ends with the stage; one that is continued goes on at normal speed.
function Stage.startSlow(fps: number): () end
--- StopSlow: back to the normal pace.
function Stage.stopSlow(): () end
--- How many frames the stage keeps running after the player has lost the last life (default 0: it ends at once and the stage script's tasks are cut). With a delay the script goes on, and can call closeStage itself when it has shown what it wants to.
function Stage.setGameOverDelay(frames: number): () end

return Stage
