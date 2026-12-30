-- Easing curves: functions of a fraction t (0 at the start, 1 at the end) that bend it, so that a change speeds up, slows down,
-- overshoots or bounces. Tweens take one (@std/draw/tween), and so does anything that blends by a fraction:
--
--   Tween.to(title, { alpha = 0 }, 30, { ease = Ease.outCubic })
--   local x = startX + (endX - startX) * Ease.inOutSine(frame / 60)
--
-- Every curve gives 0 at 0 and 1 at 1; back and elastic go past 0 and 1 on the way. `in` curves start slowly, `out` curves end
-- slowly, `inOut` do both. Any function of t is a curve too. Ease.fromLerp gives the curve of an Enums.LerpType (those of moveTo).
local Ease = {}

local PI = math.pi
local sin, cos, sqrt = math.sin, math.cos, math.sqrt

function Ease.linear(t) return t end

-- The two of the old LERP_* types that are not one of the families below
function Ease.smooth(t) return t * t * (3 - 2 * t) end
function Ease.smoother(t) return t * t * t * (t * (t * 6 - 15) + 10) end

-- A family from its `in` curve: out is the in curve turned around, inOut the in curve on the first half and out on the second
local function family(name, inCurve)
  local function outCurve(t) return 1 - inCurve(1 - t) end
  Ease["in" .. name] = inCurve
  Ease["out" .. name] = outCurve
  Ease["inOut" .. name] = function(t)
    if t < 0.5 then return inCurve(2 * t) / 2 end
    return 1 - inCurve(2 - 2 * t) / 2
  end
end

family("Quad", function(t) return t * t end)
family("Cubic", function(t) return t * t * t end)
family("Quart", function(t) return t * t * t * t end)
family("Quint", function(t) return t * t * t * t * t end)
family("Sine", function(t) return 1 - cos(t * PI / 2) end)
Ease.outSine = function(t) return sin(t * PI / 2) end -- (the old LERP_SINEOUT, to the last bit)
family("Expo", function(t)
  if t <= 0 then return 0 end
  return 2 ^ (10 * t - 10)
end)
family("Circ", function(t) return 1 - sqrt(math.max(0, 1 - t * t)) end)

-- back: pulls back a little before going (the out curve goes a little past the end)
local BACK = 1.70158
family("Back", function(t) return (BACK + 1) * t * t * t - BACK * t * t end)

-- elastic: a spring that settles
family("Elastic", function(t)
  if t <= 0 then return 0 end
  if t >= 1 then return 1 end
  return -(2 ^ (10 * t - 10)) * sin((10 * t - 10.75) * (2 * PI / 3))
end)

-- bounce: drops and bounces to rest (the out curve; in and inOut follow from it)
local function bounceOut(t)
  local n, d = 7.5625, 2.75
  if t < 1 / d then return n * t * t end
  if t < 2 / d then
    t -= 1.5 / d
    return n * t * t + 0.75
  end
  if t < 2.5 / d then
    t -= 2.25 / d
    return n * t * t + 0.9375
  end
  t -= 2.625 / d
  return n * t * t + 0.984375
end
family("Bounce", function(t) return 1 - bounceOut(1 - t) end)

-- The curves of Enums.LerpType, by number
local LERP = {
  [0] = Ease.linear,
  [1] = Ease.smooth,
  [2] = Ease.smoother,
  [3] = Ease.inQuad, -- Accelerate
  [4] = Ease.outQuad, -- Decelerate
  [5] = Ease.inCubic,
  [6] = Ease.outCubic,
  [7] = Ease.inSine,
  [8] = Ease.outSine,
}

-- The curve of an Enums.LerpType (the one moveTo uses); linear for a number that is none.
function Ease.fromLerp(lerpType) return LERP[lerpType] or Ease.linear end

-- A curve from what a script gave: a function as it is, an Enums.LerpType number by fromLerp, nil as linear.
function Ease.resolve(curve)
  if curve == nil then return Ease.linear end
  if type(curve) == "function" then return curve end
  if type(curve) == "number" then return Ease.fromLerp(curve) end
  error("an easing is a function of t or an Enums.LerpType, not " .. typeof(curve), 3)
end

return Ease
