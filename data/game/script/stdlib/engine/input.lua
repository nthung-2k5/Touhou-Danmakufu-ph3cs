-- The keyboard, the mouse and the virtual keys behind them (GetKeyState, GetMouseX ..., AddVirtualKey, SetSkipModeKey).
--
--   local Input = require("@std/engine/input")
--   local Enums = require("@std/core/enums")
--   if Input.keyState(Enums.Key.Space) == Enums.KeyState.Push then ... end
--   local x, y = Input.mousePosition()                      -- in the picture the game draws (640x480 by default)
--   Input.addVirtualKey(Enums.VirtualKey.FirstStageKey, Enums.Key.F, Enums.GamepadButton.West)
--
-- A "virtual key" is a button of the game (Enums.VirtualKey: the arrows, Ok, Shot, Bomb ...) that a keyboard key and a gamepad button
-- stand for. What the keyboard and the mouse say directly (keyState, mouseState, the mouse position) is NOT recorded in a replay, so a
-- stage that decides anything by it plays back differently; use the virtual keys for that (@std/engine/actions, Input.virtualKeyState, and
-- Input.addReplayTarget for the ones you make up).
local Input = {}

-- GetKeyState: a keyboard key (Enums.Key) as an Enums.KeyState (Free, Push, Pull, Hold).
function Input.keyState(key) return native.Dnh_Input_GetKeyState(key) end

-- GetMouseState: a mouse button (Enums.MouseButton) as an Enums.KeyState.
function Input.mouseState(button) return native.Dnh_Input_GetMouseState(button) end

-- GetMouseX / GetMouseY: where the mouse is in the picture the game draws (y down). Outside 0..width / 0..height when it is over the
-- bars round the picture or off the window.
function Input.mouseX() return native.Dnh_Input_GetMouseX() end
function Input.mouseY() return native.Dnh_Input_GetMouseY() end
function Input.mousePosition() return native.Dnh_Input_GetMouseX(), native.Dnh_Input_GetMouseY() end

-- GetMouseMoveZ: how far the wheel turned this frame.
function Input.mouseWheel() return native.Dnh_Input_GetMouseMoveZ() end

-- GetVirtualKeyState: a virtual key (Enums.VirtualKey, or one added with addVirtualKey) as an Enums.KeyState. For the keys of the stage
-- this is what a replay recorded, when one plays.
function Input.virtualKeyState(key) return native.Stg_Input_GetVirtualKeyState(key) end

-- SetVirtualKeyState: makes the key read as `state` (an Enums.KeyState) for the rest of this frame; the next frame it is what the
-- keyboard says again. Not recorded.
function Input.setVirtualKeyState(key, state) native.Dnh_Input_SetVirtualKeyState(key, state) end

-- GetVirtualKeyMapping: the keyboard key (Enums.Key) and gamepad button (Enums.GamepadButton) the virtual key is bound to; nil for
-- whichever is not bound.
function Input.virtualKeyMapping(key)
  local _, scancode, pad = native.Dnh_Input_GetVirtualKeyMapping(key)
  return scancode >= 0 and scancode or nil, pad >= 0 and pad or nil
end

-- AddVirtualKey: binds a virtual key to a keyboard key and a gamepad button (either may be nil). A key of your own is numbered from
-- Enums.VirtualKey.FirstStageKey (a stage key) or FirstPlayerKey (a player key); an engine key (Enums.VirtualKey.Shot ...) is rebound.
-- The binding lasts until the game is closed.
function Input.addVirtualKey(key, keyboardKey, gamepadButton)
  native.Dnh_Input_AddVirtualKey(key, keyboardKey or 0, gamepadButton or -1)
end

-- AddReplayTargetVirtualKey: the key is recorded in replays and played back from them, like the arrows and Shot are. Up to 7 keys; they
-- take their place in a replay in the order they are added, so a script has to add the same keys in the same order every time. Returns
-- false if the key is recorded already (the engine's own nine are) or no place is left.
function Input.addReplayTarget(key) return native.Dnh_Input_AddReplayTargetVirtualKey(key) ~= 0 end

-- SetSkipModeKey: the keyboard key that runs the game at the skip rate while it is held (Left Ctrl at the start; nil for none).
function Input.setSkipKey(key) native.Dnh_Input_SetSkipModeKey(key or 0) end

return Input
