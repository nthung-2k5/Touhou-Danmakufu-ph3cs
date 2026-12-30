-- Textures kept ready: loading a picture before the first sprite that shows it, so that sprite does not stall the frame.
local AssetLoad = require("@std/engine/assetload")

local Texture = {}

-- LoadTexture: loads a picture now and keeps it until it is unloaded; true if it loaded.
function Texture.load(path) return native.Dnh_Texture_Preload(path) ~= 0 end

-- LoadTextureInLoadThread: the picture is decoded on a worker thread and uploaded a little each frame, so the game keeps drawing
-- meanwhile. Returns the load (@std/engine/assetload), a waitable: `Flow.await(load)` gives whether the picture loaded. Asking for a picture
-- again is harmless.
function Texture.loadAsync(path)
  native.Dnh_Texture_PreloadAsync(path)
  return AssetLoad.new(path, native.Dnh_Texture_PreloadState)
end

-- How many pictures started with loadAsync are not ready yet (one that failed to load counts as done).
function Texture.pending() return native.Dnh_Texture_PreloadPending() end

-- RemoveTexture: lets go of a picture kept by load or loadAsync (it is freed once no sprite uses it).
function Texture.unload(path) native.Dnh_Texture_Unload(path) end

-- The format a path asks for by its extension (.bmp, .jpg / .jpeg; PNG otherwise)
local function formatOf(path)
  local extension = string.lower(string.match(path, "%.([^./]+)$") or "")
  if extension == "bmp" then return 1 elseif extension == "jpg" or extension == "jpeg" then return 2 end
  return 0
end

-- A picture encoded as an image file: a string of bytes, or nil if there is no such texture. `name` is a render target or a loaded
-- picture ("" is the screen as last drawn, every pixel opaque); `rect` ({left, top, right, bottom}) takes part of it; `format` is an
-- Enums.ImageFormat (PNG if left out). A render target holds what was drawn into it by the end of the last frame.
function Texture.encode(name, rect, format)
  if rect then
    return stage.encodeImage(name, rect.left, rect.top, rect.right, rect.bottom, true, format or 0)
  end
  return stage.encodeImage(name, 0, 0, 0, 0, false, format or 0)
end

-- SaveRenderedTextureA1-A3: writes a picture (see Texture.encode) to `path`, in the format its extension names unless `format` says
-- otherwise. Files follow the `fs` rules (th_dnh.def's fileAccess; nothing is written while a replay plays). True, or false and why.
function Texture.save(name, path, rect, format)
  local bytes = Texture.encode(name, rect, format or formatOf(path))
  if not bytes then return false, "no texture named " .. string.format("%q", name) end
  local ok, reason = fs.write(path, bytes)
  if ok then return true end
  return false, reason
end

-- GetTextureWidth / GetTextureHeight: the size of a picture in pixels - returns width, height, or nil if it cannot be loaded (or is
-- still on its way from loadAsync). A picture not loaded yet is loaded now.
function Texture.size(path)
  local found, width, height = native.Dnh_Texture_GetSize(path)
  if found == 0 then return nil end
  return width, height
end

return Texture
