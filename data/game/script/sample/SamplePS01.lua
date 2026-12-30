--@kind stage
--@title SamplePS01
--@text SamplePS01：ピクセルシェーダ：モノトーン
--@background script/default_system/Default_Background_IceMountain.txt

-- SamplePS01: a pixel shader on everything of the playfield: the picture goes monotone for three seconds and back. The original put a
-- shader on a range of render priorities (SetShaderI); here the frame's draw layers are drawn into a texture (RenderTexture) and a sprite shows the
-- texture - with the shader on and off.
local Layers = require("@std/draw/layers")
local Objects = require("@std/draw/objects")
local Stage = require("@std/game/stage")
local RenderTexture = require("@std/draw/rendertexture")
local Shader = require("@std/draw/shader")

return {
  mainLoop = function()
    local shader = Shader.load(script.directory() .. "SamplePS01.glsl")
    local texture = RenderTexture.reserved(0)

    -- Everything of the world layer (the old priorities 0-100) is shown by the sprite below, not drawn as it is
    RenderTexture.setVisible({ space = "frame" }, false)

    local playfield = Stage.frame()
    Layers.define("sample.picture", { above = "overlay" }) -- a copy of the frame, shown over the game
    local picture = Objects.Sprite2D.new { drawLayer = "sample.picture" }
    picture:setTexture(texture)
    picture.sourceRect = playfield
    picture.destRect = playfield

    local frame = 0
    while true do
      RenderTexture.render(texture, { space = "frame" }, true)

      -- Three seconds with the shader, three without
      if frame % 360 == 0 then
        picture:setShader(shader.path)
      elseif frame % 360 == 180 then
        picture:resetShader()
      end

      frame = frame + 1
      yield()
    end
  end,
}
