---
id: DOC-054
title: "Draw into a texture"
type: how-to
track: none
audience: technical-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../reference/draw-layers.md]
related: [../reference/draw-layers.md, ../shaders.md]
---

<!-- page: DOC-054 -->
# Draw into a texture

**Goal:** take part of the picture, change it, and show it again: a blur, a mirror, a distorted background.

**You need** to know [draw layers](draw-layers.md).

The steps are always the same: draw a range of layers into a texture, hide those layers, and show the texture with a sprite.

```mermaid
flowchart LR
  L["layers background .. background.top"] -->|Render, every frame| T["texture __RESERVED...0"]
  T -->|SetTexture| S["sprite, with a shader if you like"]
  S --> P["the picture on screen"]
  L -.->|SetVisible false| P
```

## Render a range of layers

There are three textures of the size of the screen to use freely, `Reserved(0)` to `Reserved(2)`. **Ask for the drawing every frame:**

```csharp
string scene = RenderTexture.Reserved(0);
while (true)
{
    RenderTexture.Render(scene, LayerRange.Between("background", "background.top"));
    yield return Wait.Frame;
}
```

```lua
local RenderTexture = require("@std/draw/rendertexture")
local scene = RenderTexture.reserved(0)
while true do
  RenderTexture.render(scene, { from = "background", to = "background.top" })
  yield()
end
```

> **The call does not draw at once.** It is noted, and carried out when the frame is drawn, in the order you asked, before the layers themselves. So an object
> you change after the call still appears as it is at the end of the frame.

For a texture of your own size and name, make it once: `RenderTexture.Create("mirror", 384, 448)` / `RenderTexture.create("mirror", 384, 448)`. It stays
until you unload the name. A range has to stay within one space.

`RenderObject(target, object)` / `renderObject` draws a single object into a texture, even one that is not visible.

## Show the result with a sprite

The name works like a picture's path. The stage frame is at the same place in the texture as on the screen, so show that part of it:

```csharp
string scene = RenderTexture.Reserved(0);
RectF frame = Stage.Frame;
Layers.Define("copy", above: "background.top");
var copy = new Sprite2D
{
    DrawLayer = "copy",
    SourceRect = frame,
    DestRect = new RectF(0, 0, frame.Width, frame.Height),
};
copy.SetTexture(scene);
```

```lua
local RenderTexture = require("@std/draw/rendertexture")
local Layers = require("@std/draw/layers")
local scene = RenderTexture.reserved(0)
local frame = Stage.frame()
Layers.define("copy", { above = "background.top" })
local copy = Objects.Sprite2D.new{
  drawLayer = "copy",
  sourceRect = frame,
  destRect = Types.rect(0, 0, frame.width, frame.height),
}
copy:setTexture(scene)
```

**The sprite must not be on a layer you draw into that texture**, or it would show itself.

Now the picture is a sprite: tint it, scale it, or give it a [shader](../shaders.md#change-a-whole-range-of-layers).

## Hide the original layers

```csharp
var background = LayerRange.Between("background", "background.top");
RenderTexture.SetVisible(background, false);     // still drawn into textures
yield return Wait.Frames(300);
RenderTexture.ShowAll();
```

```lua
local RenderTexture = require("@std/draw/rendertexture")
local Layers = require("@std/draw/layers")
local background: Layers.Range = { from = "background", to = "background.top" }
RenderTexture.setVisible(background, false)      -- still drawn into textures
task.wait(300)
RenderTexture.showAll()
```

Show them again when the effect ends, also when it is cut short. In C#, put `ShowAll()` in a `finally` block.

## Blur motion

Keep two textures and take turns. Draw the scene into one, then the last frame's texture over it, half transparent:

```csharp
private IEnumerable<Yield> MotionBlur()
{
    RectF frame = Stage.Frame;
    Layers.Define("blur", above: "overlay");
    using var shown = new Sprite2D { DrawLayer = "blur", SourceRect = frame, DestRect = frame };
    using var last = new Sprite2D { Alpha = 224, Visible = false, SourceRect = frame, DestRect = frame };   // the alpha is the strength
    RenderTexture.SetVisible(LayerRange.All(LayerSpace.Frame), false);
    try
    {
        for (int i = 0; ; i++)
        {
            string now = RenderTexture.Reserved(i % 2);
            RenderTexture.Render(now, LayerRange.All(LayerSpace.Frame));
            if (i > 0)
            {
                last.SetTexture(RenderTexture.Reserved((i - 1) % 2));
                RenderTexture.RenderObject(now, last);
            }
            shown.SetTexture(now);
            yield return Wait.Frame;
        }
    }
    finally { RenderTexture.ShowAll(); }
}
```

```lua
local RenderTexture = require("@std/draw/rendertexture")
local Layers = require("@std/draw/layers")

local function motionBlur()
  local frame = Stage.frame()
  Layers.define("blur", { above = "overlay" })
  local shown = Objects.Sprite2D.new{ drawLayer = "blur", sourceRect = frame, destRect = frame }
  local last = Objects.Sprite2D.new{ alpha = 224, visible = false, sourceRect = frame, destRect = frame }   -- the alpha is the strength
  RenderTexture.setVisible({ space = "frame" }, false)
  for i = 0, 600 do
    local now = RenderTexture.reserved(i % 2)
    RenderTexture.render(now, { space = "frame" })
    if i > 0 then
      last:setTexture(RenderTexture.reserved((i - 1) % 2))
      RenderTexture.renderObject(now, last)
    end
    shown:setTexture(now)
    yield()
  end
  RenderTexture.showAll()
  shown:delete()
  last:delete()
end
```

The sample [`SampleE01`](../reference/samples.md) does this with a boss.

Every range you render is drawn once more. One or two a frame are fine; ten are not.

## Save a texture to a file

```csharp
if (!Texture.Save("", "screenshot.png")) Console.Error.WriteLine("not saved");     // "" is the whole screen, as last drawn
```

```lua
local Texture = require("@std/draw/texture")
local ok, why = Texture.save("", "screenshot.png")              -- "" is the whole screen, as last drawn
if not ok then warn(why) end
```

The ending of the name decides the format. For a texture of your own, give its name, one frame after you asked for the drawing. In Luau this writes a file, so the game has to [allow it](../concepts/script-trust.md); in the default
sandbox it is refused. For the bytes instead of a file, use `Texture.Encode` / `Texture.encode`.
