-- The old script language works in degrees; these mirror its sin/cos/tan/atan2 so ported scripts keep their maths.
local Deg = {}

local TO_RAD = math.pi / 180.0
local TO_DEG = 180.0 / math.pi

function Deg.sin(degrees) return math.sin(degrees * TO_RAD) end
function Deg.cos(degrees) return math.cos(degrees * TO_RAD) end
function Deg.tan(degrees) return math.tan(degrees * TO_RAD) end
function Deg.atan2(y, x) return math.atan2(y, x) * TO_DEG end
function Deg.asin(value) return math.asin(value) * TO_DEG end
function Deg.acos(value) return math.acos(value) * TO_DEG end
function Deg.toRadians(degrees) return degrees * TO_RAD end

return Deg
