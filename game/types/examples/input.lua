--!strict
-- The input and window functions, as a script uses them (checked against the typed stubs by the luau_types test).
local Input = require("@std/engine/input")
local Enums = require("@std/core/enums")
local System = require("@std/engine/system")

local EXTRA = Enums.VirtualKey.FirstStageKey

return {
  initialize = function()
    Input.addVirtualKey(EXTRA, Enums.Key.F, Enums.GamepadButton.West)
    if not Input.addReplayTarget(EXTRA) then print("no place left for another replay key") end
    Input.setSkipKey(Enums.Key.LeftShift)

    local key, pad = Input.virtualKeyMapping(EXTRA)
    print(key, pad)

    System.setWindowTitle(System.configWindowTitle() .. " - stage 1")
    System.setUnfocusedProcessing(true)
    local width, height = System.monitorSize()
    print(width, height)
  end,

  mainLoop = function()
    while true do
      local x, y = Input.mousePosition()
      if Input.mouseState(Enums.MouseButton.Left) == Enums.KeyState.Push then print("click", x, y, Input.mouseWheel()) end
      if Input.keyState(Enums.Key.Space) == Enums.KeyState.Hold then Input.setVirtualKeyState(Enums.VirtualKey.Bomb, Enums.KeyState.Push) end
      if Input.virtualKeyState(EXTRA) == Enums.KeyState.Push then print("extra key") end
      yield()
    end
  end,
}
