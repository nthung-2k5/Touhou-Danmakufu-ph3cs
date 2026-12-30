--@kind stage
--@title MyStage
--@text A stage

-- A stage: mainLoop is the stage's timeline. Wait with task.wait(n), start boss fights with Script.start and finish with
-- Stage.closeStage().
local DS = require("@std/bullets/ds")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local Stage = require("@std/game/stage")

return {
  mainLoop = function()
    task.wait(60)

    -- Shots can be fired from anywhere: here, a falling line every half second for ten seconds
    local falling = { style = DS.RICE_S_BLUE, delay = 10, motion = Motion.linear{ speed = 2, angle = 90 } }
    for _ = 1, 20 do
      for x = 40, Stage.frameWidth() - 1, 60 do
        Shot.fire(x, 0, falling)
      end

      task.wait(30)
    end

    task.wait(120)
    Stage.closeStage()
  end,
}
