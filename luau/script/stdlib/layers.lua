-- Named draw layers: where something is drawn, by name instead of by a layer and a render priority number.
--
--   local Layers = require("@std/layers")
--   Layers.define("bomb", Enums.RenderLayer.World, 0.59)   -- once, by the game (or the player script)
--   local flash = Objects.Sprite2D.new { drawLayer = "effects" }
--
-- A name stands for one of the three layers (Enums.RenderLayer) and the render priority inside it (0.0 to 1.0). The names below come
-- with the engine, at the priorities the original gave those things; a game adds its own, or moves these, with Layers.define.
local Enums = require("@std/enums")

local Layers = {}

local named = {}

-- Gives `name` a layer and a render priority within it (0.0 to 1.0). Objects already drawn on the name keep where they were.
function Layers.define(name, layer, priority)
  assert(type(name) == "string", "a draw layer's name is a string")
  assert(priority >= 0 and priority <= 1, "a render priority is from 0.0 to 1.0")
  named[name] = { layer = layer, priority = priority }
end

-- The layer and render priority of `name`; an error if there is no such name.
function Layers.get(name)
  local entry = named[name]
  if not entry then error("no draw layer named " .. tostring(name) .. " (Layers.define makes one)", 3) end
  return entry.layer, entry.priority
end

-- True if `name` has been defined.
function Layers.has(name) return named[name] ~= nil end

local World = Enums.RenderLayer.World
Layers.define("background", World, 0.20)
Layers.define("player", World, 0.30)
Layers.define("enemies", World, 0.40)
Layers.define("items", World, 0.40)
Layers.define("bullets", World, 0.50)
Layers.define("effects", World, 0.60) -- above the bullets, under the HUD (the default player's effects)

return Layers
