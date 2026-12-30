--!strict
-- Type-checked by the luau_types test: 2D objects are placed with {x, y}, 3D ones with {x, y, z}.
local Objects = require("@std/draw/objects")
local Types = require("@std/core/types")

local sprite = Objects.Sprite2D.new { position = Types.vec2(100, 50), scale = Types.vec2(2, 2) }
sprite.position = Types.vec2(sprite.position.x + 1, sprite.position.y)
sprite.scale = Types.vec3(1, 1, 1) -- a Vec3 is also a Vec2: its z is left out
local label = Objects.Text.new {}
label.position = Types.vec2(10, 10)
local quad = Objects.Primitive2D.new { vertexCount = 3 }
quad.scale = Types.vec2(0.5, 0.5)

local card = Objects.Sprite3D.new {}
card.position = Types.vec3(0, 0, 100)
local depth: number = card.position.z + card.scale.z
print(depth)
