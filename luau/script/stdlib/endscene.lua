--@kind single
--@stage false

-- What comes up when a script run from the script list is over (the original's Default_EndScene.txt): the last picture of the stage
-- (the engine keeps it as the background layer's backdrop) dimmed behind three choices - save a replay, stop, or play it again. The
-- engine starts it (there is no title, so the script list does not show it) and reads its decision from Dnh_SetSceneResult:
-- 1 = leave, 2 = play again.
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Stage = require("@std/stage")
local Menus = require("@std/textmenu")
local ReplayScenes = require("@std/replayscenes")

local CHOICE_SAVE_REPLAY, CHOICE_RETRY = 1, 3

return {
  mainLoop = function()
    native.Dnh_SetSceneResult(0)

    -- The stage area dims down while the rest of the picture stays as it was
    local playfield = Objects.Sprite2D.new {
      layer = Enums.RenderLayer.Stage,
      renderPriority = 0.02,
      blendMode = Enums.BlendMode.Alpha,
      color = Types.rgb(0, 0, 0),
    }
    playfield.destRect = Stage.frame() -- (no picture: a plain black quad)

    local menu = Menus.TextMenu.new({ "リプレイを保存", "再生終了", "最初からやり直す" }, 48, 32)
    local frames = 0

    while true do
      playfield.alpha = math.min(frames * 255 // 60, 150)
      frames = frames + 1

      local choice = menu:update()
      if choice then
        local last = replay.lastRun()
        if choice == CHOICE_SAVE_REPLAY and last then
          menu:delete()
          ReplayScenes.save(last.scriptName, "")
          native.Dnh_SetSceneResult(1)
        else
          native.Dnh_SetSceneResult(choice == CHOICE_RETRY and 2 or 1)
        end

        script.close()
        return
      end

      yield()
    end
  end,
}
