--!strict
-- Textures kept ready: loading a picture before the first sprite that shows it, so that sprite does not stall the frame.
local Texture = {}

--- LoadTexture: loads a picture now and keeps it until it is unloaded; true if it loaded.
function Texture.load(path: string): boolean return true end
--- LoadTextureInLoadThread: the picture is decoded on a worker thread and uploaded a little each frame, so the game keeps drawing meanwhile. True if the load began (or the picture was already loaded or on its way), false if the file does not exist. Wait for it with `while Texture.pending() > 0 do yield() end`.
function Texture.loadAsync(path: string): boolean return true end
--- How many pictures started with loadAsync are not ready yet (one that failed to load counts as done).
function Texture.pending(): number return 0 end
--- RemoveTexture: lets go of a picture kept by load or loadAsync (it is freed once no sprite uses it).
function Texture.unload(path: string): () end
--- GetTextureWidth / GetTextureHeight: the size of a picture in pixels, or nil if it cannot be loaded (or is still on its way from loadAsync). A picture not loaded yet is loaded now.
function Texture.size(path: string): (number?, number?) return nil, nil end

return Texture
