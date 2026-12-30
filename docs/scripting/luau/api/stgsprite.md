# @std/game/stgsprite

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/stgsprite")`

A stage object drawn as a sprite of its own picture: an enemy or the player (shots and items take theirs from a shot or item sheet).
Give it a texture and its rectangles, or let a sprite animation file pick them (animate).

```lua
boss:setTexture(script.directory() .. "boss.png")
boss:setSourceRect(Types.rect(0, 0, 64, 64))
boss:setDestCenter()
```

## Type `Anim`

The values an object's animation rules read (obj.anim): set any name to a number or a boolean.

| field | type | |
| --- | --- | --- |
| `isPlaying` | `(self: Anim, clip: string) -> boolean` | True if the object shows the clip `clip` now. |
| `[string]` | `any` |  |

## Type `StgSpriteObject` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `setTexture` | `(self: StgSpriteObject, path: string) -> ()` | ObjPrim_SetTexture: the picture the object is drawn from. |
| `setSourceRect` | `(self: StgSpriteObject, rect: Types.Rect) -> ()` | The part of the texture the object shows. |
| `setDestCenter` | `(self: StgSpriteObject) -> ()` | ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after setSourceRect). |
| `setDestRect` | `(self: StgSpriteObject, rect: Types.Rect) -> ()` |  |
| `animate` | `(self: StgSpriteObject, path: string) -> boolean` | Animates the object with a sprite animation file (frames, clips, and rules picking the clip from its movement and from obj.anim); the stage shows the right frame every frame. False if the file is missing or malformed. |
| `stopAnimating` | `(self: StgSpriteObject) -> ()` | Stops animating the object: it keeps the frame it shows. |
| `anim` | `Anim` | The values its animation rules read, by name (true/false count as 1/0, unset is 0): boss.anim.concentrate = true. |
