--!strict
-- The machine the game runs on: the window and the picture, how fast the game is going, and the clock. None of it is recorded in a
-- replay, so it is for what is shown and logged, never for what a stage decides.
--
--     System.setWindowTitle("My game")
--     print(System.renderFps() .. " fps")   -- to show, never to decide by
local Types = require("@std/core/types")

local System = {}

--- GetScreenWidth / GetScreenHeight: the size of the picture the game draws (the render area, 640x480 by default).
function System.renderSize(): (number, number) return 0, 0 end
--- The whole picture the game draws, {0, 0, renderSize}: sprite.destRect = System.screenRect() covers the screen from a full-window layer (Layers.default.overlay, Layers.default.backdrop).
function System.screenRect(): Types.Rect return nil :: any end
--- GetWindowedWidth / GetWindowedHeight: the size of the window.
function System.windowSize(): (number, number) return 0, 0 end
--- GetMonitorWidth / GetMonitorHeight: the size of the monitor the window is on, in pixels (0, 0 if it cannot be told).
function System.monitorSize(): (number, number) return 0, 0 end
--- GetConfigWindowTitle: the title the game was set up with (window.title of th_dnh.def).
function System.configWindowTitle(): string return "" end
--- SetWindowTitle: the text on the title bar.
function System.setWindowTitle(title: string): () end
--- SetEnableUnfocusedProcessing: keep running while another window has the focus (the game waits otherwise; window.unfocusedProcessing of th_dnh.def sets it at the start).
function System.setUnfocusedProcessing(enable: boolean): () end
--- IsFullscreenMode
function System.isFullscreen(): boolean return false end
--- IsWindowFocused
function System.isWindowFocused(): boolean return true end
--- GetCurrentUpdateFps / GetCurrentRenderFps: how many updates and how many pictures a second the game is managing now.
function System.updateFps(): number return 0 end
--- GetCurrentRenderFps: pictures drawn per second.
function System.renderFps(): number return 0 end
--- GetLastFrameUpdateSpeed: how long the last frame's logic (input, scripts, stage) took, in milliseconds. Wall-clock time: show it, never let it steer the game.
function System.lastUpdateMs(): number return 0 end
--- GetLastFrameRenderSpeed: how long drawing the last frame took, in milliseconds.
function System.lastRenderMs(): number return 0 end
--- SaveSnapShotA1-A3: writes the screen as last drawn to `path` (all of it, or `rect`), in the format its extension names unless `format` says otherwise. The same rules as Texture.save.
function System.saveSnapshot(path: string, rect: { left: number, top: number, right: number, bottom: number }?, format: number?): (boolean, string?) return true, nil end
--- What was written after "--" on the engine's command line, for the game's own use: `th_dnh_ph3cs -- stage=2 debug` gives { "stage=2", "debug" }. An error in a stage, as its replay does not know them: read them in the package and give the stage what it needs through `carry` or `carryAreas`. Players can pass arguments as well.
function System.arguments(): { string } return {} end
--- IsEngineFastMode: the fast-forward key is held.
function System.isFastMode(): boolean return false end
--- GetSystemTimeMilliS / GetSystemTimeNanoS: the wall clock, in milliseconds / nanoseconds since 1970.
function System.timeMilliseconds(): number return 0 end
--- GetSystemTimeNanoS: the wall clock, in nanoseconds since 1970.
function System.timeNanoseconds(): number return 0 end
--- GetCurrentDateTimeS: the local date and time as "YYYYMMDDhhmmss".
function System.dateTime(): string return "" end

return System
