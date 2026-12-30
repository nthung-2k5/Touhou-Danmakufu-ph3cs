--!strict
-- The old script language works in degrees; these mirror its sin/cos/tan/atan2 so ported scripts keep their maths.
--
--     local x = 192 + Deg.cos(30) * 100
--     local y = 224 + Deg.sin(30) * 100   -- y goes down
local Deg = {}

--- sin of an angle in degrees.
function Deg.sin(degrees: number): number return 0 end
--- cos of an angle in degrees.
function Deg.cos(degrees: number): number return 0 end
--- tan of an angle in degrees.
function Deg.tan(degrees: number): number return 0 end
--- atan2: the heading of (x, y) from the origin, in degrees (y runs down, so 90 is straight down the screen).
function Deg.atan2(y: number, x: number): number return 0 end
--- asin, in degrees.
function Deg.asin(value: number): number return 0 end
--- acos, in degrees.
function Deg.acos(value: number): number return 0 end
--- ToRadians: degrees to radians (math.deg goes the other way).
function Deg.toRadians(degrees: number): number return 0 end

return Deg
