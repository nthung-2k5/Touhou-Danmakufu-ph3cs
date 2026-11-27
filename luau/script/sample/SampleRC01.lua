--@kind stage
--@title SampleRC01
--@text SampleRC01: Particle Rendering

-- SampleRC01: a particle list - one quad drawn hundreds of times in a single call, each with its own position, scale and angle.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")

local vec3 = Types.vec3

-- Interpolate_Smooth(0, 1, t)
local function smooth(t) return t * t * (3 - 2 * t) end

return {
  mainLoop = function()
    local list = Objects.ParticleList2D.new { layer = Enums.RenderLayer.World, renderPriority = 0.21, blendMode = Enums.BlendMode.AddArgb }
    list:setTexture(script.directory() .. "Effect01.png")

    -- The quad every particle is drawn as: (140, 39)-(186, 86) of the image, centred
    list.sourceRect = Types.rectFromLTRB(140, 39, 186, 86)
    list.destRect = Types.rect(-46 / 2, -47 / 2, 46, 47)

    local function createParticle()
      local x = Stage.rand(0, 384)
      local y = Stage.rand(0, 448)
      local xSpeed = Stage.rand(-1, 1)
      local ySpeed = Stage.rand(-1, 1)
      local zAngle = Stage.rand(0, 360)
      local zAdd = Stage.rand(-5, 5)
      local scale = Stage.rand(0.3, 0.7)

      -- Sets up one instance and submits it: the list forgets its instances every frame
      local function update(mulScale)
        list:addInstance(vec3(x, y, 1), vec3(scale * mulScale, scale * mulScale, 1), vec3(0, 0, zAngle))
        x = x + xSpeed
        y = y + ySpeed
        zAngle = zAngle + zAdd
        yield()
      end

      local timerBegin = math.floor(Stage.rand(10, 30 + 1))
      for i = 0, timerBegin - 1 do update(smooth(i / (timerBegin - 1))) end

      for _ = 1, math.floor(Stage.rand(30, 90)) do update(1) end

      local timerEnd = math.floor(Stage.rand(10, 30 + 1))
      for i = timerEnd - 1, 0, -1 do update(smooth(i / (timerEnd - 1))) end
    end

    while true do
      task.spawn(createParticle)
      yield()
    end
  end,
}
