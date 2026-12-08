--!strict
-- Input actions: what the player does (shot, bomb, focus, move), by name instead of by key. A replay records the keys behind them,
-- so actions replay too.
--
--   local Actions = require("@std/actions")
--   if Actions.down("shot") then ... end        -- pressed this frame or held
--   if Actions.pressed("bomb") then ... end     -- pressed this frame

local Actions = {}

--- The virtual key behind each action (shot, bomb, focus, left, right, up, down, ok, cancel, pause). A game may point an action at
--- another virtual key, or add actions of its own.
Actions.keys = {} :: { [string]: number }

--- Pressed this frame, or held.
function Actions.down(action: string): boolean return nil :: any end

--- Pressed this frame (not held from before).
function Actions.pressed(action: string): boolean return nil :: any end

--- Held from an earlier frame (not pressed just now).
function Actions.held(action: string): boolean return nil :: any end

--- Let go this frame.
function Actions.released(action: string): boolean return nil :: any end

return Actions
