--@kind plural
--@title Exルーミアスクリプト連続再生
--@text Exルーミアスペルカード
--@image ./ExRumia(星符「ミッドナイトレヴァリエ」).jpg
--@background script/default_system/Default_Background_IceMountain.txt

-- ExRumia_Plural: the normal attack and the spell card played one after the other in a single boss fight. The stage plays it as a
-- scene of its own (Scene.start(Plural.fight)); played on its own, as a plural script, the fight is its main loop.
local BossScene = require("@std/game/bossscene").BossScene
local ExRumia01 = require("./ExRumia01")
local ExRumiaSpell01 = require("./ExRumiaSpell01")

local Plural = {}

-- The fight: returns how each step ended (see BossScene.fight).
function Plural.fight()
  return BossScene.fight { ExRumia01.new(), ExRumiaSpell01.new() }
end

function Plural:mainLoop() Plural.fight() end

return Plural
