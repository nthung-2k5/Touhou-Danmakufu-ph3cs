--!strict
-- Where the bullets of one fire go: their count and angles (added to the motion's angle), how far from the fire point they start,
-- and `stack` copies of each, each `stackSpeed` faster.
--   Shape.ring{ n = 24 }   Shape.spread{ n = 5, arc = 60 }   Shape.ring{ n = 12, stack = 3, stackSpeed = 0.5, radius = 16 }
--
-- Errors: an `n` or `stack` that is not a whole number of at least 1 raises an error.

export type Options = {
  n: number?,
  arc: number?,
  angle: number?,
  radius: number?,
  stack: number?,
  stackSpeed: number?,
}

export type Shape = {
  --- How many bullets one fire makes.
  count: (self: Shape) -> number,
}

local Shape = {}
--- One bullet (the default), turned by `angle`.
function Shape.single(options: Options?): Shape return nil :: any end
--- `n` bullets evenly around a circle, the first at `angle`.
function Shape.ring(options: Options): Shape return nil :: any end
--- `n` bullets fanned over `arc` degrees, centred on `angle`.
function Shape.spread(options: Options): Shape return nil :: any end
Shape.SINGLE = (nil :: any) :: Shape
return Shape
