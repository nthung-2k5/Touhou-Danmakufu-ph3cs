--!strict
-- The maths of the old script language that Luau's own math library does not have: angle helpers, distances, rotations, easing and
-- interpolation, a few special functions and a random generator that replays do not depend on. Angles are in degrees (the old
-- language's convention); the functions that also exist for radians have a `Rad` twin. A lerp type is an Enums.LerpType.
--
--     local angle = Mathx.angleBetween(boss.x, boss.y, player.x, player.y)
--     local turn = Mathx.angularDistance(boss.directionAngle, angle)   -- the short way round
--     boss.directionAngle = Mathx.normalizeAngle(boss.directionAngle + turn * 0.1)
local Mathx = {}

--- NormalizeAngle: the angle in [0, 360).
function Mathx.normalizeAngle(angle: number): number return 0 end
--- NormalizeAngleR: the angle in [0, 2pi).
function Mathx.normalizeAngleRad(angle: number): number return 0 end
--- AngularDistance: how far to turn from `from` to `to` by the short way, in (-180, 180].
function Mathx.angularDistance(from: number, to: number): number return 0 end
--- AngularDistanceR: in (-pi, pi].
function Mathx.angularDistanceRad(from: number, to: number): number return 0 end
--- ReflectAngle: the heading of a ray travelling at `ray` after it bounces off a surface lying along `surface`.
function Mathx.reflectAngle(ray: number, surface: number): number return 0 end
--- ReflectAngleR: reflectAngle in radians.
function Mathx.reflectAngleRad(ray: number, surface: number): number return 0 end
--- The distance between two points.
function Mathx.distance(x1: number, y1: number, x2: number, y2: number): number return 0 end
--- The square of the distance between two points (cheaper, for comparing).
function Mathx.distanceSq(x1: number, y1: number, x2: number, y2: number): number return 0 end
--- dottheta / rdottheta: the heading from the first point to the second (y runs down, so 90 is straight down the screen).
function Mathx.angleBetween(x1: number, y1: number, x2: number, y2: number): number return 0 end
--- rdottheta: angleBetween in radians.
function Mathx.angleBetweenRad(x1: number, y1: number, x2: number, y2: number): number return 0 end
--- Rotate2D: (x, y) turned by `angle` degrees about (ox, oy) (the origin by default). Returns the new x, y.
function Mathx.rotate2D(x: number, y: number, angle: number, ox: number?, oy: number?): (number, number) return 0, 0 end
--- Rotate3D: (x, y, z) turned about the x, y and z axes (degrees) about (ox, oy, oz). Returns the new x, y, z.
function Mathx.rotate3D(x: number, y: number, z: number, angleX: number, angleY: number, angleZ: number, ox: number?, oy: number?, oz: number?): (number, number, number) return 0, 0, 0 end
--- The unit vector pointing at `angle` degrees, times `length` (1 by default): returns x, y. 0 is +x, 90 is +y (down the screen); quarter turns are exact (direction(90) is 0, 1). Mathx.angleBetween(0, 0, x, y) is the way back.
function Mathx.direction(angle: number, length: number?): (number, number) return 0, 0 end
--- direction for an angle in radians.
function Mathx.directionRad(angle: number, length: number?): (number, number) return 0, 0 end
--- sincos / rsincos: the sine and the cosine in one call.
function Mathx.sincos(angle: number): (number, number) return 0, 0 end
--- rsincos: sincos of an angle in radians.
function Mathx.sincosRad(angle: number): (number, number) return 0, 0 end

--- cbrt: the cube root, negative for a negative x.
function Mathx.cbrt(x: number): number return 0 end
--- nroot: the n-th root of x (1 when n is 0, as in the old language).
function Mathx.nroot(x: number, n: number): number return 0 end
--- The error function.
function Mathx.erf(x: number): number return 0 end
--- The gamma function (a factorial for whole numbers).
function Mathx.gamma(x: number): number return 0 end

--- The fraction x (0..1) as a lerp type bends it (Linear if the type is unknown).
function Mathx.ease(lerpType: number, x: number): number return 0 end
--- Interpolate_X: a to b by the fraction x, eased by `lerpType` (linear by default). a and b are numbers or lists of numbers of the same length (points, colours ...); a list gives a list.
function Mathx.interpolate<T>(a: T, b: T, x: number, lerpType: number?): T return a end
--- Interpolate_Linear / _Smooth / _Smoother / _Accelerate / _Decelerate
function Mathx.interpolateLinear<T>(a: T, b: T, x: number): T return a end
--- Interpolate_Smooth: eases in and out.
function Mathx.interpolateSmooth<T>(a: T, b: T, x: number): T return a end
--- Interpolate_Smoother: eases in and out, more gently at the ends.
function Mathx.interpolateSmoother<T>(a: T, b: T, x: number): T return a end
--- Interpolate_Accelerate: starts slow, ends fast.
function Mathx.interpolateAccelerate<T>(a: T, b: T, x: number): T return a end
--- Interpolate_Decelerate: starts fast, ends slow.
function Mathx.interpolateDecelerate<T>(a: T, b: T, x: number): T return a end
--- Interpolate_Modulate: linear with a wobble of strength c added.
function Mathx.interpolateModulate(a: number, b: number, c: number, x: number): number return 0 end
--- Interpolate_Overshoot: linear with a single bulge of strength c in the middle.
function Mathx.interpolateOvershoot(a: number, b: number, c: number, x: number): number return 0 end
--- Interpolate_QuadraticBezier: from a to b, bent towards the control point c.
function Mathx.interpolateQuadraticBezier(a: number, b: number, c: number, x: number): number return 0 end
--- Interpolate_CubicBezier: from a to b, bent towards the control points c1 and c2. (The original's formula is not a Bezier curve, so this is the standard one.)
function Mathx.interpolateCubicBezier(a: number, b: number, c1: number, c2: number, x: number): number return 0 end
--- Interpolate_Hermite: the point at x of the Hermite curve from (sx, sy) to (ex, ey) whose tangents have the given lengths and headings (degrees) at the two ends. Returns x, y.
function Mathx.interpolateHermite(sx: number, sy: number, ex: number, ey: number, startLength: number, startAngle: number, endLength: number, endAngle: number, x: number): (number, number) return 0, 0 end
--- Interpolate_X_PackedInt: a and b are colours packed into 32 bits (4 bytes); each byte goes from a's to b's on its own.
function Mathx.interpolatePacked(a: number, b: number, x: number, lerpType: number?): number return 0 end
--- Interpolate_X_Angle / _AngleR: an angle (degrees / radians) to another by the short way, kept in [0, 360) / [0, 2pi).
function Mathx.interpolateAngle(a: number, b: number, x: number, lerpType: number?): number return 0 end
--- Interpolate_X_AngleR: interpolateAngle in radians.
function Mathx.interpolateAngleRad(a: number, b: number, x: number, lerpType: number?): number return 0 end
--- Interpolate_X_Array: a position x along a closed loop of values (a list): 0 is values[1], 1 is values[2] ... and it wraps round.
function Mathx.interpolateArray<T>(values: { T }, x: number, lerpType: number?): T return values[1] end

--- prand: a real number in [min, max] from a generator of its own that a replay does not record, for things that do not change the game (particles, background motion). Anything that does must use Stage.rand.
function Mathx.prand(min: number, max: number): number return 0 end
--- prand_int: an integer in [min, max] from the same generator.
function Mathx.prandInt(min: number, max: number): number return 0 end
--- psrand: restarts that generator from `seed`.
function Mathx.prandSeed(seed: number): () end
--- count_prand / reset_count_prand: how many numbers prand and prandInt gave since the count was last reset.
function Mathx.prandCount(): number return 0 end
--- reset_count_prand: starts prandCount again from 0.
function Mathx.resetPrandCount(): () end

--- Float_IsNan
function Mathx.isNan(x: number): boolean return false end
--- Float_IsInf: either infinity.
function Mathx.isInf(x: number): boolean return false end
--- Float_GetSign: 1 or -1 by the sign bit (-0 gives -1).
function Mathx.signOf(x: number): number return 1 end
--- Float_CopySign: `magnitude` with the sign of `sign` (C's copysign).
function Mathx.copySign(magnitude: number, sign: number): number return 0 end
--- The kinds Float_Classify tells apart.
Mathx.FloatType = { Zero = 0, Normal = 1, Subnormal = 2, Infinity = 3, NaN = 4 }
--- Float_Classify: what kind of number x is, a Mathx.FloatType.
function Mathx.classify(x: number): number return 0 end

return Mathx
