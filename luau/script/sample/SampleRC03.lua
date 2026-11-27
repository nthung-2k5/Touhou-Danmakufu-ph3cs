--@kind stage
--@title SampleRC03
--@text SampleRC03: Particle Rendering (Custom Shader, 3D)

-- SampleRC03: a 3D particle list: sprites turning in space, faded into the fog. (The original needed a shader of its own for this; the
-- engine's built-in 3D particle shader does the same, fog included.)
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")
local Fog = require("@std/camera").Fog

local vec3 = Types.vec3

-- Interpolate_Smooth(0, 1, t)
local function smooth(t) return t * t * (3 - 2 * t) end

return {
  mainLoop = function()
    Fog.set(256, 1000, 0, 0, 0)

    local list = Objects.ParticleList3D.new { layer = Enums.RenderLayer.World, renderPriority = 0.21, blendMode = Enums.BlendMode.AddArgb }
    list:setTexture(script.directory() .. "Effect01.png")

    -- The quad every particle is drawn as: (140, 39)-(186, 86) of the image, centred
    list.sourceRect = Types.rectFromLTRB(140, 39, 186, 86)
    list.destRect = Types.rect(-46 / 2, -47 / 2, 46, 47)

    local function createParticle()
      local x, y, z = Stage.rand(-700, 700), Stage.rand(-700, 700), Stage.rand(-700, 700)
      local xSpeed, ySpeed, zSpeed = Stage.rand(-2, 2), Stage.rand(-2, 2), Stage.rand(-2, 2)
      local xAngle, yAngle, zAngle = Stage.rand(0, 360), Stage.rand(0, 360), Stage.rand(0, 360)
      local xAdd, yAdd, zAdd = Stage.rand(-5, 5), Stage.rand(-5, 5), Stage.rand(-5, 5)
      local scale = Stage.rand(0.3, 0.7)

      local function update(mulScale)
        local s = scale * mulScale
        list:addInstance(vec3(x, y, z), vec3(s, s, s), vec3(xAngle, yAngle, zAngle))
        x, y, z = x + xSpeed, y + ySpeed, z + zSpeed
        xAngle, yAngle, zAngle = xAngle + xAdd, yAngle + yAdd, zAngle + zAdd
        yield()
      end

      local timerBegin = math.floor(Stage.rand(10, 30 + 1))
      for i = 0, timerBegin - 1 do update(smooth(i / (timerBegin - 1))) end

      for _ = 1, math.floor(Stage.rand(30, 90)) do update(1) end

      local timerEnd = math.floor(Stage.rand(10, 30 + 1))
      for i = timerEnd - 1, 0, -1 do update(smooth(i / (timerEnd - 1))) end
    end

    while true do
      for _ = 1, 7 do task.spawn(createParticle) end
      yield()
    end
  end,
}
