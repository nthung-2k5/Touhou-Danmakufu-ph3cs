-- Input actions: what the player does (shot, bomb, focus, move), by name instead of by key. A replay records the keys behind them,
-- so actions replay too.
--
--   local Actions = require("@std/actions")
--   if Actions.down("shot") then ... end        -- pressed this frame or held
--   if Actions.pressed("bomb") then ... end     -- pressed this frame
local Enums = require("@std/enums")

local VirtualKey, KeyState = Enums.VirtualKey, Enums.KeyState

local Actions = {}

-- The key behind each action. A game may point an action at another virtual key (one of its own, made with Input.addVirtualKey).
Actions.keys = {
  shot = VirtualKey.Shot,
  bomb = VirtualKey.Bomb,
  focus = VirtualKey.SlowMove,
  left = VirtualKey.Left,
  right = VirtualKey.Right,
  up = VirtualKey.Up,
  down = VirtualKey.Down,
  ok = VirtualKey.Ok,
  cancel = VirtualKey.Cancel,
  pause = VirtualKey.Pause,
}

local function state(action)
  local key = Actions.keys[action]
  if key == nil then error("no action named " .. tostring(action), 3) end
  return native.Stg_Input_GetVirtualKeyState(key)
end

-- Pressed this frame, or held.
function Actions.down(action)
  local s = state(action)
  return s == KeyState.Push or s == KeyState.Hold
end

-- Pressed this frame (not held from before).
function Actions.pressed(action) return state(action) == KeyState.Push end

-- Held from an earlier frame (not pressed just now).
function Actions.held(action) return state(action) == KeyState.Hold end

-- Let go this frame.
function Actions.released(action) return state(action) == KeyState.Pull end

return Actions
