--!strict
-- Input actions: what the player does (shot, bomb, focus, move), by name instead of by key. A replay records the keys behind them,
-- so actions replay too.
--
--   local Actions = require("@std/engine/actions")
--   if Actions.down("shot") then ... end        -- pressed this frame or held
--   if Actions.pressed("bomb") then ... end     -- pressed this frame
--
-- The menu keys (ok, cancel, pause and the four directions) are actions too. Input.virtualKeyState reads a virtual key itself.
--
-- Errors: an action name that does not exist raises an error at the caller.

local Actions = {}

--- The virtual key behind each action (shot, bomb, focus, left, right, up, down, ok, cancel, pause). A game may point an action at
--- another virtual key, or add actions of its own.
Actions.keys = {} :: { [string]: number }

--- The state of the key behind `action` this frame, as an Enums.KeyState (Free, Push, Hold, Pull).
function Actions.state(action: string): number return 0 end

--- Pressed this frame, or held.
function Actions.down(action: string): boolean return nil :: any end

--- Pressed this frame (not held from before).
function Actions.pressed(action: string): boolean return nil :: any end

--- Held from an earlier frame (not pressed just now).
function Actions.held(action: string): boolean return nil :: any end

--- Let go this frame.
function Actions.released(action: string): boolean return nil :: any end

--- Not pressed, and not let go just now either.
function Actions.free(action: string): boolean return nil :: any end

return Actions
