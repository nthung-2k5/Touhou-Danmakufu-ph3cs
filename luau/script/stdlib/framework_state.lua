-- What the stage framework keeps for the length of a stage: how often the player was shot down or bombed (the boss scene's capture
-- rules), which it counts itself, and the player script that is running.
local State = {
  player = nil,         -- the running player script
  playerShootdowns = 0, -- how often the player was shot down since the stage began
  playerBombs = 0,      -- how often the player used a bomb
}

-- A stage is starting: forget the last one.
function State.reset()
  State.player = nil
  State.playerShootdowns = 0
  State.playerBombs = 0
end

return State
