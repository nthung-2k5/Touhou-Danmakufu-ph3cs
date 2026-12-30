--@kind stage
--@title Object owner check
--@text Test stage of object_owner_check: tasks and signal connections that belong to a drawn object end with it

-- Run by tests/runners/RunStageTest.cmake (object_owner_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and
-- the summary line the test looks for.
local Objects = require("@std/draw/objects")
local Signal = require("@std/core/signal")
local Flow = require("@std/core/flow")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local DS = require("@std/bullets/ds")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

return {
  mainLoop = function()
    -- spawn: the task and what it spawns end with the object
    local title = Objects.Sprite2D.new()
    check("a new object is there", title.isDeleted, false)
    local frames, childFrames = 0, 0
    local pulse = title:spawn(function()
      task.spawn(function()
        while true do childFrames += 1 yield() end
      end)
      while true do frames += 1 yield() end
    end)
    task.wait(5)
    check("the task runs while the object is there", frames >= 4 and childFrames >= 3, true)
    title:delete()
    check("deleted", title.isDeleted, true)
    local seen, seenChild = frames, childFrames
    task.wait(5)
    check("its task stopped", frames, seen)
    check("and the task that one spawned", childFrames, seenChild)
    check("the task is done", pulse:isDone(), true)

    -- ownTask, and an object already gone
    local label = Objects.Text.new { content = "x" }
    local after = 0
    task.spawn(function()
      label:ownTask()
      while true do after += 1 yield() end
    end)
    task.wait(3)
    check("an owned task runs while the object is there", after >= 2, true)
    label:delete()
    local counted = after
    task.wait(3)
    check("ownTask ends the task with the object", after, counted)
    local ran = false
    task.spawn(function()
      title:ownTask() -- (already deleted)
      ran = true
    end)
    task.wait(3)
    check("ownTask of a deleted object ends there", ran, false)

    -- A stage object numbered like a drawn one is another owner
    local mesh = Objects.Mesh.new()
    local shot = Shot.fireOne(100, 100, { style = DS.BALL_S_RED, motion = Motion.linear { speed = 0, angle = 90 } })
    local shotFrames, meshFrames = 0, 0
    shot:spawn(function() while true do shotFrames += 1 yield() end end)
    mesh:spawn(function() while true do meshFrames += 1 yield() end end)
    task.wait(3)
    check("both run", meshFrames >= 2 and shotFrames >= 2, true)
    mesh:delete()
    local meshSeen, shotSeen = meshFrames, shotFrames
    task.wait(3)
    check("the mesh's task stopped", meshFrames, meshSeen)
    check("the shot's task did not", shotFrames > shotSeen, true)
    shot:delete()

    -- deleted is something to wait for
    local panel = Objects.Primitive2D.new()
    local waited = task.spawn(function() Flow.await(panel.deleted) end)
    task.wait(2)
    check("still waiting", waited:isDone(), false)
    panel:delete()
    task.wait(2)
    check("done once deleted", waited:isDone(), true)

    -- A signal connection that belongs to a drawn object
    local hit = Signal.new()
    local calls = 0
    local badge = Objects.Sprite2D.new()
    hit:connect(function() calls += 1 end, badge)
    hit:fire()
    badge:delete()
    hit:fire()
    check("a listener is dropped with its object", calls, 1)
    check("and disconnected", hit:listenerCount(), 0)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
