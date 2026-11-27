--@kind stage
--@title SampleVS03
--@text SampleVS03: Basic Vertex Shaders (3D)

-- SampleVS03: the same fan as SampleVS01 in 3D, turning, with the camera and fog of the stage (the shader does the fog itself).
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Deg = require("@std/deg")
local CameraModule = require("@std/camera")
local Shader = require("@std/shader")

return {
  mainLoop = function()
    CameraModule.Camera.set(Types.vec3(0, 0, 0), 800, 35, 0)
    CameraModule.Fog.set(0, 768, 64, 0, 0)

    local shader = Shader.load(script.directory() .. "SampleVS03.glsl")

    local fan = Objects.Primitive3D.new { layer = Enums.RenderLayer.World, renderPriority = 0.22 }
    fan.primitiveType = Enums.PrimitiveType.TriangleStrip
    fan:setTexture("script/default_system/img/Default_Background_IceMountain_Spell01.png")

    local count = 5000
    fan.vertexCount = count * 2
    fan.position = Types.vec3(320, 240, 1)

    for i = 0, count - 1 do
      local angle = 360 / (count - 1) * i
      local v = 1 / (count - 1) * i
      fan:setVertexPosition(i * 2, 0, 0, 1)
      fan:setVertexPosition(i * 2 + 1, 256 * Deg.cos(angle), 256 * Deg.sin(angle), 1)
      fan:setVertexUV(i * 2, 0, v)
      fan:setVertexUV(i * 2 + 1, 1, v)
    end

    fan:setShader(shader.path)

    local t = 0
    while true do
      fan.angleX = -90
      fan.angleZ = t * 70
      shader:setFloat("frame_", t)
      t = t + 0.003
      yield()
    end
  end,
}
