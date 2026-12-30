--!strict
-- Random numbers inside a bullet description: each bullet draws its own from the stage's random generator when it is fired.
--   Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() }

export type Range = { min: number, max: number }

local Rng = {}
--- A number in [min, max], drawn per bullet.
function Rng.range(min: number, max: number): Range return nil :: any end
--- An angle in [0, 360], drawn per bullet.
function Rng.angle(): Range return nil :: any end
--- True for what Rng.range made.
function Rng.isRange(value: any): boolean return false end
return Rng
