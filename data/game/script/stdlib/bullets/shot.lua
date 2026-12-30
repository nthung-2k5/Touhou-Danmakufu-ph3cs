-- A single bullet, laser or player shot, created and driven by the stage. Movement, drawing, leaving the screen and collisions
-- all happen natively once it is made: nothing here has to be called every frame to keep it alive.
local Class = require("@std/core/class")
local StgObject = require("@std/game/stgobject")
local Enums = require("@std/core/enums")
local BulletSpec = require("@std/internal/bulletspec")

local Shot = Class.define(StgObject)

local property = Class.property
local ENEMY = Enums.ShotOwner.Enemy

local function wrap(handle)
  if handle < 0 then return nil end -- the shot cap was reached, or no stage is active
  return StgObject.wrap(Shot, handle)
end

function Shot.fromHandle(handle) return StgObject.wrap(Shot, handle) end

-- Loads a shot-data sheet (a .toml file): call it once before shots refer to its ids.
function Shot.loadEnemyShotData(path) return native.Stg_LoadEnemyShotData(path) ~= 0 end
function Shot.loadPlayerShotData(path) return native.Stg_LoadPlayerShotData(path) ~= 0 end

-- Total live shots of both sides.
function Shot.count() return native.Stg_GetShotCountAll() end

-- GetAllShotID: every shot of `owner` (an Enums.ShotOwner; Both by default).
function Shot.all(owner)
  local handles = native.Stg_GetAllShotId(owner or Enums.ShotOwner.Both, 10000)
  local shots = {}
  for i = 1, #handles do shots[i] = Shot.fromHandle(handles[i]) end
  return shots
end

-- GetShotIdInCircleA1: the shots of `owner` inside a circle (at most 2000), to steer or inspect.
function Shot.inCircle(owner, x, y, radius)
  local handles = native.Stg_GetShotIdInCircle(owner, x, y, radius, 2000)
  local shots = {}
  for i = 1, #handles do shots[i] = Shot.fromHandle(handles[i]) end
  return shots
end

-- Bomb or bullet-cancel effect: deletes every matching shot in the circle (or, with no radius, in the whole delete-clip region).
-- `owner` picks whose bullets (Enums.ShotOwner.Both for everything).
function Shot.deleteInCircle(deleteType, effect, owner, cx, cy, radius)
  native.Stg_DeleteShotInCircle(deleteType, effect, owner, cx, cy, radius or 0, radius and 1 or 0)
end

-- Fires a bullet description from (x, y) in one native call, whatever the bullet count, and returns the shots it made (fewer if the
-- shot cap was reached):
--
--   Shot.fire(x, y, { style = DS.RICE_S_BLUE, delay = 30, shape = Shape.ring{ n = 24 }, motion = Motion.linear{ speed = 3 } })
--
-- `style` is a Style or a graphic id; `delay` (if given) replaces the style's; `shape` defaults to one bullet; `motion` is a Motion;
-- `owner` an Enums.ShotOwner (enemy by default). Rng values are drawn per bullet, in shape order.
function Shot.fire(x, y, spec)
  local data, count = BulletSpec.encode(spec, 2)
  local handles = native.Stg_Fire(data, x, y, count)
  local shots = table.create(#handles)
  for i = 1, #handles do shots[i] = StgObject.wrap(Shot, handles[i]) end
  return shots
end

-- Shot.fire for a description of one bullet: the shot, or a dead one (isDeleted, every call does nothing) if the shot cap was
-- reached - never nil.
function Shot.fireOne(x, y, spec)
  local data = BulletSpec.encode(spec, 2)
  local handles = native.Stg_Fire(data, x, y, 1)
  return StgObject.wrap(Shot, handles[1] or -1)
end

-- CreatePlayerShotA1: a player shot with a damage and a penetration (how many hits it survives).
function Shot.createPlayerShot(x, y, speed, angle, damage, penetration, shotDataId)
  return wrap(native.Stg_CreatePlayerShotA1(x, y, speed, angle, damage, penetration, shotDataId))
end

-- A "conveyor belt" laser: grows from a fixed origin as it travels, its tail lagging behind the head.
function Shot.createLooseLaser(x, y, speed, angle, length, width, shotDataId, delay, owner)
  return wrap(native.Stg_CreateLooseLaserA1(x, y, speed, angle, length, width, shotDataId, delay, owner or ENEMY))
end

-- A "telegraphed beam" laser: a fixed-direction ray that appears after `delay` frames and deletes itself after `deleteFrame`
-- frames (0 = never).
function Shot.createStraightLaser(x, y, angle, length, width, deleteFrame, shotDataId, delay, owner)
  return wrap(native.Stg_CreateStraightLaserA1(x, y, angle, length, width, deleteFrame, shotDataId, delay, owner or ENEMY))
end

-- A "snake" laser: a trail of connected nodes following the object's own path as it moves.
function Shot.createCurveLaser(x, y, speed, angle, length, width, shotDataId, delay, owner)
  return wrap(native.Stg_CreateCurveLaserA1(x, y, speed, angle, length, width, shotDataId, delay, owner or ENEMY))
end

-- ObjShot_SetIntersectionCircleA1/A2: the shot's own hit circle (offset from its centre and radius) instead of the one its
-- graphic carries. On a laser a script's own hit areas (these circles and the rectangles and capsules below) replace its line
-- or path, as offsets from its position (the head of a loose or curved laser).
function Shot:setHitCircle(radius, offsetX, offsetY)
  native.Stg_Shot_SetIntersectionCircle(self.handle, offsetX or 0, offsetY or 0, radius, 0)
end

-- One more hit circle besides the shot's own (a bomb's beam is several circles); setHitCircle replaces them all.
function Shot:addHitCircle(radius, offsetX, offsetY)
  native.Stg_Shot_SetIntersectionCircle(self.handle, offsetX, offsetY, radius, 1)
end

-- Rectangles and capsules of the shot's own, used like the circles: setHit... replaces every hit area the script gave before,
-- addHit... adds one, and either way the graphic's shapes are no longer used. Offsets are in stage coordinates from the
-- shot's position and do not turn with it. (For shapes that turn with the graphic, use collision_rect / collision_capsule
-- in the shot sheet.)
-- A rectangle: width runs along `angle` (degrees, 0 by default), about (offsetX, offsetY); cornerRadius rounds the corners
-- within that size.
function Shot:setHitRect(width, height, offsetX, offsetY, angle, cornerRadius)
  native.Stg_Shot_SetIntersectionRect(
    self.handle, offsetX or 0, offsetY or 0, width, height, angle or 0, cornerRadius or 0, 0)
end

function Shot:addHitRect(width, height, offsetX, offsetY, angle, cornerRadius)
  native.Stg_Shot_SetIntersectionRect(
    self.handle, offsetX or 0, offsetY or 0, width, height, angle or 0, cornerRadius or 0, 1)
end

-- A capsule: everything within `radius` of the segment from (x1, y1) to (x2, y2).
function Shot:setHitCapsule(radius, x1, y1, x2, y2)
  native.Stg_Shot_SetIntersectionCapsule(self.handle, x1, y1, x2, y2, radius, 0)
end

function Shot:addHitCapsule(radius, x1, y1, x2, y2)
  native.Stg_Shot_SetIntersectionCapsule(self.handle, x1, y1, x2, y2, radius, 1)
end

-- ObjShot_SetSpellResist / IsSpellResist: a bomb or a spell does not clear this shot.
property(Shot, "spellResist",
  function(self) return native.Stg_Shot_IsSpellResist(self.handle) ~= 0 end,
  function(self, value) native.Stg_Shot_SetSpellResist(self.handle, value and 1 or 0) end)

-- ObjShot_SetEraseShot: a player shot that clears the enemy shots it touches.
property(Shot, "eraseShots", nil, function(self, value) native.Stg_Shot_SetEraseShot(self.handle, value and 1 or 0) end)

-- ObjShot_SetIntersectionEnable / GetIntersectionEnable: false makes the shot harmless until it is turned back on.
property(Shot, "intersectionEnable",
  function(self) return native.Stg_Shot_GetIntersectionEnable(self.handle) ~= 0 end,
  function(self, value) native.Stg_Shot_SetIntersectionEnable(self.handle, value and 1 or 0) end)

-- ObjShot_SetDeleteFrame: the shot is deleted after this many frames (not counting its delay).
property(Shot, "deleteFrame", nil, function(self, value) native.Stg_Shot_SetDeleteFrame(self.handle, value) end)

-- ObjShot_SetAutoDelete: the shot is removed once it leaves the playfield.
property(Shot, "autoDelete", nil, function(self, value) native.Stg_Shot_SetAutoDelete(self.handle, value and 1 or 0) end)

-- ObjShot_SetDamage / GetDamage
property(Shot, "damage",
  function(self) return native.Stg_Shot_GetDamage(self.handle) end,
  function(self, value) native.Stg_Shot_SetDamage(self.handle, value) end)

-- ObjShot_SetPenetration / GetPenetration: how many hits the shot survives.
property(Shot, "penetration",
  function(self) return native.Stg_Shot_GetPenetration(self.handle) end,
  function(self, value) native.Stg_Shot_SetPenetration(self.handle, value) end)

-- For a laser: its length, widths (drawn and hurting, in pixels) and, for a straight one, its heading.
-- ObjStLaser_SetSource: false hides the round bullet at the start of the laser.
function Shot:setLaserSource(enabled) native.Stg_Laser_SetSourceEnable(self.handle, enabled and 1 or 0) end

function Shot:configureLaser(length, renderWidth, hitWidth, angle)
  native.Stg_Laser_Configure(self.handle, length, renderWidth, hitWidth, angle)
end

-- ObjLaser_SetItemDistance: how far apart the items a laser leaves are when it turns into items (write-only; at least 0.1).
property(Shot, "itemDistance", nil, function(self, value) native.Stg_Laser_SetItemDistance(self.handle, value) end)

-- ObjStLaser_SetEnd / SetEndGraphic: whether a straight laser draws a cloud at its far end too (off by default), and with which
-- shot-data id (the start cloud's if left out).
function Shot:setLaserEnd(enabled, graphic)
  native.Stg_StLaser_SetEndEnable(self.handle, enabled and 1 or 0)
  if graphic ~= nil then native.Stg_StLaser_SetEndGraphic(self.handle, graphic) end
end

-- ObjStLaser_SetDelayScale: the size of a straight laser's start and end clouds (1 and 1 by default).
function Shot:setLaserDelayScale(sourceScale, endScale) native.Stg_StLaser_SetDelayScale(self.handle, sourceScale, endScale) end

-- ObjStLaser_SetPermitExpand / GetPermitExpand: whether a straight laser widens to its full width once its delay is over (true by
-- default; false keeps it a thin warning line).
property(Shot, "laserExpand",
  function(self) return native.Stg_StLaser_GetPermitExpand(self.handle) ~= 0 end,
  function(self, value) native.Stg_StLaser_SetPermitExpand(self.handle, value and 1 or 0) end)

-- ObjStLaser_GetAngle: the heading of a straight laser in degrees (set it with configureLaser; read-only).
property(Shot, "laserAngle", function(self) return native.Stg_StLaser_GetAngle(self.handle) end, nil)

-- The manual tier of bullet programs. takeControl pauses the shot's program (its hooks stop; AGE and state are kept) so the script
-- moves it itself; release hands it back: with no program, or the one it ran, that program resumes where it stopped; with
-- another, that one starts over on it (AGE 0; `options` as for Program:drive). False if the shot runs no program.
function Shot:takeControl() return native.Stg_Program_TakeControl(self.handle) ~= 0 end

function Shot:release(program, options)
  local Program = require("@std/bullets/program")
  local current = native.Stg_Program_Of(self.handle)
  if program == nil or program.id == current then return native.Stg_Program_Release(self.handle) ~= 0 end
  if not Program.isProgram(program) then error("release takes a Program, or nothing", 2) end
  program:drive(self, options)
  return true
end

-- Whether a script has the shot (takeControl, until release).
property(Shot, "isControlled", function(self) return native.Stg_Program_IsControlled(self.handle) ~= 0 end, nil)

-- ObjLaser_GetLength / GetRenderWidth / GetIntersectionWidth: a laser's length, drawn width and hurting width in pixels (set them
-- with configureLaser; read-only).
property(Shot, "laserLength", function(self) return native.Stg_Laser_GetLength(self.handle) end, nil)
property(Shot, "laserWidth", function(self) return native.Stg_Laser_GetRenderWidth(self.handle) end, nil)
property(Shot, "laserHitWidth", function(self) return native.Stg_Laser_GetIntersectionWidth(self.handle) end, nil)

-- SetShotDeleteEventEnable: whether shots that disappear in this way (an Enums.ShotDeleteEffect) raise their stage event
-- (Events.shotDeleted). All are on at the start.
function Shot.setDeleteEvent(effect, enabled) native.Stg_SetShotDeleteEventEnable(effect, enabled and 1 or 0) end

-- SetShotTextureFilter: how every shot picture is sampled (Enums.TextureFilter; Linear and Linear at the start).
function Shot.setTextureFilter(minFilter, magFilter) native.Stg_SetShotTextureFilter(minFilter, magFilter) end

-- GetShotDataInfoA1: what the shot sheet says about a graphic (from the enemy sheet, or the player's with `player` true), or nil if
-- there is no such graphic. A table with sourceRect {left, top, right, bottom} (of the first frame), blend and delayBlend
-- (Enums.BlendMode), alpha, delayColor (ARGB), delayGraphic, frameCount, fixedAngle, angularVelocityMin/Max (degrees per frame)
-- and hitCircles (a list of {x, y, radius}).
function Shot.dataInfo(graphic, player)
  local who = player and 1 or 0
  local found, l, t, r, b, blend, delayBlend, alpha, delayColor, delayGraphic, frames, fixed, avMin, avMax =
    native.Stg_GetShotDataInfo(graphic, who)
  if found == 0 then return nil end
  local flat = native.Stg_GetShotDataCircles(graphic, who, 64)
  local circles = {}
  for i = 1, #flat, 3 do circles[#circles + 1] = { x = flat[i], y = flat[i + 1], radius = flat[i + 2] } end
  return {
    sourceRect = { left = l, top = t, right = r, bottom = b },
    blend = blend, delayBlend = delayBlend, alpha = alpha, delayColor = delayColor, delayGraphic = delayGraphic,
    frameCount = frames, fixedAngle = fixed ~= 0, angularVelocityMin = avMin, angularVelocityMax = avMax, hitCircles = circles,
  }
end

-- ---- curve lasers (ObjCrLaser_*) ----
-- A curve laser is a chain of nodes, the newest at the head. A node is {x, y, angle, widthScale, color}: a point, the heading the laser
-- had there (degrees), how wide the laser is there (1 = as drawn) and a packed ARGB colour (see @std/core/color). Nodes are numbered from
-- 1 at the head; the chain changes every frame, so a number holds for the frame it was looked up in.

-- ObjCrLaser_SetTipDecrement: how much of the width of the tail is shaved off (write-only).
property(Shot, "tipDecrement", nil, function(self, value) native.Stg_CrLaser_SetTipDecrement(self.handle, value) end)

-- ObjCrLaser_SetTipCapping: whether the tip is closed off (write-only).
property(Shot, "tipCapping", nil, function(self, value) native.Stg_CrLaser_SetTipCapping(self.handle, value and 1 or 0) end)

-- How many nodes the laser has now.
function Shot:nodeCount() return native.Stg_CrLaser_GetNodeCount(self.handle) end

-- ObjCrLaser_GetNodePosition / GetNodeAngle / GetNodeWidthScale / GetNodeColor: node `index` as a table, or nil.
function Shot:getNode(index)
  local found, x, y, angle, widthScale, color = native.Stg_CrLaser_GetNode(self.handle, index - 1)
  if found == 0 then return nil end
  return { x = x, y = y, angle = angle, widthScale = widthScale, color = color }
end

-- Every node, from the head: GetNodePointerList.
function Shot:nodes()
  local nodes = {}
  for i = 1, self:nodeCount() do nodes[i] = self:getNode(i) end
  return nodes
end

-- ObjCrLaser_SetNode: replaces node `index`.
function Shot:setNode(index, x, y, angle, color, widthScale)
  native.Stg_CrLaser_SetNode(self.handle, index - 1, x, y, angle, color or 0xFFFFFFFF, widthScale or 1)
end

-- ObjCrLaser_SetNodePosition / SetNodeAngle / SetNodeWidthScale / SetNodeColor
function Shot:setNodePosition(index, x, y) native.Stg_CrLaser_SetNodePosition(self.handle, index - 1, x, y) end
function Shot:setNodeAngle(index, angle) native.Stg_CrLaser_SetNodeAngle(self.handle, index - 1, angle) end
function Shot:setNodeWidthScale(index, widthScale) native.Stg_CrLaser_SetNodeWidthFactor(self.handle, index - 1, widthScale) end
function Shot:setNodeColor(index, color) native.Stg_CrLaser_SetNodeColor(self.handle, index - 1, color) end

-- ObjCrLaser_AddNode: a new node at the head (the oldest one is dropped when the laser is longer than its length).
function Shot:addNode(x, y, angle, color, widthScale)
  native.Stg_CrLaser_AddNode(self.handle, x, y, angle, color or 0xFFFFFFFF, widthScale or 1)
end

-- ObjShot_GetImageID: the shot-data id (the graphic) the shot was made with
function Shot:imageId() return native.Stg_Shot_GetImageId(self.handle) end

-- ObjShot_SetDelay / GetDelay: the frames the shot spends in its spawn animation, before it moves and can hurt.
property(Shot, "delay",
  function(self) return native.Stg_Shot_GetDelay(self.handle) end,
  function(self, value) native.Stg_Shot_SetDelay(self.handle, value) end)

-- ObjShot_SetGraphic: changes the shot-data id the shot is drawn with (read it back with imageId).
property(Shot, "graphic", nil, function(self, value) native.Stg_Shot_SetGraphic(self.handle, value) end)

-- ObjShot_SetOwnerType: whose shot it is, an Enums.ShotOwner (Player or Enemy).
property(Shot, "owner", nil, function(self, value) native.Stg_Shot_SetOwnerType(self.handle, value) end)

-- ObjShot_FadeDelete: starts the fade-out; the shot is gone when it is over.
function Shot:fadeDelete() native.Stg_Shot_FadeDelete(self.handle) end

-- ObjShot_ToItem: turns the shot into an item where it is.
function Shot:toItem() native.Stg_Shot_ToItem(self.handle) end

-- ObjShot_SetFrameDeleteType: what happens when deleteFrame comes, an Enums.ShotDeleteEffect (write-only).
property(Shot, "deleteEffect", nil, function(self, value) native.Stg_Shot_SetFrameDeleteType(self.handle, value) end)

-- ObjShot_SetSpellFactor (write-only)
property(Shot, "spellFactor", nil, function(self, value) native.Stg_Shot_SetSpellFactor(self.handle, value and 1 or 0) end)

-- ObjShot_SetItemChange: whether clearing the shot may leave an item (write-only).
property(Shot, "itemChange", nil, function(self, value) native.Stg_Shot_SetItemChange(self.handle, value and 1 or 0) end)

-- ObjShot_SetPositionRounding: draw the shot at whole pixels (write-only).
property(Shot, "positionRounding", nil, function(self, value) native.Stg_Shot_SetPositionRounding(self.handle, value and 1 or 0) end)

-- ObjShot_SetAngleRounding: draw the shot's angle in steps of this many degrees; 0 turns it off (write-only).
property(Shot, "angleRounding", nil, function(self, value) native.Stg_Shot_SetAngleRounding(self.handle, value) end)

-- ObjShot_SetPenetrateShotEnable: a player shot that also loses life against enemy shots (write-only).
property(Shot, "penetrateShots", nil, function(self, value) native.Stg_Shot_SetPenetrateShotEnable(self.handle, value and 1 or 0) end)

-- ObjShot_SetFixedAngle: the picture does not turn with the heading (write-only; bullets only, not lasers).
property(Shot, "fixedAngle", nil, function(self, value) native.Stg_Shot_SetFixedAngle(self.handle, value and 1 or 0) end)

-- ObjShot_SetSpinAngularVelocity: the picture turns by this many degrees a frame (write-only; bullets only).
property(Shot, "spin", nil, function(self, value) native.Stg_Shot_SetSpinAngularVelocity(self.handle, value) end)

-- ObjShot_SetIntersectionScaleX / Y / XY: stretches the shot's hit circles (y is x by default).
function Shot:setHitScale(x, y) native.Stg_Shot_SetHitboxScale(self.handle, x, y or x) end

-- ObjShot_SetGrazeInvalidFrame: the frames the shot cannot be grazed again after a graze (write-only).
property(Shot, "grazeInvalidFrame", nil, function(self, value) native.Stg_Shot_SetGrazeInvalidFrame(self.handle, value) end)

-- ObjShot_SetGrazeFrame: the frames left before the shot can be grazed (write-only).
property(Shot, "grazeFrame", nil, function(self, value) native.Stg_Shot_SetGrazeFrame(self.handle, value) end)

-- ObjShot_IsValidGraze: whether the shot can be grazed now.
property(Shot, "isGrazeValid", function(self) return native.Stg_Shot_IsValidGraze(self.handle) ~= 0 end)

-- ObjShot_SetEnemyIntersectionInvalidFrame: the frames an enemy this shot hit cannot be hit by it again (write-only).
property(Shot, "enemyHitInterval", nil, function(self, value) native.Stg_Shot_SetEnemyIntersectionInvalidFrame(self.handle, value) end)

-- ---- the spawn animation (the delay) ----

-- ObjShot_SetDelayMotionEnable: the shot already moves during its delay (write-only).
property(Shot, "delayMotion", nil, function(self, value) native.Stg_Shot_SetDelayMotionEnable(self.handle, value and 1 or 0) end)

-- ObjShot_SetDelayAngularVelocity: the delay picture turns by this many degrees a frame (write-only).
property(Shot, "delaySpin", nil, function(self, value) native.Stg_Shot_SetDelayAngularVelocity(self.handle, value) end)

-- ObjShot_SetDelayGraphic: the shot-data id of the delay picture (write-only).
property(Shot, "delayGraphic", nil, function(self, value) native.Stg_Shot_SetDelayGraphic(self.handle, value) end)

-- ObjShot_SetDelayBlendType: an Enums.BlendMode (write-only).
property(Shot, "delayBlend", nil, function(self, value) native.Stg_Shot_SetDelayBlend(self.handle, value) end)

-- ObjShot_SetDelayScaleParameter / SetDelayAlphaParameter: where the delay picture ends (the scale or alpha when the delay is over),
-- where it starts and how fast it gets there.
function Shot:setDelayScale(endValue, startValue, rate) native.Stg_Shot_SetDelayScale(self.handle, endValue, startValue, rate) end
function Shot:setDelayAlpha(endValue, startValue, rate) native.Stg_Shot_SetDelayAlpha(self.handle, endValue, startValue, rate) end

-- ObjShot_SetDelayMode: the style of the animation (0 the original, 1 like ZUN's) and the easing (Enums.LerpType) of the scale and of
-- the alpha. As in the original, a delay runs its easing backwards: Accelerate behaves as Decelerate and the other way round.
function Shot:setDelayMode(mode, scaleEasing, alphaEasing)
  native.Stg_Shot_SetDelayMode(self.handle, mode, scaleEasing or 0, alphaEasing or 0)
end

-- ObjShot_SetDelayColor: the colour (a packed ARGB number, see @std/core/color) the delay picture is tinted with when delayColoring is on.
function Shot:setDelayColor(argb) native.Stg_Shot_SetDelayColor(self.handle, argb) end

-- ObjShot_SetDelayColoringEnable / SetDelayScalingEnable (write-only)
property(Shot, "delayColoring", nil, function(self, value) native.Stg_Shot_SetDelayColoring(self.handle, value and 1 or 0) end)
property(Shot, "delayScaling", nil, function(self, value) native.Stg_Shot_SetDelayScaling(self.handle, value and 1 or 0) end)

-- ObjCol_IsIntersected for a player shot: true if it touched an enemy since the last time this was asked (so a penetrating shot
-- reports once for every frame it keeps touching one).
function Shot:wasHit()
  local hits = native.Stg_Shot_GetHitCount(self.handle)
  local seen = self._seenHits or 0
  self._seenHits = hits
  return hits ~= seen
end

return Shot
