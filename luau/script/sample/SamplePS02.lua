--@kind stage
--@title SamplePS02
--@text SamplePS02：ピクセルシェーダ：マスク
--@background script/default_system/Default_Background_IceMountain.txt

-- SamplePS02: a pixel shader with a second texture: the shots, the player and the boss (the old render priorities 30-100) are drawn
-- as if through a mask image - they show only where the mask is bright. The background (below 30) is drawn as it is.
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")
local RenderTexture = require("@std/rendertexture")
local Shader = require("@std/shader")

return {
  mainLoop = function()
    local dir = script.directory()
    local shader = Shader.load(dir .. "SamplePS02.glsl")
    shader:setTexture("textureMask_", dir .. "SamplePS02_Mask.png") -- the mask image, the size of the screen

    local texture = RenderTexture.reserved(0)
    RenderTexture.setRenderPrioritiesVisible(Enums.RenderLayer.World, 30, 100, false)

    local playfield = Stage.frame()
    local picture = Objects.Sprite2D.new { layer = Enums.RenderLayer.Stage, renderPriority = 0.05 }
    picture:setTexture(texture)
    picture.sourceRect = playfield
    picture.destRect = playfield
    picture:setShader(shader.path)

    while true do
      RenderTexture.render(texture, Enums.RenderLayer.World, 30, 100, true)
      yield()
    end
  end,
}
