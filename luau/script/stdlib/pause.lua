-- The pause screen of Default_Pause.txt: the stage is held (the package freezes it), its area dims, and a menu offers to carry on,
-- stop the stage, or start again. Call it from a task of the package; it returns when the player has chosen:
--
--   run:setPaused(true)
--   local choice = Pause.run()      -- "resume" | "end" | "retry"
--   run:setPaused(false)
local Types = require("@std/types")
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Player = require("@std/player")
local Stage = require("@std/stage")
local TextMenu = require("@std/textmenu").TextMenu

local KeyState, VirtualKey = Enums.KeyState, Enums.VirtualKey

local Pause = {}

local CHOICES = { "resume", "end", "retry" }

function Pause.run()
  -- The stage area dims down (255 -> 128 over half a second in the original, the rest of the picture stays)
  local dimmer = Objects.Sprite2D.new { layer = Enums.RenderLayer.Stage, renderPriority = 0.02, color = Types.rgb(0, 0, 0) }
  dimmer.destRect = Stage.frame()
  dimmer.alpha = 0

  local menu = TextMenu.new({ "再開", "再生終了", "最初からやり直す" }, 48, 32)

  -- The key that paused has to be let go of first
  while Player.getKeyState(VirtualKey.Pause) ~= KeyState.Free do yield() end

  local choice
  local frames = 0
  while not choice do
    frames = frames + 1
    dimmer.alpha = math.min(frames * 128 // 30, 128)

    local picked = menu:update()
    if picked then
      choice = CHOICES[picked]
    elseif Player.getKeyState(VirtualKey.Cancel) == KeyState.Pull or Player.getKeyState(VirtualKey.Pause) == KeyState.Pull then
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
