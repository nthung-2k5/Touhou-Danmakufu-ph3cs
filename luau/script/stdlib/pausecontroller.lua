-- The pause key of a stage run from the script list (the original's STG scene did this with Default_Pause.txt): the stage is held and
-- the pause menu comes up - carry on, stop (back to the script list), or start the stage again. The engine loads this beside the stage
-- and ticks it even while the stage is held; a package that starts stages (Stages.start) handles the key itself and does not get it.
local Enums = require("@std/enums")
local Player = require("@std/player")
local Pause = require("@std/pause")

local LEAVE, RETRY = 1, 2 -- what StageScene reads from Dnh_SetSceneResult once the stage is over

return {
  mainLoop = function()
    while true do
      if Player.getKeyState(Enums.VirtualKey.Pause) == Enums.KeyState.Push then
        stage.setPaused(true)
        local choice = Pause.run()

        if choice == "resume" then
          stage.setPaused(false)
        else
          native.Dnh_SetSceneResult(choice == "retry" and RETRY or LEAVE)
          stage.setPaused(false)
          stage.close() -- the stage ends at once; the scene acts on the answer
        end
      end
      yield()
    end
  end,
}
