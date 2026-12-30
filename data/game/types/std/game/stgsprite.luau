--!strict
-- A stage object drawn as a sprite of its own picture: an enemy or the player (shots and items take theirs from a shot or item sheet).
-- Give it a texture and its rectangles, or let a sprite animation file pick them (animate).
--
--     boss:setTexture(script.directory() .. "boss.png")
--     boss:setSourceRect(Types.rect(0, 0, 64, 64))
--     boss:setDestCenter()
local StgObject = require("@std/game/stgobject")
local Types = require("@std/core/types")

--- The values an object's animation rules read (obj.anim): set any name to a number or a boolean.
export type Anim = {
  --- True if the object shows the clip `clip` now.
  isPlaying: (self: Anim, clip: string) -> boolean,
  [string]: any,
}

export type StgSpriteObject = StgObject.StgObject & {
  --- ObjPrim_SetTexture: the picture the object is drawn from.
  setTexture: (self: StgSpriteObject, path: string) -> (),
  --- The part of the texture the object shows.
  setSourceRect: (self: StgSpriteObject, rect: Types.Rect) -> (),
  --- ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after setSourceRect).
  setDestCenter: (self: StgSpriteObject) -> (),
  setDestRect: (self: StgSpriteObject, rect: Types.Rect) -> (),
  --- Animates the object with a sprite animation file (frames, clips, and rules picking the clip from its movement and from
  --- obj.anim); the stage shows the right frame every frame. False if the file is missing or malformed.
  animate: (self: StgSpriteObject, path: string) -> boolean,
  --- Stops animating the object: it keeps the frame it shows.
  stopAnimating: (self: StgSpriteObject) -> (),
  --- The values its animation rules read, by name (true/false count as 1/0, unset is 0): boss.anim.concentrate = true.
  anim: Anim,
}

return {}
