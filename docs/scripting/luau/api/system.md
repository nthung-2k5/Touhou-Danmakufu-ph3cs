# @std/engine/system

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/system")`

The machine the game runs on: the window and the picture, how fast the game is going, and the clock. None of it is recorded in a
replay, so it is for what is shown and logged, never for what a stage decides.

```lua
System.setWindowTitle("My game")
print(System.renderFps() .. " fps")   -- to show, never to decide by
```

## Functions

- `System.renderSize(): (number, number)` - GetScreenWidth / GetScreenHeight: the size of the picture the game draws (the render area, 640x480 by default).
- `System.screenRect(): Types.Rect` - The whole picture the game draws, {0, 0, renderSize}: sprite.destRect = System.screenRect() covers the screen from a full-window layer (Layers.default.overlay, Layers.default.backdrop).
- `System.windowSize(): (number, number)` - GetWindowedWidth / GetWindowedHeight: the size of the window.
- `System.monitorSize(): (number, number)` - GetMonitorWidth / GetMonitorHeight: the size of the monitor the window is on, in pixels (0, 0 if it cannot be told).
- `System.configWindowTitle(): string` - GetConfigWindowTitle: the title the game was set up with (window.title of th_dnh.def).
- `System.setWindowTitle(title: string)` - SetWindowTitle: the text on the title bar.
- `System.setUnfocusedProcessing(enable: boolean)` - SetEnableUnfocusedProcessing: keep running while another window has the focus (the game waits otherwise; window.unfocusedProcessing of th_dnh.def sets it at the start).
- `System.isFullscreen(): boolean` - IsFullscreenMode
- `System.isWindowFocused(): boolean` - IsWindowFocused
- `System.updateFps(): number` - GetCurrentUpdateFps / GetCurrentRenderFps: how many updates and how many pictures a second the game is managing now.
- `System.renderFps(): number` - GetCurrentRenderFps: pictures drawn per second.
- `System.lastUpdateMs(): number` - GetLastFrameUpdateSpeed: how long the last frame's logic (input, scripts, stage) took, in milliseconds. Wall-clock time: show it, never let it steer the game.
- `System.lastRenderMs(): number` - GetLastFrameRenderSpeed: how long drawing the last frame took, in milliseconds.
- `System.saveSnapshot(path: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): (boolean, string?)` - SaveSnapShotA1-A3: writes the screen as last drawn to `path` (all of it, or `rect`), in the format its extension names unless `format` says otherwise. The same rules as Texture.save.
- `System.arguments(): { string }` - What was written after "--" on the engine's command line, for the game's own use: `th_dnh_ph3cs -- stage=2 debug` gives { "stage=2", "debug" }. An error in a stage, as its replay does not know them: read them in the package and give the stage what it needs through `carry` or `carryAreas`. Players can pass arguments as well.
- `System.isFastMode(): boolean` - IsEngineFastMode: the fast-forward key is held.
- `System.timeMilliseconds(): number` - GetSystemTimeMilliS / GetSystemTimeNanoS: the wall clock, in milliseconds / nanoseconds since 1970.
- `System.timeNanoseconds(): number` - GetSystemTimeNanoS: the wall clock, in nanoseconds since 1970.
- `System.dateTime(): string` - GetCurrentDateTimeS: the local date and time as "YYYYMMDDhhmmss".
