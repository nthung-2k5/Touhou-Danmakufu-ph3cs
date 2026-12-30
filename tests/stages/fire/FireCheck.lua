--@kind stage
--@title Fire check
--@text Test stage of fire_check: bullets from shapes and emitters against the loops of single bullets they replace

-- Run by tests/runners/RunStageTest.cmake (fire_check in tests/CMakeLists.txt). Every pattern is fired twice from the same
-- random seed: once from a description with a shape or an emitter, and once as a script loop firing single bullets (Shot.fireOne)
-- the way the old CreateShotA1 / A2 loops did. The two sets of shots must be the same, number for number, every frame. Prints one
-- PASS or FAIL line per check and a summary the test looks for.
local Player = require("@std/game/player")
local Shot = require("@std/bullets/shot")
local Stage = require("@std/game/stage")
local DS = require("@std/bullets/ds")
local Deg = require("@std/math/deg")
local Flow = require("@std/core/flow")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Rng = require("@std/math/rng")
local Style = require("@std/bullets/style")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local function snapshot(shots)
  local parts = table.create(#shots)
  for i, shot in ipairs(shots) do
    if shot.isDeleted then
      parts[i] = "gone"
    else
      parts[i] = string.format("%.9g,%.9g,%.9g,%.9g", shot.x, shot.y, shot.speed, shot.directionAngle)
    end
  end
  return table.concat(parts, ";")
end

-- Watches both sets for `frames` frames: the first frame they differ, or nil
local function compare(fired, made, frames)
  if #fired ~= #made then return "count " .. #fired .. " vs " .. #made end
  for frame = 0, frames do
    local a, b = snapshot(fired), snapshot(made)
    if a ~= b then return "frame " .. frame .. ": " .. a .. " | " .. b end
    yield()
  end
  return nil
end

local function same(name, fired, made, frames)
  local difference = compare(fired, made, frames)
  check(name, difference, nil)
end

return {
  mainLoop = function()
    local player = Player.current()
    player.forbidSpell = true
    player.forbidShot = true
    player:setInvincibilityFrame(100000)
    yield()

    -- ExRumia01: a ring of accelerating shots
    do
      local fired = Shot.fire(192, 120, {
        style = DS.RICE_S_BLUE, shape = Shape.ring{ n = 12 }, motion = Motion.accel{ speed = 7, angle = 16, accel = -0.4, max = 4 },
      })
      local made = {}
      for i = 0, 359, 30 do
        made[#made + 1] = Shot.fireOne(192, 120, {
          style = DS.RICE_S_BLUE, delay = 0, motion = Motion.accel{ speed = 7, angle = i + 16, accel = -0.4, max = 4 },
        })
      end
      same("a ring is a loop of single bullets", fired, made, 90)
    end

    -- ExRumia's thrown shots: random speed and angle per bullet, speed drawn first
    do
      Stage.setRandSeed(77)
      local fired = Shot.fire(150, 150, {
        style = Style.new{ graphic = DS.BALL_S_BLUE, delay = 10 }, shape = Shape.ring{ n = 8 },
        motion = Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() },
      })
      Stage.setRandSeed(77)
      local made = {}
      for i = 0, 7 do
        local speed = Stage.rand(0.5, 1.5)
        local angle = Stage.rand(0, 360)
        made[#made + 1] = Shot.fireOne(150, 150, {
          style = DS.BALL_S_BLUE, delay = 10, motion = Motion.linear{ speed = speed, angle = i * 45 + angle },
        })
      end
      same("random numbers are drawn per bullet", fired, made, 60)
    end

    -- SampleA02: a stacked spread aimed at the player
    do
      local x, y = 100, 80
      local fired = Shot.fire(x, y, {
        style = DS.RICE_S_RED, delay = 30, shape = Shape.spread{ n = 5, arc = 60, stack = 3, stackSpeed = 0.75 },
        motion = Motion.linear{ speed = 3, aim = true },
      })
      local toPlayer = Deg.atan2(player.y - y, player.x - x)
      local made = {}
      for offset = -30, 30, 15 do
        for layer = 0, 2 do
          made[#made + 1] = Shot.fireOne(x, y, {
            style = DS.RICE_S_RED, delay = 30, motion = Motion.linear{ speed = 3 + layer * 0.75, angle = offset + toPlayer },
          })
        end
      end
      same("an aimed, stacked spread is the loop it replaces", fired, made, 60)
    end

    -- SampleA03 and ExRumia's ball: later changes, a reset and a partial one relative to the player, kept by every bullet of a ring
    do
      local function motion(angle)
        return Motion.accel{ speed = 5, angle = angle, accel = -0.10, max = 1 }
          :after(40, Motion.linear{ speed = 2, angle = 200 })
          :after(70, Motion.change{ speed = 3, angle = 0, accel = 0, max = 3, spin = 0, aim = true })
      end
      local fired = Shot.fire(240, 100, { style = DS.RICE_S_BLUE, delay = 30, shape = Shape.ring{ n = 24 }, motion = motion(10) })
      local made = {}
      for angle = 0, 359, 15 do
        made[#made + 1] = Shot.fireOne(240, 100, { style = DS.RICE_S_BLUE, delay = 30, motion = motion(angle + 10) })
      end
      same("later changes are kept by every bullet of a shape", fired, made, 120)
    end

    -- An enemy given a motion with move() goes where a bullet fired with it from the same point goes, changes and aim included,
    -- even when the enemy had moved for a while before (its changes count from the move, not from its creation)
    do
      local Enemy = require("@std/game/enemy")
      local enemy = Enemy.create(false)
      enemy.x, enemy.y = 300, 150
      enemy.speed, enemy.directionAngle = 1, 180
      for _ = 1, 5 do yield() end
      local motion = Motion.accel{ speed = 4, angle = 30, accel = -0.1, max = 1 }
        :after(25, Motion.linear{ speed = 2, angle = 120 })
        :after(50, Motion.change{ speed = 3, angle = 10, aim = true })
      local wait = enemy:move(motion)
      local bullet = Shot.fireOne(enemy.x, enemy.y, { style = DS.BALL_S_BLUE, delay = 0, motion = motion })
      bullet.autoDelete = false
      check("move returns the frames until the last change", wait, 50)
      local difference = nil
      for frame = 0, 80 do
        local a = string.format("%.9g,%.9g", enemy.x, enemy.y)
        local b = string.format("%.9g,%.9g", bullet.x, bullet.y)
        if a ~= b then difference = "frame " .. frame .. ": " .. a .. " | " .. b break end
        yield()
      end
      check("an enemy moves by a motion as a bullet does", difference, nil)
      enemy:delete()
      bullet:delete()
    end

    -- Shots start `radius` from the fire point
    do
      local fired = Shot.fire(100, 300, { style = DS.BALL_S_RED, shape = Shape.ring{ n = 4, radius = 20 }, motion = Motion.linear{ speed = 0 } })
      check("radius: right", string.format("%.3f,%.3f", fired[1].x, fired[1].y), "120.000,300.000")
      check("radius: down", string.format("%.3f,%.3f", fired[2].x, fired[2].y), "100.000,320.000")
      for _, shot in ipairs(fired) do shot:delete() end
    end

    -- An emitter fires what a task looping over single bullets would, from where the carrier is, on the same frames
    do
      local Enums = require("@std/core/enums")
      local function clear()
        for _, shot in ipairs(Shot.all(Enums.ShotOwner.Enemy)) do shot:delete() end
        yield()
      end
      -- Each frame: the shots new since the last look (after `step`, if given, has run in this frame's script part)
      local function record(seen, step)
        local out = {}
        for frame = 0, 13 do
          local count = 0
          for _, shot in ipairs(Shot.all(Enums.ShotOwner.Enemy)) do
            if not seen[shot.handle] then
              seen[shot.handle] = true
              count += 1
              out[#out + 1] = string.format("%.9g,%.9g,%.9g,%.9g", shot.x, shot.y, shot.speed, shot.directionAngle)
            end
          end
          out[#out + 1] = "|" .. count
          if step then step(frame) end
          yield()
        end
        return table.concat(out, " ")
      end
      local thrown = Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() }

      clear()
      Stage.setRandSeed(5)
      local carrier = Shot.fireOne(60, 60, { style = DS.BALL_L_BLUE, motion = Motion.linear{ speed = 1.5, angle = 30 } })
      local emitter = carrier:emit{ every = 3, times = 4, style = DS.BALL_S_BLUE, motion = thrown }
      local emitted = record({ [carrier.handle] = true })
      check("the emitter is done after its count", emitter:isActive(), false)

      clear()
      Stage.setRandSeed(5)
      local ball = Shot.fireOne(60, 60, { style = DS.BALL_L_BLUE, delay = 0, motion = Motion.linear{ speed = 1.5, angle = 30 } })
      local looped = record({ [ball.handle] = true }, function(frame)
        if frame % 3 == 0 and frame < 12 then
          local speed = Stage.rand(0.5, 1.5)
          local angle = Stage.rand(0, 360)
          Shot.fireOne(ball.x, ball.y, { style = DS.BALL_S_BLUE, delay = 0, motion = Motion.linear{ speed = speed, angle = angle } })
        end
      end)
      check("an emitter fires what a task loop did", emitted, looped)
      clear()
    end

    -- An emitter stops with its carrier, and a task can wait for it
    do
      local carrier = Shot.fireOne(200, 200, { style = DS.BALL_L_RED, motion = Motion.linear{ speed = 0 } })
      local emitter = carrier:emit{ style = DS.BALL_S_RED, motion = Motion.linear{ speed = 2, angle = Rng.angle() } }
      for _ = 1, 3 do yield() end
      check("an emitter runs while its carrier lives", emitter:isActive(), true)
      carrier:delete()
      check("and stops when it is deleted", emitter:isActive(), false)
      local which = Flow.race(emitter, 5)
      check("Flow.await waits for an emitter", which, 1)
    end

    -- A dead shot (the cap, or a fire that made nothing) does nothing and is never nil
    do
      local dead = Shot.fromHandle(-1)
      check("a dead shot is deleted", dead.isDeleted, true)
      local emitter = dead:emit{ style = DS.BALL_S_RED, motion = Motion.linear{ speed = 1 } }
      check("emitting from a dead shot does nothing", emitter:isActive(), false)
      check("a malformed description is an error", (pcall(Shot.fire, 0, 0, { style = DS.BALL_S_RED })), false)
    end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
