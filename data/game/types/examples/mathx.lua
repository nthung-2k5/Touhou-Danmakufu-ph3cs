--!strict
-- The maths library of the old language, as a script uses it (checked against the typed stubs by the luau_types test).
local Mathx = require("@std/math/mathx")
local Color = require("@std/core/color")
local Matrix = require("@std/math/matrix")
local Geometry = require("@std/math/geometry")
local Enums = require("@std/core/enums")

return {
  mainLoop = function()
    local x, y = Mathx.rotate2D(10, 0, 45, 0, 0)
    local heading = Mathx.angleBetween(0, 0, x, y)
    local turn = Mathx.angularDistance(heading, 270)
    local point = Mathx.interpolate({ 0, 0 }, { 100, 50 }, 0.5, Enums.LerpType.Smooth)
    local hue = Color.hsvToRgb(heading, 255, 255)
    local packed = Color.argbToHex(255, hue.r, hue.g, hue.b)
    local view = Matrix.lookAtLH({ x = 0, y = 0, z = -10 }, { x = 0, y = 0, z = 0 }, { x = 0, y = 1, z = 0 })
    local ahead = Matrix.transformVector({ x = 0, y = 0, z = 0 }, view)
    local hit = Geometry.lineCircle(0, 0, 100, 0, 8, 50, 4, 6)
    print(turn, point[1], packed, ahead.z, hit, Mathx.prandInt(1, 6))
    yield()
  end,
}
