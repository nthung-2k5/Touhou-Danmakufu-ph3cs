--!strict
-- (internal) Turns a bullet description into the flat array the engine reads. Used by Shot.fire and obj:emit.
local Motion = require("@std/motion")
local Shape = require("@std/shape")
local Style = require("@std/style")

--- What Shot.fire and obj:emit take.
export type Spec = {
  --- A Style or a graphic id.
  style: Style.Style | number,
  --- Replaces the style's delay.
  delay: number?,
  --- One bullet by default.
  shape: Shape.Shape?,
  motion: Motion.Motion,
  --- An Enums.ShotOwner (enemy by default).
  owner: number?,
}

local BulletSpec = {}
--- The array, and how many bullets one fire makes.
function BulletSpec.encode(spec: Spec, level: number?): ({ number }, number) return {}, 0 end
return BulletSpec
