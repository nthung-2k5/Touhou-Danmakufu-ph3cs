--@kind single
--@title SamplePS03
--@text SamplePS03：ピクセルシェーダ：ボス周囲のゆらぎエフェクト
--@background script/default_system/Default_Background_IceMountain.txt

-- SamplePS03: a wavering distortion of the background around the boss, made by a pixel shader (SamplePS03.glsl) on a sprite that shows
-- the background drawn into a texture.
local Class = require("@std/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/ds")
local Deg = require("@std/deg")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Types = require("@std/types")
local Shot = require("@std/shot")
local Stage = require("@std/stage")
local Player = require("@std/player")
local RenderTexture = require("@std/rendertexture")
local IceMountain = require("@std/icemountain")
local Shader = require("@std/shader")

local SamplePS03 = Class.define(SampleBoss)
SamplePS03.restY = 120

function SamplePS03.new() return setmetatable({ frame = 0 }, SamplePS03) end

function SamplePS03:initialize()
  self.player = Player.current()
  SampleBoss.initialize(self)
  task.spawn(self.waveCircle, self)
end

function SamplePS03:attack(ex, ey)
  if self.frame == 90 then
    self.boss:moveTo(Stage.rand(192 - 100, 192 + 100), Stage.rand(50, 200), 60)
  end

  if self.frame == 180 then
    for angle = 0, 359, 15 do
      local shot = Shot.createA2(ex, ey, 5, angle, -0.10, 1, DS.RICE_S_BLUE, 30)
      if shot then
        shot:addPatternEx(60, { speed = 3, angle = 0, acceleration = 0, maxSpeed = 3, angularVelocity = 0, relativeTo = self.player })
      end
    end
    self.frame = 0
  end
  self.frame = self.frame + 1
end

function SamplePS03:waveCircle()
  local shader = Shader.load(script.directory() .. "SamplePS03.glsl")
  local texture = RenderTexture.reserved(0)

  local baseEffectRadius = 128 -- the effect's usual radius
  local outerFluct = 16 -- how far the radius swings

  -- Only the background is distorted, and the sprite shows it, so the normal drawing of its band is off
  local bandMin, bandMax = IceMountain.BAND_MIN, IceMountain.BAND_MAX
  RenderTexture.setRenderPrioritiesVisible(Enums.RenderLayer.World, bandMin, bandMax, false)

  local playfield = Stage.frame()
  local frameLeft, frameTop = playfield.x, playfield.y

  -- The sprite that shows the background through the shader, over the whole playfield
  local wave = Objects.Sprite2D.new { layer = Enums.RenderLayer.World, renderPriority = (bandMax + 1) / 100 }
  wave:setTexture(texture)
  wave.sourceRect = playfield
  wave.destRect = Types.rect(0, 0, playfield.width, playfield.height)
  wave:setShader(shader.path)

  local boss = self.boss
  local frame = 0
  while boss.life > 0 do
    local effectRadius = baseEffectRadius + outerFluct * Deg.sin(frame * 4)

    -- The background (the band) into the texture
    RenderTexture.render(texture, Enums.RenderLayer.World, bandMin, bandMax, true)

    shader:setFloat("frame_", frame)
    shader:setFloat("enemyX_", boss.x + frameLeft)
    shader:setFloat("enemyY_", boss.y + frameTop)
    shader:setFloat("waveRadius_", effectRadius)

    frame = frame + 1
    yield()
  end

  wave:delete()
  RenderTexture.clearHiddenRenderPriorities()
end

return SamplePS03
