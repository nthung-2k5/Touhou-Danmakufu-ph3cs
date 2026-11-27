-- ExRumia01: Rumia's first, non-spell attack - two spinning rings every 8 frames. (A module: ExRumiaPlural plays it.)
local Class = require("@std/class")
local ExRumiaStep = require("./ExRumiaStep")
local DS = require("@std/ds")
local Stage = require("@std/stage")
local Shot = require("@std/shot")
local Player = require("@std/player")

local ExRumia01 = Class.define(ExRumiaStep)

ExRumia01.life = 1500
ExRumia01.timerSeconds = 60

function ExRumia01.new() return setmetatable({}, ExRumia01) end

function ExRumia01:work()
  local boss = self.boss

  -- Fly to (cx, 60) over 60 frames
  local cx = Stage.frameWidth() / 2
  boss:moveTo(cx, 60, 60)
  task.wait(60)

  local frame = 0
  while not boss.isDeleted do
    local ex, ey = boss.x, boss.y

    if frame % 8 == 0 then
      for i = 0, 359, 30 do
        Shot.createA2(ex, ey, 7, i + frame, -0.4, 4, DS.RICE_S_BLUE, 0)
        Shot.createA2(ex, ey, 5, i - frame, -0.4, 3, DS.RICE_S_RED, 0)
      end
    end

    if frame == 90 then
      local px = Player.current().x
      boss:moveTo(px + Stage.rand(-50, 50), Stage.rand(20, 50), 60)
    end

    if frame == 150 then frame = 29 end

    boss:setIntersectionCircleToShot(ex, ey, 32)
    boss:setIntersectionCircleToPlayer(ex, ey, 24)

    frame = frame + 1
    yield()
  end
end

return ExRumia01
