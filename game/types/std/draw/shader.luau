--!strict
-- Shader programs of a script's own (the old ObjShader_*). A file that starts with `shader_type canvas_item;` or `shader_type spatial;` is
-- in the engine's Godot-style shader language (docs/scripting/reference/shader-language.md). Otherwise it is
-- a GLSL file that follows the contract at the top of the engine's
-- Graphics/shaders/sprite2d.glsl (one file, `#ifdef VERTEX_SHADER` / `#ifdef FRAGMENT_SHADER`, no #version line). Values the script gives
-- it are `uniform`s of the shader, by name. To change how a whole range of render priorities looks (the old SetShaderI) draw them into a texture
-- (RenderTexture) and show it with a sprite that has the shader.
-- Shots and items with a picture of their own are drawn, as in ph3, many to a draw call: their place, turn, scale and colour are already
-- in their vertices (a_Position, a_Color), and g_Model is the identity and g_Color white.
--
--     local shader = Shader.load(script.directory() .. "Wave.glsl")
--     sprite:setShader(shader.path)
--     shader:setFloat("frame_", t)
export type Shader = {
  --- What setShader takes.
  path: string,
  --- `uniform float name;`
  setFloat: (self: Shader, name: string, value: number) -> (),
  --- `uniform vec2/vec3/vec4 name;` from 2-4 numbers, `mat3` from 9, `mat4` from 16 (column by column).
  setFloats: (self: Shader, name: string, values: { number }) -> (),
  --- `uniform sampler2D name;` (texture units 1 and up): an image file, or a render target name (RenderTexture.reserved(n)).
  setTexture: (self: Shader, name: string, texturePath: string) -> (),
  --- What the uniform holds: a number, or the list of its numbers; nil for a sampler or an undeclared name.
  get: (self: Shader, name: string) -> (number | { number })?,
  --- Back to the value the GLSL source gives it.
  reset: (self: Shader, name: string) -> (),
}

local Shader = {}

--- Loads a shader file (or "builtin:<name>" for one of the engine's own). (Typed as always found: it is nil, with a reason, if the file cannot
--- be read.) The values belong to the program: every
--- object drawn with it sees them (see @std/draw/material for values of one object's own); programs a script loads are let go of when its stage ends.
function Shader.load(path: string): Shader return nil :: any end

return Shader
