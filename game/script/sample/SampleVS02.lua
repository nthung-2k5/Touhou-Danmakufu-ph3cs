--@kind single
--@title SampleVS02
--@text SampleVS02: Vertex Shader-Based Distortion Effect
--@background script/default_system/Default_Background_IceMountain.txt

-- SampleVS02: a distortion of the background around the boss by a vertex shader (SampleVS02.glsl): a ring of triangles over the boss,
-- which shows the background drawn into a texture, bulged and waved by the shader. The script only hands the shader numbers each frame.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local Deg = require("@std/math/deg")
local Enums = require("@std/core/enums")
local Layers = require("@std/draw/layers")
local Objects = require("@std/draw/objects")
local Stage = require("@std/game/stage")
local RenderTexture = require("@std/draw/rendertexture")
local IceMountain = require("@std/draw/icemountain")
local Shader = require("@std/draw/shader")

local SampleVS02 = Class.define(SampleBoss)
SampleVS02.restY = 180
SampleVS02.closeDelay = 60 -- the ring shrinks away after the boss

function SampleVS02.new() return setmetatable({ frame = 0 }, SampleVS02) end

function SampleVS02:initialize()
  SampleBoss.initialize(self)
  task.spawn(self.waveCircle, self)
end

function SampleVS02:attack()
  if self.frame == 120 then
    self.boss:moveTo(Stage.rand(192 - 80, 192 + 80), Stage.rand(100, 230), 40)
    self.frame = 0
  end
  self.frame = self.frame + 1
end

-- TWaveCircle
function SampleVS02:waveCircle()
  task.wait(60)

  local shader = Shader.load(script.directory() .. "SampleVS02.glsl")
  local texture = RenderTexture.reserved(0)
  local color = { 1, 0.065, 0.065 }

  local countEdge = 32
  local countStrip = 4
  local maxRadius = 128

  local playfield = Stage.frame()
  local frameLeft, frameTop = playfield.x, playfield.y

  -- The ring: strips of triangles between circles, as plain points; the shader shrinks and pushes them
  -- over the part of the band that is drawn into the texture (the mountains and the spell card pictures)
  Layers.define("sample.ring", { above = IceMountain.SPELL_LAYER })
  local wave = Objects.Primitive2D.new { drawLayer = "sample.ring" }
  wave.primitiveType = Enums.PrimitiveType.TriangleList
  wave:setTexture(texture)
  wave.vertexCount = countEdge * countStrip * 6

  local function fillRingVertex(start, rInner, rOuter)
    for i = 0, countEdge - 1 do
      local vi = start + i * 6
      local step = 360 / (countEdge - 1)
      local s1, c1 = Deg.sin(step * i), Deg.cos(step * i)
      local s2, c2 = Deg.sin(step * (i + 1)), Deg.cos(step * (i + 1))
      wave:setVertexPosition(vi + 0, rInner * c1, rInner * s1, 1)
      wave:setVertexPosition(vi + 1, rOuter * c1, rOuter * s1, 1)
      wave:setVertexPosition(vi + 2, rInner * c2, rInner * s2, 1)
      wave:setVertexPosition(vi + 3, rOuter * c1, rOuter * s1, 1)
      wave:setVertexPosition(vi + 4, rInner * c2, rInner * s2, 1)
      wave:setVertexPosition(vi + 5, rOuter * c2, rOuter * s2, 1)
      wave:setVertexUVT(vi + 0, rInner * c1, rInner * s1)
      wave:setVertexUVT(vi + 1, rOuter * c1, rOuter * s1)
      wave:setVertexUVT(vi + 2, rInner * c2, rInner * s2)
      wave:setVertexUVT(vi + 3, rOuter * c1, rOuter * s1)
      wave:setVertexUVT(vi + 4, rInner * c2, rInner * s2)
      wave:setVertexUVT(vi + 5, rOuter * c2, rOuter * s2)
    end
  end

  for i = 0, countStrip - 1 do
    local stripWidth = maxRadius / (countStrip - 1)
    local rInEdge = stripWidth * i
    fillRingVertex(i * countEdge * 6, rInEdge, rInEdge + stripWidth)
  end

  wave:setShader(shader.path)

  local boss = self.boss
  local ex, ey = boss.x, boss.y
  local nowRadius = 0
  local t = 0

  local function update()
    -- The background (the band) into the texture
    RenderTexture.render(texture, { from = "background", to = IceMountain.SPELL_LAYER }, true)

    shader:setFloat("frame_", t)
    shader:setFloat("waveSine_", 0.8 + Deg.sin(t * 5) * 0.5)
    shader:setFloats("waveRadius_", { nowRadius, maxRadius })
    shader:setFloats("enemyPos_", { ex + frameLeft, ey + frameTop })
    shader:setFloats("framePos_", { frameLeft, frameTop })
    shader:setFloats("waveColor_", color)

    t = t + 1
    yield()
  end

  while not boss.isDeleted do
    ex, ey = boss.x, boss.y

    if nowRadius < maxRadius then nowRadius = maxRadius * Deg.sin((t + 1) / 50 * 90) end

    update()
  end

  -- The boss is down: the ring shrinks away
  local radius = nowRadius
  for i = 0, 29 do
    nowRadius = radius * Deg.sin((i + 1) / 30 * 90)
    update()
  end

  wave:delete()
end

return SampleVS02
