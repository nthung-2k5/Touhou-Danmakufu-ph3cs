--@kind single
--@title SampleE01
--@text SampleE01：モーションブラー
--@background script/default_system/Default_Background_IceMountain.txt

-- SampleE01: the SampleA03 ring attack with a motion blur over the whole playfield (render-to-texture).
local Class = require("@std/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/ds")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Shot = require("@std/shot")
local Stage = require("@std/stage")
local Player = require("@std/player")
local RenderTexture = require("@std/rendertexture")

local SampleE01 = Class.define(SampleBoss)
SampleE01.restY = 120

function SampleE01.new() return setmetatable({ frame = 0 }, SampleE01) end

function SampleE01:initialize()
  self.player = Player.current()
  SampleBoss.initialize(self)
  task.spawn(self.motionBlur, self)
end

function SampleE01:attack(ex, ey)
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

-- TMotionBlur: the playfield is drawn into one of two textures, the previous frame's texture is drawn over it half transparent, and
-- the result is what the player sees.
function SampleE01:motionBlur()
  local renderTexture = { RenderTexture.reserved(0), RenderTexture.reserved(1) }

  -- The playfield itself is replaced by the textured sprite below, so hide the normal drawing (everything in the world layer: the old
  -- priorities 20-79)
  RenderTexture.setRenderPrioritiesVisible(Enums.RenderLayer.World, 0, 99, false)

  -- Shows the current frame
  local currentFrame = Objects.Sprite2D.new { layer = Enums.RenderLayer.Stage, renderPriority = 0.05 }

  -- The previous frame, drawn into the current one - never drawn directly
  local oldFrame = Objects.Sprite2D.new { alpha = 224, visible = false } -- the alpha is the strength of the blur

  local playfield = Stage.frame()

  local frame = 0
  while self.boss.life > 0 do
    local currentTexture = renderTexture[frame % 2 + 1]

    -- The whole playfield into the texture
    RenderTexture.render(currentTexture, Enums.RenderLayer.World, 0, 99, true)

    if frame >= 1 then
      -- Previous frame over it, half transparent (nothing to draw on frame 0)
      oldFrame:setTexture(renderTexture[(frame - 1) % 2 + 1])
      oldFrame.sourceRect = playfield
      oldFrame.destRect = playfield
      RenderTexture.renderObject(currentTexture, oldFrame, false)
    end

    currentFrame:setTexture(currentTexture)
    currentFrame.sourceRect = playfield
    currentFrame.destRect = playfield

    frame = frame + 1
    yield()
  end

  currentFrame:delete()
  oldFrame:delete()
  RenderTexture.clearHiddenRenderPriorities()
end

return SampleE01
