---
id: DOC-021
title: "Built-in draw layers and layer ranges"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/draw-layers.md]
related: [../concepts/draw-layers.md, ../guides/draw-layers.md]
---

<!-- page: DOC-021 -->
# Built-in draw layers and layer ranges

The names an object can be drawn on, and the calls that work on them. What a layer is, and why order goes by names, is in
[Draw layers and what covers what](../concepts/draw-layers.md).

## Layers by space, bottom to top

The C# constants are in `Layers.Default`, the Luau ones in `Layers.default`.

| Space | Name | C# | Luau | Moved by the 2D camera | Used for |
| --- | --- | --- | --- | --- | --- |
| Background | `backdrop` | `Backdrop` | `backdrop` | no | the artwork around the playfield |
| | `panel` | `Panel` | `panel` | no | the score panel |
| | `panel.text` | `PanelText` | `panelText` | no | the text on it |
| Frame | `background` | `Background` | `background` | yes | the stage background, 3D included |
| | `background.top` | `BackgroundTop` | `backgroundTop` | yes | in front of the background |
| | `player`, `magiccircle` | `Player`, `MagicCircle` | `player`, `magicCircle` | yes | the player; magic circles (one place, two names) |
| | `enemies`, `items` | `Enemies`, `Items` | `enemies`, `items` | yes | enemies and bosses; items (one place, two names) |
| | `bullets` | `Bullets` | `bullets` | yes | shots; objects that were given no layer |
| | `effects` | `Effects` | `effects` | yes | explosions and the like |
| | `effects.top` | `EffectsTop` | `effectsTop` | yes | in front of them |
| | `hud` | `Hud` | `hud` | no | life bar, timer |
| | `hud.top` | `HudTop` | `hudTop` | no | in front of them |
| Screen | `overlay` | `Overlay` | `overlay` | no | what covers the whole screen |
| | `menu` | `Menu` | `menu` | no | menus |
| | `menu.highlight` | `MenuHighlight` | `menuHighlight` | no | the glow of the chosen entry |
| | `transition` | `Transition` | `transition` | no | fades |

Positions on `Background` and `Screen` layers are in screen pixels (640 x 480 by default), those on `Frame` layers in playfield pixels
(384 x 448 by default). In Luau the spaces are the strings `"background"`, `"frame"` and `"screen"`.

| | C# (`Layers`) | Luau (`@std/draw/layers`) |
| --- | --- | --- |
| add a name above another | `Layers.Define("bomb", above: "bullets")` | `Layers.define("bomb", { above = "bullets" })` |
| add one below another | `Layers.Define("cutin", below: "hud")` | `Layers.define("cutin", { below = "hud" })` |
| keep it still | `camera: false` | `camera = false` |
| is there such a name | `Layers.Has(name)` | `Layers.has(name)` |
| its space and camera flag | `Layers.Describe(name)` | `Layers.describe(name)` |
| the order of two names of one space | `Layers.IsBelow(a, b)` | `Layers.isBelow(a, b)` |

- A new name goes right next to its neighbour and takes over its space and camera flag. Of two put above `bullets`, the later one is the lower.
- Defining a name again the same way does nothing. **Defining it another way is an error.**
- `camera` is only for frame layers.
- A name cannot be moved or removed. **All defined names are forgotten when the last running script ends.**

## Layer ranges

`RenderTexture.Render`, `RenderTexture.SetVisible` and their Luau forms take a range.

| Range | C# (`LayerRange`) | Luau |
| --- | --- | --- |
| one name | `"bullets"` | `"bullets"` |
| a name to the top of its space | `LayerRange.Between("player", null)` | `{ from = "player" }` |
| the bottom of a space to a name | `LayerRange.Between(null, "player")` | `{ to = "player" }` |
| a name to another | `LayerRange.Between("background", "background.top")` | `{ from = "background", to = "background.top" }` |
| a whole space | `LayerRange.All(LayerSpace.Frame)` | `{ space = "frame" }` |

A range over two spaces, upside down, or with a name that is not defined, is an error.

```csharp
RenderTexture.SetVisible(LayerRange.Between("background", "background.top"), false);
RenderTexture.ShowAll();
```

```lua
RenderTexture.setVisible({ from = "background", to = "background.top" }, false)
RenderTexture.showAll()
```

## Order calls

For the objects a script draws with, on one layer.

| | C# | Luau | What changes |
| --- | --- | --- | --- |
| a number; higher is in front | `DrawOrder` | `drawOrder` | the object's number, 0 at first |
| in front of all on its layer | `BringToFront()` | `bringToFront()` | takes the highest number there |
| behind all on its layer | `SendToBack()` | `sendToBack()` | takes the lowest number there |
| just in front of another object | `BringInFrontOf(target)` | `bringInFrontOf(target)` | joins the target's layer and number |
| just behind another object | `SendBehind(target)` | `sendBehind(target)` | joins the target's layer and number |

- Equal numbers are drawn in the order the objects were made.
- The four calls act once. No other object's number changes.
- Shots, items, enemies and the player are drawn just in front of the objects with number 0 on their layer.
- `Stage.SetShotDrawLayers(shots, items)` / `Stage.setShotDrawLayers(shots, items)` puts the shots and items made from then on on other frame
  layers.
