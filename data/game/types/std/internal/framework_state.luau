--!strict
-- What the stage framework keeps for the length of a stage: how often the player was shot down or bombed (the boss scene's capture rules),
-- and the running player script. The framework counts both itself, so scripts only read them. A spell card counts as captured only if
-- neither went up while it ran.
--
--     local State = require("@std/internal/framework_state")
--     if State.playerBombs == 0 then print("no bomb used so far") end
local State = {
  player = nil :: any,
  --- How often the player was shot down (hit, and not saved by a bomb) since the stage began.
  playerShootdowns = 0,
  --- How often the player used a bomb since the stage began.
  playerBombs = 0,
}

return State
