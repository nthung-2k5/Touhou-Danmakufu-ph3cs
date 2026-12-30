---
id: DOC-050
title: "Add draw layers and change draw order"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../reference/draw-layers.md]
related: [../concepts/draw-layers.md, render-to-texture.md]
---

<!-- page: DOC-050 -->
# Add draw layers and change draw order

**Goal:** make things appear in front of or behind each other.

**You need** [the idea of layers](../concepts/draw-layers.md). Every name the engine has is in [Draw layers](../reference/draw-layers.md).

## Put an object on a layer

```csharp
var flash = new Sprite2D { DrawLayer = "effects" };      // in front of the bullets
flash.DrawLayer = "background.top";                      // behind the player and the enemies
```

```lua
local flash = Objects.Sprite2D.new{ drawLayer = "effects" }   -- in front of the bullets
flash.drawLayer = "background.top"                            -- behind the player and the enemies
```

| For | Layer |
| --- | --- |
| scenery | `background` |
| glows, explosions, cut-ins | `effects` |
| counters and texts in the stage frame | `hud` |
| something beside the stage frame | `panel` |
| a menu or a title over everything | `menu` |

An object without a layer is drawn with the bullets.

**Mind the coordinates.** `panel`, `overlay`, `menu` and the other names outside the frame count from the corner of the whole picture, not of the playfield.

## Add a layer next to another

When your things need an order among themselves, add a name. Do it once, before you use it:

```csharp
Layers.Define("bomb", above: "bullets");
var light = new Sprite2D { DrawLayer = "bomb" };
```

```lua
local Layers = require("@std/draw/layers")
Layers.define("bomb", { above = "bullets" })
local light = Objects.Sprite2D.new{ drawLayer = "bomb" }
```

- It goes directly next to the name you give. Of two names both put above `bullets`, the later one is directly above it.
- Defining the same name again the same way does nothing, so every script that needs it can do so. Defining it in another place is an error.
- There can be as many as you like. A layer cannot be moved or removed while scripts run.

## Keep a layer still when the camera moves

`Stage.Shake` and the 2D camera move everything up to `effects.top`. `hud` and `hud.top` stay. For a layer of your own, say so:

```csharp
Layers.Define("cutin", below: "hud", camera: false);
```

```lua
local Layers = require("@std/draw/layers")
Layers.define("cutin", { below = "hud", camera = false })
```

## Reorder within a layer

On the same layer, the object made later is in front. Change that with a number, higher being in front, or with a call:

```csharp
panel.DrawOrder = -1;            // behind the others, which are at 0
label.BringInFrontOf(panel);     // joins the panel's layer
sprite.BringToFront();
sprite.SendToBack();
label.SendBehind(sprite);
```

```lua
panel.drawOrder = -1             -- behind the others, which are at 0
label:bringInFrontOf(panel)      -- joins the panel's layer
sprite:bringToFront()
sprite:sendToBack()
label:sendBehind(sprite)
```

> **These calls act once.** An object does not follow its neighbour: if you move the panel to another layer later, the label stays where it was.

Shots, items, enemies and the player are drawn by the engine, right in front of the objects numbered 0 on their layer. A sprite on `bullets` with a
`DrawOrder` above 0 covers the bullets. 3D objects on one layer hide each other by distance, whatever their number.

## Move shots and items to other layers

This holds for the shots and items made from now on:

```csharp
Layers.Define("bullets.high", above: "effects");
Stage.SetShotDrawLayers(shots: "bullets.high", items: "items");
```

```lua
local Layers = require("@std/draw/layers")
Layers.define("bullets.high", { above = "effects" })
Stage.setShotDrawLayers("bullets.high", "items")
```

Both names have to be in the stage frame. To treat a whole range of layers as one picture, see
[Draw layers into a texture](render-to-texture.md).
