--@kind player
--@id Default_Rumia
--@title ルーミア
--@text プレイヤーサンプルです。闇符
--@image ./Default_Player_Rumia_Select.png
--@replayName Rumia

-- Port of script/player/default_player/Default_Player_Rumia.txt - the player every stage gets unless a script brings its own,
-- configured from parts: the sprite leans with the arrow keys (Rumia.anim), a tiny hit circle, a burst shot controller (a held Z fires
-- a 30-frame burst, a volley every 5th frame; focus narrows the spread and adds a homing shot), the ring that circles the player
-- while invincible, the explosion when hit, and the bomb, a scene of its own.
--
-- A player script is a module that returns a table with new(). The object it makes has create() (make the player object and load
-- what it needs: called before the stage script's initialize) and run() (start its tasks in the stage framework's); it follows the
-- stage's events through their signals (@std/events).
local Types = require("@std/types")
local Enums = require("@std/enums")
local Deg = require("@std/deg")
local Objects = require("@std/objects")
local Stage = require("@std/stage")
local Shot = require("@std/shot")
local Player = require("@std/player")
local SpellArea = require("@std/spellarea")
local State = require("@std/framework_state")
local Collider = require("@std/collider")
local Events = require("@std/events")
local Scene = require("@std/scene")
local Actions = require("@std/actions")
local Layers = require("@std/layers")
local Parts = require("@std/playerparts")

local DIR = "script/player/default_player/"

-- Its effects are drawn above the shots and under the HUD ("effects", the original's 0.6); the bomb's light just under them
Layers.define("player.bomb", Enums.RenderLayer.World, 0.59)

local rectFromLTRB, vec3, rgb = Types.rectFromLTRB, Types.vec3, Types.rgb
local fround, truncate, clamp = math.fround, Types.truncate, Types.clamp
local PlayerState = Enums.PlayerState
local BlendMode, PrimitiveType = Enums.BlendMode, Enums.PrimitiveType

-- The volleys of the burst: player shots { speed, angle, damage, penetration, graphic }, fired in this order
local function shot(speed, angle, damage, penetration, graphic)
  return { speed = speed, angle = angle, damage = damage, penetration = penetration, graphic = graphic }
end
local SPREAD = { shot(15, 255, 1.3, 1, 1), shot(15, 265, 1.5, 2, 1), shot(15, 270, 1.7, 3, 1), shot(15, 275, 1.5, 2, 1), shot(15, 285, 1.3, 1, 1) }
local FOCUSED = { shot(15, 265, 1.3, 2, 1), shot(15, 270, 1.5, 3, 1), shot(15, 275, 1.3, 2, 1) }

local RumiaPlayer = {}
RumiaPlayer.__index = RumiaPlayer

function RumiaPlayer.new()
  return setmetatable({ player = nil, homingShot = nil }, RumiaPlayer)
end

function RumiaPlayer:create()
  Shot.loadPlayerShotData(DIR .. "Default_Player_RumiaShotData.txt")

  local player = Player.create()
  self.player = player
  player:animate(DIR .. "Rumia.anim") -- the sprite and its lean
  player:collider { hitbox = Collider.circle(1), graze = 20 } -- hit circle radius 1, graze ring 20 outside it

  -- The burst shot controller (TShot): focus narrows the spread and keeps a homing shot out, which only lives while focused
  self.shot = Parts.burst {
    period = 5,
    length = 30,
    offsetY = -16,
    unfocused = SPREAD,
    focused = FOCUSED,
    onFocusedBurst = function() self:startHomingShot() end,
    onUnfocused = function()
      if self.homingShot and not self.homingShot.isDeleted then self.homingShot:delete() end
    end,
  }

  -- EV_REQUEST_SPELL: the native player already checked the stock and honoured a deathbomb. The bomb is a scene: its effects, its
  -- damage areas and the screen shake are its own, and end with it.
  Events.playerSpell:connect(function()
    State.playerBombs = State.playerBombs + 1
    Scene.start(self.bomb, self)
  end)

  -- EV_HIT: a hit the player saved with a bomb in the very same frame is already back to normal
  Events.playerHit:connect(function()
    if player.state == PlayerState.Hit then task.spawn(self.explosion, self) end
  end)

  -- EV_PLAYER_SHOOTDOWN: the hit was not saved by a bomb - it counts as a miss
  Events.playerShootdown:connect(function() State.playerShootdowns = State.playerShootdowns + 1 end)

  -- EV_PLAYER_REBIRTH: back in play after a miss - a fresh bomb stock and a moment of invincibility
  Events.playerRebirth:connect(function()
    player.spell = 3
    player:setInvincibilityFrame(180)
  end)
end

-- Starts the player's tasks (in the stage framework's).
function RumiaPlayer:run()
  task.spawn(self.shot.run, self.shot, self.player)
  task.spawn(self.magicCircle, self)
end

-- TSlowShot: the single homing shot of slow movement - it chases the nearest enemy (or circles back to the player)
function RumiaPlayer:startHomingShot()
  if self.homingShot and not self.homingShot.isDeleted then return end -- only one exists at a time

  local shot = Shot.createPlayerShot(self.player.x, self.player.y, 5, 270, 2, 1000000, 2)
  if not shot then return end

  self.homingShot = shot
  shot:spawn(self.homingLoop, self, shot) -- ends with the shot
end

function RumiaPlayer:homingLoop(shot)
  local player = self.player
  while true do
    local sx, sy = shot.x, shot.y
    local tx, ty = player.x, player.y
    local ex, ey = Stage.nearestEnemyPosition(sx, sy)
    if ex then
      tx, ty = ex, ey
    end
    shot.directionAngle = Deg.atan2(fround(ty - sy), fround(tx - sx))
    yield()
  end
end

-- TMagicCircle: while invincible a ring of runes spins around the player and shrinks with the time left
function RumiaPlayer:magicCircle()
  local player = self.player
  local VERTEX_COUNT = 64 -- odd vertices: the outer edge, even: the inner edge
  local MAX_RADIUS = 128

  local radius = {}
  for i = 1, VERTEX_COUNT do radius[i] = 0 end

  local ring = Objects.Primitive2D.new {
    primitiveType = PrimitiveType.TriangleStrip,
    blendMode = BlendMode.AddRgb,
    drawLayer = "effects",
    visible = false,
  }
  ring:setTexture(DIR .. "Default_Player_MagicCircle.png")
  ring.vertexCount = VERTEX_COUNT
  for i = 0, VERTEX_COUNT // 2 - 1 do
    ring:setVertexUVT(i * 2, i * 128, 0)
    ring:setVertexUVT(i * 2 + 1, i * 128, 64)
  end

  local alpha = 0
  local frame = 0
  local angleRender = 0
  local invincibleOld = 0

  while true do
    local invincible = player.invincibilityFrame
    if invincible <= 0 then
      ring.visible = false
      invincibleOld = 0
    else
      if invincibleOld == 0 then
        for i = 1, VERTEX_COUNT do radius[i] = 0 end
        alpha = 0
        frame = 0
      end
      invincibleOld = invincible

      alpha = math.min(alpha + 1 / 120, 1)
      angleRender = angleRender + 360 / VERTEX_COUNT / 2
      ring.visible = true

      local rate = math.min(invincible, 100) / 100
      for i = 0, VERTEX_COUNT // 2 - 1 do
        local index = i * 2
        local angle = 360 / (VERTEX_COUNT // 2 - 1) * i
        local c, s = Deg.cos(angle), Deg.sin(angle)
        ring:setVertexPosition(index, radius[index + 1] * c, radius[index + 1] * s, 0)
        ring:setVertexPosition(index + 1, radius[index + 2] * c, radius[index + 2] * s, 0)

        radius[index + 1] = radius[index + 1] + (MAX_RADIUS * rate - radius[index + 1]) / 8 -- the outer edge grows at once
        if frame > 10 then
          local rateIn = math.max(rate - 0.12, 0)
          radius[index + 2] = radius[index + 2] + (MAX_RADIUS * rateIn - radius[index + 2]) / 16 -- the inner edge follows
        end
      end

      ring.color = rgb(truncate(192 * alpha), truncate(192 * alpha), truncate(255 * alpha))
      ring.position = vec3(player.x, player.y, 0)
      ring.angleZ = angleRender
      frame = frame + 1
    end

    yield()
  end
end

-- TExplosion: a flash that grows and fades where the player was hit
function RumiaPlayer:explosion()
  local player = self.player
  local flash = Objects.Sprite2D.new {
    blendMode = BlendMode.AddRgb,
    drawLayer = "effects",
    sourceRect = rectFromLTRB(192, 0, 255, 63),
    destRect = rectFromLTRB(-32, -32, 32, 32),
  }
  flash:setTexture(DIR .. "Default_Player_Rumia.png")

  local alpha = 255
  local scale = 0
  for _ = 1, 30 do
    scale = scale + 0.2
    alpha = alpha - 8
    local v = truncate(clamp(alpha, 0, 255))
    flash.color = rgb(v, v, v)
    flash.position = vec3(player.x, player.y, 0)
    flash.scale = vec3(scale, scale, 1)
    yield()
  end
  flash:delete()
end

-- TSpell: the bomb, a scene. Two spinning light fans do the damage (and erase shots); a wide one centred on the player, or - while
-- focused - a narrow one on the nearest enemy. The screen shakes meanwhile. The tasks it starts are the scene's.
function RumiaPlayer:bomb()
  local DURATION = 220
  local player = self.player

  player:setInvincibilityFrame(300)
  local slow = Actions.down("focus")
  local bomb = { slow = slow, targetX = player.x, targetY = player.y, done = false }

  task.spawn(self.shake, self, bomb)
  task.spawn(self.effect, self, bomb, 0)
  task.spawn(self.effect, self, bomb, 1)

  for _ = 1, DURATION do
    -- The enemy the narrow bomb sits on (or the player when there is none)
    local tx, ty = player.x, player.y
    local ex, ey = Stage.nearestEnemyPosition(tx, ty)
    if ex then
      tx, ty = ex, ey
    end
    bomb.targetX, bomb.targetY = tx, ty
    yield()
  end

  bomb.done = true
  player:endSpell()
end

function RumiaPlayer:shake(bomb)
  while not bomb.done do
    Stage.shake(fround(Stage.rand(-8, 8)), fround(Stage.rand(-8, 8)))
    yield()
  end
  Stage.shake(0, 0)
end

function RumiaPlayer:effect(bomb, number)
  local player = self.player
  local tv = 0
  local angle = 0
  local alpha = 0

  -- Fades in, holds, then fades out once the bomb ends
  local function alphaState()
    for _ = 1, 256 // 3 do
      alpha = alpha + 3
      yield()
    end
    for _ = 1, 90 do yield() end
    while not bomb.done do
      alpha = alpha - 8
      yield()
    end
  end

  task.spawn(alphaState)
  if bomb.slow then task.spawn(self.lineEffects, self, bomb) end

  -- The damage area
  local area = SpellArea.create()
  if area then area.damage = bomb.slow and 5 or 2 end

  local fan = Objects.Primitive2D.new {
    primitiveType = PrimitiveType.TriangleStrip,
    blendMode = BlendMode.AddRgb,
    drawLayer = "player.bomb",
  }
  fan:setTexture(DIR .. "Default_Player_RumiaSpell.png")
  fan.vertexCount = 10

  local reach = bomb.slow and 192 or 512 -- the narrow bomb has a short range
  for i = 0, 4 do
    local a = -45 + i * 90
    fan:setVertexPosition(i * 2, reach * fround(Deg.cos(a)), reach * fround(Deg.sin(a)), 0)
    fan:setVertexPosition(i * 2 + 1, 0, 0, 0)
    fan:setVertexColor(i * 2, 0, 0, 0)
  end

  while not bomb.done do
    tv = tv - 1
    angle = angle + (number == 0 and 1 or -1)
    fan.angleZ = angle

    local cx, cy
    if bomb.slow then
      cx, cy = bomb.targetX, bomb.targetY
    else
      cx, cy = player.x, player.y
    end
    fan.position = vec3(cx, cy, 0)
    if area then area:setCircle(cx, cy, bomb.slow and 81 or 256) end

    local a255 = truncate(clamp(alpha, 0, 255))
    for i = 0, 4 do
      fan:setVertexUVT(i * 2, 16 * i, tv)
      fan:setVertexUVT(i * 2 + 1, 32, 64 + tv)
      fan:setVertexColor(i * 2 + 1, a255, a255, a255)
    end
    yield()
  end

  fan:delete()
  if area then area:delete() end
end

-- concentrationLine x120: streaks that shrink in towards the bomb's centre
function RumiaPlayer:lineEffects(bomb)
  local i = 0
  while i < 120 and not bomb.done do
    task.spawn(self.concentrationLine, self, bomb)
    i = i + 1
    yield()
  end
end

function RumiaPlayer:concentrationLine(bomb)
  local angle = fround(Stage.rand(0, 360))
  local alpha = 0
  local scale = 3

  local line = Objects.Primitive2D.new {
    primitiveType = PrimitiveType.TriangleList,
    blendMode = BlendMode.AddRgb,
    drawLayer = "player.bomb",
    angleZ = angle,
  }
  line:setTexture(DIR .. "Default_Player_RumiaSpell.png")
  line.vertexCount = 3
  line:setVertexPosition(0, 0, 10, 0)
  line:setVertexPosition(1, -10, 50, 0)
  line:setVertexPosition(2, 10, 50, 0)
  line:setVertexUVT(0, 10, 10)
  line:setVertexUVT(1, 0, 50)
  line:setVertexUVT(2, 20, 50)
  line:setVertexColor(1, 0, 0, 0)
  line:setVertexColor(2, 0, 0, 0)

  for _ = 1, 60 do
    scale = scale - 3 / 60
    alpha = alpha + 5
    local v = truncate(clamp(alpha, 0, 255))
    line:setVertexColor(0, v, 0, v)
    line.scale = vec3(scale, scale * 3, 1)
    line.position = vec3(bomb.targetX, bomb.targetY, 0)
    yield()
  end
  line:delete()
end

return RumiaPlayer
