--!strict
-- Fire-and-forget music and sound effects, and sound objects (the old ObjSound_*) that a script can steer.
--
--     Sound.playSe(script.directory() .. "shot.wav")   -- once, nothing to keep
--     local bgm = Sound.create(script.directory() .. "stage.ogg", Sound.Division.Bgm)
--     if bgm then
--       bgm.loop = true
--       bgm:setLoopTime(12.5, 97)
--       bgm:play()
--       Flow.await(boss.deleted)
--       bgm:stop(2000)
--     end
--
-- Errors: a file that is missing or cannot be read raises no error: create returns nil and the other calls false, and the log says
-- why.
local AssetLoad = require("@std/engine/assetload")

local Sound = {}

--- The mixing divisions: each has a master volume of its own (setDivisionVolume).
Sound.Division = { Bgm = 0, Se = 1, Voice = 2 }
--- The file formats a sound object reports (SoundObject.format).
Sound.Format = { Unknown = 0, Wave = 1, Ogg = 2, Mp3 = 3, Flac = 4, Opus = 5 }

--- A sound of its own (ObjSound): it does not start until play().
export type SoundObject = {
  --- Plays from where it is (from the start for a new or stopped one; a paused one carries on).
  play: (self: SoundObject) -> (),
  pause: (self: SoundObject) -> (),
  --- ObjSound_Stop: stops and rewinds, fading out over `fadeMs` milliseconds if given.
  stop: (self: SoundObject, fadeMs: number?) -> (),
  delete: (self: SoundObject) -> (),
  --- Read-only.
  isPlaying: boolean,
  isPaused: boolean,
  --- ObjSound_SetVolumeRate / GetVolumeRate, from 0 (silent) to 1 (the old rate divided by 100).
  volume: number,
  --- ObjSound_SetPanRate: -1 (left) to 1 (right).
  pan: number,
  --- How fast it plays, 1 being as recorded (the pitch moves with the speed).
  pitch: number,
  --- ObjSound_SetLoopEnable
  loop: boolean,
  --- ObjSound_SetSoundDivision: a Sound.Division.
  division: number,
  --- ObjSound_SetFrequency: plays as if the recording had `hertz` samples a second (pitch = hertz / sampleRate).
  setFrequency: (self: SoundObject, hertz: number) -> (),
  --- ObjSound_SetLoopTime: the part that repeats, in seconds (an end of 0 is the end of the file).
  setLoopTime: (self: SoundObject, startSeconds: number, endSeconds: number) -> (),
  --- ObjSound_SetLoopSampleCount: the same in samples.
  setLoopSamples: (self: SoundObject, startSample: number, endSample: number) -> (),
  --- ObjSound_Seek: carries on from there.
  seek: (self: SoundObject, seconds: number) -> (),
  seekSamples: (self: SoundObject, samples: number) -> (),
  --- ObjSound_SetFade: ramps the volume up (rate above 0) or down (below 0) by |rate| of the full volume each second; 0 stops the ramp.
  fade: (self: SoundObject, rate: number) -> (),
  --- Where it is, in seconds and in samples (read-only).
  position: number,
  positionSamples: number,
  --- How long it is (read-only).
  length: number,
  lengthSamples: number,
  --- A Sound.Format (read-only).
  format: number,
  channels: number,
  sampleRate: number,
  bytesPerSample: number,
}

--- Preloads a file so playing it later does not read the disk; true if it loaded. It stays loaded until unload() or until the script closes (a stage that a package started may end meanwhile).
function Sound.preload(path: string): boolean return true end
--- The same on a worker thread, so the game keeps running meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the file loaded. Playing a file that is still on its way waits for it.
function Sound.preloadAsync(path: string): AssetLoad.AssetLoad return nil :: any end
--- Forgets a preloaded file (RemoveSound); playing it again reads the disk.
function Sound.unload(path: string): () end
--- Plays a sound effect once, in the SE division; true if it started.
function Sound.playSe(path: string): boolean return true end
--- Plays a file once as music, looping from `loopStart` to `loopEnd` seconds (0 = the end of the file).
function Sound.playBgm(path: string, loopStart: number?, loopEnd: number?): boolean return true end
--- Stops every sound playing `path`, fading out over `fadeMs` milliseconds if given.
function Sound.stop(path: string, fadeMs: number?): () end
--- Stops every sound, fading out over `fadeMs` milliseconds if given.
function Sound.stopAll(fadeMs: number?): () end
--- SetSoundDivisionVolumeRate / GetSoundDivisionVolumeRate: the master volume (0 to 1) of a division, for everything playing in it.
function Sound.setDivisionVolume(division: number, volume: number): () end
--- The master volume of a division, 0 to 1.
function Sound.getDivisionVolume(division: number): number return 0 end
--- ObjSound_Create + ObjSound_Load: a sound of its own. Nil if the file could not be loaded. `division` (Sound.Division, SE by default) picks the master volume it follows. Delete it when done (the engine also drops every sound object when the stage ends).
function Sound.create(path: string, division: number?): SoundObject? return nil end

return Sound
