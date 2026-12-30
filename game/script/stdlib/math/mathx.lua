-- The maths of the old script language that Luau's own math library does not have: angle helpers, distances, rotations, easing
-- and interpolation, a few special functions and a random generator that replays do not depend on. Angles are in degrees (the
-- old language's convention); the functions that also exist for radians have a `Rad` twin.
local Mathx = {}

local PI = math.pi
local TAU = PI * 2
local TO_RAD = PI / 180
local TO_DEG = 180 / PI

-- Cuts the fraction off (towards zero), as the old language's cast to an integer does.
local function truncate(value)
  if value >= 0 then return math.floor(value) end
  return math.ceil(value)
end

-- ---- angles and distances ----

-- NormalizeAngle: the angle in [0, 360).
function Mathx.normalizeAngle(angle)
  local result = math.fmod(angle, 360)
  if result < 0 then result = result + 360 end
  return result
end

function Mathx.normalizeAngleRad(angle)
  local result = math.fmod(angle, TAU)
  if result < 0 then result = result + TAU end
  return result
end

-- AngularDistance: how far to turn from `from` to `to` by the short way, in (-180, 180].
function Mathx.angularDistance(from, to)
  local distance = Mathx.normalizeAngle(to - from)
  if distance > 180 then return distance - 360 end
  return distance
end

function Mathx.angularDistanceRad(from, to)
  local distance = Mathx.normalizeAngleRad(to - from)
  if distance > PI then return distance - TAU end
  return distance
end

-- ReflectAngle: the heading of a ray that travels at `ray` after it bounces off a surface lying along `surface`.
function Mathx.reflectAngle(ray, surface) return Mathx.normalizeAngle(2 * surface - ray) end
function Mathx.reflectAngleRad(ray, surface) return Mathx.normalizeAngleRad(2 * surface - ray) end

function Mathx.distance(x1, y1, x2, y2)
  local dx, dy = x2 - x1, y2 - y1
  return math.sqrt(dx * dx + dy * dy)
end

function Mathx.distanceSq(x1, y1, x2, y2)
  local dx, dy = x2 - x1, y2 - y1
  return dx * dx + dy * dy
end

-- dottheta / rdottheta: the heading from the first point to the second (y runs down, so 90 is straight down the screen).
function Mathx.angleBetween(x1, y1, x2, y2) return math.atan2(y2 - y1, x2 - x1) * TO_DEG end
function Mathx.angleBetweenRad(x1, y1, x2, y2) return math.atan2(y2 - y1, x2 - x1) end

-- Rotate2D: (x, y) turned by `angle` degrees about (ox, oy) (the origin by default). Returns the new x, y.
function Mathx.rotate2D(x, y, angle, ox, oy)
  ox, oy = ox or 0, oy or 0
  local s, c = math.sin(angle * TO_RAD), math.cos(angle * TO_RAD)
  x, y = x - ox, y - oy
  return ox + x * c - y * s, oy + x * s + y * c
end

-- Rotate3D: (x, y, z) turned about the x, y and z axes (degrees) about (ox, oy, oz). Returns the new x, y, z.
function Mathx.rotate3D(x, y, z, angleX, angleY, angleZ, ox, oy, oz)
  ox, oy, oz = ox or 0, oy or 0, oz or 0
  local sx, cx = math.sin(-angleX * TO_RAD), math.cos(-angleX * TO_RAD)
  local sy, cy = math.sin(-angleY * TO_RAD), math.cos(-angleY * TO_RAD)
  local sz, cz = math.sin(-angleZ * TO_RAD), math.cos(-angleZ * TO_RAD)
  local m11 = cy * cz - sx * sy * sz
  local m12 = -cx * sz
  local m13 = sy * cz + sx * cy * sz
  local m21 = cy * sz + sx * sy * cz
  local m22 = cx * cz
  local m23 = sy * sz - sx * cy * cz
  local m31 = -cx * sy
  local m32 = sx
  local m33 = cx * cy
  x, y, z = x - ox, y - oy, z - oz
  return ox + (x * m11 + y * m21 + z * m31), oy + (x * m12 + y * m22 + z * m32), oz + (x * m13 + y * m23 + z * m33)
end

-- The unit vector pointing at `angle` degrees, times `length` (1 by default): returns x, y. 0 is +x, 90 is +y (down the screen);
-- quarter turns are exact (direction(90) is 0, 1), as C#'s MathDeg.Direction.
local QUARTERS = { [0] = { 1, 0 }, [1] = { 0, 1 }, [2] = { -1, 0 }, [3] = { 0, -1 } }
function Mathx.direction(angle, length)
  length = length or 1
  if angle % 90 == 0 then
    local quarter = QUARTERS[(angle // 90) % 4]
    return quarter[1] * length, quarter[2] * length
  end
  return math.cos(angle * TO_RAD) * length, math.sin(angle * TO_RAD) * length
end
function Mathx.directionRad(angle, length)
  length = length or 1
  return math.cos(angle) * length, math.sin(angle) * length
end

-- sincos / rsincos: the sine and the cosine in one call.
function Mathx.sincos(angle) return math.sin(angle * TO_RAD), math.cos(angle * TO_RAD) end
function Mathx.sincosRad(angle) return math.sin(angle), math.cos(angle) end

-- ---- roots and special functions ----

function Mathx.cbrt(x)
  if x < 0 then return -((-x) ^ (1 / 3)) end
  return x ^ (1 / 3)
end

-- nroot: the n-th root of x (1 when n is 0, as in the old language).
function Mathx.nroot(x, n)
  if n == 0 then return 1 end
  return x ^ (1 / n)
end

-- The error function. The series with only positive terms converges everywhere, so there is no cancellation.
function Mathx.erf(x)
  if x ~= x then return x end
  local magnitude = math.abs(x)
  if magnitude > 6 then return x < 0 and -1 or 1 end
  local square = magnitude * magnitude
  local term, sum, n = magnitude, magnitude, 0
  while term > sum * 1e-17 do
    n = n + 1
    term = term * 2 * square / (2 * n + 1)
    sum = sum + term
  end
  local value = 2 / math.sqrt(PI) * math.exp(-square) * sum
  return x < 0 and -value or value
end

local LANCZOS = {
  0.99999999999980993, 676.5203681218851, -1259.1392167224028, 771.32342877765313, -176.61502916214059,
  12.507343278686905, -0.13857109526572012, 9.9843695780195716e-6, 1.5056327351493116e-7,
}

-- The gamma function (a factorial for whole numbers, exact up to 170!).
function Mathx.gamma(x)
  if x ~= x then return x end
  if x == math.floor(x) then
    if x <= 0 then return x == 0 and math.huge or 0 / 0 end
    if x > 171 then return math.huge end
    local result = 1
    for i = 2, x - 1 do result = result * i end
    return result
  end
  if x < 0.5 then return PI / (math.sin(PI * x) * Mathx.gamma(1 - x)) end
  if x > 171.7 then return math.huge end
  x = x - 1
  local sum = LANCZOS[1]
  for i = 1, 8 do sum = sum + LANCZOS[i + 1] / (x + i) end
  local t = x + 7.5
  return math.sqrt(TAU) * t ^ (x + 0.5) * math.exp(-t) * sum
end

-- ---- easing and interpolation ----
-- A lerp type is an Enums.LerpType (Linear, Smooth, Smoother, Accelerate, Decelerate, CubicIn, CubicOut, SineIn, SineOut), the
-- ones Stage objects' moveTo knows. Anything else is linear.

local Ease = require("@std/draw/ease")

-- The fraction x (0..1) as the lerp type bends it (the curves are @std/draw/ease's).
function Mathx.ease(lerpType, x)
  return Ease.fromLerp(lerpType)(x)
end

-- a + (b - a) * x, for numbers and, element by element, for lists of equal length (points, colours ...).
local function lerp(a, b, x)
  if type(a) == "table" and type(b) == "table" then
    if #a ~= #b then error(string.format("Sizes must be the same when interpolating arrays. (%d and %d)", #a, #b), 3) end
    local result = {}
    for i = 1, #a do result[i] = lerp(a[i], b[i], x) end
    return result
  end
  return a + (b - a) * x
end

-- Interpolate_X: a to b by the fraction x, eased by `lerpType` (linear by default).
function Mathx.interpolate(a, b, x, lerpType) return lerp(a, b, Mathx.ease(lerpType or 0, x)) end

-- Interpolate_Linear / _Smooth / _Smoother / _Accelerate / _Decelerate
function Mathx.interpolateLinear(a, b, x) return lerp(a, b, x) end
function Mathx.interpolateSmooth(a, b, x) return lerp(a, b, Ease.smooth(x)) end
function Mathx.interpolateSmoother(a, b, x) return lerp(a, b, Ease.smoother(x)) end
function Mathx.interpolateAccelerate(a, b, x) return lerp(a, b, Ease.inQuad(x)) end
function Mathx.interpolateDecelerate(a, b, x) return lerp(a, b, Ease.outQuad(x)) end

-- Interpolate_Modulate: linear with a wobble of strength c added.
function Mathx.interpolateModulate(a, b, c, x)
  local y = math.sin(TAU * x) / PI * 0.5
  return a + (x + y * c) * (b - a)
end

-- Interpolate_Overshoot: linear with a single bulge of strength c in the middle.
function Mathx.interpolateOvershoot(a, b, c, x)
  local y = math.sin(PI * x) / PI
  return a + (x + y * c) * (b - a)
end

-- Interpolate_QuadraticBezier: from a to b, bent towards the control point c.
function Mathx.interpolateQuadraticBezier(a, b, c, x)
  local y = 1 - x
  return a * y * y + 2 * c * x * y + b * x * x
end

-- Interpolate_CubicBezier: from a to b, bent towards the control points c1 and c2. (The original's formula is not a Bezier curve -
-- it multiplies the control points together - so this is the standard one.)
function Mathx.interpolateCubicBezier(a, b, c1, c2, x)
  local y = 1 - x
  return a * y * y * y + 3 * c1 * y * y * x + 3 * c2 * y * x * x + b * x * x * x
end

-- Interpolate_Hermite: the point at x of the Hermite curve from (sx, sy) to (ex, ey) whose tangents have the given lengths and
-- headings (degrees) at the two ends. Returns x, y.
function Mathx.interpolateHermite(sx, sy, ex, ey, startLength, startAngle, endLength, endAngle, x)
  local svx, svy = math.cos(startAngle * TO_RAD) * startLength, math.sin(startAngle * TO_RAD) * startLength
  local evx, evy = math.cos(endAngle * TO_RAD) * endLength, math.sin(endAngle * TO_RAD) * endLength
  local x2 = x * x
  local oneLess = x - 1
  local squared = oneLess * oneLess
  local ps = (1 + 2 * x) * squared
  local pe = x2 * (3 - 2 * x)
  local vs = x * squared
  local ve = x2 * oneLess
  return sx * ps + ex * pe + svx * vs + evx * ve, sy * ps + ey * pe + svy * vs + evy * ve
end

-- Interpolate_X_PackedInt: a and b are colours packed into 32 bits (4 bytes); each byte goes from a's to b's on its own.
function Mathx.interpolatePacked(a, b, x, lerpType)
  local eased = Mathx.ease(lerpType or 0, x)
  local result = 0
  for shift = 0, 24, 8 do
    local byteA = bit32.band(bit32.rshift(a, shift), 0xFF)
    local byteB = bit32.band(bit32.rshift(b, shift), 0xFF)
    if byteA ~= 0 or byteB ~= 0 then
      local value = truncate(byteA + (byteB - byteA) * eased) % 256
      result = result + value * 2 ^ shift
    end
  end
  return result
end

-- Interpolate_X_Angle / _AngleR: an angle (degrees / radians) to another by the short way, kept in [0, 360) / [0, 2pi).
function Mathx.interpolateAngle(a, b, x, lerpType)
  b = a + Mathx.angularDistance(a, b)
  return Mathx.normalizeAngle(a + (b - a) * Mathx.ease(lerpType or 0, x))
end

function Mathx.interpolateAngleRad(a, b, x, lerpType)
  b = a + Mathx.angularDistanceRad(a, b)
  return Mathx.normalizeAngleRad(a + (b - a) * Mathx.ease(lerpType or 0, x))
end

-- Interpolate_X_Array: a position x along a closed loop of values (a list): 0 is values[1], 1 is values[2] ... and it wraps round.
function Mathx.interpolateArray(values, x, lerpType)
  local count = #values
  if count == 0 then error("interpolateArray needs at least one value", 2) end
  x = math.fmod(math.fmod(x, count) + count, count)
  local from = math.floor(x)
  return lerp(values[from + 1], values[(from + 1) % count + 1], Mathx.ease(lerpType or 0, x - from))
end

-- ---- a random generator for effects ----
-- prand and friends: a generator of their own that a replay does not record, for things that do not change the game (particles,
-- background motion). Anything that does must use Stage.rand.

local state = 0x9E3779B9
do
  local ok, now = pcall(function() return os.time() end)
  if ok and type(now) == "number" then state = bit32.bxor(state, now % 4294967296) end
  if state == 0 then state = 0x9E3779B9 end
end
local prandCalls = 0

local function nextUnit()
  local x = state
  x = bit32.bxor(x, bit32.lshift(x, 13))
  x = bit32.bxor(x, bit32.rshift(x, 17))
  x = bit32.bxor(x, bit32.lshift(x, 5))
  state = x
  return x / 4294967296
end

-- A real number in [min, max].
function Mathx.prand(min, max)
  prandCalls = prandCalls + 1
  return min + (max - min) * nextUnit()
end

-- An integer in [min, max].
function Mathx.prandInt(min, max)
  prandCalls = prandCalls + 1
  min = truncate(min)
  max = truncate(max)
  return truncate(min + (max + 0.9999999 - min) * nextUnit())
end

-- Restarts the sequence from `seed`.
function Mathx.prandSeed(seed)
  seed = math.floor(seed)
  local low = seed % 4294967296
  local high = math.floor(seed / 4294967296) % 4294967296
  state = bit32.bxor(high, low)
  if state == 0 then state = 0x9E3779B9 end
end

-- count_prand / reset_count_prand: how many numbers prand and prandInt gave since the count was last reset.
function Mathx.prandCount() return prandCalls end
function Mathx.resetPrandCount() prandCalls = 0 end

-- ---- Float_* ----
-- Numbers are 64-bit floats, so these look at doubles (the original's results are the same for every value it could hold).

-- Float_IsNan, Float_IsInf (either infinity).
function Mathx.isNan(x) return x ~= x end
function Mathx.isInf(x) return x == math.huge or x == -math.huge end

-- Float_GetSign: 1 or -1 by the sign bit, so -0 gives -1 (and a NaN gives its own sign bit).
function Mathx.signOf(x)
  if x > 0 then return 1 elseif x < 0 then return -1 end
  -- zero or NaN: read the sign bit (the top bit of the last byte, little-endian)
  return string.byte(string.pack("<d", x), 8) >= 128 and -1 or 1
end

-- Float_CopySign: `magnitude` with the sign of `sign` (C's copysign). The upstream description reads the other way round; the
-- arguments are named here so the call says which is which.
function Mathx.copySign(magnitude, sign)
  local size = math.abs(magnitude)
  return Mathx.signOf(sign) < 0 and -size or size
end

-- Float_Classify: what kind of number x is, a Mathx.FloatType.
Mathx.FloatType = { Zero = 0, Normal = 1, Subnormal = 2, Infinity = 3, NaN = 4 }
local SMALLEST_NORMAL = 2.2250738585072014e-308
function Mathx.classify(x)
  if x ~= x then return Mathx.FloatType.NaN end
  if x == 0 then return Mathx.FloatType.Zero end
  local size = math.abs(x)
  if size == math.huge then return Mathx.FloatType.Infinity end
  if size < SMALLEST_NORMAL then return Mathx.FloatType.Subnormal end
  return Mathx.FloatType.Normal
end

return Mathx
