# @std/engine/sound

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/sound")`

Fire-and-forget music and sound effects, and sound objects (the old ObjSound_*) that a script can steer.

```lua
Sound.playSe(script.directory() .. "shot.wav")   -- once, nothing to keep
local bgm = Sound.create(script.directory() .. "stage.ogg", Sound.Division.Bgm)
if bgm then
  bgm.loop = true
  bgm:setLoopTime(12.5, 97)
  bgm:play()
  Flow.await(boss.deleted)
  bgm:stop(2000)
end
```

Errors: a file that is missing or cannot be read raises no error: create returns nil and the other calls false, and the log says
why.

## Functions

- `Sound.preload(path: string): boolean` - Preloads a file so playing it later does not read the disk; true if it loaded. It stays loaded until unload() or until the script closes (a stage that a package started may end meanwhile).
- `Sound.preloadAsync(path: string): AssetLoad.AssetLoad` - The same on a worker thread, so the game keeps running meanwhile. Returns the load, a waitable: Flow.await(load) gives whether the file loaded. Playing a file that is still on its way waits for it.
- `Sound.unload(path: string)` - Forgets a preloaded file (RemoveSound); playing it again reads the disk.
- `Sound.playSe(path: string): boolean` - Plays a sound effect once, in the SE division; true if it started.
- `Sound.playBgm(path: string, loopStart: number?, loopEnd: number?): boolean` - Plays a file once as music, looping from `loopStart` to `loopEnd` seconds (0 = the end of the file).
- `Sound.stop(path: string, fadeMs: number?)` - Stops every sound playing `path`, fading out over `fadeMs` milliseconds if given.
- `Sound.stopAll(fadeMs: number?)` - Stops every sound, fading out over `fadeMs` milliseconds if given.
- `Sound.setDivisionVolume(division: number, volume: number)` - SetSoundDivisionVolumeRate / GetSoundDivisionVolumeRate: the master volume (0 to 1) of a division, for everything playing in it.
- `Sound.getDivisionVolume(division: number): number` - The master volume of a division, 0 to 1.
- `Sound.create(path: string, division: number?): SoundObject?` - ObjSound_Create + ObjSound_Load: a sound of its own. Nil if the file could not be loaded. `division` (Sound.Division, SE by default) picks the master volume it follows. Delete it when done (the engine also drops every sound object when the stage ends).

## Type `SoundObject`

A sound of its own (ObjSound): it does not start until play().

| field | type | |
| --- | --- | --- |
| `play` | `(self: SoundObject) -> ()` | Plays from where it is (from the start for a new or stopped one; a paused one carries on). |
| `pause` | `(self: SoundObject) -> ()` |  |
| `stop` | `(self: SoundObject, fadeMs: number?) -> ()` | ObjSound_Stop: stops and rewinds, fading out over `fadeMs` milliseconds if given. |
| `delete` | `(self: SoundObject) -> ()` |  |
| `isPlaying` | `boolean` | Read-only. |
| `isPaused` | `boolean` |  |
| `volume` | `number` | ObjSound_SetVolumeRate / GetVolumeRate, from 0 (silent) to 1 (the old rate divided by 100). |
| `pan` | `number` | ObjSound_SetPanRate: -1 (left) to 1 (right). |
| `pitch` | `number` | How fast it plays, 1 being as recorded (the pitch moves with the speed). |
| `loop` | `boolean` | ObjSound_SetLoopEnable |
| `division` | `number` | ObjSound_SetSoundDivision: a Sound.Division. |
| `setFrequency` | `(self: SoundObject, hertz: number) -> ()` | ObjSound_SetFrequency: plays as if the recording had `hertz` samples a second (pitch = hertz / sampleRate). |
| `setLoopTime` | `(self: SoundObject, startSeconds: number, endSeconds: number) -> ()` | ObjSound_SetLoopTime: the part that repeats, in seconds (an end of 0 is the end of the file). |
| `setLoopSamples` | `(self: SoundObject, startSample: number, endSample: number) -> ()` | ObjSound_SetLoopSampleCount: the same in samples. |
| `seek` | `(self: SoundObject, seconds: number) -> ()` | ObjSound_Seek: carries on from there. |
| `seekSamples` | `(self: SoundObject, samples: number) -> ()` |  |
| `fade` | `(self: SoundObject, rate: number) -> ()` | ObjSound_SetFade: ramps the volume up (rate above 0) or down (below 0) by |rate| of the full volume each second; 0 stops the ramp. |
| `position` | `number` | Where it is, in seconds and in samples (read-only). |
| `positionSamples` | `number` |  |
| `length` | `number` | How long it is (read-only). |
| `lengthSamples` | `number` |  |
| `format` | `number` | A Sound.Format (read-only). |
| `channels` | `number` |  |
| `sampleRate` | `number` |  |
| `bytesPerSample` | `number` |  |
