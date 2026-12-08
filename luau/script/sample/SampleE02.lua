--@kind single
--@title SampleE02
--@text SampleE02：ボス周囲のゆらぎエフェクト
--@background script/default_system/Default_Background_IceMountain.txt

-- SampleE02: a wavering distortion of the background around the boss (render-to-texture + textured meshes).
local Class = require("@std/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/ds")
local Deg = require("@std/deg")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Types = require("@std/types")
local Shot = require("@std/shot")
local Motion = require("@std/motion")
local Shape = require("@std/shape")
local Stage = require("@std/stage")
local RenderTexture = require("@std/rendertexture")
local IceMountain = require("@std/icemountain")

local SampleE02 = Class.define(SampleBoss)
SampleE02.restY = 120

-- 24 shots, 15 degrees apart
local RING = Shape.ring{ n = 24 }
-- speed 5 slowing down by 0.10 per frame, never below 1; 60 frames after firing: speed 3 straight at the player
local TURN_TO_PLAYER = Motion.accel{ speed = 5, accel = -0.10, max = 1 }
  :after(60, Motion.change{ speed = 3, angle = 0, accel = 0, max = 3, spin = 0, aim = true })

function SampleE02.new() return setmetatable({ frame = 0 }, SampleE02) end

function SampleE02:initialize()
  SampleBoss.initialize(self)
  task.spawn(self.waveCircle, self)
end

function SampleE02:attack(ex, ey)
  if self.frame == 90 then
    -- Wander to a random spot
    self.boss:moveTo(Stage.rand(192 - 100, 192 + 100), Stage.rand(50, 200), 60)
  end

  if self.frame == 180 then
    Shot.fire(ex, ey, { style = DS.RICE_S_BLUE, delay = 30, shape = RING, motion = TURN_TO_PLAYER })
    self.frame = 0
  end
  self.frame = self.frame + 1
end

local function addRect(list, left, top, right, bottom)
  local rect = Types.rectFromLTRB(left, top, right, bottom)
  list.sourceRect = rect
  list.destRect = rect
  list:addVertex()
end

-- TWaveCircle
function SampleE02:waveCircle()
  local renderTexture = RenderTexture.reserved(0)

  local baseEffectRadius = 144 -- the effect's usual radius
  local outerFluct = 16 -- how far the radius swings
  local circleVertexCount = 16 -- corners of the circle
  local innerCircleCount = 4 -- rings inside the circle

  -- The background band, which the effect is applied to
  local bandMin = IceMountain.BAND_MIN
  local bandMax = IceMountain.BAND_MAX

  -- Only the background is distorted and it is redrawn by the effect meshes, so the normal drawing of the band is off
  RenderTexture.setRenderPrioritiesVisible(Enums.RenderLayer.World, bandMin, bandMax, false)

  local playfield = Stage.frame()
  local frameLeft = playfield.x
  local frameTop = playfield.y
  local frameRight = frameLeft + playfield.width
  local frameBottom = frameTop + playfield.height

  -- Round shadow (inside the band, so it is part of what gets distorted)
  local shadow = Objects.Sprite2D.new { layer = Enums.RenderLayer.World, renderPriority = (bandMax - 3) / 100 }
  shadow:setTexture(script.directory() .. "Effect02.png")
  shadow.blendMode = Enums.BlendMode.Multiply
  shadow.sourceRect = Types.rectFromLTRB(1, 1, 255, 255)
  shadow:setDestCenter()
  shadow.scale = Types.vec3(1.2, 1.2, 0)

  -- Meshes drawn just above the band: the wavering inside of the circle, the area from the circle to the enclosing rectangle, and the
  -- four rectangles outside of that
  local effectLayer = 0.09

  local innerCircle = Objects.Primitive2D.new { layer = Enums.RenderLayer.World, renderPriority = effectLayer }
  innerCircle:setTexture(renderTexture)
  innerCircle.primitiveType = Enums.PrimitiveType.TriangleList
  innerCircle.vertexCount = 6 * circleVertexCount * innerCircleCount
  innerCircle.position = Types.vec3(-frameLeft, -frameTop, 0)

  local outerCircle = Objects.Primitive2D.new { layer = Enums.RenderLayer.World, renderPriority = effectLayer }
  outerCircle:setTexture(renderTexture)
  outerCircle.primitiveType = Enums.PrimitiveType.TriangleList
  outerCircle.vertexCount = 3 * circleVertexCount
  outerCircle.position = Types.vec3(-frameLeft, -frameTop, 0)

  local outerRects = Objects.SpriteList2D.new { layer = Enums.RenderLayer.World, renderPriority = effectLayer }
  outerRects:setTexture(renderTexture)

  local boss = self.boss
  local frame = 0
  while boss.life > 0 do
    local effectRadius = baseEffectRadius + outerFluct * Deg.sin(frame * 4)

    local enemyX = boss.x
    local enemyY = boss.y
    local circleLeft = enemyX - effectRadius + frameLeft
    local circleRight = enemyX + effectRadius + frameLeft
    local circleTop = enemyY - effectRadius + frameTop
    local circleBottom = enemyY + effectRadius + frameTop

    -- The background into the texture
    RenderTexture.render(renderTexture, Enums.RenderLayer.World, bandMin, bandMax, true)

    shadow.position = Types.vec3(enemyX, enemyY, 0)

    -- Inside of the circle: each of the rings is a ring of quads; texture coordinates and positions drift against each other, which is
    -- what makes the waver
    local leftBias = enemyX + frameLeft
    local topBias = enemyY + frameTop
    for i = 0, circleVertexCount - 1 do
      local xyOldRadius = 0
      for ring = 0, innerCircleCount - 1 do
        local vertexIndex = (i * innerCircleCount + ring) * 6
        local angle1 = i * (360 / circleVertexCount)
        local angle2 = (i + 1) * (360 / circleVertexCount)

        -- Texture coordinates
        local uvRadius1 = ring * effectRadius / innerCircleCount
        local uvRadius2 = (ring + 1) * effectRadius / innerCircleCount

        -- Positions
        local xyRadius1t = ring * effectRadius / innerCircleCount
        local xyRadius2t = (ring + 1) * effectRadius / innerCircleCount
        local xyRadius1 = xyOldRadius
        local xyBias = (xyRadius2t - xyRadius1t) / 2
          + (xyRadius2t - xyRadius1t) * Deg.sin(frame * 16 + ring * 360 / innerCircleCount) / 4
        local xyRadius2 = xyRadius2t + xyBias / ((innerCircleCount - ring + 1) / 2)

        xyOldRadius = xyRadius2
        if ring == innerCircleCount - 1 then xyRadius2 = uvRadius2 end -- the outermost ring meets the outside exactly

        local c1, s1 = Deg.cos(angle1), Deg.sin(angle1)
        local c2, s2 = Deg.cos(angle2), Deg.sin(angle2)

        innerCircle:setVertexPosition(vertexIndex, leftBias + xyRadius1 * c1, topBias + xyRadius1 * s1, 0)
        innerCircle:setVertexPosition(vertexIndex + 1, leftBias + xyRadius2 * c1, topBias + xyRadius2 * s1, 0)
        innerCircle:setVertexPosition(vertexIndex + 2, leftBias + xyRadius1 * c2, topBias + xyRadius1 * s2, 0)

        innerCircle:setVertexPosition(vertexIndex + 3, leftBias + xyRadius1 * c2, topBias + xyRadius1 * s2, 0)
        innerCircle:setVertexPosition(vertexIndex + 4, leftBias + xyRadius2 * c1, topBias + xyRadius2 * s1, 0)
        innerCircle:setVertexPosition(vertexIndex + 5, leftBias + xyRadius2 * c2, topBias + xyRadius2 * s2, 0)

        innerCircle:setVertexUVT(vertexIndex, leftBias + uvRadius1 * c1, topBias + uvRadius1 * s1)
        innerCircle:setVertexUVT(vertexIndex + 1, leftBias + uvRadius2 * c1, topBias + uvRadius2 * s1)
        innerCircle:setVertexUVT(vertexIndex + 2, leftBias + uvRadius1 * c2, topBias + uvRadius1 * s2)

        innerCircle:setVertexUVT(vertexIndex + 3, leftBias + uvRadius1 * c2, topBias + uvRadius1 * s2)
        innerCircle:setVertexUVT(vertexIndex + 4, leftBias + uvRadius2 * c1, topBias + uvRadius2 * s1)
        innerCircle:setVertexUVT(vertexIndex + 5, leftBias + uvRadius2 * c2, topBias + uvRadius2 * s2)
      end
    end

    -- Between the circle and the rectangle around it: a triangle from each edge of the circle to the rectangle's corner
    for i = 0, circleVertexCount - 1 do
      local angle1 = i * (360 / circleVertexCount)
      local angle2 = (i + 1) * (360 / circleVertexCount)

      local rectX, rectY
      if angle1 < 90 then
        rectX, rectY = circleRight, circleBottom
      elseif angle1 < 180 then
        rectX, rectY = circleLeft, circleBottom
      elseif angle1 < 270 then
        rectX, rectY = circleLeft, circleTop
      else
        rectX, rectY = circleRight, circleTop
      end

      local x1 = enemyX + effectRadius * Deg.cos(angle1) + frameLeft
      local y1 = enemyY + effectRadius * Deg.sin(angle1) + frameTop
      local x2 = enemyX + effectRadius * Deg.cos(angle2) + frameLeft
      local y2 = enemyY + effectRadius * Deg.sin(angle2) + frameTop

      local vertexIndex = i * 3
      outerCircle:setVertexPosition(vertexIndex, x1, y1, 0)
      outerCircle:setVertexPosition(vertexIndex + 1, rectX, rectY, 0)
      outerCircle:setVertexPosition(vertexIndex + 2, x2, y2, 0)

      outerCircle:setVertexUVT(vertexIndex, x1, y1)
      outerCircle:setVertexUVT(vertexIndex + 1, rectX, rectY)
      outerCircle:setVertexUVT(vertexIndex + 2, x2, y2)
    end

    -- Outside of that rectangle: the four plain pieces of the playfield (above, left, right, below). The sprites sit at the frame's
    -- origin (their rectangles are in screen coordinates).
    outerRects:clearVertexCount()
    outerRects.position = Types.vec3(-frameLeft, -frameTop, 0)
    addRect(outerRects, frameLeft, frameTop, frameRight, circleTop + 1)
    addRect(outerRects, frameLeft, circleTop, circleLeft + 1, circleBottom)
    addRect(outerRects, circleRight, circleTop, frameRight, circleBottom)
    addRect(outerRects, frameLeft, circleBottom, frameRight, frameBottom)

    frame = frame + 1
    yield()
  end

  innerCircle:delete()
  outerCircle:delete()
  outerRects:delete()
  shadow:delete()
  RenderTexture.clearHiddenRenderPriorities()
end

return SampleE02
