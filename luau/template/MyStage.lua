--@kind stage
--@title MyStage
--@text A stage

-- A stage: mainLoop is the stage's timeline. Wait with task.wait(n), start boss fights with Script.start and finish with
-- Stage.closeStage().
local DS = require("@std/ds")
local Shot = require("@std/shot")
local Stage = require("@std/stage")

return {
  mainLoop = function()
    task.wait(60)

    -- Shots can be fired from anywhere: here, a falling line every half second for ten seconds
    for _ = 1, 20 do
      for x = 40, Stage.frameWidth() - 1, 60 do
        Shot.createA1(x, 0, 2, 90, DS.RICE_S_BLUE, 10)
      end

      task.wait(30)
    end

    task.wait(120)
    Stage.closeStage()
  end,
}
