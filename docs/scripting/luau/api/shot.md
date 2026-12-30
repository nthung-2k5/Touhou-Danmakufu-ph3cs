# @std/shot

<!-- Written by tools/gen_bindings.py from the typed stubs in luau/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/shot")`

A single bullet, laser or player shot, created and driven by the stage. Movement, drawing, leaving the screen and collisions all
happen natively once it is made: nothing here has to be called every frame to keep it alive.

```lua
local ring = Shot.fire(boss.x, boss.y, { style = DS.RICE_S_BLUE, shape = Shape.ring { n = 24 }, motion = Motion.linear { speed = 3 } })
local aimed = Shot.fireOne(boss.x, boss.y, { style = DS.BALL_M_RED, motion = Motion.linear { speed = 4, aim = true } })
task.wait(60)
for _, bullet in ring do bullet:fadeDelete() end   -- a deleted one ignores it
if not aimed.isDeleted then aimed.speed = 1 end
```

Errors: a description that is not right (no motion, an unknown uniform) raises an error. Firing at a full stage (10000 shots)
does not: fireOne then returns a shot that is already deleted, fire the ones that fit.

## Functions

- `Shot.fromHandle(handle: number): Shot` - The shot behind an object handle (one an event or a native call gave you).
- `Shot.fire(x: number, y: number, spec: BulletSpec.Spec): { Shot }` - Fires a bullet description from (x, y) in one native call, whatever the bullet count; returns the shots it made (fewer at the shot cap). Rng values are drawn per bullet, in shape order. Shot.fire(x, y, { style = DS.RICE_S_BLUE, delay = 30, shape = Shape.ring{ n = 24 }, motion = Motion.linear{ speed = 3 } })
- `Shot.fireOne(x: number, y: number, spec: BulletSpec.Spec): Shot` - Shot.fire for one bullet: the shot, or a dead one (isDeleted, every call does nothing) at the shot cap - never nil.
- `Shot.loadEnemyShotData(path: string): boolean` - Loads a shot-data sheet (the classic #UserShotData format): call it once before shots refer to its ids.
- `Shot.loadPlayerShotData(path: string): boolean` - The same for player shots (#UserShotData sheets the player's shots refer to).
- `Shot.all(owner: number?): { Shot }` - GetAllShotID: every shot of `owner` (an Enums.ShotOwner; Both by default).
- `Shot.count(): number` - Total live shots of both sides.
- `Shot.inCircle(owner: number, x: number, y: number, radius: number): { Shot }` - The shots of `owner` (an Enums.ShotOwner) inside a circle (at most 2000), to steer or inspect.
- `Shot.deleteInCircle(deleteType: number, effect: number, owner: number, cx: number, cy: number, radius: number?)` - Bomb or bullet-cancel effect: deletes every matching shot in the circle (or, with no radius, in the whole delete-clip region). `deleteType` is an Enums.ShotDeleteType, `effect` an Enums.ShotDeleteEffect, `owner` an Enums.ShotOwner.
- `Shot.createPlayerShot(x: number, y: number, speed: number, angle: number, damage: number, penetration: number, shotDataId: number): Shot?` - A player shot with a damage and a penetration (how many hits it survives).
- `Shot.createLooseLaser(x: number, y: number, speed: number, angle: number, length: number, width: number, shotDataId: number, delay: number, owner: number?): Shot?` - A "conveyor belt" laser: grows from a fixed origin as it travels, its tail lagging behind the head.
- `Shot.createStraightLaser(x: number, y: number, angle: number, length: number, width: number, deleteFrame: number, shotDataId: number, delay: number, owner: number?): Shot?` - A "telegraphed beam" laser: a fixed-direction ray that appears after `delay` frames and deletes itself after `deleteFrame` frames (0 = never).
- `Shot.createCurveLaser(x: number, y: number, speed: number, angle: number, length: number, width: number, shotDataId: number, delay: number, owner: number?): Shot?` - A "snake" laser: a trail of connected nodes following the object's own path as it moves.
- `Shot.setDeleteEvent(effect: number, enabled: boolean)` - SetShotDeleteEventEnable: whether shots that disappear in this way (an Enums.ShotDeleteEffect) raise their stage event (Events.shotDeleted). All are on at the start.
- `Shot.setTextureFilter(minFilter: number, magFilter: number)` - SetShotTextureFilter: how every shot picture is sampled (Enums.TextureFilter; Linear and Linear at the start).
- `Shot.dataInfo(graphic: number, player: boolean?): ShotDataInfo?` - GetShotDataInfoA1: what the shot sheet says about a graphic (the enemy sheet, or the player's with `player` true), or nil if there is no such graphic. The source rectangle is the first frame's; angular velocities are in degrees per frame.

## Type `LaserNode`

A node of a curve laser: a point, the heading the laser had there (degrees), how wide the laser is there (1 = as drawn) and a packed ARGB colour.

| field | type | |
| --- | --- | --- |
| `x` | `number` |  |
| `y` | `number` |  |
| `angle` | `number` |  |
| `widthScale` | `number` |  |
| `color` | `number` |  |

## Type `Shot` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `tipDecrement` | `number` | ObjCrLaser_SetTipDecrement: how much of the width of a curve laser's tail is shaved off (write-only). |
| `tipCapping` | `boolean` | ObjCrLaser_SetTipCapping: whether a curve laser's tip is closed off (write-only). |
| `nodeCount` | `(self: Shot) -> number` | How many nodes a curve laser has now. Nodes are numbered from 1 at the head; the chain changes every frame, so a number holds for the frame it was looked up in. |
| `getNode` | `(self: Shot, index: number) -> LaserNode?` | ObjCrLaser_GetNodePosition / GetNodeAngle / GetNodeWidthScale / GetNodeColor: node `index` as a table, or nil. |
| `nodes` | `(self: Shot) -> { LaserNode }` | ObjCrLaser_GetNodePointerList: every node, from the head. |
| `setNode` | `(self: Shot, index: number, x: number, y: number, angle: number, color: number?, widthScale: number?) -> ()` | ObjCrLaser_SetNode: replaces node `index` (a white opaque colour and a width scale of 1 by default). |
| `setNodePosition` | `(self: Shot, index: number, x: number, y: number) -> ()` | ObjCrLaser_SetNodePosition / SetNodeAngle / SetNodeWidthScale / SetNodeColor |
| `setNodeAngle` | `(self: Shot, index: number, angle: number) -> ()` |  |
| `setNodeWidthScale` | `(self: Shot, index: number, widthScale: number) -> ()` |  |
| `setNodeColor` | `(self: Shot, index: number, color: number) -> ()` |  |
| `addNode` | `(self: Shot, x: number, y: number, angle: number, color: number?, widthScale: number?) -> ()` | ObjCrLaser_AddNode: a new node at the head (the oldest one is dropped when the laser is longer than its length). |
| `spellResist` | `boolean` | A bomb or a spell does not clear this shot. |
| `intersectionEnable` | `boolean` | False makes the shot harmless (nothing can hit it or be hurt by it) until it is set back to true. |
| `setLaserSource` | `(self: Shot, enabled: boolean) -> ()` | Hides (false) or shows the round bullet at the start of a laser. |
| `deleteFrame` | `number` | Deletes the shot after this many frames, its delay not counted (write-only). |
| `eraseShots` | `boolean` | A player shot that clears the enemy shots it touches (write-only). |
| `autoDelete` | `boolean` | The shot is removed once it leaves the playfield (write-only). |
| `damage` | `number` |  |
| `penetration` | `number` | How many hits the shot survives. |
| `setHitCircle` | `(self: Shot, radius: number, offsetX: number?, offsetY: number?) -> ()` | The shot's own hit circle (offset from its centre and radius) instead of the one its graphic carries. On a laser the setHit and addHit areas replace its line or path, as offsets from its position (the head of a loose or curved laser). |
| `addHitCircle` | `(self: Shot, radius: number, offsetX: number, offsetY: number) -> ()` | One more hit circle besides the shot's own; setHitCircle replaces them all. |
| `setHitRect` | `(self: Shot, width: number, height: number, offsetX: number?, offsetY: number?, angle: number?, cornerRadius: number?) -> ()` | The shot's own hit rectangle, in stage offsets from it; width runs along angle (degrees). Replaces its other hit areas. |
| `addHitRect` | `(self: Shot, width: number, height: number, offsetX: number?, offsetY: number?, angle: number?, cornerRadius: number?) -> ()` | One more hit rectangle besides the shot's own. |
| `setHitCapsule` | `(self: Shot, radius: number, x1: number, y1: number, x2: number, y2: number) -> ()` | The shot's own hit capsule (everything within radius of a segment, in stage offsets from it). Replaces its other hit areas. |
| `addHitCapsule` | `(self: Shot, radius: number, x1: number, y1: number, x2: number, y2: number) -> ()` | One more hit capsule besides the shot's own. |
| `configureLaser` | `(self: Shot, length: number, renderWidth: number, hitWidth: number, angle: number) -> ()` | For a laser: its length, widths (drawn and hurting, in pixels) and, for a straight one, its heading. |
| `takeControl` | `(self: Shot) -> boolean` | Bullet programs, manual tier: pauses the shot's program (its hooks stop; AGE and state are kept) so the script moves it itself. False if the shot runs no program. |
| `release` | `(self: Shot, program: any?, options: { uniforms: { [string]: any }?, group: any? }?) -> boolean` | Hands the shot back: with no program, or the one it ran, that program resumes where it stopped; with another, that one starts over on it (AGE 0; `options` as for Program:drive). |
| `isControlled` | `boolean` | Whether a script has the shot (takeControl, until release). |
| `itemDistance` | `number` | ObjLaser_SetItemDistance: how far apart the items a laser leaves are when it turns into items (write-only; at least 0.1). |
| `setLaserEnd` | `(self: Shot, enabled: boolean, graphic: number?) -> ()` | ObjStLaser_SetEnd / SetEndGraphic: whether a straight laser draws a cloud at its far end too (off by default), and with which shot-data id (the start cloud's if left out). |
| `setLaserDelayScale` | `(self: Shot, sourceScale: number, endScale: number) -> ()` | ObjStLaser_SetDelayScale: the size of a straight laser's start and end clouds (1 and 1 by default). |
| `laserExpand` | `boolean` | ObjStLaser_SetPermitExpand / GetPermitExpand: whether a straight laser widens to its full width once its delay is over (true by default; false keeps it a thin warning line). |
| `laserAngle` | `number` | ObjStLaser_GetAngle: the heading of a straight laser in degrees (set it with configureLaser; read-only). |
| `laserLength` | `number` | ObjLaser_GetLength / GetRenderWidth / GetIntersectionWidth: a laser's length, drawn width and hurting width in pixels (read-only; set them with configureLaser). |
| `laserWidth` | `number` |  |
| `laserHitWidth` | `number` |  |
| `delay` | `number` | ObjShot_SetDelay / GetDelay: the frames the shot spends in its spawn animation, before it moves and can hurt. |
| `graphic` | `number` | ObjShot_SetGraphic: changes the shot-data id the shot is drawn with (write-only; read it back with imageId). |
| `owner` | `number` | ObjShot_SetOwnerType: whose shot it is, an Enums.ShotOwner (Player or Enemy) (write-only). |
| `fadeDelete` | `(self: Shot) -> ()` | ObjShot_FadeDelete: starts the fade-out; the shot is gone when it is over. |
| `toItem` | `(self: Shot) -> ()` | ObjShot_ToItem: turns the shot into an item where it is. |
| `deleteEffect` | `number` | ObjShot_SetFrameDeleteType: what happens when deleteFrame comes, an Enums.ShotDeleteEffect (write-only). |
| `spellFactor` | `boolean` | ObjShot_SetSpellFactor (write-only). |
| `itemChange` | `boolean` | ObjShot_SetItemChange: whether clearing the shot may leave an item (write-only). |
| `positionRounding` | `boolean` | ObjShot_SetPositionRounding: draw the shot at whole pixels (write-only). |
| `angleRounding` | `number` | ObjShot_SetAngleRounding: draw the shot's angle in steps of this many degrees; 0 turns it off (write-only). |
| `penetrateShots` | `boolean` | ObjShot_SetPenetrateShotEnable: a player shot that also loses life against enemy shots (write-only). |
| `fixedAngle` | `boolean` | ObjShot_SetFixedAngle: the picture does not turn with the heading (write-only; bullets only, not lasers). |
| `spin` | `number` | ObjShot_SetSpinAngularVelocity: the picture turns by this many degrees a frame (write-only; bullets only). |
| `setHitScale` | `(self: Shot, x: number, y: number?) -> ()` | ObjShot_SetIntersectionScaleX / Y / XY: stretches the shot's hit circles (y is x by default). |
| `grazeInvalidFrame` | `number` | ObjShot_SetGrazeInvalidFrame: the frames the shot cannot be grazed again after a graze (write-only). |
| `grazeFrame` | `number` | ObjShot_SetGrazeFrame: the frames left before the shot can be grazed (write-only). |
| `isGrazeValid` | `boolean` | ObjShot_IsValidGraze: whether the shot can be grazed now (read-only). |
| `enemyHitInterval` | `number` | ObjShot_SetEnemyIntersectionInvalidFrame: the frames an enemy this shot hit cannot be hit by it again (write-only). |
| `delayMotion` | `boolean` | ObjShot_SetDelayMotionEnable: the shot already moves during its delay (write-only). |
| `delaySpin` | `number` | ObjShot_SetDelayAngularVelocity: the delay picture turns by this many degrees a frame (write-only). |
| `delayGraphic` | `number` | ObjShot_SetDelayGraphic: the shot-data id of the delay picture (write-only). |
| `delayBlend` | `number` | ObjShot_SetDelayBlendType: an Enums.BlendMode (write-only). |
| `setDelayScale` | `(self: Shot, endValue: number, startValue: number, rate: number) -> ()` | ObjShot_SetDelayScaleParameter: the scale of the delay picture when the delay is over, when it starts, and how fast it gets there. |
| `setDelayAlpha` | `(self: Shot, endValue: number, startValue: number, rate: number) -> ()` | ObjShot_SetDelayAlphaParameter: the same for the alpha. |
| `setDelayMode` | `(self: Shot, mode: number, scaleEasing: number?, alphaEasing: number?) -> ()` | ObjShot_SetDelayMode: the style of the animation (0 the original, 1 like ZUN's) and the easing (Enums.LerpType) of the scale and of the alpha. As in the original, a delay runs its easing backwards: Accelerate behaves as Decelerate and the other way round. |
| `setDelayColor` | `(self: Shot, argb: number) -> ()` | ObjShot_SetDelayColor: the colour (a packed ARGB number, see @std/color) the delay picture is tinted with when delayColoring is on. |
| `delayColoring` | `boolean` | ObjShot_SetDelayColoringEnable (write-only). |
| `delayScaling` | `boolean` | ObjShot_SetDelayScalingEnable (write-only). |
| `imageId` | `(self: Shot) -> number` | The shot-data id (the graphic) the shot was made with (ObjShot_GetImageID). |
| `wasHit` | `(self: Shot) -> boolean` | True if a player shot touched an enemy since the last time this was asked. |

## Type `ShotDataInfo`

What GetShotDataInfoA1 tells about a graphic of a shot sheet.

| field | type | |
| --- | --- | --- |
| `sourceRect` | `{ left: number, top: number, right: number, bottom: number }` |  |
| `blend` | `number` |  |
| `delayBlend` | `number` |  |
| `alpha` | `number` |  |
| `delayColor` | `number` |  |
| `delayGraphic` | `number` |  |
| `frameCount` | `number` |  |
| `fixedAngle` | `boolean` |  |
| `angularVelocityMin` | `number` |  |
| `angularVelocityMax` | `number` |  |
| `hitCircles` | `{ { x: number, y: number, radius: number } }` |  |
