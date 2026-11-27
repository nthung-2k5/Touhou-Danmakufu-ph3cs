--@kind single
--@title SampleA02
--@text SampleA02：自機方向へ5WAY

-- SampleA02: a 5-way fan aimed at the player every 60 frames.
local Class = require("@std/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/ds")
local Deg = require("@std/deg")
local Shot = require("@std/shot")
local Player = require("@std/player")

local SampleA02 = Class.define(SampleBoss)
SampleA02.restY = 60

function SampleA02.new() return setmetatable({ frame = 0 }, SampleA02) end

function SampleA02:attack(ex, ey)
  if self.frame == 60 then
    local player = Player.current()
    local angleToPlayer = Deg.atan2(player.y - ey, player.x - ex)

    -- angle = -30, -15, 0, 15, 30 around the line to the player
    for angle = -30, 30, 15 do
      Shot.createA1(ex, ey, 3, angle + angleToPlayer, DS.RICE_S_BLUE, 30)
    end

    self.frame = 0
  end
  self.frame = self.frame + 1
end

return SampleA02
