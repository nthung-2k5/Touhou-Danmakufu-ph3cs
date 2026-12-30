# @std/draw/material

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/draw/material")`

Materials (Godot's ShaderMaterial): a shader with values of its own. Any number of materials can share one shader file, and each object
is drawn with the values of the material it was given - where a shader's own values (@std/draw/shader) are seen by every object drawn with
that file. A value a material does not set is the shader file's, else the one the GLSL source initialises it with, else zero.

```lua
local glow = Material.new(script.directory() .. "Glow.glsl")
glow:set("strength", 0.8)
sprite:setMaterial(glow)
boss:setMaterial(glow:duplicate())
```

Errors: Material.new returns nil and a message if the shader does not compile; a value of the wrong kind raises an error.

## Functions

- `Material.new(shader: string | { path: string }): (Material?, string?)` - A material drawing with `shader` (a path, "builtin:&lt;name>", or a Shader). Nil and why if it cannot load.

## Type `Material`

| field | type | |
| --- | --- | --- |
| `handle` | `number` |  |
| `shaderPath` | `string` | The shader it draws with. |
| `set` | `(self: Material, name: string, value: (number \| boolean \| { number } \| string)?) -> ()` | Sets uniform `name`: a number, boolean, list of numbers (vector, mat3/mat4 column by column, array), or an image file / render target name for a sampler2D. nil sets it back to the default. A name the shader does not declare is ignored. |
| `setColor` | `(self: Material, name: string, argb: number, withAlpha: boolean?) -> ()` | A vec4 (a vec3 with `withAlpha` false) from a packed ARGB colour, as numbers from 0 to 1. |
| `get` | `(self: Material, name: string) -> (number \| { number })?` | What the uniform holds for this material: a number, or the list of its numbers; nil for a sampler or an undeclared name. |
| `duplicate` | `(self: Material) -> Material?` | A new material with the same shader and a copy of these values. |
| `release` | `(self: Material) -> ()` | Lets go of the material; objects drawn with it keep it. |
