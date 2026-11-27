--@kind stage
--@title EXルーミアテストステージ
--@text EXルーミアテストステージ
--@image ./ExRumia(星符「ミッドナイトレヴァリエ」).jpg
--@background script/default_system/Default_Background_IceMountain.txt

-- ExRumia_Stage: plays the Plural script as a stage and ends it a few seconds after the boss is gone.
local Enums = require("@std/enums")
local Script = require("@std/script")
local Stage = require("@std/stage")
local Player = require("@std/player")

return {
  mainLoop = function()
    -- The boss
    task.wait(60) -- (the original waited a second for the script to compile)
    local plural = Script.start(require("./ExRumiaPlural"))

    -- Wait for the boss scene to end (or for the player to run out of lives)
    while not plural:isClosed() and Player.current().state ~= Enums.PlayerState.End do yield() end

    -- ... a real stage would go on with more enemies and bosses here ...
    task.wait(240)

    Stage.closeStage()
  end,
}
