--@kind stage
--@title Collision stress
--@text Keeps a fixed number of shots on screen, for tools/collision_bench.ps1

-- What to keep on screen comes from Config.lua beside this file, which the runner writes:
--   bullets  enemy bullets, each turning in a small circle
--   lasers   curved enemy lasers of `nodes` points each
--   erasers  player shots that clear what they touch (the case where both sides of a list are large)
local DS = require("@std/bullets/ds")
local Player = require("@std/game/player")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local Stage = require("@std/game/stage")
local Config = require("./Config")

-- Everything stays: nothing leaves, nothing is cleared, nothing dies of a hit
local function keep(shot)
  shot.autoDelete = false
  shot.spellResist = true
  return shot
end

return {
  mainLoop = function()
    local player = Player.current()
    player:setInvincibilityFrame(1000000)
    player.eraseShotsOnHit = false
    player.forbidSpell = true

    local width, height = Stage.frameWidth(), Stage.frameHeight()
    local function anywhere() return Stage.rand(0, width), Stage.rand(0, height), Stage.rand(0, 360) end

    for _ = 1, Config.bullets do
      local x, y, angle = anywhere()
      keep(Shot.fireOne(x, y, { style = DS.BALL_S_RED, motion = Motion.accel{ speed = 1, angle = angle, accel = 0, max = 0, spin = 3 } }))
    end

    for _ = 1, Config.lasers do
      local x, y, angle = anywhere()
      local laser = keep(Shot.createCurveLaser(x, y, 3, angle, Config.nodes, 12, DS.BALL_S_RED, 0))
      laser.angularVelocity = 3
    end

    for _ = 1, Config.erasers do
      local x, y = anywhere()
      local shot = keep(Shot.createPlayerShot(x, y, 0, 0, 1, 1000000, 1))
      shot.eraseShots = true
    end

    while true do yield() end
  end,
}
