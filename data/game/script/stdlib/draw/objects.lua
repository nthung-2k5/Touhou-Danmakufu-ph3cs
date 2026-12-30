-- Render objects: what a script draws with (the old ObjSprite2D, ObjPrim2D/3D, ObjMesh ...). Every class has a creator that takes
-- an optional table of properties to start with:
--
--   local sprite = Objects.Sprite2D.new { drawLayer = "effects", blendMode = BlendMode.AddRgb }
--   sprite:setTexture("script/foo/foo.png")
--   sprite.sourceRect = Types.rectFromLTRB(1, 1, 63, 63)
--   sprite.position = Types.vec3(x, y, 0)
--
-- Properties are cached here: reading one gives back what was last set (the engine has no getter for most of them).
local AssetLoad = require("@std/engine/assetload")
local Class = require("@std/core/class")
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")

local Objects = {}

local property = Class.property
local Layers = require("@std/draw/layers")
local vec3 = Types.vec3

-- A property whose value is cached in the object and pushed to the engine by `push(handle, value)`. `default` is the value
-- before it was ever set (a function for a table, so that nobody shares it).
local function pushedProperty(class, name, default, push)
  local key = "_" .. name
  property(class, name,
    function(self)
      local value = rawget(self, key)
      if value ~= nil then return value end
      if type(default) == "function" then return default() end
      return default
    end,
    function(self, value)
      rawset(self, key, value)
      push(self.handle, value)
    end)
end

local function flag(value) return value and 1 or 0 end

-- ---- the base of every render object ----

local DanmakufuObject = Class.define()
Objects.DanmakufuObject = DanmakufuObject

local function applyOptions(object, options)
  if options then
    for key, value in pairs(options) do object[key] = value end
  end
  return object
end

pushedProperty(DanmakufuObject, "position", function() return vec3(0, 0, 0) end,
  function(handle, v) native.Dnh_Object_SetPosition(handle, v.x, v.y, v.z or 0) end)

pushedProperty(DanmakufuObject, "angleX", 0, function(handle, v) native.Dnh_Object_SetAngleX(handle, v) end)
pushedProperty(DanmakufuObject, "angleY", 0, function(handle, v) native.Dnh_Object_SetAngleY(handle, v) end)
pushedProperty(DanmakufuObject, "angleZ", 0, function(handle, v) native.Dnh_Object_SetAngleZ(handle, v) end)

-- All three axes at once, in degrees: {x, y, z}
property(DanmakufuObject, "angle",
  function(self) return vec3(self.angleX, self.angleY, self.angleZ) end,
  function(self, v)
    self.angleX, self.angleY, self.angleZ = v.x, v.y, v.z or 0
  end)

pushedProperty(DanmakufuObject, "scale", function() return vec3(1, 1, 1) end,
  function(handle, v) native.Dnh_Object_SetScale(handle, v.x, v.y, v.z or 1) end)

-- The kinds drawn in 2D (Sprite2D, SpriteList2D, Primitive2D, Text, ParticleList2D) are placed with {x, y}: they are drawn flat, so a
-- depth would change nothing, and the engine is given z = 0 and a z scale of 1 whatever z a table has.
local function placed2D(class)
  property(class, "position",
    function(self) return rawget(self, "_position") or Types.vec2(0, 0) end,
    function(self, v)
      rawset(self, "_position", Types.vec2(v.x, v.y))
      native.Dnh_Object_SetPosition(self.handle, v.x, v.y, 0)
    end)
  property(class, "scale",
    function(self) return rawget(self, "_scale") or Types.vec2(1, 1) end,
    function(self, v)
      rawset(self, "_scale", Types.vec2(v.x, v.y))
      native.Dnh_Object_SetScale(self.handle, v.x, v.y, 1)
    end)
end

pushedProperty(DanmakufuObject, "color", function() return Types.rgb(255, 255, 255) end,
  function(handle, v) native.Dnh_Object_SetColor(handle, v.r, v.g, v.b) end)

pushedProperty(DanmakufuObject, "alpha", 255, function(handle, v) native.Dnh_Object_SetAlpha(handle, v) end)

pushedProperty(DanmakufuObject, "blendMode", Enums.BlendMode.Alpha,
  function(handle, v) native.Dnh_Object_SetBlendMode(handle, v) end)

-- The depth settings, only of the objects drawn in 3D (Sprite3D, Primitive3D, ParticleList3D, Trajectory3D, Mesh: 2D objects are drawn
-- without depth): whether the object writes to / is tested against the depth buffer, and which side of its triangles is not drawn
-- (an Enums.CullMode). `write` and `test` are what the engine starts the object with.
local function depthProperties(class, write, test)
  pushedProperty(class, "zWrite", write, function(handle, v) native.Dnh_Object_SetZWrite(handle, flag(v)) end)
  pushedProperty(class, "zTest", test, function(handle, v) native.Dnh_Object_SetZTest(handle, flag(v)) end)
  pushedProperty(class, "cullingMode", Enums.CullMode.None, function(handle, v) native.Dnh_Object_SetCullingMode(handle, v) end)
end

-- Where the object is drawn: a named draw layer (see @std/draw/layers), e.g. "effects". A new object is drawn with the bullets until it is
-- given one; reading it gives nil until then.
property(DanmakufuObject, "drawLayer",
  function(self) return rawget(self, "_drawLayer") end,
  function(self, name)
    local layer, order = Layers._place(name)
    rawset(self, "_drawLayer", name)
    native.Dnh_Object_SetRenderLayer(self.handle, layer, order)
  end)

-- The object's place among the others on its draw layer: a higher number is in front (any number; 0 at first). Equal ones are drawn in
-- the order they were made, unless one of the four calls below moved them. Bullets, items, enemies and the player are drawn just in
-- front of the 0s of their layer. It only decides what covers what: objects are updated in the order they were made all the same.
property(DanmakufuObject, "drawOrder",
  function(self) return native.Dnh_Object_GetDrawOrder(self.handle) end,
  function(self, order) native.Dnh_Object_SetDrawOrder(self.handle, order) end)

-- In front of / behind every other object on its layer, done once: what is made or moved later can go in front of it again. The
-- object takes the highest / lowest drawOrder there; nobody else's changes.
function DanmakufuObject:bringToFront() native.Dnh_Object_BringToFront(self.handle) end
function DanmakufuObject:sendToBack() native.Dnh_Object_SendToBack(self.handle) end

local function placeBeside(self, target, move, name)
  -- (stage objects, like enemies and shots, have handles of their own kind)
  if type(target) ~= "table" or target.bringInFrontOf == nil then
    error(name .. " needs another render object (a sprite, text, mesh ...)", 3)
  end
  if move(self.handle, target.handle) ~= 0 then rawset(self, "_drawLayer", target.drawLayer) end
end

-- Just in front of / just behind `target`, another render object, joining its layer and its drawOrder. Done once: it does not follow
-- the target afterwards. Nothing happens if the target was deleted.
function DanmakufuObject:bringInFrontOf(target) placeBeside(self, target, native.Dnh_Object_BringInFrontOf, "bringInFrontOf") end
function DanmakufuObject:sendBehind(target) placeBeside(self, target, native.Dnh_Object_SendBehind, "sendBehind") end

pushedProperty(DanmakufuObject, "visible", true, function(handle, v) native.Dnh_Object_SetVisible(handle, flag(v)) end)

-- Composes this object's position, angle and scale under another object's world transform each frame. The engine holds only a
-- weak reference: deleting the target just stops the composition. nil detaches.
property(DanmakufuObject, "relativeObject",
  function(self) return rawget(self, "_relativeObject") end,
  function(self, value)
    rawset(self, "_relativeObject", value)
    if value == nil then
      native.Dnh_Object_ResetRelativeObject(self.handle)
    else
      native.Dnh_Object_SetRelativeObject(self.handle, value.handle)
    end
  end)

-- Loads and assigns a custom shader program by file path (an action: it triggers a load).
function DanmakufuObject:setShader(path) native.Dnh_Object_SetShader(self.handle, path) end
function DanmakufuObject:resetShader() native.Dnh_Object_ResetShader(self.handle) end
-- Draws the object with a material (@std/draw/material): its shader with the material's values. True if it took it. resetShader takes it off.
function DanmakufuObject:setMaterial(material) return native.Dnh_Object_SetMaterial(self.handle, material.handle) ~= 0 end

function DanmakufuObject:delete() native.Dnh_Object_Delete(self.handle) end

-- True once the object was deleted (by delete, or at the end of the stage).
property(DanmakufuObject, "isDeleted", function(self) return native.Dnh_Object_IsDeleted(self.handle) ~= 0 end)

-- Something to wait for (Flow.await, Flow.race): done once the object is deleted (read-only).
property(DanmakufuObject, "deleted", function(self)
  return { poll = function() return native.Dnh_Object_IsDeleted(self.handle) ~= 0 end }
end)

-- How task.spawnFor and task.setOwner name a drawn object: this plus its handle (a stage object is its handle alone). The engine's
-- LuauBackend.hpp has the same number.
local DRAWN_OWNER = 2 ^ 32

-- A task that belongs to the object: fn(...) runs like task.spawn's, and ends at the wait it is in once the object is deleted, as do
-- the tasks it spawns. Returns the task's handle.
--   title:spawn(function() while true do title.alpha = ... yield() end end)
function DanmakufuObject:spawn(fn, ...) return task.spawnFor(DRAWN_OWNER + self.handle, fn, ...) end

-- The running task belongs to the object from here on (instead of the object it belonged to, if any): it ends at its next wait once
-- the object is deleted. If the object is already gone the task ends right here.
function DanmakufuObject:ownTask() task.setOwner(DRAWN_OWNER + self.handle) end

-- Obj_GetType: an Enums.ObjectType (read-only).
property(DanmakufuObject, "objectType", function(self) return native.Dnh_Object_GetType(self.handle) end)

-- Obj_GetExistFrame: the frames the object has lived (read-only).
property(DanmakufuObject, "existFrame", function(self) return native.Dnh_Object_GetExistFrame(self.handle) end)

local function make(class, handle, options)
  return applyOptions(setmetatable({ handle = handle }, class), options)
end

-- ---- TexturedObject: what shows a picture (all but Mesh, which takes its textures from its model file, and Text) ----

local TexturedObject = Class.define(DanmakufuObject)
Objects.TexturedObject = TexturedObject

-- ObjPrim_SetTexture: the picture file the object draws (loaded now if it was not loaded before), or a render target ("__" names).
function TexturedObject:setTexture(path) native.Dnh_Object_SetTexture(self.handle, path) end

-- ObjRender_SetTextureFilterMin / Mag / Mip: how the picture is sampled when it is shrunk, enlarged and between its mip levels, an
-- Enums.TextureFilter (Linear, Linear and None at first; write-only). Setting one
-- sends all three, the ones never set as Linear: the mip filter goes from None to Linear then.
local function pushFilters(self)
  native.Dnh_Object_SetTextureFilter(
    self.handle, rawget(self, "_filterMin") or 2, rawget(self, "_filterMag") or 2, rawget(self, "_filterMip") or 2)
end
property(TexturedObject, "filterMin", nil, function(self, value) rawset(self, "_filterMin", value) pushFilters(self) end)
property(TexturedObject, "filterMag", nil, function(self, value) rawset(self, "_filterMag", value) pushFilters(self) end)
property(TexturedObject, "filterMip", nil, function(self, value) rawset(self, "_filterMip", value) pushFilters(self) end)

-- ObjRender_SetTextureFilter: all three at once (the magnifying and mip filters follow the shrinking one by default).
function TexturedObject:setTextureFilter(minFilter, magFilter, mipFilter)
  rawset(self, "_filterMin", minFilter)
  rawset(self, "_filterMag", magFilter or minFilter)
  rawset(self, "_filterMip", mipFilter or minFilter)
  pushFilters(self)
end

-- ---- QuadObject: what is drawn as quads showing a rectangle of the picture (sprites, sprite lists, particle lists) ----
--
-- The classes below give it sourceRect and destRect, each with the engine's own calls.

local QuadObject = Class.define(TexturedObject)
Objects.QuadObject = QuadObject

-- ObjSprite2D_SetDestCenter: draws the picture centred on the object's position, at the size of sourceRect (set that first, if it is not
-- the whole texture). Sprite2D and SpriteList2D use the engine's own, which follows the source rectangle from then on; the others work
-- it out once, now.
function QuadObject:setDestCenter()
  local source = self.sourceRect or Types.rect(0, 0, 0, 0)
  self.destRect = Types.rect(-source.width / 2, -source.height / 2, source.width, source.height)
end

-- ObjSprite3D_SetSourceDestRect: shows the part `rect` of the texture centred on the object's position, at its size (the destination is
-- {-width / 2, -height / 2, width, height}, whatever the position of `rect` on the texture is).
function QuadObject:setSourceDestRect(rect)
  self.sourceRect = rect
  self:setDestCenter()
end

-- ---- the rectangles of sprites ----
--
-- sourceRect is the part of the texture shown, in pixels, and destRect where it is drawn relative to the object's position, both
-- {x, y, width, height}. One that was not set is the engine's: the whole texture, and a quad as large as the source.
local function spriteRects(class, setSource, setDest)
  property(class, "sourceRect",
    function(self)
      local set = rawget(self, "_sourceRect")
      if set then return set end
      local _, x, y, width, height = native.Dnh_Sprite_GetRects(self.handle)
      return Types.rect(x, y, width, height)
    end,
    function(self, rect)
      rawset(self, "_sourceRect", rect)
      setSource(self.handle, rect.x, rect.y, rect.width, rect.height)
    end)

  property(class, "destRect",
    function(self)
      local set = rawget(self, "_destRect")
      if set then return set end
      local _, _, _, _, _, x, y, width, height = native.Dnh_Sprite_GetRects(self.handle)
      return Types.rect(x, y, width, height)
    end,
    function(self, rect)
      rawset(self, "_destRect", rect)
      setDest(self.handle, rect.x, rect.y, rect.width, rect.height)
    end)
end

-- ---- Sprite2D: a textured quad ----

local Sprite2D = Class.define(QuadObject)
Objects.Sprite2D = Sprite2D

function Sprite2D.new(options) return make(Sprite2D, native.Dnh_Sprite2D_Create(), options) end
placed2D(Sprite2D)

spriteRects(Sprite2D, native.Dnh_Sprite2D_SetSourceRect, native.Dnh_Sprite2D_SetDestRect)

-- (the engine's own: it follows the source rectangle, a texture given later included)
function Sprite2D:setDestCenter()
  rawset(self, "_destRect", nil)
  native.Dnh_Sprite2D_SetDestCenter(self.handle)
end

-- ---- primitives: meshes whose vertices a script edits ----

local PrimitiveBase = Class.define(TexturedObject)

pushedProperty(PrimitiveBase, "primitiveType", Enums.PrimitiveType.TriangleList,
  function(handle, v) native.Dnh_Primitive_SetPrimitiveType(handle, v) end)

local MAX_VERTICES = 65536
property(PrimitiveBase, "vertexCount",
  function(self) return rawget(self, "_vertexCount") or 0 end,
  function(self, value)
    if type(value) ~= "number" or value < 0 or value % 1 ~= 0 then
      error("vertexCount must be a whole number, 0 or more (got " .. tostring(value) .. ")", 3)
    end
    value = math.min(value, MAX_VERTICES)
    rawset(self, "_vertexCount", value)
    native.Dnh_Primitive_SetVertexCount(self.handle, value)
  end)

-- ---- vertex arrays: one part of every vertex as a list, counted from 1 like every Luau list ----
-- prim.positions[1] is vertex 0 of the old setVertexPosition(0, ...). Each part crosses to the engine as plain numbers.

local ATTRIBUTES = {
  positions = { id = 0, width = 3,
    pack = function(v, out, at) out[at], out[at + 1], out[at + 2] = v.x, v.y, v.z or 0 end,
    unpack = function(n, at) return vec3(n[at], n[at + 1], n[at + 2]) end },
  uvs = { id = 1, width = 2,
    pack = function(v, out, at) out[at], out[at + 1] = v.u, v.v end,
    unpack = function(n, at) return Types.uv(n[at], n[at + 1]) end },
  colors = { id = 2, width = 4,
    pack = function(v, out, at) out[at], out[at + 1], out[at + 2], out[at + 3] = v.r, v.g, v.b, v.a or 255 end,
    unpack = function(n, at) return Types.rgba(n[at], n[at + 1], n[at + 2], n[at + 3]) end },
  normals = { id = 3, width = 3 },
}
ATTRIBUTES.normals.pack, ATTRIBUTES.normals.unpack = ATTRIBUTES.positions.pack, ATTRIBUTES.positions.unpack

local VertexArray = {}

local function checkRange(array, first, count, level)
  local vertices = array._owner.vertexCount
  if type(first) ~= "number" or first % 1 ~= 0 or first < 1 or count < 0 or first + count - 1 > vertices then
    error(string.format("vertices %s to %s of a primitive with %d", tostring(first), tostring(first + count - 1), vertices),
      level + 1)
  end
end

local function writeValues(array, first, values, count)
  if count == 0 then return end
  local spec, numbers = array._spec, {}
  for i = 1, count do spec.pack(values[i], numbers, (i - 1) * spec.width + 1) end
  native.Dnh_Primitive_SetVertexData(array._owner.handle, spec.id, first - 1, numbers)
end

local function readValues(array, first, count)
  local spec, values = array._spec, {}
  if count <= 0 then return values end
  local numbers = native.Dnh_Primitive_GetVertexData(array._owner.handle, spec.id, first - 1, count * spec.width)
  for i = 1, #numbers // spec.width do values[i] = spec.unpack(numbers, (i - 1) * spec.width + 1) end
  return values
end

local methods = {}

-- Sets the part of the vertices from `first` (1 by default) on to `values`, a list, in one engine call.
function methods:set(values, first)
  first = first or 1
  checkRange(self, first, #values, 2)
  writeValues(self, first, values, #values)
end

-- The part of `count` vertices from `first` (default: 1, and every one left) as a new list.
function methods:get(first, count)
  first = first or 1
  count = count or (self._owner.vertexCount - first + 1)
  checkRange(self, first, count, 2)
  return readValues(self, first, count)
end

-- Sets the part of every vertex to `value`.
function methods:fill(value)
  local values, n = {}, self._owner.vertexCount
  for i = 1, n do values[i] = value end
  writeValues(self, 1, values, n)
end

VertexArray.__index = function(self, key)
  if type(key) == "number" then
    checkRange(self, key, 1, 2)
    return readValues(self, key, 1)[1]
  end
  return methods[key]
end

VertexArray.__newindex = function(self, key, value)
  if type(key) ~= "number" then error("a vertex array has no field " .. tostring(key), 2) end
  checkRange(self, key, 1, 2)
  writeValues(self, key, { value }, 1)
end

VertexArray.__len = function(self) return self._owner.vertexCount end

-- for i, value in prim.positions do: goes through a copy taken when the loop starts.
VertexArray.__iter = function(self) return next, readValues(self, 1, self._owner.vertexCount) end

local function vertexArray(name)
  local key = "_" .. name
  return function(self)
    local array = rawget(self, key)
    if not array then
      array = setmetatable({ _owner = self, _spec = ATTRIBUTES[name] }, VertexArray)
      rawset(self, key, array)
    end
    return array
  end
end

-- The vertices' positions, relative to the object's position: prim.positions[i] = Types.vec3(x, y, z), or prim.positions:set(list).
property(PrimitiveBase, "positions", vertexArray("positions"))
-- The vertices' texture coordinates as 0..1 fractions (Types.uv(u, v)); setVertexUVT takes pixels.
property(PrimitiveBase, "uvs", vertexArray("uvs"))
-- The vertices' colours with alpha (Types.rgba).
property(PrimitiveBase, "colors", vertexArray("colors"))

-- prim[i]: vertex i (from 1) as {position, uv, color}. Writing one sets the parts it has: prim[2] = { color = Types.rgba(255, 0, 0) }.
Class.indexer(PrimitiveBase,
  function(self, index)
    return { position = self.positions[index], uv = self.uvs[index], color = self.colors[index] }
  end,
  function(self, index, vertex)
    if vertex.position then self.positions[index] = vertex.position end
    if vertex.uv then self.uvs[index] = vertex.uv end
    if vertex.color then self.colors[index] = vertex.color end
  end)

-- ---- index lists: the order the vertices are drawn in ----

local Indices = {}
Indices.__index = Indices
Indices.__len = function(self) return native.Dnh_Primitive_GetIndexCount(self._owner.handle) end

-- Draws the vertices in the order of `list`, vertex numbers from 1 (like prim[i]); an empty list is reset(). An index that is not a
-- vertex is an error, and nothing changes.
function Indices:set(list)
  if #list == 0 then return self:reset() end
  local zeroBased = table.create(#list)
  for i, index in ipairs(list) do zeroBased[i] = index - 1 end
  if native.Dnh_Primitive_SetIndices(self._owner.handle, zeroBased) == 0 and not self._owner.isDeleted then
    error("an index is not one of the primitive's " .. self._owner.vertexCount .. " vertices", 2)
  end
end

-- Back to drawing the vertices as they are numbered, as before any list was set.
function Indices:reset() native.Dnh_Primitive_SetIndices(self._owner.handle, nil) end

-- The indices drawn, as vertex numbers from 1.
function Indices:get()
  local list = native.Dnh_Primitive_GetIndices(self._owner.handle, native.Dnh_Primitive_GetIndexCount(self._owner.handle))
  for i, index in ipairs(list) do list[i] = index + 1 end
  return list
end

-- The order the vertices are drawn in: prim.indices:set({ 1, 2, 3, 3, 2, 4 }) makes a square of two triangles from 4 vertices.
property(PrimitiveBase, "indices", function(self)
  local indices = rawget(self, "_indices")
  if not indices then
    indices = setmetatable({ _owner = self }, Indices)
    rawset(self, "_indices", indices)
  end
  return indices
end)

function PrimitiveBase:setVertexPosition(index, x, y, z)
  native.Dnh_Primitive_SetVertexPosition(self.handle, index, x, y, z)
end

-- Texture coordinates as 0..1 fractions of the texture.
function PrimitiveBase:setVertexUV(index, u, v) native.Dnh_Primitive_SetVertexUV(self.handle, index, u, v) end

-- ObjPrim_SetVertexUVT: texture coordinates in pixels of the current texture (set the texture first).
function PrimitiveBase:setVertexUVT(index, u, v) native.Dnh_Primitive_SetVertexUVT(self.handle, index, u, v) end

function PrimitiveBase:setVertexColor(index, r, g, b) native.Dnh_Primitive_SetVertexColor(self.handle, index, r, g, b) end
function PrimitiveBase:setVertexAlpha(index, alpha) native.Dnh_Primitive_SetVertexAlpha(self.handle, index, alpha) end

-- ObjPrim_GetVertexPosition / GetVertexColor / GetVertexAlpha: the vertex as {position, color, alpha}, or nil if there is no such
-- vertex (indices start at 0, like the setters').
function PrimitiveBase:getVertex(index)
  local found, x, y, z, alpha, r, g, b = native.Dnh_Primitive_GetVertex(self.handle, index)
  if found == 0 then return nil end
  return { position = Types.vec3(x, y, z), color = Types.rgb(r, g, b), alpha = alpha }
end

function PrimitiveBase:getVertexPosition(index)
  local vertex = self:getVertex(index)
  return vertex and vertex.position
end

function PrimitiveBase:getVertexColor(index)
  local vertex = self:getVertex(index)
  return vertex and vertex.color
end

function PrimitiveBase:getVertexAlpha(index)
  local vertex = self:getVertex(index)
  return vertex and vertex.alpha
end

-- ObjPrim_SetVertexColorHSV: hue in degrees, saturation and value 0-255 (see @std/core/color).
function PrimitiveBase:setVertexColorHsv(index, hue, saturation, value)
  local rgb = require("@std/core/color").hsvToRgb(hue, saturation, value)
  native.Dnh_Primitive_SetVertexColor(self.handle, index, rgb.r, rgb.g, rgb.b)
end

local Primitive2D = Class.define(PrimitiveBase)
Objects.Primitive2D = Primitive2D
function Primitive2D.new(options) return make(Primitive2D, native.Dnh_Primitive2D_Create(), options) end
placed2D(Primitive2D)

local Primitive3D = Class.define(PrimitiveBase)
Objects.Primitive3D = Primitive3D
depthProperties(Primitive3D, false, true)
function Primitive3D.new(options) return make(Primitive3D, native.Dnh_Primitive3D_Create(), options) end
-- The vertices' normals, for lighting: {0, 0, 1} at first. A list like positions.
property(Primitive3D, "normals", vertexArray("normals"))

-- ---- Mesh: a static 3D model ----

local Mesh = Class.define(DanmakufuObject)
Objects.Mesh = Mesh
depthProperties(Mesh, true, true)

function Mesh.new(options) return make(Mesh, native.Dnh_Mesh_Create(), options) end

-- Loads the model (glTF 2 or .glb, .fbx, .obj); true if it loaded. Its textures come from the model file itself.
function Mesh:load(path) return native.Dnh_Mesh_Load(self.handle, path) ~= 0 end

-- Loads a model now and keeps it until it is unloaded, so that the mesh that loads it later does not stall a frame; true if it loaded.
function Mesh.preload(path) return native.Dnh_Mesh_Preload(path) ~= 0 end

-- The same on a worker thread, so the game keeps running meanwhile: the model is read and its pictures are decoded there. Returns the
-- load (@std/engine/assetload), a waitable: `Flow.await(load)` gives whether the model loaded. Asking for a model again is harmless.
function Mesh.preloadAsync(path)
  native.Dnh_Mesh_PreloadAsync(path)
  return AssetLoad.new(path, native.Dnh_Mesh_PreloadState)
end

-- Lets go of a model kept by preload, preloadAsync or load. The meshes that show it stay as they are.
function Mesh.unload(path) native.Dnh_Mesh_Unload(path) end

-- ObjMesh_SetCoordinate2D: the model is placed like a sprite (pixels of its layer, y running down) instead of in the 3D world.
property(Mesh, "coordinate2D", nil, function(self, value) native.Dnh_Mesh_SetCoordinate2D(self.handle, flag(value)) end)

-- ---- SpriteList2D: a batch of sprites sharing one texture and one draw call ----
--
-- Set position, angleZ, scale and colour, then addVertex() to bake the current transform into the next quad; repeat; call
-- clearVertexCount() each frame before baking them again.

local SpriteList2D = Class.define(QuadObject)
Objects.SpriteList2D = SpriteList2D

function SpriteList2D.new(options) return make(SpriteList2D, native.Dnh_SpriteList2D_Create(), options) end
placed2D(SpriteList2D)

spriteRects(SpriteList2D, native.Dnh_SpriteList2D_SetSourceRect, native.Dnh_SpriteList2D_SetDestRect)

function SpriteList2D:setDestCenter()
  rawset(self, "_destRect", nil)
  native.Dnh_SpriteList2D_SetDestCenter(self.handle)
end

-- Bakes the object's current position, angle and scale as the next quad of the batch.
function SpriteList2D:addVertex() native.Dnh_SpriteList2D_AddVertex(self.handle) end

-- ObjSpriteList2D_ClearVertexCount: drops every baked quad.
function SpriteList2D:clearVertexCount() native.Dnh_SpriteList2D_ClearVertexCount(self.handle) end

-- Marks the batch closed and resets position, angle and scale to identity.
-- ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in (write-only).
property(SpriteList2D, "autoClearVertexCount", nil,
  function(self, value) native.Dnh_SpriteList2D_SetAutoClearVertexCount(self.handle, flag(value)) end)

function SpriteList2D:closeVertex() native.Dnh_SpriteList2D_CloseVertex(self.handle) end

-- ---- Sprite3D: a textured quad in the 3D world ----
local Sprite3D = Class.define(QuadObject)
Objects.Sprite3D = Sprite3D
depthProperties(Sprite3D, false, true)

function Sprite3D.new(options) return make(Sprite3D, native.Dnh_Sprite3D_Create(), options) end

-- (the destination is the quad's corners in the object's own space: the old ObjSprite3D_SetDestRect)
spriteRects(Sprite3D, native.Dnh_Sprite3D_SetSourceRect, native.Dnh_Sprite3D_SetDestRect)

-- When on, the quad always faces the camera whatever the object's own angle is.
pushedProperty(Sprite3D, "billboard", false, function(handle, v) native.Dnh_Sprite3D_SetBillboard(handle, flag(v)) end)


-- ---- Trajectory3D: the path of a moving point, drawn as a ribbon ----
--
-- Every frame it records where the object is (position) and draws a ribbon through the recorded points, from the oldest to the
-- newest: move the object and the ribbon follows. A texture can be put on it (setTexture).
local Trajectory3D = Class.define(TexturedObject)
Objects.Trajectory3D = Trajectory3D
depthProperties(Trajectory3D, false, false)

function Trajectory3D.new(options) return make(Trajectory3D, native.Dnh_Trajectory3D_Create(), options) end

-- ObjTrajectory3D_SetInitialPoint: the two points {x, y, z} the ribbon starts from, before the object has moved.
function Trajectory3D:setInitialLine(first, second)
  native.Dnh_Trajectory3D_SetInitialLine(
    self.handle, first.x, first.y, first.z or 0, second.x, second.y, second.z or 0)
end

-- How many points the ribbon has recorded: the two of the initial line, then one for every frame the object has lived (read-only).
property(Trajectory3D, "pointCount", function(self) return native.Dnh_Trajectory3D_GetPointCount(self.handle) end)

-- ObjTrajectory3D_SetAlphaVariation: 0 keeps the ribbon equally opaque all along; 1 fades its tail out completely.
pushedProperty(Trajectory3D, "alphaVariation", 0, function(handle, v) native.Dnh_Trajectory3D_SetAlphaVariation(handle, v) end)

-- ObjTrajectory3D_SetComplementCount: how many smoothing segments are put between each two recorded points (0 = straight lines).
pushedProperty(Trajectory3D, "complementCount", 0, function(handle, v) native.Dnh_Trajectory3D_SetComplementCount(handle, v) end)

-- ---- ParticleList2D / ParticleList3D: one quad drawn many times in one call ----
--
-- Describe the quad once (sourceRect and destRect, or the primitive way), then every frame: addInstance for each particle - the list
-- forgets them at the end of the frame, so call clearInstance only if you start over within one. An instance is a position, a scale,
-- an angle (degrees) and optionally a colour and three free numbers `extra` that a custom shader (setShader) can read.
local ParticleListBase = Class.define(QuadObject)

local function particleListRect(native_set, name)
  property(ParticleListBase, name,
    function(self) return rawget(self, "_" .. name) end,
    function(self, rect)
      rawset(self, "_" .. name, rect)
      native_set(self.handle, self._is3D, rect.x, rect.y, rect.width, rect.height)
    end)
end
particleListRect(native.Dnh_ParticleList_SetSourceRect, "sourceRect")
particleListRect(native.Dnh_ParticleList_SetDestRect, "destRect")

function ParticleListBase:clearInstance() native.Dnh_ParticleList_ClearInstance(self.handle, self._is3D) end

local TO_RADIANS = math.pi / 180

-- Adds one particle. `position`, `scale` and `angle` are {x, y, z} (scale defaults to 1, angle to 0); `color` is {r, g, b} (default white)
-- with `alpha` (default 255); `extra` is {x, y, z}.
function ParticleListBase:addInstance(position, scale, angle, color, alpha, extra)
  scale = scale or vec3(1, 1, 1)
  angle = angle or vec3(0, 0, 0)
  color = color or Types.rgb(255, 255, 255)
  extra = extra or vec3(0, 0, 0)
  native.Dnh_ParticleList_AddInstance(
    self.handle, self._is3D, color.r, color.g, color.b, alpha or 255,
    position.x, position.y, position.z or 0, extra.x,
    scale.x, scale.y, scale.z or 1, extra.y,
    angle.x * TO_RADIANS, angle.y * TO_RADIANS, (angle.z or 0) * TO_RADIANS, extra.z)
end

local ParticleList2D = Class.define(ParticleListBase)
Objects.ParticleList2D = ParticleList2D
function ParticleList2D.new(options)
  local object = make(ParticleList2D, native.Dnh_ParticleList2D_Create(), nil)
  rawset(object, "_is3D", 0)
  return applyOptions(object, options)
end
placed2D(ParticleList2D)

local ParticleList3D = Class.define(ParticleListBase)
Objects.ParticleList3D = ParticleList3D
depthProperties(ParticleList3D, false, true)
function ParticleList3D.new(options)
  local object = make(ParticleList3D, native.Dnh_ParticleList3D_Create(), nil)
  rawset(object, "_is3D", 1)
  return applyOptions(object, options)
end

-- ---- Text: laid-out text ----
--
-- A text draws one sprite per glyph, so it has no setTexture (setShader works). totalWidth and totalHeight are measured by
-- the engine after layout: the only properties here that are read from it instead of from the cache.

local Text = Class.define(DanmakufuObject)
Objects.Text = Text

function Text.new(options) return make(Text, native.Dnh_Text_Create(), options) end
placed2D(Text)

-- Loads a .ttf/.otf/.ttc font file (including from archives) and registers it under its path, its OpenType family names,
-- and optional `alias`. Once loaded, pass the family name, alias, or path to `fontFamily` / `trySetFontFamily`.
function Text.loadFont(path, alias) return native.Dnh_Font_Load(path, alias or "") ~= 0 end

-- ObjText_SetFontType: switches to a loaded custom font (by alias, family name, or path) or an installed system font.
-- Returns false (leaving the font unchanged) if not found.
function Text:trySetFontFamily(family)
  if native.Dnh_Text_SetFontFamily(self.handle, family) == 0 then return false end
  rawset(self, "_fontFamily", family)
  return true
end

property(Text, "fontFamily",
  function(self) return rawget(self, "_fontFamily") or "" end,
  function(self, family) self:trySetFontFamily(family) end)

local function colorSetter(push)
  return function(handle, v) push(handle, v.r, v.g, v.b) end
end

-- The string shown. (Markup of the engine's text syntax - [r], [font ..], [ruby ..] - is read unless syntacticAnalysis is off.)
pushedProperty(Text, "content", "", function(handle, v) native.Dnh_Text_SetText(handle, v) end)
pushedProperty(Text, "fontSize", 20, function(handle, v) native.Dnh_Text_SetFontSize(handle, v) end)
pushedProperty(Text, "fontBold", false, function(handle, v) native.Dnh_Text_SetFontBold(handle, flag(v)) end)
pushedProperty(Text, "fontItalic", false, function(handle, v) native.Dnh_Text_SetFontItalic(handle, flag(v)) end)
pushedProperty(Text, "fontUnderline", false, function(handle, v) native.Dnh_Text_SetFontUnderline(handle, flag(v)) end)
pushedProperty(Text, "fontColorTop", function() return Types.rgb(255, 255, 255) end, colorSetter(native.Dnh_Text_SetFontColorTop))
pushedProperty(Text, "fontColorBottom", function() return Types.rgb(255, 255, 255) end, colorSetter(native.Dnh_Text_SetFontColorBottom))
pushedProperty(Text, "fontBorderWidth", 0, function(handle, v) native.Dnh_Text_SetFontBorderWidth(handle, v) end)
pushedProperty(Text, "fontBorderType", Enums.TextBorderType.None, function(handle, v) native.Dnh_Text_SetFontBorderType(handle, v) end)
pushedProperty(Text, "fontBorderColor", function() return Types.rgb(255, 255, 255) end, colorSetter(native.Dnh_Text_SetFontBorderColor))
pushedProperty(Text, "maxWidth", 0, function(handle, v) native.Dnh_Text_SetMaxWidth(handle, v) end)
pushedProperty(Text, "maxHeight", 0, function(handle, v) native.Dnh_Text_SetMaxHeight(handle, v) end)
pushedProperty(Text, "linePitch", 4, function(handle, v) native.Dnh_Text_SetLinePitch(handle, v) end)
pushedProperty(Text, "sidePitch", 0, function(handle, v) native.Dnh_Text_SetSidePitch(handle, v) end)
pushedProperty(Text, "fixedWidth", 0, function(handle, v) native.Dnh_Text_SetFixedWidth(handle, v) end)
pushedProperty(Text, "horizontalAlignment", Enums.TextAlignment.Left,
  function(handle, v) native.Dnh_Text_SetHorizontalAlignment(handle, v) end)
pushedProperty(Text, "verticalAlignment", Enums.TextAlignment.Top,
  function(handle, v) native.Dnh_Text_SetVerticalAlignment(handle, v) end)
-- ObjText_SetTransCenter / SetAutoTransCenter: the point the text turns and scales about, {x, y} in the text's own pixels, or (auto, the
-- default) the middle of the text.
pushedProperty(Text, "transCenter", function() return { x = 0, y = 0 } end,
  function(handle, v) native.Dnh_Text_SetTransCenter(handle, v.x, v.y) end)
pushedProperty(Text, "autoTransCenter", true, function(handle, v) native.Dnh_Text_SetAutoTransCenter(handle, flag(v)) end)

-- ObjText_SetFontWeight: 0-1000. The engine's fonts have a regular and a bold face: 700 and above is bold (write-only).
property(Text, "fontWeight", nil, function(self, value) self.fontBold = value >= 700 end)

-- ObjText_GetTextLength: how many characters the text has, a full-width one counting for two (half-width kana and ASCII count for one).
function Text:getLength()
  local ok, count = pcall(function()
    local total = 0
    for _, code in utf8.codes(self.content) do
      total = total + ((code < 0x80 or (code >= 0xFF61 and code <= 0xFF9F)) and 1 or 2)
    end
    return total
  end)
  return ok and count or #self.content
end

-- ObjText_GetTextLengthCUL: how many glyphs each line of the laid-out text has; ObjText_GetTextLengthCU: how many in all.
function Text:getLengthCUL()
  local lines = {}
  for i = 0, native.Dnh_Text_GetLineCount(self.handle) - 1 do lines[i + 1] = native.Dnh_Text_GetLineLength(self.handle, i) end
  return lines
end

function Text:getLengthCU()
  local total = 0
  for _, count in ipairs(self:getLengthCUL()) do total = total + count end
  return total
end

pushedProperty(Text, "syntacticAnalysis", true, function(handle, v) native.Dnh_Text_SetSyntacticAnalysis(handle, flag(v)) end)

-- {r, g, b, a}
pushedProperty(Text, "vertexColor", function() return { r = 255, g = 255, b = 255, a = 255 } end,
  function(handle, v) native.Dnh_Text_SetVertexColor(handle, v.r, v.g, v.b, v.a) end)

property(Text, "totalWidth", function(self) return native.Dnh_Text_GetTotalWidth(self.handle) end)
property(Text, "totalHeight", function(self) return native.Dnh_Text_GetTotalHeight(self.handle) end)

return Objects
