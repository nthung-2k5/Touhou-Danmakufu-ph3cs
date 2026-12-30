# @std/draw/texture

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/draw/texture")`

Textures kept ready: loading a picture before the first sprite that shows it, so that sprite does not stall the frame.

```lua
local load = Texture.loadAsync(script.directory() .. "boss.png")
Flow.await(load)
if not load:succeeded() then warn("no boss picture") end
```

Errors: a file that cannot be loaded raises no error: load returns false, and the log says why.

## Functions

- `Texture.load(path: string): boolean` - LoadTexture: loads a picture now and keeps it until it is unloaded; true if it loaded.
- `Texture.loadAsync(path: string): AssetLoad.AssetLoad` - LoadTextureInLoadThread: the picture is decoded on a worker thread and uploaded a little each frame, so the game keeps drawing meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the picture loaded.
- `Texture.pending(): number` - How many pictures started with loadAsync are not ready yet (one that failed to load counts as done).
- `Texture.unload(path: string)` - RemoveTexture: lets go of a picture kept by load or loadAsync (it is freed once no sprite uses it).
- `Texture.encode(name: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): string?` - A picture encoded as an image file (a string of bytes), or nil if there is no such texture. "" is the screen as last drawn; `format` is an Enums.ImageFormat (PNG if left out).
- `Texture.save(name: string, path: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): (boolean, string?)` - SaveRenderedTextureA1-A3: writes a picture to `path`, in the format its extension names unless `format` says otherwise. Follows the fs rules; true, or false and why.
- `Texture.size(path: string): (number?, number?)` - GetTextureWidth / GetTextureHeight: the size of a picture in pixels, or nil if it cannot be loaded (or is still on its way from loadAsync). A picture not loaded yet is loaded now.
