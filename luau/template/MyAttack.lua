--@kind single
--@title MyAttack
--@text A ring of shots every 40 frames

-- A boss attack: the boss flies to the top centre and fires a ring of shots at the player every 40 frames.
local Class = require("@std/class")
local BossStep = require("@std/bossscene").BossStep
local DS = require("@std/ds")
local Deg = require("@std/deg")
local Shot = require("@std/shot")
local Stage = require("@std/stage")
local Player = require("@std/player")

local MyAttack = Class.define(BossStep)

-- The boss's life; the boss scene reads these fields before the step starts
MyAttack.life = 300

function MyAttack.new() return setmetatable({}, MyAttack) end

function MyAttack:initialize()
  self.boss:moveTo(Stage.frameWidth() / 2, 90, 60)
end

function MyAttack:mainLoop()
  local boss = self.boss
  task.wait(60) -- wait until the boss has arrived

  while boss.life > 0 do
    local player = Player.current()
    local toPlayer = Deg.atan2(player.y - boss.y, player.x - boss.x)

    for i = 0, 11 do
      Shot.createA1(boss.x, boss.y, 2.5, toPlayer + i * 30, DS.BALL_M_RED, 15)
    end

    -- The boss can be hurt by the player's shots and hurts the player on contact
    for _ = 1, 40 do
      if boss.life <= 0 then break end
      boss:setIntersectionCircleToShot(boss.x, boss.y, 32)
      boss:setIntersectionCircleToPlayer(boss.x, boss.y, 24)
      yield()
    end
  end

  boss:delete()
  script.close()
end

return MyAttack
