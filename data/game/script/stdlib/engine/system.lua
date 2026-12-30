-- The machine the game runs on: the window and the picture, how fast the game is going, and the clock. None of it is recorded in a
-- replay, so it is for what is shown and logged, never for what a stage decides.
local System = {}

-- GetScreenWidth / GetScreenHeight: the size of the picture the game draws (the render area, 640x480 by default).
function System.renderSize() return native.Dnh_Graphics_GetRenderWidth(), native.Dnh_Graphics_GetRenderHeight() end

-- The whole picture the game draws, {0, 0, renderSize}: sprite.destRect = System.screenRect() covers the screen from a full-window
-- layer (Layers.default.overlay, Layers.default.backdrop). On a frame layer use the size of the stage frame instead.
function System.screenRect()
  return { x = 0, y = 0, width = native.Dnh_Graphics_GetRenderWidth(), height = native.Dnh_Graphics_GetRenderHeight() }
end

-- GetWindowedWidth / GetWindowedHeight: the size of the window.
function System.windowSize() return native.Dnh_Graphics_GetWindowWidth(), native.Dnh_Graphics_GetWindowHeight() end

-- GetMonitorWidth / GetMonitorHeight: the size of the monitor the window is on, in pixels (0, 0 if it cannot be told).
function System.monitorSize()
  local _, width, height = native.Dnh_Graphics_GetMonitorSize()
  return width, height
end

-- GetConfigWindowTitle: the title the game was set up with (window.title of th_dnh.def); SetWindowTitle: the text on the title bar.
function System.configWindowTitle() return stage.configWindowTitle() end
function System.setWindowTitle(title) native.Dnh_Window_SetTitle(title) end

-- SetEnableUnfocusedProcessing: keep running while another window has the focus (the game waits otherwise; window.unfocusedProcessing
-- of th_dnh.def sets it at the start).
function System.setUnfocusedProcessing(enable) native.Dnh_System_SetUnfocusedProcessing(enable and 1 or 0) end

-- IsFullscreenMode
function System.isFullscreen() return native.Dnh_Graphics_IsFullscreen() ~= 0 end

-- IsWindowFocused
function System.isWindowFocused() return native.Dnh_Graphics_IsWindowFocused() ~= 0 end

-- GetCurrentUpdateFps / GetCurrentRenderFps: how many updates and how many pictures a second the game is managing now.
function System.updateFps() return native.Stg_GetCurrentFps() end
function System.renderFps() return native.Stg_GetCurrentRenderFps() end
-- GetLastFrameUpdateSpeed / GetLastFrameRenderSpeed: how long the last frame's logic (input, scripts, stage) and its drawing took,
-- in milliseconds (with fractions, unlike the original's whole numbers). Wall-clock times: show them, never let them steer the game.
function System.lastUpdateMs() return native.Stg_GetLastFrameUpdateMs() end
function System.lastRenderMs() return native.Stg_GetLastFrameRenderMs() end

-- SaveSnapShotA1-A3: writes the screen as last drawn to `path` (all of it, or `rect` = {left, top, right, bottom}), in the format its
-- extension names unless `format` (an Enums.ImageFormat) says otherwise. The same rules as Texture.save; true, or false and why.
function System.saveSnapshot(path, rect, format)
  return require("@std/draw/texture").save("", path, rect, format)
end

-- What was written after "--" on the engine's command line, for the game's own use: `th_dnh_ph3cs -- stage=2 debug` gives
-- { "stage=2", "debug" }. Not for a stage (an error): its replay does not know them, so read them in the package and give the stage what
-- it needs through `carry` or `carryAreas`. Players can pass arguments as well.
function System.arguments() return stage.arguments() end

-- IsEngineFastMode: the fast-forward key is held.
function System.isFastMode() return native.Stg_IsFastMode() ~= 0 end

-- GetSystemTimeMilliS / GetSystemTimeNanoS: the wall clock, in milliseconds / nanoseconds since 1970.
function System.timeMilliseconds() return native.Dnh_System_GetTimeMilliseconds() end
function System.timeNanoseconds() return native.Dnh_System_GetTimeNanoseconds() end

-- GetCurrentDateTimeS: the local date and time as "YYYYMMDDhhmmss".
function System.dateTime() return os.date("%Y%m%d%H%M%S") end

return System
