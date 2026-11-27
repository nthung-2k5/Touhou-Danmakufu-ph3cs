--@kind plural
--@title Exルーミアスクリプト連続再生
--@text Exルーミアスペルカード
--@image ./ExRumia(星符「ミッドナイトレヴァリエ」).jpg
--@background script/default_system/Default_Background_IceMountain.txt

-- ExRumia_Plural: the normal attack and the spell card played one after the other in a single boss scene.
local BossScene = require("@std/bossscene").BossScene
local ExRumia01 = require("./ExRumia01")
local ExRumiaSpell01 = require("./ExRumiaSpell01")

local Plural = {}

function Plural:initialize()
  -- Usually one boss scene is enough; its steps play in order
  self.scene = BossScene.new()
  self.scene:add(0, ExRumia01.new())
  self.scene:add(0, ExRumiaSpell01.new())
  task.spawn(self.scene.run, self.scene)
end

function Plural:mainLoop()
  -- The script ends by itself once the scene (and its last step's tasks) is done
  while not self.scene.isDeleted do yield() end
end

return Plural
