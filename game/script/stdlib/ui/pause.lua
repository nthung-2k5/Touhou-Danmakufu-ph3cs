-- The pause screen of Default_Pause.txt: the stage is held (the package freezes it), its area dims, and a menu offers to carry on,
-- stop the stage, or start again. Call it from a task of the package; it returns when the player has chosen:
--
--   run:setPaused(true)
--   local choice = Pause.run()      -- "resume" | "end" | "retry"
--   run:setPaused(false)
local Actions = require("@std/engine/actions")
local Types = require("@std/core/types")
local Objects = require("@std/draw/objects")
local Stage = require("@std/game/stage")
local TextMenu = require("@std/ui/textmenu").TextMenu


local Pause = {}

local CHOICES = { "resume", "end", "retry" }

function Pause.run()
  -- The stage area dims down (255 -> 128 over half a second in the original, the rest of the picture stays)
  local dimmer = Objects.Sprite2D.new { drawLayer = "overlay", color = Types.rgb(0, 0, 0) }
  dimmer.destRect = Stage.frame()
  dimmer.alpha = 0

  local menu = TextMenu.new({ "再開", "再生終了", "最初からやり直す" }, 48, 32)

  -- The key that paused has to be let go of first
  while not Actions.free("pause") do yield() end

  local choice
  local frames = 0
  while not choice do
    frames = frames + 1
    dimmer.alpha = math.min(frames * 128 // 30, 128)

    local picked = menu:update()
    if picked then
      choice = CHOICES[picked]
    elseif Actions.released("cancel") or Actions.released("pause") then
      choice = "resume"
    else
      yield()
    end
  end

  menu:delete()
  dimmer:delete()
  return choice
end

return Pause
