--!strict
-- What the stage framework keeps for the length of a stage: how often the player was hit or bombed (the boss scene's capture rules),
-- and the running player script. Player scripts bump the two counters.
local State = {
  player = nil :: any,
  --- How often the player was hit since the stage began.
  playerShootdowns = 0,
  --- How often the player used a bomb.
  playerBombs = 0,
}

return State
