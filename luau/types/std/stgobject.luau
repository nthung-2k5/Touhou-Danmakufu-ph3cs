--!strict
-- Base of everything created inside the stage (shots, enemies, items, the player): a handle into the stage's own object space plus the
-- movement every such object shares - the old ObjMove_* functions.
local Types = require("@std/types")
local BulletSpec = require("@std/bulletspec")
local Motion = require("@std/motion")

--- What obj:emit takes: a bullet description, how often and how many times.
export type EmitOptions = BulletSpec.Spec & {
  --- Frames between fires (default 1).
  every: number?,
  --- How many fires (default: until stopped).
  times: number?,
}

--- An emitter (obj:emit): Flow.await waits for it; a race that drops it stops it.
export type Emitter = {
  id: number,
  stop: (self: Emitter) -> (),
  --- True while it has fires left and its object exists.
  isActive: (self: Emitter) -> boolean,
  poll: (self: Emitter) -> boolean,
  cancel: (self: Emitter) -> (),
}

--- The values an object's animation rules read (obj.anim): set any name to a number or a boolean.
export type Anim = {
  --- True if the object shows the clip `clip` now.
  isPlaying: (self: Anim, clip: string) -> boolean,
  [string]: any,
}

export type StgObject = {
  handle: number,
  --- True once the object was deleted (read-only).
  isDeleted: boolean,
  x: number,
  y: number,
  --- px/frame; it combines with directionAngle through the object's own move pattern every frame.
  speed: number,
  --- Degrees, 0 = +X, increasing clockwise (the original Danmakufu convention).
  directionAngle: number,
  --- Deletes the object (also happens when it leaves the screen, is shot down ...).
  delete: (self: StgObject) -> (),
  --- ObjRender_SetShaderO: the shader the object is drawn with (a GLSL file following sprite2d.glsl's contract, or "builtin:<name>").
  --- True if it loaded and the object took it (not a built-in item such as power or point; items of an item data sheet do).
  setShader: (self: StgObject, path: string) -> boolean,
  --- ObjShader_ResetShader: back to the engine's own shader.
  resetShader: (self: StgObject) -> (),
  --- Draws the object with a material (@std/material). True if it took it (not a built-in item); resetShader takes it off.
  setMaterial: (self: StgObject, material: { handle: number }) -> boolean,
  --- ObjMove_SetDestAtFrame: moves to (x, y) over `frames` frames, replacing the current movement. `lerp` is an Enums.LerpType.
  --- Returns `frames`, so the move can be waited for: Flow.await(boss:moveTo(x, y, 60)).
  moveTo: (self: StgObject, x: number, y: number, frames: number, lerp: number?) -> number,
  --- Moves by a Motion from now on, as a bullet fired with it would, in place of how it moved and of any changes still coming: the
  --- start at once (`aim` from where the object is), each :after change that many frames from now. Returns the frames until the
  --- last change, so the moves can be waited for.
  move: (self: StgObject, motion: Motion.Motion) -> number,
  --- A task that belongs to the object: f(...) runs like task.spawn's and ends at the wait it is in once the object is deleted, as do
  --- the tasks it spawns. No more `while not obj.isDeleted` loops.
  spawn: <T...>(self: StgObject, f: (T...) -> (), T...) -> Types.Task,
  --- The running task belongs to the object from here on: it ends at its next wait once the object is deleted. If the object is
  --- already gone the task ends here.
  ownTask: (self: StgObject) -> (),
  --- Something to wait for (Flow.await, Flow.race): done once the object is deleted (read-only).
  deleted: Types.Waitable,
  --- Animates the object with a sprite animation file (frames, clips, and rules picking the clip from its movement and from
  --- obj.anim); the stage shows the right frame every frame. False if the file is missing or malformed.
  animate: (self: StgObject, path: string) -> boolean,
  --- Stops animating the object: it keeps the frame it shows.
  stopAnimating: (self: StgObject) -> (),
  --- The values its animation rules read, by name (true/false count as 1/0, unset is 0): boss.anim.concentrate = true.
  anim: Anim,
  --- Fires a bullet description from the object's position every `every` frames, `times` times, for as long as the object exists -
  --- natively, with no script call per bullet. The first fire is in this frame. The script is not over while it still fires.
  emit: (self: StgObject, options: EmitOptions) -> Emitter,
  --- ObjMove_SetDestAtSpeed: replaces the movement with one towards (x, y) at this speed.
  moveToAtSpeed: (self: StgObject, x: number, y: number, speed: number) -> (),
  --- ObjMove_SetDestAtWeight: replaces the movement with one towards (x, y) that slows down as it gets there: `weight` is how quickly, `maxSpeed` the top speed.
  moveToWeighted: (self: StgObject, x: number, y: number, weight: number, maxSpeed: number) -> (),
  --- ObjMove_SetAcceleration (write-only). Like the next four, it changes the movement the object has; a different kind of movement is turned into the kind that has the value, keeping the motion it had.
  acceleration: number,
  --- ObjMove_SetMaxSpeed (write-only).
  maxSpeed: number,
  --- ObjMove_SetAngularVelocity, in degrees (write-only).
  angularVelocity: number,
  --- ObjMove_SetAngularAcceleration, in degrees (write-only).
  angularAcceleration: number,
  --- ObjMove_SetAngularMaxVelocity, in degrees (write-only).
  angularMaxVelocity: number,
  --- ObjMove_SetSpeedX / GetSpeedX: the velocity along the x axis.
  speedX: number,
  --- ObjMove_SetSpeedY / GetSpeedY
  speedY: number,
  --- ObjMove_SetSpeedXY
  setSpeedXY: (self: StgObject, x: number, y: number) -> (),
  --- ObjMove_SetProcessMovement / GetProcessMovement: false stops the object moving by itself (its speed is kept).
  processMovement: boolean,
  --- Obj_GetType: an Enums.ObjectType (read-only).
  objectType: number,
  --- Obj_GetExistFrame: the frames the object has lived (read-only).
  existFrame: number,
  --- ObjCol_IsIntersected: something touched the object last frame (read-only; shots, enemies, the player and bombs).
  isIntersected: boolean,
  --- ObjCol_GetIntersectedCount: how many times (read-only).
  intersectedCount: number,
  --- ObjCol_GetListOfIntersectedEnemyID: the enemies that touched the object last frame.
  intersectedEnemies: (self: StgObject) -> { any },
  --- ObjCol_GetListOfIntersectedShotID: the shots of `owner` (an Enums.ShotOwner: Player or Enemy) that touched the object last frame.
  intersectedShots: (self: StgObject, owner: number) -> { any },
  --- IsIntersected_Obj_Obj: whether a hit area of this object overlaps one of `other` right now.
  intersects: (self: StgObject, other: StgObject) -> boolean,
  --- IsIntersected_Obj_Obj_All: whether every hit area of both objects overlaps at least one of the other's.
  intersectsAll: (self: StgObject, other: StgObject) -> boolean,
  setTexture: (self: StgObject, path: string) -> (),
  --- 0 (invisible) to 255; write-only. The `Objects.*` setters do not reach stage objects, these do.
  alpha: number,
  --- False stops the object being drawn; write-only.
  visible: boolean,
  --- An `Enums.BlendMode`; write-only. An object that never gets one draws with the `render` of its shot or item data.
  blendMode: number,
  --- The colour the picture is multiplied with (0-255 each).
  setColor: (self: StgObject, r: number, g: number, b: number) -> (),
  --- Turns the picture round its middle, in degrees.
  setAngleZ: (self: StgObject, degrees: number) -> (),
  --- Scales the picture (y defaults to x).
  setScale: (self: StgObject, x: number, y: number?) -> (),
  --- The part of the texture the object shows.
  setSourceRect: (self: StgObject, rect: Types.Rect) -> (),
  --- ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after setSourceRect).
  setDestCenter: (self: StgObject) -> (),
  setDestRect: (self: StgObject, rect: Types.Rect) -> (),
}

local StgObject = {}
--- The value that leaves a parameter of a pattern-shot transform unchanged.
StgObject.NO_CHANGE = -0x1000000
--- The cap that means no cap: a speed cap of 0 stops the object at once, so a movement that accelerates names this one.
StgObject.UNCAPPED = 0x1000000
return StgObject
