# @std/draw/ease

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/draw/ease")`

Easing curves: functions of a fraction t (0 at the start, 1 at the end) that bend it, so that a change speeds up, slows down,
overshoots or bounces. Tweens take one (@std/draw/tween), and so does anything that blends by a fraction:

```lua
Tween.to(title, { alpha = 0 }, 30, { ease = Ease.outCubic })
local x = startX + (endX - startX) * Ease.inOutSine(frame / 60)
```

Every curve gives 0 at 0 and 1 at 1; back and elastic go past 0 and 1 on the way. `in` curves start slowly, `out` curves end
slowly, `inOut` do both. Any function of t is a curve too. Ease.fromLerp gives the curve of an Enums.LerpType (those of moveTo).

## Functions

- `Ease.linear(t: number): number` - No bending: the same speed all the way (LerpType.Linear).
- `Ease.smooth(t: number): number` - Speeds up, then slows down (LerpType.Smooth).
- `Ease.smoother(t: number): number` - Like smooth, gentler at both ends (LerpType.Smoother).
- `Ease.inQuad(t: number): number` - t squared: starts slow (LerpType.Accelerate).
- `Ease.outQuad(t: number): number` - Ends slow (LerpType.Decelerate).
- `Ease.inOutQuad(t: number): number` - Slow at both ends.
- `Ease.inCubic(t: number): number` - t cubed: starts slower than inQuad (LerpType.CubicIn).
- `Ease.outCubic(t: number): number` - Ends slower than outQuad (LerpType.CubicOut).
- `Ease.inOutCubic(t: number): number` - Slow at both ends, more than inOutQuad.
- `Ease.inQuart(t: number): number` - t to the fourth.
- `Ease.outQuart(t: number): number` - The quart curve turned around: ends very slow.
- `Ease.inOutQuart(t: number): number` - Quart at both ends.
- `Ease.inQuint(t: number): number` - t to the fifth.
- `Ease.outQuint(t: number): number` - The quint curve turned around.
- `Ease.inOutQuint(t: number): number` - Quint at both ends.
- `Ease.inSine(t: number): number` - A quarter of a cosine wave: starts gently (LerpType.SineIn).
- `Ease.outSine(t: number): number` - Ends gently (LerpType.SineOut).
- `Ease.inOutSine(t: number): number` - Gentle at both ends.
- `Ease.inExpo(t: number): number` - Almost still at first, then very fast.
- `Ease.outExpo(t: number): number` - Very fast, then almost still.
- `Ease.inOutExpo(t: number): number` - Almost still at both ends.
- `Ease.inCirc(t: number): number` - A quarter circle: starts slow, ends steep.
- `Ease.outCirc(t: number): number` - Starts steep, ends slow.
- `Ease.inOutCirc(t: number): number` - Circular at both ends.
- `Ease.inBack(t: number): number` - Pulls back a little before it goes (below 0 at first).
- `Ease.outBack(t: number): number` - Goes a little past the end, then settles back (above 1 near the end).
- `Ease.inOutBack(t: number): number` - Pulls back, then goes past and settles.
- `Ease.inElastic(t: number): number` - A spring wound up before it lets go (swings around 0).
- `Ease.outElastic(t: number): number` - A spring that overshoots and settles at the end (swings around 1).
- `Ease.inOutElastic(t: number): number` - Wound up, then overshooting.
- `Ease.inBounce(t: number): number` - Bounces before it leaves.
- `Ease.outBounce(t: number): number` - Drops and bounces to rest at the end.
- `Ease.inOutBounce(t: number): number` - Bounces at both ends.
- `Ease.fromLerp(lerpType: number): Easing` - The curve of an Enums.LerpType (the one moveTo uses); linear for a number that is none.
- `Ease.resolve(curve: (Easing | number)?): Easing` - A curve from what a script gave: a function as it is, an Enums.LerpType number by fromLerp, nil as linear. Errors otherwise.

## Type `Easing`

A curve: t from 0 to 1 in, the bent fraction out.
