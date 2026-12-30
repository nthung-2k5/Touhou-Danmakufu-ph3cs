# @std/math/mathx

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/math/mathx")`

The maths of the old script language that Luau's own math library does not have: angle helpers, distances, rotations, easing and
interpolation, a few special functions and a random generator that replays do not depend on. Angles are in degrees (the old
language's convention); the functions that also exist for radians have a `Rad` twin. A lerp type is an Enums.LerpType.

```lua
local angle = Mathx.angleBetween(boss.x, boss.y, player.x, player.y)
local turn = Mathx.angularDistance(boss.directionAngle, angle)   -- the short way round
boss.directionAngle = Mathx.normalizeAngle(boss.directionAngle + turn * 0.1)
```

## Functions

- `Mathx.normalizeAngle(angle: number): number` - NormalizeAngle: the angle in [0, 360).
- `Mathx.normalizeAngleRad(angle: number): number` - NormalizeAngleR: the angle in [0, 2pi).
- `Mathx.angularDistance(from: number, to: number): number` - AngularDistance: how far to turn from `from` to `to` by the short way, in (-180, 180].
- `Mathx.angularDistanceRad(from: number, to: number): number` - AngularDistanceR: in (-pi, pi].
- `Mathx.reflectAngle(ray: number, surface: number): number` - ReflectAngle: the heading of a ray travelling at `ray` after it bounces off a surface lying along `surface`.
- `Mathx.reflectAngleRad(ray: number, surface: number): number` - ReflectAngleR: reflectAngle in radians.
- `Mathx.distance(x1: number, y1: number, x2: number, y2: number): number` - The distance between two points.
- `Mathx.distanceSq(x1: number, y1: number, x2: number, y2: number): number` - The square of the distance between two points (cheaper, for comparing).
- `Mathx.angleBetween(x1: number, y1: number, x2: number, y2: number): number` - dottheta / rdottheta: the heading from the first point to the second (y runs down, so 90 is straight down the screen).
- `Mathx.angleBetweenRad(x1: number, y1: number, x2: number, y2: number): number` - rdottheta: angleBetween in radians.
- `Mathx.rotate2D(x: number, y: number, angle: number, ox: number?, oy: number?): (number, number)` - Rotate2D: (x, y) turned by `angle` degrees about (ox, oy) (the origin by default). Returns the new x, y.
- `Mathx.rotate3D(x: number, y: number, z: number, angleX: number, angleY: number, angleZ: number, ox: number?, oy: number?, oz: number?): (number, number, number)` - Rotate3D: (x, y, z) turned about the x, y and z axes (degrees) about (ox, oy, oz). Returns the new x, y, z.
- `Mathx.direction(angle: number, length: number?): (number, number)` - The unit vector pointing at `angle` degrees, times `length` (1 by default): returns x, y. 0 is +x, 90 is +y (down the screen); quarter turns are exact (direction(90) is 0, 1). Mathx.angleBetween(0, 0, x, y) is the way back.
- `Mathx.directionRad(angle: number, length: number?): (number, number)` - direction for an angle in radians.
- `Mathx.sincos(angle: number): (number, number)` - sincos / rsincos: the sine and the cosine in one call.
- `Mathx.sincosRad(angle: number): (number, number)` - rsincos: sincos of an angle in radians.
- `Mathx.cbrt(x: number): number` - cbrt: the cube root, negative for a negative x.
- `Mathx.nroot(x: number, n: number): number` - nroot: the n-th root of x (1 when n is 0, as in the old language).
- `Mathx.erf(x: number): number` - The error function.
- `Mathx.gamma(x: number): number` - The gamma function (a factorial for whole numbers).
- `Mathx.ease(lerpType: number, x: number): number` - The fraction x (0..1) as a lerp type bends it (Linear if the type is unknown).
- `Mathx.interpolateModulate(a: number, b: number, c: number, x: number): number` - Interpolate_Modulate: linear with a wobble of strength c added.
- `Mathx.interpolateOvershoot(a: number, b: number, c: number, x: number): number` - Interpolate_Overshoot: linear with a single bulge of strength c in the middle.
- `Mathx.interpolateQuadraticBezier(a: number, b: number, c: number, x: number): number` - Interpolate_QuadraticBezier: from a to b, bent towards the control point c.
- `Mathx.interpolateCubicBezier(a: number, b: number, c1: number, c2: number, x: number): number` - Interpolate_CubicBezier: from a to b, bent towards the control points c1 and c2. (The original's formula is not a Bezier curve, so this is the standard one.)
- `Mathx.interpolateHermite(sx: number, sy: number, ex: number, ey: number, startLength: number, startAngle: number, endLength: number, endAngle: number, x: number): (number, number)` - Interpolate_Hermite: the point at x of the Hermite curve from (sx, sy) to (ex, ey) whose tangents have the given lengths and headings (degrees) at the two ends. Returns x, y.
- `Mathx.interpolatePacked(a: number, b: number, x: number, lerpType: number?): number` - Interpolate_X_PackedInt: a and b are colours packed into 32 bits (4 bytes); each byte goes from a's to b's on its own.
- `Mathx.interpolateAngle(a: number, b: number, x: number, lerpType: number?): number` - Interpolate_X_Angle / _AngleR: an angle (degrees / radians) to another by the short way, kept in [0, 360) / [0, 2pi).
- `Mathx.interpolateAngleRad(a: number, b: number, x: number, lerpType: number?): number` - Interpolate_X_AngleR: interpolateAngle in radians.
- `Mathx.prand(min: number, max: number): number` - prand: a real number in [min, max] from a generator of its own that a replay does not record, for things that do not change the game (particles, background motion). Anything that does must use Stage.rand.
- `Mathx.prandInt(min: number, max: number): number` - prand_int: an integer in [min, max] from the same generator.
- `Mathx.prandSeed(seed: number)` - psrand: restarts that generator from `seed`.
- `Mathx.prandCount(): number` - count_prand / reset_count_prand: how many numbers prand and prandInt gave since the count was last reset.
- `Mathx.resetPrandCount()` - reset_count_prand: starts prandCount again from 0.
- `Mathx.isNan(x: number): boolean` - Float_IsNan
- `Mathx.isInf(x: number): boolean` - Float_IsInf: either infinity.
- `Mathx.signOf(x: number): number` - Float_GetSign: 1 or -1 by the sign bit (-0 gives -1).
- `Mathx.copySign(magnitude: number, sign: number): number` - Float_CopySign: `magnitude` with the sign of `sign` (C's copysign).
- `Mathx.classify(x: number): number` - Float_Classify: what kind of number x is, a Mathx.FloatType.
