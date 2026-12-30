--!strict
-- The parts a player script is configured from, instead of hand-written state machines: the burst shot controller and the movement
-- speeds; bombs are scenes (@std/core/scene). RumiaPlayer uses all of them.
--
--   local Parts = require("@std/game/playerparts")
--   local shot = Parts.burst {
--     period = 5, length = 30, offsetY = -16,
--     unfocused = { { speed = 15, angle = 270, damage = 1.7, penetration = 3, graphic = 1 }, ... },
--     focused = { ... },
--   }
--   task.spawn(shot.run, shot, player)            -- fires for as long as the task runs

local Player = require("@std/game/player")

--- One player shot of a volley: speed in px/frame, angle in degrees.
export type VolleyShot = { speed: number, angle: number, damage: number, penetration: number, graphic: number }

export type BurstOptions = {
  --- Frames between volleys (a volley on the burst's first frame, then every `period`).
  period: number,
  --- Frames a burst lasts.
  length: number,
  --- Where the shots start, relative to the player.
  offsetX: number?,
  offsetY: number?,
  --- The volley fired while focus is not held, and the one while it is (the unfocused one if left out).
  unfocused: { VolleyShot }?,
  focused: { VolleyShot }?,
  --- Called every frame of a burst while focused.
  onFocusedBurst: (() -> ())?,
  --- Called every frame the controller works while not focused.
  onUnfocused: (() -> ())?,
}

export type Burst = {
  period: number,
  length: number,
  --- Frames into the burst (-1: not firing).
  frame: number,
  --- Another burst starts when this one ends (shot held through it).
  queued: boolean,
  --- One frame of the controller: nothing while the player is not in its normal state.
  step: (self: Burst, player: Player.Player) -> (),
  --- True while a burst is on.
  isFiring: (self: Burst) -> boolean,
  --- Works every frame, forever: run it as a task.
  run: (self: Burst, player: Player.Player) -> (),
}

local Parts = {}

--- A burst shot controller. Pressing shot starts a burst of `length` frames firing a volley every `period` frames; a tap still fires
--- a whole burst, and holding shot through a burst starts the next one right after it.
function Parts.burst(options: BurstOptions): Burst return nil :: any end

--- Sets the player's speeds in px/frame: normal and focused (the normal one if left out).
function Parts.movement(player: Player.Player, options: { speed: number, focused: number? }) end

return Parts
