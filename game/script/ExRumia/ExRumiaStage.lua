--@kind stage
--@title EXルーミアテストステージ
--@text EXルーミアテストステージ
--@image ./ExRumia(星符「ミッドナイトレヴァリエ」).jpg
--@background script/default_system/Default_Background_IceMountain.txt
--@hidden true

-- ExRumia_Stage: plays the boss fight as a scene of the stage and ends the stage a few seconds after it is over.
local Enums = require("@std/core/enums")
local Scene = require("@std/core/scene")
local Stage = require("@std/game/stage")
local Player = require("@std/game/player")
local Plural = require("./ExRumiaPlural")

return {
  mainLoop = function()
    -- The boss
    task.wait(60) -- (the original waited a second for the script to compile)
    local fight = Scene.start(Plural.fight)

    -- Wait for the fight to end (or for the player to run out of lives: the boss then carries on until the stage closes)
    while not fight:isDone() and Player.current().state ~= Enums.PlayerState.End do yield() end

    -- ... a real stage would go on with more enemies and bosses here ...
    task.wait(240)

    Stage.closeStage()
  end,
}
