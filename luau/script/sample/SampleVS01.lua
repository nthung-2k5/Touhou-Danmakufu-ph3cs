--@kind stage
--@title SampleVS01
--@text SampleVS01: Basic Vertex Shaders

-- SampleVS01: a shader on a 2D primitive - a fan of 5000 triangles with a texture that the shader scrolls by a number the script gives it
-- (the uniform `frame_`), instead of the script moving the texture coordinates of every vertex each frame.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Deg = require("@std/deg")
local Shader = require("@std/shader")

return {
  mainLoop = function()
    local shader = Shader.load(script.directory() .. "SampleVS01.glsl")

    local fan = Objects.Primitive2D.new { layer = Enums.RenderLayer.World, renderPriority = 0.23 }
    fan.primitiveType = Enums.PrimitiveType.TriangleStrip
    fan:setTexture("script/default_system/img/Default_Background_IceMountain_Spell01.png")

    -- Please do not actually use 10000 vertices
    local count = 5000
    fan.vertexCount = count * 2
    fan.position = Types.vec3(192, 224, 1)

    for i = 0, count - 1 do
      local angle = 360 / (count - 1) * i
      local v = 1 / (count - 1) * i
      fan:setVertexPosition(i * 2, 0, 0, 1)
      fan:setVertexPosition(i * 2 + 1, 240 * Deg.cos(angle), 240 * Deg.sin(angle), 1)
      fan:setVertexUV(i * 2, 0, v)
      fan:setVertexUV(i * 2 + 1, 1, v)
    end

    fan:setShader(shader.path)

    local t = 0
    while true do
      shader:setFloat("frame_", t)
      t = (t + 0.006) % 1
      yield()
    end
  end,
}
