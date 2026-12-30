-- Materials (Godot's ShaderMaterial): a shader with values of its own. Any number of materials can share one shader file, and each object
-- is drawn with the values of the material it was given - where a shader's own values (@std/draw/shader) are seen by every object drawn with
-- that file.
--
--   local glow = Material.new(script.directory() .. "Glow.glsl")
--   glow:set("strength", 0.8)                  -- uniform float strength;
--   glow:setColor("tint", 0xFFFF4040)          -- uniform vec4 tint;   (packed ARGB, as 0-1)
--   glow:set("mask", "img/mask.png")           -- uniform sampler2D mask;
--   sprite:setMaterial(glow)
--   local blue = glow:duplicate()              -- same shader, a copy of the values
--   blue:setColor("tint", 0xFF4040FF)
--   boss:setMaterial(blue)                     -- shots, items of an item data sheet, enemies and the player take one too
--
-- A value a material does not set is the one given to the shader file (Shader:setFloat ...), else the one the GLSL source initialises it
-- with (`uniform float strength = 0.5;`), else zero. Objects with different materials are drawn in different batches, so share one
-- material between the many shots that look alike. A material stays usable until release() or the end of the stage; objects keep
-- theirs either way.
local Material = {}
Material.__index = Material

-- A material drawing with `shader`: a path (a file, or "builtin:<name>") or a Shader from @std/draw/shader. Nil and why if it cannot load.
function Material.new(shader)
  local path = if type(shader) == "table" then shader.path else shader
  local handle = native.Dnh_Material_Create(path)
  if handle == 0 then return nil, "cannot load the shader [" .. tostring(path) .. "]" end
  return setmetatable({ handle = handle, shaderPath = path }, Material)
end

-- Sets uniform `name`: a number, a boolean, a list of numbers (a vector, a mat3/mat4 column by column, or an array - fewer numbers
-- than it holds set its first elements), or a string naming an image file or a render target for a sampler2D. nil sets it back to the
-- default. A name the shader does not declare is ignored.
function Material:set(name, value)
  local kind = type(value)
  if value == nil then
    native.Dnh_Material_Reset(self.handle, name)
  elseif kind == "number" then
    native.Dnh_Material_SetFloats(self.handle, name, { value })
  elseif kind == "boolean" then
    native.Dnh_Material_SetFloats(self.handle, name, { if value then 1 else 0 })
  elseif kind == "string" then
    native.Dnh_Material_SetTexture(self.handle, name, value)
  elseif kind == "table" then
    native.Dnh_Material_SetFloats(self.handle, name, value)
  else
    error("a material value is a number, boolean, list of numbers, texture name or nil, not a " .. kind, 2)
  end
end

-- A vec4 (or vec3, then alpha is left out) from a packed ARGB colour (see @std/core/color), as numbers from 0 to 1.
function Material:setColor(name, argb, withAlpha)
  local a, r, g, b = (argb // 0x1000000) % 256, (argb // 0x10000) % 256, (argb // 0x100) % 256, argb % 256
  if withAlpha == false then
    native.Dnh_Material_SetFloats(self.handle, name, { r / 255, g / 255, b / 255 })
  else
    native.Dnh_Material_SetFloats(self.handle, name, { r / 255, g / 255, b / 255, a / 255 })
  end
end

-- What uniform `name` holds for this material: a number for a single number, else the list of all its numbers. Nil for a sampler or a
-- name the shader does not declare.
function Material:get(name)
  local values = native.Dnh_Material_GetFloats(self.handle, name, 1024)
  if #values == 0 then return nil end
  if #values == 1 then return values[1] end
  return values
end

-- A new material with the same shader and a copy of these values (Godot's duplicate()).
function Material:duplicate()
  local handle = native.Dnh_Material_Duplicate(self.handle)
  if handle == 0 then return nil end
  return setmetatable({ handle = handle, shaderPath = self.shaderPath }, Material)
end

-- Lets go of the material; objects drawn with it keep it.
function Material:release() native.Dnh_Material_Release(self.handle) end

return Material
