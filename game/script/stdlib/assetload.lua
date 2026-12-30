-- A file being loaded in the background: what Texture.loadAsync, Sound.preloadAsync and Objects.Mesh.preloadAsync return.
--
--   local boss = Texture.loadAsync(script.directory() .. "boss.png")
--   if not Flow.await(boss) then print("no picture: " .. boss.path) end
--   Flow.all(boss, bullets, music)
--
-- It is a waitable (Flow.await gives whether the file loaded), not a task: a race that drops it does not stop the load.
local AssetLoad = {}
AssetLoad.__index = AssetLoad

-- PreloadState (Assets/PreloadList.hpp)
local LOADING, READY = 1, 2

-- For the libraries: `state(path)` asks the engine how the load of `path` stands.
function AssetLoad.new(path, state)
  return setmetatable({ path = path, _state = state, _result = nil }, AssetLoad)
end

-- True once the file is ready, or could not be loaded. (What it once was it stays: letting go of the file later changes nothing.)
function AssetLoad:isDone()
  if self._result == nil then
    local state = self._state(self.path)
    if state == LOADING then return false end
    self._result = state == READY
  end
  return true
end

-- True once the file is ready. False while it loads, if it does not exist or cannot be decoded, and if it was let go of (unload)
-- before anything saw it ready.
function AssetLoad:succeeded() return self:isDone() and self._result end

function AssetLoad:poll()
  if not self:isDone() then return false end
  return true, self._result
end

return AssetLoad
