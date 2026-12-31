--@kind package
--@title MyPackage
--@text A title, one stage, an end screen
--@stage false

-- A package: a whole game made of screens. It is not a stage itself: it starts one with Stages.start whenever it needs one, and draws
-- everything else (title, end screen) with render objects. This one plays MyStage.lua: copy that file with it.
--
-- To run it at once, start the engine with this file: `th_dnh_ph3cs script/MyScript/MyPackage.lua`, or the VS Code task "run script".
-- To make it a game of its own, name it in th_dnh.def ([package] scriptPath). Left out to stay short: replays and a pause screen, which
-- script/ExRumia/ExRumiaPackage.lua has.
local Enums = require("@std/core/enums")
local Flow = require("@std/core/flow")
local Stages = require("@std/game/stages")
local TextMenu = require("@std/ui/textmenu").TextMenu

local STAGE = script.directory() .. "MyStage.lua"

-- Shows a heading over a menu and waits for the answer: the number of the entry (from 1)
local function ask(heading, labels)
  local text = TextMenu.makeText(heading, 48, 120, 40)
  local menu = TextMenu.new(labels, 48, 320)

  local choice = menu:update()
  while not choice do
    yield()
    choice = menu:update()
  end

  menu:delete()
  text:delete()
  return choice
end

-- Plays the stage with the default player: true if it was cleared
local function playStage()
  local run = Stages.start(STAGE)
  Flow.await(run)
  task.wait(30)
  return run:result() == Enums.StageResult.Cleared
end

return {
  mainLoop = function()
    while ask("MyPackage", { "Start", "Quit" }) == 1 do
      local answer
      repeat
        local cleared = playStage()
        answer = ask(cleared and "Stage Clear!" or "Game Over", { "Retry", "Title", "Quit" })
      until answer ~= 1

      if answer == 3 then break end
    end
    script.close() -- the package is over: the engine leaves it
  end,
}
