--@kind stage
--@title SamplePS02
--@text SamplePS02：ピクセルシェーダ：マスク
--@background script/default_system/Default_Background_IceMountain.txt

-- SamplePS02: a pixel shader with a second texture: the shots, the player and the boss (the draw layers from "player" up) are
-- drawn as if through a mask image - they show only where the mask is bright. The background is drawn as it is.
local Layers = require("@std/draw/layers")
local Objects = require("@std/draw/objects")
local Stage = require("@std/game/stage")
local RenderTexture = require("@std/draw/rendertexture")
local Shader = require("@std/draw/shader")

return {
  mainLoop = function()
    local dir = script.directory()
    local shader = Shader.load(dir .. "SamplePS02.glsl")
    shader:setTexture("textureMask_", dir .. "SamplePS02_Mask.png") -- the mask image, the size of the screen

    local texture = RenderTexture.reserved(0)
    RenderTexture.setVisible({ from = "player" }, false)

    local playfield = Stage.frame()
    Layers.define("sample.picture", { above = "overlay" }) -- a copy of the frame, shown over the game
    local picture = Objects.Sprite2D.new { drawLayer = "sample.picture" }
    picture:setTexture(texture)
    picture.sourceRect = playfield
    picture.destRect = playfield
    picture:setShader(shader.path)

    while true do
      RenderTexture.render(texture, { from = "player" }, true)
      yield()
    end
  end,
}
