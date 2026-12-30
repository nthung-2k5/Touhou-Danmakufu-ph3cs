-- Render-to-texture (the old RenderToTextureA1/B1) and hiding draw layers on screen (SetInvalidRenderPriorityA1).
--
-- Targets are named textures the size of the render area - the three reserved ones (RenderTexture.reserved) are free to use. Pass a
-- name to setTexture like a file path. Requests are carried out at the end of the frame, in order, before the layers are drawn.
--
-- What to draw or hide is a range of draw layers (@std/draw/layers): a name (that layer alone), { from = "player", to = "effects" } (either
-- end left out: the bottom or the top of its space), or { space = "frame" } (all of it).
local Layers = require("@std/draw/layers")

local RenderTexture = {}

-- The name of reserved render target `index` (0-2) - GetReservedRenderTargetName.
function RenderTexture.reserved(index) return "__RESERVED_RENDER_TARGET__" .. index end

-- RenderToTextureA1: draws the draw layers of `range` into `target`, hidden ones included. The frame's layers appear inside the stage
-- frame's rectangle of the texture, laid out as on screen. `clear` (default true) empties it first.
function RenderTexture.render(target, range, clear)
  local layer, low, high = Layers._range(range)
  native.Dnh_RenderToTexture(target, layer, low, high, clear == false and 0 or 1)
end

-- RenderToTextureB1: draws one object into `target` in screen coordinates, even if it is hidden. `clear` defaults to false.
function RenderTexture.renderObject(target, object, clear)
  native.Dnh_RenderObjectToTexture(target, object.handle, clear and 1 or 0)
end

-- Hides or shows the draw layers of `range` on screen; their objects can still be drawn into textures (SetInvalidRenderPriorityA1).
function RenderTexture.setVisible(range, visible)
  local layer, low, high = Layers._range(range)
  native.Dnh_SetRenderPriorityVisible(layer, low, high, visible and 1 or 0)
end

-- CreateRenderTarget / CreateRenderTargetEx: a render target of your own, `width` x `height` pixels (the render size if left out),
-- kept until Texture.unload(name). Use its name like a reserved one. True, or false if a picture of that name is in the way. A target
-- that exists already keeps its size.
function RenderTexture.create(name, width, height)
  return native.Dnh_RenderTarget_Create(name, width or 0, height or 0) ~= 0
end

-- ClearRenderTargetA1-A3: fills a render target with `color` (packed ARGB, see @std/core/color; transparent black if left out) - all of
-- it, or only `rect` ({left, top, right, bottom}, pixels from its top-left corner). Like render, it is carried out at the end of the
-- frame, in order with the render requests.
function RenderTexture.clear(name, color, rect)
  local argb = color or 0
  local a, r, g, b = (argb // 0x1000000) % 256, (argb // 0x10000) % 256, (argb // 0x100) % 256, argb % 256
  if rect then
    native.Dnh_RenderTarget_Clear(name, r, g, b, a, rect.left, rect.top, rect.right, rect.bottom, 1)
  else
    native.Dnh_RenderTarget_Clear(name, r, g, b, a, 0, 0, 0, 0, 0)
  end
end

-- Every draw layer visible again (ClearInvalidRenderPriority).
function RenderTexture.showAll() native.Dnh_ClearRenderPriorityVisibility() end

return RenderTexture
