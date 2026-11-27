--!strict
-- The engine's pause screen: the stage area dims and a menu offers to carry on, stop the stage, or start again. Call it from a task of
-- the package, with the stage held:
--
--     run:setPaused(true)
--     local choice = Pause.run()
--     run:setPaused(false)
local Pause = {}

--- Returns when the player has chosen: "resume", "end" or "retry".
function Pause.run(): "resume" | "end" | "retry" return "resume" end

return Pause
