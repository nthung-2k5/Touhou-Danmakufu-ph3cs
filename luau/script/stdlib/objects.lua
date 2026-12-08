-- Render objects: what a script draws with (the old ObjSprite2D, ObjPrim2D/3D, ObjMesh ...). Every class has a creator that takes
-- an optional table of properties to start with:
--
--   local sprite = Objects.Sprite2D.new { layer = RenderLayer.World, renderPriority = 0.45, blendMode = BlendMode.AddRgb }
--   sprite:setTexture("script/foo/foo.png")
--   sprite.sourceRect = Types.rectFromLTRB(1, 1, 63, 63)
--   sprite.position = Types.vec3(x, y, 0)
--
-- Properties are cached here: reading one gives back what was last set (the engine has no getter for most of them).
local Class = require("@std/class")
local Types = require("@std/types")
local Enums = require("@std/enums")

local Objects = {}

local property = Class.property
local Layers = require("@std/layers")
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

pushedProperty(DanmakufuObject, "color", function() return Types.rgb(255, 255, 255) end,
  function(handle, v) native.Dnh_Object_SetColor(handle, v.r, v.g, v.b) end)

pushedProperty(DanmakufuObject, "alpha", 255, function(handle, v) native.Dnh_Object_SetAlpha(handle, v) end)

pushedProperty(DanmakufuObject, "blendMode", Enums.BlendMode.Alpha,
  function(handle, v) native.Dnh_Object_SetBlendMode(handle, v) end)

-- Whether the object writes to / is tested against the depth buffer (3D scenes only); both start off.
pushedProperty(DanmakufuObject, "zWrite", false, function(handle, v) native.Dnh_Object_SetZWrite(handle, flag(v)) end)
pushedProperty(DanmakufuObject, "zTest", false, function(handle, v) native.Dnh_Object_SetZTest(handle, flag(v)) end)

pushedProperty(DanmakufuObject, "cullingMode", Enums.CullMode.None,
  function(handle, v) native.Dnh_Object_SetCullingMode(handle, v) end)

local function hundredths(self) return rawget(self, "_hundredths") or 50 end

local function setHundredths(self, value)
  rawset(self, "_hundredths", value)
  native.Dnh_Object_SetRenderLayer(self.handle, self.layer, value)
end

-- The layer and the render priority are one call to the engine: setting either sends both.
property(DanmakufuObject, "layer",
  function(self) return rawget(self, "_layer") or Enums.RenderLayer.World end,
  function(self, value)
    rawset(self, "_layer", value)
    native.Dnh_Object_SetRenderLayer(self.handle, value, hundredths(self))
  end)

-- The render priority is local to the layer: each of the three layers orders its own objects, low first, on a range of 0.0 to 1.0 (default
-- 0.5, like the original's default). The engine keeps it in whole hundredths, which is what render-to-texture ranges and hidden
-- priorities are counted in (the player is on 30, enemies and items 40, shots 50). Which layer an object is in is the separate `layer`
-- property.
property(DanmakufuObject, "renderPriority",
  function(self) return hundredths(self) / 100 end,
  function(self, value) setHundredths(self, math.floor(Types.clamp(value, 0, 1) * 100 + 0.5)) end)

-- A named draw layer (see @std/layers): sets the layer and the render priority in one go. `drawLayer = "effects"`.
property(DanmakufuObject, "drawLayer",
  function(self) return rawget(self, "_drawLayer") end,
  function(self, name)
    local layer, priority = Layers.get(name)
    rawset(self, "_drawLayer", name)
    rawset(self, "_layer", layer)
    self.renderPriority = priority -- sends both
  end)

-- The old Obj_SetRenderPriority(object, priority) (0.0-1.0) and Obj_SetRenderPriorityI(object, priority) (0-100): within the object's layer.
function DanmakufuObject:setRenderPriority(priority) self.renderPriority = priority end
function DanmakufuObject:setRenderPriorityI(priority) setHundredths(self, math.floor(Types.clamp(priority, 0, 100))) end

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
-- Draws the object with a material (@std/material): its shader with the material's values. True if it took it. resetShader takes it off.
function DanmakufuObject:setMaterial(material) return native.Dnh_Object_SetMaterial(self.handle, material.handle) ~= 0 end

-- Sprites, primitives and particle lists take a texture; on a mesh or text this does nothing.
function DanmakufuObject:setTexture(path) native.Dnh_Object_SetTexture(self.handle, path) end

function DanmakufuObject:delete() native.Dnh_Object_Delete(self.handle) end

-- Obj_GetType: an Enums.ObjectType (read-only).
property(DanmakufuObject, "objectType", function(self) return native.Dnh_Object_GetType(self.handle) end)

-- Obj_GetExistFrame: the frames the object has lived (read-only).
property(DanmakufuObject, "existFrame", function(self) return native.Dnh_Object_GetExistFrame(self.handle) end)

-- ObjRender_SetTextureFilterMin / Mag / Mip: how the picture is sampled when it is shrunk, enlarged and between its mip levels, an
-- Enums.TextureFilter (Linear by default; write-only; sprites, primitives, particle lists and trajectories).
local function pushFilters(self)
  native.Dnh_Object_SetTextureFilter(
    self.handle, rawget(self, "_filterMin") or 2, rawget(self, "_filterMag") or 2, rawget(self, "_filterMip") or 2)
end
property(DanmakufuObject, "filterMin", nil, function(self, value) rawset(self, "_filterMin", value) pushFilters(self) end)
property(DanmakufuObject, "filterMag", nil, function(self, value) rawset(self, "_filterMag", value) pushFilters(self) end)
property(DanmakufuObject, "filterMip", nil, function(self, value) rawset(self, "_filterMip", value) pushFilters(self) end)

-- ObjRender_SetTextureFilter: all three at once (the magnifying and mip filters follow the shrinking one by default).
function DanmakufuObject:setTextureFilter(minFilter, magFilter, mipFilter)
  rawset(self, "_filterMin", minFilter)
  rawset(self, "_filterMag", magFilter or minFilter)
  rawset(self, "_filterMip", mipFilter or minFilter)
  pushFilters(self)
end

local function make(class, handle, options)
  return applyOptions(setmetatable({ handle = handle }, class), options)
end

-- ---- Sprite2D: a textured quad ----

local Sprite2D = Class.define(DanmakufuObject)
Objects.Sprite2D = Sprite2D

function Sprite2D.new(options) return make(Sprite2D, native.Dnh_Sprite2D_Create(), options) end

-- The part of the texture shown, in pixels: {x, y, width, height}.
property(Sprite2D, "sourceRect",
  function(self) return rawget(self, "_sourceRect") end,
  function(self, rect)
    rawset(self, "_sourceRect", rect)
    native.Dnh_Sprite2D_SetSourceRect(self.handle, rect.x, rect.y, rect.width, rect.height)
  end)

-- Where it is drawn relative to the object's position: {x, y, width, height}.
property(Sprite2D, "destRect",
  function(self) return rawget(self, "_destRect") end,
  function(self, rect)
    rawset(self, "_destRect", rect)
    native.Dnh_Sprite2D_SetDestRect(self.handle, rect.x, rect.y, rect.width, rect.height)
  end)

-- Centres the destination rectangle on the object's position, sized to the source rectangle.
function Sprite2D:setDestCenter() native.Dnh_Sprite2D_SetDestCenter(self.handle) end

-- ---- primitives: meshes whose vertices a script edits ----

local PrimitiveBase = Class.define(DanmakufuObject)

pushedProperty(PrimitiveBase, "primitiveType", Enums.PrimitiveType.TriangleList,
  function(handle, v) native.Dnh_Primitive_SetPrimitiveType(handle, v) end)

pushedProperty(PrimitiveBase, "vertexCount", 0, function(handle, v) native.Dnh_Primitive_SetVertexCount(handle, v) end)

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

-- ObjPrim_SetVertexColorHSV: hue in degrees, saturation and value 0-255 (see @std/color).
function PrimitiveBase:setVertexColorHsv(index, hue, saturation, value)
  local rgb = require("@std/color").hsvToRgb(hue, saturation, value)
  native.Dnh_Primitive_SetVertexColor(self.handle, index, rgb.r, rgb.g, rgb.b)
end

local Primitive2D = Class.define(PrimitiveBase)
Objects.Primitive2D = Primitive2D
function Primitive2D.new(options) return make(Primitive2D, native.Dnh_Primitive2D_Create(), options) end

local Primitive3D = Class.define(PrimitiveBase)
Objects.Primitive3D = Primitive3D
function Primitive3D.new(options) return make(Primitive3D, native.Dnh_Primitive3D_Create(), options) end

-- ---- Mesh: a static 3D model ----

local Mesh = Class.define(DanmakufuObject)
Objects.Mesh = Mesh

function Mesh.new(options) return make(Mesh, native.Dnh_Mesh_Create(), options) end

-- Loads the model (glTF 2 or .glb, .fbx, .obj); true if it loaded. Its textures come from the model file itself.
function Mesh:load(path) return native.Dnh_Mesh_Load(self.handle, path) ~= 0 end

-- ObjMesh_SetCoordinate2D: the model is placed like a sprite (pixels of its layer, y running down) instead of in the 3D world.
property(Mesh, "coordinate2D", nil, function(self, value) native.Dnh_Mesh_SetCoordinate2D(self.handle, flag(value)) end)

-- ObjRender_SetPermitCamera for the 2D kinds: whether the stage's 2D camera moves the object (on by default; write-only).
local function permitCameraProperty(class)
  property(class, "permitCamera", nil, function(self, value) native.Dnh_Primitive2D_SetPermitCamera(self.handle, flag(value)) end)
end
permitCameraProperty(Sprite2D)
permitCameraProperty(Primitive2D)

-- ---- SpriteList2D: a batch of sprites sharing one texture and one draw call ----
--
-- Set position, angleZ, scale and colour, then addVertex() to bake the current transform into the next quad; repeat; call
-- clearVertexCount() each frame before baking them again.

local SpriteList2D = Class.define(DanmakufuObject)
Objects.SpriteList2D = SpriteList2D

function SpriteList2D.new(options) return make(SpriteList2D, native.Dnh_SpriteList2D_Create(), options) end

property(SpriteList2D, "sourceRect",
  function(self) return rawget(self, "_sourceRect") end,
  function(self, rect)
    rawset(self, "_sourceRect", rect)
    native.Dnh_SpriteList2D_SetSourceRect(self.handle, rect.x, rect.y, rect.width, rect.height)
  end)

property(SpriteList2D, "destRect",
  function(self) return rawget(self, "_destRect") end,
  function(self, rect)
    rawset(self, "_destRect", rect)
    native.Dnh_SpriteList2D_SetDestRect(self.handle, rect.x, rect.y, rect.width, rect.height)
  end)

function SpriteList2D:setDestCenter() native.Dnh_SpriteList2D_SetDestCenter(self.handle) end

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
local Sprite3D = Class.define(DanmakufuObject)
Objects.Sprite3D = Sprite3D

function Sprite3D.new(options) return make(Sprite3D, native.Dnh_Sprite3D_Create(), options) end

-- The part of the texture shown, in pixels: {x, y, width, height}.
property(Sprite3D, "sourceRect",
  function(self) return rawget(self, "_sourceRect") end,
  function(self, rect)
    rawset(self, "_sourceRect", rect)
    native.Dnh_Sprite3D_SetSourceRect(self.handle, rect.x, rect.y, rect.width, rect.height)
  end)

-- The quad's corners in the object's own space: {x, y, width, height} (the old ObjSprite3D_SetDestRect).
property(Sprite3D, "destRect",
  function(self) return rawget(self, "_destRect") end,
  function(self, rect)
    rawset(self, "_destRect", rect)
    native.Dnh_Sprite3D_SetDestRect(self.handle, rect.x, rect.y, rect.width, rect.height)
  end)

-- When on, the quad always faces the camera whatever the object's own angle is.
pushedProperty(Sprite3D, "billboard", false, function(handle, v) native.Dnh_Sprite3D_SetBillboard(handle, flag(v)) end)

-- ObjSprite3D_SetSourceDestRect: shows the part `rect` of the texture on a quad of that size centred on the object's origin
-- (the destination is {-width / 2, -height / 2, width, height}, whatever the position of `rect` on the texture is).
function Sprite3D:setSourceDestRect(rect)
  self.sourceRect = rect
  self.destRect = Types.rect(-rect.width / 2, -rect.height / 2, rect.width, rect.height)
end

-- ---- Trajectory3D: the path of a moving point, drawn as a ribbon ----
--
-- Every frame it records where the object is (position) and draws a ribbon through the recorded points, from the oldest to the
-- newest: move the object and the ribbon follows. A texture can be put on it (setTexture).
local Trajectory3D = Class.define(DanmakufuObject)
Objects.Trajectory3D = Trajectory3D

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
local ParticleListBase = Class.define(DanmakufuObject)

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

local ParticleList3D = Class.define(ParticleListBase)
Objects.ParticleList3D = ParticleList3D
function ParticleList3D.new(options)
  local object = make(ParticleList3D, native.Dnh_ParticleList3D_Create(), nil)
  rawset(object, "_is3D", 1)
  return applyOptions(object, options)
end

-- ---- Text: laid-out text ----
--
-- A text draws one sprite per glyph, so setTexture does nothing on it (setShader works). totalWidth and totalHeight are measured by
-- the engine after layout: the only properties here that are read from it instead of from the cache.

local Text = Class.define(DanmakufuObject)
Objects.Text = Text

function Text.new(options) return make(Text, native.Dnh_Text_Create(), options) end

local function colorSetter(push)
  return function(handle, v) push(handle, v.r, v.g, v.b) end
end

-- The string shown. (Markup of the engine's text syntax - [r], [font ..], [ruby ..] - is read unless syntacticAnalysis is off.)
pushedProperty(Text, "content", "", function(handle, v) native.Dnh_Text_SetText(handle, v) end)
pushedProperty(Text, "fontSize", 20, function(handle, v) native.Dnh_Text_SetFontSize(handle, v) end)
pushedProperty(Text, "fontBold", false, function(handle, v) native.Dnh_Text_SetFontBold(handle, flag(v)) end)
pushedProperty(Text, "fontItalic", false, function(handle, v) native.Dnh_Text_SetFontItalic(handle, flag(v)) end)
pushedProperty(Text, "fontUnderline", false, function(handle, v) native.Dnh_Text_SetFontUnderline(handle, flag(v)) end)
pushedProperty(Text, "fontColorTop", function() return Types.rgb(255, 128, 128) end, colorSetter(native.Dnh_Text_SetFontColorTop))
pushedProperty(Text, "fontColorBottom", function() return Types.rgb(255, 32, 32) end, colorSetter(native.Dnh_Text_SetFontColorBottom))
pushedProperty(Text, "fontBorderWidth", 2, function(handle, v) native.Dnh_Text_SetFontBorderWidth(handle, v) end)
pushedProperty(Text, "fontBorderType", Enums.TextBorderType.None, function(handle, v) native.Dnh_Text_SetFontBorderType(handle, v) end)
pushedProperty(Text, "fontBorderColor", function() return Types.rgb(128, 255, 255) end, colorSetter(native.Dnh_Text_SetFontBorderColor))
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

pushedProperty(Text, "permitCamera", true, function(handle, v) native.Dnh_Text_SetPermitCamera(handle, flag(v)) end)
pushedProperty(Text, "syntacticAnalysis", true, function(handle, v) native.Dnh_Text_SetSyntacticAnalysis(handle, flag(v)) end)

-- {r, g, b, a}
pushedProperty(Text, "vertexColor", function() return { r = 255, g = 255, b = 255, a = 255 } end,
  function(handle, v) native.Dnh_Text_SetVertexColor(handle, v.r, v.g, v.b, v.a) end)

property(Text, "totalWidth", function(self) return native.Dnh_Text_GetTotalWidth(self.handle) end)
property(Text, "totalHeight", function(self) return native.Dnh_Text_GetTotalHeight(self.handle) end)

return Objects
