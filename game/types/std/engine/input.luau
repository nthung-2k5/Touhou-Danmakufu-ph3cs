--!strict
-- The keyboard, the mouse and the virtual keys behind them (GetKeyState, GetMouseX ..., AddVirtualKey, SetSkipModeKey).
--
--     local Input = require("@std/engine/input")
--     local Enums = require("@std/core/enums")
--     if Input.keyState(Enums.Key.Space) == Enums.KeyState.Push then ... end
--     local x, y = Input.mousePosition()
--
-- What the keyboard and the mouse say directly is NOT recorded in a replay: a stage that decides anything by it plays back differently.
-- Use the virtual keys for that.
local Input = {}

--- GetKeyState: a keyboard key (Enums.Key) as an Enums.KeyState (Free, Push, Pull, Hold).
function Input.keyState(key: number): number return 0 end
--- GetMouseState: a mouse button (Enums.MouseButton) as an Enums.KeyState.
function Input.mouseState(button: number): number return 0 end
--- GetMouseX / GetMouseY: where the mouse is in the picture the game draws (y down). Outside 0..width / 0..height over the bars round the picture or off the window.
function Input.mouseX(): number return 0 end
--- GetMouseY: see mouseX.
function Input.mouseY(): number return 0 end
--- GetMouseX and GetMouseY at once.
function Input.mousePosition(): (number, number) return 0, 0 end
--- GetMouseMoveZ: how far the wheel turned this frame.
function Input.mouseWheel(): number return 0 end

--- GetVirtualKeyState: a virtual key (Enums.VirtualKey, or one added with addVirtualKey) as an Enums.KeyState. For the keys of the stage this is what a replay recorded, when one plays.
function Input.virtualKeyState(key: number): number return 0 end
--- SetVirtualKeyState: makes the key read as `state` (an Enums.KeyState) for the rest of this frame; the next frame it is what the keyboard says again. Not recorded.
function Input.setVirtualKeyState(key: number, state: number): () end
--- GetVirtualKeyMapping: the keyboard key (Enums.Key) and gamepad button (Enums.GamepadButton) the virtual key is bound to; nil for whichever is not bound.
function Input.virtualKeyMapping(key: number): (number?, number?) return nil, nil end
--- AddVirtualKey: binds a virtual key to a keyboard key and a gamepad button (either may be nil). A key of your own is numbered from Enums.VirtualKey.FirstStageKey (a stage key) or FirstPlayerKey (a player key); an engine key is rebound. The binding lasts until the game is closed.
function Input.addVirtualKey(key: number, keyboardKey: number?, gamepadButton: number?): () end
--- AddReplayTargetVirtualKey: the key is recorded in replays and played back from them. Up to 7 keys, in the order they are added (a script has to add the same keys in the same order every time). False if the key is recorded already or no place is left.
function Input.addReplayTarget(key: number): boolean return false end
--- SetSkipModeKey: the keyboard key that runs the game at the skip rate while it is held (Left Ctrl at the start; nil for none).
function Input.setSkipKey(key: number?): () end

return Input
