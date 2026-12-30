---
id: DOC-065
title: "Give objects their own shader values with materials"
type: how-to
track: none
audience: shader-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../shaders.md]
related: [../shaders.md]
---

<!-- page: DOC-065 -->
# Give objects their own shader values with materials

**Goal:** two objects with the same shader, but different values.

**You need** a [shader that works](../shaders.md).

Values you set on a shader are seen by every object that uses it. A **material** is a shader together with values of its own. Each object is drawn with the
values of the material you gave it.

```text
                              material "glow"            boss
  glow.gdshader  <-----------  strength 0.8   <--------  sprite
                 <-----------  tint red
                 \
                  \            material "blue"           enemy
                   `---------  strength 0.8   <--------  shot
                               tint blue
```

The examples use this shader, `glow.gdshader`:

```glsl
shader_type canvas_item;
uniform float strength = 0.5;
uniform vec4  tint = vec4(1.0);

void fragment() {
    COLOR.rgb = mix(COLOR.rgb, tint.rgb, strength);      // COLOR is the picture times the object's own colour
    if (COLOR.a <= 0.0) discard;
}
```

## Make a material

```csharp
Material red = Material.Create(ScriptDirectory + "glow.gdshader") ?? throw new InvalidOperationException("glow.gdshader");
sprite.SetMaterial(red);
sprite.ResetShader();                        // takes it off again
```

```lua
local Material = require("@std/draw/material")
local red, why = Material.new(script.directory() .. "glow.gdshader")
if not red then error(why) end
sprite:setMaterial(red)
sprite:resetShader()                         -- takes it off again
```

If the shader cannot be used, you get null / nil. The log says why.

A material works on everything a shader works on: drawn objects, shots, items, enemies and the player.

## Set values and colours

```csharp
glow.Set("strength", 0.8f);
glow.Set("tint", new Rgba(255, 64, 64, 255));        // a colour becomes four numbers from 0 to 1
glow.Reset("strength");                              // back to the default
float now = glow.Get("strength")[0];
```

```lua
local Material = require("@std/draw/material")
local glow = Material.new(script.directory() .. "glow.gdshader")
if glow then
  glow:set("strength", 0.8)                          -- a number, a boolean, a list of numbers, or a picture's path
  glow:setColor("tint", 0xFFFF4040)                  -- packed: alpha, red, green, blue
  glow:set("strength", nil)                          -- back to the default
  print(glow:get("strength"))
end
```

A value you do not set is the one of the shader (`Shader.Set`), then the default in the file, then zero. A name the shader does not have is ignored.

A change is seen at once by every object that has this material.

## Duplicate it for a variant

A duplicate has the same shader and a copy of the values. From then on the two are independent:

```csharp
Material blue = glow.Duplicate();
blue.Set("tint", new Rgba(64, 64, 255, 255));
Boss.SetMaterial(blue);
```

```lua
local Material = require("@std/draw/material")
local glow = Material.new(script.directory() .. "glow.gdshader")
local blue = glow and glow:duplicate()
if blue then
  blue:setColor("tint", 0xFF4040FF)
  boss:setMaterial(blue)
end
```

## Share one between many shots

> **Objects with different materials are drawn separately.** Shots that share one are drawn together. A thousand shots with a material each are a thousand
> drawing calls; with one material they are a few.

So make the material once, and give it to all the shots that look alike:

```csharp
foreach (Shot bullet in Shot.Fire(x, y, DS.BALL_M_RED, Motion.Linear(speed: 2), Shape.Ring(36)))
    bullet.SetMaterial(glow);
```

```lua
local Material = require("@std/draw/material")
local glow = Material.new(script.directory() .. "glow.gdshader")
if glow then
  for _, bullet in Shot.fire(x, y, { style = DS.BALL_M_RED, motion = Motion.linear{ speed = 2 }, shape = Shape.ring{ n = 36 } }) do
    bullet:setMaterial(glow)
  end
end
```

For a small difference between shots, such as the colour, use what each shot has anyway: its `SetColor` is already in `COLOR`, and does not split
the batch.

## Release it

A material lasts until the stage ends. If you make many, for example one for each attack, let go of those that are done with:

```csharp
glow.Release();
```

```lua
local Material = require("@std/draw/material")
local glow = Material.new(script.directory() .. "glow.gdshader")
if glow then glow:release() end
```

Objects that are still drawn with it keep it.
