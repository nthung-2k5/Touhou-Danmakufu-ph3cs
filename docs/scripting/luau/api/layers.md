# @std/draw/layers

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/draw/layers")`

Named draw layers: where an object is drawn, by name. Each name says which space it is drawn in, whether the 2D camera moves it,
and where it sits among the other names of its space. Objects take a name (drawLayer); render-to-texture and hidden bands take
names too (@std/draw/rendertexture).

```lua
Layers.define("bomb", { above = "bullets" })                  -- once, by the game (or the player script)
Layers.define("cutin", { below = "hud", camera = false })
local flash = Objects.Sprite2D.new { drawLayer = "bomb" }
```

Spaces, drawn in this order: "background" (behind the stage frame, screen pixels), "frame" (the stage frame, its own pixels; 3D
objects use the 3D camera, `camera` is about the 2D one) and "screen" (over everything, screen pixels). The engine's names, bottom
to top: backdrop, panel, panel.text (background); background .. background.top, player and magiccircle, enemies and items, bullets, effects,
effects.top (moved by the 2D camera), hud, hud.top (not moved) (frame); overlay, menu, menu.highlight, transition (screen).

Errors: define raises an error for a name defined already in another place, without a neighbour (or with two), and for `camera`
outside the frame; describe, isBelow and a range do for a name that is not defined.

## Functions

- `Layers.define(name: string, options: DefineOptions)` - Makes the draw layer `name` above or below an existing one. Defining it again the same way does nothing; another way is an error. The new layer is right next to the one given: of two put above the same one, the later is the lower.
- `Layers.has(name: string): boolean` - True if `name` has been made.
- `Layers.describe(name: string): (Space, boolean)` - The space of `name` and whether the 2D camera moves it; an error if there is no such name.
- `Layers.isBelow(a: string, b: string): boolean` - True if `a` is drawn under `b` (same space only). Names drawn together (enemies, items) are neither.

## Type `Space`

## Type `DefineOptions`

| field | type | |
| --- | --- | --- |
| `above` | `string?` | Put it just above this name (in its space)... |
| `below` | `string?` | ... or just below this one. |
| `space` | `Space?` | Must be the space of the name it is put next to, if given. |
| `camera` | `boolean?` | Frame only: whether the 2D camera moves it (by default, what the name it is put next to does). |

## Type `Range`

A name (that layer alone), or `from` .. `to` (either left out: the bottom or the top of the space), or all of a `space`.

## Type `DefaultNames`

The engine's own draw layer names (Layers.default), bottom to top in each space.

| field | type | |
| --- | --- | --- |
| `backdrop` | `"backdrop"` | "backdrop" (background space) |
| `panel` | `"panel"` | "panel" (background space) |
| `panelText` | `"panel.text"` | "panel.text" (background space) |
| `background` | `"background"` | "background" (frame space) |
| `backgroundTop` | `"background.top"` | "background.top" (frame space) |
| `player` | `"player"` | "player" (frame space) |
| `magicCircle` | `"magiccircle"` | "magiccircle" (frame space) |
| `enemies` | `"enemies"` | "enemies" (frame space) |
| `items` | `"items"` | "items" (frame space) |
| `bullets` | `"bullets"` | "bullets" (frame space) |
| `effects` | `"effects"` | "effects" (frame space) |
| `effectsTop` | `"effects.top"` | "effects.top" (frame space) |
| `hud` | `"hud"` | "hud" (frame space) |
| `hudTop` | `"hud.top"` | "hud.top" (frame space) |
| `overlay` | `"overlay"` | "overlay" (screen space) |
| `menu` | `"menu"` | "menu" (screen space) |
| `menuHighlight` | `"menu.highlight"` | "menu.highlight" (screen space) |
| `transition` | `"transition"` | "transition" (screen space) |
