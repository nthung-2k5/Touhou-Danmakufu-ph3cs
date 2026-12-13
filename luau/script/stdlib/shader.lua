-- Shader programs of a script's own (the old ObjShader_*). A file that starts with `shader_type canvas_item;` or `shader_type spatial;` is
-- in the engine's Godot-style shader language (see docs/scripting/shaders.md, "The shader language"). Otherwise it is
-- a GLSL file that follows the contract at the top of the engine's
-- Graphics/shaders/sprite2d.glsl (the engine compiles it as a vertex and a fragment shader from the one file: stage code goes between
-- `#ifdef VERTEX_SHADER` and `#ifdef FRAGMENT_SHADER`, and there is no #version line). Values the script gives it are `uniform`s of the
-- shader, by name. To change how a whole range of render priorities looks (the old SetShaderI) draw them into a texture (RenderTexture) and
-- show it with a sprite that has the shader.
--
--   local shader = Shader.load(script.directory() .. "Wave.glsl")
--   sprite:setShader(shader.path)               -- the shader an object is drawn with
--   shader:setFloat("frame_", t)                -- uniform float frame_;
--   shader:setFloats("waveColor_", {1, 0.1, 0.1}) -- uniform vec3 waveColor_;
--   shader:setTexture("textureMask_", path)     -- uniform sampler2D textureMask_;   (texture units 1 and up)
--
-- The values belong to the program: every object drawn with it sees them (for values of one object's own, see @std/material). A name the shader does not declare is ignored. Programs a script
-- loads are let go of when its stage ends.
local Shader = {}
Shader.__index = Shader

-- Loads a shader file (or "builtin:<name>" for one of the engine's own), or returns nil and why. `path` is what setShader takes.
function Shader.load(path)
  if native.Dnh_Shader_Load(path) == 0 then return nil, "cannot load the shader [" .. path .. "]" end
  return setmetatable({ path = path }, Shader)
end

function Shader:setFloat(name, value) native.Dnh_Shader_SetFloats(self.path, name, { value }) end

-- A vec2/vec3/vec4 from 2-4 numbers, a mat3 from 9, a mat4 from 16 (column by column).
function Shader:setFloats(name, values) native.Dnh_Shader_SetFloats(self.path, name, values) end

-- `uniform sampler2D name`: an image file, or a render target name (RenderTexture.reserved(n)).
function Shader:setTexture(name, texturePath) native.Dnh_Shader_SetTexture(self.path, name, texturePath) end

-- What uniform `name` holds: a number, or the list of its numbers (nil for a sampler or an undeclared name).
function Shader:get(name)
  local values = native.Dnh_Shader_GetFloats(self.path, name, 1024)
  if #values == 0 then return nil end
  if #values == 1 then return values[1] end
  return values
end

-- Back to the value the GLSL source gives it.
function Shader:reset(name) native.Dnh_Shader_Reset(self.path, name) end

return Shader
