-- Sound: fire-and-forget music and sound effects, and sound objects (the old ObjSound_*) that a script can steer. (The decoded
-- data of a file is shared and cached by the engine.)
local AssetLoad = require("@std/engine/assetload")
local Class = require("@std/core/class")

local Sound = {}

-- The mixing divisions: each has a master volume of its own (setDivisionVolume).
Sound.Division = { Bgm = 0, Se = 1, Voice = 2 }

-- The file formats a sound object reports (SoundObject.format).
Sound.Format = { Unknown = 0, Wave = 1, Ogg = 2, Mp3 = 3, Flac = 4, Opus = 5 }

-- Preloads a file so playing it later does not read the disk; true if it loaded. It stays loaded until unload() or until the script closes
-- (a stage that a package started may end meanwhile).
function Sound.preload(path) return native.Dnh_Sound_Preload(path) ~= 0 end

-- The same on a worker thread, so the game keeps running meanwhile. Returns the load (@std/engine/assetload), a waitable: `Flow.await(load)`
-- gives whether the file loaded. Playing a file that is still on its way waits for it.
function Sound.preloadAsync(path)
  native.Dnh_Sound_PreloadAsync(path)
  return AssetLoad.new(path, native.Dnh_Sound_PreloadState)
end

function Sound.unload(path) native.Dnh_Sound_Unload(path) end

-- Plays a sound effect once, in the SE division; true if it started.
function Sound.playSe(path) return native.Dnh_Sound_PlaySE(path) ~= 0 end

-- Plays a file once as music, looping from `loopStart` to `loopEnd` seconds (0 = the end of the file).
function Sound.playBgm(path, loopStart, loopEnd) return native.Dnh_Sound_PlayBGM(path, loopStart or 0, loopEnd or 0) ~= 0 end

-- Stops every sound playing `path`, fading out over `fadeMs` milliseconds if given.
function Sound.stop(path, fadeMs) native.Dnh_Sound_StopPath(path, fadeMs or 0) end

function Sound.stopAll(fadeMs) native.Dnh_Sound_StopAll(fadeMs or 0) end

-- SetSoundDivisionVolumeRate / GetSoundDivisionVolumeRate: the master volume (0 to 1) of a division, for everything playing in it.
function Sound.setDivisionVolume(division, volume) native.Dnh_Sound_SetDivisionVolume(division, volume) end
function Sound.getDivisionVolume(division) return native.Dnh_Sound_GetDivisionVolume(division) end

-- ---- sound objects ----

local SoundObject = Class.define()
local property = Class.property

-- ObjSound_Create + ObjSound_Load: a sound of its own that does not start until play(). Nil if the file could not be loaded.
-- `division` (Sound.Division, SE by default) picks the master volume it follows. Delete it when done (the engine also drops every
-- sound object when the stage ends).
function Sound.create(path, division)
  local handle = native.Dnh_Sound_Create(path, division or Sound.Division.Se)
  if handle < 0 then return nil end
  return setmetatable({ handle = handle }, SoundObject)
end

function SoundObject:delete() native.Dnh_Sound_Delete(self.handle) end

-- Plays from where it is (from the start for a new or stopped one; a paused one carries on).
function SoundObject:play() native.Dnh_Sound_Play(self.handle) end
function SoundObject:pause() native.Dnh_Sound_Pause(self.handle) end

-- ObjSound_Stop: stops and rewinds, fading out over `fadeMs` milliseconds if given.
function SoundObject:stop(fadeMs) native.Dnh_Sound_Stop(self.handle, fadeMs or 0) end

property(SoundObject, "isPlaying", function(self) return native.Dnh_Sound_IsPlaying(self.handle) ~= 0 end)
property(SoundObject, "isPaused", function(self) return native.Dnh_Sound_IsPaused(self.handle) ~= 0 end)

-- ObjSound_SetVolumeRate / GetVolumeRate, from 0 (silent) to 1 (the old rate divided by 100).
property(SoundObject, "volume",
  function(self) return native.Dnh_Sound_GetVolume(self.handle) end,
  function(self, value) native.Dnh_Sound_SetVolume(self.handle, value) end)

-- ObjSound_SetPanRate: -1 (left) to 1 (right).
property(SoundObject, "pan",
  function(self) return native.Dnh_Sound_GetPan(self.handle) end,
  function(self, value) native.Dnh_Sound_SetPan(self.handle, value) end)

-- How fast it plays, 1 being as recorded (the pitch moves with the speed).
property(SoundObject, "pitch",
  function(self) return native.Dnh_Sound_GetPitch(self.handle) end,
  function(self, value) native.Dnh_Sound_SetPitch(self.handle, value) end)

-- ObjSound_SetLoopEnable
property(SoundObject, "loop",
  function(self) return native.Dnh_Sound_GetLoop(self.handle) ~= 0 end,
  function(self, value) native.Dnh_Sound_SetLoop(self.handle, value and 1 or 0) end)

-- ObjSound_SetSoundDivision: a Sound.Division.
property(SoundObject, "division",
  function(self) return native.Dnh_Sound_GetDivision(self.handle) end,
  function(self, value) native.Dnh_Sound_SetDivision(self.handle, value) end)

-- ObjSound_SetFrequency: plays as if the recording had `hertz` samples a second (pitch = hertz / sampleRate).
function SoundObject:setFrequency(hertz) self.pitch = hertz / math.max(1, self.sampleRate) end

-- ObjSound_SetLoopTime / SetLoopSampleCount: the part that repeats, in seconds / in samples (an end of 0 is the end of the file).
function SoundObject:setLoopTime(startSeconds, endSeconds) native.Dnh_Sound_SetLoopTimeSeconds(self.handle, startSeconds, endSeconds) end
function SoundObject:setLoopSamples(startSample, endSample) native.Dnh_Sound_SetLoopTimeSamples(self.handle, startSample, endSample) end

-- ObjSound_Seek / SeekSampleCount: carries on from there.
function SoundObject:seek(seconds) native.Dnh_Sound_SeekSeconds(self.handle, seconds) end
function SoundObject:seekSamples(samples) native.Dnh_Sound_SeekSamples(self.handle, samples) end

-- ObjSound_SetFade: ramps the volume up (rate above 0) or down (below 0) by |rate| of the full volume each second; 0 stops the ramp.
function SoundObject:fade(rate) native.Dnh_Sound_Fade(self.handle, rate) end

-- ObjSound_GetInfo: where it is and what it is, read-only.
property(SoundObject, "position", function(self) return native.Dnh_Sound_GetPositionSeconds(self.handle) end)
property(SoundObject, "positionSamples", function(self) return native.Dnh_Sound_GetPositionSamples(self.handle) end)
property(SoundObject, "length", function(self) return native.Dnh_Sound_GetLengthSeconds(self.handle) end)
property(SoundObject, "lengthSamples", function(self) return native.Dnh_Sound_GetLengthSamples(self.handle) end)
property(SoundObject, "format", function(self) return native.Dnh_Sound_GetInfo(self.handle, 0) end)
property(SoundObject, "channels", function(self) return native.Dnh_Sound_GetInfo(self.handle, 1) end)
property(SoundObject, "sampleRate", function(self) return native.Dnh_Sound_GetInfo(self.handle, 2) end)
property(SoundObject, "bytesPerSample", function(self) return native.Dnh_Sound_GetInfo(self.handle, 3) end)

return Sound
