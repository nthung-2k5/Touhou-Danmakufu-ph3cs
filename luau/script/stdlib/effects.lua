-- Port of script/default_system/Default_Effect.txt: the effects stage scripts commonly use.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")

local Effects = {}

local DEFAULT_SYSTEM = "script/default_system/"

-- TExplosionA: a white flash that grows and fades at (x, y). `dAlpha` is how much brightness is lost per frame (of 255), `dScale`
-- how much it grows per frame. Run it as a task:  task.spawn(Effects.explosionA, x, y, 10, 0.6)
function Effects.explosionA(x, y, dAlpha, dScale)
  local sprite = Objects.Sprite2D.new { sourceRect = Types.rectFromLTRB(1, 1, 63, 63) }
  sprite:setTexture(DEFAULT_SYSTEM .. "img/Default_Effect.png")
  sprite.layer = Enums.RenderLayer.World
  sprite.renderPriority = 0.65 -- the original: priority 0.65
  sprite.blendMode = Enums.BlendMode.AddRgb
  sprite.destRect = Types.rect(-31, -31, 62, 62)
  sprite.position = Types.vec3(x, y, 0)

  local scale = 0
  local alpha = 255
  while alpha > 0 do
    local c = Types.clamp(alpha, 0, 255)
    c = Types.truncate(c) -- a colour channel is a byte
    sprite.color = Types.rgb(c, c, c)
    sprite.scale = Types.vec3(scale, scale, 1)

    scale = scale + dScale
    alpha = alpha - dAlpha
    yield()
  end
  sprite:delete()
end

return Effects
