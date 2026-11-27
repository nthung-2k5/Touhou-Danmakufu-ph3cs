-- The spell card's magic circle (script/default_system/Default_System_MagicCircle.txt): a rotating ring of runes around the boss that
-- shrinks with the timer; on a capture it drifts to the player and fades out. The stage framework starts `watch` as a task, and it
-- gives every spell card a boss scene begins its circle.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Deg = require("@std/deg")
local Objects = require("@std/objects")
local Player = require("@std/player")
local Sound = require("@std/sound")
local BossScene = require("@std/bossscene").BossScene

local MagicCircle = {}

local DIR = "script/default_system/"
local VERTEX_COUNT = 64 -- odd vertices: the outer edge, even: the inner edge
local MAX_RADIUS = 256 * 1.2

local FAILED = 1
local SUCCESS = 2

local vec3, rgb, truncate = Types.vec3, Types.rgb, Types.truncate

-- MagicCircle task
local function circle(scene)
  local typeEnd = 0
  local function onGained() typeEnd = SUCCESS end
  local function onStepEnded()
    if typeEnd == 0 then typeEnd = FAILED end -- the spell card was not captured
  end
  scene:connect("spellGained", onGained)
  scene:connect("stepEnded", onStepEnded)

  local radius = {}
  for i = 1, VERTEX_COUNT do radius[i] = 0 end

  local obj = Objects.Primitive2D.new {
    primitiveType = Enums.PrimitiveType.TriangleStrip,
    blendMode = Enums.BlendMode.AddRgb,
    layer = Enums.RenderLayer.World,
    renderPriority = 0.3, -- the original: priority 0.3
  }
  obj:setTexture(DIR .. "img/Default_MagicCircle.png")
  obj.vertexCount = VERTEX_COUNT
  for i = 0, VERTEX_COUNT // 2 - 1 do
    local left = i * 128
    obj:setVertexUVT(i * 2, left, 0)
    obj:setVertexUVT(i * 2 + 1, left, 64)
  end

  local timerOrg = math.max(scene:originalTimerFrames(), 1)
  local lastSpell = scene:isLastSpell()

  local cx, cy = 0, 0
  local alpha = 0
  local frame = 0
  local angleRender = 0

  local function updateVertex()
    if lastSpell then
      obj.color = rgb(truncate(255 * alpha), truncate(192 * alpha), truncate(192 * alpha))
    else
      obj.color = rgb(truncate(192 * alpha), truncate(192 * alpha), truncate(255 * alpha))
    end
    obj.position = vec3(cx, cy, 0)
    obj.angleZ = angleRender
  end

  local function setVertices()
    for i = 0, VERTEX_COUNT // 2 - 1 do
      local index = i * 2
      local angle = 360 / (VERTEX_COUNT // 2 - 1) * i
      local c, s = Deg.cos(angle), Deg.sin(angle)
      obj:setVertexPosition(index, radius[index + 1] * c, radius[index + 1] * s, 0)
      obj:setVertexPosition(index + 1, radius[index + 2] * c, radius[index + 2] * s, 0)
    end
  end

  Sound.playSe(DIR .. "se/seUseSpellCard.wav")

  while typeEnd == 0 do
    local boss = scene:primaryBoss()
    if boss then
      cx = boss.x
      cy = boss.y
    end

    alpha = math.min(alpha + 1 / 120, 1)
    angleRender = angleRender + 360 / VERTEX_COUNT / 4

    local rRate = scene:timerFrames() / timerOrg
    local miss = scene:shootdownCount() > 0 or scene:bombCount() > 0

    for i = 0, VERTEX_COUNT // 2 - 1 do
      local index = i * 2
      local angle = 360 / (VERTEX_COUNT // 2 - 1) * i
      local c, s = Deg.cos(angle), Deg.sin(angle)
      obj:setVertexPosition(index, radius[index + 1] * c, radius[index + 1] * s, 0)
      obj:setVertexPosition(index + 1, radius[index + 2] * c, radius[index + 2] * s, 0)

      -- The circle grows: the outer edge at once, the inner edge a little later
      radius[index + 1] = radius[index + 1] + (MAX_RADIUS * rRate - radius[index + 1]) / 16
      if frame > 45 then
        local rRateIn = rRate - (miss and 0.04 or 0.08)
        if rRateIn < 0 then rRateIn = 0 end
        radius[index + 2] = radius[index + 2] + (MAX_RADIUS * rRateIn - radius[index + 2]) / 64
      end
    end

    updateVertex()
    frame = frame + 1
    yield()
  end

  scene:disconnect("spellGained", onGained)
  scene:disconnect("stepEnded", onStepEnded)

  if typeEnd == FAILED then
    obj:delete()
    return
  end

  -- Captured: the circle swings over to the player and dissolves
  Sound.playSe(DIR .. "se/seGetSpellCardBonus.wav")

  local rate = 1
  frame = 0
  alpha = 1
  local player = Player.current()
  for _ = 1, 105 do
    angleRender = angleRender + 360 / VERTEX_COUNT / 4
    cx = cx + (player.x - cx) / 16
    cy = cy + (player.y - cy) / 16
    if frame >= 45 then alpha = math.max(alpha - 1 / 45, 0) end

    setVertices()

    for i = 0, VERTEX_COUNT // 2 - 1 do
      local index = i * 2
      local angle = 360 / (VERTEX_COUNT // 2 - 1) * i

      local drOut, drIn
      if frame <= 45 then
        drOut = (MAX_RADIUS - radius[index + 1]) / 8
        drIn = (MAX_RADIUS * 0.92 - radius[index + 2]) / 8
      else
        cx = player.x
        cy = player.y

        rate = rate - 1 / 60
        local rateOut = rate * Deg.sin(angle % 60)
        drOut = (MAX_RADIUS * rateOut - radius[index + 1]) / 16

        local rateIn = math.max(rate * Deg.sin(angle % 60) - 0.08, 0)
        drIn = (MAX_RADIUS * rateIn - radius[index + 2]) / 16
      end
      radius[index + 1] = radius[index + 1] + drOut
      radius[index + 2] = radius[index + 2] + drIn
    end

    updateVertex()
    frame = frame + 1
    yield()
  end

  obj:delete()
end

-- Waits for spell cards to begin and gives each one its circle. Run it as a task of the stage framework.
function MagicCircle.watch()
  local subscribed = nil
  local pending = false

  while true do
    local scene = BossScene.current
    if scene ~= subscribed then
      subscribed = scene
      if scene then scene:connect("spellStarted", function() pending = true end) end
    end

    if pending and scene then
      pending = false
      task.spawn(circle, scene)
    end

    yield()
  end
end

return MagicCircle
