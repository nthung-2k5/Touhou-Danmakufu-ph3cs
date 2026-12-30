--@kind stage
--@title Scene check
--@text Test stage of scene_check: scenes, their results, the tasks they own, and when they run

-- Run by tests/runners/RunStageTest.cmake (scene_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and the
-- summary line the test looks for.
local Scene = require("@std/core/scene")
local Flow = require("@std/core/flow")
local Stage = require("@std/game/stage")
local BossStep = require("@std/game/bossscene").BossStep

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

return {
  mainLoop = function()
    -- Scene.play returns what the function returned, every value of it
    do
      local a, b, c = Scene.play(function(x, y)
        task.wait(3)
        return x + y, "two", nil
      end, 1, 2)
      check("play returns the first result", a, 3)
      check("play returns the second result", b, "two")
      check("play returns a nil result", c, nil)
    end

    -- A scene is over only once the tasks it spawned have ended too
    do
      local childEnded = false
      local start = Stage.currentFrame()
      Scene.play(function()
        task.spawn(function()
          task.wait(10)
          childEnded = true
        end)
        return "early"
      end)
      check("the scene waits for its tasks", childEnded, true)
      check("and ends the frame they do", Stage.currentFrame() - start >= 10, true)
    end

    -- A scene started this frame first runs next frame, like a spawned task
    do
      local ranAt = nil
      local startedAt = Stage.currentFrame()
      local scene = Scene.start(function() ranAt = Stage.currentFrame() end)
      check("nothing runs at start", ranAt, nil)
      Flow.await(scene)
      check("it runs the next frame", ranAt, startedAt + 1)
    end

    -- Closing a scene stops its function and every task it spawned
    do
      local ticks, childTicks = 0, 0
      local scene = Scene.start(function()
        task.spawn(function()
          while true do
            childTicks += 1
            yield()
          end
        end)
        while true do
          ticks += 1
          yield()
        end
      end)
      task.wait(5)
      scene:close()
      local frozen, frozenChild = ticks, childTicks
      task.wait(5)
      check("close stops the function", ticks, frozen)
      check("close stops its tasks", childTicks, frozenChild)
      check("a closed scene is done", scene:isDone(), true)
      check("a closed scene has no result", (scene:result()), nil)
    end

    -- A scene is a waitable: Flow.race picks the first to end and closes the scene that lost
    do
      local loserTicks = 0
      local slow = Scene.start(function()
        while true do
          loserTicks += 1
          yield()
        end
      end)
      local fast = Scene.start(function()
        task.wait(4)
        return "fast"
      end)
      local which, value = Flow.race(slow, fast)
      check("race: the scene that ended wins", which, 2)
      check("race: with its result", value, "fast")
      local frozen = loserTicks
      task.wait(3)
      check("race: the losing scene is closed", loserTicks, frozen)
    end

    -- Scenes nest: a scene's result travels up through the scene that played it
    do
      local result = Scene.play(function()
        local inner = Scene.play(function() return 20 end)
        return inner + 1
      end)
      check("nested scenes return up the tree", result, 21)
    end

    -- Boss steps declared as data
    do
      local Step = BossStep.define({ title = "Test sign", life = 300, timer = 60, bonus = 30000, durable = true })
      local step = Step.new()
      check("define sets the life", step.life, 300)
      check("define takes the timer in seconds", step.timerSeconds, 60)
      check("define sets the bonus", step.spellScore, 30000)
      check("define sets the title", step.title, "Test sign")
      check("define sets the flags", step.isDurable, true)
      check("a step keeps the defaults", step.requireAllDown, true)
      local Sub = BossStep.define(Step, { life = 10 })
      check("a step can build on another", Sub.new().spellScore, 30000)
      check("and replace a value", Sub.new().life, 10)
      check("an unknown value is an error", (pcall(BossStep.define, { lfie = 1 })), false)
    end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
