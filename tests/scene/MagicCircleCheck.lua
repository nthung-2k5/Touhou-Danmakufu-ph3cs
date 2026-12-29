--@kind stage
--@title Magic circle check
--@text Test stage of magic_circle_check: a spell card has a magic circle only when its step starts one

-- Run by tests/collision/RunCollisionTest.cmake (magic_circle_check in tests/CMakeLists.txt). The engine draws no circle itself; the one
-- here is ExRumia's, which the templates have too. It plays one sound when it appears and one when the card is captured, so the sounds
-- are counted. Prints one PASS or FAIL line per check and the summary line the test
-- looks for.
local Boss = require("@std/bossscene")
local Sound = require("@std/sound")
local Flow = require("@std/flow")
local MagicCircle = require("script/ExRumia/MagicCircle")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local used, gained = 0, 0
local playSe = Sound.playSe
Sound.playSe = function(path, ...)
  if string.find(path, "seUseSpellCard", 1, true) then used += 1 end
  if string.find(path, "seGetSpellCardBonus", 1, true) then gained += 1 end
  return playSe(path, ...)
end

-- A step that lasts 20 frames, with a circle or without. spell "late": it becomes a spell card after 10 frames, from a task of the boss,
-- as ExRumia's does.
local function step(spell, circle)
  local Step = Boss.BossStep.define({ life = 100, timer = 10, spell = spell == true, bonus = 1000 })
  function Step:initialize()
    self.boss.x, self.boss.y = 192, 100
    if circle then self.circle = task.spawn(MagicCircle.run, self.scene) end
    if spell == "late" then
      self.boss:spawn(function()
        task.wait(10)
        self:startSpell()
      end)
    end
  end
  function Step:mainLoop()
    task.wait(20)
    self.boss.life = 0
    yield()
    self.boss:delete()
    if self.circle then Flow.await(self.circle) end
    script.close()
  end
  return Step.new()
end

-- Plays the steps, and gives how many circles appeared and how many were captured
local function fight(...)
  used, gained = 0, 0
  local results = Boss.BossScene.fight { ... }
  task.wait(3)
  return used, gained, results
end

return {
  mainLoop = function()
    local u, g, results = fight(step(true), step(true))
    check("the card was captured", results[1].captured, true)
    check("no circle unless asked for", u, 0)
    check("... and no capture sound", g, 0)

    u, g = fight(step(true, true), step(true, true))
    check("one circle for each spell card, the opening one too", u, 2)
    check("... and one capture sound", g, 2)

    u, g = fight(step("late", true))
    check("a step that becomes a spell card later has one", u, 1)
    check("... captures too", g, 1)

    u = fight(step(false, true), step(true)) -- (the fight must end, and the next step's card is not the first one's)
    check("a step that is no spell card has none", u, 0)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
  end,
}
