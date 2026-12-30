--!strict
local Enemy = require("@std/game/enemy")
local Player = require("@std/game/player")
local Enums = require("@std/core/enums")
local Collider = require("@std/game/collider")

return {
  mainLoop = function()
    local boss = Enemy.create(true)
    boss.life = 300
    boss:collider { both = Collider.circle(24) }
    boss:moveTo(192, 90, 60, Enums.LerpType.Smooth)
    local player = Player.current()
    if player then print(player.x, player.state) end
    local left, top, right, bottom = native.Stg_GetStgFrame()
    print(left + right, top + bottom)
    task.wait(30)
    yield()
  end,
}
