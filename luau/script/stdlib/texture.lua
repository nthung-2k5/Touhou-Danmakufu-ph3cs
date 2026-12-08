-- Textures kept ready: loading a picture before the first sprite that shows it, so that sprite does not stall the frame.
local Texture = {}

-- LoadTexture: loads a picture now and keeps it until it is unloaded; true if it loaded.
function Texture.load(path) return native.Dnh_Texture_Preload(path) ~= 0 end

-- LoadTextureInLoadThread: the picture is decoded on a worker thread and uploaded a little each frame, so the game keeps drawing
-- meanwhile. True if the load began (or the picture was already loaded or on its way), false if the file does not exist. Wait for
-- it with `while Texture.pending() > 0 do yield() end`.
function Texture.loadAsync(path) return native.Dnh_Texture_PreloadAsync(path) ~= 0 end

-- How many pictures started with loadAsync are not ready yet (one that failed to load counts as done).
function Texture.pending() return native.Dnh_Texture_PreloadPending() end

-- RemoveTexture: lets go of a picture kept by load or loadAsync (it is freed once no sprite uses it).
function Texture.unload(path) native.Dnh_Texture_Unload(path) end

-- GetTextureWidth / GetTextureHeight: the size of a picture in pixels - returns width, height, or nil if it cannot be loaded (or is
-- still on its way from loadAsync). A picture not loaded yet is loaded now.
function Texture.size(path)
  local found, width, height = native.Dnh_Texture_GetSize(path)
  if found == 0 then return nil end
  return width, height
end

return Texture
