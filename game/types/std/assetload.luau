--!strict
-- A file being loaded in the background: what Texture.loadAsync, Sound.preloadAsync and Objects.Mesh.preloadAsync return. It is a waitable (Flow.await gives
-- whether the file loaded), not a task: a race that drops it does not stop the load.
--
--   local boss = Texture.loadAsync(script.directory() .. "boss.png")
--   if not Flow.await(boss) then print("no picture: " .. boss.path) end
--   Flow.all(boss, bullets, music)

export type AssetLoad = {
  --- The path that was asked for.
  path: string,
  --- True once the file is ready, or could not be loaded.
  isDone: (self: AssetLoad) -> boolean,
  --- True once the file is ready. False while it loads, if it does not exist or cannot be decoded, and if it was let go of (unload) before anything saw it ready.
  succeeded: (self: AssetLoad) -> boolean,
  --- What Flow.await and the others ask: done, then whether it loaded.
  poll: (self: AssetLoad) -> (boolean, boolean?),
}

local AssetLoad = {}

--- For the libraries: a load of `path`, whose state `state(path)` asks the engine for.
function AssetLoad.new(path: string, state: (path: string) -> number): AssetLoad return nil :: any end

return AssetLoad
