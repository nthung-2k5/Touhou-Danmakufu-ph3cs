---
id: DOC-064
title: "Draw with a shader"
type: how-to
track: none
audience: shader-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [reference/shader-language.md, guides/sprites.md]
related: [reference/shader-language.md, guides/materials.md]
---

<!-- page: DOC-064 -->
# Draw with a shader

**Goal:** change how an object, or the whole picture, looks: waves, glows, dissolves, heat haze.

**You need** to know [how to show a sprite](guides/sprites.md).

A shader is a small program for the graphics card. The engine reads its own [shader language](reference/shader-language.md), written like Godot's, and
[plain GLSL](reference/glsl-contract.md). This page uses the first. Everything here works with both.

## Write a small shader

Save this as `wave.gdshader` beside your script. The name's ending does not matter:

```glsl
shader_type canvas_item;

uniform float strength = 0.01;
uniform vec4  tint = vec4(1.0);
varying vec4 look;

void vertex() { look = COLOR; }       // the object's own colour and alpha

void fragment() {
    vec2 uv = UV + vec2(sin(UV.y * 20.0 + TIME * 4.0) * strength, 0.0);
    COLOR = texture(TEXTURE, uv) * look * tint;
    if (COLOR.a <= 0.0) discard;
}
```

```text
 before             after
 +--------+         +--------+
 |  ####  |         |   #### |
 |  ####  |  --->   | ####   |      every row of the picture is moved sideways,
 |  ####  |         |   #### |      by an amount that depends on its height and the time
 +--------+         +--------+
```

<!-- TODO(visual): screenshots of a sprite before and after this shader. -->

- `fragment()` runs for each pixel and writes its `COLOR`. `vertex()` runs for each corner and may move it.
- **`COLOR` starts as the picture times the object's colour and alpha.** Change it, and the object can still fade. If you read `TEXTURE` yourself, as here, take
  the object's colour along from `vertex()`.
- `canvas_item` is for everything 2D. For models and other 3D objects, write `shader_type spatial;` and set `ALBEDO`, `ALPHA` and `EMISSION` instead.
- **Drop fully transparent pixels yourself**, as the last line does. Some blend modes do not look at the alpha, and would show the colour that a picture has
  stored under its transparent parts. The engine's own shaders and `spatial` ones do it for you.

## Draw an object with it

```csharp
sprite.SetShader(ScriptDirectory + "wave.gdshader");
sprite.ResetShader();                                    // back to normal
```

```lua
sprite:setShader(script.directory() .. "wave.gdshader")
sprite:resetShader()                                     -- back to normal
```

It works on everything a script draws, and on shots, items, enemies and the player. The numbers that float up when an item is
picked up cannot have one.

If the shader has a mistake, the object is drawn as before, and the log says what is wrong. In a message such as `0(12) : error`, 12 is the line in your file.

## Set its values

Every `uniform` can be set by name. Load the shader to get hold of it:

```csharp
if (Shader.Load(ScriptDirectory + "wave.gdshader") is { } wave)
{
    sprite.SetShader(wave.Path);
    wave.Set("strength", 0.03f);
    wave.Set("tint", new Vector4(1, 0.8f, 0.8f, 1));
}
```

```lua
local Shader = require("@std/draw/shader")
local wave = Shader.load(script.directory() .. "wave.gdshader")
if wave then
  sprite:setShader(wave.path)
  wave:setFloat("strength", 0.03)
  wave:setFloats("tint", { 1, 0.8, 0.8, 1 })
end
```

> **These values belong to the shader, not to the object.** Every object drawn with that file sees them. For values of its own, give an object a
> [material](guides/materials.md).

> **A name the shader does not have is ignored**, without an error. The same goes for a uniform that is declared but never used, because the compiler removes it.
> If a value seems to do nothing, check the spelling first.

You need not send the time: `TIME` is there already, in seconds.

## Add a second texture

Declare it, and give it a file by name:

```glsl
shader_type canvas_item;
uniform sampler2D mask;
uniform float amount = 0.5;

void fragment() {
    if (texture(mask, UV).r < amount) discard;      // dissolves where the mask is dark
}
```

```csharp
if (Shader.Load(ScriptDirectory + "dissolve.gdshader") is { } dissolve)
{
    sprite.SetShader(dissolve.Path);
    dissolve.SetTexture("mask", ScriptDirectory + "noise.png");
    yield return Tween.Value(0f, 1f, 60, v => dissolve.Set("amount", v));
}
```

```lua
local Shader = require("@std/draw/shader")
local Tween = require("@std/draw/tween")
local dissolve = Shader.load(script.directory() .. "dissolve.gdshader")
if dissolve then
  sprite:setShader(dissolve.path)
  dissolve:setTexture("mask", script.directory() .. "noise.png")
  Tween.playValue(0, 1, 60, function(v) dissolve:setFloat("amount", v) end)
end
```

A [render target's](guides/render-to-texture.md) name works in place of a file.

## Distort the screen

A shader can read what has been drawn below its object. Put a sprite over the area, and draw the screen again, slightly moved:

```glsl
shader_type canvas_item;
uniform sampler2D screen_tex : hint_screen_texture;

void fragment() {
    vec2 wobble = vec2(sin(SCREEN_UV.y * 40.0 + TIME * 6.0), 0.0) * SCREEN_PIXEL_SIZE * 3.0;
    COLOR = vec4(texture(screen_tex, SCREEN_UV + wobble).rgb, 1.0);
}
```

```csharp
RectF field = Stage.Frame;
var haze = new Sprite2D { DrawLayer = "background.top", DestRect = new RectF(0, 0, field.Width, field.Height) };
haze.SetShader(ScriptDirectory + "haze.gdshader");
```

```lua
local field = Stage.frame()
local haze = Objects.Sprite2D.new{ drawLayer = "background.top", destRect = Types.rect(0, 0, field.width, field.height) }
haze:setShader(script.directory() .. "haze.gdshader")
```

On `background.top` it bends the scenery only; on `effects.top`, the bullets too. The picture it reads holds everything on lower layers. Objects on the same
layer do not see each other.

**Each layer with such a shader copies the whole screen once.** Use it on one or two large sprites, not on many bullets.

## Change a whole range of layers

The original engine's `SetShaderI` drew a range of layers through a shader. There are two ways:

- **The shader needs only the picture below it:** put a sprite over it that reads the screen, as above.
- **The shader needs the range by itself**, or shall draw it larger, twice or elsewhere: [draw the range into a texture](guides/render-to-texture.md), hide the
  layers, and show the texture with a sprite that has the shader.

This is the second way for the background:

```csharp
var background = LayerRange.Between("background", "background.top");
string target = RenderTexture.Reserved(0);
RectF field = Stage.Frame;
Layers.Define("background.copy", above: "background.top");
var copy = new Sprite2D { DrawLayer = "background.copy", SourceRect = field, DestRect = new RectF(0, 0, field.Width, field.Height) };
copy.SetTexture(target);
copy.SetShader(ScriptDirectory + "wave.gdshader");
RenderTexture.SetVisible(background, false);
while (true)
{
    RenderTexture.Render(target, background);
    yield return Wait.Frame;
}
```

```lua
local Layers = require("@std/draw/layers")
local RenderTexture = require("@std/draw/rendertexture")
local background: Layers.Range = { from = "background", to = "background.top" }
local target = RenderTexture.reserved(0)
local field = Stage.frame()
Layers.define("background.copy", { above = "background.top" })
local copy = Objects.Sprite2D.new{
  drawLayer = "background.copy", sourceRect = field, destRect = Types.rect(0, 0, field.width, field.height),
}
copy:setTexture(target)
copy:setShader(script.directory() .. "wave.gdshader")
RenderTexture.setVisible(background, false)
while true do
  RenderTexture.render(target, background)
  yield()
end
```

Shaders of the original engine are in HLSL and have to be rewritten. The samples `SamplePS01` to `SamplePS03` show three of them in GLSL
([Samples](reference/samples.md)).
