--!strict
-- Scene transitions: the picture on screen when the transition is started is kept and drawn over whatever comes next, fading away.
local Transition = {}

--- The name the engine keeps the picture under; a sprite can show it with sprite:setTexture(Transition.TEXTURE).
Transition.TEXTURE = "__SCENE_TRANSITION__"

--- Keeps the picture that is on screen now (the last frame drawn: whatever is made before the next frame is not in it).
function Transition.capture(): () end

--- Draws a copy of what was on screen over the next scenes, reducing its alpha by `step` per frame (default 16). Call it in the same
--- frame the next scene is started. Returns at once; the fade runs as a task of the calling script.
function Transition.fade(step: number?): () end

return Transition
