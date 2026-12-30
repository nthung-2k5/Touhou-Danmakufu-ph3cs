--@kind stage
--@title Program check
--@text Test stage of program_check: bullets driven by bullet programs

-- Run by tests/runners/RunStageTest.cmake (program_check in tests/CMakeLists.txt). Bullets a program drives against the
-- same bullets fired with a motion, uniforms, groups, the leave() and graze() hooks, and bullets that emit bullets. Prints one
-- PASS or FAIL line per check and a summary the test looks for.
local Player = require("@std/game/player")
local Shot = require("@std/bullets/shot")
local DS = require("@std/bullets/ds")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Program = require("@std/bullets/program")
local Enums = require("@std/core/enums")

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

    -- Laser programs: a straight laser's LENGTH, WIDTH, GROW, TURN and its warning line (WARNING); a loose laser's length and speed
    do
      local sweep = Program.source([[
bullet_type laser;
uniform float spin = 0.0;
void spawn() { LENGTH = 100.0; WIDTH = 16.0; GROW = 2.0; TURN = spin; WARNING = true; }
void update() { at(10) { WARNING = false; } }
]])
      local beam = Shot.createStraightLaser(200, 200, 90, 0, 0, 0, DS.BEAM_RED, 0)
      sweep:drive(beam, { uniforms = { spin = 1.5 } })
      wait(1)
      check("spawn() sets a straight laser's length", beam.laserLength, 100)
      check("and its width", beam.laserWidth, 16)
      check("the hitbox keeps the style's share of the width", beam.laserHitWidth, 4)
      check("WARNING holds the warning line", beam.delay > 0, true)
      local length, angle = beam.laserLength, beam.laserAngle
      wait(5)
      check("GROW lengthens it each frame", beam.laserLength - length, 10)
      check("TURN turns it each frame", near(beam.laserAngle - angle, 7.5), true)
      check("the warning line stays while WARNING is true", beam.delay > 0, true)
      wait(6)
      check("WARNING = false ends the warning line", beam.delay, 0)

      local glide = Program.source([[
bullet_type laser;
void spawn() { LENGTH = 80.0; WIDTH = 12.0; SPEED = 3.0; }
]])
      local loose = Shot.createLooseLaser(100, 300, 1, 0, 10, 10, DS.BEAM_BLUE, 0)
      glide:drive(loose)
      wait(2)
      check("a loose laser takes LENGTH", loose.laserLength, 80)
      check("and moves at SPEED", near(loose.speed, 3), true)

      local motion = Program.source("bullet_type motion;\nvoid update() { SPEED = 1.0; }\n")
      check("a motion program does not drive a laser", (pcall(motion.drive, motion, loose)), false)
      local bullet = Shot.fireOne(50, 50, { style = DS.BALL_S_RED, motion = Motion.linear{ speed = 0 } })
      check("a laser program does not drive a bullet", (pcall(glide.drive, glide, bullet)), false)
      check("a motion program drives a bullet that exists", (pcall(motion.drive, motion, bullet)), true)
      wait(2)
      check("and runs on it", near(bullet.speed, 1), true)
      clear()

      -- A bullet program emits lasers: at rest a straight one, moving a loose one, each run by the laser program it names
      local caster = Program.load(script.directory() .. "caster.bullet")
      Shot.fireOne(240, 240, { style = DS.BALL_M_RED, program = caster, motion = Motion.linear{ speed = 0 } })
      wait(4)
      local straight, moving = 0, 0
      for _, shot in Shot.all(Enums.ShotOwner.Enemy) do
        if not shot.isDeleted and shot.laserLength == 64 and shot.laserWidth == 8 then
          if near(shot.laserAngle, 90) then straight += 1 elseif near(shot.speed, 2) then moving += 1 end
        end
      end
      check("an emit at rest makes a straight laser", straight, 1)
      check("an emit with a speed makes a loose laser", moving, 1)
      clear()
    end

    -- leave() on lasers: a loose laser that runs off the screen, and a straight one its program pushes off
    do
      local bounce = Program.source([[
bullet_type laser;
state int exits;
void leave() { exits++; DELETE = exits > 1; ANGLE += 180.0; }
]])
      local loose = Shot.createLooseLaser(360, 200, 6, 0, 30, 8, DS.BEAM_RED, 0)
      bounce:drive(loose)
      local plain = Shot.createLooseLaser(360, 240, 6, 0, 30, 8, DS.BEAM_RED, 0)
      local push = Program.source([[
bullet_type laser;
void update() { POSITION += vec2(8.0, 0.0); }
void leave() { DELETE = false; POSITION = vec2(40.0, 100.0); }
]])
      local beam = Shot.createStraightLaser(300, 100, 90, 20, 8, 0, DS.BEAM_RED, 0)
      push:drive(beam)
      wait(40)
      check("a loose laser without leave() is deleted off screen", plain.isDeleted, true)
      check("leave() can keep a loose laser", loose.isDeleted, false)
      check("which turned back", math.cos(math.rad(loose.directionAngle)) < 0, true)
      check("leave() can keep a straight laser", beam.isDeleted, false)
      check("and move it back", beam.x < 300, true)
      clear()
    end

    -- graze() runs when the player grazes a programmed bullet or laser (the test's player is invincible, and still grazes)
    do
      local brush = Program.source([[
bullet_type motion;
state int grazed;
void update() { if (grazed == 0) { POSITION = PLAYER_POSITION + vec2(0.0, 12.0); } }
void graze() { grazed = 1; SPEED = 0.25; }
]])
      local bullet = Shot.fireOne(100, 100, { style = DS.BALL_S_RED, program = brush, motion = Motion.linear{ speed = 0 } })
      local sweep = Program.source([[
bullet_type laser;
state int grazed;
void update() { if (grazed == 0) { POSITION = PLAYER_POSITION + vec2(-60.0, 12.0); } }
void graze() { grazed = 1; WIDTH = 30.0; }
]])
      local beam = Shot.createStraightLaser(100, 100, 0, 120, 8, 0, DS.BEAM_BLUE, 0)
      sweep:drive(beam)
      wait(20)
      check("graze() runs for a grazed bullet", near(bullet.speed, 0.25), true)
      check("graze() runs for a grazed laser", beam.laserWidth, 30)
      clear()
    end

    -- Compile errors reach the script as text
    do
      local ok, message = pcall(Program.source, "bullet_type motion;\nvoid update() { SPEED = ; }")
      check("a compile error is raised", ok, false)
      check("with the compiler's message", string.find(tostring(message), "expected an expression", 1, true) ~= nil, true)
    end

    -- The manual tier: takeControl pauses the program (AGE and state kept), release resumes it or hands over to another
    do
      local speedUp = Program.source("bullet_type motion;\nvoid update() { SPEED = float(AGE) * 0.1; }\n")
      local stop = Program.source("bullet_type motion;\nvoid update() { SPEED = 0.0; }\n")
      local shot = Shot.fireOne(100, 400, { style = DS.BALL_S_RED, program = speedUp, motion = Motion.linear{ speed = 0 } })
      wait(5)
      check("takeControl on a programmed shot", shot:takeControl(), true)
      check("isControlled while a script has it", shot.isControlled, true)
      local held = shot.speed
      shot.speed = 3
      wait(5)
      check("the program leaves a controlled shot alone", near(shot.speed, 3), true)
      check("release resumes the same program", shot:release(), true)
      check("isControlled after release", shot.isControlled, false)
      wait(1)
      check("where it stopped (AGE kept)", near(shot.speed, held + 0.1), true)
      shot:takeControl()
      check("release to another program", shot:release(stop), true)
      wait(2)
      check("which starts over on it", near(shot.speed, 0), true)
      -- A program with a motion's later changes: they are dropped, with a warning in the log (once per program)
      local chained = Shot.fireOne(150, 400, { style = DS.BALL_S_RED, program = stop,
        motion = Motion.linear{ speed = 1 }:after(3, Motion.linear{ speed = 5 }) })
      wait(5)
      check("a program's bullet drops the motion's :after", near(chained.speed, 0), true)
      local plain = Shot.createLooseLaser(10, 10, 0, 0, 10, 10, DS.BEAM_RED, 0)
      check("takeControl on a shot with no program", plain:takeControl(), false)
      clear()
    end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
