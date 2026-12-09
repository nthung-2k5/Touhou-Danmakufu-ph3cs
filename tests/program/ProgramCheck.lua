--@kind stage
--@title Program check
--@text Test stage of program_check: bullets driven by bullet programs

-- Run by tests/collision/RunCollisionTest.cmake (program_check in tests/CMakeLists.txt). Bullets a program drives against the
-- same bullets fired with a motion, uniforms, groups, the leave() and graze() hooks, and bullets that emit bullets. Prints one
-- PASS or FAIL line per check and a summary the test looks for.
local Player = require("@std/player")
local Shot = require("@std/shot")
local DS = require("@std/ds")
local Motion = require("@std/motion")
local Shape = require("@std/shape")
local Program = require("@std/program")
local Enums = require("@std/enums")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local function near(a, b) return math.abs(a - b) < 1e-3 end

-- Watches both sets for `frames` frames: the first frame they differ, or nil. Programs work in floats and degrees, so the two
-- may part in the last digits.
-- spawn() runs in the stage's frame, so both are compared from the first frame after the fire.
local function compare(fired, made, frames)
  if #fired ~= #made then return "count " .. #fired .. " vs " .. #made end
  yield()
  for frame = 1, frames do
    for i = 1, #fired do
      local a, b = fired[i], made[i]
      if a.isDeleted ~= b.isDeleted then return "frame " .. frame .. ": bullet " .. i .. " deleted on one side" end
      if not a.isDeleted and not (near(a.x, b.x) and near(a.y, b.y) and near(a.speed, b.speed)) then
        return string.format("frame %d: bullet %d at %.6f,%.6f speed %.6f vs %.6f,%.6f speed %.6f", frame, i, a.x, a.y, a.speed,
          b.x, b.y, b.speed)
      end
    end
    yield()
  end
  return nil
end

local function clear()
  for _, shot in ipairs(Shot.all(Enums.ShotOwner.Enemy)) do shot:delete() end
  yield()
end

local function wait(frames)
  for _ = 1, frames do yield() end
end

return {
  mainLoop = function()
    local player = Player.current()
    player.forbidSpell = true
    player.forbidShot = true
    player:setInvincibilityFrame(100000)
    yield()

    -- Every Motion preset, :after chains and aim included, runs as its built-in program: fired with it named or not, the bullets
    -- are the same, bit for bit; and the preset does not count as a programmed bullet
    do
      local preset = Program.motionPreset()
      local function motion()
        return Motion.accel{ speed = 5, angle = 10, accel = -0.10, max = 1 }
          :after(40, Motion.linear{ speed = 2, angle = 200 })
          :after(70, Motion.change{ speed = 3, angle = 0, accel = 0, max = 3, spin = 0, aim = true })
      end
      local fired = Shot.fire(240, 100, { style = DS.RICE_S_BLUE, delay = 30, shape = Shape.ring{ n = 12 }, motion = motion() })
      local named = Shot.fire(240, 100, { style = DS.RICE_S_BLUE, delay = 30, shape = Shape.ring{ n = 12 }, motion = motion(),
        program = preset })
      local function exact()
        for frame = 0, 130 do
          for i = 1, #fired do
            local a, b = fired[i], named[i]
            if a.isDeleted ~= b.isDeleted or (not a.isDeleted and (a.x ~= b.x or a.y ~= b.y or a.speed ~= b.speed
              or a.directionAngle ~= b.directionAngle)) then
              return "frame " .. frame .. ", bullet " .. i
            end
          end
          if frame == 1 then check("presets are not counted as programmed bullets", Program.bulletCount(), 0) end
          yield()
        end
        return nil
      end
      check("a Motion chain is its built-in program, bit for bit", exact(), nil)
      check("the preset is one program", Program.motionPreset().id, preset.id)
      clear()
    end

    -- A program that sets speed and turns the fired angle moves the bullets as the motion with those numbers does
    do
      local start = Program.source([[
bullet_type motion;
void spawn() { SPEED = 2.5; ANGLE += 30.0; }
]])
      local fired = Shot.fire(192, 200, { style = DS.BALL_S_RED, shape = Shape.ring{ n = 8 }, program = start })
      local made = Shot.fire(192, 200, { style = DS.BALL_S_RED, shape = Shape.ring{ n = 8, angle = 30 },
        motion = Motion.linear{ speed = 2.5 } })
      check("spawn() starts bullets as a motion does", compare(fired, made, 60), nil)
      clear()
    end

    -- Acceleration and a speed cap written by a program are the engine's own
    do
      local accel = Program.source([[
bullet_type motion;
void spawn() { ACCEL = -0.1; MAX_SPEED = 1.0; }
]])
      local fired = Shot.fire(192, 200, { style = DS.BALL_S_RED, shape = Shape.ring{ n = 6 }, program = accel,
        motion = Motion.linear{ speed = 5 } })
      local made = Shot.fire(192, 200, { style = DS.BALL_S_RED, shape = Shape.ring{ n = 6 },
        motion = Motion.accel{ speed = 5, accel = -0.1, max = 1 } })
      check("ACCEL and MAX_SPEED move as Motion.accel", compare(fired, made, 80), nil)
      clear()
    end

    -- Batch uniforms are set per fire, by name
    do
      local speed = Program.source([[
bullet_type motion;
uniform float speed = 1.0;
uniform vec2 push;
void spawn() { SPEED = speed; }
void update() { at(3) { POSITION += push; } }
]])
      local a = Shot.fireOne(100, 100, { style = DS.BALL_S_RED, program = speed, uniforms = { speed = 3, push = { 0, 10 } } })
      local b = Shot.fireOne(100, 100, { style = DS.BALL_S_RED, program = speed })
      wait(2)
      check("a batch uniform reaches its bullets", near(a.speed, 3), true)
      check("and another fire keeps the default", near(b.speed, 1), true)
      local y = a.y
      wait(2)
      check("a vec2 uniform has both numbers", near(a.y - y, 10), true)
      check("an unknown uniform is an error",
        (pcall(Shot.fire, 0, 0, { style = DS.BALL_S_RED, program = speed, uniforms = { nope = 1 } })), false)
      clear()
    end

    -- A group steers every bullet fired into it, from the next frame on
    do
      local spin = Program.source([[
bullet_type motion;
uniform float spin : group;
void update() { ANGLE += spin; }
]])
      local group = Program.group()
      local shots = Shot.fire(192, 200, { style = DS.BALL_S_RED, shape = Shape.ring{ n = 4 }, program = spin, group = group,
        motion = Motion.linear{ speed = 1 } })
      wait(2)
      local before = shots[1].directionAngle
      wait(1)
      check("a group uniform is 0 until set", near(shots[1].directionAngle, before), true)
      group:set("spin", 2)
      check("a group remembers its values", group:get("spin"), 2)
      wait(1)
      local now = shots[1].directionAngle
      wait(1)
      check("a group uniform turns every bullet", near(shots[1].directionAngle - now, 2), true)
      check("a group counts its bullets", group:count(), 4)
      check("deleting a group's bullets", group:deleteBullets(true), 4)
      wait(1)
      check("leaves none", group:count(), 0)
      clear()
    end

    -- leave() decides whether a bullet that left the screen goes; once per exit
    do
      local bounce = Program.source([[
bullet_type motion;
state int exits;
void leave() { exits++; DELETE = exits > 1; ANGLE += 180.0; }
]])
      local kept = Shot.fireOne(360, 200, { style = DS.BALL_S_RED, program = bounce, motion = Motion.linear{ speed = 6 } })
      local plain = Shot.fireOne(360, 220, { style = DS.BALL_S_RED, motion = Motion.linear{ speed = 6 } })
      wait(40)
      check("a bullet without leave() is deleted off screen", plain.isDeleted, true)
      check("leave() can keep a bullet", kept.isDeleted, false)
      check("which turned back", kept.speed > 0 and math.cos(math.rad(kept.directionAngle)) < 0, true)
      kept.directionAngle = 0
      wait(40)
      check("and goes the second time", kept.isDeleted, true)
      clear()
    end

    -- A bullet that bursts into a ring of children, each with its own program and uniforms
    do
      local split = Program.load(script.directory() .. "split.bullet")
      Shot.fire(192, 150, { style = DS.BALL_M_BLUE, shape = Shape.ring{ n = 3 }, program = split,
        motion = Motion.linear{ speed = 2 } })
      wait(1)
      check("three bullets run the program", Program.bulletCount(), 3)
      wait(25)
      check("each split into six children that run their own program", Program.bulletCount(), 18)
      local shards = Shot.all(Enums.ShotOwner.Enemy)
      wait(10)
      local faster = 0
      for _, shard in shards do
        if not shard.isDeleted and shard.speed > 1.5 then faster += 1 end
      end
      check("an emit's uniforms reach the children", faster, 18)
      check("the same file loads once", Program.load(script.directory() .. "split.bullet").id, split.id)
      clear()
    end

    -- Style names, and a program that does not compile
    do
      local recolour = Program.source([[
bullet_type motion;
void update() { at(2) { set_style("BALL_S_BLUE"); } }
]])
      local shot = Shot.fireOne(100, 100, { style = DS.BALL_S_RED, program = recolour, motion = Motion.linear{ speed = 0 } })
      wait(4)
      check("set_style takes a DS name", native.Stg_Shot_GetImageId(shot.handle), DS.BALL_S_BLUE)
      check("a program that does not compile is an error", (pcall(Program.source, "bullet_type motion;\nvoid update() { SPEED = ; }")), false)
      clear()
    end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
