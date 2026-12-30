--!strict
-- (internal) Turns a bullet description into the flat array the engine reads. Used by Shot.fire and obj:emit.
--
--     local values, count = BulletSpec.encode({ style = DS.BALL_S_RED, motion = Motion.linear { speed = 3 } })
--
-- Errors: an unknown program, a motion or shape that is not one, and uniforms or a group without a program raise an error at the
-- caller.
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Style = require("@std/bullets/style")
local Program = require("@std/bullets/program")

--- What Shot.fire and obj:emit take.
export type Spec = {
  --- A Style or a graphic id.
  style: Style.Style | number,
  --- Replaces the style's delay.
  delay: number?,
  --- One bullet by default.
  shape: Shape.Shape?,
  motion: Motion.Motion?,
  --- An Enums.ShotOwner (enemy by default).
  owner: number?,
  --- A bullet program that drives the bullets (in place of the motion's later changes). With one, `motion` may be left out:
  --- the bullets start at rest.
  program: Program.Program?,
  --- The program's batch uniforms, by name: a number, a boolean, a Style or { x, y [, z] }.
  uniforms: { [string]: any }?,
  --- A group whose group uniforms the bullets read (a new one of their own by default).
  group: Program.Group?,
}

local BulletSpec = {}
--- The array, and how many bullets one fire makes.
function BulletSpec.encode(spec: Spec, level: number?): ({ number }, number) return {}, 0 end
return BulletSpec
