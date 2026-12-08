--!strict
-- Render-to-texture (the old RenderToTextureA1/B1) and hiding render priorities (SetInvalidRenderPriorityA1).
--
-- Targets are named textures the size of the render area - the three reserved ones (RenderTexture.reserved) are free to use. Pass a
-- name to setTexture like a file path. Requests are carried out at the end of the frame, in order, before the layers are drawn.
local Objects = require("@std/objects")

local RenderTexture = {}

--- The name of reserved render target `index` (0-2) - GetReservedRenderTargetName.
function RenderTexture.reserved(index: number): string return "" end

--- RenderToTextureA1: draws render priorities priorityMin..priorityMax (whole hundredths, 0-100: a renderPriority of 0.45 is 45) of `layer` (an Enums.RenderLayer) into `target`, hidden ones included. World
--- content appears inside the stage frame's rectangle of the texture, laid out as on screen. `clear` (default true) empties it first.
function RenderTexture.render(target: string, layer: number, priorityMin: number, priorityMax: number, clear: boolean?): () end

--- RenderToTextureB1: draws one object into `target` in screen coordinates, even if it is hidden. `clear` defaults to false.
function RenderTexture.renderObject(target: string, object: Objects.DanmakufuObject, clear: boolean?): () end

--- Hides or shows a range of render priorities (whole hundredths, 0-100) on screen; their objects can still be drawn into textures (SetInvalidRenderPriorityA1).
function RenderTexture.setRenderPrioritiesVisible(layer: number, priorityMin: number, priorityMax: number, visible: boolean): () end

--- CreateRenderTarget / CreateRenderTargetEx: a render target of your own, width x height pixels (the render size if left out), kept until Texture.unload(name). False if a picture of that name is in the way.
function RenderTexture.create(name: string, width: number?, height: number?): boolean return true end
--- ClearRenderTargetA1-A3: fills a render target with `color` (packed ARGB; transparent black if left out) - all of it, or only `rect` (pixels from its top-left corner) - at the end of the frame, in order with the render requests.
function RenderTexture.clear(name: string, color: number?, rect: { left: number, top: number, right: number, bottom: number }?): () end

--- Everything visible again (ClearInvalidRenderPriority).
function RenderTexture.clearHiddenRenderPriorities(): () end

return RenderTexture
