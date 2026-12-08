--!strict
-- Named draw layers: where something is drawn, by name instead of by a layer and a render priority number.
--
--     local Layers = require("@std/layers")
--     Layers.define("bomb", Enums.RenderLayer.World, 0.59)   -- once, by the game (or the player script)
--     local flash = Objects.Sprite2D.new { drawLayer = "effects" }
--
-- A name stands for one of the three layers (Enums.RenderLayer) and the render priority inside it (0.0 to 1.0). The engine defines
-- background (0.20), player (0.30), enemies and items (0.40), bullets (0.50) and effects (0.60), all on the World layer.

local Layers = {}

--- Gives `name` a layer and a render priority within it (0.0 to 1.0). Objects already drawn on the name keep where they were.
function Layers.define(name: string, layer: number, priority: number) end

--- The layer and render priority of `name`; an error if there is no such name.
function Layers.get(name: string): (number, number) return nil :: any end

--- True if `name` has been defined.
function Layers.has(name: string): boolean return nil :: any end

return Layers
