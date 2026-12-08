-- Render-to-texture (the old RenderToTextureA1/B1) and hiding render priorities (SetInvalidRenderPriorityA1).
--
-- Targets are named textures the size of the render area - the three reserved ones (RenderTexture.reserved) are free to use. Pass a
-- name to setTexture like a file path. Requests are carried out at the end of the frame, in order, before the layers are drawn.
local RenderTexture = {}

-- The name of reserved render target `index` (0-2) - GetReservedRenderTargetName.
function RenderTexture.reserved(index) return "__RESERVED_RENDER_TARGET__" .. index end

-- These count in whole hundredths, 0-100 (a renderPriority of 0.45 is 45). The engine would round a fraction down in silence.
local function whole(value)
  if value % 1 ~= 0 then
    error("a priority here is a whole number from 0 to 100 (a renderPriority of 0.45 is 45), not " .. tostring(value), 3)
  end
  return value
end

-- RenderToTextureA1: draws render priorities priorityMin..priorityMax of `layer` (an Enums.RenderLayer) into `target`, hidden ones included. World
-- content appears inside the stage frame's rectangle of the texture, laid out as on screen. `clear` (default true) empties it first.
function RenderTexture.render(target, layer, priorityMin, priorityMax, clear)
  native.Dnh_RenderToTexture(target, layer, whole(priorityMin), whole(priorityMax), clear == false and 0 or 1)
end

-- RenderToTextureB1: draws one object into `target` in screen coordinates, even if it is hidden. `clear` defaults to false.
function RenderTexture.renderObject(target, object, clear)
  native.Dnh_RenderObjectToTexture(target, object.handle, clear and 1 or 0)
end

-- Hides or shows a range of render priorities on screen; their objects can still be drawn into textures (SetInvalidRenderPriorityA1).
function RenderTexture.setRenderPrioritiesVisible(layer, priorityMin, priorityMax, visible)
  native.Dnh_SetRenderPriorityVisible(layer, whole(priorityMin), whole(priorityMax), visible and 1 or 0)
end

-- CreateRenderTarget / CreateRenderTargetEx: a render target of your own, `width` x `height` pixels (the render size if left out),
-- kept until Texture.unload(name). Use its name like a reserved one. True, or false if a picture of that name is in the way. A target
-- that exists already keeps its size.
function RenderTexture.create(name, width, height)
  return native.Dnh_RenderTarget_Create(name, width or 0, height or 0) ~= 0
end

-- ClearRenderTargetA1-A3: fills a render target with `color` (packed ARGB, see @std/color; transparent black if left out) - all of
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

-- Everything visible again (ClearInvalidRenderPriority).
function RenderTexture.clearHiddenRenderPriorities() native.Dnh_ClearRenderPriorityVisibility() end

return RenderTexture
