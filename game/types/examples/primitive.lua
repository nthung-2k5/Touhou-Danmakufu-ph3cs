--!strict
-- Type-checked by the luau_types test: a primitive's vertices through prim[i], the vertex arrays and the index list.
local Objects = require("@std/draw/objects")
local Types = require("@std/core/types")

local quad = Objects.Primitive2D.new { vertexCount = 4 }
quad.positions:set({ Types.vec3(0, 0), Types.vec3(64, 0), Types.vec3(0, 64), Types.vec3(64, 64) })
quad.uvs:set({ Types.uv(0, 0), Types.uv(1, 0), Types.uv(0, 1), Types.uv(1, 1) })
quad.colors:fill(Types.rgba(255))
quad.indices:set({ 1, 2, 3, 3, 2, 4 })
quad.positions[1] = Types.vec3(-8, -8)
quad[2] = { color = Types.rgba(255, 0, 0) }

local corner: Types.Vec3 = quad.positions[4]
local vertex = quad[1]
local count: number = #quad.positions + #quad.indices:get()
for i, position in quad.positions do
  print(i, position.x + corner.x, vertex.color, count)
end

local tube = Objects.Primitive3D.new { vertexCount = 3 }
tube.normals:fill(Types.vec3(0, 0, -1))
local firstTwo: { Types.Vec3 } = tube.normals:get(1, 2)
print(#firstTwo)
