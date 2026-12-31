# @std/game/stage

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/stage")`

Stage-wide queries: the playfield rectangle, the score counters and the replay-safe random generator.

```lua
local angle = Stage.rand(0, 360)   -- the only random numbers a replay repeats
Stage.shake(4, 4)
Stage.addScore(1000)
Stage.startSlow(30)   -- half speed
task.wait(60)
Stage.stopSlow()
```

## Functions

- `Stage.frame(): Types.Rect` - The playfield (the STG frame) in screen pixels, as a rectangle {x, y, width, height}.
- `Stage.frameWidth(): number` - GetStgFrameWidth: the playfield's width in pixels.
- `Stage.frameHeight(): number` - GetStgFrameHeight: the playfield's height in pixels.
- `Stage.setFrame(rect: Types.Rect)` - SetStgFrame: moves and sizes the playfield on the screen.
- `Stage.getScore(): number` - GetScore
- `Stage.setScore(value: number)` - Sets the score.
- `Stage.addScore(delta: number)` - AddScore
- `Stage.getGraze(): number` - GetGraze: how many shots the player grazed this stage.
- `Stage.setGraze(value: number)` - SetGraze
- `Stage.addGraze(delta: number)` - AddGraze
- `Stage.getPoint(): number` - GetPoint: the point items collected this stage.
- `Stage.setPoint(value: number)` - SetPoint
- `Stage.addPoint(delta: number)` - AddPoint
- `Stage.rand(min: number, max: number): number` - A real number in [min, max] from the stage's random generator. Use this (there is no math.random) so replays stay the same.
- `Stage.randInt(min: number, max: number): number` - An integer in [min, max] (inclusive) from the stage's random generator.
- `Stage.randCount(): number` - count_rand / reset_count_rand: how many numbers rand and randInt gave since the count was last reset.
- `Stage.resetRandCount()` - reset_count_rand: starts randCount again from 0.
- `Stage.getRandSeed(): number` - The seed of the random generator; setting it restarts the sequence (what a replay restores).
- `Stage.setRandSeed(seed: number)` - Restarts the random generator from `seed`.
- `Stage.nearestEnemyPositions(x: number, y: number, count: number): { { x: number, y: number } }` - The positions of up to `count` enemy hit areas, nearest first.
- `Stage.nearestEnemyPosition(x: number, y: number): (number?, number?)` - The position of the enemy hit area closest to (x, y): x, y, or nothing if there is none.
- `Stage.shake(x: number, y: number)` - Shifts everything inside the playfield by (x, y) pixels (the bomb's screen shake). (0, 0) puts it back.
- `Stage.setHitboxDisplay(enabled: boolean)` - Debugging: draws every hit area the collision checks test over the stage (--show-hitboxes turns it on in every stage).
- `Stage.isHitboxDisplayEnabled(): boolean` - Whether the hit areas are drawn (setHitboxDisplay, the --show-hitboxes flag).
- `Stage.setShotDrawLayers(shots: string, items: string)` - The draw layers (frame ones, @std/draw/layers) of shots and of items made from now on: "bullets" and "items" at first.
- `Stage.setShotAutoDeleteClip(left: number, top: number, right: number, bottom: number)` - SetShotAutoDeleteClip: how many pixels outside each side of the playfield a shot may fly before it is deleted (64 each by default).
- `Stage.setDefaultBonusItems(enabled: boolean)` - Whether a shot cleared into an item leaves a bonus item (setBonusItem says which).
- `Stage.setBonusItem(id: number)` - Which item shots cleared from now on leave, in this stage: the id of an item in a sheet that is loaded (Item.loadData), or an Enums.ItemType (Bonus at first). What it is worth is the sheet's `bonus_score`. An error if there is no such item.
- `Stage.takePlayerShotHits(): number` - The number of player shots that touched an enemy since the last call (it starts the count again).
- `Stage.closeStage()` - Ends the whole stage right now, with no end delay (the old CloseStgScene()), and the script that asked.
- `Stage.currentFps(): number` - GetCurrentFps: the frames the engine is managing per second right now (60 when it keeps up).
- `Stage.currentFrame(): number` - GetStageTimeF: the frames the stage has run (one per update, whatever the speed of the game).
- `Stage.isReplay(): boolean` - True while a recorded stage is being played back.
- `Stage.startSlow(fps: number)` - StartSlow: the whole stage (enemies, shots, items, scripts) advances only `fps` frames in every 60 until stopSlow is called. It ends with the stage; one that is continued goes on at normal speed.
- `Stage.stopSlow()` - StopSlow: back to the normal pace.
- `Stage.setGameOverDelay(frames: number)` - How many frames the stage keeps running after the player has lost the last life (default 0: it ends at once and the stage script's tasks are cut). With a delay the script goes on, and can call closeStage itself when it has shown what it wants to.
