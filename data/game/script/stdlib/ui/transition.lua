-- Scene transitions (the old RenderSceneToTransitionTexture + a fading picture): the picture on screen when the transition is
-- started is kept and drawn over whatever comes next, fading away.
--
--   Transition.fade()   -- from a task: call it right before starting the next scene, in the same frame
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")
local Objects = require("@std/draw/objects")

local Transition = {}

-- The name the engine keeps the picture under (GetTransitionRenderTargetName)
Transition.TEXTURE = "__SCENE_TRANSITION__"

-- Keeps the picture that is on screen now. It is the last frame drawn: whatever is made before the next frame is not in it.
function Transition.capture() native.Dnh_Graphics_CaptureTransition() end

-- Captures the last drawn frame and holds it at full opacity in the engine's transition overlay until
-- Transition.release(fadeFrames) is called. Survives stage teardowns so loading/priming the next stage never flashes black.
-- `area` is what it covers: "screen" (the default), or "frame", only the stage frame, so a HUD around it stays live. A picture already
-- held is kept: "screen" then widens it, "frame" does not narrow it.
function Transition.hold(area)
  if area ~= nil and area ~= "screen" and area ~= "frame" then error("a transition covers \"screen\" or \"frame\", not " .. tostring(area), 2) end
  native.Dnh_Graphics_HoldTransition(if area == "frame" then 1 else 0)
end

-- Begins fading a held transition out over `fadeFrames` frames (default 16; <= 0 clears immediately).
function Transition.release(fadeFrames) native.Dnh_Graphics_ReleaseTransition(fadeFrames == nil and 16 or fadeFrames) end

-- Immediately clears any held or fading engine transition overlay.
function Transition.clear() native.Dnh_Graphics_ClearTransition() end

-- Draws a picture that is a copy of what was on screen over the next scenes, reducing its alpha by `step` per frame (default 16: a
-- quarter of a second). Returns at once; the fade runs as a task of the calling script.
function Transition.fade(step)
  step = step or 16
  Transition.capture()

  local image = Objects.Sprite2D.new { drawLayer = "transition" }
  image:setTexture(Transition.TEXTURE)
  image.sourceRect = Types.rect(0, 0, 640, 480)
  image.destRect = Types.rect(0, 0, 640, 480)

  task.spawn(function()
    local alpha = 255
    while alpha > 0 do
      image.alpha = alpha
      alpha = alpha - step
      yield()
    end
    image:delete()
  end)
end

return Transition
