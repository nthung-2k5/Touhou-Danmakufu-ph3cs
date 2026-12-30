--!strict
-- Render-to-texture (the old RenderToTextureA1/B1) and hiding draw layers on screen (SetInvalidRenderPriorityA1).
--
-- Targets are named textures the size of the render area - the three reserved ones (RenderTexture.reserved) are free to use. Pass a
-- name to setTexture like a file path. Requests are carried out at the end of the frame, in order, before the layers are drawn.
--
--     RenderTexture.create("mirror", 384, 448)
--     local mirror = Objects.Sprite2D.new { drawLayer = "hud", position = Types.vec2(192, 224) }
--     mirror:setTexture("mirror")
--     mirror:setDestCenter()
--     while true do
--       RenderTexture.render("mirror", { from = "background", to = "effects" })
--       yield()
--     end
--
-- Errors: a layer name that is not defined, or a range over two spaces, raises an error.
local Objects = require("@std/draw/objects")
local Layers = require("@std/draw/layers")

local RenderTexture = {}

--- The name of reserved render target `index` (0-2) - GetReservedRenderTargetName.
function RenderTexture.reserved(index: number): string return "" end

--- RenderToTextureA1: draws the draw layers of `range` (@std/draw/layers: a name, { from, to } or { space }) into `target`, hidden ones
--- included. The frame's layers appear inside the stage frame's rectangle of the texture, as on screen. `clear` (default true) empties it first.
function RenderTexture.render(target: string, range: Layers.Range, clear: boolean?): () end

--- RenderToTextureB1: draws one object into `target` in screen coordinates, even if it is hidden. `clear` defaults to false.
function RenderTexture.renderObject(target: string, object: Objects.DanmakufuObject, clear: boolean?): () end

--- Hides or shows the draw layers of `range` on screen; their objects can still be drawn into textures (SetInvalidRenderPriorityA1).
function RenderTexture.setVisible(range: Layers.Range, visible: boolean): () end

--- CreateRenderTarget / CreateRenderTargetEx: a render target of your own, width x height pixels (the render size if left out), kept until Texture.unload(name). False if a picture of that name is in the way.
function RenderTexture.create(name: string, width: number?, height: number?): boolean return true end
--- ClearRenderTargetA1-A3: fills a render target with `color` (packed ARGB; transparent black if left out) - all of it, or only `rect` (pixels from its top-left corner) - at the end of the frame, in order with the render requests.
function RenderTexture.clear(name: string, color: number?, rect: { left: number, top: number, right: number, bottom: number }?): () end

--- Every draw layer visible again (ClearInvalidRenderPriority).
function RenderTexture.showAll(): () end

return RenderTexture
