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

The text files that name the graphics of a texture by id. The format is ph3's, so a ph3 sheet loads as it is.

| | C# | Luau |
| --- | --- | --- |
| enemy shots | `Shot.LoadEnemyShotData(path)` | `Shot.loadEnemyShotData(path)` |
| player shots | `Shot.LoadPlayerShotData(path)` | `Shot.loadPlayerShotData(path)` |
| items | `Item.LoadItemData(path)` | `Item.loadData(path)` |

## Example

```text
#UserShotData

shot_image = "./shots.png"      // the texture, "./" being the sheet's folder; required
delay_id = 1                    // the spawn effect's graphic, for every ShotData below that names none
delay_color = (255, 128, 128)   // its colour

ShotData {
    id = 1
    rect = (0, 0, 16, 16)       // left, top, right, bottom in the texture
    render = ADD
    collision = (3)
}
ShotData {
    id = 2
    AnimationData {             // instead of rect: the frames, in a loop
        animation_data = (4, 16, 0, 32, 16)   // frames shown, then left, top, right, bottom
        animation_data = (4, 32, 0, 48, 16)
    }
    angular_velocity = rand(-3, 3)   // a new number for each bullet
}
```

## File keys

| Key | Value |
| --- | --- |
| `#UserShotData`, `#UserItemData` | the first line: which kind of sheet it is |
| `shot_image`, `item_image` | the texture; required. A path that starts with `./` or `../` is relative to the sheet, any other to the game folder |
| `delay_id` | the graphic of the spawn effect, for every `ShotData` after it that has none |
| `delay_color = (r, g, b)` | its colour |

`//` starts a comment.

## ShotData keys

| Key | Value | At first |
| --- | --- | --- |
| `id` | the graphic's id. A block without one is skipped; of two with the same id the later counts | |
| `rect = (left, top, right, bottom)` | the picture in the texture | |
| `AnimationData { animation_data = (frames, left, top, right, bottom) ... }` | instead of `rect`: pictures shown in turn, each for that many frames, in a loop | |
| `render` | the blend: `ALPHA`, `ADD` or `ADD_RGB`, `ADD_ARGB`, `MULTIPLY`, `SUBTRACT`, `SHADOW`, `ALPHA_INV` | `ALPHA` |
| `alpha` | the opacity, 0 to 255 | 255 |
| `delay_id`, `delay_color`, `delay_render` | the graphic, colour and blend of the spawn effect | the file's |
| `angular_velocity` | how fast the picture turns, degrees per frame: a number, or `rand(min, max)` for each bullet | 0 |
| `fixed_angle` | `true`: the picture does not turn with the bullet's heading | `false` |
| `collision`, `collision_capsule`, `collision_rect` | the [hit area](#collision-keys) | a circle |
| `name` | skipped by the engine; a C# build makes a [constant](../csharp/assets.md) of it | |

## Collision keys

| Key | Shape |
| --- | --- |
| `collision = (radius)`, `(radius, x, y)` | a circle |
| `collision_capsule = (radius, x1, y1, x2, y2)` | everything within `radius` of the line between two points |
| `collision_rect = (width, height)`, `(width, height, x, y, angle, cornerRadius)` | a rectangle; `angle` and `cornerRadius` may be left out |

```text
        y (toward the top of the picture)
        ^
        |      angles go from x toward y
        |   /
        |  /
        +---------> x (to its right)
   centre of the picture, as it is drawn in the sheet
```

- A block may have any number of them.
- With none, the hit area is a circle with a third of the picture's smaller side as radius, less 3.
- **Hit areas of a sheet turn with the picture. Hit areas a script gives a shot (`SetHitCircle` ...) do not**, and their y runs down as the
  playfield's does.

## ItemData keys

| Key | Value | At first |
| --- | --- | --- |
| `id`, `rect`, `AnimationData`, `render`, `alpha`, `name` | as in `ShotData` | |
| `scale` | the size it is drawn at, before the scale a script gives the item | 1 |
| `out = (left, top, right, bottom)` | the picture shown at the top edge while the item is above the playfield | none |
| `out_color = (r, g, b)` | the colour that picture is multiplied by | white |
| `out_y` | the height of its centre | half the height of `rect` |
| `out_from` | it shows while the item's `y` is this or less | when the item is out of sight |
| `start_move` | how a new item moves: `TO_POSITION` (up, then it falls), `DOWN`, `TO_PLAYER`, `NONE` | `TO_POSITION` |
| `add_score` | `false`: picking the item up adds no score | `true` |
| `score_text` | `false`: the score does not float up | `true` |
| `get_event` | `false`: picking the item up raises no `ItemGet` | `true` |
| `on_player_down` | `award`: the player gets the item on the spot when hit; `keep`: nothing happens | `keep` |
| `bonus_score = (base, per graze)` | what the item is worth when a cleared shot leaves it ([`SetBonusItem`](../guides/items.md#choose-what-cleared-shots-leave)): `base`, and `per graze` more for each graze so far | 0 |

The keys from `scale` on are this engine's own (`out` is ph3's). The type of a custom item (power, point) is not in the sheet: tell them apart
by `id`.

### Built-in items

The built-in items are such a sheet themselves: `resource/stg/DefaultItems.txt` in the engine's folder. A block with one of their numbers in your
own sheet replaces theirs for the stage that loads it. Copy the block from that file and change what you want; `item_image` is then your
sheet's.

| `id` | Item | `id` | Item |
| --- | --- | --- | --- |
| -65536 | `OneUp` | -65531 | `PowerSmall` |
| -65535 | `OneUpSmall` | -65530 | `Point` |
| -65534 | `Spell` | -65529 | `PointSmall` |
| -65533 | `SpellSmall` | -65527 | `Bonus` |
| -65532 | `Power` | | |

Blocks with any other negative number are skipped.

## Errors

- A sheet that cannot be read is logged with the line it stopped at, and the call returns `false`.
- **A key the engine does not know is skipped silently**: `colision = (3)` leaves the default circle. In a C# project the build reports it as
  [DMK1006](../csharp/build-checks.md#asset-diagnostics).
