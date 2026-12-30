--@kind stage
--@title Primitive vertices check
--@text Test stage of primitive_vertices_check: a primitive's vertices through prim[i], the vertex arrays and the index list

-- Run by tests/runners/RunStageTest.cmake (primitive_vertices_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per
-- check and the summary line the test looks for. It reads back what the engine keeps, compares it with the old per-vertex calls, and
-- compares what is drawn.
local Objects = require("@std/draw/objects")
local Layers = require("@std/draw/layers")
local RenderTexture = require("@std/draw/rendertexture")
local Texture = require("@std/draw/texture")
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local function errors(name, f, fragment)
  local ok, err = pcall(f)
  check(name, not ok and string.find(tostring(err), fragment, 1, true) ~= nil, true)
end

local TARGET = "primitive_vertices_check"

local function picture(layer)
  RenderTexture.render(TARGET, layer, true)
  yield() -- (carried out at the end of the frame)
  yield()
  return Texture.encode(TARGET, nil, Enums.ImageFormat.Bmp)
end

local function v3(v) return if v then string.format("%g %g %g", v.x, v.y, v.z) else "nil" end
local function uv(v) return if v then string.format("%g %g", v.u, v.v) else "nil" end
local function rgba(v) return if v then string.format("%d %d %d %d", v.r, v.g, v.b, v.a) else "nil" end
local function list(t) return table.concat(t, " ") end

-- A square of 64 pixels at (x, y) on `layer`, as two triangles of a triangle list.
local CORNERS = { Types.vec3(0, 0), Types.vec3(64, 0), Types.vec3(0, 64), Types.vec3(64, 64) }

return {
  mainLoop = function()
    check("the render target is made", RenderTexture.create(TARGET), true)
    Layers.define("prims", { above = "overlay" })
    local blank = picture("prims")

    -- The arrays read back what they set, counted from 1, and agree with the old calls, which count from 0
    local quad = Objects.Primitive2D.new { drawLayer = "prims", position = Types.vec3(100, 100, 0), vertexCount = 4 }
    check("new vertices: position", v3(quad.positions[4]), "0 0 0")
    check("new vertices: colour", rgba(quad.colors[1]), "255 255 255 255")
    check("#positions is the vertex count", #quad.positions, 4)
    quad.positions:set(CORNERS)
    check("set then read one", v3(quad.positions[2]), "64 0 0")
    check("the old getVertex counts from 0", v3(quad:getVertex(1).position), "64 0 0")
    quad:setVertexPosition(3, 64, 65, 0)
    check("the old setter shows in the array", v3(quad.positions[4]), "64 65 0")
    quad.positions[4] = Types.vec3(64, 64)
    local all = {}
    for i, p in quad.positions do all[i] = v3(p) end
    check("for over the array", table.concat(all, ","), "0 0 0,64 0 0,0 64 0,64 64 0")
    check("get from, count", v3(quad.positions:get(2, 2)[2]), "0 64 0")

    quad.uvs:set({ Types.uv(0, 0), Types.uv(1, 0), Types.uv(0, 1), Types.uv(1, 1) })
    check("uvs", uv(quad.uvs[4]), "1 1")
    quad.colors:fill(Types.rgba(10, 20, 30, 40))
    check("fill", rgba(quad.colors[3]), "10 20 30 40")
    check("the old getVertex sees the colour", quad:getVertex(2).alpha, 40)
    quad.colors[1] = Types.rgba(300, -5, 127.6, 255)
    check("colour parts are kept to 0..255 and rounded", rgba(quad.colors[1]), "255 0 128 255")

    -- prim[i]: the whole vertex; writing one sets the parts it has
    local vertex = quad[2]
    check("prim[i] position", v3(vertex.position), "64 0 0")
    check("prim[i] uv", uv(vertex.uv), "1 0")
    check("prim[i] colour", rgba(vertex.color), "10 20 30 40")
    quad[2] = { color = Types.rgba(255) }
    check("writing a part leaves the rest", v3(quad.positions[2]) .. " / " .. rgba(quad.colors[2]), "64 0 0 / 255 255 255 255")

    -- Out of range
    errors("past the last vertex", function() return quad.positions[5] end, "vertices 5 to 5 of a primitive with 4")
    errors("vertex 0", function() quad.colors[0] = Types.rgba(0) end, "vertices 0 to 0")
    errors("set runs past the end", function() quad.positions:set(CORNERS, 2) end, "vertices 2 to 5")
    errors("a negative vertex count", function() quad.vertexCount = -1 end, "vertexCount must be a whole number")
    check("a vertex count above the most", (function()
      local big = Objects.Primitive2D.new { vertexCount = 70000 }
      local n = #big.positions
      big:delete()
      return n
    end)(), 65536)

    -- The index list
    check("no list: the vertices in order", list(quad.indices:get()), "1 2 3 4")
    quad.indices:set({ 1, 2, 3, 3, 2, 4 })
    check("a list of our own", list(quad.indices:get()), "1 2 3 3 2 4")
    check("#indices", #quad.indices, 6)
    errors("an index that is not a vertex", function() quad.indices:set({ 1, 5, 2 }) end, "not one of the primitive's 4")
    check("a rejected list changes nothing", list(quad.indices:get()), "1 2 3 3 2 4")

    -- Drawn: the square of two triangles from four shared vertices draws as the same square made the old way, from six
    quad.colors:fill(Types.rgba(255))
    local square = picture("prims")
    check("the square is seen", square ~= blank, true)
    quad.indices:reset()
    check("reset: in order again", list(quad.indices:get()), "1 2 3 4")
    local triangle = picture("prims") -- (a triangle list of 4 vertices: one triangle, the fourth vertex left over)
    check("without the list only one triangle is drawn", triangle ~= square, true)
    quad:delete()

    local old = Objects.Primitive2D.new { drawLayer = "prims", position = Types.vec3(100, 100, 0), vertexCount = 6 }
    for i, corner in { 1, 2, 3, 3, 2, 4 } do
      local p = CORNERS[corner]
      old:setVertexPosition(i - 1, p.x, p.y, p.z)
    end
    check("the old way draws the same square", picture("prims"), square)

    -- Making the vertex count smaller than the list needs drops the list
    old.indices:set({ 6, 5, 4, 3, 2, 1 })
    old.vertexCount = 3
    check("a list past the new end is dropped", list(old.indices:get()), "1 2 3")
    old:delete()

    -- 3D: normals
    local tube = Objects.Primitive3D.new { vertexCount = 2 }
    check("normals at first", v3(tube.normals[1]), "0 0 1")
    tube.normals:set({ Types.vec3(1, 0, 0), Types.vec3(0, -1, 0) })
    check("normals set", v3(tube.normals[2]), "0 -1 0")
    check("a 2D primitive has no normals", Objects.Primitive2D.new {}.normals, nil)
    tube:delete()

    -- A deleted primitive reads nothing
    check("a deleted primitive's vertex", tube.positions[1], nil)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
