--@kind single
--@title SampleE01
--@text SampleE01：モーションブラー
--@background script/default_system/Default_Background_IceMountain.txt

-- SampleE01: the SampleA03 ring attack with a motion blur over the whole playfield (render-to-texture).
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Layers = require("@std/draw/layers")
local Objects = require("@std/draw/objects")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Stage = require("@std/game/stage")
local RenderTexture = require("@std/draw/rendertexture")

local SampleE01 = Class.define(SampleBoss)
SampleE01.restY = 120

-- 24 shots, 15 degrees apart
local RING = Shape.ring{ n = 24 }
-- speed 5 slowing down by 0.10 per frame, never below 1; 60 frames after firing: speed 3 straight at the player
local TURN_TO_PLAYER = Motion.accel{ speed = 5, accel = -0.10, max = 1 }
  :after(60, Motion.change{ speed = 3, angle = 0, accel = 0, max = 3, spin = 0, aim = true })

function SampleE01.new() return setmetatable({ frame = 0 }, SampleE01) end

function SampleE01:initialize()
  SampleBoss.initialize(self)
  task.spawn(self.motionBlur, self)
end

function SampleE01:attack(ex, ey)
  if self.frame == 180 then
    Shot.fire(ex, ey, { style = DS.RICE_S_BLUE, delay = 30, shape = RING, motion = TURN_TO_PLAYER })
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
  RenderTexture.setVisible({ space = "frame" }, false)

  -- Shows the current frame
  Layers.define("sample.picture", { above = "overlay" }) -- a copy of the frame, shown over the game
  local currentFrame = Objects.Sprite2D.new { drawLayer = "sample.picture" }

  -- The previous frame, drawn into the current one - never drawn directly
  local oldFrame = Objects.Sprite2D.new { alpha = 224, visible = false } -- the alpha is the strength of the blur

  local playfield = Stage.frame()

  local frame = 0
  while self.boss.life > 0 do
    local currentTexture = renderTexture[frame % 2 + 1]

    -- The whole playfield into the texture
    RenderTexture.render(currentTexture, { space = "frame" }, true)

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
  RenderTexture.showAll()
end

return SampleE01
