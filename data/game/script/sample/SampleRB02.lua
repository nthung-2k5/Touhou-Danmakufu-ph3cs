--@kind stage
--@title SampleRB02
--@text SampleRB02：矩形(長方形)画像の回転・拡大

-- SampleRB02: rotating and scaling a rectangle of an image.
local Types = require("@std/core/types")
local Objects = require("@std/draw/objects")
local Stage = require("@std/game/stage")

return {
  mainLoop = function()
    local sprite = Objects.Sprite2D.new { drawLayer = "background" }
    sprite:setTexture(script.directory() .. "Effect01.png")
    sprite.sourceRect = Types.rectFromLTRB(44, 54, 71, 105)

    sprite:setDestCenter() -- the corners around (0, 0)
    sprite.angleZ = 45 -- turned 45 degrees
    sprite.scale = Types.vec3(2, 2, 1) -- twice as big in x and y
    sprite.position = Types.vec3(100, 150, 0) -- moved to (100, 150)

    task.wait(240)

    sprite:delete()
    Stage.closeStage()
  end,
}
