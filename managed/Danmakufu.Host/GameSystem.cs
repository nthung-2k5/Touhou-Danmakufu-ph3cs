namespace Danmakufu.Host;

/// <summary>
/// The machine the game runs on: the window and the picture, how fast the game is going, and the clock. None of it is recorded in a
/// replay, so use it for what is shown and logged, never for what a stage decides.
/// </summary>
public static class GameSystem
{
    /// <summary>GetScreenWidth / GetScreenHeight: the size of the picture the game draws (640 x 480 by default).</summary>
    public static (int Width, int Height) RenderSize => (Dnh_Graphics_GetRenderWidth(), Dnh_Graphics_GetRenderHeight());

    /// <summary>
    /// The whole picture the game draws, 0, 0, <see cref="RenderSize"/>: <c>sprite.DestRect = GameSystem.ScreenRect;</c> covers the
    /// screen from a full-window layer (<see cref="Layers.Default.Overlay"/>, <see cref="Layers.Default.Backdrop"/>). On a frame layer
    /// use <see cref="Stage.Frame"/>'s size instead.
    /// </summary>
    public static RectF ScreenRect
    {
        get
        {
            var (width, height) = RenderSize;
            return RectF.FromSize(width, height);
        }
    }

    /// <summary>GetWindowedWidth / GetWindowedHeight: the size of the window.</summary>
    public static (int Width, int Height) WindowSize => (Dnh_Graphics_GetWindowWidth(), Dnh_Graphics_GetWindowHeight());

    /// <summary>GetMonitorWidth / GetMonitorHeight: the size of the monitor the window is on ((0, 0) if it cannot be told).</summary>
    public static unsafe (int Width, int Height) MonitorSize
    {
        get
        {
            int* v = stackalloc int[2];
            return Dnh_Graphics_GetMonitorSize(v) != 0 ? (v[0], v[1]) : (0, 0);
        }
    }

    /// <summary>IsFullscreenMode.</summary>
    public static bool IsFullscreen => Dnh_Graphics_IsFullscreen() != 0;

    /// <summary>IsWindowFocused.</summary>
    public static bool IsWindowFocused => Dnh_Graphics_IsWindowFocused() != 0;

    /// <summary>SetWindowTitle: the text on the window's title bar.</summary>
    public static void SetWindowTitle(string title) => Dnh_Window_SetTitle(title);

    /// <summary>SetEnableUnfocusedProcessing: keep running while another window has the focus (otherwise the game waits).</summary>
    public static void SetUnfocusedProcessing(bool enable) => Dnh_System_SetUnfocusedProcessing(enable ? 1 : 0);

    /// <summary>GetCurrentUpdateFps: the updates a second the game is managing now (60 when it keeps up).</summary>
    public static int UpdateFps => Stg_GetCurrentFps();

    /// <summary>GetCurrentRenderFps: the pictures a second.</summary>
    public static int RenderFps => Stg_GetCurrentRenderFps();

    /// <summary>
    /// GetLastFrameUpdateSpeed: how long the last frame's logic (input, scripts, stage) took, in milliseconds. Wall-clock time: show
    /// it, never let it steer the game.
    /// </summary>
    public static double LastUpdateMs => Stg_GetLastFrameUpdateMs();

    /// <summary>GetLastFrameRenderSpeed: how long drawing the last frame took, in milliseconds.</summary>
    public static double LastRenderMs => Stg_GetLastFrameRenderMs();

    /// <summary>
    /// SaveSnapShotA1-A3: writes the screen as last drawn to <paramref name="path"/> (all of it, or <paramref name="rect"/>), in the
    /// format its extension names unless <paramref name="format"/> says otherwise.
    /// </summary>
    public static bool SaveSnapshot(string path, (int Left, int Top, int Right, int Bottom)? rect = null, ImageFormat? format = null) =>
        Texture.Save("", path, rect, format);

    /// <summary>IsEngineFastMode: the fast-forward key is held.</summary>
    public static bool IsFastMode => Stg_IsFastMode() != 0;

    /// <summary>GetSystemTimeMilliS: the wall clock, since 1970.</summary>
    public static long TimeMilliseconds => Dnh_System_GetTimeMilliseconds();

    /// <summary>GetSystemTimeNanoS.</summary>
    public static long TimeNanoseconds => Dnh_System_GetTimeNanoseconds();
}
