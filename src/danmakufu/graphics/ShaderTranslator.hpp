#pragma once

#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/RenderState.hpp"

namespace danmakufu {
//****************************************************************************
// The engine's Godot-style shader language
//	A shader file that starts with `shader_type canvas_item;` or `shader_type spatial;` is written the way Godot's are: uniforms with
//	hints and defaults, `varying`s, `render_mode`, and the functions vertex() and fragment() reading and writing built-ins (UV, COLOR,
//	VERTEX, ALBEDO, ...). It is translated here into the engine's own GLSL contract (Graphics/shaders/sprite2d.glsl), so a material, a
//	sprite, a shot or a mesh draws with it like with any other program. Compile errors still name the lines of the script's own file.
//
//	canvas_item: for everything 2D (sprites, primitives, text, shots, items, the 2D sprite list). Its built-ins follow Godot's: VERTEX
//	(vec2, the object's own space), UV, COLOR (in fragment(): the vertex colour times the texture, as in Godot), TEXTURE,
//	TEXTURE_PIXEL_SIZE, FRAGCOORD, TIME, MODEL_MATRIX, PI, TAU, E.
//	Both types can read the screen: a `uniform sampler2D name : hint_screen_texture;` (Godot 4) or SCREEN_TEXTURE (Godot 3), sampled at
//	SCREEN_UV (SCREEN_PIXEL_SIZE is one pixel of it). The picture is what the framebuffer being drawn into holds when the first such
//	object of a render priority is drawn (see FrameRenderer::screenTexture).
//	spatial: for 3D sprites, primitives and meshes. vertex() moves VERTEX and NORMAL (the object's own space); fragment() sets ALBEDO,
//	ALPHA, EMISSION and NORMAL, then the engine lights (one directional light, Blinn-Phong) and fogs the result as its own 3D shader does,
//	unless render_mode unshaded / fog_disabled. Unlike Godot, ALBEDO and ALPHA start as the vertex colour times the object's texture
//	(so a shader that only adds EMISSION keeps the object's look), and VERTEX and NORMAL in fragment() are in world space.
//
//	render_mode: blend_mix, blend_add, blend_sub, blend_mul, blend_disabled (replace the object's blend mode), unshaded; spatial also
//	fog_disabled, cull_back, cull_front, cull_disabled, depth_draw_opaque, depth_draw_always, depth_draw_never, depth_test_disabled.
//	Not available yet: light(), instance and global uniforms, hint_depth_texture / hint_normal_roughness_texture, and the instanced
//	particle lists.
//****************************************************************************

// Draw state a shader's render_mode sets in place of the object's own
struct ShaderRenderOverrides {
  Option<BlendMode> blend;
  Option<CullMode> cull;
  Option<bool> depthTest;
  Option<bool> depthWrite;
};

struct TranslatedShader {
  String glsl; // one source for both stages, as the engine compiles every shader file
  ShaderRenderOverrides overrides;
  Vec<String> screenSamplers; // the uniforms with hint_screen_texture
};

// True if `source` is written in the shader language: its first statement (after blank lines and comments) is `shader_type`
bool isShaderLanguage(Str source);

// The GLSL for `source`, or nothing with what is wrong in `errors` ("line N: ...")
Option<TranslatedShader> translateShader(Str source, Vec<String> &errors);
} // namespace danmakufu
