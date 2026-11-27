--@kind stage
--@title SampleRC02
--@text SampleRC02: Particle Rendering (Custom Shader)

-- SampleRC02: a particle list drawn with a shader of its own (SampleRC02.glsl), which fades each particle by the third number the
-- script gives it (`extra`): here how far down the playfield it is.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")

local vec3 = Types.vec3

-- Interpolate_Smooth(0, 1, t)
local function smooth(t) return t * t * (3 - 2 * t) end

return {
  mainLoop = function()
    local dir = script.directory()
    local list = Objects.ParticleList2D.new { layer = Enums.RenderLayer.World, renderPriority = 0.21, blendMode = Enums.BlendMode.AddArgb }
    list:setTexture(dir .. "Effect01.png")

    list.sourceRect = Types.rectFromLTRB(140, 39, 186, 86)
    list.destRect = Types.rect(-46 / 2, -47 / 2, 46, 47) -- centred
    list:setShader(dir .. "SampleRC02.glsl")

    local function createParticle()
      local x = Stage.rand(0, 384)
      local y = Stage.rand(0, 448)
      local xSpeed = Stage.rand(-1, 1)
      local ySpeed = Stage.rand(-1, 1)
      local zAngle = Stage.rand(0, 360)
      local zAdd = Stage.rand(-5, 5)
      local scale = Stage.rand(0.3, 0.7)

      local function update(mulScale)
        -- Three free numbers per particle go to the shader: anything that is a number
        list:addInstance(vec3(x, y, 1), vec3(scale * mulScale, scale * mulScale, 1), vec3(0, 0, zAngle), nil, nil, vec3(y / 448, 0, 0))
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
