---
id: DOC-024
title: "Shot and item sheets"
type: reference
track: none
audience: technical-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [../guides/fire-bullets.md, ../guides/items.md, ../csharp/assets.md]
---

<!-- page: DOC-024 -->
# Shot and item sheets

The files that name the graphics of a texture by id. They are [TOML](https://toml.io) files, in UTF-8.

| | C# | Luau |
| --- | --- | --- |
| enemy shots | `Shot.LoadEnemyShotData(path)` | `Shot.loadEnemyShotData(path)` |
| player shots | `Shot.LoadPlayerShotData(path)` | `Shot.loadPlayerShotData(path)` |
| items | `Item.LoadItemData(path)` | `Item.loadData(path)` |

A sheet of ph3 (`#UserShotData`, a `.txt`) is not read: [convert it](#convert-a-ph3-sheet).

## Example

```toml
image = "./shots.png"                           # the texture, "./" being the sheet's folder; required
delay = { id = 1, color = [255, 128, 128] }     # the spawn effect, for every shot below that has none of its own

[shot.Needle]
id = 1
rect = [0, 0, 16, 16]                           # left, top, right, bottom in the texture
render = "ADD"
collision = [ { circle = 3 } ]

[shot.2]                                        # a number instead of a name: it is the id
angular_velocity = { min = -3, max = 3 }        # a new number for each bullet
frames = [                                      # instead of rect: the pictures, in a loop
  { time = 4, rect = [16, 0, 32, 16] },
  { time = 4, rect = [32, 0, 48, 16] },
]
```

- Each graphic is a table: `[shot.<name>]` in a shot sheet, `[item.<name>]` in an item sheet. A file holds one kind.
- The name is yours to choose. The engine only uses the `id`; a C# build makes a [constant](../csharp/assets.md#name-shot-graphics) of the name. A
  name with anything but `a` to `z`, digits, `_` and `-` is written in quotes: `[shot."big ball"]`.
- A name that is a whole number is the id itself. Such a graphic has no `id` key and gets no constant.
- **A `{ }` has to stay on one line**; a `[ ]` may go over several.

## File keys

| Key | Value |
| --- | --- |
| `image` | the texture; required. A path that starts with `./` or `../` is relative to the sheet, any other to the game folder |
| `delay = { id, color }` | shot sheets only: the graphic and the colour of the spawn effect, for every shot that does not say its own |

A sheet that leaves out `delay`, or one of its two keys, takes it from the sheet loaded before it. The engine's default sheet is loaded first and has
`id = 0`.

## Shot keys

| Key | Value | At first |
| --- | --- | --- |
| `id` | the graphic's id, 0 or more; required, unless the name is a number | |
| `rect = [left, top, right, bottom]` | the picture in the texture | |
| `frames = [ { time, rect }, ... ]` | instead of `rect`: pictures shown in turn, each for `time` frames, in a loop | |
| `render` | the blend: `"ALPHA"`, `"ADD"` or `"ADD_RGB"`, `"ADD_ARGB"`, `"MULTIPLY"`, `"SUBTRACT"`, `"SHADOW"`, `"ALPHA_INV"` | `"ALPHA"` |
| `alpha` | the opacity, 0 to 255 | 255 |
| `delay = { id, color, render }` | the graphic, colour (`[red, green, blue]`) and blend of the spawn effect; any of the three. The id -1 is none | the file's; blend `"ADD_ARGB"` |
| `angular_velocity` | how fast the picture turns, degrees per frame: a number, or `{ min, max }` for a number between the two for each bullet | 0 |
| `fixed_angle` | `true`: the picture does not turn with the bullet's heading | `false` |
| `collision` | the [hit areas](#collision-keys) | a circle |

A graphic has either `rect` or `frames`.

## Collision keys

`collision` is a list of areas:

| Area | Shape |
| --- | --- |
| `{ circle = radius, at = [x, y] }` | a circle |
| `{ capsule = radius, from = [x, y], to = [x, y] }` | everything within `radius` of the line between two points |
| `{ rect = [width, height], at = [x, y], angle = a, corner = r }` | a rectangle; `corner` rounds its corners |

`at`, `angle` and `corner` may be left out: the middle of the picture, 0 and 0.

```text
        y (toward the top of the picture)
        ^
        |      angles go from x toward y
        |   /
        |  /
        +---------> x (to its right)
   centre of the picture, as it is drawn in the sheet
```

- A graphic may have any number of them.
- Without `collision`, the hit area is a circle with a third of the picture's smaller side as radius, less 3.
- **Hit areas of a sheet turn with the picture. Hit areas a script gives a shot (`SetHitCircle` ...) do not**, and their y runs down as the
  playfield's does.

## Item keys

| Key | Value | At first |
| --- | --- | --- |
| `id`, `rect`, `frames`, `render`, `alpha` | as for shots | |
| `scale` | the size it is drawn at, before the scale a script gives the item | 1 |
| `out = [left, top, right, bottom]` | the picture shown at the top edge while the item is above the playfield | none |
| `out_color = [red, green, blue]` | the colour that picture is multiplied by | white |
| `out_y` | the height of its centre | half the height of `rect` |
| `out_from` | it shows while the item's `y` is this or less | when the item is out of sight |
| `start_move` | how a new item moves: `"TO_POSITION"` (up, then it falls), `"DOWN"`, `"TO_PLAYER"`, `"NONE"` | `"TO_POSITION"` |
| `add_score` | `false`: picking the item up adds no score | `true` |
| `score_text` | `false`: the score does not float up | `true` |
| `get_event` | `false`: picking the item up raises no `ItemGet` | `true` |
| `on_player_down` | `"award"`: the player gets the item on the spot when hit; `"keep"`: nothing happens | `"keep"` |
| `bonus_score = { base, per_graze }` | what the item is worth when a cleared shot leaves it ([`SetBonusItem`](../guides/items.md#choose-what-cleared-shots-leave)): `base`, and `per_graze` more for each graze so far | 0 |

The type of a custom item (power, point) is not in the sheet: tell them apart by `id`.

### Built-in items

The built-in items are such a sheet themselves: `resource/stg/DefaultItems.toml` in the engine's folder. An item with one of their numbers in your own
sheet replaces theirs for the stage that loads it. Copy the table from that file and change what you want; `image` is then your sheet's.

| `id` | Item | `id` | Item |
| --- | --- | --- | --- |
| -65536 | `OneUp` | -65531 | `PowerSmall` |
| -65535 | `OneUpSmall` | -65530 | `Point` |
| -65534 | `Spell` | -65529 | `PointSmall` |
| -65533 | `SpellSmall` | -65527 | `Bonus` |
| -65532 | `Power` | | |

Any other negative number is an error.

## Errors

**A sheet with a mistake is not loaded at all.** The log says what is wrong and in which line, and the call returns `false`:

```text
Failed to load shot data: script/mygame/shots.toml: line 7: colision is not a key of a shot
```

Mistakes are: text that is not TOML, a key the engine does not know, a value of the wrong kind, a graphic without an id or picture, and an id given twice.
A C# project hears of them when it builds: see [Asset diagnostics](../csharp/build-checks.md#asset-diagnostics).

Loading a sheet whose id another loaded sheet has is no mistake: the graphic of the sheet loaded last counts.

## Convert a ph3 sheet

`tools/convert_sheet.py` in the engine's repository writes a `.toml` beside each `.txt` sheet. It needs Python 3.11 or later.

```powershell
python tools/convert_sheet.py path/to/my/game
```

- Give it files or folders. It leaves the old files, and text files that are no sheets, as they are. `--force` overwrites a `.toml` that exists.
- It prints a warning, with the line, for each thing the old engine skipped without a word and that is now left out: unknown keys, graphics without an id, and
  the first of two with the same id.
- Then load the new names in your scripts: `shots.toml` for `shots.txt`.

| ph3 | TOML |
| --- | --- |
| `#UserShotData`, `#UserItemData` | not needed |
| `shot_image`, `item_image` | `image` |
| `ShotData { id = 1 ... }`, `ItemData { ... }` | `[shot.1]`, `[item.1]` |
| `name = Needle` | `[shot.Needle]` with an `id` |
| `delay_id`, `delay_color`, `delay_render` | `delay = { id, color, render }` |
| `AnimationData { animation_data = (4, 0, 0, 16, 16) }` | `frames = [ { time = 4, rect = [0, 0, 16, 16] } ]` |
| `angular_velocity = rand(-3, 3)` | `angular_velocity = { min = -3, max = 3 }` |
| `collision = (3, 0, 4)` | `collision = [ { circle = 3, at = [0, 4] } ]` |
| `(1, 2, 3)`, `ADD`, `// comment` | `[1, 2, 3]`, `"ADD"`, `# comment` |

In ph3 a `delay_id` counted for the blocks after it, so a file could change it halfway. In TOML `delay` counts for the whole file; the converter writes
the others on their shots.
