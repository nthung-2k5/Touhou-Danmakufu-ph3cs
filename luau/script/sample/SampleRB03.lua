--@kind stage
--@title SampleRB03
--@text SampleRB03：複数の矩形画像の描画

-- SampleRB03: drawing several rectangles of an image with one object (a sprite list).
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")

return {
  mainLoop = function()
    local list = Objects.SpriteList2D.new { layer = Enums.RenderLayer.World, renderPriority = 0.21 }
    list:setTexture(script.directory() .. "Effect01.png")

    -- The first: (44, 54)-(71, 105) turned 45 degrees, twice as big, at (100, 150)
    list.sourceRect = Types.rectFromLTRB(44, 54, 71, 105)
    list:setDestCenter()
    list.angleZ = 45
    list.scale = Types.vec3(2, 2, 1)
    list.position = Types.vec3(100, 150, 0)
    list:addVertex() -- adds it to what is drawn

    -- The second: (81, 117)-(125, 143), same turn and scale, at (200, 300)
    list.sourceRect = Types.rectFromLTRB(81, 117, 125, 143)
    list:setDestCenter()
    list.position = Types.vec3(200, 300, 0)
    list:addVertex()

    -- The third: (140, 39)-(186, 86) not turned, twice as big, at (300, 200)
    list.sourceRect = Types.rectFromLTRB(140, 39, 186, 86)
    list:setDestCenter()
    list.angleZ = 0
    list.position = Types.vec3(300, 200, 0)
    list:addVertex()

    task.wait(240)

    list:delete()
    Stage.closeStage()
  end,
}
