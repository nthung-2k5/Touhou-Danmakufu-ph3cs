# @std/ui/textmenu

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/ui/textmenu")`

The menus of the engine's own screens: a vertical text menu, and the arrow keys as a cursor.

```lua
local menu = TextMenu.new({ "Start", "Replay", "Quit" }, 260, 240)
local chosen: number?
repeat
  yield()
  chosen = menu:update()
until chosen
menu:delete()
```

## Functions

- `TextMenu.makeText(content: string, x: number, y: number, size: number, borderWidth: number?): Objects.Text` - A line of text in the look of the engine's menus: blue letters with a white border, on the stage layer.
- `TextMenu.new(labels: { string }, x: number, y: number, pitch: number?): TextMenu` - A menu with one entry per label, the first at (x, y), `pitch` pixels (default 32) apart.
- `DirectionPad.new(delay: number?, interval: number?): DirectionPad` - A pad that repeats after `delay` frames held (20 by default), then every `interval` frames (10 by default).

## Type `TextMenu`

A vertical menu: up and down (with hold-repeat) move, OK picks; the selected entry glows.

| field | type | |
| --- | --- | --- |
| `items` | `{ Objects.Text }` |  |
| `glows` | `{ Objects.Text }` |  |
| `selected` | `number` | The selected entry, from 0. |
| `update` | `(self: TextMenu) -> number?` | One frame of input: the number (from 1) of the chosen entry, or nil while still choosing. |
| `delete` | `(self: TextMenu) -> ()` |  |

## Type `DirectionPad`

The arrow keys as a menu cursor: one step on the press, then (after a delay) a step every few frames while held.

| field | type | |
| --- | --- | --- |
| `delay` | `number` |  |
| `interval` | `number` |  |
| `update` | `(self: DirectionPad) -> (number, number)` | The step to take this frame as dx, dy: 0, 0 for none. |
