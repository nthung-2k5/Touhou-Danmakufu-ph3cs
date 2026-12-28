--@kind stage
--@title Transition check
--@text Test stage of transition_check: a transition starts from the last picture of the scene before it, in its very first frame

-- Run by tests/collision/RunCollisionTest.cmake (transition_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and
-- the summary line the test looks for. The scenes are screens of one colour, looked at in the middle.
local Enums = require("@std/enums")
local Objects = require("@std/objects")
local Texture = require("@std/texture")
local Transition = require("@std/transition")
local Types = require("@std/types")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

-- A scene: the whole screen in one colour, below the transition's layer
local function scene(r, g, b)
  local screen = Objects.Sprite2D.new { drawLayer = "menu", color = Types.rgb(r, g, b) }
  screen.destRect = Types.rect(0, 0, 640, 480)
  return screen
end

-- The red, green and blue in the middle of the screen as last drawn
local function middle()
  local bmp = Texture.encode("", nil, Enums.ImageFormat.Bmp)
  local offset = string.unpack("<I4", bmp, 11)
  local width, height, _, bits = string.unpack("<i4i4I2I2", bmp, 19)
  local bytes = bits // 8
  local stride = (width * bytes + 3) // 4 * 4 -- rows are padded to 4 bytes
  local at = offset + math.abs(height) // 2 * stride + width // 2 * bytes + 1
  local b, g, r = string.byte(bmp, at, at + 2)
  return r, g, b
end

local function text(r, g, b) return string.format("%d,%d,%d", r, g, b) end

return {
  mainLoop = function()
    local scenes = { { "red", 255, 0, 0 }, { "blue", 0, 0, 255 }, { "green", 0, 255, 0 } }
    local screen = scene(255, 0, 0)

    -- Twice: the first transition must not start from an empty picture, nor the second from the picture of the first
    for i = 2, #scenes do
      local from, to = scenes[i - 1], scenes[i]
      local name = from[1] .. " to " .. to[1]
      for _ = 1, 30 do yield() end
      check(name .. ": the old scene is on screen before it", text(middle()), text(from[2], from[3], from[4]))

      screen:delete()
      screen = scene(to[2], to[3], to[4])
      Transition.fade()
      yield()
      check(name .. ": its first frame still shows the old scene", text(middle()), text(from[2], from[3], from[4]))

      yield()
      local r, g, b = middle()
      local seen = { r, g, b }
      local mixed = true
      for channel = 1, 3 do
        local old, new = from[channel + 1], to[channel + 1]
        -- mostly the old scene, some of the new one
        if old ~= new and not (math.abs(seen[channel] - old) > 0 and math.abs(seen[channel] - old) < 64) then mixed = false end
      end
      check(name .. ": the next one has begun to fade (" .. text(r, g, b) .. ")", mixed, true)

      for _ = 1, 30 do yield() end
      check(name .. ": in the end only the new scene is left", text(middle()), text(to[2], to[3], to[4]))
    end

    -- Engine-owned freeze-until-ready transition (hold -> empty screen for several frames -> new scene -> release):
    -- verifies zero black frames even when no scene objects exist between teardown and startup.
    Transition.hold()
    screen:delete()
    for frame = 1, 5 do
      yield()
      check("hold frame " .. tostring(frame) .. " stays green (never black)", text(middle()), text(0, 255, 0))
    end
    screen = scene(255, 0, 255)
    Transition.release(16)
    yield()
    yield()
    local mr, mg, mb = middle()
    check("release fades from green toward magenta", mr > 0 and mg > 0 and mg < 255 and mb > 0, true)
    for _ = 1, 30 do yield() end
    check("after release finishes only magenta is left", text(middle()), text(255, 0, 255))
    screen:delete()

    -- ResourceScope isolation: Package-scoped objects survive Stg_ResetStage, while Stage-scoped objects are cleared.
    local prev = native.Dnh_World_SetScope(0)
    local pkgObj = scene(10, 20, 30)
    native.Dnh_World_SetScope(1)
    local stgObj = scene(40, 50, 60)
    native.Dnh_World_SetScope(prev)
    native.Stg_ResetStage()
    check("package-scoped object survives Stg_ResetStage", native.Dnh_Object_IsDeleted(pkgObj.handle), 0)
    check("stage-scoped object is cleared by Stg_ResetStage", native.Dnh_Object_IsDeleted(stgObj.handle), 1)
    pkgObj:delete()

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
