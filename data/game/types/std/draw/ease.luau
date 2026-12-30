--!strict
-- Easing curves: functions of a fraction t (0 at the start, 1 at the end) that bend it, so that a change speeds up, slows down,
-- overshoots or bounces. Tweens take one (@std/draw/tween), and so does anything that blends by a fraction:
--
--     Tween.to(title, { alpha = 0 }, 30, { ease = Ease.outCubic })
--     local x = startX + (endX - startX) * Ease.inOutSine(frame / 60)
--
-- Every curve gives 0 at 0 and 1 at 1; back and elastic go past 0 and 1 on the way. `in` curves start slowly, `out` curves end
-- slowly, `inOut` do both. Any function of t is a curve too. Ease.fromLerp gives the curve of an Enums.LerpType (those of moveTo).

--- A curve: t from 0 to 1 in, the bent fraction out.
export type Easing = (t: number) -> number

local Ease = {}

--- No bending: the same speed all the way (LerpType.Linear).
function Ease.linear(t: number): number return 0 end
--- Speeds up, then slows down (LerpType.Smooth).
function Ease.smooth(t: number): number return 0 end
--- Like smooth, gentler at both ends (LerpType.Smoother).
function Ease.smoother(t: number): number return 0 end
--- t squared: starts slow (LerpType.Accelerate).
function Ease.inQuad(t: number): number return 0 end
--- Ends slow (LerpType.Decelerate).
function Ease.outQuad(t: number): number return 0 end
--- Slow at both ends.
function Ease.inOutQuad(t: number): number return 0 end
--- t cubed: starts slower than inQuad (LerpType.CubicIn).
function Ease.inCubic(t: number): number return 0 end
--- Ends slower than outQuad (LerpType.CubicOut).
function Ease.outCubic(t: number): number return 0 end
--- Slow at both ends, more than inOutQuad.
function Ease.inOutCubic(t: number): number return 0 end
--- t to the fourth.
function Ease.inQuart(t: number): number return 0 end
--- The quart curve turned around: ends very slow.
function Ease.outQuart(t: number): number return 0 end
--- Quart at both ends.
function Ease.inOutQuart(t: number): number return 0 end
--- t to the fifth.
function Ease.inQuint(t: number): number return 0 end
--- The quint curve turned around.
function Ease.outQuint(t: number): number return 0 end
--- Quint at both ends.
function Ease.inOutQuint(t: number): number return 0 end
--- A quarter of a cosine wave: starts gently (LerpType.SineIn).
function Ease.inSine(t: number): number return 0 end
--- Ends gently (LerpType.SineOut).
function Ease.outSine(t: number): number return 0 end
--- Gentle at both ends.
function Ease.inOutSine(t: number): number return 0 end
--- Almost still at first, then very fast.
function Ease.inExpo(t: number): number return 0 end
--- Very fast, then almost still.
function Ease.outExpo(t: number): number return 0 end
--- Almost still at both ends.
function Ease.inOutExpo(t: number): number return 0 end
--- A quarter circle: starts slow, ends steep.
function Ease.inCirc(t: number): number return 0 end
--- Starts steep, ends slow.
function Ease.outCirc(t: number): number return 0 end
--- Circular at both ends.
function Ease.inOutCirc(t: number): number return 0 end
--- Pulls back a little before it goes (below 0 at first).
function Ease.inBack(t: number): number return 0 end
--- Goes a little past the end, then settles back (above 1 near the end).
function Ease.outBack(t: number): number return 0 end
--- Pulls back, then goes past and settles.
function Ease.inOutBack(t: number): number return 0 end
--- A spring wound up before it lets go (swings around 0).
function Ease.inElastic(t: number): number return 0 end
--- A spring that overshoots and settles at the end (swings around 1).
function Ease.outElastic(t: number): number return 0 end
--- Wound up, then overshooting.
function Ease.inOutElastic(t: number): number return 0 end
--- Bounces before it leaves.
function Ease.inBounce(t: number): number return 0 end
--- Drops and bounces to rest at the end.
function Ease.outBounce(t: number): number return 0 end
--- Bounces at both ends.
function Ease.inOutBounce(t: number): number return 0 end
--- The curve of an Enums.LerpType (the one moveTo uses); linear for a number that is none.
function Ease.fromLerp(lerpType: number): Easing return nil :: any end
--- A curve from what a script gave: a function as it is, an Enums.LerpType number by fromLerp, nil as linear. Errors otherwise.
function Ease.resolve(curve: (Easing | number)?): Easing return nil :: any end

return Ease
