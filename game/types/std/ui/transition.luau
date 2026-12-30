--!strict
-- Scene transitions: the picture on screen when the transition is started is kept and drawn over whatever comes next, fading away.
--
--     Transition.capture()     -- the screen as it is
--     Transition.hold()        -- it stays while the next screen is built
--     task.wait(2)
--     Transition.release(30)   -- and fades away
local Transition = {}

--- The name the engine keeps the picture under; a sprite can show it with sprite:setTexture(Transition.TEXTURE).
Transition.TEXTURE = "__SCENE_TRANSITION__"

--- Keeps the picture that is on screen now (the last frame drawn: whatever is made before the next frame is not in it).
function Transition.capture(): () end

--- Captures the last drawn frame and holds it at full opacity in the engine's transition overlay until release() is called.
--- Survives stage teardowns so loading or priming the next stage never flashes black. `area` is what it covers: "screen" (the
--- default), or "frame", only the stage frame, so a HUD around it stays live. A picture already held is kept: "screen" then widens it,
--- "frame" does not narrow it.
function Transition.hold(area: string?): () end

--- Begins fading a held transition out over `fadeFrames` frames (default 16; <= 0 clears immediately).
function Transition.release(fadeFrames: number?): () end

--- Immediately clears any held or fading engine transition overlay.
function Transition.clear(): () end

--- Draws a copy of what was on screen over the next scenes, reducing its alpha by `step` per frame (default 16). Call it in the same
--- frame the next scene is started. Returns at once; the fade runs as a task of the calling script.
function Transition.fade(step: number?): () end

return Transition
