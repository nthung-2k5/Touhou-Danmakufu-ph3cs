-- Scene transitions (the old RenderSceneToTransitionTexture + a fading picture): the picture on screen when the transition is
-- started is kept and drawn over whatever comes next, fading away.
--
--   Transition.fade()   -- from a task: call it right before starting the next scene, in the same frame
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")

local Transition = {}

-- The name the engine keeps the picture under (GetTransitionRenderTargetName)
Transition.TEXTURE = "__SCENE_TRANSITION__"

-- Keeps the picture that is on screen now. It is the last frame drawn: whatever is made before the next frame is not in it.
function Transition.capture() native.Dnh_Graphics_CaptureTransition() end

-- Draws a picture that is a copy of what was on screen over the next scenes, reducing its alpha by `step` per frame (default 16: a
-- quarter of a second). Returns at once; the fade runs as a task of the calling script.
function Transition.fade(step)
  step = step or 16
  Transition.capture()

  local image = Objects.Sprite2D.new { layer = Enums.RenderLayer.Stage, renderPriority = 1 }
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
