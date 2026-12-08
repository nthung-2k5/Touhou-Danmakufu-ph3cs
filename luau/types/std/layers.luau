--!strict
-- Named draw layers: where an object is drawn, by name. Each name says which space it is drawn in, whether the 2D camera moves it,
-- and where it sits among the other names of its space. Objects take a name (drawLayer); render-to-texture and hidden bands take
-- names too (@std/rendertexture).
--
--     Layers.define("bomb", { above = "bullets" })                  -- once, by the game (or the player script)
--     Layers.define("cutin", { below = "hud", camera = false })
--     local flash = Objects.Sprite2D.new { drawLayer = "bomb" }
--
-- Spaces, drawn in this order: "background" (behind the stage frame, screen pixels), "frame" (the stage frame, its own pixels; 3D
-- objects use the 3D camera, `camera` is about the 2D one) and "screen" (over everything, screen pixels). The engine's names, bottom
-- to top: backdrop, panel, panel.text (background); background .. background.top, player and magiccircle, enemies and items, bullets, effects,
-- effects.top (moved by the 2D camera), hud, hud.top (not moved) (frame); overlay, menu, menu.highlight, transition (screen).

export type Space = "background" | "frame" | "screen"

export type DefineOptions = {
  --- Put it just above this name (in its space)...
  above: string?,
  --- ... or just below this one.
  below: string?,
  --- Must be the space of the name it is put next to, if given.
  space: Space?,
  --- Frame only: whether the 2D camera moves it (by default, what the name it is put next to does).
  camera: boolean?,
}

--- A name (that layer alone), or `from` .. `to` (either left out: the bottom or the top of the space), or all of a `space`.
export type Range = string | { from: string?, to: string?, space: Space? }

local Layers = {}

--- Makes the draw layer `name` above or below an existing one. Defining it again the same way does nothing; another way, or no room left, is an error.
function Layers.define(name: string, options: DefineOptions) end

--- True if `name` has been made.
function Layers.has(name: string): boolean return nil :: any end

--- The space of `name` and whether the 2D camera moves it; an error if there is no such name.
function Layers.describe(name: string): (Space, boolean) return nil :: any end

--- True if `a` is drawn under `b` (same space only). Names drawn together (enemies, items) are neither.
function Layers.isBelow(a: string, b: string): boolean return nil :: any end

return Layers
