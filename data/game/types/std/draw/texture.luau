--!strict
-- Textures kept ready: loading a picture before the first sprite that shows it, so that sprite does not stall the frame.
--
--     local load = Texture.loadAsync(script.directory() .. "boss.png")
--     Flow.await(load)
--     if not load:succeeded() then warn("no boss picture") end
--
-- Errors: a file that cannot be loaded raises no error: load returns false, and the log says why.
local AssetLoad = require("@std/engine/assetload")

local Texture = {}

--- LoadTexture: loads a picture now and keeps it until it is unloaded; true if it loaded.
function Texture.load(path: string): boolean return true end
--- LoadTextureInLoadThread: the picture is decoded on a worker thread and uploaded a little each frame, so the game keeps drawing meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the picture loaded.
function Texture.loadAsync(path: string): AssetLoad.AssetLoad return nil :: any end
--- How many pictures started with loadAsync are not ready yet (one that failed to load counts as done).
function Texture.pending(): number return 0 end
--- RemoveTexture: lets go of a picture kept by load or loadAsync (it is freed once no sprite uses it).
function Texture.unload(path: string): () end
--- A picture encoded as an image file (a string of bytes), or nil if there is no such texture. "" is the screen as last drawn; `format` is an Enums.ImageFormat (PNG if left out).
function Texture.encode(name: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): string? return nil end
--- SaveRenderedTextureA1-A3: writes a picture to `path`, in the format its extension names unless `format` says otherwise. Follows the fs rules; true, or false and why.
function Texture.save(name: string, path: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): (boolean, string?) return true, nil end
--- GetTextureWidth / GetTextureHeight: the size of a picture in pixels, or nil if it cannot be loaded (or is still on its way from loadAsync). A picture not loaded yet is loaded now.
function Texture.size(path: string): (number?, number?) return nil, nil end

return Texture
