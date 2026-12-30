--!strict
-- What the stage framework keeps for the length of a stage: how often the player was hit or bombed (the boss scene's capture rules),
-- and the running player script. Player scripts bump the two counters: playerShootdowns, how often the player was hit since the stage began,
-- and playerBombs, how often the player used a bomb. A spell card counts as captured only if neither went up while it ran. `player` is the
-- running player script.
--
--     local State = require("@std/framework_state")
--     State.playerBombs += 1   -- a player script of your own, where its bomb starts
local State = {
  player = nil :: any,
  --- How often the player was hit since the stage began.
  playerShootdowns = 0,
  --- How often the player used a bomb.
  playerBombs = 0,
}

return State
