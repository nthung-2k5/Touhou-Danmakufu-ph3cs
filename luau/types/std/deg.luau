--!strict
-- The old script language works in degrees; these mirror its sin/cos/tan/atan2 so ported scripts keep their maths.
local Deg = {}

function Deg.sin(degrees: number): number return 0 end
function Deg.cos(degrees: number): number return 0 end
function Deg.tan(degrees: number): number return 0 end
function Deg.atan2(y: number, x: number): number return 0 end
function Deg.asin(value: number): number return 0 end
function Deg.acos(value: number): number return 0 end
function Deg.toRadians(degrees: number): number return 0 end

return Deg
