--@kind stage
--@title Collision mix
--@text Test stage of the collision_hits regression: every kind of hit area, made and destroyed all the time

-- Run by tests/runners/RunStageTest.cmake, which compares the replay report with collision_hits.expected.json. The
-- report records the score every frame, so the stage keeps a checksum there of what touched what, in the order it did: a
-- change to which pairs hit, or to the order the hits are answered in, changes the report.
local DS = require("@std/bullets/ds")
local Enums = require("@std/core/enums")
local Enemy = require("@std/game/enemy")
local Player = require("@std/game/player")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local SpellArea = require("@std/game/spellarea")
local Stage = require("@std/game/stage")
local Events = require("@std/game/events")
local Collider = require("@std/game/collider")

local checksum = 7
local function mix(value)
  checksum = (checksum * 131 + math.floor(value) % 1000003) % 2147483647
end

return {
  initialize = function()
    -- (the player's grazes and hits arrive one by one, in the order the collision pass answered them)
    Events.graze:connect(function(shot) mix(shot.handle) end)
    Events.playerHit:connect(function(other) mix((if other then other.handle else -1) + 500000) end)
  end,

  mainLoop = function()
    local player = Player.current()
    player.eraseShotsOnHit = true
    local width, height = Stage.frameWidth(), Stage.frameHeight()
    local function x() return Stage.rand(0, width) end
    local function y() return Stage.rand(0, height * 0.6) end

    local enemies = {}
    local function newEnemy(ex, ey)
      local enemy = Enemy.create(false)
      enemy.x, enemy.y = ex, ey
      enemy.life = 400
      enemy:collider { both = { Collider.circle(12), Collider.rect(28, 6, 0, 18) } } -- shapes that follow the enemy
      return enemy
    end
    for i = 1, 4 do enemies[i] = newEnemy(i * width / 5, 80) end

    local bomb = SpellArea.create()
    bomb.damage = 1
    bomb.eraseShot = true
    local erasers = {}

    local frame = 0
    while true do
      frame = frame + 1

      -- what the player's shots touched on each enemy, and what each eraser touched, in order
      for _, enemy in ipairs(enemies) do
        mix(enemy.life * 10)
        for _, shot in ipairs(enemy:intersectedShots(Enums.ShotOwner.Player)) do mix(shot.handle) end
      end
      for i = #erasers, 1, -1 do
        local eraser = erasers[i]
        if eraser.isDeleted then
          table.remove(erasers, i)
        else
          for _, shot in ipairs(eraser:intersectedShots(Enums.ShotOwner.Enemy)) do mix(shot.handle) end
        end
      end

      -- enemies that move, their shapes attached again every frame (one turns, and one reaches out to the player now and then);
      -- some are destroyed and replaced
      local playerBody = frame % 70 < 3
      for i, enemy in ipairs(enemies) do
        enemy.x = (enemy.x + i) % width
        local hurtbox = { Collider.circle(24, 0, 10) }
        if i == 2 then hurtbox[2] = Collider.rect(60, 10, 0, 40, frame * 3, 3) end
        if i == 3 then hurtbox[2] = Collider.capsule(-30, 30, 30, 45, 5) end
        local body = { Collider.circle(10, 0, 10) }
        if i == 1 and playerBody then body[2] = Collider.rect(12, 12, player.x - enemy.x, player.y - enemy.y, 45) end
        enemy:collider { both = { Collider.circle(12), Collider.rect(28, 6, 0, 18) }, hurtbox = hurtbox, body = body }
        if (frame + i * 37) % 150 == 0 then
          enemy:delete()
          enemies[i] = newEnemy(x(), 60 + i * 20)
        end
      end

      -- bullets, many aimed down at the player's half; some with hit areas of their own, some with a spawn delay
      for i = 1, 12 do
        local sx, sy = x(), y()
        local speed, angle = Stage.rand(1.5, 5), Stage.rand(30, 150)
        local shot = Shot.fireOne(sx, sy, {
          style = DS.BALL_S_RED, delay = (i % 4 == 0) and 15 or 0, motion = Motion.linear{ speed = speed, angle = angle },
        })
        if i % 5 == 0 then shot:setHitCircle(Stage.rand(2, 14), Stage.rand(-6, 6), Stage.rand(-6, 6)) end
        if i % 7 == 0 then shot:addHitCircle(5, 10, 0) end
        if i == 6 then shot:setHitRect(Stage.rand(4, 24), 4, 0, 0, Stage.rand(0, 180), 1) end
        if i == 8 then shot:setHitCapsule(3, -8, -4, 8, 4) end
      end

      -- the three lasers
      if frame % 11 == 0 then Shot.createLooseLaser(x(), y(), 4, Stage.rand(40, 140), 90, 12, DS.BALL_S_BLUE, 0) end
      if frame % 17 == 0 then Shot.createStraightLaser(x(), y(), Stage.rand(30, 150), 260, 14, 60, DS.BALL_S_BLUE, 20) end
      if frame % 13 == 0 then
        local curve = Shot.createCurveLaser(x(), y(), 3.5, Stage.rand(40, 140), 40, 12, DS.BALL_S_GREEN, 0)
        curve.angularVelocity = Stage.rand(-3, 3)
      end

      -- player shots that clear what they touch: circles, a rect, a straight laser along its line and one with a capsule
      if frame % 3 == 0 then
        local eraser = Shot.createPlayerShot(x(), height, Stage.rand(4, 9), Stage.rand(250, 290), 2, 3, 1)
        eraser.eraseShots = true
        if frame % 6 == 0 then eraser:setHitCircle(18, 0, 0) end
        if frame % 15 == 0 then eraser:setHitRect(40, 8, 0, 0, Stage.rand(0, 180)) end
        erasers[#erasers + 1] = eraser
      end
      if frame % 45 == 0 then
        local beam = Shot.createStraightLaser(x(), height - 10, 270, 300, 20, 30, 1, 0, Enums.ShotOwner.Player)
        beam.eraseShots = true
        beam.penetration = 100000
        beam.damage = 1
        if frame % 90 == 0 then beam:setHitCapsule(9, 0, 0, 40, -220) end
        erasers[#erasers + 1] = beam
      end

      -- a bomb area now and then
      if frame % 120 < 20 then
        bomb:setRect(width / 2, height / 3, 150, 16, frame * 7, 4)
        bomb:setCapsule(20, height * 0.7, width - 20, height * 0.55, 6)
      end

      -- some frames of invincibility now and then, so that hits, deaths, rebirths and bombs all happen
      if frame % 400 == 0 then player:setInvincibilityFrame(120) end
      player.life = 9
      if frame % 300 == 0 then player.spell = 3 end

      Stage.setScore(checksum)
      yield()
    end
  end,
}
