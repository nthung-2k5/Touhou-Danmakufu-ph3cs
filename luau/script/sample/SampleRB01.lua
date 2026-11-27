--@kind stage
--@title SampleRB01
--@text SampleRB01：矩形(長方形)画像の描画

-- SampleRB01: drawing a rectangle of an image.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")

return {
  mainLoop = function()
    local sprite = Objects.Sprite2D.new { layer = Enums.RenderLayer.World, renderPriority = 0.21 }
    sprite:setTexture(script.directory() .. "Effect01.png")
    sprite.sourceRect = Types.rectFromLTRB(44, 54, 71, 105) -- the part of the image: (44, 54)-(71, 105)
    sprite.destRect = Types.rectFromLTRB(100, 150, 127, 201) -- where it is drawn: (100, 150)-(127, 201)

    task.wait(240)

    sprite:delete()
    Stage.closeStage()
  end,
}
