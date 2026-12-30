# @std/stgobject

<!-- Written by tools/gen_bindings.py from the typed stubs in luau/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/stgobject")`

Base of everything created inside the stage (shots, enemies, items, the player): a handle into the stage's own object space plus the
movement every such object shares - the old ObjMove_* functions. Enemies and the player also have the sprite members of @std/stgsprite.

```lua
boss.speed = 2
boss.directionAngle = 90                          -- down
Flow.await(boss:moveTo(192, 120, 60))             -- there after 60 frames
Flow.await(boss:move(Motion.accel { speed = 0, accel = 0.05, max = 2 }))
```

## Type `EmitOptions` (also everything in `BulletSpec.Spec`)

What obj:emit takes: a bullet description, how often and how many times.

| field | type | |
| --- | --- | --- |
| `every` | `number?` | Frames between fires (default 1). |
| `times` | `number?` | How many fires (default: until stopped). |

## Type `Emitter`

An emitter (obj:emit): Flow.await waits for it; a race that drops it stops it.

| field | type | |
| --- | --- | --- |
| `id` | `number` |  |
| `stop` | `(self: Emitter) -> ()` |  |
| `isActive` | `(self: Emitter) -> boolean` | True while it has fires left and its object exists. |
| `poll` | `(self: Emitter) -> boolean` |  |
| `cancel` | `(self: Emitter) -> ()` |  |

## Type `StgObject`

| field | type | |
| --- | --- | --- |
| `handle` | `number` |  |
| `isDeleted` | `boolean` | True once the object was deleted (read-only). |
| `x` | `number` |  |
| `y` | `number` |  |
| `speed` | `number` | px/frame; it combines with directionAngle through the object's own move pattern every frame. |
| `directionAngle` | `number` | Degrees, 0 = +X, increasing clockwise (the original Danmakufu convention). |
| `delete` | `(self: StgObject) -> ()` | Deletes the object (also happens when it leaves the screen, is shot down ...). |
| `setShader` | `(self: StgObject, path: string) -> boolean` | ObjRender_SetShaderO: the shader the object is drawn with (a GLSL file following sprite2d.glsl's contract, or "builtin:&lt;name>"). True if it loaded and the object took it (not a built-in item such as power or point; items of an item data sheet do). |
| `resetShader` | `(self: StgObject) -> ()` | ObjShader_ResetShader: back to the engine's own shader. |
| `setMaterial` | `(self: StgObject, material: { handle: number }) -> boolean` | Draws the object with a material (@std/material). True if it took it (not a built-in item); resetShader takes it off. |
| `moveTo` | `(self: StgObject, x: number, y: number, frames: number, lerp: number?) -> number` | ObjMove_SetDestAtFrame: moves to (x, y) over `frames` frames, replacing the current movement. `lerp` is an Enums.LerpType. Returns `frames`, so the move can be waited for: Flow.await(boss:moveTo(x, y, 60)). |
| `move` | `(self: StgObject, motion: Motion.Motion) -> number` | Moves by a Motion from now on, as a bullet fired with it would, in place of how it moved and of any changes still coming: the start at once (`aim` from where the object is), each :after change that many frames from now. Returns the frames until the last change, so the moves can be waited for. |
| `spawn` | `<T...>(self: StgObject, f: (T...) -> (), T...) -> Types.Task` | A task that belongs to the object: f(...) runs like task.spawn's and ends at the wait it is in once the object is deleted, as do the tasks it spawns. No more `while not obj.isDeleted` loops. |
| `ownTask` | `(self: StgObject) -> ()` | The running task belongs to the object from here on: it ends at its next wait once the object is deleted. If the object is already gone the task ends here. |
| `deleted` | `Types.Waitable` | Something to wait for (Flow.await, Flow.race): done once the object is deleted (read-only). |
| `emit` | `(self: StgObject, options: EmitOptions) -> Emitter` | Fires a bullet description from the object's position every `every` frames, `times` times, for as long as the object exists - natively, with no script call per bullet. The first fire is in this frame. The script is not over while it still fires. |
| `moveToAtSpeed` | `(self: StgObject, x: number, y: number, speed: number) -> ()` | ObjMove_SetDestAtSpeed: replaces the movement with one towards (x, y) at this speed. |
| `moveToWeighted` | `(self: StgObject, x: number, y: number, weight: number, maxSpeed: number) -> ()` | ObjMove_SetDestAtWeight: replaces the movement with one towards (x, y) that slows down as it gets there: `weight` is how quickly, `maxSpeed` the top speed. |
| `acceleration` | `number` | ObjMove_SetAcceleration (write-only). Like the next four, it changes the movement the object has; a different kind of movement is turned into the kind that has the value, keeping the motion it had. |
| `maxSpeed` | `number` | ObjMove_SetMaxSpeed (write-only). |
| `angularVelocity` | `number` | ObjMove_SetAngularVelocity, in degrees (write-only). |
| `angularAcceleration` | `number` | ObjMove_SetAngularAcceleration, in degrees (write-only). |
| `angularMaxVelocity` | `number` | ObjMove_SetAngularMaxVelocity, in degrees (write-only). |
| `speedX` | `number` | ObjMove_SetSpeedX / GetSpeedX: the velocity along the x axis. |
| `speedY` | `number` | ObjMove_SetSpeedY / GetSpeedY |
| `setSpeedXY` | `(self: StgObject, x: number, y: number) -> ()` | ObjMove_SetSpeedXY |
| `processMovement` | `boolean` | ObjMove_SetProcessMovement / GetProcessMovement: false stops the object moving by itself (its speed is kept). |
| `objectType` | `number` | Obj_GetType: an Enums.ObjectType (read-only). |
| `existFrame` | `number` | Obj_GetExistFrame: the frames the object has lived (read-only). |
| `isIntersected` | `boolean` | ObjCol_IsIntersected: something touched the object last frame (read-only; shots, enemies, the player and bombs). |
| `intersectedCount` | `number` | ObjCol_GetIntersectedCount: how many times (read-only). |
| `intersectedEnemies` | `(self: StgObject) -> { any }` | ObjCol_GetListOfIntersectedEnemyID: the enemies that touched the object last frame. |
| `intersectedShots` | `(self: StgObject, owner: number) -> { any }` | ObjCol_GetListOfIntersectedShotID: the shots of `owner` (an Enums.ShotOwner: Player or Enemy) that touched the object last frame. |
| `intersects` | `(self: StgObject, other: StgObject) -> boolean` | IsIntersected_Obj_Obj: whether a hit area of this object overlaps one of `other` right now. |
| `intersectsAll` | `(self: StgObject, other: StgObject) -> boolean` | IsIntersected_Obj_Obj_All: whether every hit area of both objects overlaps at least one of the other's. |
| `alpha` | `number` | 0 (invisible) to 255; write-only. The `Objects.*` setters do not reach stage objects, these do. |
| `visible` | `boolean` | False stops the object being drawn; write-only. |
| `blendMode` | `number` | An `Enums.BlendMode`; write-only. An object that never gets one draws with the `render` of its shot or item data. |
| `setColor` | `(self: StgObject, r: number, g: number, b: number) -> ()` | The colour the picture is multiplied with (0-255 each). |
| `setAngleZ` | `(self: StgObject, degrees: number) -> ()` | Turns the picture round its middle, in degrees. |
| `setScale` | `(self: StgObject, x: number, y: number?) -> ()` | Scales the picture (y defaults to x). |
