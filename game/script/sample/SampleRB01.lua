--@kind stage
--@title SampleRB01
--@text SampleRB01：矩形(長方形)画像の描画

-- SampleRB01: drawing a rectangle of an image.
local Types = require("@std/core/types")
local Objects = require("@std/draw/objects")
local Stage = require("@std/game/stage")

return {
  mainLoop = function()
    local sprite = Objects.Sprite2D.new { drawLayer = "background" }
    sprite:setTexture(script.directory() .. "Effect01.png")
    sprite.sourceRect = Types.rectFromLTRB(44, 54, 71, 105) -- the part of the image: (44, 54)-(71, 105)
    sprite.destRect = Types.rectFromLTRB(100, 150, 127, 201) -- where it is drawn: (100, 150)-(127, 201)

    task.wait(240)

    sprite:delete()
    Stage.closeStage()
  end,
}
